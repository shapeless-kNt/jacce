[English](https://github.com/shapeless-kNt/jacce/blob/0.5e/release/NOTES.md#english) · [Italiano](https://github.com/shapeless-kNt/jacce/blob/0.5e/release/NOTES.md#italiano) · [Español](https://github.com/shapeless-kNt/jacce/blob/0.5e/release/NOTES.md#español)

## English

### What's new in 0.5e

- **The main Settings page fits on one screen.** Device, Connections, Notifications and Energy each have a short description. Find and contextual help stay in the header.
- **Cellular settings** separate services, radio technology, operator, SIM, mobile data, calls, diagnostics and the modem. USB and internet priority are in Connections. Adding a ninth Wi-Fi network asks before replacing a saved entry.
- **Lock screen.** Feedback starts on the unlock handle. The keyboard and its light rest while locked. Delete on an empty PIN takes you straight back to the lock screen.
- **Power profiles.** On battery power, the MAX can request minimum CPU frequencies of 40 MHz in Eco quick, 20 MHz in Balanced and 10 MHz in Maximum savings when idle in standby. The CPU can still reach 240 MHz. The profiles keep the radio services you selected.
- **Background activity.** Balanced and Maximum savings space out idle SSH and IRC checks. A secure BLE link can stay open while the CPU sleeps. The lock screen updates the clock, signal and notifications independently. Scheduled RSS downloads wait while both Wi-Fi and mobile data are disabled.
- **Messaging and radio.** This release integrates work from [Bothy](https://github.com/Metro-Olografix/bothy/tree/8f0b7f8473ed5b45fb7f0d4a95e1c3b3599099bb) on LoRa preambles, changes to radio settings, multi-part RRC room lists and distinct timestamps for repeated LXMF messages. The editor keeps text when a room refuses a submission.
- The [illustrated guide](https://github.com/shapeless-kNt/jacce/blob/0.5e/docs/guide.en.md) and [USB installer](https://shapeless-knt.github.io/jacce/#en) follow the new menus.

**Updating a T-Deck MAX with A7682E.** Save a private backup under **Device → Backup & restore**. You can update the previous 0.5e build with **App update** in the USB installer or [`scripts/update-app.py`](https://github.com/shapeless-kNt/jacce/blob/0.5e/scripts/update-app.py). Both methods keep settings, keys and files on a recognized installation with an active, stable `app0` slot. **Full installation erases internal flash.** The partition layout and modem firmware stay unchanged.

## Italiano

### Novità della 0.5e

- **Impostazioni in una schermata.** Dispositivo, Connessioni, Notifiche ed Energia hanno una descrizione breve. Cerca e la guida contestuale restano in alto.
- **Cellulare** separa servizi, tecnologia di rete, operatore, SIM, dati, telefono, diagnostica e modem. USB e priorità Internet sono in Connessioni. Prima di sostituire una delle otto reti Wi-Fi salvate, il MAX chiede conferma.
- **Blocco schermo.** Il feedback parte dalla maniglia di sblocco. Tastiera e relativa luce restano a riposo. Il tasto di cancellazione con il PIN vuoto riporta subito al blocco.
- **Profili energetici.** A batteria, durante le pause in standby, il MAX può richiedere frequenze minime della CPU di 40 MHz con Eco rapido, 20 MHz con Bilanciato e 10 MHz con Massimo risparmio. Il massimo resta 240 MHz. I profili mantengono i servizi radio selezionati.
- **Attività in background.** Bilanciato e Massimo risparmio distanziano le letture di SSH e IRC quando non c’è traffico. Una connessione BLE sicura può restare aperta mentre la CPU è sospesa. La schermata di blocco aggiorna separatamente ora, segnale e notifiche. Gli aggiornamenti RSS programmati attendono quando Wi-Fi e dati mobili sono entrambi disattivati.
- **Messaggi e radio.** La versione integra il lavoro di [Bothy](https://github.com/Metro-Olografix/bothy/tree/8f0b7f8473ed5b45fb7f0d4a95e1c3b3599099bb) sui preamboli LoRa, sui cambi di impostazioni radio, sugli elenchi RRC in più parti e sui riferimenti temporali distinti per messaggi LXMF ripetuti. L’editor conserva il testo se la stanza rifiuta l’invio.
- La [guida illustrata](https://github.com/shapeless-kNt/jacce/blob/0.5e/docs/guide.it.md) e l’[installer USB](https://shapeless-knt.github.io/jacce/#it) seguono i nuovi menu.

**Aggiornamento del T-Deck MAX con A7682E.** Salva prima una copia privata in **Dispositivo → Backup e ripristino**. Puoi aggiornare la precedente 0.5e con **Aggiornamento app** nell’installer USB o con [`scripts/update-app.py`](https://github.com/shapeless-kNt/jacce/blob/0.5e/scripts/update-app.py). Entrambe le procedure conservano impostazioni, chiavi e file su un’installazione riconosciuta con lo slot `app0` attivo e stabile. **L’installazione completa cancella la flash interna.** La tabella delle partizioni e il firmware del modem restano invariati.

## Español

### Novedades de la 0.5e

- **Ajustes en una pantalla.** Dispositivo, Conexiones, Notificaciones y Energía incluyen una breve descripción. Buscar y la ayuda contextual siguen en la cabecera.
- **Red móvil** separa servicios, tecnología de red, operador, SIM, datos, teléfono, diagnóstico y módem. USB y prioridad de Internet están en Conexiones. Antes de sustituir una de las ocho redes Wi-Fi guardadas, el MAX pide confirmación.
- **Pantalla de bloqueo.** La respuesta táctil comienza en el tirador de desbloqueo. El teclado y su luz permanecen en reposo. Al pulsar borrar con el PIN vacío vuelves al bloqueo.
- **Perfiles de energía.** Con alimentación por batería, en las pausas durante el reposo, el MAX puede solicitar frecuencias mínimas de CPU de 40 MHz en Eco rápido, 20 MHz en Equilibrado y 10 MHz en Ahorro máximo. La frecuencia máxima sigue siendo 240 MHz. Los perfiles mantienen los servicios de radio seleccionados.
- **Actividad en segundo plano.** Equilibrado y Ahorro máximo espacian las lecturas de SSH e IRC cuando no hay tráfico. Una conexión BLE segura puede permanecer abierta mientras la CPU está en reposo. La pantalla de bloqueo actualiza por separado la hora, la señal y las notificaciones. Las actualizaciones RSS programadas esperan si el Wi-Fi y los datos móviles están desactivados.
- **Mensajes y radio.** Esta versión incorpora el trabajo de [Bothy](https://github.com/Metro-Olografix/bothy/tree/8f0b7f8473ed5b45fb7f0d4a95e1c3b3599099bb) sobre preámbulos LoRa, cambios de ajustes de radio, listas de salas RRC en varias partes y marcas de tiempo distintas para mensajes LXMF repetidos. El editor conserva el texto si una sala rechaza el envío.
- La [guía ilustrada](https://github.com/shapeless-kNt/jacce/blob/0.5e/docs/guide.es.md) y el [instalador USB](https://shapeless-knt.github.io/jacce/#es) siguen los nuevos menús.

**Actualización del T-Deck MAX con A7682E.** Guarda primero una copia privada en **Dispositivo → Copia y restauración**. Puedes actualizar la edición anterior de la 0.5e con **Actualización de la aplicación** en el instalador USB o con [`scripts/update-app.py`](https://github.com/shapeless-kNt/jacce/blob/0.5e/scripts/update-app.py). Ambos métodos conservan ajustes, claves y archivos en una instalación reconocida con la partición `app0` activa y estable. **La instalación completa borra la memoria flash interna.** Se mantienen la tabla de particiones y el firmware del módem.
