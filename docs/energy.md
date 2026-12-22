# jacceOS 0.5b-4 · Gestione energia sul T-Deck MAX

In **Impostazioni → Gestione energia → Profilo energetico** scegli come si comporta il MAX a batteria. Il profilo viene salvato. Per scegliere quali radio lasciare abilitate, tocca la barra di stato.

| Profilo | Quando usarlo | Comportamento in blocco e riposo |
|---|---|---|
| Prestazioni | Il tempo di risposta ha la precedenza | Controlli frequenti, ritentativi Wi-Fi dopo 30 s. |
| Bilanciato | Uso quotidiano, selezione iniziale | Raggruppa il lavoro in background e distanzia i tentativi Wi-Fi fino a 2 min. Il modem rimane sveglio. |
| Massimo risparmio | Per ridurre i consumi con le radio scelte | Ritentativi Wi-Fi fino a 8 min, finestre GNSS più brevi per l’ora, meno interrogazioni e sospensione condizionata del modem. |

**Il riposo LTE è sperimentale.** In Massimo risparmio puoi ricevere in ritardo o perdere chiamate e SMS. Fai una prova di reperibilità prima di affidarti a questo profilo. Se devi essere sempre reperibile lascia Bilanciato. Rete, copertura, sessioni dati e periferiche attive determinano il consumo reale. La sola percentuale di batteria non basta per individuare una causa.

- **Strumenti → Contapassi → Ferma conteggio** conserva il totale. Scegli **Avvia conteggio** per riprendere. In **Avanzate** gestisci il risveglio con movimento e il rilevamento cadute. Il sensore si spegne solo con tutte e tre le funzioni disattivate. Se disattivi il rilevamento cadute perdi gli avvisi automatici.
- In **Gestione energia** trovi anche vibrazione, feedback dei tasti, permesso di registrazione delle note vocali, dati, sincronizzazione, NTP e annunci. La preferenza del microfono riguarda le nuove registrazioni delle note vocali. Il modem gestisce a parte il microfono delle chiamate.
- **Avanzate** mostra corrente, tensione e carica residua. Il **Registro consumi** è spento all’avvio su una nuova installazione. Attivalo solo per le misure e spegnilo alla fine.

La reperibilità e il consumo sul singolo MAX richiedono prove sul campo. Durante le prove tieni disponibile un altro telefono affidabile. Non chiamare numeri di emergenza per i test.

## Cosa cambia

Il comportamento di standby si attiva a dispositivo bloccato o in riposo, a batteria, con illuminazione in riposo, chiamata inattiva e senza allarmi in corso. L'ESP32-S3 conserva lo stato in RAM. La frequenza varia fra 80 e 240 MHz. FreeRTOS può usare il light sleep automatico da 5 tick di inattività invece di 20, se i driver lo consentono. Un interrupt della IMU fa elaborare subito la FIFO senza prolungare da solo la modalità interattiva di due secondi. [Espressif, gestione energetica](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/power_management.html) e [periferiche MAX](https://wiki.lilygo.cc/products/t-deck-series/t-deck-max/).

