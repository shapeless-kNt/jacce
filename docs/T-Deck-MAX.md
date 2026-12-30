# jacceOS 0.5d su T-Deck MAX

Il profilo `JACCE:TDECKMAX:A7682E:V1` è destinato alla [scheda MAX](https://wiki.lilygo.cc/products/t-deck-series/t-deck-max/) con ESP32-S3, 16 MiB di flash, 8 MiB di PSRAM QSPI e modem **A7682E**. Confronta la variante della scheda e il modello del modem prima di scegliere l’immagine. **Impostazioni → Dispositivo e tasti → Info** identifica il profilo dell’applicazione. **Diagnostica modem** mostra il modello e la revisione letti dal modulo.

**Lascia la batteria collegata anche quando usi l’USB.** Il modem dipende dalla batteria, come indicato nella [configurazione della scheda](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/blob/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/platformio.ini). La disponibilità di chiamate, SMS e dati dipende dalla rete, dalla SIM e dal firmware del modem. Per le emergenze tieni disponibile un telefono affidabile. Non effettuare chiamate di prova al 112.

## Connessione e servizi

Con il Wi-Fi connesso, controlla il segnale in dBm in **Impostazioni → Connessioni → Wi-Fi**. Le tacche della barra di stato usano le [stesse soglie](../src/ui/WifiSignal.h).

Tocca la barra di stato. Il riquadro LTE passa da **LTE off** a **LTE dati**, **LTE voce**, **LTE v+d** e di nuovo **LTE off**. Per scegliere direttamente apri **Impostazioni → Connessioni → Rete mobile → Modalità LTE**. Durante una chiamata o con il silenzio radio attivo il riquadro non cambia modalità.

| Controlli rapidi | Modalità LTE | Servizi sul MAX |
| --- | --- | --- |
| **LTE off** | No | Modem spento. |
| **LTE dati** | Solo dati | Servizi dati. Puoi leggere gli SMS salvati. Chiamate ordinarie in uscita e invio di SMS sono disattivati. |
| **LTE voce** | Voce e SMS | Chiamate e SMS. Il MAX evita le sessioni dati mobili PPP. |
| **LTE v+d** | Voce, SMS e dati | Chiamate, SMS e dati mobili. |

In **Solo dati**, la rete può comunque inoltrare chiamate e messaggi. Il MAX silenzia le chiamate entranti senza rifiutarle e conserva gli SMS senza avvisi. Le chiamate possono risultare perse. Per chiamare e inviare SMS scegli **LTE voce** o **LTE v+d**. I comandi di emergenza restano disponibili, con i limiti di copertura e servizio indicati sopra.

Apri **Impostazioni → Connessioni → Rete mobile → Avanzate → Diagnostica modem** oppure **Impostazioni → Connessioni → SIM → Diagnostica modem**. Nella schermata **Modem**, usa il pulsante di aggiornamento per leggere lo stato corrente e **Vai alla sezione** per raggiungere i dettagli. Un valore sconosciuto indica che manca una risposta utilizzabile.

| Campo | Come leggerlo |
| --- | --- |
| SIM, operatore e tecnologia radio | Indicano lo stato della SIM e la rete rilevata. Il simbolo della tecnologia richiede la registrazione e una tecnologia identificata. |
| Segnale e qualità | In LTE le tacche usano RSRP quando disponibile. RSRQ descrive la qualità del segnale. In assenza di RSRP il firmware può usare CSQ. |
| Link dati | Indica lo stato della sessione dati. Per condividerla con un computer consulta [LTE via USB](USB-LTE.md). |
| Opzione IMS e IMS registrato | La prima voce riguarda il client nel modem. La seconda indica la registrazione presso la rete. |
| Voce IMS e VoLTE disponibile | Descrivono le capacità rilevate. Un’indicazione LTE e IMS durante una chiamata, da sola, lascia incerto il trasporto effettivo della voce. |
| Supporto invio SMS e SMSC presente | Indicano le capacità dichiarate e la presenza del centro servizi. Se l’esito di un invio è incerto, controlla prima la ricezione per evitare duplicati. |
| Modem rilevato e Baseband | Il firmware legge il modello con `AT+CGMM` e identifica la revisione tramite `AT+CGMR`, `AT+SIMCOMATI` o `ATI`. |

## Leggere i messaggi salvati

### SMS

1. Apri **Messaggi → SMS**. Durante **Controllo cronologia SMS...** l’elenco può essere incompleto. Il MAX legge a blocchi la posta ricevuta e inviata nella memoria interna e sulla microSD, compresi i vecchi archivi `.old` ancora presenti.
2. Scegli una conversazione per raggiungere il primo SMS da leggere. Scorri fino a **Messaggi precedenti** o **Messaggi successivi** per sfogliare il resto. Puoi consultare la cronologia anche senza servizio mobile.
3. Se compare **Impossibile caricare alcuni SMS.**, verifica che la microSD originale sia disponibile e tocca **Riprova**. Se compare **Stato di lettura non salvato**, controlla lo spazio disponibile. Dopo un riavvio il messaggio potrebbe risultare ancora da leggere.

Il MAX registra la lettura dei nuovi SMS quando il testo è visibile sullo schermo sbloccato. Gli SMS delle versioni precedenti senza stato di lettura risultano già letti. Per consultare gli archivi cifrati servono i file e le chiavi originali. L’immagine completa sovrascrive le impostazioni NVS e può rendere illeggibili gli archivi. Prima di aggiornare salva i dati della microSD e segui le istruzioni per l’[aggiornamento della sola applicazione](guide.it.md#installazione-e-aggiornamento-dal-browser).

La cronologia SMS può crescere finché c’è spazio disponibile. Il MAX non può ricostruire gli SMS già eliminati dalle versioni precedenti o mai salvati.

### LXMF e Chat RRC

In **Messaggi → LoRa** il numero accanto a **LXMF diretto** riguarda le conversazioni private. Quello di **Chat RRC** somma i messaggi da leggere nelle stanze con le notifiche attive. Il totale esclude le stanze silenziate.

Apri **Chat RRC** e scegli una stanza. Il MAX cerca il primo messaggio da leggere nella memoria interna, anche se sta ancora cercando il collegamento al server. Puoi usare **Messaggi precedenti** e **Messaggi successivi** per sfogliare le pagine. Se il caricamento fallisce, tocca **Riprova**. Gli avvisi di riconnessione indicano una possibile interruzione nella cronologia.

La memoria riservata a RRC conserva fino a 100 voci per stanza, inclusi gli avvisi di riconnessione. Quando lo spazio si esaurisce, le voci più vecchie possono essere eliminate. L’[aggiornamento della sola applicazione](guide.it.md#installazione-e-aggiornamento-dal-browser) lascia intatto il volume dati.

### Comandi e risposte della Chat RRC

Dentro una stanza apri **Altro → Comandi**. Puoi anche scrivere `/help` e premere Invio per aprire il menu sul MAX. Per chiedere all’hub quali comandi supporta, scegli `/help` **nel menu**.

| Comando | Risultato richiesto |
| --- | --- |
| `/who` | Elenco dei partecipanti alla stanza corrente. L’hub può riservare la richiesta agli operatori. |
| `/topic` | Argomento della stanza. |
| `/list` | Elenco delle stanze pubbliche. |
| `/ping` | Risposta dell’hub per verificare il collegamento. |

**Membri noti** raccoglie i nomi già visti dal MAX. L’elenco può essere incompleto e includere persone che hanno lasciato la stanza.

Apri **Altro → Risposte hub** e scorri per leggere in ordine le parti della risposta e gli eventuali motivi di errore. **Risposte precedenti** mostra le risposte più vecchie ancora disponibili. Se il tempo di attesa scade, verifica lo stato della stanza prima di ripetere un comando che la modifica.

### Avvisi completi

Con il MAX sbloccato, scegli **Tocca per i dettagli** su un avviso di sistema lungo. Scorri la schermata **Dettagli** per leggere il testo completo. Gli avvisi dei messaggi aprono la conversazione o la stanza interessata. A schermo bloccato i dettagli restano protetti.

## APN Internet e registrazione IMS

Il firmware legge il contesto Internet 1 con `AT+CGDCONT?` e, quando disponibile, consulta il contesto attivo con `AT+CGCONTRDP=1`. La selezione tiene conto della SIM alla quale è associato il profilo salvato. Un cambio di SIM può far perdere la priorità al profilo precedente.

Per la [ricerca locale](apn-directory.md) jacceOS usa la rete di origine della SIM e il nome del fornitore, se disponibile. Ricava il codice di rete da `AT+CIMI` e dalla lunghezza del codice operatore in `EF_AD`. Se la lunghezza manca, può usare il codice numerico di `AT+COPS?` solo quando coincide con il prefisso della SIM e `CEREG` conferma la registrazione sulla rete di origine. Se all’avvio mancano dati, può ripetere una volta la ricerca al primo aggancio LTE.

1. In **Diagnostica modem** scegli **Vai alla sezione → Dati mobili** e controlla **APN Internet** e **PDP 1**. Le indicazioni rete, salvato, SIM e manuale identificano la fonte del nome.
2. Per modificare il profilo, termina le chiamate, scegli **Rete mobile → Modalità LTE → Voce e SMS** e torna alla sezione **Dati mobili** della diagnostica. **Ricontrolla APN** ripete la selezione automatica e può riavviare la radio anche se il profilo è già corretto. **APN manuale** permette di specificare il nome Internet confermato dal fornitore. Consulta le [istruzioni APN](apn-directory.md) per i vincoli e l’opzione IPv4 per PPP.
3. Attendi il riaggancio prima di usare i servizi mobili. Il cambio può passare per `AT+CFUN=0` e `AT+CFUN=1`. Il firmware rilegge il profilo e verifica la SIM. Un risultato incerto richiede un controllo del profilo attuale. I contesti protetti, il contesto 8 e il centro servizi SMS restano invariati.
4. Controlla **Radio / IMS** nella sezione **Dati mobili** e **IMS registrato** nel riepilogo in alto. Scegli **Vai alla sezione → IMS e chiamate** per verificare **Voce IMS**. Se compare **Attiva IMS**, puoi richiedere l’attivazione del client. La risposta dipende dalla revisione del modem. Aggiorna la schermata per conoscere l’esito.

La versione del catalogo IMS identifica l’elenco dei profili disponibili. Da sola non identifica il profilo applicato. Per la fonia via LTE servono anche il supporto della rete e l’abilitazione del servizio sulla linea. Se IMS è assente, la fonia tradizionale può essere disponibile dove rete e terminale consentono il passaggio a GSM.

## Alimentazione e recupero

**Avvio dopo un reset.** Per prevenire blocchi all’avvio, il MAX disattiva le sorgenti di interrupt GPIO prima di registrare i gestori. Per la tastiera, smaltisce gli eventi in coda e verifica che la linea sia inattiva prima di collegare il gestore dell’interrupt. Il watchdog resta attivo. L’esito del riavvio dipende anche dalle condizioni del dispositivo.

In **Impostazioni → Gestione energia → Profilo energetico** scegli il comportamento in standby. Tutti i profili mantengono le radio selezionate.

- **Prestazioni** mantiene frequenti i controlli di rete anche a schermo bloccato.
- **Bilanciato** è il profilo predefinito. Raggruppa le attività in background e distanzia i tentativi di riconnessione Wi-Fi.
- **Massimo risparmio** riduce le letture facoltative del segnale e le attività in background. Quando il sistema è inattivo e le periferiche lo consentono, la CPU può scendere a 40 MHz.

Nel ramo Energy in sviluppo, il MAX può chiedere la sospensione con `AT+CSCLK=1` e DTR alto quando la porta seriale è libera e il risveglio RI è disponibile. I [limiti del controllo LTE](energy.md) dipendono dal profilo e dalla scelta in **Gestione energia → Avanzate**. Se RI manca, le chiamate brevi possono sfuggire ai controlli distanziati. Copertura, registrazione e disponibilità di VoLTE dipendono anche dalla rete e dalla SIM.

Con **LTE dati** o **LTE v+d** compare la voce **Connessioni → Rete mobile → Dati mobili**. Scegli **Su richiesta** per limitare la durata delle sessioni dati. Quando PPP si chiude e il canale diventa inattivo, il MAX può rilasciare il canale dati CMUX (DLCI 2). Mantiene aperto il canale AT (DLCI 1) e ricontrolla chiamate e SMS. Per lasciare attivo il modem senza sessioni dati scegli **Modalità LTE → Voce e SMS**.

Se il misuratore della batteria è disponibile, **Gestione energia → Avanzate** mostra la corrente attuale e media in mA e la carica residua in mAh. Per confrontare i profili puoi attivare **Registro consumi** durante la [prova di autonomia](energy.md).

La comunicazione ordinaria usa la UART del modem. Se il modulo smette di rispondere, il firmware attende una risposta tardiva prima di tentare un riavvio. Il recupero su UART semplice usa al massimo un impulso PWRKEY di 200 ms per tentativo. All’avvio ordinario l’impulso è di 50 ms. Il recupero lascia all’utente la decisione di ripetere una chiamata o un SMS.

Se compaiono avvisi di tensione o la rete scompare durante una chiamata, **sospendi la manutenzione del modem e verifica l’alimentazione**. Il misuratore BQ27220 legge la batteria a monte del convertitore. Le letture periodiche e i LED NETLIGHT e STATUS non bastano a escludere transitori brevi ai pin del modulo.

## File e modalità USB

Quando rileva alimentazione sulla presa USB, il MAX mostra la scelta della modalità anche se hai collegato un semplice caricatore. **Solo ricarica** è la modalità iniziale. Se aggiorni la sola app dalla 0.5b-14, il MAX conserva le preferenze USB già salvate. Per passare a una modalità dati usa un computer fidato e un cavo dati.

In **Impostazioni → Dispositivo e tasti → Configurazione USB** scegli **Scegli modalità USB** per riaprire la scelta. **Attesa USB** parte da 10 secondi. Puoi regolarla fra 1 e 120 secondi o impostare **0** per lasciare la scelta aperta senza conto alla rovescia né selezione automatica. Prima di impostare **Seriale** o **Archivio** come **Modalità predefinita**, leggi l’avviso di sicurezza e conferma.

| Scelta | Operazioni disponibili |
| --- | --- |
| **Solo ricarica** | jacceOS disattiva la connessione dati USB. Puoi caricare il MAX anche a schermo bloccato. |
| **Seriale** | Porta USB Serial/JTAG dell’ESP32-S3 per configurazione, aggiornamento e diagnostica. Le unità restano al MAX. Il blocco chiude la configurazione dal browser. La porta seriale già autorizzata può restare attiva anche dopo un riavvio software o USB. La disconnessione o l’assenza prolungata di attività del bus USB chiude la sessione. |
| **Archivio** | Il MAX si riavvia per entrare e uscire da USB Mass Storage. Il computer gestisce i file delle unità disponibili all’avvio della sessione. Le app e la telefonia rimangono sospese. Puoi perdere chiamate. |

Il [tethering LTE](USB-LTE.md) e la [manutenzione del modem](baseband-cli.md) si attivano separatamente dal MAX sbloccato. Il [bootloader nella ROM dell’ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/usb-serial-jtag-console.html) funziona indipendentemente da jacceOS. Al reset il computer può rilevare brevemente una porta USB. Per avviare il bootloader tieni premuto **BOOT**, premi e rilascia **RESET**, poi rilascia **BOOT**.

### Accesso ai file

Per cambiare la protezione, conferma il codice di sblocco sul MAX. In **Accesso ai file** scegli **Codice di sblocco**, **Password USB** o **Senza password**. La password dedicata accetta da 6 a 64 caratteri ASCII stampabili, senza spazi alle estremità. Evita un singolo carattere ripetuto. Il controllo di accesso vale per la sessione Archivio. I file non vengono cifrati da questa funzione.

Se il MAX è bloccato, **Seriale** e **Archivio** richiedono lo sblocco con il PIN anche allo scadere dell’attesa. Con il MAX sbloccato, la modalità dati predefinita si attiva al termine del conto alla rovescia. Se hai richiesto una verifica aggiuntiva per **Archivio**, il MAX attende che tu inserisca il codice o la password. Con **Senza password** il computer ottiene accesso ai file in lettura e scrittura.

### Unità interna e microSD

- **jacce Internal** contiene i file personali e può apparire vuota anche se hai già messaggi sul MAX. Impostazioni, chiavi e database privati restano nella memoria riservata al sistema. Il primo accesso autorizzato prepara un volume FAT12 persistente da 0,5 a 4 MiB, calcolato sullo spazio libero. Per la capacità minima occorrono 2,125 MiB disponibili. Il MAX riserva spazio per i propri dati. La capacità effettiva per i file è inferiore alla capacità del volume.
- **jacce microSD** corrisponde alla scheda intera, compresi i dati delle app. Inseriscila prima della sessione. Il computer la mostra con l’etichetta e le partizioni esistenti. Usa un formato compatibile con il computer e il MAX. Il firmware non formatta la scheda. Se il computer propone una formattazione, annulla e controlla la scheda. Se la scheda manca o non viene riconosciuta, puoi comunque usare l’unità interna se disponibile.

### Lettura e scrittura in Archivio

La 0.5d riserva più spazio alle code FIFO di ricezione e trasmissione del controller USB. Il MAX raggruppa i settori consecutivi richiesti dallo stesso comando per la stessa unità.

- Su **jacce Internal**, il MAX evita di copiare più volte la tabella di allocazione dei file (FAT) e prepara in anticipo alcuni blocchi liberi. Prima di usarli, verifica che siano stati cancellati correttamente nella sessione in corso.
- Su **jacce microSD**, il MAX può usare due buffer a turno. In lettura può preparare il blocco successivo dalla scheda via SPI mentre invia quello corrente via USB. In scrittura può ricevere il blocco successivo via USB mentre salva il precedente sulla scheda.

Per entrambe le unità, il MAX attende il completamento delle scritture del comando prima di confermarne il successo al computer. Un breve reset del bus USB lascia aperta la sessione. La velocità dipende dal supporto e dalle operazioni richieste.

### Espulsione e ritorno al telefono

1. Lascia inserita la batteria, chiudi i file e attendi la fine delle scritture. Espelli in sicurezza **tutte** le unità del MAX dal computer. Se sono presenti due unità, puoi espellerne una e continuare a usare l’altra.
2. Quando il MAX conferma al computer l’espulsione dell’ultima unità, si riavvia in **Solo ricarica**. Puoi lasciare il cavo collegato. Per questa connessione il MAX non mostra di nuovo la scelta USB e non attiva la modalità dati predefinita. Per aprire una nuova sessione usa **Configurazione USB → Scegli modalità USB**.
3. Alcuni computer completano la rimozione senza inviare il comando di espulsione al dispositivo. Se il MAX rimane in **Archivio**, scollega il cavo solo dopo che il computer ha confermato la rimozione sicura di tutte le unità. Il MAX rileva lo scollegamento e si riavvia.
4. Per cambiare scheda attendi il ritorno a **Solo ricarica** e sostituisci la microSD a cavo scollegato. Ricollega il cavo e scegli **Archivio** per avviare un’altra sessione.

Sul MAX apri **File → Unità** per passare da **Interna** a **microSD**. Il file `int:/nota.txt` risiede nella memoria interna, mentre `/nota.txt` si trova sulla microSD.

### Installazione e configurazione da computer

Apri [Installa e configura jacce via USB](https://shapeless-knt.github.io/jacce/#it) da un computer fidato con supporto Web Serial, sblocca il MAX e scegli **Seriale**. La guida descrive i passaggi per [aggiornare il firmware](guide.it.md#installazione-e-aggiornamento-dal-browser) e [inviare le impostazioni](guide.it.md#configurare-il-max-dal-browser).

- **Installa o aggiorna** verifica il pacchetto della release, il chip e la flash. Il controllo riavvia il MAX e interrompe la telefonia. Prima della scrittura salva e verifica la copia privata della flash da 16 MiB, che può contenere chiavi e credenziali. Salva la microSD separatamente. Scegli **Aggiornamento app** per conservare i dati su una versione compatibile riconosciuta. **Installazione completa** cancella tutti i 16 MiB, inclusi file, chiavi e impostazioni. È possibile sceglierla anche con jacceOS già installato. Servono due conferme dopo il backup. Alla seconda, digita `MAX` prima di avviare la cancellazione.
- **Configura** permette di compilare le preferenze e verificarne il formato prima del collegamento. Seleziona la porta nel browser e poi **Configurazione USB → Avvia → Sì** sul MAX sbloccato. Dopo l’invio conferma sul dispositivo entro due minuti da **Avvia**. I campi omessi mantengono il valore precedente. Per cancellare il codice IFAC scegli esplicitamente **Rimuovi** per la singola interfaccia.

## USB-C, porta di servizio del modem e MADL

Lo [schema della MAX V0.1](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/blob/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/hardware/T-Deck%20Pro%20Max%20V0.1%2025-09-11/T-Deck%20Pro%20Max%20V0.1%2025-09-11.pdf) distingue i seguenti collegamenti.

| Percorso | Collegamento nello schema | Fogli |
| --- | --- | --- |
| USB-C esterna, D+ | U1 A6/B6, R3 da 27 Ω, USB_DP, GPIO20 dell’ESP32-S3 | 1, 2 |
| USB-C esterna, D− | U1 A7/B7, R6 da 27 Ω, USB_DM, GPIO19 dell’ESP32-S3 | 1, 2 |
| Dati tra ESP32-S3 e modem | UART1 del modulo, R49/R50, GPIO11/10 | 2, 5 |
| USB del modem U15 | Pin 24 USB_VBUS su TP3, 25 D+ su TP4, 26 D− su TP5, 27 GND su TP6 | 5 |
| Avvio del modem in modalità di servizio | BOOT_CFG del modem, pin 82, pulsante S3 verso massa | 5 |

La presa USB-C consente di aggiornare jacceOS sull’ESP32-S3 e di trasferire un delta LFOTA compatibile tramite UART. I pulsanti S3 del modem e BOOT dell’ESP32-S3 hanno funzioni distinte e lasciano invariato il cablaggio.

**MADL richiede la porta USB nativa del modem.** Per il collegamento ai punti TP3–TP6 servono la mappa fisica e le istruzioni del produttore per la revisione interessata. Evita di dedurre la posizione dei contatti dai simboli sullo schema. Non inviare un archivio MADL attraverso LFOTA.

Per leggere la revisione o installare un delta ufficiale segui la [guida alla manutenzione della baseband](baseband-cli.md). Se la scrittura si interrompe, mantieni alimentato il dispositivo. Lascia trascorrere almeno 20 minuti senza riavviare né scollegare la batteria. Attendi l’esito e segui le istruzioni di recupero del fornitore prima di qualsiasi altro intervento.

## Collegamenti della scheda

Le direzioni indicano il lato ESP32-S3. Per I²S fa fede il foglio 8 dello schema.

| Componente | Riferimenti lato ESP32-S3 |
| --- | --- |
| Bus condivisi | I²C SDA 13, SCL 14. SPI SCK 36, MOSI 33, MISO 47. |
| A7682E | UART 115200 8N1, TX 10 verso RX del modem, RX 11 da TX del modem, RI 7, DTR 8. |
| Alimentazione modem | XL9555 a 0x20, P00 abilita il convertitore, P10 comanda PWRKEY attraverso l’invertitore. Il programma usa gli indici a partire da zero, quindi P10 corrisponde al bit 8. |
| Audio | P06 abilita l’amplificatore. P12, bit 10, seleziona il modem quando è alto e il codec quando è basso. ES8311 a 0x18. MCLK 38, BCLK 39, LRCK 18, uscita ESP 40, ingresso ESP 17. |
| E-paper e touch | GDEQ031T10, 240 × 320 in verticale. CS 34, DC 35, BUSY 37, RST 9, luce 41. Touch a 0x1A, INT 12, reset P07. |
| Tastiera e tasto | TCA8418 a 0x34, INT 15, luce 42, reset P11, BOOT 0. |
| GNSS | MIA-M10Q, RX 2, TX 16, PPS 1, alimentazione P02. |
| LoRa e SD | SX1262, CS 3, reset 4, IRQ 5, BUSY 6, alimentazione P01. P04 alto seleziona l’antenna interna, basso quella esterna. CS microSD 48. |
| Movimento e vibrazione | BHI260AP a 0x28, INT 21, P03. DRV2605 a 0x5A, P05. |
| Batteria | BQ27220 a 0x55. Caricatore SY6970 a 0x6A o BQ25896 a 0x6B secondo la scheda. |

Consulta la [mappa dei pin](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/blob/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/docs/pinmap.md), gli [schemi](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/tree/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/hardware) e il [codice di riferimento della scheda](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/blob/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/examples/eng_test/eng_test_runtime.cpp). Per confrontare la configurazione con la revisione di riferimento, esegui dalla radice del repository in una shell POSIX. Lo script controlla l’impronta del file del produttore.

```bash
ref=$(mktemp)
curl -fLsS https://raw.githubusercontent.com/Xinyuan-LilyGO/T-Deck-MAX/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/lib/TDeckMaxBoard/src/TDeckMaxBoard.h -o "$ref"
python3 tests/check_max_pins.py "$ref" src/boards/tdeckmax/config/BoardConfig.h
rm -f "$ref"
```

## Riferimenti tecnici

- [A7682E Hardware Design, §3.4](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/blob/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/hardware/A7682E_Hardware_Design_V1.05.pdf) per USB e BOOT_CFG. La [guida ai kit A76XX](https://static.maritex.com.pl/file/display/7GIJuZXLnjRPQeOohb_akiGBY_qktAxw/A7663X%26A7682E%26A7683X_TE%20kit_User%20Guide_V1.00.pdf) descrive SIMCOMATI e l’identificazione della revisione.
- [Manuale AT A76XX V2.04](https://rbtronic.com.ua/simcom/LTE/A7672/A76XX%C2%A0Series_AT%C2%A0Command%C2%A0Manual_V2.04.pdf) per CFUN, CGDCONT e comandi IMS. La [nota sul catalogo IMS](https://www.rbtronic.com.ua/simcom/LTE/Application%20Note/A76XX%20Series_IMS%20XML%20File%20Update_Application%20Note_V1.00.pdf) descrive IMSREAD.
- [ETSI TS 127 007, §8.71](https://www.etsi.org/deliver/etsi_ts/127000_127099/127007/15.09.00_60/ts_127007v150900p.pdf) per la registrazione IMS e le capacità facoltative indicate da CIREG.
- [ETSI TS 127 005, §3.2.5](https://www.etsi.org/deliver/etsi_ts/127000_127099/127005/17.00.00_60/ts_127005v170000p.pdf) per le cause di errore SMS e [manuale AT A76XX, §9.2.10](https://files.waveshare.com/wiki/A7670E-Cat-1-GNSS-HAT/A76XX_Series_AT_Command_Manual_V1.09.pdf) per la preferenza di trasporto CGSMS.
