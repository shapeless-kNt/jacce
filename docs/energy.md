# jacceOS 0.5e · Energia sul T-Deck MAX

Apri **Impostazioni → Energia → Profilo energetico**. Il MAX salva la scelta e mantiene abilitate le radio che hai selezionato. Per cambiare radio e luci, tocca la barra di stato.

I tempi in tabella descrivono le impostazioni del firmware. L’autonomia effettiva e la ricezione dipendono anche dalla rete, dalla batteria e dalle attività in corso.

| Profilo | Luce su pagina inattiva | Controllo LTE di riserva con limite 90 s | Con limite 5 min | Attesa massima tra cicli Wi-Fi falliti |
|---|---:|---:|---:|---:|
| Eco rapido | 45 s | 30 s | 30 s | 1 min |
| Bilanciato (predefinito) | 30 s | 60 s | 60 s | 2 min |
| Massimo risparmio | 15 s | 90 s | 5 min | 8 min |

In **Energia → Risparmio energetico → Intervallo controllo modem**, il valore iniziale è **90 s**. Scegliendo **3 s**, il controllo di riserva resta a 3 s in tutti i profili. La verifica frequente può impedire al modem di restare a riposo. **Se RI non funziona, un intervallo lungo può far perdere chiamate brevi.** Prima di fare affidamento su un intervallo lungo verifica la ricezione con il tuo operatore e lo schermo bloccato.

Con la sola **Voce e SMS** su LTE, schermo bloccato, sensori di movimento inattivi e risvegli disponibili, il controllo dell’interfaccia può allinearsi al secondo in tutti i profili. **Eco rapido** mantiene 500 ms quando il controllo intermedio è necessario, ad esempio in presenza di una sveglia abilitata o di batteria al 15% o meno. Chiamate e SMS continuano a notificare direttamente l’interfaccia.

