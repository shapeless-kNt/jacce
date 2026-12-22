import {usb, release, loaderFor, Installation, InstallError} from './installer.mjs';

const messages = {
  unsupported: ['Serve un browser con Web Serial e una finestra HTTPS diretta.', 'Open this HTTPS page directly in a browser with Web Serial.', 'Abre esta página HTTPS directamente en un navegador con Web Serial.'],
  choose: ['Scegli la porta ESP32 USB Serial/JTAG.', 'Choose the ESP32 USB Serial/JTAG port.', 'Elige el puerto USB Serial/JTAG del ESP32.'],
  cancel: ['Operazione annullata. Nessuna scrittura.', 'Cancelled. Nothing was written.', 'Cancelado. No se ha escrito nada.'],
  packageCheck: ['Verifica del pacchetto ufficiale e delle impronte SHA-256…','Checking the official package and SHA-256 hashes…','Verificando el paquete oficial y los hashes SHA-256…'],
  chipCheck: ['Riavvio e controllo della scheda…', 'Restarting and checking the board…', 'Reiniciando y comprobando la placa…'],
  reading: ['Lettura della flash per il backup…','Reading flash for your backup…','Leyendo la memoria para la copia…'],
  empty: ['Flash vuota. Salva la copia per continuare.', 'Blank flash. Save a backup to continue.', 'Memoria vacía. Guarda una copia para continuar.'],
  replace: ['È presente un altro firmware. L’installazione richiederà la cancellazione di tutta la flash.','Another firmware is present. Installation will require erasing all internal flash.', 'Hay otro firmware. La instalación requerirá borrar toda la memoria interna.'],
  update: ['Aggiornamento disponibile. Salva la copia prima di continuare.', 'Update available. Save your backup first.', 'Actualización disponible. Guarda la copia para continuar.'],
  same: ['Questa versione è già installata e verificata. Riavvio senza scrittura.', 'This version is already installed and verified. Restarting without writing.', 'Esta versión ya está instalada y verificada. Reiniciando sin escribir.'],
  saving: ['Verifica della copia privata…', 'Verifying your private backup…', 'Verificando tu copia privada…'],
  download: ['Scarica la copia e selezionala di nuovo sotto per verificare il contenuto.', 'Download the backup and select it again below to verify the contents.', 'Descarga la copia y vuelve a elegirla abajo para verificar el contenido.'],
  savedUpdate: ['Copia verificata. L’aggiornamento sostituirà solo l’applicazione.', 'Backup verified. Only the application will be replaced.', 'Copia verificada. Solo se sustituirá la aplicación.'],
  savedFresh: ['Copia verificata. È possibile installare il sistema completo.', 'Backup verified. You can install the full system.', 'Copia verificada. Puedes instalar el sistema completo.'],
  updateButton: ['Aggiorna solo l’app', 'Update only the app', 'Actualizar solo la aplicación'],
  eraseButton: ['Cancella tutto e installa', 'Erase all and install', 'Borrar todo e instalar'],
  installButton: ['Installa jacceOS', 'Install jacceOS', 'Instalar jacceOS'],
  recheck: ['Ultimo controllo prima di scrivere…','Final check before writing…','Última comprobación antes de escribir…'],
  writing: ['Installazione. Non scollegare il MAX.', 'Installing. Keep the MAX connected.', 'Instalando. Mantén conectado el MAX.'],
  checking: ['Verifica byte per byte. Lascia il MAX collegato.', 'Verifying every byte. Keep the MAX connected.', 'Verificando cada byte. Mantén conectado el MAX.'],
  done: ['Scrittura verificata. Dopo il riavvio seleziona Seriale sul MAX per configurarlo.', 'Write verified. After restart, choose Serial on the MAX to configure it.', 'Escritura verificada. Tras reiniciar, elige Serie en el MAX para configurarlo.'],
  manual: ['Immagine verificata. Premi RESET sul MAX, poi scegli Seriale per configurarlo.', 'Image verified. Press RESET on the MAX and choose Serial to configure it.', 'Imagen verificada. Pulsa RESET en el MAX y elige Serie para configurarlo.'],
  package: ['Pacchetto non disponibile o non valido. Ricarica la pagina. Nessuna scrittura.', 'Package missing or invalid. Reload this page. Nothing was written.', 'Paquete ausente o no válido. Recarga la página. No se ha escrito nada.'],
  chip: ['Serve un ESP32-S3 con porta USB Serial/JTAG.', 'An ESP32-S3 with a USB Serial/JTAG port is required.', 'Se requiere un ESP32-S3 con puerto USB Serial/JTAG.'],
  protected: ['Profilo di sicurezza incompatibile. Nessuna scrittura.', 'Unsupported security settings. Nothing was written.', 'Perfil de seguridad incompatible. No se ha escrito nada.'],
  revision: ['Revisione del chip incompatibile.', 'Incompatible chip revision.', 'Revisión de chip incompatible.'],
  size: ['Il MAX richiede 16 MiB di flash e il programma di installazione in RAM.', 'The MAX needs 16 MiB of flash and a running RAM flasher.', 'El MAX necesita 16 MiB de memoria y el instalador en RAM.'],
  read: ['Lettura incompleta o danneggiata. Controlla il cavo e riprova.', 'Incomplete or corrupt read. Check the cable and try again.', 'Lectura incompleta o dañada. Comprueba el cable y vuelve a intentarlo.'],
  ota: ['Lo slot attivo non è app0 o lo stato OTA non è stabile. Nessuna scrittura.', 'The active slot is not app0 or the OTA state is unstable. Nothing was written.', 'La partición activa no es app0 o el estado OTA es inestable. No se ha escrito nada.'],
  layout: ['Partizioni o app jacce non riconosciute. Nessuna scrittura.', 'Unrecognized partitions or jacce app. Nothing was written.', 'Particiones o aplicación jacce no reconocidas. No se ha escrito nada.'],
  backupError: ['Copia non verificata. Riprova con un nuovo file in una cartella privata.', 'Backup not verified. Retry with a new file in a private folder.', 'Copia sin verificar. Prueba con un nuevo archivo en una carpeta privada.'],
  changed: ['La flash è cambiata. Ripeti la verifica del MAX.', 'Flash contents changed. Check the MAX again.', 'El contenido ha cambiado. Vuelve a comprobar el MAX.'],
  lost: ['Porta non disponibile. Chiudi gli altri programmi e controlla il cavo. Se il MAX non riparte, premi RESET.', 'Port unavailable. Close other serial tools and check the cable. Press RESET if the MAX does not restart.', 'Puerto no disponible. Cierra otros programas serie y comprueba el cable. Si el MAX no arranca, pulsa RESET.'],
  interrupted: ['Installazione interrotta o verifica fallita. Conserva il backup. Ripristina la flash con la copia di questo MAX prima di usarlo.', 'Installation interrupted or verification failed. Keep the backup. Restore this MAX from its own backup before use.', 'Instalación interrumpida o verificación fallida. Conserva la copia. Restaura este MAX con su propia copia antes de usarlo.']
};

