// python3 scripts/prepare-web.py build/usb-site
// node --test tests/usb_web/installer.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {inflateSync} from 'node:zlib';
import {readFileSync} from 'node:fs';
import {join} from 'node:path';
import {createRequire} from 'node:module';
import {sampleBackup} from './sd-fixture.mjs';
import {release,loaderFor,MaxTransport,Installation,CardBackup,identify,inspect,readExact,usb} from '../../web/installer.mjs';

function withoutCard() {
  const choice = new CardBackup();
  choice.skip(true);
  return choice;
}

const root = process.env.JACCE_USB_STAGE || 'build/usb-site';
const page = readFileSync(join(root,'index.html'),'utf8');
const version = page.match(/data-release="([^"]+)"/)[1];
const appStart = 0x10000, flashSize = 1 << 24;
const full = new Uint8Array(readFileSync(join(root,'max-' + version + '.bin')));
const manifest = JSON.parse(readFileSync(join(root,'max-' + version + '.json')));
const md5 = bytes => createHash('md5').update(bytes).digest();
globalThis.md5 = createRequire(import.meta.url)('../../web/vendor/md5-0.8.3.js');
function serve(meta = manifest, bytes = full) {
  globalThis.fetch = async (url,options) => {
    assert.equal(options.credentials,'omit');
    assert.equal(options.redirect,'error');
    assert.equal(options.mode,'same-origin');
    if (url === './max-' + version + '.json') return Response.json(meta);
    assert.equal(url,'./max-' + version + '.bin');
    return new Response(bytes);
  };
}
serve();
const firmware = await release(version);
const blank = () => new Uint8Array(flashSize).fill(0xff);
const installed = () => {
  const data = blank();
  data.set(full);
  data.set([1,2,3],0x9100);  // NVS
  data.set([4,5,6],0x810000); // local data
  return data;
};

test('release requires exact target, partition layout and both SHA-256 hashes', async () => {
  assert.deepEqual(firmware.full,full);
  await assert.rejects(release('../path'),/package/);
  const bytes = full.slice();
  bytes[appStart+512] ^= 0x80;
  serve(manifest,bytes);
  await assert.rejects(release(version),/package/);
  serve({...manifest, table:'0'.repeat(64)});
  await assert.rejects(release(version),/package/);
  const apps = structuredClone(manifest.apps);
  apps.at(-1)[2] = '0'.repeat(64);
  serve({...manifest, apps});
  await assert.rejects(release(version),/package/);
  for (const extra of [manifest.apps.at(-1), [version,113,'1'.repeat(64)],
                       [version,4194320,'2'.repeat(64)], [version,128,'1234'], [version], null]) {
    serve({...manifest,apps:[extra,...manifest.apps]});
    await assert.rejects(release(version),/package/);
  }
  serve();
});

test('0.5e USB accepts exactly the five approved 0.5c-2 builds', () => {
  const builds = manifest.apps.filter(([v]) => v === '0.5c-2');
  assert.equal(version, '0.5e');
  assert.deepEqual(builds.map(([,size,hash]) => [size,hash]), [
    [4187920,'36516cfe56ed5043584da816567e97d04c0785de1835e55b4e889ad177bc804f'],
    [4187888,'12eafbf228b518247c0e8b326a10ce384e88abebd249eb70adb1fe208f3e72aa'],
    [4192576,'c2c6450f5dc8b469ad6105697ecc252d1a2dc3001735f39cc64bd93984ac5219'],
    [4194256,'45489a5b317968ca5890a439422c9462c9a85a36abaa1e3957043d06ecde4baa'],
    [4015280,'5e2a2466910652f4a4c8ec93100c4b1e71a53248fca107a5ec6d07c6b9c3bca5'],
  ]);
});

test('a development package is refused even when both hashes match', async () => {
  for (const marker of ['JACCE5 ', '0.5e DEV', 'power bench ']) {
    const bytes = full.slice();
    bytes.set(new TextEncoder().encode(marker),appStart+112);
    const meta = structuredClone(manifest);
    meta.full = createHash('sha256').update(bytes).digest('hex');
    meta.apps.at(-1)[2] = createHash('sha256').update(bytes.subarray(appStart)).digest('hex');
    serve(meta,bytes);
    await assert.rejects(release(version),/package/);
  }
  serve();
});

