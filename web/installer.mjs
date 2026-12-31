// The page and all firmware assets come from one checked Pages deployment.
// The same image hashes and app0 layout are used by scripts/update-app.py.
import {ESPLoader, Transport} from './vendor/esptool-0.7.1.mjs';
import {inspectSdBackup} from './sd-backup.mjs';

export const usb = Object.freeze({usbVendorId: 0x303a, usbProductId: 0x1001});
const APP = 0x10000, SLOT = 0x400000, FLASH = 0x1000000, BLOCK = 4096;
const table = '2d8ef36e2d9e195aa1b41dbeaafe0a10cbfdd6086a21071f6a2c3ce547989a9a';
const equal = (a,b) => a.length === b.length && a.every((byte,i) => b[i] === byte);
const erased = bytes => bytes.every(b => b === 0xff);
const view = data => new DataView(data.buffer, data.byteOffset, data.byteLength);
const hex = data => Array.from(data, b => b.toString(16).padStart(2,'0')).join('');
export const sha = async bytes => hex(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)));
const ascii = bytes => String.fromCharCode(...bytes).split('\0')[0];
export class InstallError extends Error {}
function check(ok, error) {
  if (!ok) throw new InstallError(error);
}

// A same-origin artifact with two independent hashes. Never
// accept a user-supplied binary URL or an offset supplied by the manifest.
export async function release(version) {
  check(/^0\.5[a-z](-[a-z]?\d+)?$/.test(version), 'package');
  const get = async ext => {
    const response = await fetch('./max-' + version + '.' + ext, {
      mode: 'same-origin', credentials: 'omit', cache: 'no-store', redirect: 'error',
      signal: AbortSignal.timeout(90000)
    });
    check(response.ok, 'package');
    return response;
  };
  const manifest = await (await get('json')).json();
  check(manifest.version === version && manifest.table === table &&
    Array.isArray(manifest.apps) && manifest.apps.length > 0, 'package');
  const hashes = new Set();
  for (const entry of manifest.apps) {
    check(Array.isArray(entry) && entry.length === 3, 'package');
    const [name, size, hash] = entry;
    check(typeof name === 'string' && /^0\.5[a-z](-[a-z]?\d+)?$/.test(name) &&
      Number.isInteger(size) && size > 112 && size <= SLOT && size % 16 === 0 &&
      typeof hash === 'string' && /^[a-f0-9]{64}$/.test(hash) && !hashes.has(hash), 'package');
    hashes.add(hash);
  }
  const [target, length, digest] = manifest.apps.at(-1);
  check(target === version, 'package');
  const full = new Uint8Array(await (await get('bin')).arrayBuffer());
  const app = full.subarray(APP);
  check(app.length === length && app[0] === 0xe9 && app[12] === 9 && app[13] === 0 &&
    ascii(app.subarray(48,80)) === version && ascii(app.subarray(80,112)) === 'jacce' &&
    await sha(full) === manifest.full && await sha(app) === digest &&
    await sha(full.subarray(0x8000,0x8c00)) === table &&
    erased(full.subarray(0x9000,APP)), 'package');
  const contents = new TextDecoder('ascii').decode(app);
  check(!['JACCE5 ', '0.5e DEV', 'power bench '].some(marker => contents.includes(marker)), 'package');
  return {version, app, full, apps: manifest.apps};
}

function otaSequence(sector) {
  if (erased(sector)) return 0;
  // ESP-IDF OTA sequence CRC is crc32(seq, 0xffffffff), in little endian.
  let crc = 0;
  for (const byte of sector.subarray(0,4)) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit++) crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
  }
  const header = view(sector);
  const seq = header.getUint32(0,true);
  check(seq > 0 && seq < 0xffffffff && [2,0xffffffff].includes(header.getUint32(24,true)) &&
    (~crc >>> 0) === header.getUint32(28,true), 'ota');
  return seq;
}

