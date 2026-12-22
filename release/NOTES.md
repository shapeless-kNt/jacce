## jacceOS 0.5b-14 · T-Deck MAX

[Italiano](https://github.com/shapeless-kNt/jacce/blob/main/README.md) · [English](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md) · [Español](https://github.com/shapeless-kNt/jacce/blob/main/README.es.md)

### Italiano

**Archivio USB** riavvia il MAX all’ingresso e sospende app e telefonia. Puoi perdere chiamate durante i trasferimenti. La sessione termina quando il MAX conferma al computer l’espulsione dell’ultima unità.

1. Attendi la fine delle scritture ed espelli in sicurezza **tutte** le unità del MAX dal computer. Se sono presenti due unità, puoi espellerne una e continuare a usare l’altra.
2. Puoi lasciare il cavo collegato. Il MAX si riavvia in **Solo ricarica** senza riproporre la scelta USB per questa connessione. Per aprire una nuova sessione usa **Configurazione USB → Scegli modalità USB**.
3. Alcuni computer completano l’espulsione senza inviare il comando al dispositivo. Se il MAX resta in **Archivio**, scollega il cavo solo dopo che il computer ha confermato la rimozione sicura di tutte le unità.

**jacce Internal** è un volume FAT12 per file personali, fino a 4 MiB secondo lo spazio disponibile. Può apparire vuoto. Impostazioni, chiavi e database privati restano separati. **jacce microSD** espone l’intera scheda, compresi eventuali archivi delle app. Per cambiare scheda attendi il ritorno a **Solo ricarica** e scollega il cavo.

Il buffer USB è di 4 KiB. Il MAX raggruppa le operazioni su settori consecutivi e completa le scritture prima di confermarle al computer. La velocità dipende dal supporto e dal tipo di trasferimento.

**Aggiornamento dalla 0.5b-13.** Per conservare i dati e le preferenze USB scegli **Aggiornamento app**. Se il MAX è bloccato, **Seriale** e **Archivio** richiedono lo sblocco anche allo scadere dell’attesa. L’eventuale password USB dedicata resta necessaria per **Archivio**.

[Installa e configura jacce via USB](https://shapeless-knt.github.io/jacce/#it) da un browser compatibile con Web Serial. Verifica il modello e scegli **Aggiornamento app** per conservare file, chiavi e impostazioni su una versione riconosciuta oppure **Installazione completa** per cancellare tutta la flash. Prima della scrittura salva e verifica la copia privata dei 16 MiB. Salva la microSD separatamente. L’installazione completa richiede due conferme e la digitazione di `MAX` alla seconda. Senza le chiavi i file cifrati sulla scheda potrebbero diventare illeggibili.

### English

**USB storage** restarts the MAX on entry and pauses apps and phone service. You may miss calls during transfers. The session ends when the MAX confirms ejection of the last drive to the computer.

1. Wait for writes to finish and safely eject **all** MAX drives on the computer. If you see two drives, you can eject one and keep using the other.
2. You can leave the cable connected. The MAX restarts in **Charge only** without showing the USB prompt again for this connection. To start another session, go to **USB Configuration → Choose USB mode**.
3. Some computers finish ejecting the drives without sending the eject command to the MAX. If the **Storage** screen stays open, unplug USB only after the computer confirms it is safe to remove all drives.

**jacce Internal** is a FAT12 volume for personal files, up to 4 MiB depending on available space. It may appear empty. Settings, keys and private databases stay separate. **jacce microSD** exposes the entire card, including any app archives. To change cards, wait for the MAX to return to **Charge only** and unplug the cable.

The USB buffer holds 4 KiB. The MAX groups operations on consecutive sectors and completes writes before acknowledging them to the computer. Speed depends on the storage medium and the type of transfer.

**Updating from 0.5b-13.** Choose **App update** to keep your data and USB preferences. When the MAX is locked, **Serial** and **Storage** require you to unlock it even after the timeout. If you set a separate USB password, you still need it for **Storage**.

[Install and configure jacce via USB](https://shapeless-knt.github.io/jacce/#en) using a browser with Web Serial. Verify the model and choose **App update** to keep files, keys and settings on a recognized version or **Full installation** to erase the entire flash. Save and verify the private 16 MiB backup before writing. Back up the microSD separately. Full installation requires two confirmations. Type `MAX` for the second one. Losing the keys can make encrypted files on the card unreadable.

### Español

**Almacenamiento USB** reinicia el MAX al entrar y suspende las aplicaciones y la telefonía. Puedes perder llamadas durante las transferencias. La sesión termina cuando el MAX confirma al ordenador la expulsión de la última unidad.

1. Espera a que termine la escritura y expulsa de forma segura **todas** las unidades del MAX desde el ordenador. Si hay dos unidades, puedes expulsar una y seguir usando la otra.
2. Puedes dejar el cable conectado. El MAX se reinicia en **Solo carga** sin volver a mostrar el selector USB durante esta conexión. Para iniciar otra sesión, ve a **Configuración USB → Elegir modo USB**.
3. Algunos ordenadores completan la expulsión sin enviar el comando al MAX. Si la pantalla de **Almacenamiento** sigue abierta, desconecta el USB solo cuando el ordenador confirme que puedes retirar todas las unidades con seguridad.

**jacce Internal** es un volumen FAT12 para archivos personales de hasta 4 MiB según el espacio disponible. Puede aparecer vacío. Los ajustes, las claves y las bases de datos privadas se guardan por separado. **jacce microSD** da acceso a toda la tarjeta, incluidos los archivos de las aplicaciones. Para cambiar de tarjeta, espera a que el MAX vuelva a **Solo carga** y desconecta el cable.

El búfer USB es de 4 KiB. El MAX agrupa las operaciones en sectores consecutivos y completa las escrituras antes de confirmarlas al ordenador. La velocidad depende del soporte y del tipo de transferencia.

**Actualización desde la versión 0.5b-13.** Elige **Actualización de la aplicación** para conservar los datos y las preferencias USB. Si el MAX está bloqueado, **Serie** y **Almacenamiento** requieren que lo desbloquees incluso al terminar la espera. Si configuraste una contraseña USB independiente, sigue siendo necesaria para **Almacenamiento**.

[Instala y configura jacce por USB](https://shapeless-knt.github.io/jacce/#es) desde un navegador compatible con Web Serial. Verifica el modelo y elige **Actualización de la aplicación** para conservar los archivos, las claves y los ajustes de una versión reconocida o **Instalación completa** para borrar toda la memoria flash. Antes de escribir, guarda y verifica la copia privada de 16 MiB. Guarda la microSD por separado. La instalación completa requiere dos confirmaciones. Escribe `MAX` en la segunda. Sin las claves podrías perder el acceso a los archivos cifrados de la tarjeta.