test('Earlier JBK1 through JBK5 builds are upgrade sources, distinct from the current image', () => {
  const builds = firmware.apps.filter(([v]) => v === '0.5d');
  assert.equal(builds.length, 24);
  assert.deepEqual(builds.shift(), ['0.5d', 4158944, '6a1a3c1f3c248f90a0b1c164ec5399ce257a4cbad6f675a50855fb30d09c41cb']);
  assert.deepEqual(builds[0], ['0.5d',4055344,'460c0c29ef0e6521cd9bad3f4cb7b7923f6227fe62e5b409e678241f14b3d81a']);
  assert.deepEqual(builds[1], ['0.5d',4067936,'62a5fc9066bf74bbdc0a8c0d739d8f001cfdf809b5e2e563ab91d13708d0906d']);
  assert.deepEqual(builds[2], ['0.5d',4076432,'8db867a11819fa5c15abe6f8a0c3f403cfe38a43cd0ad5fa3c477e21c1d5d017']);
  assert.deepEqual(builds[3], ['0.5d',4095520,'296c2e7a06620475e8d2d17bbeaf336ebbd99910f4f1071247ddc71a138b4895']);
  assert.deepEqual(builds[4], ['0.5d',4104688,'65ca0afd045f4fab75af744ddea0125f0cc2610e0ea71fca78849473cb703093']);
  assert.deepEqual(builds[5], ['0.5d',4114992,'ce0632bcbb64cc5d0decdacb836e05956a05024e100c89cd247d0fb9d13071be']);
  assert.deepEqual(builds[6], ['0.5d',4143744,'cadf9082bc8671266d23f8dc1b5f3c18ec7f0888e98e15ef3b9123f665d20a11']);
  assert.deepEqual(builds[7], ['0.5d',4153696,'3d87ef25701bdf0235c3fabb9c5a04f7724d4a0f3fda83dd630bf11b54fd1034']);
  assert.deepEqual(builds[8], ['0.5d',4156800,'c74d7ef6c73e7696739cf7d180f798298646699ab6ffa4a66b9bdb1c5d841468']);
  assert.deepEqual(builds[9], ['0.5d',4157504,'17cb895b3ed00f27090dc321737d2a26ab81ad855d1663f81e38b3c7e65d580c']);
  assert.deepEqual(builds[10], ['0.5d',4158480,'8d155cda59c36858c4360dae8c9a6ed88b7c0e80c087d661c16977987d908b4a']);
  assert.deepEqual(builds[11], ['0.5d',4165024,'cd7fa0edae5bdcaeba89f5464ef4accfdbe2ede2c665bb63a96a62528b81feb0']);
  assert.deepEqual(builds[12], ['0.5d',4166512,'88401f1929a22839d0d22ded6be3296004518b09bcc68b52888da9ada379477f']);
  assert.deepEqual(builds[13], ['0.5d',4167776,'47d03780523bb08d3251ca6afda74432bbbbd3430ff032ef10a001d7a6af8bdf']);
  assert.deepEqual(builds[14], ['0.5d',4172736,'3b4cf2324fea0e2319bc7e35fbb1f19e0369a5eeb4bf71937383c30cce09eadc']);
  assert.deepEqual(builds[15], ['0.5d',4137840,'11433cf499b92b3cc69f8564e8f01b17ad0f5bffbd6aba7030b388cd24be9c37']);
  assert.deepEqual(builds[16], ['0.5d',4143776,'6577b94fcdf4bc3cd8faef8c34db69959e9dd9f517a83b79ba9322fe9e337c03']);
  assert.deepEqual(builds[17], ['0.5d',4146496,'db843ead2af690c7c411ed599cb3fb55155e583b55d00479bad6d833c49f5262']);
  assert.deepEqual(builds[18], ['0.5d',4146704,'1dd5ffe2a98e20bf8c41a4a8ae109dee6cd1e3382562d581629db8332311d742']);
  assert.deepEqual(builds[19], ['0.5d',4153712,'bf78e466245d72f480f4555e629ff41b4c00c1435cedcbe9277d66784558a63c']);
  assert.deepEqual(builds[20], ['0.5d',4155808,'5e8252a9db76246c4c12a69f0ac1fffc2e398f5c9db24b2ca9e241bb603b3cfb']);
  assert.deepEqual(builds[21], ['0.5d',4156208,'463b115b4e2ff9262c258c0b71d1f2e858c686a1d85a450c4c44ebe85e0f8db1']);
  assert.deepEqual(builds[22], ['0.5d',4156752,'5118565faf195441bed978cf9c350a49aaebafc8e46870edd1792bea0c85ddfe']);
  assert.equal(new Set(builds.map(b => b[2])).size, 23);
});