export async function inspect(data, firmware) {
  check(data.length === FLASH, 'read');
  const app = data.subarray(APP, APP + SLOT);
  const project = ascii(app.subarray(80,112));
  if (await sha(data.subarray(0x8000,0x8c00)) !== table) {
    // Never offer a wipe as a way around an incompatible jacce layout.
    check(project !== 'jacce', 'layout');
    return {mode: erased(data) ? 'empty' : 'replace'};
  }
  const active = Math.max(1, otaSequence(data.subarray(0xe000,0xf000)), otaSequence(data.subarray(0xf000,APP)));
  check(active % 2 === 1, 'ota');
  const current = ascii(app.subarray(48,80));
  check(project === 'jacce', 'layout');
  // Check recent images first. Earlier builds can share the target version.
  for (let i = firmware.apps.length - 1; i >= 0; --i) {
    const [version, size, digest] = firmware.apps[i];
    if (version !== current || !Number.isInteger(size) || size <= 112 || size > SLOT) continue;
    const installed = app.subarray(0, size);
    if (await sha(installed) === digest)
      return {mode: equal(installed, firmware.app) ? 'same' : 'update', current};
  }
  throw new InstallError('layout');
}

// Use the native USB-Serial/JTAG port without closing and re-opening it for
// a baud change. The USB link is independent of the nominal UART bit rate.
export class MaxTransport extends Transport {
  // Always release the writable stream, even on a USB disconnect mid-write.
  async write(data) {
    check(this.device.writable, 'lost');
    const writer = this.device.writable.getWriter();
    try { await writer.write(this.slipWriter(data)); }
    finally { writer.releaseLock(); }
  }

  // Decode bulk READ_FLASH frames in one fixed buffer. The generic reader
  // would allocate and copy the growing frame after each byte.
  async flashFrame(size) {
    const frame = new Uint8Array(size);
    const deadline = Date.now() + 10000;
    let used = 0, start = false, escape = false;
    for (;;) {
      check(Date.now() < deadline && this.device.readable, 'lost');
      const chunk = this.buffer;
      if (!chunk.length) {
        await new Promise(resolve => setTimeout(resolve, 2));
        continue;
      }
      for (let i=0; i<chunk.length; ++i) {
        let b = chunk[i];
        if (!start) {
          check(b === 0xc0, 'read');
          start = true;
          continue;
        }
        if (escape) {
          check(b === 0xdc || b === 0xdd, 'read');
          b = b === 0xdc ? 0xc0 : 0xdb;
          escape = false;
        } else if (b === 0xdb) {
          escape = true;
          continue;
        } else if (b === 0xc0) {
          check(used === size, 'read');
          this.buffer = chunk.subarray(i+1);
          return frame;
        }
        check(used < size, 'read');
        frame[used++] = b;
      }
      this.buffer = new Uint8Array();
    }
  }
}

export function loaderFor(port) {
  const info = port.getInfo();
  check(info.usbVendorId === usb.usbVendorId && info.usbProductId === usb.usbProductId, 'chip');
  const transport = new MaxTransport(port, false);
  return new ESPLoader({transport, baudrate: 115200, serialOptions: {bufferSize: 262144},
    terminal: {write(){}, writeLine(){}, clean(){}},
    // The pinned library's default HardReset only releases RTS. Pulse EN
    // with BOOT released so this MAX actually leaves the ROM flasher.
    resetConstructors: {hardReset: transport => ({
      async reset() {
        await transport.setDTR(false);
        await transport.setRTS(true);
        await new Promise(resolve => setTimeout(resolve,100));
        await transport.setRTS(false);
      }
    })}
  });
}

