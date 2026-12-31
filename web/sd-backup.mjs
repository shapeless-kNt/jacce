// Public JBK5 envelope only. The MAX authenticates the tags and decrypts
// the contents during restore. This check never needs the passcode.
const READ_SIZE = 64 * 1024;
const RECORD = 3072, LINE = 4 + RECORD / 3 * 4;
const FRAME = 16384, TAG = 16;

function check(valid) {
  if (!valid) throw new Error('Invalid JBK5 envelope');
}

// BackupText.h requires lowercase lengths, exact padding and canonical pad bits.
function decodeRecord(line) {
  check(/^[0-9a-f]{3}:/.test(line));
  const size = parseInt(line.slice(0,3),16);
  const encoded = line.slice(4);
  check(size > 0 && size <= RECORD && encoded.length === 4 * Math.ceil(size / 3));
  const bytes = atob(encoded);
  check(bytes.length === size && btoa(bytes) === encoded);
  return bytes;
}

// Text records and BackupArchive.h frames have independent boundaries.
// Keep only a partial little-endian length and counts of bytes still due.
class Frames {
  count = 0;
  length = 0;
  lengthBytes = 0;
  remaining = 0;
  short = false;
  terminal = false;

  consume(bytes) {
    let pos = 0;
    while (pos < bytes.length) {
      if (this.remaining) {
        const skip = Math.min(this.remaining, bytes.length - pos);
        this.remaining -= skip;
        pos += skip;
        continue;
      }
      check(!this.terminal);
      this.length += bytes.charCodeAt(pos++) * 256 ** this.lengthBytes;
      if (++this.lengthBytes !== 4) continue;

      const size = this.length;
      check(size <= FRAME && this.count < 0xffffffff);
      // The writer flushes only full frames until the final partial frame.
      // At least one data frame precedes the mandatory empty tagged frame.
      check(size === 0 ? this.count > 0 : !this.short);
      this.count++;
      this.short = size < FRAME;
      this.terminal = size === 0;
      this.remaining = size + TAG;
      this.length = this.lengthBytes = 0;
    }
  }
}

export async function inspectSdBackup(file, {signal, progress} = {}) {
  signal?.throwIfAborted();
  const size = file?.size;
  check(Number.isSafeInteger(size) && size > 0 && size <= 0xffffffff && typeof file.slice === 'function');
  const frames = new Frames();
  let state = 'start', shortRecord = false;
  function consumeLine(line) {
    switch (state) {
      case 'start':
        check(line === 'jacceOS encrypted backup JBK5');
        state = 'header';
        break;
      case 'header': {
        const header = decodeRecord(line);
        check(header.length === 32 && header.startsWith('JBK\x05MAX\x01'));
        state = 'section';
        break;
      }
      case 'section':
        check(line === '[ciphertext]');
        state = 'body';
        break;
      case 'body': {
        if (line === '[end]') {
          check(frames.terminal && frames.remaining === 0);
          state = 'end';
          break;
        }
        check(!shortRecord);
        const bytes = decodeRecord(line);
        frames.consume(bytes);
        shortRecord = bytes.length < RECORD;
        break;
      }
      default:
        check(false);
    }
  }

  // Keep the BOM visible to the parser, including at a slice boundary.
  const decoder = new TextDecoder('utf-8',{fatal:true, ignoreBOM:true});
  let pending = '';
  progress?.(0);
  for (let offset = 0; offset < size;) {
    signal?.throwIfAborted();
    const end = Math.min(size,offset + READ_SIZE);
    const buffer = await file.slice(offset,end).arrayBuffer();
    signal?.throwIfAborted();
    check(buffer.byteLength === end - offset);
    const chunk = pending + decoder.decode(buffer);
    let start = 0, lf;
    while ((lf = chunk.indexOf('\n',start)) !== -1) {
      check(lf - start <= LINE);
      consumeLine(chunk.slice(start,lf));
      start = lf + 1;
    }
    pending = chunk.slice(start);
    check(pending.length <= LINE);
    if (state === 'end') check(end === size && !pending);
    offset = end;
    if (offset < size) progress?.(offset / size);
  }
  check(state === 'end' && !pending);
  progress?.(1);
  signal?.throwIfAborted();
  return true;
}