test('only the previous published 0.5e and this exact package share the version', () => {
  const builds = firmware.apps.filter(([v]) => v === version);
  const target = [version, firmware.app.length, createHash('sha256').update(firmware.app).digest('hex')];
  assert.deepEqual(builds, [
    ['0.5e',4179648,'8f58e41750707be6fc1ca0f1b4b17cb55d4d13d11a6cc22f936310d9444d4bbb'],
    target,
  ]);
  assert.deepEqual(firmware.apps.at(-1),target);
});

test('distinguish verified builds with the same version by digest', async () => {
  const data = installed();
  const apps = structuredClone(firmware.apps);
  const size = apps.at(-1)[1];
  data[appStart+512] ^= 1;
  const hash = createHash('sha256').update(data.subarray(appStart,appStart+size)).digest('hex');
  await assert.rejects(inspect(data, firmware), /layout/);
  apps.splice(-1, 0, [version, size - 16, hash]);
  await assert.rejects(inspect(data, {...firmware, apps}), /layout/);
  apps.splice(-2,1);
  apps.splice(-1, 0, [version, size, hash]);
  assert.equal((await inspect(data, {...firmware, apps})).mode, 'update');
  const before = data.slice();
  const loader = ramFlasher(data);
  const task = new Installation(loader,{...firmware, apps},()=>{});
  assert.deepEqual(await task.examine(),{mode:'update',current:version});
  task.choose('app');
  await assert.rejects(task.write(true),/confirm/);
  await task.verifyBackup(new Blob([before]));
  await task.write(true);
  assert.deepEqual(data,installed());
  assert.equal((await inspect(data, firmware)).mode,'same');
  assert.ok(!loader.events.includes('erase'));
  await task.close();
  data.set(before);
  data[appStart+513] ^= 1;
  await assert.rejects(inspect(data, {...firmware, apps}), /layout/);
});

test('reject partial reads, modified layouts, modified app and non-stable OTA slot',async () => {
  const data = installed();
  assert.equal((await inspect(data,firmware)).mode,'same');
  await assert.rejects(inspect(data.subarray(0,-1),firmware),/read/);
  for (const index of [0x8001,appStart+1024]) {
    data[index] ^= 1;
    await assert.rejects(inspect(data,firmware),/layout/);
    data[index] ^= 1;
  }
  const ota = new DataView(data.buffer,0xe000);
  ota.setUint32(0,1,true);
  await assert.rejects(inspect(data,firmware),/ota/);
  ota.setUint32(28,0x4743989a,true);
  assert.equal((await inspect(data,firmware)).mode,'same');
  ota.setUint32(0,2,true);
  ota.setUint32(28,0x55f63774,true);
  await assert.rejects(inspect(data,firmware),/ota/);
  ota.setUint32(0x1000,3,true);
  ota.setUint32(0x1000+28,0xed4a5011,true);
  assert.equal((await inspect(data,firmware)).mode,'same');
  ota.setUint32(0x1000+24,1,true);
  await assert.rejects(inspect(data,firmware),/ota/);
});

