## jacceOS 0.5b-5 · LILYGO T-Deck MAX

**Il modem resta in ascolto anche a schermo bloccato.** Con il modem acceso, tutti i profili mantengono attiva la porta seriale per chiamate e SMS. Quando il modem è inattivo, il MAX programma un controllo chiamate di riserva ogni 3 secondi. Dopo una sessione LTE ricontrolla chiamate e messaggi e può chiudere il solo canale dati. La disponibilità del servizio e di VoLTE dipende da copertura, SIM, operatore e modem.

In **Impostazioni → Gestione energia → Profilo energetico** scegli **Massimo risparmio** per ridurre i controlli facoltativi e il lavoro in background con le radio selezionate. La CPU può scendere a 40 MHz quando il dispositivo è inattivo e le periferiche lo consentono. **Bilanciato** è il profilo predefinito. **Prestazioni** privilegia la rapidità di risposta.

In **Gestione energia → Attività in background → Dati mobili** scegli **Su richiesta** per collegarti quando serve, oppure **No** se vuoi lasciare acceso il modem solo per chiamate e SMS. In **Gestione energia → Avanzate** controlla corrente e carica residua. Il registro su microSD ti permette di [confrontare i consumi sul tuo MAX](https://github.com/shapeless-kNt/jacce/blob/main/docs/energy.md). L’autonomia effettiva va misurata con la tua rete e le tue app.

In **Strumenti → Contapassi** tocca **Ferma conteggio** per conservare i passi già contati. Per spegnere del tutto il sensore, disattiva anche risveglio con movimento e rilevamento cadute in **Avanzate**. Questo disattiva anche gli avvisi automatici di caduta.

Per aggiornare un MAX compatibile da 16 MiB con A7682E usa `scripts/update-app.py`. L’immagine completa sovrascrive le impostazioni NVS. [Istruzioni](https://github.com/shapeless-kNt/jacce/blob/main/README.md)

## English

**The modem keeps listening when the screen is locked.** With the modem on, all profiles keep the serial port active for calls and SMS. When the modem is idle, the MAX schedules a backup call check every 3 seconds. After an LTE session, it checks again for calls and messages and can close the data channel while keeping the command channel open. Service and VoLTE availability depend on coverage, SIM, carrier and modem.

Choose **Maximum savings** in **Settings → Energy management → Power profile** to reduce optional checks and background activity while keeping your selected radios enabled. The CPU can drop to 40 MHz when idle if the peripherals allow it. **Balanced** is the default. **Performance** prioritizes responsiveness.

Under **Energy management → Background activity → Mobile data**, choose **On demand** to connect when needed or **Off** to keep the modem on for calls and SMS only. Check current and remaining charge in **Energy management → Advanced**. Use the microSD log to [compare battery use on your MAX](https://github.com/shapeless-kNt/jacce/blob/main/docs/energy.md) (in Italian). Actual battery life depends on your network and apps.

In **Tools → Steps**, tap **Stop counting** to keep your current total. To power down the sensor completely, also turn off motion wake and fall detection under **Advanced**. This disables automatic fall alerts.

Use `scripts/update-app.py` to update a compatible 16 MiB MAX with A7682E. The full image overwrites NVS settings. [Instructions](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md)