const $ = id => document.getElementById(id);
const version = document.documentElement.dataset.release;
const supported = window.top === window && window.isSecureContext &&
  typeof navigator.serial?.requestPort === 'function' && typeof globalThis.md5 === 'function';
let task, filename, downloadUrl, busy = false, complete = false;
let code = supported ? '' : 'unsupported', error = !supported, value = null;
const language = () => ['it','en','es'].indexOf(document.documentElement.lang);
const message = id => messages[id]?.[language()] || '';

function selectMode(install) {
  if (busy || task || $('openInstaller').disabled) return;
  $('setup').hidden = install;
  $('firmware').hidden = !install;
  $('openInstaller').setAttribute('aria-pressed',String(install));
  $('openSetup').setAttribute('aria-pressed',String(!install));
  document.title = 'jacceOS · ' + document.querySelector('main:not([hidden]) h1').textContent;
}

function render() {
  const phase = task?.phase, mode = task?.plan?.mode;
  const erase = mode === 'replace';
  const review = phase === 'review', saved = phase === 'saved';
  const locked = busy || !!task;
  $('openSetup').disabled = $('isMax').disabled = locked;
  $('checkMax').disabled = !supported || !$('isMax').checked || locked;
  $('checkMax').hidden = locked || complete;
  $('backupPanel').hidden = !review;
  $('saveBackup').disabled = $('localBackup').disabled = busy;
  $('writePanel').hidden = !saved;
  $('replaceWarning').hidden = !erase;
  $('writeMax').textContent = message(erase ? 'eraseButton' : mode === 'update' ? 'updateButton' : 'installButton');
  $('writeMax').dataset.erase = String(erase);
  $('writeMax').disabled = !saved || busy || (erase && $('eraseConfirm').value !== 'MAX');
  $('cancelInstall').hidden = !(review || saved);
  $('cancelInstall').disabled = busy;
  $('configureNext').hidden = !complete;
  const revision = task?.plan?.current;
  const prefix = complete ? 'jacceOS ' + version + '\n' : revision && mode === 'update' ?
    revision + '  →  ' + version + '\n' : '';
  $('flashState').dataset.error = String(error);
  $('flashState').textContent = prefix + message(code);
  $('flashMeter').hidden = value === null;
  if (value !== null) {
    $('flashProgress').value = value;
    $('flashPercent').textContent = value + '%';
  }
  const step = saved || complete || phase === 'writing' || phase === 'preparing' ? 3 :
    review || code === 'reading' ? 2 : 1;
  document.querySelectorAll('.installRoute li').forEach(el => {
    if (+el.dataset.step === step) el.setAttribute('aria-current','step');
    else el.removeAttribute('aria-current');
  });
}