test('SLIP bulk reader decodes split escapes, leaves next frame intact and rejects overflow', async () => {
  const t = new MaxTransport({readable:{}});
  t.buffer = Uint8Array.of(0xc0,1,0xdb);
  setTimeout(()=>{ t.buffer = Uint8Array.of(0xdc,0xdb,0xdd,0xc0,0xc0,2,0xc0); },5);
  assert.deepEqual(await t.flashFrame(3),Uint8Array.of(1,0xc0,0xdb));
  assert.deepEqual(await t.flashFrame(1),Uint8Array.of(2));
  t.buffer = Uint8Array.of(0xc0,5,6,0xc0);
  await assert.rejects(t.flashFrame(1),/read/);
  t.buffer = Uint8Array.of(0xc0,0xdb,1,0xc0);
  await assert.rejects(t.flashFrame(1),/read/);
});

test('a disconnect while writing releases the writable stream', async () => {
  const writable = new WritableStream({write(){throw new Error('unplugged');}});
  const t = new MaxTransport({writable});
  await assert.rejects(t.write(Uint8Array.of(1)),/unplugged/);
  assert.equal(writable.locked,false);
});

function board() {
  const events = [];
  const chip = {CHIP_NAME:'ESP32-S3',IMAGE_CHIP_ID:9,getMajorChipVersion:async()=>0,
    getMinorChipVersion:async()=>1,postConnect:async()=>events.push('post')};
  const info = {chipId:9,flashCryptCnt:0,parsedFlags:{SECURE_BOOT_EN:false,SECURE_DOWNLOAD_ENABLE:false}};
  return {events,chip,info,
    async detectChip(){events.push('detect');},
    async getSecurityInfo(){return info;}, async readReg(){return 0;},
    async runStub(){events.push('stub');this.IS_STUB=true;},
    async detectFlashSize(){return '16MB';}
  };
}

test('mismatched USB, ROM, revision and protected profiles stop before stub upload',async () => {
  assert.throws(()=>loaderFor({getInfo:()=>({})}),/chip/);
  for (const change of [
    b => b.chip.CHIP_NAME = 'other', b => b.info.chipId=5,
    b => b.info.flashCryptCnt=1, b => b.info.parsedFlags.SECURE_BOOT_EN=true,
    b => b.info.parsedFlags.SECURE_DOWNLOAD_ENABLE=true, b => b.secureDownloadMode=true,
    b => b.readReg=async()=>0x100000, b => b.chip.getMajorChipVersion=async()=>4
  ]) {
    const b = board(); change(b);
    await assert.rejects(identify(b,firmware),/chip|revision|protected/);
    assert.deepEqual(b.events,['detect']);
  }
  const b = board();b.detectFlashSize=async()=>'8MB';
  await assert.rejects(identify(b,firmware),/size/);
});

// Exercise the pinned loader's real compression, chunking and writeFlash
// implementation. Only its USB/ROM command boundary is simulated.
function ramFlasher(bytes) {
  const loader = loaderFor({getInfo:()=>usb});
  const mock = board();
  delete mock.info;
  Object.assign(loader,mock);
  Object.assign(loader.chip,{BOOTLOADER_FLASH_OFFSET:0});
  loader.after = async () => loader.events.push('reset');
  loader.transport.disconnect = async () => loader.events.push('close');
  let end = 0, pos = 0, packet, output, address, length;
  loader.transport.write = async ack => {
    assert.equal(new DataView(ack.buffer).getUint32(0,true),pos);
  };
  loader.transport.flashFrame = async count => {
    if (pos === end) {
      assert.equal(count,16);
      const digest = md5(bytes.subarray(0,end));
      if (loader.corruptDigest) digest[0] ^= 8;
      return digest;
    }
    assert.equal(count,Math.min(end-pos,4096));
    const data = bytes.subarray(pos,pos+count);
    pos += count;
    return data;
  };
  loader.checkCommand = async (_description,op,payload) => {
    const v = payload ? new DataView(payload.buffer,payload.byteOffset,payload.byteLength) : null;
    switch (op) {
    case loader.ESP_READ_FLASH:
      assert.equal(v.getUint32(0,true),0);
      assert.equal(v.getUint32(8,true),4096);
      pos = 0;end = v.getUint32(4,true);
      loader.events.push('read:'+end);
      return 0;
    case loader.ESP_SPI_FLASH_MD5:
      assert.equal(v.getUint32(4,true),flashSize);
      return md5(bytes);
    case loader.ESP_ERASE_FLASH:
      loader.events.push('erase');bytes.fill(0xff);
      return 0;
    case loader.ESP_FLASH_DEFL_BEGIN:
      length = v.getUint32(0,true);
      address = v.getUint32(12,true);
      packet = 0;output = [];
      loader.events.push('write:'+address);
      return 0;
    case loader.ESP_FLASH_DEFL_DATA:
      assert.equal(v.getUint32(4,true),packet++);
      assert.equal(v.getUint32(0,true),payload.length-16);
      output.push(payload.subarray(16));
      return 0;
    case loader.ESP_FLASH_DEFL_END: {
      const data = inflateSync(Buffer.concat(output));
      assert.equal(data.length,length);
      bytes.set(data,address);
      if (loader.corruptWrite) bytes[address+13] ^= 8;
      return 0;
    }
    default: throw new Error('unexpected command ' + op);
    }
  };
  return loader;
}

