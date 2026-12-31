// node --test tests/usb_web/sd-backup.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import {inspectSdBackup} from '../../web/sd-backup.mjs';

// Synthetic opaque bytes exercise only the public text and frame layout.
const header = Buffer.concat([Buffer.from('JBK\x05MAX\x01'),Buffer.alloc(24)]);
const record = bytes => bytes.length.toString(16).padStart(3,'0') + ':' + bytes.toString('base64') + '\n';
const frame = size => {
  const bytes = Buffer.alloc(4 + size + 16,0xab);
  bytes.writeUInt32LE(size);
  return bytes;
};
const envelope = body => 'jacceOS encrypted backup JBK5\n' + record(header) + '[ciphertext]\n' + body + '[end]\n';
function archive(...frames) {
  const data = Buffer.concat(frames);
  let encoded = '';
  for (let i=0; i<data.length; i+=3072) encoded += record(data.subarray(i,i+3072));
  return envelope(encoded);
}
const sample = archive(frame(256),frame(0));
const inspect = (data,options) => inspectSdBackup(new Blob([data]),options);

test('accepts a canonical envelope including split lengths, ciphertext and tags',async()=>{
  for (const n of [1,256,3032,3033,3049,3050,3051,3052,3068,3072,16383,16384]) {
    assert.equal(await inspect(archive(frame(n),frame(0))),true);
    assert.equal(await inspect(archive(frame(16384),frame(n),frame(0))),true);
  }
});

test('requires exact outer labels, LF, board and format bytes, and physical EOF',async()=>{
  const variants = [
    '',header,'\ufeff'+sample,sample.replaceAll('\n','\r\n'),sample.replace('JBK5','JBK4'),
    sample.replace('020:','01f:'),sample.replace('020:','020 '),
    sample.replace(record(header),record(header.subarray(0,31))),
    sample.replace(record(header),record(Buffer.concat([header,Buffer.alloc(1)]))),
    sample.replace('[ciphertext]\n',''),sample.replace('[ciphertext]','[preferences]'),
    sample.replace('[end]\n',''),sample.slice(0,-1),sample+'\n',sample+'\0',sample+sample
  ];
  for (let i=0; i<8; i++) {
    const changed = Buffer.from(header);
    changed[i] ^= 1;
    variants.push(sample.replace(record(header),record(changed)));
  }
  for (const data of variants) await assert.rejects(inspect(data));
});

test('rejects noncanonical base64, record lengths, boundaries and padding bits',async()=>{
  const body = Buffer.concat([frame(3072),frame(0)]);
  const large = archive(body);
  const altered = sample.replace('AA=\n','AB=\n');
  assert.notEqual(altered,sample);
  assert.deepEqual(Buffer.from(altered.split('\n')[1].slice(4),'base64'),header);
  for (const data of [
    altered,sample.replace('=\n','\n'),sample.replace('020:','020: '),
    sample.replace('020:','020:\u00a0'),sample.replace('020:','020:\0'),
    large.replace('c00:','C00:'),large.replace('c00:','c01:'),
    large.replace('c00:','000:'),large.replace('c00:','c00:!'),
    envelope(record(body)),envelope(record(body.subarray(0,2048))+record(body.subarray(2048))),
    envelope('000:\n'),envelope('001:AAAA\n'),envelope('A'.repeat(4101)+'\n')
  ]) await assert.rejects(inspect(data));
});

test('requires complete bounded frames and a final empty frame with its own tag',async()=>{
  const data = frame(256), last = frame(0);
  for (const frames of [
    [],[last],[data],[data,last,last],[data,last,data],[data,data,last],
    [frame(16384)],[frame(16385),last],[Buffer.from([0,0,0,128]),last],
    [data.subarray(0,-1),last],[data,last,Buffer.alloc(1)]
  ]) await assert.rejects(inspect(archive(...frames)));
  for (let i=0; i<last.length; i++)
    await assert.rejects(inspect(archive(data,last.subarray(0,i))));
});

test('reads only bounded slices in sequence, with monotonic progress through EOF',async()=>{
  const file = new Blob([archive(...Array(24).fill(frame(16384)),frame(200),frame(0))]);
  const progress = [];
  let cursor = 0;
  const sliced = {
    size:file.size,
    slice(start,end) {
      assert.equal(start,cursor);
      assert.ok(end > start && end <= file.size && end - start <= 65536);
      cursor=end;
      return file.slice(start,end);
    }
  };
  assert.equal(await inspectSdBackup(sliced,{progress:n=>progress.push(n)}),true);
  assert.equal(cursor,file.size);
  assert.equal(progress[0],0);
  assert.equal(progress.at(-1),1);
  assert.ok(progress.length>3 && progress.every((v,i)=>!i || v>progress[i-1]));
});

test('aborts before and after a read, and rejects oversized lines or short reads early',async()=>{
  const controller = new AbortController();
  const options = {signal:controller.signal};
  let reads = 0;
  const file = {
    size:sample.length,
    slice() {
      reads++;
      controller.abort();
      return new Blob([sample]);
    }
  };
  await assert.rejects(inspectSdBackup(file,options),{name:'AbortError'});
  await assert.rejects(inspectSdBackup(file,options),{name:'AbortError'});
  assert.equal(reads,1);
  const progress = [];
  const huge = {
    size:0xffffffff,
    slice(start,end) {
      reads++;
      return new Blob(['A'.repeat(end-start)]);
    }
  };
  await assert.rejects(inspectSdBackup({...huge,size:2 ** 32}));
  assert.equal(reads,1);
  await assert.rejects(inspectSdBackup(huge,{progress:v=>progress.push(v)}));
  assert.equal(reads,2);
  assert.deepEqual(progress,[0]);
  await assert.rejects(inspectSdBackup({size:sample.length+1,slice:()=>new Blob([sample])}));
  await assert.rejects(inspectSdBackup(null));
});
