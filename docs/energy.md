# jacceOS 0.5b-15 · Gestione energia sul T-Deck MAX

Apri **Impostazioni → Gestione energia → Profilo energetico**. Il MAX salva la scelta e mantiene abilitate le radio che hai selezionato. Per cambiare radio e luci, tocca la barra di stato.

| Profilo | Quando usarlo | Comportamento in blocco e riposo |
|---|---|---|
| Prestazioni | Privilegi la rapidità di risposta | Controlli frequenti, nuovi tentativi Wi-Fi dopo 30 s. |
| Bilanciato | Uso quotidiano, profilo predefinito | Raggruppa il lavoro in background e distanzia i tentativi Wi-Fi fino a 2 min. |
| Massimo risparmio | Vuoi ridurre il lavoro a batteria con le radio scelte | Meno letture facoltative del segnale, tentativi Wi-Fi distanziati fino a 8 min, finestre GNSS più brevi per l’ora. In condizioni idonee la CPU può scendere a 40 MHz. |

**Quando il modem è acceso, tutti i profili tengono la porta seriale in ascolto.** Per ricevere chiamate e SMS scegli **LTE voce** o **LTE v+d**. Il blocco dello schermo e la modalità Riposo lasciano attivi i servizi selezionati. La reperibilità dipende anche dalla SIM, dalla copertura e dalla rete. Il profilo energetico lascia invariati i parametri IMS e non garantisce VoLTE.

## Scegliere quando usare i dati LTE

La modalità LTE e il profilo energetico si scelgono separatamente. Tocca la barra di stato e poi il riquadro LTE per passare da **LTE off** a **LTE dati**, **LTE voce**, **LTE v+d** e di nuovo **LTE off**. In alternativa apri **Gestione energia → Attività in background → Modalità LTE** oppure **Impostazioni → Connessioni → Rete mobile → Modalità LTE**.

- Scegli **LTE off** per spegnere il modem.
- Scegli **LTE dati** per sospendere sul MAX l’accesso alle chiamate ordinarie e agli SMS. La rete può continuare a consegnarli. Il MAX conserva gli SMS senza avvisi e silenzia le chiamate senza rifiutarle. Possono risultare perse. I comandi di emergenza restano disponibili.
- Scegli **LTE voce** per usare chiamate e SMS senza sessioni dati PPP.
- Scegli **LTE v+d** per chiamate, SMS e dati mobili.

Solo **LTE dati** e **LTE v+d** mostrano il controllo **Dati mobili**. Il MAX ricorda la scelta quando riattivi i dati. La prima volta usa **Su richiesta**.

| Scelta | Effetto |
|---|---|
| **Su richiesta** | Le app, la sincronizzazione e i messaggi in coda da 15 s possono aprire i dati LTE se la priorità di rete lo permette. **Sync periodico** è disattivato all’origine. Una sessione Chat RRC su TCP può mantenere attivi i dati anche in blocco. |
| **Sempre attivo** | Mantiene il collegamento dati quando possibile. Usalo per il [tethering USB](USB-LTE.md) o se ti serve una connessione continua. Può aumentare i consumi. |

### Reticulum e Chat RRC

Il MAX cerca il servizio RRC salvato di norma prima su Wi-Fi, poi su LTE e infine su LoRa. Rispetta le radio abilitate, la priorità IP esplicita, i dati disattivati e il silenzio radio. Se il collegamento rimane inattivo, il MAX attende l’esito dell’ultima verifica prima di ricreare la sessione. Una risposta in tempo evita una riconnessione inutile. Durante un’interruzione la ricezione dei messaggi può fermarsi. Il MAX distanzia i tentativi in base al profilo energetico e rientra nelle stanze salvate appena possibile. La consegna richiede un servizio raggiungibile. Se non ti serve restare collegato, **Disconnetti** sospende il ripristino automatico della sessione.