test('backup stream rejects corrupted final digest', async () => {
  const loader = ramFlasher(installed());
  loader.corruptDigest = true;
  await assert.rejects(readExact(loader,65536,()=>{}),/read/);
});

function oldImage() {
  // Synthetic approved older image to keep CI independent of the previous release.
  const data = installed();
  const app = data.subarray(appStart,appStart+firmware.app.length);
  app.fill(0,48,80);
  app.set(new TextEncoder().encode('test-old'),48);
  const old = ['test-old',app.length,createHash('sha256').update(app).digest('hex')];
  return {data,firmware:{...firmware,apps:[...firmware.apps,old]}};
}

test('reinstall and missing backup never write, closing resets and erases memory copy', async () => {
  const loader = ramFlasher(installed());
  const task = new Installation(loader,firmware,()=>{});
  assert.equal((await task.examine()).mode,'same');
  task.choose('app');
  await assert.rejects(task.write(true),/confirm/);
  await task.verifyBackup(new Blob([task.original]));
  await assert.rejects(task.write(true),/confirm/);
  const data = task.original;
  await task.close();
  assert.ok(data.every(b => b === 0));
  assert.deepEqual(loader.events.slice(-2),['reset','close']);
  assert.ok(loader.events.every(e=>!e.startsWith('write:')));
});

test('app-only install needs verified backup and confirmation, exact readback preserves NVS, OTA and files', async () => {
  const old = oldImage();
  const before = old.data.slice();
  const loader = ramFlasher(old.data);
  const task = new Installation(loader,old.firmware,()=>{});
  assert.equal((await task.examine()).mode,'update');
  await assert.rejects(task.verifyBackup(new Blob([before])),/backupError/);
  task.choose('app');
  await assert.rejects(task.write(true),/confirm/);
  await assert.rejects(task.verifyBackup(new Blob([blank()])),/backupError/);
  await task.verifyBackup(new Blob([before]));
  await assert.rejects(task.write(false),/confirm/);
  await task.write(true);
  assert.equal(task.phase,'verified');
  assert.deepEqual(old.data.subarray(0,appStart),before.subarray(0,appStart));
  assert.deepEqual(old.data.subarray(appStart,appStart+firmware.app.length),firmware.app);
  assert.deepEqual(old.data.subarray(appStart+firmware.app.length),before.subarray(appStart+firmware.app.length));
  assert.ok(!loader.events.includes('erase'));
  assert.ok(loader.events.includes('write:'+appStart));
  await assert.rejects(task.write(true),/confirm/);
  await task.close();
});

test('foreign firmware needs explicit erase text, flash must match the saved backup', async () => {
  const data = blank();
  data[0] = 0x7f;
  const loader = ramFlasher(data);
  const task = new Installation(loader,firmware,()=>{});
  assert.equal((await task.examine()).mode,'replace');
  assert.throws(()=>task.choose('app'),/layout/);
  task.choose('full',withoutCard());
  await task.verifyBackup(new Blob([data]));
  await assert.rejects(task.write(true,'MAX'),/confirm/);
  task.confirmErase();
  await assert.rejects(task.write(true,''),/confirm/);
  data[0] = 1;
  await assert.rejects(task.write(true,'MAX'),/changed/);
  assert.ok(!loader.events.includes('erase'));
  await task.close();
});

