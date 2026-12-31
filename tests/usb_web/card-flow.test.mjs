import test from 'node:test';
import assert from 'node:assert/strict';
import {CardBackup} from '../../web/installer.mjs';
import {sampleBackup} from './sd-fixture.mjs';

test('only an inspected archive and an explicit confirmation enable the card path',async()=>{
  const card = new CardBackup();
  for (const file of [null, new Blob(), sampleBackup().slice(0,-1)]) {
    await card.inspect(file);
    assert.equal(card.state,'invalid');
    assert.throws(()=>card.accept(true),/sdRequired/);
    assert.equal(card.ready,false);
  }
  await card.inspect(sampleBackup());
  assert.equal(card.state,'checked');
  card.accept('true');
  assert.equal(card.ready,false);
  card.accept(true);
  assert.equal(card.ready,true);
  card.accept(false);
  assert.equal(card.ready,false);
  card.accept(true);
  await card.inspect(sampleBackup());
  assert.equal(card.ready,false);
  card.clear();
  assert.throws(()=>card.accept(true),/sdRequired/);
});

test('skipping the card needs an explicit choice which expires on reset or file selection',async()=>{
  const card = new CardBackup();
  for (const value of [false,null,1,'true',undefined]) {
    card.skip(value);
    assert.equal(card.ready,false);
  }
  card.skip(true);
  assert.equal(card.state,'skipped');
  assert.equal(card.ready,true);
  card.clear();
  assert.equal(card.ready,false);
  card.skip(true);
  await card.inspect(sampleBackup());
  assert.equal(card.ready,false);
});

test('discarded reads cannot authorize or overwrite a later choice',async()=>{
  const card = new CardBackup();
  const sample = sampleBackup();
  for (const next of ['clear','skip','replace']) {
    let finish;
    const pending = new Promise(resolve=>{finish=resolve;});
    const read = card.inspect({size:sample.size,slice:()=>({arrayBuffer:()=>pending})});
    assert.equal(card.state,'reading');
    assert.throws(()=>card.accept(true),/sdRequired/);
    if (next === 'clear') card.clear();
    if (next === 'skip') card.skip(true);
    if (next === 'replace') {
      await card.inspect(sample);
      card.accept(true);
    }
    finish(await sample.arrayBuffer());
    await read;
    assert.equal(card.state,{clear:'empty',skip:'skipped',replace:'accepted'}[next]);
  }
});