**Gravity** in **Connessioni → Reticulum → Avanzate** modifica la preferenza tra percorsi Reticulum. La [guida ai percorsi](guide.it.md#gravity-e-percorsi-reticulum) illustra i valori per LoRa, TCP via Wi-Fi e TCP via LTE. Per scegliere quale rete IP usare apri **Reticulum su IP → Priorità uplink**.

### Confrontare i consumi LTE

Il modem può consumare energia anche senza registrazione IMS. Per capire quanto incide la rete, confronta nello stesso luogo LTE con **Modalità LTE → Voce e SMS**, LTE prima e dopo una sessione **Su richiesta** e LTE con **Sempre attivo**. Controlla segnale, registrazione e stato del collegamento in [Diagnostica modem](T-Deck-MAX.md#connessione-e-servizi). Una variazione dell’1% nell’indicatore della batteria, da sola, non identifica la causa.

### Se i dati LTE non si collegano

Se il modem rifiuta ripetutamente la configurazione IPv4, il MAX interrompe il tentativo dati. Può quindi provare [IPv4 sullo stesso APN](apn-directory.md#ipv4-per-ppp) se la linea è libera e IMS risulta disconnesso. Il cambio di profilo comporta una breve interruzione del servizio. Se i tentativi continuano a fallire, la pausa tra gli avvii passa da 1 a 2, 4 e infine 8 minuti. L'attesa si azzera dopo una chiamata, una nuova inizializzazione del modem, un cambio di profilo riuscito, una richiesta manuale, una connessione riuscita o la fine della richiesta. Chiamate e SMS non aspettano questo timer.

Il messaggio seriale `IPCP refusal loop stopped` indica che durante l'avvio di PPP sono arrivati almeno 32 rifiuti o controproposte IPv4 in meno di 3 secondi senza conferma intermedia. Il controllo verifica le trame [PPP](https://www.rfc-editor.org/rfc/rfc1662) e riconosce le risposte [IPCP](https://www.rfc-editor.org/rfc/rfc1332). Per altri casi senza IPv4 rimane il limite di 45 secondi. Controlla la [configurazione dati](apn-directory.md) prima di intervenire sul profilo della SIM.

## Altri controlli

- **Strumenti → Contapassi → Ferma conteggio** conserva il totale. Scegli **Avvia conteggio** per riprendere. In **Avanzate** gestisci il risveglio con movimento e il rilevamento cadute. Il sensore si spegne solo con tutte e tre le funzioni disattivate. Se disattivi il rilevamento cadute perdi gli avvisi automatici.
- **Gestione energia → Sensore di movimento** riunisce contapassi, risveglio con movimento e rilevamento cadute.
- **Gestione energia → Suono e vibrazione** controlla anche la risposta dei tasti. Disattivare la vibrazione la esclude per chiamate, notifiche e sveglie. La preferenza del microfono riguarda le nuove registrazioni delle note vocali. Il modem gestisce a parte il microfono delle chiamate.
- **Gestione energia → Attività in background** gestisce anche NTP automatico, annunci e nodo di propagazione.
- **Gestione energia → Avanzate** mostra corrente, tensione e carica residua quando il misuratore è disponibile. Il **Registro consumi** è disattivato su una nuova installazione. Attivalo per le misure e spegnilo alla fine.

## Come il MAX mantiene la ricezione

- **Porta seriale.** Con il modem acceso il MAX mantiene DTR basso su GPIO8 e invia `AT+CSCLK=0`. Nessun profilo richiede la sospensione dell’A7682E via DTR. L’ingresso RI su GPIO7 e la ricezione UART segnalano eventi al firmware. Vedi [SIMCom A7682E, RI e DTR](https://cdn.promelec.ru/upload/items/2023/02/09/A7682E_.pdf#page=32) e [manuale AT A76XX, §§10.2.7–10.2.10](https://edgehax.com/wp-content/uploads/2023/12/A7672S_Series_AT_Command_Manual_V1.09.pdf#page=263).
- **Chiamate e SMS.** Il firmware ascolta gli eventi del modem. Quando il modem è inattivo, il MAX programma un controllo chiamate di riserva con `AT+CLCC` ogni 3 s in tutti i profili. Un comando già in corso può ritardarne l’esecuzione. Dopo una sessione dati ricontrolla chiamate e messaggi sulla SIM. In Massimo risparmio riduce i campioni extra di segnale mantenendo i controlli di registrazione. Vedi [SIMCom, elenco delle chiamate](https://edgehax.com/wp-content/uploads/2023/12/A7672S_Series_AT_Command_Manual_V1.09.pdf#page=184).
- **Canale dati.** CMUX permette di usare la stessa UART per i comandi AT (DLCI 1) e per i dati (DLCI 2). Dopo la chiusura di PPP, se il canale dati resta inutilizzato e il modem è libero, il MAX richiede il rilascio del solo DLCI 2 con `DISC`. La soglia di inattività è di 10 s in standby con Massimo risparmio e di 30 s negli altri casi. Il canale di controllo e quello AT rimangono aperti. Se manca la conferma, il MAX registra l’esito incerto e richiede una nuova apertura alla prossima sessione dati. Vedi [ETSI TS 127 010, §§5.4.1–5.4.2](https://www.etsi.org/deliver/etsi_ts/127000_127099/127010/18.00.00_60/ts_127010v180000p.pdf#page=23) e [gestione del canale dati nel MAX](../src/boards/tdeckmax/app/PhoneTransport.h).

## CPU e periferiche

Il profilo di standby si applica a batteria, con MAX bloccato o in riposo, luci spente, nessuna chiamata e nessun allarme in corso. L’ESP32-S3 conserva lo stato in RAM e adatta la frequenza fino a 240 MHz. Il minimo ordinario è 80 MHz. In Massimo risparmio il firmware può richiedere un minimo di 40 MHz tra le sessioni dati, se il sistema è inattivo e le note vocali non sono in uso. I driver possono richiedere frequenze più alte.

Il firmware impedisce il *light sleep* automatico dell’ESP32-S3 mentre il modem è acceso per mantenere la UART in ricezione. La CPU può ancora ridurre la frequenza e attendere eventi. A modem spento il *light sleep* dipende dagli altri servizi e dai vincoli dei driver. Vedi [Espressif, frequenze e blocchi di alimentazione](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/power_management.html) e [periferiche MAX](https://wiki.lilygo.cc/products/t-deck-series/t-deck-max/).

| Componente | Comportamento e limiti |
|---|---|
| Wi-Fi, ESP-NOW | Le tacche nella barra di stato usano il segnale della rete connessa già letto per le impostazioni, senza scansioni aggiuntive. In stazione connessa e risparmio accettato usa MIN_MODEM e lascia al driver i risvegli DTIM. In Bilanciato e Massimo risparmio sospende fisicamente il Wi-Fi fra cicli falliti, conservando la scelta utente e riprovando automaticamente. Lo sblocco annulla l'attesa. Scansione, connessione ed ESP-NOW restano protetti. [Guida Espressif](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/low-power-mode/low-power-mode-wifi.html). |
| Bluetooth LE | Il controller BLE usa il proprio risparmio energetico con quarzo principale. La sola connessione BLE non impone un blocco applicativo permanente. Restano i vincoli del controller e delle fasi di scansione, pairing e avvio. [Opzioni ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/kconfig-reference.html). |
| SX1262 e rete mesh | In Bilanciato il servizio inattivo attende fino a 250 ms, oppure 40 ms con il solo collegamento IP. In Massimo risparmio i limiti sono 500 e 80 ms. Una sessione RRC o altro lavoro di rete può richiedere tempi più brevi. Conserva risveglio radio e priorità al traffico. LoRa disattivata usa il sonno già presente. In ricezione continua non impone finestre che richiederebbero preamboli compatibili. [Semtech SX1262 e AN1200.36](https://www.semtech.com/products/wireless-rf/lora-connect/sx1262). |
| MIA-M10Q | Ricerca iniziale per l'ora fino a 6 min, aggiornamento con ora già valida fino a 90 s, poi attese progressive o aggiornamento giornaliero. In Massimo risparmio, in standby e senza altri lavori di rete prioritari, i limiti scendono rispettivamente a 120 e 45 s. Localizzazione continua, navigazione e richieste di soccorso mantengono le proprie finestre. Valutare il tempo di acquisizione in condizioni difficili. [Manuale u-blox](https://content.u-blox.com/sites/default/files/documents/MIA-M10Q_IntegrationManual_UBX-21028173.pdf). |
| BHI260AP | Se disponibile l'evento di movimento a basso consumo con risveglio, evita il flusso accelerometrico ordinario. Restano i campioni a 50 Hz per cadute e il percorso alternativo quando manca il sensore dedicato. [Bosch, FIFO e HIRQ](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bhi260ap-ds000.pdf). |
| E-paper, luci e input | Dopo ogni aggiornamento invia POF e attende BUSY prima di riscrivere il piano di riferimento. Mantiene i refresh differenziali, le luci automatiche e il risveglio da touch, tasto e tastiera. [Driver di riferimento UC8253](https://github.com/ZinggJM/GxEPD2/blob/master/src/gdeq/GxEPD2_310_GDEQ031T10.cpp) e [TI TCA8418](https://www.ti.com/product/TCA8418). |
| Audio, vibrazione, alimentazione | Conserva lo spegnimento del codec e la gestione dell'amplificatore, lo standby del DRV2605 e il controllo delle alimentazioni XL9555. Nessuna modifica alle protezioni o alla taratura del caricatore. [ES8311](https://files.waveshare.com/wiki/common/ES8311.user.Guide.pdf) e [TI DRV2605](https://www.ti.com/lit/an/sloa189/sloa189.pdf). |

## Prova sul MAX

**Durante le prove tieni disponibile un altro telefono affidabile. Non chiamare numeri di emergenza per i test.** La durata della batteria e la reperibilità richiedono misure sul singolo dispositivo.

1. Annota porta, modello e versione installata. Conserva una copia dei registri precedenti. Per confrontare due versioni mantieni costanti posizione, copertura, SIM, luminosità, servizi e carico.
2. Verifica il pacchetto con `python scripts/verify-release.py` e segui le [istruzioni di aggiornamento](guide.it.md#installazione-e-aggiornamento-dal-browser). Lo script `update-app.py` senza `--write` controlla il MAX e ne salva una copia privata da 16 MiB. Conserva il backup originale della stessa scheda per il ripristino. Le opzioni disponibili sono elencate da `python scripts/update-app.py --help`.
3. Attiva il registro e scollega l’USB. Aspetta almeno 2 min dopo l’avvio e la stabilizzazione della rete. Misura almeno 30 min per profilo, ripetendo su più avvii. Separa uso attivo, blocco e riposo. Ripeti per una notte il profilo abituale. Valuta la riduzione ripetibile dei mAh a parità di servizi.
4. Confronta radio spente, LoRa sola, LTE in ciascuna delle tre modalità attive, con **Su richiesta** e **Sempre attivo** dove disponibili, Wi-Fi connesso o assente, BLE connesso, Wi-Fi con LTE, LoRa con LTE e la combinazione abituale. Annota segnale debole, perdita o ritorno della rete, GNSS, navigazione, RRC e audio.
5. Con un secondo telefono prova chiamate in entrata brevi e lunghe e SMS in blocco e riposo. Ripeti prima, durante e dopo una sessione dati. Controlla tempi, audio bidirezionale, SMS completi e assenza di duplicati. Apri una nuova sessione dati per verificare la riconnessione. Verifica anche ricezione LoRa, Wi-Fi, BLE, touch, tastiera, gesto di risveglio, allarme, audio, vibrazione e aggiornamenti del display. Interrompi la prova e torna alla configurazione precedente se il servizio peggiora. Evita prove fisiche di caduta.

## Lettura dei consumi

Il [BQ27220](https://www.ti.com/lit/ug/sluubd4a/sluubd4a.pdf) fornisce corrente, carica residua e percentuale. Con **Registro consumi** attivo il MAX scrive sulla microSD in `/jacce/power/energy.csv`. Le scritture sono raggruppate e possono ritardare di 5 minuti. Spegni ordinatamente prima di estrarre la scheda.

Copia il file sul computer. Dalla radice del progetto esegui `python scripts/energy.py energy.csv`. Per includere anche il vecchio formato usa `python scripts/energy.py log.csv energy.csv`. Lo script scarta avvio, USB, intervalli mancanti e riavvii. Pesa la corrente media per numero di campioni e il tempo in *light sleep* per durata.

Una corrente negativa indica scarica. Per periodi continui dividi il calo di `rem_mah` per le ore trascorse per stimare la corrente media in mA. Il campionamento può perdere picchi. Se i risultati divergono, confrontali con uno strumento esterno.

- `profile` vale 0 per Prestazioni, 1 per Bilanciato e 2 per Massimo risparmio.
- `cpu_mhz` riporta il limite inferiore configurato per la CPU. La frequenza istantanea può essere maggiore.
- `sleep_pct` misura il tempo in *light sleep* della CPU. Con il modem acceso è previsto un valore vicino a zero. `modem_sleep` registra il livello DTR, che resta a 0 durante il normale funzionamento del modem nella 0.5b-15.
- `awake` registra i blocchi osservati anche solo per un istante. `ri` conta gli interrupt cumulativi, inclusi quelli estranei alle chiamate. `standby` indica l’idoneità al profilo. `ble` indica attività del servizio.
- `modem=3` indica un modem inattivo, `data=2` PPP attivo, `wifi=2` Wi-Fi connesso. Il vecchio registro non distingue blocco e BLE. Confronta solo finestre note. I cambi inferiori a 5 s possono essere aggregati.
