## jacceOS 0.5b-13 · T-Deck MAX

[Italiano](https://github.com/shapeless-kNt/jacce/blob/main/README.md) · [English](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md) · [Español](https://github.com/shapeless-kNt/jacce/blob/main/README.es.md)

### Italiano

I trasferimenti USB usano blocchi di 4 KiB per rispettare il limite del controller del MAX ed evitare il riavvio durante la lettura del disco.

**Solo ricarica** è la modalità USB predefinita, anche dopo l’aggiornamento dalla 0.5b-12. La scelta può apparire anche con un alimentatore. In **Configurazione USB** puoi cambiare l’attesa di 10 secondi o impostare **0** per disattivare il conto alla rovescia e la scelta automatica. Per rendere predefinita una modalità dati devi leggere l’avviso di sicurezza e confermare.

**Archivio USB** ora presenta al computer solo le unità disponibili all’avvio della sessione. Senza scheda compare **jacce Internal**. Se il MAX riconosce la scheda compare anche **jacce microSD**. Un breve reset del bus USB non chiude più la sessione.

[Installa e configura jacce via USB](https://shapeless-knt.github.io/jacce/#it) da un browser compatibile con Web Serial. Verifica il modello e scegli **Aggiornamento app** per conservare file, chiavi e impostazioni su una versione riconosciuta oppure **Installazione completa** per cancellare tutta la flash. Prima della scrittura salva e verifica la copia privata dei 16 MiB. Salva la microSD separatamente. L’installazione completa richiede due conferme e la digitazione di `MAX` alla seconda. Senza le chiavi i file cifrati sulla scheda potrebbero diventare illeggibili.

- Se il MAX è bloccato, **Seriale** e **Archivio** richiedono lo sblocco con il PIN anche allo scadere dell’attesa. Se scegli **Seriale**, puoi configurare il MAX dal browser e confermare le modifiche sul dispositivo. Quando lo blocchi di nuovo, la porta seriale USB e la sessione di configurazione si chiudono.
- **Archivio** riavvia il MAX e sospende la telefonia. Il computer può modificare i file delle unità disponibili, compresa l’intera scheda quando è presente. Attendi la fine delle scritture, espelli ogni unità e scollega il cavo. Prima di cambiare scheda attendi che il MAX confermi lo scollegamento e torni in **Solo ricarica**.
- Per **Archivio** puoi richiedere anche il codice di sblocco o una password USB dedicata. L’accesso protetto non cifra le unità.
- Attiva separatamente tethering LTE e manutenzione del modem sul MAX sbloccato. Il bootloader ROM funziona indipendentemente da jacceOS e al reset può comparire brevemente una porta USB.

Internal è un volume FAT per i file personali, fino a 4 MiB secondo lo spazio disponibile. Identità e archivi di sistema rimangono separati. Le etichette FAT esistenti e il formato della microSD restano invariati. Rifiuta eventuali richieste di formattazione se la scheda contiene dati.

### English

USB transfers use 4 KiB blocks to stay within the MAX controller limit and prevent a restart when reading the drive.

**Charge only** is the USB default, including after an update from 0.5b-12. The prompt may appear even with a wall charger. In **USB Configuration**, change the 10-second timeout or set it to **0** to disable the countdown and automatic selection. To make either data mode the default, read the security warning and confirm.

**USB storage** now presents only the drives available when the session starts. Without a card, the computer sees **jacce Internal**. If the MAX detects a card, it also presents **jacce microSD**. A brief USB bus reset no longer ends the session.

[Install and configure jacce via USB](https://shapeless-knt.github.io/jacce/#en) using a browser with Web Serial. Verify the model and choose **App update** to keep files, keys and settings on a recognized version or **Full installation** to erase the entire flash. Save and verify the private 16 MiB backup before writing. Back up the microSD separately. Full installation requires two confirmations. Type `MAX` for the second one. Losing the keys can make encrypted files on the card unreadable.

- If the MAX is locked, **Serial** and **Storage** require you to unlock it with your PIN even after the timeout. Choose **Serial** to configure your MAX in the browser and confirm changes on the device. Locking it again closes the USB serial port and ends the setup session.
- **Storage** restarts the MAX and pauses phone service. The computer can change files on the available drives, including the entire card when present. Wait for writes to finish, eject each drive and unplug USB. Before changing cards, wait for the MAX to confirm disconnection and return to **Charge only**.
- For **Storage**, you can also require the device passcode or a separate USB password. Access control does not encrypt either drive.
- Start LTE tethering and modem maintenance separately on the unlocked MAX. The ROM bootloader runs independently of jacceOS and a USB port may briefly appear during reset.

Internal is a personal FAT volume up to 4 MiB, depending on available space. Identities and system journals remain separate. The MAX preserves existing FAT labels and the microSD format. Decline format prompts for cards containing data.

### Español

Las transferencias USB usan bloques de 4 KiB para respetar el límite del controlador del MAX y evitar un reinicio al leer la unidad.

**Solo carga** es el modo USB predeterminado, también al actualizar desde la versión 0.5b-12. El selector puede aparecer incluso al conectar un cargador de pared. En **Configuración USB** puedes cambiar la espera de 10 segundos o indicar **0** para desactivar la cuenta atrás y la selección automática. Para elegir cualquiera de los modos de datos como predeterminado, lee el aviso de seguridad y confirma.

**Almacenamiento USB** ahora muestra al ordenador solo las unidades disponibles al iniciar la sesión. Sin tarjeta aparece **jacce Internal**. Si el MAX detecta la tarjeta, también aparece **jacce microSD**. Un breve reinicio del bus USB ya no cierra la sesión.

[Instala y configura jacce por USB](https://shapeless-knt.github.io/jacce/#es) desde un navegador compatible con Web Serial. Verifica el modelo y elige **Actualización de la aplicación** para conservar los archivos, las claves y los ajustes de una versión reconocida o **Instalación completa** para borrar toda la memoria flash. Antes de escribir, guarda y verifica la copia privada de 16 MiB. Guarda la microSD por separado. La instalación completa requiere dos confirmaciones. Escribe `MAX` en la segunda. Sin las claves podrías perder el acceso a los archivos cifrados de la tarjeta.

- Si el MAX está bloqueado, **Serie** y **Almacenamiento** requieren que lo desbloquees con el PIN incluso al terminar la cuenta atrás. Elige **Serie** para configurar el MAX desde el navegador y confirmar los cambios en el dispositivo. Al volver a bloquearlo se cierran el puerto serie USB y la sesión de configuración.
- **Almacenamiento** reinicia el MAX y suspende la telefonía. El ordenador puede modificar los archivos de las unidades disponibles, incluida toda la tarjeta si está presente. Espera a que termine la escritura, expulsa cada unidad y desconecta el cable. Antes de cambiar de tarjeta, espera a que el MAX confirme la desconexión y vuelva a **Solo carga**.
- Para **Almacenamiento** también puedes exigir el código de desbloqueo o una contraseña USB independiente. El control de acceso no cifra los discos.
- Activa por separado la conexión LTE compartida y el mantenimiento del módem en el MAX desbloqueado. El cargador de arranque de la ROM funciona independientemente de jacceOS y al reiniciar puede aparecer brevemente un puerto USB.

Internal es un volumen FAT para archivos personales de hasta 4 MiB según el espacio disponible. Las identidades y los registros internos quedan separados. El MAX conserva las etiquetas FAT existentes y el formato de la microSD. Rechaza cualquier solicitud de formatear una tarjeta que contenga datos.