**In blocco**, il MAX sospende la scansione della matrice della tastiera, ne esclude l’interrupt dal risveglio e spegne la retroilluminazione. Per distinguere un tocco sul pomello dai contatti indesiderati deve leggere il primo rapporto del sensore tattile. Un gesto iniziato fuori dal pomello resta escluso fino al rilascio, senza vibrazione né apertura della finestra di attività rapida. Il [tastierino PIN](T-Deck-MAX.md#blocco-e-sblocco), gli avvisi attivi e il comando fisico di emergenza conservano la propria gestione.

**Autonomia sul MAX.** La voce **Uso attuale** mostra la previsione del misuratore. Per **In blocco**, il MAX richiede almeno 10 minuti di campionamento stabile a batteria per ogni profilo. La stima usa la capacità residua aggiornata e il consumo osservato. Rimane in RAM per un’ora dall’ultimo aggiornamento valido. USB, variazioni delle radio o cambi di rete rilevati possono azzerarla. Un valore assente indica che mancano dati utilizzabili. Un consumo variabile riduce la precisione della previsione.

Per ricevere chiamate e SMS scegli **Voce e SMS** o **Voce, SMS e dati**. Il blocco dello schermo e la modalità Riposo lasciano attivi i servizi selezionati. La reperibilità dipende anche dalla SIM, dalla copertura e dalla rete. Il profilo energetico lascia invariati i parametri IMS e non garantisce VoLTE.

## Scegliere quando usare i dati LTE

Servizi cellulari, tecnologia di rete e profilo energetico si scelgono separatamente. Tocca la barra di stato e il riquadro cellulare oppure apri **Impostazioni → Connessioni → Cellulare → Servizi cellulari**. Il [riquadro](T-Deck-MAX.md#connessione-e-servizi) mostra la famiglia della rete attiva quando è nota.

- Scegli **Spento** per spegnere il modem.
- Scegli **Solo dati** per sospendere sul MAX l’accesso alle chiamate ordinarie e agli SMS. La rete può continuare a consegnarli. Il MAX conserva gli SMS senza avvisi e silenzia le chiamate senza rifiutarle. Possono risultare perse. I comandi di emergenza restano disponibili.
- Scegli **Voce e SMS** per usare chiamate e SMS senza sessioni dati PPP.
- Scegli **Voce, SMS e dati** per chiamate, SMS e dati mobili.

Con **Solo dati** o **Voce, SMS e dati** puoi impostare **Cellulare → Dati cellulare → Connessione**. Il MAX ricorda la scelta quando riattivi i dati. La prima volta usa **Su richiesta**.

| Scelta | Effetto |
|---|---|
| **Su richiesta** | Le app, la sincronizzazione e i messaggi in coda da 15 s possono aprire i dati LTE se la priorità di rete lo permette. **Sync periodico** è disattivato all’origine. Una sessione Chat RRC su TCP può mantenere attivi i dati anche in blocco. |
| **Sempre attivo** | Mantiene il collegamento dati quando possibile. Usalo per il [tethering USB](USB-LTE.md) o se ti serve una connessione continua. Può aumentare i consumi. |

### Reticulum e Chat RRC

Il MAX cerca il servizio RRC salvato di norma prima su Wi-Fi, poi su LTE e infine su LoRa. Rispetta le radio abilitate, la priorità IP esplicita, i dati disattivati e il silenzio radio. Se il collegamento rimane inattivo, il MAX attende l’esito dell’ultima verifica prima di ricreare la sessione. Una risposta in tempo evita una riconnessione inutile. Durante un’interruzione la ricezione dei messaggi può fermarsi. Il MAX distanzia i tentativi in base al profilo energetico e rientra nelle stanze salvate appena possibile. La consegna richiede un servizio raggiungibile. Se non ti serve restare collegato, **Disconnetti** sospende il ripristino automatico della sessione.

**Gravity** in **Connessioni → Reticulum → Instradamento** modifica la preferenza tra percorsi Reticulum. La [guida ai percorsi](guide.it.md#gravity-e-percorsi-reticulum) illustra i valori per LoRa, TCP via Wi-Fi e TCP via LTE. Per scegliere quale rete IP usare apri **Connessioni → Priorità Internet**.

### Confrontare i consumi LTE

Il modem può consumare energia anche senza registrazione IMS. Per capire quanto incide la rete, confronta nello stesso luogo LTE con **Servizi cellulari → Voce e SMS**, LTE prima e dopo una sessione **Su richiesta** e LTE con **Sempre attivo**. Controlla segnale, registrazione e stato del collegamento in [Cellulare → Diagnostica](T-Deck-MAX.md#connessione-e-servizi). Una variazione dell’1% nell’indicatore della batteria, da sola, non identifica la causa.

### Se i dati LTE non si collegano

Se il modem rifiuta ripetutamente la configurazione IPv4, il MAX interrompe il tentativo dati. Può quindi provare [IPv4 sullo stesso APN](apn-directory.md#ipv4-per-ppp) se la linea è libera e IMS risulta disconnesso. Il cambio di profilo comporta una breve interruzione del servizio. Se i tentativi continuano a fallire, la pausa tra gli avvii passa da 1 a 2, 4 e infine 8 minuti. L'attesa si azzera dopo una chiamata, una nuova inizializzazione del modem, un cambio di profilo riuscito, una richiesta manuale, una connessione riuscita o la fine della richiesta. Chiamate e SMS non aspettano questo timer.

Il messaggio seriale `IPCP refusal loop stopped` indica che durante l'avvio di PPP sono arrivati almeno 32 rifiuti o controproposte IPv4 in meno di 3 secondi senza conferma intermedia. Il controllo verifica le trame [PPP](https://www.rfc-editor.org/rfc/rfc1662) e riconosce le risposte [IPCP](https://www.rfc-editor.org/rfc/rfc1332). Per altri casi senza IPv4 rimane il limite di 45 secondi. Controlla la [configurazione dati](apn-directory.md) prima di intervenire sul profilo della SIM.

Se disattivi i dati durante l’apertura della connessione, il MAX attende che il modem completi la richiesta in corso o che scada il tempo previsto. Se riceve `CONNECT` dopo la disattivazione, avvia la chiusura ordinata di PPP sul canale dati. Attendi che **Cellulare → Dati cellulare → Link dati** sia inattivo prima di cambiare l’APN. Per il passaggio fra Wi-Fi e rete mobile consulta [Connessioni e DNS](USB-LTE.md#connessioni-e-dns).

## Altri controlli

- In **Dispositivo → Movimento** trovi contapassi e risveglio con movimento. Puoi anche usare **Strumenti → Contapassi → Ferma conteggio** per conservare il totale e **Avvia conteggio** per riprendere.
- **Notifiche → Emergenza e SOS** contiene il rilevamento cadute. Il sensore si spegne solo con tutte e tre le funzioni di movimento disattivate. Se disattivi il rilevamento cadute perdi gli avvisi automatici.
- **Notifiche → Suoni e vibrazione** controlla anche la risposta dei tasti. Disattivare la vibrazione la esclude per chiamate, notifiche e sveglie. La preferenza in **Dispositivo → Microfono e note vocali** riguarda le nuove registrazioni delle note vocali. Il modem gestisce a parte il microfono delle chiamate.
- Gestisci la sincronizzazione automatica in **Dispositivo → Generali → Data e ora → Ora di rete (NTP)**. Per impostare l’ora dal computer usa la [seriale autorizzata](T-Deck-MAX.md#sincronizzare-lorologio-dal-computer). Annunci e nodo di propagazione si regolano in **Connessioni → Reticulum**.
- **Energia → Autonomia** mostra corrente, tensione e carica residua quando il misuratore è disponibile. Il **Registro consumi** in **Energia → Registro energia** è disattivato su una nuova installazione. Attivalo per le misure e spegnilo alla fine.

## Come il MAX mantiene la ricezione

- **Porta seriale.** Con UART diretta il MAX richiede `AT+CSCLK=1`. In standby verifica tra l’altro la registrazione, le notifiche, la risposta al comando e il risveglio RI su GPIO7. Può quindi portare DTR alto su GPIO8 a seriale inattiva. RI segnala gli eventi e fa riprendere il dialogo. Se la configurazione di risveglio viene persa, il MAX tiene attiva la seriale e riprova. Vedi [A7682E, RI e DTR](https://cdn.promelec.ru/upload/items/2023/02/09/A7682E_.pdf#page=32) e [manuale AT A76XX, §§10.2.7–10.2.10](https://edgehax.com/wp-content/uploads/2023/12/A7672S_Series_AT_Command_Manual_V1.09.pdf#page=263).
- **Chiamate e SMS.** In standby idoneo il controllo di riserva `AT+CLCC` segue i limiti in tabella. Quando possibile il MAX usa la stessa finestra di comunicazione per controllare i messaggi sulla SIM. Se le condizioni di riposo vengono meno, ritorna al controllo ordinario di 3 s. Una transazione già in corso può ritardarlo. Vedi [Elenco delle chiamate](https://edgehax.com/wp-content/uploads/2023/12/A7672S_Series_AT_Command_Manual_V1.09.pdf#page=184).
- **Canale dati.** CMUX permette di usare la stessa UART per i comandi AT (DLCI 1) e per i dati (DLCI 2). Dopo la chiusura di PPP, se il canale dati resta inutilizzato e il modem è libero, il MAX richiede il rilascio del solo DLCI 2 con `DISC`. La soglia di inattività è di 10 s quando è richiesto lo standby del modem e di 30 s negli altri casi. Il canale di controllo e quello AT rimangono aperti. Se manca la conferma, il MAX registra l’esito incerto e richiede una nuova apertura alla prossima sessione dati. Vedi [ETSI TS 127 010, §§5.4.1–5.4.2](https://www.etsi.org/deliver/etsi_ts/127000_127099/127010/18.00.00_60/ts_127010v180000p.pdf#page=23) e [gestione del canale dati nel MAX](../src/boards/tdeckmax/app/PhoneTransport.h).

## CPU e periferiche

Il profilo di standby si applica a batteria, con MAX bloccato o in riposo, luci spente, nessuna chiamata e nessun allarme in corso. L’ESP32-S3 conserva lo stato in RAM e adatta la frequenza fino a 240 MHz. Il minimo ordinario è 80 MHz. In Massimo risparmio il firmware può richiedere un minimo di 40 MHz tra le sessioni dati, se il sistema è inattivo e le note vocali non sono in uso. I driver possono richiedere frequenze più alte.

Con DTR alto confermato, RI armato e UART libera, il MAX può consentire il *light sleep* dell’ESP32-S3 anche con LTE acceso. In CMUX il MAX mantiene la ricezione seriale attiva anche dopo il rilascio del canale dati. Altri servizi e driver possono impedire la sospensione. Vedi [Frequenze e blocchi di alimentazione](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/power_management.html) e [periferiche MAX](https://wiki.lilygo.cc/products/t-deck-series/t-deck-max/).

| Componente | Comportamento e limiti |
|---|---|
| IRC e SSH | Ogni sessione rilascia il proprio blocco di sospensione durante le attese inattive di ricezione (50 ms in IRC, 30 ms in SSH) e lo riprende prima di tornare al lavoro. IRC rilascia il blocco anche tra tentativi di riconnessione. Restano separati i blocchi di ciascuna rete IRC, della sessione SSH, del modem e del Wi-Fi. Le condizioni dei driver e le altre attività determinano se la CPU può dormire. |
| Wi-Fi, ESP-NOW | Le tacche nella barra di stato usano il segnale della rete connessa già letto per le impostazioni, senza scansioni aggiuntive. In stazione connessa e risparmio accettato usa MIN_MODEM e lascia al driver i risvegli DTIM. In standby nei tre profili può spegnere il Wi-Fi fra cicli falliti, conservando la scelta utente e riprovando automaticamente. Lo sblocco annulla l'attesa. Scansione, connessione ed ESP-NOW restano protetti. [Guida al risparmio energetico](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/low-power-mode/low-power-mode-wifi.html). |
| Bluetooth LE | Il controller BLE usa il proprio risparmio energetico con quarzo principale. La sola connessione BLE non impone un blocco applicativo permanente. Restano i vincoli del controller e delle fasi di scansione, pairing e avvio. [Opzioni ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/kconfig-reference.html). |
| SX1262 e rete mesh | Con mesh scollegata e stabile il servizio può attendere 1 s. In tutti e tre i profili, dopo tre passaggi senza lavoro in standby, può attendere 2 s se anche GNSS è disabilitato e non ci sono trasferimenti o attività di manutenzione segnalati. Le notifiche interrompono l’attesa. Il lavoro periodico senza notifica può slittare di un secondo. La sincronizzazione automatica della posta tramite nodo di propagazione resta in attesa finché torna disponibile un’interfaccia. Le richieste manuali restano abilitate. Con la sola connessione IP attiva le attese sono 20, 40 e 80 ms rispettivamente. Una sessione RRC o altro lavoro di rete può richiedere tempi più brevi. Conserva risveglio radio e priorità al traffico. LoRa disattivata usa il sonno già presente. In ricezione continua non impone finestre che richiederebbero preamboli compatibili. [Semtech SX1262 e AN1200.36](https://www.semtech.com/products/wireless-rf/lora-connect/sx1262). |
| MIA-M10Q | Ricerca iniziale per l'ora fino a 6 min, aggiornamento con ora già valida fino a 90 s, poi attese progressive o aggiornamento giornaliero. In standby nei tre profili, in assenza di altri lavori prioritari, i limiti scendono rispettivamente a 120 e 45 s. Localizzazione continua, navigazione e richieste di soccorso mantengono le proprie finestre. Valutare il tempo di acquisizione in condizioni difficili. [Manuale u-blox](https://content.u-blox.com/sites/default/files/documents/MIA-M10Q_IntegrationManual_UBX-21028173.pdf). |
| BHI260AP | Se disponibile l'evento di movimento a basso consumo con risveglio, evita il flusso accelerometrico ordinario. Restano i campioni a 50 Hz per cadute e il percorso alternativo quando manca il sensore dedicato. [Bosch, FIFO e HIRQ](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bhi260ap-ds000.pdf). |
| E-paper, luci e input | Dopo ogni aggiornamento invia POF e attende BUSY prima di riscrivere il piano di riferimento. Mantiene gli aggiornamenti differenziali e le luci automatiche. Al ritorno dalla sospensione della tastiera scarta gli eventi precedenti e ripristina la matrice di scansione. [Driver di riferimento UC8253](https://github.com/ZinggJM/GxEPD2/blob/master/src/gdeq/GxEPD2_310_GDEQ031T10.cpp) e [TI TCA8418](https://www.ti.com/product/TCA8418). |
| Riproduzione in pausa | Il lettore conserva la coda PCM e attende una notifica. Il mixer chiude il codec quando nessun altro canale lo richiede. Una radio in riproduzione o una sveglia possono mantenere attiva l’uscita. Il blocco Utility resta attivo se altri lavori lo richiedono. |
| Audio, vibrazione, alimentazione | Tra le sessioni audio il MAX applica resistenze interne verso massa sulle linee I²S senza uscita abilitata e senza altre resistenze configurate. Le rilascia prima di inizializzare I²S. Conserva lo spegnimento del codec e la gestione dell'amplificatore, lo standby del DRV2605 e il controllo delle alimentazioni XL9555. Nessuna modifica alle protezioni o alla taratura del caricatore. [ES8311](https://files.waveshare.com/wiki/common/ES8311.user.Guide.pdf) e [TI DRV2605](https://www.ti.com/lit/an/sloa189/sloa189.pdf). |

## Prova sul MAX

**Durante le prove tieni disponibile un altro telefono affidabile. Non chiamare numeri di emergenza per i test.** La durata della batteria e la reperibilità richiedono misure sul singolo dispositivo.

1. Annota porta, modello e versione installata. Conserva una copia dei registri precedenti. Per confrontare due versioni mantieni costanti posizione, copertura, SIM, luminosità, servizi e carico.
2. Verifica il pacchetto con `python scripts/verify-release.py` e segui le [istruzioni di aggiornamento](guide.it.md#installazione-e-aggiornamento-dal-browser). Lo script `update-app.py` senza `--write` controlla il MAX e ne salva una copia privata da 16 MiB. Conserva il backup originale della stessa scheda per il ripristino. Le opzioni disponibili sono elencate da `python scripts/update-app.py --help`.
3. Attiva il registro e scollega l’USB. Aspetta almeno 2 min dopo l’avvio e la stabilizzazione della rete. Misura almeno 30 min per profilo, ripetendo su più avvii. Separa uso attivo, blocco e riposo. Ripeti per una notte il profilo abituale. Valuta la riduzione ripetibile dei mAh a parità di servizi.
4. Confronta radio spente, LoRa sola, LTE in ciascuna delle tre modalità attive, con **Su richiesta** e **Sempre attivo** dove disponibili, Wi-Fi connesso o assente, BLE connesso, Wi-Fi con LTE, LoRa con LTE e la combinazione abituale. Annota segnale debole, perdita o ritorno della rete, GNSS, navigazione, RRC e audio.
5. Con un secondo telefono prova chiamate in entrata brevi e lunghe e SMS in blocco e riposo. Ripeti prima, durante e dopo una sessione dati. Controlla tempi, audio bidirezionale, SMS completi e assenza di duplicati. Apri una nuova sessione dati per verificare la riconnessione. Verifica anche ricezione LoRa, Wi-Fi, BLE, touch, tastiera, gesto di risveglio, allarme, audio, vibrazione e aggiornamenti del display. Interrompi la prova e torna alla configurazione precedente se il servizio peggiora. Evita prove fisiche di caduta.

## Lettura dei consumi

In **Energia → Diagnostica → Controller batteria**, **BQ SLEEP** indica quante letture di fine intervallo hanno trovato attivo il bit SLEEP del misuratore sul totale delle letture nel rapporto RAM. Per esempio, 4 / 6 significa quattro riscontri su sei letture. Il dato non misura la durata della sospensione. Uno zero non esclude il riposo tra le letture perché il bit si azzera anche durante le conversioni del sensore. Il conteggio funziona senza microSD e non riguarda lo stato della CPU o del modem.

**microSD nella barra superiore.** L'icona barrata indica una scheda non disponibile, quella grigia a retino una scheda montata a riposo e quella nera normale un accesso SPI in corso o appena concluso. Anche le verifiche di stato della scheda possono attivarla. Il segnale rimane visibile per circa 1,5 s dopo la fine rilevata, senza avviare un timer di risveglio. In sospensione dello schermo non viene forzato un aggiornamento. La barra non può indicare che le scritture memorizzate nella cache siano tutte concluse. Spegni il dispositivo prima di rimuovere la scheda.

Sul MAX V0.1 il pin A4 dello slot è collegato a VDD3V3. Il firmware rilascia il bus SPI con CS alto e otto impulsi di clock al termine delle transazioni. La scheda rimane alimentata. Per interrompere la tensione in modo indipendente occorre un interruttore hardware dedicato con protezione dalle correnti di ritorno sulle linee condivise.

Il [BQ27220](https://www.ti.com/lit/ug/sluubd4a/sluubd4a.pdf) fornisce corrente, carica residua e percentuale. Con **Registro consumi** attivo il MAX scrive sulla microSD in `/jacce/power/energy.csv`. Le scritture sono raggruppate e possono ritardare di 5 minuti. Spegni ordinatamente prima di estrarre la scheda.

Copia il file sul computer. Dalla radice del progetto esegui `python scripts/energy.py energy.csv`. Per includere anche il vecchio formato usa `python scripts/energy.py log.csv energy.csv`. Lo script scarta avvio, USB, intervalli mancanti e riavvii. Pesa la corrente media per numero di campioni e il tempo in *light sleep* per durata.

Il riepilogo separa anche frequenza minima, presenza della SD e stato delle alimentazioni. Con `python scripts/energy.py --by-dtr energy.csv` distingue inoltre i valori di `modem_sleep`. Per confrontare i profili considera anche il riepilogo completo, che include le finestre di lavoro del modem. I campi mancanti nei vecchi file appaiono come `?`. Le righe con corrente media o massima positiva sono escluse. La media BQ usa una lettura a fine riga per ogni riga con campioni. Una riga senza campioni contribuisce solo alle statistiche di attività.

Una corrente negativa indica scarica. Per periodi continui dividi il calo di `rem_mah` per le ore trascorse per stimare la corrente media in mA. Il campionamento può perdere picchi. Se i risultati divergono, confrontali con uno strumento esterno.

- `profile` vale 0 per Eco rapido, 1 per Bilanciato e 2 per Massimo risparmio.
- `cpu_mhz` riporta il limite inferiore configurato per la CPU. La frequenza istantanea può essere maggiore.
- `sleep_pct` misura il tempo in *light sleep* della CPU. `modem_sleep` rappresenta il livello DTR. Un valore alto segnala che il MAX consente la sospensione sulla UART diretta. Da solo non dimostra lo stato interno del modem.
- `awake` registra i blocchi osservati anche solo per un istante. `ri` conta gli interrupt cumulativi, inclusi quelli estranei alle chiamate. `standby` indica l’idoneità al profilo. `ble` indica attività del servizio.
- `modem=3` indica un modem inattivo, `data=2` PPP attivo, `wifi=2` Wi-Fi connesso. Il vecchio registro non distingue blocco e BLE. Confronta solo finestre note. I cambi inferiori a 5 s possono essere aggregati.
