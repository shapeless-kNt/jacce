// JACCE-CONFIG/1 is write-only. Empty values are omitted unless the user
// explicitly requests an open network or removal of one interface's IFAC.
(() => {
  'use strict';
  const keep = 'Mantieni|Keep current|Conservar';
  const onOff = ['Disattivato|Off|Desactivado', 'Attivato|On|Activado'];
  const keys = ['Indietro|Back|Atrás', 'Home e app|Home and apps|Inicio y apps', 'Azione principale|Main action|Acción principal',
    'Pagina giù|Page down|Página abajo', 'Pagina su|Page up|Página arriba', 'LXMF',
    'Nodo LXMF|LXMF node|Nodo LXMF', 'Sincronizza|Sync now|Sincronizar', 'Blocca|Lock|Bloquear',
    'Nota vocale|Voice note|Nota de voz', 'Nessuna|None|Ninguna'];
  const ifac = {'set':'Imposta|Set|Configurar', 'clear':'Rimuovi|Remove|Eliminar'};
  const ifacName = 'Nome rete IFAC|IFAC network name|Nombre de red IFAC';
  const ifacKey = 'Chiave IFAC|IFAC passphrase|Clave IFAC';
  const ifacHint = 'Fino a 63 byte per campo. Compila almeno uno dei due.|Up to 63 bytes per field. Fill in at least one.|Hasta 63 bytes por campo. Completa al menos uno.';
  const digits = 'Inserisci 32 cifre esadecimali diverse da tutti zeri.|Enter 32 hexadecimal digits, not all zero.|Introduce 32 dígitos hexadecimales, al menos uno distinto de cero.';
  const names = 'Fino a 16 caratteri e 32 byte per nome.|Up to 16 characters and 32 bytes per name.|Hasta 16 caracteres y 32 bytes por nombre.';
  const gravity = 'Numero intero da −2147483648 a 2147483647. Il valore neutro è 0.|Whole number from −2147483648 to 2147483647. The neutral value is 0.|Número entero entre −2147483648 y 2147483647. El valor neutro es 0.';
  const groups = [
    ['Wi-Fi', [
      ['wifi_on','Wi-Fi',onOff],
      ['wifi_ssid','Nome rete (SSID)|Network name (SSID)|Nombre de red (SSID)','text',
        'Una rete per invio, fino a 32 byte. Sostituisce le impostazioni dello stesso SSID e lo porta in cima alla lista. Oltre otto reti, esclude l’ultima.|One network per transfer, up to 32 bytes. This replaces any saved settings for this SSID and puts it first. Only the first eight networks are kept.|Una red por envío, hasta 32 bytes. Sustituye la configuración de ese SSID y lo coloca en primer lugar. Solo se conservan las primeras ocho redes.'],
      ['wifi_security','Accesso alla rete|Network access|Acceso a la red', {pw:'Con password|Password|Con contraseña',open:'Rete aperta|Open network|Red abierta'},'',null,'pw'],
      ['wifi_password','Password Wi-Fi|Wi-Fi password|Contraseña Wi-Fi','password',
        'Da 8 a 63 byte. La password è salvata sul MAX senza cifratura.|8 to 63 bytes. The MAX stores this password without encryption.|De 8 a 63 bytes. El MAX guarda esta contraseña sin cifrar.', ['wifi_security','pw']],
      ['wifi_ip','Indirizzo IP|IP address|Dirección IP',{auto:'Automatico (DHCP)|Automatic (DHCP)|Automático (DHCP)',static:'IPv4 statico|Static IPv4|IPv4 estática'},'',null,'auto'],
      ['wifi_address','IPv4','text','',['wifi_ip','static']],
      ['wifi_mask','Maschera di rete|Subnet mask|Máscara de subred','text','255.255.255.0',['wifi_ip','static']],
      ['wifi_gateway','Gateway|Gateway|Puerta de enlace','text','',['wifi_ip','static']],
      ['wifi_dns','DNS 1','text','',['wifi_ip','static']],
      ['wifi_dns2','DNS 2 (facoltativo)|DNS 2 (optional)|DNS 2 (opcional)','text','',['wifi_ip','static']]
    ]],
    ['LTE e priorità di rete|LTE and network priority|LTE y prioridad de red', [
      ['lte_mode','Modalità LTE|LTE mode|Modo LTE',['LTE off','LTE data','LTE voice','LTE v+d'],
        'Per ricevere chiamate e SMS seleziona LTE voice oppure LTE v+d. In LTE data restano attivi solo i dati.|For calls and SMS, use LTE voice or LTE v+d. LTE data only enables data service.|Para llamadas y SMS usa LTE voice o LTE v+d. LTE data solo activa los datos.'],
      ['lte_data','Dati mobili|Mobile data|Datos móviles',{1:'Su richiesta|On demand|Bajo demanda',2:'Sempre attivi|Always on|Siempre activos'},'',['lte_mode','1','3']],
      ['lte_sync_min','Sincronizzazione a intervalli|Timed sync|Sincronización periódica',{0:onOff[0],15:'15 min',30:'30 min',60:'1 h',120:'2 h'},
        'Vale per i dati su richiesta.|Applies to on-demand data.|Se aplica a los datos bajo demanda.', ['lte_data','1']],
      ['uplink_priority','Priorità IP|IP priority|Prioridad IP',['Wi-Fi, poi LTE|Wi-Fi, then LTE|Wi-Fi, luego LTE','LTE, poi Wi-Fi|LTE, then Wi-Fi|LTE, luego Wi-Fi','Solo Wi-Fi|Wi-Fi only|Solo Wi-Fi','Solo LTE|LTE only|Solo LTE']],
      ['radio_silence','Silenzio radio|Radio silence|Silencio de radio',onOff,
        'Ha la precedenza sulle singole radio. Blocca le trasmissioni LoRa e spegne Wi-Fi e modem.|Overrides individual radios. Stops LoRa transmissions and turns off Wi-Fi and the modem.|Tiene prioridad sobre las radios. Detiene la transmisión LoRa y apaga el Wi-Fi y el módem.']
    ]],
    ['Reticulum e chat RRC|Reticulum and RRC chat|Reticulum y chat RRC', [
      ['host','Hub TCP','text','Nome host o IPv4 senza porta. Per cambiare la sola porta basta compilare il campo successivo.|Hostname or IPv4 without the port. To change only the port, fill in just the next field.|Nombre de host o IPv4 sin puerto. Para cambiar solo el puerto, rellena únicamente el campo siguiente.'],
      ['port','Porta TCP|TCP port|Puerto TCP','numeric','1 – 65535'],
      ['ifac','IFAC · TCP',ifac],
      ['network',ifacName,'text',ifacHint,['ifac','set']],
      ['key',ifacKey,'password','',['ifac','set']],
      ['rrc','Destinazione RRC|RRC destination|Destino RRC','text',
        'Indirizzo del servizio RRC di 32 cifre esadecimali, distinto dall’identità dell’hub TCP.|The 32-digit hexadecimal RRC service address is distinct from the TCP hub identity.|La dirección del servicio RRC consta de 32 dígitos hexadecimales y es distinta de la identidad del hub TCP.'],
      ['announce_min','Intervallo annunci|Announce interval|Intervalo de anuncios',{0:onOff[0],30:'30 min',60:'1 h',120:'2 h',180:'3 h',360:'6 h'}],
      ['propagation','Usa nodo di propagazione|Use a propagation node|Usar nodo de propagación',onOff],
      ['stamps_enforced','Richiedi francobolli LXMF|Require LXMF stamps|Exigir sellos LXMF',onOff],
      ['ratchets_enforced','Richiedi ratchet|Require ratchets|Exigir ratchets',onOff]
    ]],
    ['LoRa', [
      ['lora_power','Radio',onOff,'Collega prima l’antenna e verifica la potenza consentita nella tua zona.|Connect the antenna first and check permitted power in your area.|Conecta primero la antena y comprueba la potencia permitida en tu zona.'],
      ['lora_tx','Trasmissione|Transmit|Transmisión',onOff],
      ['lora_tx_power_dbm','Potenza di trasmissione|Transmit power|Potencia de transmisión',{10:'10 dBm',14:'14 dBm',17:'17 dBm',20:'20 dBm',22:'22 dBm'}],
      ['lora_ifac','IFAC · LoRa',ifac],
      ['lora_ifac_name',ifacName,'text',ifacHint,['lora_ifac','set']],
      ['lora_ifac_passphrase',ifacKey,'password','',['lora_ifac','set']]
    ]],
    ['Gravity · Reticulum', [
      ['gravity_wifi','TCP · Wi-Fi','text',gravity],
      ['gravity_lte','TCP · LTE','text'],
      ['gravity_lora','LoRa','text']
    ]],
    ['Nomi e dispositivi vicini|Names and nearby devices|Nombres y dispositivos cercanos', [
      ['device_name','Nome dispositivo|Device name|Nombre del dispositivo','text',names],
      ['lxmf_name','Nome LXMF|LXMF name|Nombre LXMF','text'],
      ['rrc_name','Soprannome RRC|RRC nickname|Apodo RRC','text'],
      ['espnow_name','Nome ESP-NOW|ESP-NOW name|Nombre ESP-NOW','text'],
      ['bt_name','Nome Bluetooth|Bluetooth name|Nombre Bluetooth','text'],
      ['bluetooth_on','Bluetooth',onOff]
    ]],
    ['Energia e sensori|Energy and sensors|Energía y sensores', [
      ['energy_profile','Profilo energetico|Power profile|Perfil de energía',['Prestazioni|Performance|Rendimiento','Bilanciato|Balanced|Equilibrado','Massimo risparmio|Maximum savings|Ahorro máximo'],
        'I profili mantengono attive le radio selezionate.|Profiles keep the selected radios on.|Los perfiles mantienen activas las radios seleccionadas.'],
      ['step_counter','Contapassi|Step counter|Podómetro',onOff],
      ['motion_wake','Risveglio con movimento|Motion wake|Activar con movimiento',onOff],
      ['gnss_on','GNSS',onOff],
      ['power_log','Registro consumi|Power log|Registro de consumo',onOff]
    ]],
    ['Schermo, lingua e blocco|Display, language and lock|Pantalla, idioma y bloqueo', [
      ['language','Lingua del MAX|MAX language|Idioma del MAX',['English','Italiano','Español']],
      ['font_pack','Carattere|Font family|Familia tipográfica',['Open Sans','Atkinson','DejaVu Mono','ProgCleanCo']],
      ['font_size','Dimensione testo|Text size|Tamaño del texto',['Compatto|Compact|Compacto','Standard|Standard|Estándar','Grande|Large|Grande']],
      ['wallpaper','Sfondo|Wallpaper|Fondo de pantalla',['jacceOS','Antenna parabolica|Radio dish|Antena parabólica','Cyberdeck']],
      ['display_inverted','Inverti colori|Invert colors|Invertir colores',onOff],
      ['show_shortcuts','Mostra scorciatoie|Show shortcuts|Mostrar atajos',onOff],
      ['auto_lock_s','Blocco automatico|Auto-lock|Bloqueo automático',{30:'30 s',60:'1 min',300:'5 min'}],
      ['frontlight','Luce schermo|Front light|Luz frontal',[onOff[0],'Bassa|Low|Baja','Media|Medium|Media','Alta|High|Alta']],
      ['kbd_backlight','Luce tastiera|Keyboard light|Luz del teclado',onOff]
    ]],
    ['Avvisi, audio e vibrazione|Alerts, sound and vibration|Avisos, sonido y vibración', [
      ['lock_preview','Home e blocco|Home and lock screen|Inicio y bloqueo',['Nessuna icona|No icons|Sin iconos','Contatori|Counts|Contadores','Contatori e testo|Counts and text|Contadores y texto'],
        'Il testo sarà visibile anche senza PIN.|Message text will be visible without a PIN.|El texto de los mensajes será visible sin PIN.'],
      ['banners','Banner messaggi|Message banners|Avisos de mensajes',onOff],
      ['audio_volume','Volume (%)|Volume (%)|Volumen (%)','numeric','0 – 100'],
      ['mute_audio','Audio silenzioso|Mute audio|Silenciar audio',onOff],
      ['vibration_on','Vibrazione|Vibration|Vibración',onOff],
      ['key_sound','Suono tasti|Key sound|Sonido de teclas',onOff],
      ['touch_feedback','Risposta al tocco|Touch feedback|Respuesta táctil',onOff],
      ['mic','Microfono note vocali|Voice note microphone|Micrófono de notas de voz',onOff]
    ]],
    ['Tasti|Keys|Teclas', [
      ['side_action','Tasto laterale|Side button|Botón lateral',['Blocco e PIN|Lock and PIN|Bloqueo y PIN',keys[1],keys[10]]],
      ['key_left','Sinistra (cuore)|Left (heart)|Izquierda (corazón)',keys],
      ['key_center','Centro (cerchio)|Center (circle)|Centro (círculo)',keys],
      ['key_right','Destra (invio)|Right (send)|Derecha (enviar)',keys]
    ]],
    ['Ora e fuso orario|Clock and time zone|Hora y zona horaria', [
      ['timezone','Fuso orario|Time zone|Zona horaria',{10:'Roma · Europa centrale|Rome · Central Europe|Roma · Europa central',9:'Londra|London|Londres',6:'New York|New York|Nueva York',2:'Los Angeles|Los Angeles|Los Ángeles',17:'Singapore|Singapore|Singapur',18:'Tokyo|Tokyo|Tokio',19:'Sydney|Sydney|Sídney'}],
      ['ntp_enabled','Ora automatica (NTP)|Automatic time (NTP)|Hora automática (NTP)',onOff],
      ['ntp_server','Server NTP|NTP server|Servidor NTP','text']
    ]],
    ['Contatti per cadute|Fall alert contacts|Contactos para caídas', [
      ['emergency_contact','Numero SMS|SMS number|Número SMS','tel',
        'Prima disattiva gli avvisi di caduta sul MAX. Inserisci da 6 a 15 cifre con prefisso internazionale facoltativo. Controlla i destinatari e riattiva gli avvisi sul dispositivo.|Disable fall alerts on the MAX first. Enter 6–15 digits with an optional country code. Verify recipients and re-enable alerts on the device.|Primero desactiva los avisos de caídas en el MAX. Introduce entre 6 y 15 dígitos con prefijo internacional opcional. Comprueba los destinatarios y vuelve a activar los avisos en el dispositivo.'],
      ['emergency_lxmf','Destinazione LXMF|LXMF destination|Destino LXMF','text',digits]
    ]]
  ];


  const tooBig = 'Configurazione troppo lunga. Dividi le modifiche in due invii.|Settings are too long. Split them into two transfers.|La configuración es demasiado larga. Divide los cambios en dos envíos.';
  const invalidWifi = 'Inserisci un IPv4 valido. Indirizzo e gateway devono essere distinti e nella stessa sottorete.|Enter a valid IPv4 address. Address and gateway must be different and on the same subnet.|Introduce una IPv4 válida. La dirección y la puerta de enlace deben ser distintas y de la misma subred.';
  const invalidHost = 'Inserisci un nome host o un IPv4 valido, senza porta.|Enter a valid hostname or IPv4, without a port.|Introduce un nombre de host o una IPv4 válidos, sin puerto.';
  const invalidValue = 'Controlla questo valore.|Check this value.|Comprueba este valor.';
  const encoder = new TextEncoder();
  const validText = s => !/[\x00-\x1f\x7f-\x9f\u2028-\u202e\u2066-\u2069]/.test(s);
  function byteCount(s) {
    const data = encoder.encode(s);
    const count = data.length;
    data.fill(0);
    return count;
  }
  function ip(text, mask=false) {
    const parts = text.split('.');
    if (parts.length !== 4 || parts.some(p=>!/^(0|[1-9]\d{0,2})$/.test(p) || +p>255)) return null;
    if (!mask && (+parts[0]===0 || +parts[0]===127 || +parts[0]>=224)) return null;
    return parts.reduce((v,p)=>v*256+Number(p),0);
  }
  function host(text) {
    if (/^[0-9.]+$/.test(text)) return ip(text)!==null;
    return text.length<=253 && text.split('.').every(p=>/^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/i.test(p));
  }

  window.createPreferences = (fields, changed) => {
    const refs = new Map(), labels = [], panels = [];
    let lang = 0, error = null;
    const say = s => s.split('|')[lang] ?? s.split('|')[0];
    const value = id => refs.get(id).input.value;

    function node(tag, parent, text) {
      const item = document.createElement(tag);
      if (text) labels.push([item,text]);
      parent.appendChild(item);
      return item;
    }
    for (const [title,group] of groups) {
      const panel = node('details',fields);
      const summary = node('summary',panel);
      node('span',summary,title);
      const badge = node('span',summary);
      badge.className = 'num';
      const box = node('div',panel);
      box.className = 'grid';
      panels.push({panel,badge,group});
      for (const [id,label,kind,hint,dependency,initial] of group) {
        const holder = node('label',box);
        node('span',holder,label);
        const select = typeof kind !== 'string';
        const input = node(select?'select':'input',holder);
        input.id = id;
        input.autocomplete = 'off';
        if (select) {
          const options = initial ? Object.entries(kind) : [['',keep],...Object.entries(kind)];
          for(const [k,text] of options) {
            const option = node('option',input,text);
            option.value = k;
            option.defaultSelected = (initial || '') === k;
          }
          input.value = initial || '';
        } else {
          input.type = kind==='password'?'password':'text';
          input.spellcheck = false;
          input.autocapitalize = 'off';
          if (kind==='numeric' || kind==='tel') input.inputMode = kind;
        }
        if (hint) node('small',holder,hint);
        refs.set(id,{panel,holder,input,dependency,initial:initial||'',kind});
      }
    }
    const errorNote = node('small',fields);
    errorNote.id = 'field-error';
    errorNote.setAttribute('role','alert');
    errorNote.hidden = true;

    function translate(index) {
      lang = index;
      for(const [el,text] of labels) el.textContent = say(text);
      if (error) errorNote.textContent=say(error.reason);
    }
    function clearError() {
      if(!error) return;
      error.input.removeAttribute('aria-invalid');
      error.input.removeAttribute('aria-describedby');
      errorNote.hidden = true;
      error = null;
    }
    function invalid(id,reason=invalidValue) {
      const {holder,panel,input} = refs.get(id);
      error = {input,reason};
      errorNote.textContent=say(reason);
      errorNote.hidden=false;
      holder.appendChild(errorNote);
      panel.open = true;
      input.setAttribute('aria-invalid','true');
      input.setAttribute('aria-describedby',errorNote.id);
      input.focus();
      return null;
    }
    function sync() {
      clearError();
      let total = 0;
      for(const {badge,group} of panels) {
        let n = 0;
        for(const [id] of group) {
          const {input,holder,initial,dependency} = refs.get(id);
          const hidden = dependency && (refs.get(dependency[0]).holder.hidden ||
             !dependency.slice(1).includes(value(dependency[0])));
          holder.hidden = !!hidden;
          input.disabled = !!hidden;
          if(hidden && input.type==='password') input.value='';
          if(!hidden && initial!==input.value) ++n;
        }
        badge.textContent = n ? String(n) : '';
        badge.hidden = !n;
        total += n;
      }
      changed.textContent = String(total);
    }
    function reset() {
      for (const {input,initial} of refs.values()) input.value = initial;
      sync();
    }
    function scrub() {
      for (const {input} of refs.values()) if (input.type==='password') input.value='';
      sync();
    }
    function frame(protocol) {
      sync();
      const lines = [];
      const add = (k,v) => lines.push(k+'='+v);
      // Validate every visible input before composing a byte stream, including
      // select values. Never submit stale values from hidden dependent fields.
      for (const [id,{input,holder,kind}] of refs) {
        if(holder.hidden) continue;
        const v=input.value;
        if(!validText(v) || (typeof kind !== 'string' && v && !Object.hasOwn(kind,v)))return invalid(id);
      }
      const ssid=value('wifi_ssid');
      const open=value('wifi_security')==='open';
      const manual=value('wifi_ip')==='static';
      const password=value('wifi_password');
      if(ssid || open || password || manual) {
        if(!ssid || byteCount(ssid)>32) return invalid('wifi_ssid','Inserisci l’SSID della rete, da 1 a 32 byte.|Enter a network SSID, 1–32 bytes.|Introduce el SSID de red, de 1 a 32 bytes.');
        if(!open && (byteCount(password)<8 || byteCount(password)>63)) return invalid('wifi_password','Inserisci 8–63 byte oppure seleziona Rete aperta.|Enter 8–63 bytes or select Open network.|Introduce de 8 a 63 bytes o selecciona Red abierta.');
        add('wifi_ssid',ssid);
        add('wifi_password',open?'':password);
        if(manual) {
          const a=ip(value('wifi_address')), m=ip(value('wifi_mask'),true), g=ip(value('wifi_gateway'));
          const h=~m>>>0;
          if(!m || h<3 || (h&(h+1)))return invalid('wifi_mask',invalidWifi);
          if(a===null || !(a&h) || (a&h)===h)return invalid('wifi_address',invalidWifi);
          if(g===null || !(g&h) || (g&h)===h || (a&m)!==(g&m) || a===g)return invalid('wifi_gateway',invalidWifi);
          for(const key of ['wifi_address','wifi_mask','wifi_gateway','wifi_dns','wifi_dns2']) {
            if(key==='wifi_dns2' && !value(key))continue;
            if(key.startsWith('wifi_dns') && ip(value(key))===null) return invalid(key,invalidWifi);
            add(key,value(key));
          }
        }
      }
      const tcp=value('host'),port=value('port'),rrc=value('rrc');
      if(tcp && !host(tcp))return invalid('host',invalidHost);
      if(port && (!/^\d{1,5}$/.test(port) || +port<1 || +port>65535))return invalid('port','Porta TCP da 1 a 65535.|TCP port from 1 to 65535.|Puerto TCP de 1 a 65535.');
      if(tcp)add('hub_host',tcp);
      if(port)add('hub_port',Number(port));
      for(const [id,prefix,nameId,keyId] of [['ifac','hub','network','key'],['lora_ifac','lora','lora_ifac_name','lora_ifac_passphrase']]) {
        const action=value(id);
        if(!action)continue;
        const network=action==='set'?value(nameId):'';
        const key=action==='set'?value(keyId):'';
        if(action==='set' && !network.trim() && !key.trim())return invalid(nameId,ifacHint);
        if(byteCount(network)>63)return invalid(nameId,ifacHint);
        if(byteCount(key)>63)return invalid(keyId,ifacHint);
        add(prefix+'_ifac_name',network);
        add(prefix+'_ifac_passphrase',key);
      }
      const address = v => /^[a-fA-F0-9]{32}$/.test(v) && !/^0+$/.test(v);
      if(rrc && !address(rrc))return invalid('rrc',digits);
      if(rrc)add('rrc_hub',rrc.toLowerCase());
      for (const [id,{input,holder}] of refs) {
        if (holder.hidden || !input.value || (id.startsWith('wifi_') && id!=='wifi_on') ||
            id.startsWith('lora_ifac') || ['host','port','ifac','network','key','rrc'].includes(id))continue;
        const v=input.value;
        if(id.endsWith('_name') && (!v.trim() || Array.from(v).length>16 || byteCount(v)>32))return invalid(id,names);
        if(id.startsWith('gravity_') && (!/^[+-]?\d{1,10}$/.test(v) || +v < -2147483648 || +v>2147483647))return invalid(id,gravity);
        if(id==='audio_volume' && (!/^\d{1,3}$/.test(v) || +v>100))return invalid(id,'0 – 100');
        if(id==='ntp_server' && !host(v))return invalid(id,invalidHost);
        if(id==='emergency_lxmf' && !address(v))return invalid(id,digits);
        if(id==='emergency_contact' && !/^\+?\d{6,15}$/.test(v))return invalid(id,'Da 6 a 15 cifre. Puoi usare + all’inizio.|6–15 digits. You can start with +.|De 6 a 15 dígitos. Puedes empezar por +.');
        add(id,v);
      }
      if(!lines.length)return invalid('host','Modifica almeno un campo in una sezione a scelta.|Change at least one setting in any section.|Cambia al menos un ajuste de cualquier sección.');
      const bytes=encoder.encode([protocol,...lines,'.',''].join('\n'));
      if(lines.length>80 || bytes.length>4096){bytes.fill(0);return invalid('host',tooBig);}
      return bytes;
    }
    return {translate,sync,reset,scrub,frame};
  };
})();
