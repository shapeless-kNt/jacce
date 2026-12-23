## jacceOS 0.5b-15 · T-Deck MAX

[Italiano](https://github.com/shapeless-kNt/jacce/blob/0.5b-15/release/NOTES.md#italiano) · [English](https://github.com/shapeless-kNt/jacce/blob/0.5b-15/release/NOTES.md#english) · [Español](https://github.com/shapeless-kNt/jacce/blob/0.5b-15/release/NOTES.md#español)

### Italiano

> [!CAUTION]
> **In emergenza non affidarti soltanto a jacceOS.** Tieni a portata di mano un telefono funzionante. Le chiamate di emergenza e gli avvisi SOS non sono stati verificati dall’inizio alla fine su hardware reale. In modalità Archivio la telefonia è sospesa. **Non fare chiamate di prova al [112](https://digital-strategy.ec.europa.eu/it/policies/112).**

**Trasferimenti USB.** Il MAX riserva più spazio alle code di ricezione e trasmissione USB. Conferma una scrittura al computer solo quando è terminata.

- **jacce Internal** evita copie ripetute della tabella FAT e prepara in anticipo alcuni blocchi liberi. Prima di usarli, verifica che siano stati cancellati correttamente nella sessione in corso. Il volume per i file personali resta separato da chiavi, impostazioni e database privati.
- **jacce microSD** può trasferire un blocco via USB mentre legge o scrive un altro blocco sulla scheda via SPI. Il computer vede l’intera scheda se il MAX la riconosce. In questa versione il driver microSD è stato verificato in simulazione. La velocità su una scheda fisica non è stata misurata.

**Interfaccia.** Le schermate ora usano «Questo dispositivo». La nuova [guida illustrata](https://github.com/shapeless-kNt/jacce/blob/main/docs/guide.it.md) raccoglie le procedure in 13 capitoli.

**Aggiornamento dalla 0.5b-14.** Sblocca il MAX, scegli **Seriale** e usa [Aggiornamento app](https://shapeless-knt.github.io/jacce/#it) per conservare file, chiavi e preferenze USB. Salva e verifica la copia privata della flash e copia la microSD separatamente. **Installazione completa** cancella tutti i 16 MiB della flash dopo due conferme. Alla seconda devi digitare `MAX`. Senza le chiavi originali potresti perdere l’accesso agli archivi cifrati sulla scheda.

**Archivio sospende app e telefonia. Puoi perdere chiamate.** Attendi la fine delle scritture ed espelli tutte le unità del MAX dal computer. Quando conferma l’ultima espulsione, il MAX si riavvia in **Solo ricarica** senza riproporre la scelta USB. Se resta in Archivio, scollega il cavo solo dopo la conferma di rimozione sicura di tutte le unità.

[Guida illustrata](https://github.com/shapeless-kNt/jacce/blob/main/docs/guide.it.md) · [Installa e configura jacce via USB](https://shapeless-knt.github.io/jacce/#it)

### English

> [!CAUTION]
> **Do not rely on jacceOS as your only way to get help in an emergency.** Keep a working phone within reach. Emergency calls and SOS alerts have not been tested end to end on physical hardware. Storage mode suspends phone service. **Never place a test call to [112](https://digital-strategy.ec.europa.eu/en/policies/112).**

**USB transfers.** The MAX allocates more space to the USB receive and transmit queues. It acknowledges a write to the computer only after the write completes.

- **jacce Internal** avoids repeated copies of the file allocation table and prepares free blocks in advance. Before using them, it verifies that they were successfully erased during the current session. The personal file volume stays separate from keys, settings and private databases.
- **jacce microSD** can transfer one block over USB while reading or writing another on the card over SPI. The computer sees the entire card if the MAX recognizes it. The microSD driver was tested in simulation for this release. Transfer speed on a physical card was not measured.

**Interface.** Screens now refer to “This device”. The new [illustrated guide](https://github.com/shapeless-kNt/jacce/blob/main/docs/guide.en.md) groups instructions into 13 chapters.

**Updating from 0.5b-14.** Unlock the MAX, choose **Serial** and select [App update](https://shapeless-knt.github.io/jacce/#en) to keep files, keys and USB preferences. Save and verify the private flash backup and back up the microSD separately. **Full installation** erases all 16 MiB of flash after two confirmations. Type `MAX` for the second one. Losing the original keys can make encrypted archives on the card unreadable.

**Storage pauses apps and phone service. You may miss calls.** Wait for writes to finish and safely eject all MAX drives on the computer. Once it confirms the last ejection, the MAX restarts in **Charge only** without reopening the USB prompt. If it stays in Storage, unplug only after the computer confirms safe removal of every drive.

[Illustrated guide](https://github.com/shapeless-kNt/jacce/blob/main/docs/guide.en.md) · [Install and configure jacce via USB](https://shapeless-knt.github.io/jacce/#en)

### Español

> [!CAUTION]
> **En una emergencia, no dependas únicamente de jacceOS para pedir ayuda.** Ten a mano un teléfono que funcione. Las llamadas de emergencia y los avisos SOS aún no se han probado de principio a fin en un dispositivo físico. El modo Almacenamiento suspende la telefonía. **Nunca llames al [112](https://digital-strategy.ec.europa.eu/es/policies/112) para hacer pruebas.**

**Transferencias USB.** El MAX reserva más espacio para las colas de recepción y transmisión USB. Solo confirma una escritura al ordenador cuando ha terminado.

- **jacce Internal** evita las copias repetidas de la tabla FAT y prepara algunos bloques libres de antemano. Antes de usarlos, comprueba que se hayan borrado correctamente durante la sesión actual. El volumen de archivos personales se mantiene separado de las claves, los ajustes y las bases de datos privadas.
- **jacce microSD** puede transferir un bloque por USB mientras lee o escribe otro en la tarjeta por SPI. El ordenador ve toda la tarjeta si el MAX la reconoce. En esta versión, el controlador de la microSD se ha probado en simulación. No se ha medido la velocidad con una tarjeta física.

**Interfaz.** Las pantallas ahora muestran «Este dispositivo». La nueva [guía ilustrada](https://github.com/shapeless-kNt/jacce/blob/main/docs/guide.es.md) reúne las instrucciones en 13 capítulos.

**Actualización desde la versión 0.5b-14.** Desbloquea el MAX, elige **Serie** y selecciona [Actualización de la aplicación](https://shapeless-knt.github.io/jacce/#es) para conservar archivos, claves y preferencias USB. Guarda y verifica la copia privada de la memoria flash y haz otra copia de la microSD por separado. **Instalación completa** borra los 16 MiB de memoria flash tras dos confirmaciones. Escribe `MAX` en la segunda. Sin las claves originales podrías perder el acceso a los archivos cifrados de la tarjeta.

**Almacenamiento suspende las aplicaciones y la telefonía. Puedes perder llamadas.** Espera a que termine la escritura y expulsa de forma segura todas las unidades del MAX desde el ordenador. Tras confirmar la última expulsión, el MAX se reinicia en **Solo carga** sin volver a mostrar el selector USB. Si sigue en Almacenamiento, desconecta el cable solo cuando el ordenador confirme que puedes retirar todas las unidades con seguridad.

[Guía ilustrada](https://github.com/shapeless-kNt/jacce/blob/main/docs/guide.es.md) · [Instala y configura jacce por USB](https://shapeless-knt.github.io/jacce/#es)
