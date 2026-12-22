// node --test tests/usb_web/serial.test.cjs   (Node 20+, no browser or hardware)
const {test} = require('node:test');
const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const {join} = require('node:path');
const vm = require('node:vm');

const page = readFileSync(join(__dirname, '../../web/index.html'), 'utf8');
const script = new vm.Script(page.match(/<script>([\s\S]+?)<\/script>/)[1]);
const flush = () => new Promise(resolve => setImmediate(resolve));
const target = {usbVendorId: 0x303a, usbProductId: 0x1001};
const ready = 'JACCE-CONFIG/1 READY\r\n';
const review = 'JACCE-CONFIG/1 REVIEW\r\n';
const applied = 'JACCE-CONFIG/1 APPLY-REQUESTED\r\n';
const rrc = '0123456789abcdef0123456789abcdef';
const failure = name => Object.assign(new Error('simulated'), {name});

function fixture(options = {}) {
  const nodes = {}, calls = [], writes = [], timers = new Map(), hooks = {};
  for (const [, tag, id] of page.matchAll(/<(\w+)\b[^>]*?\bid="([\w-]+)"/g)) {
    nodes[id] = {
      tagName:tag.toUpperCase(), value:'', textContent:id,
      dataset:{it:id,en:id}, focus(){}, setAttribute(k,v){this[k]=v;}, removeAttribute(k){delete this[k];}
    };
  }
  nodes.config.elements = Object.values(nodes);
  nodes.config.reset = () => {
    for (const el of nodes.config.elements) if (el.tagName==='INPUT') el.value='';
    nodes.port.value='4242';
    nodes.ifac.checked=true;
    nodes.lora.checked=false;
  };
  nodes.config.reset();
  const document = {
    documentElement:{}, getElementById:id=>nodes[id], querySelector:()=>({textContent:'USB'}),
    querySelectorAll:query=>query==='[data-en]' ? [nodes.clear,nodes.connect,nodes.send] : []
  };
  const window = {isSecureContext:!options.insecure, addEventListener:(key,handler)=>{hooks[key]=handler;}};
  window.top = options.embedded ? {} : window;
  let feed;
  const readable = new ReadableStream({start(controller){feed=controller;}});
  const writable = new WritableStream({
    write(bytes){if(options.writeError)throw failure('NetworkError');writes.push(Buffer.from(bytes));}
  });
  const port = {
    getInfo(){return options.info || target;}, readable, writable,
    async open(config){calls.push('open');assert.equal(config.baudRate,115200);if(options.busy)throw failure('NetworkError');},
    async setSignals(){if(options.noSignals)throw failure('NotSupportedError');},
    async close(){calls.push('close');}
  };
  const navigator = {language:'it', serial:options.unsupported ? undefined : {
    async requestPort({filters}){
      calls.push('choose');
      assert.deepEqual({...filters[0]},target);
      if(options.reject)throw failure(options.reject);
      return port;
    }
  }};
  script.runInNewContext({
    document, navigator, window, location:{hash:'#it'}, TextEncoder, TextDecoder, AbortController,
    setTimeout(fn,ms){if(ms===350){queueMicrotask(fn);return;}timers.set(fn,ms);return fn;},
    clearTimeout(id){timers.delete(id);}
  });
  return {
    nodes, calls, writes, hooks, options, start:()=>nodes.connect.onclick(),
    stop:()=>nodes.connect.onclick(), submit:()=>nodes.config.onsubmit({preventDefault(){}}),
    input:line=>feed.enqueue(Buffer.from(line)), unplug:()=>feed.close(),
    status:()=>nodes.status.textContent,
    expire(){const timer=[...timers].find(([,delay])=>delay===120000);assert.ok(timer);timer[0]();},
    fill(){
      nodes.host.value='hub.example.org';nodes.key.value='test-value';
      nodes.network.value='rete';nodes.rrc.value=rrc.toUpperCase();
    },
    closed(){
      assert.equal(readable.locked,false);assert.equal(writable.locked,false);
      assert.equal(nodes.connect.disabled,false);assert.equal(timers.size,0);
    }
  };
}