export async function identify(loader, firmware) {
  await loader.detectChip('default_reset', 4);
  const chip = loader.chip;
  check(chip.CHIP_NAME === 'ESP32-S3' && chip.IMAGE_CHIP_ID === 9, 'chip');
  const security = await loader.getSecurityInfo();
  check(!loader.secureDownloadMode && security.chipId === 9 &&
    security.parsedFlags.SECURE_BOOT_EN === false &&
    security.parsedFlags.SECURE_DOWNLOAD_ENABLE === false && security.flashCryptCnt === 0, 'protected');
  // Cross-check ESP32-S3 security registers as in esptool's esp32s3 target.
  check(!(await loader.readReg(0x60007038) & 0x100000) &&
        !(await loader.readReg(0x60007034) & 0x1c0000), 'protected');
  const revision = 100 * await chip.getMajorChipVersion(loader) + await chip.getMinorChipVersion(loader);
  for (const image of [firmware.app,firmware.full]) {
    const header = view(image);
    check(header.getUint16(15,true) <= revision && header.getUint16(17,true) >= revision, 'revision');
  }
  // 0.7.1 inherits the original ESP32 getChipRevision. Use only the S3
  // revision methods above when selecting this session's RAM flasher.
  loader.chip = Object.assign(Object.create(chip), {getChipRevision: async () => revision});
  await chip.postConnect(loader);
  await loader.runStub();
  check(loader.IS_STUB && await loader.detectFlashSize() === '16MB', 'size');
}

// Match the ESP stub protocol, including ACKs and the final MD5 frame.
// MD5 checks USB transport only. Release and backup identities use SHA-256.
export async function readExact(loader, size, progress) {
  const request = new Uint8Array(16);
  [0, size, BLOCK, 16].forEach((word,index) => view(request).setUint32(index*4,word,true));
  check(await loader.checkCommand('read flash', loader.ESP_READ_FLASH, request) === 0, 'read');
  const data = new Uint8Array(size);
  const ack = new Uint8Array(4);
  for (let pos = 0; pos < size;) {
    const length = Math.min(BLOCK,size-pos);
    const frame = await loader.transport.flashFrame(length);
    check(frame.length === length, 'read');
    data.set(frame,pos);
    pos += length;
    view(ack).setUint32(0,pos,true);
    await loader.transport.write(ack);
    progress(pos/size);
  }
  const digest = await loader.transport.flashFrame(16);
  check(hex(digest) === globalThis.md5(data), 'read');
  return data;
}