function report(id, ratio, failed = false) {
  const percent = ratio == null ? null : Math.floor(100*ratio);
  if (percent !== null && value === percent && id === code) return;
  code = id;
  value = percent;
  error = failed;
  render();
}

function clearFile() {
  if (downloadUrl) URL.revokeObjectURL(downloadUrl);
  downloadUrl = null;
  $('verifyDownload').hidden = true;
  $('localBackup').value = '';
  $('backupHash').textContent = '';
}

async function finish(result, failed = false) {
  busy = true;
  clearFile();
  $('eraseConfirm').value = '';
  render();
  try { await task?.close(); }
  catch {
    if (!failed) result = result === 'cancel' ? 'lost' : 'manual';
  }
  task = null;
  busy = false;
  complete = ['done','same','manual'].includes(result);
  report(result,null,failed || result === 'lost');
  if (complete) $('configureNext').focus();
}

async function connect() {
  if (!supported || busy || task || !$('isMax').checked || $('firmware').hidden) return;
  busy = true;
  report('choose');
  try {
    // This call must be the first await inside the user's click handler.
    const port = await navigator.serial.requestPort({filters:[usb]});
    report('packageCheck');
    const firmware = await release(version);
    task = new Installation(loaderFor(port),firmware,report);
    const plan = await task.examine();
    if (plan.mode === 'same') return finish('same');
    filename = 'jacce-' + (plan.current || 'MAX') + '-' + task.digest.slice(0,12) + '.bin';
    $('backupHash').textContent = 'SHA-256 · ' + task.digest;
    busy = false;
    report(plan.mode);
    $('saveBackup').focus();
  } catch (reason) {
    if (reason.name === 'NotFoundError' && code === 'choose') return finish('cancel');
    const id = reason instanceof InstallError ? reason.message : code === 'packageCheck' ? 'package' : 'lost';
    await finish(id,true);
  }
}

function download() {
  clearFile();
  downloadUrl = URL.createObjectURL(new Blob([task.original],{type:'application/octet-stream'}));
  const link = document.createElement('a');
  link.href = downloadUrl;
  link.download = filename;
  link.click();
  $('backupHash').textContent = 'SHA-256 · ' + task.digest;
  $('verifyDownload').hidden = false;
  report('download');
}

async function save(file) {
  if (busy || task?.phase !== 'review') return;
  busy = true;
  report('saving');
  try {
    if (!file) {
      if (typeof window.showSaveFilePicker !== 'function' || downloadUrl) return download();
      const handle = await window.showSaveFilePicker({suggestedName:filename});
      const stream = await handle.createWritable();
      try {
        await stream.write(task.original);
        await stream.close();
      } catch (e) {
        try { await stream.abort(); } catch {}
        throw e;
      }
      file = await handle.getFile();
    }
    await task.verifyBackup(file);
    clearFile();
    report(task.plan.mode === 'update' ? 'savedUpdate' : 'savedFresh');
  } catch (reason) {
    if (reason.name === 'AbortError') report(task.plan.mode);
    else if (reason.name === 'SecurityError') download();
    else {
      $('localBackup').value = '';
      report('backupError', null, true);
    }
  } finally {
    busy = false;
    render();
  }
}

async function write() {
  if (busy || task?.phase !== 'saved' || $('writeMax').disabled) return;
  busy = true;
  try {
    await task.write($('isMax').checked,$('eraseConfirm').value);
    await finish('done');
  } catch (reason) {
    const id = task?.phase === 'writing' ? 'interrupted' :
      reason instanceof InstallError ? reason.message : 'lost';
    await finish(id,true);
  }
}

$('openInstaller').onclick = () => selectMode(true);
$('openSetup').onclick = $('configureNext').onclick = () => selectMode(false);
$('isMax').onchange = () => {complete = false; render();};
$('eraseConfirm').oninput = render;
$('checkMax').onclick = connect;
$('saveBackup').onclick = () => save();
$('localBackup').onchange = e => { if (e.target.files[0]) save(e.target.files[0]); };
$('writeMax').onclick = write;
$('cancelInstall').onclick = () => { if (!busy) finish('cancel'); };
window.addEventListener('beforeunload',event => {
  if (task || busy) { event.preventDefault(); event.returnValue = true; }
});
window.addEventListener('pagehide',() => {
  clearFile();
  if (task && !busy) finish('cancel');
});
new MutationObserver(render).observe(document.documentElement,{attributes:true,attributeFilter:['lang']});
$('usbModes').hidden = false;
render();