| Componente | Comportamento e limiti |
|---|---|
| A7682E, LTE e GSM | In Massimo risparmio durante lo standby sospende i campioni extra di segnale ogni 5 s. Su rete registrata e UART libera, dopo 2 s di inattività permette il sonno con DTR alto solo se il routing delle notifiche, RI, il ritardo URC e CSCLK hanno avuto esito positivo. La verifica di riserva CLCC passa da 3 a 12 s solo quando il modem è idoneo. Restano attivi RI, gli eventi di rete e i controlli SMS. [SIMCom, RI e DTR](https://snapeda.s3.amazonaws.com/datasheets/2212-A7682E_Hardware_Design_V1.02.pdf#page=32). |
| Risveglio modem | RI su GPIO7 sveglia il task. GPIO8 riporta DTR basso. Prima dei comandi in coda il driver attende 100 ms e verifica AT. Se la sonda fallisce o rileva una chiamata in standby senza RI dopo il sonno, inibisce ulteriori sonni del modem fino alla reinizializzazione. Un RI assente può comunque far perdere uno squillo breve o ritardare un SMS. Anche [altre prove sul MAX](https://github.com/pnut-labs/design/blob/master/hardware/t-deck-max.md) segnalano problemi di risveglio. |
| Dati e fonia | Nessun cambio forzato di profilo operatore, IMS o modalità dati. In chiamata, durante lavori PDP e con CMUX attivo il modem resta sveglio. Dopo l’avvio di CMUX il canale rimane attivo anche a PPP chiuso fino alla reinizializzazione del modem, impedendo il sonno DTR. Verificare anche la corrente dopo una sessione dati. In ricerca rete resta il precedente intervallo progressivo fino a 60 s per le interrogazioni. |
| Wi-Fi, ESP-NOW | In stazione connessa e risparmio accettato usa MIN_MODEM e lascia al driver i risvegli DTIM. In Bilanciato e Massimo risparmio sospende fisicamente il Wi-Fi fra cicli falliti, conservando la scelta utente e riprovando automaticamente. Lo sblocco annulla l'attesa. Scansione, connessione ed ESP-NOW restano protetti. [Guida Espressif](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/low-power-mode/low-power-mode-wifi.html). |
| Bluetooth LE | Controller in modem sleep con quarzo principale. Rimosso il blocco applicativo permanente in fase Connected. Restano i vincoli del controller e delle fasi di scansione, pairing e avvio. [Opzioni ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/kconfig-reference.html). |
| SX1262 e rete mesh | In Bilanciato il servizio inattivo attende fino a 250 ms, oppure 40 ms con il solo collegamento IP. In Massimo risparmio i limiti sono 500 e 80 ms. Una sessione RRC o altro lavoro di rete può richiedere tempi più brevi. Conserva risveglio radio e priorità al traffico. LoRa disattivata usa il sonno già presente. In ricezione continua non impone finestre che richiederebbero preamboli compatibili. [Semtech SX1262 e AN1200.36](https://www.semtech.com/products/wireless-rf/lora-connect/sx1262). |
| MIA-M10Q | Ricerca iniziale per l'ora fino a 6 min, aggiornamento con ora già valida fino a 90 s, poi attese progressive o aggiornamento giornaliero. In Massimo risparmio, in standby e senza altri lavori di rete prioritari, i limiti scendono rispettivamente a 120 e 45 s. Localizzazione continua, navigazione e richieste di soccorso mantengono le proprie finestre. Valutare il tempo di acquisizione in condizioni difficili. [Manuale u-blox](https://content.u-blox.com/sites/default/files/documents/MIA-M10Q_IntegrationManual_UBX-21028173.pdf). |
| BHI260AP | Se disponibile l'evento di movimento a basso consumo con risveglio, evita il flusso accelerometrico ordinario. Restano i campioni a 50 Hz per cadute e il percorso alternativo quando manca il sensore dedicato. [Bosch, FIFO e HIRQ](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bhi260ap-ds000.pdf). |
| E-paper, luci e input | Dopo ogni aggiornamento invia POF e attende BUSY prima di riscrivere il piano di riferimento. Mantiene i refresh differenziali, le luci automatiche e il risveglio da touch, tasto e tastiera. [Driver di riferimento UC8253](https://github.com/ZinggJM/GxEPD2/blob/master/src/gdeq/GxEPD2_310_GDEQ031T10.cpp) e [TI TCA8418](https://www.ti.com/product/TCA8418). |
| Audio, vibrazione, alimentazione | Conserva lo spegnimento del codec e la gestione dell'amplificatore, lo standby del DRV2605 e il controllo delle alimentazioni XL9555. Nessuna modifica alle protezioni o alla taratura del caricatore. [ES8311](https://files.waveshare.com/wiki/common/ES8311.user.Guide.pdf) e [TI DRV2605](https://www.ti.com/lit/an/sloa189/sloa189.pdf). |

## Prova sul MAX

1. Identificare porta, scheda e versione installata. Conservare il log precedente su microSD. Se manca una misura comparabile, raccoglierla prima dell'aggiornamento. Stessa posizione, copertura, SIM, luminosità, servizi e carico.
2. Verificare il pacchetto con `python scripts/verify-release.py`. Usare `scripts/update-app.py` con esptool 5.7.0 e la porta identificata. La verifica crea un backup privato da 16 MiB. Solo con `--write` aggiorna app0 e la rilegge. Evitare di scrivere l'immagine completa su un dispositivo configurato. Per tornare alla 0.5b-3 usare l'opzione `--restore-0.5b-3-from` con il backup originale della stessa scheda, la porta e `--write`.
3. Eseguire ogni misura senza USB. Aspettare almeno 2 min dopo l'avvio e la stabilizzazione della rete. Misurare 30 min per profilo, ripetere su più avvii. Separare uso attivo, blocco e riposo. Ripetere per una notte il profilo abituale. Il dato decisivo è la riduzione ripetibile dei mAh a parità di servizi.
4. Confrontare radio spente, LoRa sola, LTE sola senza dati, LTE dopo dati su richiesta, LTE con PPP e hub, Wi-Fi connesso, Wi-Fi assente, BLE connesso, Wi-Fi + LTE, LoRa + LTE e combinazione abituale. Aggiungere segnale debole, perdita/rientro rete, GNSS, navigazione, RRC e audio. Per ogni prova annotare quali servizi sono davvero attivi.
5. In blocco e riposo provare chiamate entranti brevi e lunghe e SMS da un secondo telefono in momenti diversi. Verificare tempi, audio bidirezionale, SMS completi, assenza di duplicati e ritorno al sonno. Confrontare con la raggiungibilità iniziale della SIM. Controllare anche ricezione LoRa, riconnessione Wi-Fi, BLE, touch, tastiera, gesto di risveglio, allarme, audio, vibrazione e refresh parziali. Interrompere la prova e ripristinare in caso di regressioni. Nessuna prova fisica di caduta.

## Lettura dei consumi

Il [BQ27220](https://www.ti.com/lit/ug/sluubd4a/sluubd4a.pdf) fornisce corrente, carica residua e percentuale. Con Registro consumi attivo il MAX scrive su microSD in `/jacce/power/energy.csv`, separato da `log.csv`. Le scritture sono raggruppate e possono ritardare di 5 minuti. Spegnere ordinatamente prima di estrarre la scheda.

`python scripts/energy.py log.csv energy.csv` scarta avvio, USB, intervalli mancanti e riavvii. Raggruppa le medie per numero di campioni e il sonno per durata. Corrente negativa significa scarica. Per periodi continui verificare anche la variazione di `rem_mah` divisa per le ore trascorse. La corrente campionata ogni 10 s può perdere picchi. Usare uno strumento esterno se i dati divergono.

* `profile` vale 0 per Prestazioni, 1 per Bilanciato e 2 per Massimo risparmio.
* `sleep_pct` misura il tempo in light sleep della CPU. `modem_sleep` indica il permesso via DTR, senza confermare lo stato interno del modulo.
* `awake` registra i blocchi osservati anche solo per un istante. `ri` conta gli interrupt cumulativi, inclusi quelli estranei alle chiamate. `standby` indica l'idoneità al profilo. `ble` indica attività del servizio.
* `modem=3` indica idle, `data=2` PPP attivo, `wifi=2` Wi-Fi connesso. Il vecchio log non distingue blocco e BLE. Confrontare solo finestre note. I cambi inferiori a 5 s possono essere aggregati.
