## jacceOS 0.5b-4 · LILYGO T-Deck MAX

Apri **Impostazioni → Gestione energia → Profilo energetico**. Il MAX parte con **Bilanciato**. Scegli **Prestazioni** per controlli più frequenti oppure **Massimo risparmio** per ridurre il lavoro in blocco e riposo senza modificare le radio scelte. Tocca **?** per la guida della schermata in italiano, inglese o spagnolo. Le opzioni meno frequenti si trovano in **Avanzate**.

**Il riposo del modem è sperimentale** e richiede conferma in Massimo risparmio. Chiamate e SMS possono arrivare in ritardo o andare persi. Una sessione dati può impedire il riposo anche dopo la disconnessione. In **Gestione energia → Avanzate** controlla corrente e carica residua e attiva il registro su microSD per [misurare i consumi](https://github.com/shapeless-kNt/jacce/blob/main/docs/energy.md).

In **Strumenti → Contapassi** tocca **Ferma conteggio** per conservare i passi già contati. Per spegnere del tutto il sensore, disattiva anche risveglio con movimento e rilevamento cadute in **Avanzate**. Questo disattiva anche gli avvisi automatici di caduta.

Per aggiornare un MAX compatibile da 16 MiB con A7682E usa `scripts/update-app.py`. L’immagine completa sovrascrive le impostazioni NVS. [Istruzioni](https://github.com/shapeless-kNt/jacce/blob/main/README.md)

## English

Open **Settings → Energy management → Power profile**. The MAX starts in **Balanced**. Choose **Performance** for frequent checks or **Maximum savings** to reduce background work when locked or asleep while keeping your radio preferences. Tap **?** for help in English, Italian or Spanish. Look under **Advanced** for less common options.

**Modem sleep is experimental** and requires confirmation in Maximum savings. Calls and SMS may be delayed or missed. A mobile data session can prevent modem sleep even after disconnection. Open **Energy management → Advanced** to see current and remaining charge. Enable the microSD log to [measure battery use](https://github.com/shapeless-kNt/jacce/blob/main/docs/energy.md) (in Italian).

In **Tools → Steps**, tap **Stop counting** to keep your current total. To power down the sensor completely, also turn off motion wake and fall detection under **Advanced**. This disables automatic fall alerts.

Use `scripts/update-app.py` to update a compatible 16 MiB MAX with A7682E. The full image overwrites NVS settings. [Instructions](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md)
