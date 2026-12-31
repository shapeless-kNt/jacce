(() => {
  'use strict';
  const byId = id => document.getElementById(id);
  const local = document.querySelectorAll('[data-en]');
  const fields = byId('fields');
  const form = byId('config');
  const connect = byId('connect');
  const send = byId('send');
  const clear = byId('clear');
  const verify = byId('checkSettings');
  const status = byId('status');
  const available = window.isSecureContext && window === window.top && typeof navigator.serial?.requestPort === 'function';
  const controller = {usbVendorId: 0x303a, usbProductId: 0x1001};
  const protocol = 'JACCE-CONFIG/1';
  const preferences = window.createPreferences(fields,byId('changed'));
  const controls = /[\x00-\x1f\x7f-\x9f\u2028\u2029]/;
  const wait = ms => new Promise(resolve => setTimeout(resolve, ms));
  const languages = ['it', 'en', 'es'];
  const messages = {
    checked: ['Il formato è corretto. Premi Connetti per inviare le modifiche al MAX.', 'The format is valid. Click Connect to transfer these settings to the MAX.', 'El formato es válido. Pulsa Conectar para enviar los cambios al MAX.'],
    disconnect: ['Disconnetti', 'Disconnect', 'Desconectar'],
    step: ['PASSAGGIO', 'STEP', 'PASO'],
    unsupported: ['Usa un browser per computer con supporto Web Serial. Apri questa pagina via HTTPS o il file HTML locale in una finestra dedicata.', 'Use a desktop browser that supports Web Serial. Open this page over HTTPS or open the local HTML file in a separate window.', 'Usa un navegador de escritorio compatible con Web Serial. Abre esta página mediante HTTPS o el archivo HTML local en una ventana independiente.'],
    paste: ['Incolla un solo valore senza interruzioni di riga.', 'Paste a single value without line breaks.', 'Pega un solo valor sin saltos de línea.'],
    select: ['Seleziona la porta USB del T-Deck MAX.', 'Select the T-Deck MAX USB port.', 'Selecciona el puerto USB del T-Deck MAX.'],
    opening: ['Apertura della porta USB…', 'Opening USB port…', 'Abriendo el puerto USB…'],
    ready: ['Porta USB aperta. Compila i campi e poi sul MAX sbloccato apri Impostazioni → Dispositivo e tasti → Configurazione USB → Avvia → Sì. Se avevi già premuto Avvia, annulla sul MAX e riavvia la configurazione.', 'USB port open. Fill in the form, then on the unlocked MAX choose Settings → Device & controls → USB Configuration → Start → Yes. If already listening, cancel on the MAX and start USB configuration again.', 'Puerto USB abierto. Rellena el formulario y, con el MAX desbloqueado, abre Ajustes → Dispositivo y teclas → Configuración USB → Iniciar → Sí. Si ya pulsaste Iniciar, cancela en el MAX y vuelve a iniciar la configuración.'],
    armed: ['MAX pronto. Premi Invia configurazione e conferma sul dispositivo entro due minuti da Avvia.', 'MAX ready. Click Send settings and confirm on the device within two minutes of tapping Start.', 'MAX listo. Pulsa Enviar configuración y confirma en el dispositivo antes de que transcurran dos minutos desde que pulsaste Iniciar.'],
    blocked: ['Il browser blocca la porta. Apri la pagina in una scheda dedicata e consenti l’accesso alle porte seriali nelle impostazioni del sito.', 'The browser blocked serial access. Open this page in its own tab and allow serial ports in the site settings.', 'El navegador bloquea el puerto. Abre la página en su propia pestaña y permite el acceso a los puertos serie en la configuración del sitio.'],
    busy: ['Impossibile aprire la porta. Chiudi i monitor seriali e le altre schede collegate al MAX, quindi riprova.', 'Cannot open the port. Close serial monitors and other tabs connected to the MAX, then retry.', 'No se puede abrir el puerto. Cierra los monitores serie y las demás pestañas conectadas al MAX. Vuelve a intentarlo.'],
    disconnected: ['Connessione USB persa. Controlla il cavo e lo stato del MAX prima di riconnetterti.', 'USB connection lost. Check the cable and MAX before reconnecting.', 'Se ha perdido la conexión USB. Comprueba el cable y el estado del MAX antes de volver a conectarlo.'],
    mismatch: ['La porta selezionata non corrisponde alla USB Serial/JTAG del MAX.', 'The selected port does not match the USB Serial/JTAG port on the MAX.', 'El puerto elegido no corresponde al USB Serial/JTAG del MAX.'],
    noReady: ['Nessun segnale READY ricevuto. Riconnetti la porta e solo dopo avvia la configurazione sul MAX.', 'No READY received. Reconnect the port before starting USB configuration on the MAX.', 'No se ha recibido la señal READY. Vuelve a conectar el puerto y después inicia la configuración USB en el MAX.'],
    protocolError: ['Risposta inattesa. Verifica la versione di jacceOS e riavvia la configurazione sul MAX.', 'Unexpected response. Check the jacceOS version and restart configuration on the MAX.', 'Respuesta inesperada. Comprueba la versión de jacceOS y reinicia la configuración en el MAX.'],
    sending: ['Invio della configurazione via USB…', 'Sending settings over USB…', 'Enviando la configuración por USB…'],
    review: ['Controlla i parametri sul T-Deck MAX e premi Applica. Per scartarli premi Annulla sul dispositivo.', 'Check the settings on the T-Deck MAX and tap Apply. To discard them, tap Cancel on the device.', 'Revisa los datos en el T-Deck MAX y pulsa Aplicar. Para descartarlos, pulsa Cancelar en el dispositivo.'],
    done: ['Il MAX ha accettato la configurazione. Controlla le modifiche sul dispositivo.', 'The MAX accepted your settings. Check the changes on the device.', 'El MAX ha aceptado los ajustes. Comprueba los cambios en el dispositivo.'],
    invalid: ['Il dispositivo ha rifiutato i dati. Controlla i parametri e riprova.', 'The device rejected the data. Check your settings and try again.', 'El dispositivo ha rechazado los datos. Compruébalos y vuelve a intentarlo.'],
    expired: ['Sessione scaduta. Chiudi la configurazione sul dispositivo e ricomincia.', 'Session expired. Exit USB configuration on the device and start again.', 'La sesión ha caducado. Cierra la configuración USB en el dispositivo y vuelve a empezar.'],
    stopped: ['Trasferimento interrotto. Se il dispositivo mostra una richiesta, premi Annulla sul dispositivo.', 'Transfer stopped. If the device displays a pending request, tap Cancel on the device.', 'Transferencia interrumpida. Si queda una solicitud pendiente en el dispositivo, pulsa Cancelar.'],
    unselected: ['Nessuna porta selezionata. Se la lista è vuota, usa un cavo dati, sblocca il MAX e passa da Solo ricarica a Seriale.', 'No port selected. If the list is empty, use a data cable, unlock the MAX and switch from Charge only to Serial.', 'No has elegido un puerto. Si la lista está vacía, usa un cable de datos, desbloquea el MAX y cambia de Solo carga a Serie.'],
    error: ['Configurazione non confermata. Controlla il dispositivo, il cavo e la porta USB prima di riprovare.', 'Configuration was not confirmed. Check the device, cable and USB port before retrying.', 'No se ha confirmado la configuración. Comprueba el dispositivo, el cable y el puerto USB antes de volver a intentarlo.']
  };
  let language, message = '', kind = '', active = null;
  for (const el of local) el.dataset.it = el.tagName === 'INPUT' ? el.placeholder : el.textContent;

  function updateTitle() {
    document.title = 'jacceOS · ' + document.querySelector('main:not([hidden]) h1').textContent;
  }

  function selectMode(install) {
    // Each USB operation locks the other panel until its port is released.
    if (active || byId('openSetup').disabled) return;
    byId('setup').hidden = install;
    byId('firmware').hidden = !install;
    byId('openInstaller').setAttribute('aria-pressed', String(install));
    byId('openSetup').setAttribute('aria-pressed', String(!install));
    updateTitle();
  }

  function translate(lang) {
    language = lang;
    preferences.translate(languages.indexOf(lang));
    document.documentElement.lang = lang;
    for (const name of languages) byId(name).setAttribute('aria-pressed', String(lang === name));
    for (const el of local) {
      if (el.tagName === 'INPUT') el.placeholder = el.dataset[lang];
      else el.textContent = el.dataset[lang];
    }
    const file = lang === 'it' ? 'README.md' : 'README.' + lang + '.md';
    byId('manual').href = 'https://github.com/shapeless-kNt/jacce/blob/main/' + file;
    updateTitle();
    render();
  }

  function render() {
    const index = languages.indexOf(language);
    connect.textContent = active ? messages.disconnect[index] : connect.dataset[language];
    connect.dataset.connected = String(!!active);
    byId('openInstaller').disabled = !!active;
    connect.disabled = !available || active?.stage === 'select' || !!active?.signal.aborted;
    status.textContent = message ? messages[message][index] : '';
    status.dataset.kind = kind;
    const step = message === 'review' || message === 'done' ? 3 : active?.opened ? 2 : 1;
    document.querySelectorAll('#setup .route li').forEach(el => {
      if (Number(el.dataset.step) === step) el.setAttribute('aria-current', 'step');
      else el.removeAttribute('aria-current');
    });
    fields.hidden = fields.disabled = !!active?.sent || !available;
    clear.hidden = fields.hidden;
    verify.disabled = fields.disabled || !!active;
    verify.hidden = verify.disabled;
    send.hidden = fields.hidden || !active;
    send.disabled = active?.stage !== 'armed' || !!active?.signal.aborted;
    clear.disabled = fields.disabled;
    byId('live').hidden = !active;
    byId('live').textContent = messages.step[index] + ' ' + step + ' / 3';
  }

  function show(code, type = '') {
    message = code;
    kind = type;
    render();
  }

  function sync() {
    preferences.sync();
  }

  function reset() {
    form.reset();
    preferences.reset();
  }

  function deadline(session, code) {
    clearTimeout(session.timer);
    session.timer = setTimeout(() => session.abort(code), 120000);
  }

  async function connectDevice() {
    if (!available || active || byId('setup').hidden) return;
    const session = active = new AbortController();
    const {signal} = session;
    let port, reader, writer;
    const decoder = new TextDecoder();
    let pending = '';
    session.stage = 'select';
    show('select');
    try {
      // Keep the chooser inside the click gesture. Opening a port never submits the form.
      port = await navigator.serial.requestPort({filters: [controller]});
      if (signal.aborted) return;
      const info = port.getInfo();
      if (info.usbVendorId !== controller.usbVendorId || info.usbProductId !== controller.usbProductId) {
        show('mismatch', 'error');
        return;
      }
      session.stage = 'opening';
      show('opening');
      await port.open({baudRate: 115200, bufferSize: 4096});
      session.opened = true;
      if (signal.aborted) return;
      const cancelled = new Promise((_, reject) => {
        signal.addEventListener('abort', () => reject(new Error()), {once: true});
      });
      cancelled.catch(() => {}); // A stream may already be gone before the first read.
      const guard = operation => Promise.race([operation, cancelled]);
      deadline(session, 'noReady');
      if (port.setSignals) {
        try {
          await guard(port.setSignals({dataTerminalReady: true, requestToSend: false}));
        } catch (error) {
          if (signal.aborted || error.name !== 'NotSupportedError') throw error;
        }
      }
      reader = port.readable.getReader();
      writer = port.writable.getWriter();
      session.write = async frame => {
        try {
          for (let i = 0; i < frame.length; i += 96) {
            if (i) await guard(wait(350));
            if (signal.aborted) return;
            if (i + 96 >= frame.length) session.stage = 'REVIEW';
            await guard(writer.write(frame.subarray(i, i + 96)));
          }
        } catch {
          session.abort('disconnected');
        } finally {
          frame.fill(0);
        }
      };
      session.stage = 'ready';
      show('ready');
      while (!signal.aborted) {
        const {value, done} = await guard(reader.read());
        if (done || signal.aborted) throw new Error();
        const lines = (pending + decoder.decode(value, {stream: true})).split('\n');
        pending = lines.pop();
        if (pending.length > 4096) throw new Error();
        for (const line of lines) {
          if (!line.startsWith(protocol + ' ')) continue;
          const state = line.slice(protocol.length + 1).replace(/\r$/, '');
          if (state === 'INVALID' || state === 'EXPIRED') {
            session.abort(state.toLowerCase());
            return;
          }
          if (state === 'READY' && !session.sent) {
            deadline(session, 'expired');
            session.stage = 'armed';
            show('armed');
          } else if (state === 'REVIEW' && session.stage === 'REVIEW') {
            session.stage = 'APPLY-REQUESTED';
            show('review');
          } else if (state === 'APPLY-REQUESTED' && session.stage === 'APPLY-REQUESTED') {
            session.stage = 'done';
            show('done');
            return;
          } else {
            session.abort('protocolError');
            return;
          }
        }
      }
    } catch (error) {
      if (!signal.aborted) {
        const code = error.name === 'NotFoundError' && session.stage === 'select' ? 'unselected'
          : ['NotAllowedError', 'SecurityError'].includes(error.name) ? 'blocked'
          : session.stage === 'opening' ? 'busy' : session.opened ? 'disconnected' : 'error';
        session.abort(code);
      }
    } finally {
      clearTimeout(session.timer);
      if (signal.aborted) {
        const code = signal.reason || 'stopped';
        show(code, ['stopped', 'unselected'].includes(code) ? '' : 'error');
      }
      if (session.opened) preferences.scrub();
      const release = async (operation, ms) => {
        let timer;
        try {
          await Promise.race([operation(), new Promise(resolve => {timer = setTimeout(resolve, ms);})]);
        } catch {} finally {clearTimeout(timer);}
      };
      if (reader) {
        await release(() => reader.cancel(), 1200);
        try {reader.releaseLock();} catch {}
      }
      if (writer) {
        if (signal.aborted && session.sent) await release(() => writer.abort(), 1200);
        try {writer.releaseLock();} catch {}
      }
      if (session.opened) await release(() => port.close(), 2500);
      active = null;
      render();
      if (session.leaving) selectMode(true);
    }
  }

  byId('openInstaller').onclick = () => selectMode(true);
  byId('openSetup').onclick = byId('configureNext').onclick = () => selectMode(false);
  for (const lang of languages) byId(lang).onclick = () => translate(lang);
  form.oninput = event => {
    event.target.removeAttribute('aria-invalid');
    sync();
    if (available && !active) show('');
    else if (active && ['ready', 'armed'].includes(active.stage)) show(active.stage);
  };
  form.onpaste = event => {
    if (!controls.test(event.clipboardData?.getData('text/plain') || '')) return;
    event.preventDefault();
    event.target.value = '';
    sync();
    show('paste', 'error');
  };
  form.onsubmit = event => {
    event.preventDefault();
    if (!available || active?.stage !== 'armed' || active.signal.aborted) return;
    const frame = preferences.frame(protocol);
    if (!frame) return;
    active.sent = true;
    active.stage = 'sending';
    reset();
    show('sending');
    connect.focus();
    active.write(frame);
  };
  verify.onclick = () => {
    if (verify.disabled) return;
    const frame = preferences.frame(protocol);
    if (!frame) return;
    frame.fill(0);
    show('checked');
    connect.focus();
    connect.scrollIntoView?.({block:'center'});
  };
  connect.onclick = () => {
    if (!active) return connectDevice();
    active.abort('stopped');
  };
  clear.onclick = () => {
    reset();
    show(active?.stage || '');
    connect.focus();
  };
  window.addEventListener('pagehide', () => {
    // A cached page may come back with its previous DOM, without a reload.
    if (active) active.leaving = true;
    active?.abort('stopped');
    reset();
    selectMode(true);
  });
  window.addEventListener('pageshow', event => {
    if (event.persisted) selectMode(true);
  });
  const requestedLanguage = () => location.hash.slice(1).toLowerCase();
  window.addEventListener('hashchange', () => {
    const lang = requestedLanguage();
    if (languages.includes(lang)) translate(lang);
    selectMode(true);
  });
  const requested = requestedLanguage();
  const preferred = navigator.language.toLowerCase().split('-')[0];
  translate(languages.includes(requested) ? requested : languages.includes(preferred) ? preferred : 'en');
  sync();
  byId('usbModes').hidden = false;
  if (!available) show('unsupported', 'error');
})();
