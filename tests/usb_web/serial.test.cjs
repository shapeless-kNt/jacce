// node --test tests/usb_web/serial.test.cjs   (Node 20+, no browser or hardware)
const {test} = require('node:test');
const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const {join} = require('node:path');
const vm = require('node:vm');

const page = readFileSync(join(__dirname, '../../web/index.html'), 'utf8');
assert.match(page, /<script src="\.\/configure-extra\.js"/);
const extra = readFileSync(join(__dirname, '../../web/configure-extra.js'), 'utf8');
assert.match(page, /<script src="\.\/setup-ui\.js"/);
const script = new vm.Script(extra+'\n'+readFileSync(join(__dirname, '../../web/setup-ui.js'), 'utf8'));
const flush = () => new Promise(resolve => setImmediate(resolve));
const target = {usbVendorId: 0x303a, usbProductId: 0x1001};
const ready = 'JACCE-CONFIG/1 READY\r\n';
const review = 'JACCE-CONFIG/1 REVIEW\r\n';
const applied = 'JACCE-CONFIG/1 APPLY-REQUESTED\r\n';
const rrc = '0123456789abcdef0123456789abcdef';
const failure = name => Object.assign(new Error('simulated'), {name});

function fixture(options = {}) {
  const nodes = {}, calls = [], writes = [], timers = new Map(), hooks = {};
  const createElement = tag => ({
    tagName:tag.toUpperCase(), value:'', textContent:'', dataset:{}, children:[],
    set id(id){this._id=id;nodes[id]=this;},get id(){return this._id;},
    appendChild(child){child.parent=this;this.children.push(child);},
    focus(){}, setAttribute(k,v){this[k]=v;}, removeAttribute(k){delete this[k];}
  });
  for (const [markup, tag, id] of page.matchAll(/<(\w+)\b[^>]*?\bid="([\w-]+)"[^>]*>/g)) {
    const n=createElement(tag); n.id=id; n.dataset={it:id,es:id}; n.textContent=id;
    n.hidden = /\shidden\b/.test(markup);
    n['aria-pressed'] = markup.match(/aria-pressed="(\w+)"/)?.[1];
  }
  const headings = [...page.matchAll(/<h1 data-it="([^"]*)" data-es="([^"]*)">([^<]+)<\/h1>/g)]
    .map(([,it,es,textContent])=>({tagName:'H1',dataset:{it,es},textContent}));
  const location = {hash:options.hash ?? '#it'};
  nodes.config.reset=()=>{};
  const document = {createElement,
    documentElement:{}, getElementById:id=>nodes[id],
    querySelector:()=>headings[nodes.firmware.hidden ? 1 : 0],
    querySelectorAll:query=>query==='[data-it]' ? [...headings,nodes.clear,nodes.connect,nodes.send] : []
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
  const navigator = {language:options.language || 'it', serial:options.unsupported ? undefined : {
    async requestPort({filters}){
      calls.push('choose');
      assert.deepEqual({...filters[0]},target);
      if(options.reject)throw failure(options.reject);
      return port;
    }
  }};
  script.runInNewContext({
    document, navigator, window, location, TextEncoder, TextDecoder, AbortController,
    setTimeout(fn,ms){if(ms===350){queueMicrotask(fn);return;}timers.set(fn,ms);return fn;},
    clearTimeout(id){timers.delete(id);}
  });
  if (!options.landing) nodes.openSetup.onclick();
  return {
    nodes, calls, writes, hooks, options, document, location, headings, start:()=>nodes.connect.onclick(),
    stop:()=>nodes.connect.onclick(), submit:()=>nodes.config.onsubmit({preventDefault(){}}),
    input:line=>feed.enqueue(Buffer.from(line)), unplug:()=>feed.close(),
    status:()=>nodes.status.textContent,
    expire(){const timer=[...timers].find(([,delay])=>delay===120000);assert.ok(timer);timer[0]();},
    fill(){
      nodes.port.value='4242';nodes.ifac.value='set';
      nodes.host.value='hub.example.org';nodes.key.value='test-value';
      nodes.network.value='rete';nodes.rrc.value=rrc.toUpperCase();
    },
    closed(){
      assert.equal(readable.locked,false);assert.equal(writable.locked,false);
      assert.equal(nodes.connect.disabled,false);assert.equal(timers.size,0);
    }
  };
}

function expectMode(x, install, lang) {
  const n=x.nodes;
  assert.equal(x.document.documentElement.lang,lang);
  const links={en:'README.md#illustrated-guide',it:'README.it.md#guida-illustrata',es:'README.es.md#guía-ilustrada'};
  assert.equal(n.manual.href,'https://github.com/shapeless-kNt/jacce/blob/main/'+links[lang]);
  for (const id of ['en','it','es']) assert.equal(n[id]['aria-pressed'],String(id===lang));
  assert.equal(n.usbModes.hidden,false);
  assert.equal(n.firmware.hidden,!install);
  assert.equal(n.setup.hidden,install);
  assert.equal(n.openInstaller['aria-pressed'],String(install));
  assert.equal(n.openSetup['aria-pressed'],String(!install));
  assert.equal(x.document.title,'jacceOS · '+x.headings[install ? 0 : 1].dataset[lang]);
}

test('the first paint shows installation before any scripts load',()=>{
  assert.match(page,/<html lang="en" /);
  assert.match(page,/<button id="en" [^>]+aria-pressed="true">EN<\/button>/);
  assert.match(page,/<h1 data-it="Installazione USB" data-es="Instalación USB">USB installation<\/h1>/);
  assert.match(page,/<main id="firmware">/);
  assert.match(page,/<main id="setup" hidden>/);
  assert.match(page,/aria-controls="firmware" aria-pressed="true" id="openInstaller"/);
  assert.match(page,/aria-controls="setup" aria-pressed="false" id="openSetup"/);
  const css=readFileSync(join(__dirname,'../../web/usb.css'),'utf8');
  assert.match(css,/\[hidden\]\s*\{\s*display:\s*none\s*!important/);
});

test('entry, reload and history restore show installation in each language without opening USB',async()=>{
  for(const [hash,language,lang] of [
    ['#it','es','it'],['#en','it','en'],['#es','en','es'],['#ES','it','es'],
    ['','en-US','en'],['','it-IT','en'],['','es-ES','en'],['#setup','es-ES','en'],['#config','de','en']
  ]) {
    const options={hash,language,landing:true};
    const x=fixture(options), n=x.nodes;
    expectMode(x,true,lang);
    await x.start();
    assert.deepEqual(x.calls,[]);
    n.openSetup.onclick();
    expectMode(x,false,lang);
    x.hooks.pageshow({persisted:false});
    expectMode(x,false,lang);
    expectMode(fixture(options),true,lang);
    x.hooks.pageshow({persisted:true});
    expectMode(x,true,lang);
    n.configureNext.onclick();
    expectMode(x,false,lang);
    x.hooks.pagehide();
    expectMode(x,true,lang);
    assert.deepEqual(x.calls,[]);
  }
});

test('explicit setup survives language buttons, URL navigation reopens install and USB locks take priority',async()=>{
  const x=fixture({landing:true}), n=x.nodes;
  n.openSetup.onclick();
  n.device_name.value='Draft';
  n.en.onclick();
  expectMode(x,false,'en');
  x.location.hash='';x.hooks.hashchange();
  expectMode(x,true,'en');
  x.location.hash='#es';x.hooks.hashchange();
  expectMode(x,true,'es');
  n.openSetup.disabled=true;
  n.openSetup.onclick();n.configureNext.onclick();
  expectMode(x,true,'es');
  n.openSetup.disabled=false;
  n.openSetup.onclick();
  assert.equal(n.device_name.value,'Draft');
  const done=x.start();await flush();
  n.openInstaller.onclick();
  x.location.hash='#it';x.hooks.hashchange();
  expectMode(x,false,'it');
  x.hooks.pagehide();x.hooks.pageshow({persisted:true});
  await done;
  expectMode(x,true,'it');
  assert.deepEqual(x.calls,['choose','open','close']);
  x.closed();
});

test('USB prompts and restore instructions use the current device menus in all languages',async()=>{
  const installer=readFileSync(join(__dirname, '../../web/install-ui.mjs'),'utf8');
  for (const [lang,usb,action,backup,create,restore] of [
    ['en','Settings → Connections → USB','Configure from computer','Settings → Device → Backup & restore','Create backup','Restore backup'],
    ['it','Impostazioni → Connessioni → USB','Configura dal computer','Impostazioni → Dispositivo → Backup e ripristino','Crea backup','Ripristina backup'],
    ['es','Ajustes → Conexiones → USB','Configurar desde el ordenador','Ajustes → Dispositivo → Copia y restauración','Crear copia','Restaurar copia']
  ]) {
    const x=fixture({hash:'#'+lang}), done=x.start();
    await flush();
    assert.ok(x.status().includes(usb) && x.status().includes(action),lang);
    assert.ok(page.includes(usb) && page.includes(action),lang);
    assert.ok(page.replaceAll('&amp;','&').includes(backup+' → '+create),lang);
    assert.ok(installer.includes(backup+' → '+restore),lang);
    x.stop(); await done;
    assert.equal(x.writes.length,0);
    x.closed();
  }
});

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

test('standalone settings keep unrelated radio configuration, valid zero values and all three languages',async()=>{
  const x=fixture();
  const n=x.nodes;
  assert.equal(n.changed.textContent,'0');
  assert.equal(n.fields.children.filter(el=>el.tagName==='DETAILS').length,12);
  n.audio_volume.value='0'; n.gravity_wifi.value='-2147483648'; n.lte_mode.value='3';
  n.energy_profile.value='2'; n.language.value='0'; n.step_counter.value='0'; n.lte_data.value='2';
  n.config.oninput({target:n.lte_mode});
  assert.equal(n.changed.textContent,'7');
  for(const [lang,expected] of [['es','Perfil de energía'],['en','Power profile'],['it','Profilo energetico']]){
    n[lang].onclick();
    assert.equal(n.energy_profile.parent.children[0].textContent,expected);
    assert.equal(n.language.value,'0');
  }
  const done=x.start();await flush();x.input(ready);await flush();
  x.submit();await flush();
  const text=Buffer.concat(x.writes).toString();
  assert.equal(text,'JACCE-CONFIG/1\nlte_mode=3\nlte_data=2\ngravity_wifi=-2147483648\nenergy_profile=2\nstep_counter=0\nlanguage=0\naudio_volume=0\n.\n');
  assert.equal(n.changed.textContent,'0');
  x.input(review+applied);await done;x.closed();
});

test('static IPv4, IFAC and SSID are checked before any write, even with no TCP hub',async()=>{
  const x=fixture(),n=x.nodes,done=x.start();await flush();x.input(ready);await flush();
  n.wifi_ssid.value='Rete 1'; n.wifi_password.value='12345678';
  n.wifi_ip.value='static';n.wifi_address.value='192.168.9.4';n.wifi_gateway.value='192.168.10.1';
  n.wifi_mask.value='255.255.255.0';n.wifi_dns.value='192.168.9.1';
  x.submit();await flush();assert.equal(n.wifi_gateway['aria-invalid'],'true');assert.equal(x.writes.length,0);
  n.wifi_gateway.value='192.168.9.1'; n.lora_ifac.value='set'; n.lora_ifac_passphrase.value='abc=123';
  n.ifac.value='clear';
  x.submit();await flush();
  const text=Buffer.concat(x.writes).toString();
  assert.match(text,/wifi_ssid=Rete 1\nwifi_password=12345678\nwifi_address=192.168.9.4\n/);
  assert.match(text,/wifi_dns=192.168.9.1\nhub_ifac_name=\nhub_ifac_passphrase=\nlora_ifac_name=\nlora_ifac_passphrase=abc=123\n/);
  assert.doesNotMatch(text,/hub_host|lora_power/);
  assert.equal(n.wifi_password.value,'');assert.equal(n.lora_ifac_passphrase.value,'');
  x.input(review+applied);await done;x.closed();
});

test('hidden values are omitted and secrets are dropped when dependent options change',async()=>{
  const x=fixture(),n=x.nodes,done=x.start();await flush();x.input(ready);await flush();
  n.wifi_ssid.value='Open';n.wifi_password.value='forget-me';n.wifi_security.value='open';
  n.lte_data.value='1';n.lte_mode.value='2';n.lte_sync_min.value='30';
  n.wifi_address.value='10.1.1.1';n.key.value='old passphrase';
  x.submit();await flush();
  const text=Buffer.concat(x.writes).toString();
  assert.equal(text,'JACCE-CONFIG/1\nwifi_ssid=Open\nwifi_password=\nlte_mode=2\n.\n');
  assert.equal(n.wifi_password.value,'');assert.equal(n.key.value,'');
  x.input(review+applied);await done;x.closed();
});

test('invalid inputs never reach serial and error focus opens the affected group',async()=>{
  const x=fixture(),n=x.nodes,done=x.start();await flush();x.input(ready);await flush();
  for(const [name,value] of [['wifi_ssid','á'.repeat(17)],['gravity_wifi','2147483648'],['gravity_lora','1.2'],
    ['emergency_contact','112'],['ntp_server','127.0.0.1'],['device_name','d\nwifi_on=1'],
    ['device_name','a\u202eb'],['device_name','t'.repeat(17)],['audio_volume','101'],['energy_profile','-1'],
    ['rrc','0'.repeat(32)],['port','65536'],['host','test.org:123']]){
    n[name].value=value;x.submit();
    assert.equal(n[name]['aria-invalid'],'true',name);assert.equal(n[name].parent.parent.parent.open,true);
    assert.equal(x.writes.length,0);n.clear.onclick();
  }
  assert.equal(n.usb_password,undefined);assert.equal(n.usb_default,undefined);
  n.wifi_password.value='clear-on-close';n.lora_ifac.value='set';n.lora_ifac_passphrase.value='clear-on-close';
  x.stop();await done;x.closed();
  assert.equal(n.wifi_password.value,'');assert.equal(n.lora_ifac_passphrase.value,'');
});

test('offline format check neither requests the port nor clears the draft',()=>{
  const x=fixture(),n=x.nodes;
  n.device_name.value='Name';
  n.wifi_ssid.value='Example';
  n.checkSettings.onclick();
  assert.equal(n.wifi_password['aria-invalid'],'true');
  n.wifi_password.value='12345678';
  n.checkSettings.onclick();
  assert.deepEqual(x.calls,[]);
  assert.equal(x.writes.length,0);
  assert.match(x.status(),/corretto/);
  assert.equal(n.wifi_password.value,'12345678');
  n.clear.onclick();assert.equal(n.wifi_password.value,'');
});