// One decision per connection. Never hold a reference to the selected
// archive while the user ejects the card and switches back to Serial.
export class CardBackup {
  #reader;
  #state = 'empty';
  #revision = 0;
  get revision() { return this.#revision; }
  get state() { return this.#state; }
  get ready() { return this.#state === 'accepted' || this.#state === 'skipped'; }

  clear() {
    ++this.#revision;
    this.#reader?.abort();
    this.#reader = undefined;
    this.#state = 'empty';
  }

  async inspect(file, progress) {
    this.clear();
    const reader = this.#reader = new AbortController();
    this.#state = 'reading';
    try {
      const valid = await inspectSdBackup(file,{signal:reader.signal,progress});
      if (this.#reader === reader) this.#state = valid ? 'checked' : 'invalid';
    } catch {
      if (this.#reader === reader) this.#state = 'invalid';
    } finally {
      if (this.#reader === reader) this.#reader = undefined;
    }
  }

  accept(confirmed) {
    check(this.#state === 'checked' || this.#state === 'accepted','sdRequired');
    ++this.#revision;
    this.#state = confirmed === true ? 'accepted' : 'checked';
  }

  skip(confirmed) {
    this.clear();
    if (confirmed === true) this.#state = 'skipped';
  }
}

export class Installation {
  #choice = null;
  #card;
  #revision;

  #checkCard() {
    check(this.#card?.ready && this.#card.revision === this.#revision, 'sdRequired');
  }

  get choice() { return this.#choice; }

  // Selection never grants permission to erase. Changing the selection
  // invalidates any previous confirmation, but preserves a verified backup.
  choose(option, card) {
    check(['review','saved','confirming'].includes(this.phase), 'confirm');
    this.#card?.clear();
    this.#card = undefined;
    this.#choice = null;
    if (this.phase === 'confirming') this.phase = 'saved';
    check(option === 'app' || option === 'full', 'confirm');
    check(option !== 'app' || ['update','same'].includes(this.plan.mode), 'layout');
    if (option === 'full') {
      check(card instanceof CardBackup && card.ready, 'sdRequired');
      this.#card = card;
      this.#revision = card.revision;
    }
    this.#choice = option;
  }

  confirmErase() {
    check(this.phase === 'saved' && this.#choice === 'full', 'confirm');
    this.#checkCard();
    this.phase = 'confirming';
  }

  constructor(loader, firmware, report) {
    this.loader = loader;
    this.firmware = firmware;
    this.report = report;
    this.phase = 'idle';
  }

  async examine() {
    check(this.phase === 'idle', 'lost');
    this.phase = 'examining';
    this.report('chipCheck');
    await identify(this.loader,this.firmware);
    this.ready = true;
    this.original = await readExact(this.loader, FLASH, ratio => this.report('reading',ratio));
    this.plan = await inspect(this.original,this.firmware);
    this.digest = await sha(this.original);
    this.phase = 'review';
    return this.plan;
  }

  async verifyBackup(file) {
    check(this.phase === 'review' && this.#choice && file.size === FLASH, 'backupError');
    const copy = new Uint8Array(await file.arrayBuffer());
    try { check(equal(copy,this.original) && await sha(copy) === this.digest, 'backupError'); }
    finally { copy.fill(0); }
    check(this.phase === 'review', 'lost');
    this.phase = 'saved';
  }

  async write(confirmed, eraseText) {
    const full = this.#choice === 'full';
    check(confirmed === true && (full
      ? this.phase === 'confirming' && eraseText === 'MAX'
      : this.phase === 'saved' && this.#choice === 'app' && this.plan.mode === 'update'), 'confirm');
    if (full) this.#checkCard();
    this.phase = 'preparing';
    const {loader,firmware} = this;
    const offset = full ? 0 : APP;
    const image = offset ? firmware.app : firmware.full;
    // Refuse to continue on a different board or after a reset while the
    // user saved the backup. Never re-open a port to retry a write.
    this.report('recheck');
    check(await loader.flashMd5sum(0,FLASH) === globalThis.md5(this.original), 'changed');
    check(this.phase === 'preparing', 'lost');
    if (full) this.#checkCard();
    this.phase = 'writing';
    this.report('writing',0);
    await loader.writeFlash({
      fileArray: [{address: offset, data: image}],
      flashMode: 'keep', flashFreq: 'keep', flashSize: 'keep',
      eraseAll: full, compress: true,
      reportProgress: (_index, sent, size) => this.report('writing', sent/size)
    });
    this.report('checking',0);
    const bytes = await readExact(loader, offset+image.length, ratio => this.report('checking',ratio));
    check(equal(bytes.subarray(0,offset),this.original.subarray(0,offset)) &&
          equal(bytes.subarray(offset),image), 'verify');
    if (full) {
      // Check the unused flash too, including the other slot and files.
      this.report('eraseCheck');
      const expected = new Uint8Array(FLASH).fill(0xff);
      expected.set(image);
      check(await loader.flashMd5sum(0,FLASH) === globalThis.md5(expected), 'verify');
    }
    this.phase = 'verified';
    bytes.fill(0);
  }

  async close() {
    const reset = (this.ready || this.loader.IS_STUB || this.loader.chip?.CHIP_NAME === 'ESP32-S3') &&
      this.phase !== 'writing';
    this.original?.fill(0);
    this.original = null;
    this.#card?.clear();
    this.#card = undefined;
    this.#choice = null;
    this.phase = 'closed';
    try {
      if (reset) await this.loader.after('hard_reset',false);
    } finally {
      await this.loader.transport.disconnect();
    }
  }
}