test('initial installation writes the full merged image only after explicit erase consent', async () => {
  const data = blank();
  data[65535] = 0;
  data[flashSize-2] = 0;
  const loader = ramFlasher(data);
  const task = new Installation(loader,firmware,()=>{});
  await task.examine();
  task.choose('full',withoutCard());
  assert.throws(()=>task.confirmErase(),/confirm/);
  await task.verifyBackup(new Blob([data]));
  task.confirmErase();
  await task.write(true,'MAX');
  assert.equal(task.phase,'verified');
  assert.deepEqual(data.subarray(0,full.length),full);
  assert.equal(data.at(-2),0xff);
  assert.ok(loader.events.includes('erase') && loader.events.includes('write:0'));
  await task.close();
});

test('failed readback after writing never boots an unverified image',async () => {
  const data = blank(), loader = ramFlasher(data);
  loader.corruptWrite = true;
  const task = new Installation(loader,firmware,()=>{});
  assert.equal((await task.examine()).mode,'empty');
  assert.throws(()=>task.choose('app'),/layout/);
  task.choose('full',withoutCard());
  await task.verifyBackup(new Blob([data]));
  await assert.rejects(task.write(true,'MAX'),/confirm/);
  task.confirmErase();
  await assert.rejects(task.write(true,'MAX'),/verify/);
  await task.close();
  assert.ok(loader.events.includes('close') && !loader.events.includes('reset'));
});

// Exercise the real transport, reset sequence, S3 register reads and RAM
// loader handshake on a Web Serial port with a simulated ROM endpoint.
test('USB-JTAG boot, S3 probe and final RTS pulse use one port',async () => {
  let feed;
  const lines = [], commands = [];
  function push(data) {
    const out = [0xc0];
    for (const byte of data) {
      if (byte === 0xc0) out.push(0xdb,0xdc);
      else if (byte === 0xdb) out.push(0xdb,0xdd);
      else out.push(byte);
    }
    feed.enqueue(Uint8Array.from([...out,0xc0]));
  }
  function respond(packet) {
    const plain = [];
    assert.equal(packet[0],0xc0);
    assert.equal(packet.at(-1),0xc0);
    for (let i=1; i<packet.length-1; ++i) {
      if (packet[i] === 0xdb) plain.push(packet[++i] === 0xdc ? 0xc0 : 0xdb);
      else plain.push(packet[i]);
    }
    const p = Buffer.from(plain), op = p[1];
    let payload = [], word = 0;
    commands.push(op);
    if (op === 8) word = 1;
    else if (op === 0x14) {payload = new Array(20).fill(0);payload[12] = 9;}
    else if (op === 10) {
      const reg = p.readUInt32LE(8);
      assert.equal(reg >>> 28,6,'read a register outside S3 peripheral space');
      if (reg === 0x60002058) word = 0x184000;
    } else assert.ok([5,6,7,9].includes(op));
    const reply = Buffer.alloc(10+payload.length);
    reply[0] = 1;reply[1] = op;
    reply.writeUInt16LE(payload.length+2,2);
    reply.writeUInt32LE(word,4);
    reply.set(payload,8);
    for (let i=0; i<(op===8?8:1); ++i) push(reply);
    if (op===6) push(Buffer.from('OHAI'));
  }
  const port = {
    getInfo(){return usb;},
    async setSignals(sig){lines.push(sig);},
    async open(options) {
      assert.equal(options.baudRate,115200);
      lines.push('open');
      this.readable = new ReadableStream({start(controller){feed=controller;}});
      this.writable = new WritableStream({write:respond});
    },
    async close(){lines.push('close');}
  };
  const loader = loaderFor(port);
  await identify(loader,firmware);
  await loader.after('hard_reset',false);
  await loader.transport.disconnect();
  assert.ok(commands.includes(5) && commands.includes(7) && commands.includes(6));
  assert.equal(lines.filter(entry=>entry==='open').length,1);
  assert.deepEqual(lines.slice(-6),[
    {dataTerminalReady:false},{requestToSend:true},{dataTerminalReady:false},
    {requestToSend:false},{dataTerminalReady:false},'close'
  ]);
  assert.equal(port.readable.locked,false);
  assert.equal(port.writable.locked,false);
});