test('empty form opens chooser in click, no write before READY and explicit submit',async()=>{
  const x=fixture(), done=x.start();
  assert.deepEqual(x.calls,['choose']);
  await flush();
  x.fill();x.submit();assert.equal(x.writes.length,0);
  x.input('[boot] example\nJACCE-CON');x.input('FIG/1 READY\r\n');
  await flush();
  assert.equal(x.nodes.send.disabled,false);assert.equal(x.writes.length,0);
  x.submit();x.submit();await flush();
  assert.equal(x.nodes.key.value,'');
  assert.equal(Buffer.concat(x.writes).toString(),
    'JACCE-CONFIG/1\nhub_host=hub.example.org\nhub_port=4242\nhub_ifac_name=rete\nhub_ifac_passphrase=test-value\nrrc_hub='+rrc+'\n.\n');
  assert.ok(x.writes.every(chunk=>chunk.length<=96));
  x.input(review);await flush();assert.match(x.status(),/Applica/);
  x.input(applied);await done;
  assert.match(x.status(),/accettato/);assert.deepEqual(x.calls,['choose','open','close']);x.closed();
});

test('cancelled chooser retains editable fields and permits immediate retry',async()=>{
  const x=fixture({reject:'NotFoundError'});x.fill();await x.start();
  assert.match(x.status(),/Nessuna porta/);assert.equal(x.nodes.host.value,'hub.example.org');
  x.options.reject=null;
  const done=x.start();await flush();x.stop();await done;
  assert.equal(x.nodes.key.value,'');assert.equal(x.writes.length,0);x.closed();
});

test('no serial access in unsupported, insecure or embedded contexts',async()=>{
  for(const key of ['unsupported','insecure','embedded']){
    const x=fixture({[key]:true});
    assert.equal(x.nodes.connect.disabled,true);await x.start();
    assert.deepEqual(x.calls,[]);assert.match(x.status(),/Web Serial/);
  }
});

test('permission denied, busy port and mismatched USB IDs give distinct feedback',async()=>{
  for(const [opt,message] of [[{reject:'SecurityError'},/blocca/],[{busy:true},/monitor/],[{info:{}},/corrisponde/]]){
    const x=fixture(opt);await x.start();assert.match(x.status(),message);
    assert.equal(x.writes.length,0);if(opt.info)assert.deepEqual(x.calls,['choose']);x.closed();
  }
});

test('missing READY, session expiry, disconnect and unexpected confirmation close the port',async()=>{
  for(const event of ['wait','expired','disconnect','order','invalid','hide']){
    const x=fixture({noSignals:true}),done=x.start();await flush();x.fill();
    if(event==='wait')x.expire();
    if(event==='expired'){x.input(ready);await flush();x.expire();}
    if(event==='disconnect')x.unplug();
    if(event==='order')x.input(applied);
    if(event==='invalid')x.input('JACCE-CONFIG/1 INVALID\r\n');
    if(event==='hide')x.hooks.pagehide();
    await done;
    assert.doesNotMatch(x.status(),/accettato/);
    assert.equal(x.nodes.key.value,'');assert.equal(x.writes.length,0);
    assert.equal(x.calls.at(-1),'close');x.closed();
  }
});

test('validation runs before writing and handles UTF-8 byte limit',async()=>{
  const x=fixture(),done=x.start();await flush();x.input(ready);await flush();
  x.submit();assert.equal(x.nodes.host['aria-invalid'],'true');
  x.fill();x.nodes.rrc.value='0'.repeat(32);x.submit();
  assert.equal(x.nodes.rrc['aria-invalid'],'true');assert.equal(x.writes.length,0);
  x.fill();x.nodes.key.value='è'.repeat(32);x.submit();
  assert.equal(x.nodes.key['aria-invalid'],'true');assert.equal(x.writes.length,0);
  x.stop();await done;x.closed();
});

test('write failure cannot leave controls locked or report success',async()=>{
  const x=fixture({writeError:true}),done=x.start();await flush();
  x.input(ready);await flush();x.fill();x.submit();await done;
  assert.match(x.status(),/persa/);assert.equal(x.nodes.key.value,'');x.closed();
});