test('closing at either confirmation keeps every byte of the recognized MAX',async () => {
  for (const stage of ['saved','confirming']) {
    const data = installed(), before = data.slice();
    const loader = ramFlasher(data);
    const task = new Installation(loader,firmware,()=>{});
    await task.examine();
    task.choose('full',withoutCard());
    await task.verifyBackup(new Blob([before]));
    if (stage === 'confirming') task.confirmErase();
    await task.close();
    assert.throws(()=>task.confirmErase(),/confirm/);
    await assert.rejects(task.write(true,'MAX'),/confirm/);
    assert.deepEqual(data,before);
    assert.ok(loader.events.every(e => e !== 'erase' && !e.startsWith('write:')));
  }
});

test('changing the selection revokes the first erase confirmation on an older MAX', async () => {
  const old = oldImage();
  const loader = ramFlasher(old.data);
  const task = new Installation(loader,old.firmware,()=>{});
  await task.examine();
  task.choose('full',withoutCard());
  await task.verifyBackup(new Blob([old.data]));
  task.confirmErase();
  task.choose('app');
  task.choose('full',withoutCard());
  await assert.rejects(task.write(true,'MAX'),/confirm/);
  task.confirmErase();
  await assert.rejects(task.write(true,'max'),/confirm/);
  await assert.rejects(task.write(false,'MAX'),/confirm/);
  assert.ok(loader.events.every(e => e !== 'erase' && !e.startsWith('write:')));
  await task.close();
});

test('changing the card decision during the last flash check prevents erasure',async()=>{
  const data = installed(), loader = ramFlasher(data);
  const task = new Installation(loader,firmware,()=>{});
  await task.examine();
  const card = withoutCard();
  task.choose('full',card);
  await task.verifyBackup(new Blob([data]));
  task.confirmErase();
  const checksum = loader.flashMd5sum.bind(loader);
  loader.flashMd5sum = async (...args) => {
    card.clear();
    card.skip(true);
    return checksum(...args);
  };
  await assert.rejects(task.write(true,'MAX'),/sdRequired/);
  assert.ok(loader.events.every(e=>e!=='erase' && !e.startsWith('write:')));
  await task.close();
  assert.equal(card.ready,false);
});

test('full install is available even on the current version after two separate confirmations', async () => {
  const data = installed(), loader = ramFlasher(data);
  const task = new Installation(loader,firmware,()=>{});
  assert.equal((await task.examine()).mode,'same');
  assert.throws(()=>task.choose('full'),/sdRequired/);
  const card = new CardBackup();
  await card.inspect(sampleBackup());
  assert.throws(()=>task.choose('full',card),/sdRequired/);
  card.accept(true);
  task.choose('full',card);
  await task.verifyBackup(new Blob([data]));
  await assert.rejects(task.write(true,'MAX'),/confirm/);
  task.confirmErase();
  await assert.rejects(task.write(true,'MA'),/confirm/);
  assert.ok(!loader.events.includes('erase'));
  await task.write(true,'MAX');
  assert.equal(task.phase,'verified');
  assert.equal(loader.events.filter(e => e === 'erase').length,1);
  assert.deepEqual(data.subarray(0,full.length),full);
  assert.ok(data.subarray(full.length).every(b => b === 0xff));
  await task.close();
});

test('full install rejects residual data outside the firmware image', async () => {
  const data = installed(), loader = ramFlasher(data);
  const command = loader.checkCommand;
  loader.checkCommand = async (...args) => {
    const result = await command(...args);
    if (args[1] === loader.ESP_ERASE_FLASH) data[flashSize-2] = 0;
    return result;
  };
  const task = new Installation(loader,firmware,()=>{});
  await task.examine();
  task.choose('full',withoutCard());
  await task.verifyBackup(new Blob([data]));
  task.confirmErase();
  await assert.rejects(task.write(true,'MAX'),/verify/);
  await task.close();
  assert.ok(!loader.events.includes('reset'));
});
