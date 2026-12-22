[**Italiano**](README.md) · [English](README.en.md) · [Español](README.es.md) &nbsp; | &nbsp; [Scarica](#scarica-jacceos) · [Configura](#configurazione-usb) · [Guida illustrata](#guida-illustrata) · [Compila](#compilazione) · [Licenza](#licenza-e-ringraziamenti)

![jacceOS 0.5b-14 per T-Deck MAX · shapeless-kNt/jacce](docs/jacceos.svg)

# jacce

[shapeless-kNt/jacce](https://github.com/shapeless-kNt/jacce) · [jacceOS 0.5b-14 · T-Deck MAX](https://github.com/shapeless-kNt/jacce/releases/tag/0.5b-14)

**jacce** è un fork indipendente di [Bothy](https://github.com/Metro-Olografix/bothy) per **LILYGO T-Deck MAX**. Il suo sistema operativo, **jacceOS**, permette di scambiare messaggi e note vocali tramite Reticulum e LXMF, partecipare alle stanze RRC e gestire gli SMS con il modem A7682E. Puoi scrivere con la tastiera fisica o sullo schermo a inchiostro elettronico. L’interfaccia è disponibile in italiano, inglese e spagnolo.

[![Installa e configura jacce via USB](web/configure-it.svg)](https://shapeless-knt.github.io/jacce/#it)

## Novità della 0.5b-14

**Archivio USB** ora si chiude quando il MAX conferma al computer l’espulsione dell’ultima unità. Puoi lasciare il cavo collegato. Il MAX si riavvia in **Solo ricarica** senza riproporre la scelta USB.

Al primo collegamento, la modalità predefinita è **Solo ricarica** dopo 10 secondi. Con un cavo dati puoi scegliere **Seriale** per configurare il MAX o **Archivio** per trasferire file. Se aggiorni la sola app dalla 0.5b-13, conservi le preferenze USB già salvate.

<table>
<tr>
<td align="center"><img src="docs/screens/usb-it-choice.png" width="172" alt="Solo ricarica, Seriale e Archivio"><br>Al collegamento</td>
<td align="center"><img src="docs/screens/usb-it-settings.png" width="172" alt="Modalità predefinita, attesa e accesso ai file"><br>Configurazione USB</td>
</tr>
</table>

La [pagina USB](#configurazione-usb) permette anche di installare o aggiornare il firmware dal browser. Per modificare solo le impostazioni, apri **Configura** e compila le sezioni che ti interessano.

### Cronologia SMS e comandi RRC

Apri **Messaggi → SMS** e scegli una conversazione. Il MAX cerca gli SMS ricevuti e inviati nella memoria interna e sulla microSD, anche oltre le pagine più recenti. Per i nuovi SMS ricorda quali hai letto anche dopo un riavvio. I vecchi SMS privi di questa informazione risultano già letti. Servono i file originali e le chiavi per leggerli. Gli SMS eliminati o mai salvati non si possono recuperare.

In **Messaggi → LoRa → Chat RRC** apri una stanza e scegli **Altro → Comandi**, oppure scrivi `/help` e premi Invio. Scegli `/who` per chiedere all’hub chi è nella stanza.

<table>
<tr>
<td align="center"><img src="docs/screens/commands-it-menu.png" width="172" alt="Menu dei comandi della stanza RRC"><br>Comandi della stanza</td>
<td align="center"><img src="docs/screens/commands-it-who.png" width="172" alt="Risposta dell’hub alla richiesta /who"><br>Risposta a /who</td>
</tr>
</table>

In **Altro → Risposte hub** puoi scorrere tutte le parti della risposta e leggere eventuali errori. L’hub può riservare `/who` agli operatori. **Membri noti** mostra le persone che il MAX ha già visto nella stanza. La loro presenza attuale resta da verificare.

Quando il MAX è sbloccato, scegli **Tocca per i dettagli** sugli avvisi di sistema lunghi per leggere il testo completo. Gli avvisi dei messaggi aprono la conversazione.

### Dove riprendere la lettura

In **Messaggi → LoRa** trovi due contatori separati per **LXMF diretto** e **Chat RRC**. Apri **Chat RRC** e scegli la stanza con il numero accanto al nome. L’etichetta **Da leggere** indica da dove riprendere la lettura.

<table>
<tr>
<td align="center"><img src="docs/screens/ux-it-lora.png" width="172" alt="Menu LoRa con i conteggi di LXMF e RRC"><br>Non letti per servizio</td>
<td align="center"><img src="docs/screens/ux-it-rooms.png" width="172" alt="Elenco delle stanze con i messaggi da leggere"><br>Non letti per stanza</td>
<td align="center"><img src="docs/screens/ux-it-room.png" width="172" alt="Cronologia con l’indicatore Da leggere"><br>Primo messaggio da leggere</td>
</tr>
</table>

Il MAX apre la cronologia salvata nella memoria interna anche durante la riconnessione. Il conteggio scende quando i messaggi sono visibili sullo schermo sbloccato. Se salti una pagina, i suoi messaggi restano da leggere.

Per sfogliare la cronologia usa **Messaggi precedenti** in alto e **Messaggi successivi** in basso. Se compare **Cronologia non disponibile**, tocca **Riprova**. La stanza mostra i messaggi ricevuti e salvati dal MAX. Quelli inviati durante un’interruzione possono mancare.

Negli **SMS** e in **LXMF diretto** puoi sfogliare le conversazioni con gli stessi comandi. Per leggere un testo LXMF lungo tocca **Messaggio completo**, poi **Parte successiva** o **Parte precedente**.

## Guida alle funzioni

**Wi-Fi nella barra di stato.** Sulla Home, nella schermata di blocco, nei menu e nelle app, l’icona è barrata se il Wi-Fi è spento, grigia se è acceso senza rete e lampeggia come LTE durante la connessione. Le tacche usano le stesse soglie di **Impostazioni → Connessioni → Wi-Fi**, senza nuove scansioni.

| Tacche | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Segnale (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 o sconosciuto |

### LTE dai controlli rapidi

Tocca la barra di stato. Ogni tocco sul riquadro LTE passa alla modalità successiva. Puoi anche sceglierla direttamente in **Impostazioni → Connessioni → Rete mobile → Modalità LTE**.

| Riquadro | Servizi sul MAX |
| --- | --- |
| **LTE off** | Modem spento. |
| **LTE dati** | Solo dati mobili. Puoi consultare gli SMS salvati. Chiamate ordinarie in uscita e invio di SMS sono disattivati. |
| **LTE voce** | Chiamate e SMS, senza dati mobili. |
| **LTE v+d** | Chiamate, SMS e dati mobili. Il tocco successivo torna a **LTE off**. |

**Solo dati riguarda il MAX.** La rete può ancora inoltrare chiamate e messaggi. Il MAX silenzia le chiamate in arrivo senza rifiutarle e conserva gli SMS ricevuti senza avvisi. Puoi trovare chiamate perse. Per chiamare e inviare SMS scegli **LTE voce** o **LTE v+d**. I comandi di emergenza restano disponibili. Quando riattivi i dati, il MAX ricorda la scelta tra **Su richiesta** e **Sempre attivo**.

### Gravity e percorsi Reticulum

Apri **Impostazioni → Connessioni → Reticulum → Avanzate → Gravity**. Inserisci un numero intero con segno a 32 bit per **LoRa**, **TCP via Wi-Fi** e **TCP via LTE**, poi tocca **Salva**. I tre valori partono da `0`. Lasciali a zero per mantenere le preferenze predefinite.

Nell’esempio, LoRa vale `1`, TCP via Wi-Fi `2` e TCP via LTE `-1`. A parità di percorso il MAX preferisce TCP a LoRa quando usa il Wi-Fi, e LoRa a TCP quando usa LTE.

Se due annunci hanno lo stesso istante di emissione e il nuovo percorso ha un numero di salti uguale o inferiore, un valore Gravity strettamente maggiore può far preferire il nuovo percorso. Un annuncio più recente resta prioritario. **Priorità uplink** sceglie separatamente il collegamento IP. Per TCP conta solo quello attivo.

<img src="docs/screens/quick-controls-it.png" width="172" alt="Controlli rapidi con voce, SMS e dati"> <img src="docs/screens/gravity-it.png" width="172" alt="Gravity per LoRa e TCP">

### Collegarsi a Chat RRC

1. In **Messaggi → LoRa → Chat RRC** scegli un hub annunciato o inserisci la destinazione del servizio RRC di 32 cifre esadecimali fornita dal gestore. Se usi TCP, imposta anche host e porta in **Connessioni → Reticulum → Reticulum su IP**.
2. Entra nelle stanze che vuoi seguire. Il MAX cerca il servizio salvato di norma prima via Wi-Fi, poi via LTE e infine via LoRa. Rispetta le radio abilitate, la priorità IP scelta, i dati disattivati e il silenzio radio.
3. Dopo un riavvio o un’interruzione, il MAX prova a ristabilire il collegamento e rientra nelle stanze salvate appena possibile. I tempi tra i tentativi dipendono dal profilo energetico. La consegna richiede un percorso e un servizio raggiungibile.

**Esci** rimuove una stanza dal ripristino automatico. **Disconnetti** lo sospende per l’intera sessione. Una sessione RRC via TCP può mantenere attivi i dati LTE anche con **Su richiesta** e lo schermo bloccato.

### Guida e lingue

In **Impostazioni → Lingua** scegli italiano, inglese o spagnolo. Tocca **?** nella schermata o **Aiuto** nel menu di scelta. Le opzioni meno frequenti si trovano in **Avanzate**. Il [configuratore USB](https://shapeless-knt.github.io/jacce/#it) ha gli stessi tre selettori di lingua.

### Connessione e autonomia

**Avvio e ripresa della rete.** Quando il MAX si riavvia con il modem ancora acceso, cerca il canale di comando CMUX già aperto prima di intervenire sul tasto di alimentazione. Dopo una chiamata o il recupero del modem, una richiesta dati attiva può ripartire appena la linea è libera. Il firmware non ricompone il numero.

**Dati LTE.** Se il modem rifiuta ripetutamente la configurazione IPv4 su un profilo a doppia pila, il MAX può passare automaticamente a IPv4 sullo stesso APN Internet. Verifica prima la SIM, la registrazione IMS e le operazioni in corso. Il cambio riavvia brevemente la radio e può interrompere la reperibilità. Il profilo IMS resta invariato.

**Il modem resta in ascolto anche a schermo bloccato.** Con il modem acceso, tutti i profili energetici mantengono attiva la UART interna del modem. Per ricevere chiamate e SMS seleziona **LTE voce** o **LTE v+d**. Quando il modem è inattivo, il MAX programma un controllo chiamate di riserva ogni 3 secondi. Dopo una sessione LTE ricontrolla chiamate e messaggi e può chiudere il solo canale dati. La disponibilità del servizio e di VoLTE dipende da copertura, SIM, operatore e modem.

In **Impostazioni → Gestione energia → Profilo energetico** scegli **Massimo risparmio** per ridurre i controlli facoltativi e il lavoro in background con le radio selezionate. La CPU può scendere a 40 MHz quando il dispositivo è inattivo e le periferiche lo consentono. **Bilanciato** è il profilo predefinito. **Prestazioni** privilegia la rapidità di risposta.

Scegli **LTE dati** o **LTE v+d** per visualizzare **Gestione energia → Attività in background → Dati mobili**. Seleziona **Su richiesta** per collegarti quando serve. **Sempre attivo** consuma di più. Per le sole chiamate e gli SMS scegli **LTE voce** nei controlli rapidi. In **Gestione energia → Avanzate** controlla corrente e carica residua. Il registro su microSD ti permette di [confrontare i consumi sul tuo MAX](docs/energy.md). L’autonomia effettiva va misurata con la tua rete e le tue app.

In **Strumenti → Contapassi** tocca **Ferma conteggio** per conservare i passi già contati. Per spegnere del tutto il sensore, disattiva anche risveglio con movimento e rilevamento cadute in **Avanzate**. Questo disattiva anche gli avvisi automatici di caduta.

<img src="docs/screens/energy-it.png" width="172" alt="Gestione energia"> <img src="docs/screens/energy-profiles-it.png" width="172" alt="Profilo energetico"> <img src="docs/screens/steps-stopped-it.png" width="172" alt="Contapassi disattivato"> <img src="docs/screens/energy-help-it.png" width="172" alt="Aiuto">

### Strumenti e radio web

- **PING** misura la latenza verso un host con cinque richieste ICMP. Mostra le risposte ricevute, la perdita di pacchetti e i tempi minimo, medio e massimo.
- **TRACEROUTE** mostra il percorso verso una destinazione IPv4, con l’indirizzo e il tempo di risposta di ogni nodo che risponde, fino a 30 salti.
- **Radio web** e lettore MP3 condividono i buffer in PSRAM. Lo spazio per il lavoro del decoder è riservato fin dall’avvio.

Apri **Strumenti** e premi **P** per PING o **T** per TRACEROUTE. Entrambe le app usano la connessione Wi-Fi o LTE attiva.

<table>
<tr>
<td align="center"><img src="docs/screens/tools.png" width="172" alt="Strumenti"><br>Strumenti</td>
<td align="center"><img src="docs/screens/ping.png" width="172" alt="PING"><br>PING</td>
<td align="center"><img src="docs/screens/traceroute.png" width="172" alt="TRACEROUTE"><br>TRACEROUTE</td>
<td align="center"><img src="docs/screens/stream-icy.png" width="172" alt="Radio web"><br>Radio web</td>
</tr>
</table>

### Notifiche e connettività

<table>
<tr>
<td align="center"><img src="docs/screens/lockscreen.png" width="172" alt="Schermo bloccato"><br>Schermo bloccato</td>
<td align="center"><img src="docs/screens/lock-message.png" width="172" alt="Notifica"><br>Notifica</td>
<td align="center"><img src="docs/screens/lock-pin.png" width="172" alt="Sblocco"><br>Sblocco</td>
<td align="center"><img src="docs/screens/lock-opened.png" width="172" alt="Messaggio"><br>Messaggio</td>
</tr>
</table>

- **Notifiche sulla schermata di blocco.** Lo sfondo resta libero finché non arriva un avviso. Tocca la scheda e inserisci il PIN per aprire il messaggio selezionato. In **Impostazioni → Avvisi e SOS → Notifiche → Home e blocco schermo** puoi nascondere le anteprime, vedere solo il conteggio o aggiungere il testo.
- **Rete mobile.** Le barre seguono il segnale e la sigla indica la rete in uso. Il MAX distingue la ricerca della cella, l’assenza di segnale e il modem spento. La [scheda hardware](docs/T-Deck-MAX.md) descrive il profilo A7682E.
- **SMS e dati.** I messaggi supportano accenti e testi in più parti. Puoi scegliere il [profilo Internet della SIM](docs/apn-directory.md), controllare i consumi e [condividere la connessione LTE via USB](docs/USB-LTE.md).
- **Configurazione USB.** Scegli Seriale sul MAX sbloccato, seleziona la porta nel browser, prepara i parametri e inviali quando il MAX è pronto. Il dispositivo mostra le modifiche prima di salvarle.

## Scarica jacceOS

Scarica [l’archivio del ramo principale](https://github.com/shapeless-kNt/jacce/archive/refs/heads/main.zip) per ottenere firmware, strumenti e sorgenti insieme. Per i modelli precedenti consulta [l’archivio delle release](https://github.com/shapeless-kNt/jacce/releases).

> [!IMPORTANT]
> Usa questi file solo su **LILYGO T-Deck MAX con SIMCom A7682E**, ESP32-S3, 16 MiB di flash e 8 MiB di PSRAM. Verifica il [modello e i pin](src/boards/tdeckmax/config/BoardConfig.h). Lascia collegata la batteria anche quando alimenti il modem via USB. La disponibilità dei servizi voce dipende dalla SIM, dalla rete e dal profilo dell’operatore. Tieni a disposizione un telefono per le emergenze.

| File | Destinazione | Uso |
| --- | --- | --- |
| [Firmware completo](release/jacce-0.5b-14-T-Deck-MAX-full.bin) | `0x0` | Prima installazione. **Sovrascrive le impostazioni NVS** e l’applicazione. |
| [Applicazione](release/jacce-0.5b-14-T-Deck-MAX-app.bin) | `0x10000` | Aggiornamento con bootloader compatibile, [partizioni corrispondenti](partitions/jacce-16mb.csv) e slot attivo `app0`. |
| [SHA-256](release/SHA256SUMS) · [Librerie LGPL](release/jacce-0.5b-14-library-sources.tar.xz) | Computer | Verifica dei download e sorgenti delle librerie. |

### Aggiornamento da USB

Dalla **0.5b-7**, **0.5b-8**, **0.5b-9**, **0.5b-10**, **0.5b-11**, **0.5b-12** o **0.5b-13** puoi aggiornare la sola applicazione via USB. Usa lo script e l’immagine dello stesso archivio **0.5b-14** per conservare le impostazioni e la cronologia RRC nella memoria interna.

Estrai l’archivio, salva i dati della microSD, chiudi il monitor seriale e collega un solo MAX con un cavo dati. Se compare la scelta USB, sblocca il MAX e scegli **Seriale**. Da PowerShell nella cartella del progetto sostituisci `COM5` con la tua porta.

```powershell
py -m pip install esptool==5.7.0
py .\scripts\update-app.py --port COM5 --write
```

Lo [script](scripts/update-app.py) verifica chip, partizioni, versione e slot attivo. Crea una copia privata in `%USERPROFILE%\jacce-backups` e scrive solo l’applicazione. Ometti `--write` per eseguire esclusivamente la verifica e la copia. Per una prima installazione salva prima la flash e usa il firmware completo. La [manutenzione del modem](docs/baseband-cli.md) è separata.

## Configurazione USB

[![Installa e configura jacce via USB](web/configure-it.svg)](https://shapeless-knt.github.io/jacce/#it)

### Scegliere la modalità USB

Il MAX mostra la scelta quando rileva alimentazione sulla presa USB, anche con un semplice caricatore. Per ricaricare il dispositivo puoi lasciarlo bloccato. Per scambiare dati usa un computer fidato e un cavo dati.

In **Impostazioni → Dispositivo e tasti → Configurazione USB** puoi riaprire il menu con **Scegli modalità USB** e regolare le seguenti opzioni.

- In **Modalità predefinita**, per impostare **Seriale** o **Archivio** leggi l’avviso di sicurezza e conferma. Con il MAX sbloccato, il computer potrebbe ottenere accesso automatico alla porta o ai file allo scadere dell’attesa.
- Il valore iniziale di **Attesa USB** è 10 secondi. Scegli da 1 a 120 secondi oppure **0** per lasciare la scelta aperta senza conto alla rovescia e senza selezione automatica.
- In **Accesso ai file** puoi richiedere per **Archivio** il codice di sblocco o una password USB dedicata, oppure lasciare disattivata questa verifica aggiuntiva. Se attiva, serve anche allo scadere dell’attesa. Per cambiare la protezione serve il codice di sblocco. Scegli una password di 6–64 caratteri ASCII stampabili, senza spazi alle estremità e con almeno due caratteri diversi. La protezione dell’accesso non cifra i file.

**Se il MAX è bloccato, Seriale e Archivio richiedono lo sblocco con il PIN anche allo scadere dell’attesa.** Quando blocchi di nuovo il MAX, la porta seriale USB e l’eventuale sessione di configurazione dal browser si chiudono. Il [tethering LTE](docs/USB-LTE.md) e la [manutenzione del modem](docs/baseband-cli.md) si avviano separatamente dal MAX sbloccato.

Il bootloader nella ROM dell’ESP32-S3 funziona indipendentemente da jacceOS. Al reset il computer può rilevare brevemente una porta USB. Per entrare nel bootloader tieni premuto **BOOT**, premi e rilascia **RESET**, poi rilascia **BOOT**.

### Installazione e aggiornamento dal browser

1. Apri la [pagina USB](https://shapeless-knt.github.io/jacce/#it) da un computer fidato con un browser che supporta Web Serial. Premi **Installa o aggiorna**. Verifica fisicamente che la scheda sia un **T-Deck MAX con modem A7682E**. La porta USB identifica il chip. Conferma il modello e scegli l’operazione.
   - **Aggiornamento app** conserva impostazioni, chiavi e file. Richiede un’app jacceOS riconosciuta e lo slot `app0` attivo e stabile.
   - **Installazione completa** cancella tutti i 16 MiB di flash interna, anche con jacceOS già installato. Senza le chiavi potresti perdere l’accesso ai file cifrati sulla microSD. Con flash vuota o altro firmware è l’unica opzione disponibile.
2. Lascia la batteria collegata. Salva a parte il contenuto della microSD, chiudi i monitor seriali e collega il MAX con un cavo dati. Se appare la scelta USB, sblocca il MAX e scegli **Seriale**. Premi **Connetti e verifica** e scegli la porta USB Serial/JTAG dell’ESP32. Il controllo riavvia il MAX e interrompe temporaneamente la telefonia e i messaggi.
3. Prima della scrittura premi **Salva e verifica copia**. La copia privata dei 16 MiB di flash può contenere chiavi e password. Se il browser scarica il file, selezionalo di nuovo quando richiesto per il confronto locale.
4. Controlla l’operazione scelta. Per aggiornare premi **Aggiorna solo l’app**. Per l’installazione completa servono due conferme. Premi **Ho capito, continua**, poi digita `MAX` e premi **Cancella tutta la flash e installa** solo se intendi eliminare tutti i dati interni.
5. Tieni collegato il cavo fino alla verifica finale. La pagina controlla l’impronta SHA-256 prima della scrittura e rilegge quanto ha scritto. Se la verifica fallisce, fermati e leggi il motivo. Al riavvio controlla **Impostazioni → Info** e scegli **Seriale** se vuoi configurare il MAX.

### Configurare il MAX dal browser

1. Scegli **Configura**. Compila solo le sezioni da cambiare, anche prima di collegarti. Con **Verifica impostazioni** puoi controllare il formato sul computer. Il browser non legge le impostazioni salvate. Usa la 0.5b-14 per tutti i campi.
2. Puoi aggiungere una rete Wi-Fi per invio, scegliere i servizi LTE, impostare il profilo energetico, i sensori, lo schermo, i tasti e gli avvisi. In **Reticulum e chat RRC** inserisci host e porta TCP, eventuali dati IFAC e la destinazione RRC di 32 cifre esadecimali. L’opzione **Rimuovi** cancella l’IFAC solo per l’interfaccia scelta. In **LoRa** trovi la radio e il suo IFAC separato.
3. Sblocca il MAX e scegli **Seriale**. Nel browser premi **Connetti T-Deck MAX** e seleziona la porta. Sul MAX apri **Impostazioni → Dispositivo e tasti → Configurazione USB → Avvia → Sì**.
4. Premi **Invia configurazione** quando il MAX è pronto. Rivedi le modifiche sul dispositivo e tocca **Applica** entro due minuti da **Avvia**. Con **Annulla** scarti l’invio. I dati passano via cavo con `JACCE-CONFIG/1`. PIN, accesso alle memorie, antenna e attivazione degli avvisi di caduta si gestiscono sul MAX.

### Trasferire file via USB

> [!WARNING]
> **Archivio riavvia il MAX e sospende la telefonia e le app.** Puoi perdere chiamate durante il trasferimento.

Sblocca il MAX, scegli **Archivio** e inserisci la password se richiesta. Dopo il riavvio il computer vede le unità disponibili tramite USB Mass Storage. Puoi copiare, creare, rinominare e cancellare file e cartelle direttamente dal gestore file del computer.

Senza microSD, il computer vede solo **jacce Internal**. Se il MAX riconosce la scheda, vede anche **jacce microSD**. Il computer può mostrare le etichette dei volumi al posto dei nomi USB. Il MAX lascia inalterate le etichette FAT esistenti. Per cambiare scheda, torna prima in **Solo ricarica**. Sostituisci la microSD a cavo scollegato, ricollega il MAX e scegli di nuovo **Archivio**.

| Unità | Contenuto |
| --- | --- |
| **jacce Internal** | Volume FAT12 persistente per i file personali. Può essere vuoto anche se hai già messaggi sul MAX. Impostazioni, chiavi e database privati restano separati. Alla prima apertura servono almeno 2,125 MiB liberi per creare il volume, da 0,5 a 4 MiB secondo lo spazio disponibile. Dopo il riavvio apri **File → Unità → Interna**. |
| **jacce microSD** | Scheda intera, compresi eventuali archivi delle app. Inseriscila prima del collegamento e usa un formato leggibile sul MAX e sul computer. Il MAX mantiene il formato e l’etichetta originali. Se il computer propone di formattarla, annulla e controlla la scheda. |

**Per terminare il trasferimento**, attendi che le scritture finiscano ed espelli in sicurezza **tutte** le unità del MAX dal computer. Se sono presenti due unità, puoi espellerne una e continuare a usare l’altra. Dopo aver confermato al computer l’espulsione dell’ultima unità, il MAX si riavvia in **Solo ricarica**. Puoi lasciare il cavo collegato. Per questa connessione la scelta USB resta chiusa anche se avevi impostato **Archivio** come predefinito. Puoi riaprirla con **Configurazione USB → Scegli modalità USB**.

Se il computer completa l’espulsione senza inviare il comando al MAX, la schermata **Archivio** rimane visibile. In questo caso scollega il cavo **solo dopo** la conferma di rimozione sicura di tutte le unità sul computer.

Il buffer USB è di 4 KiB. Il MAX raggruppa i settori consecutivi e completa le scritture prima di confermarle al computer. La velocità dipende dal supporto e dal tipo di trasferimento.

[Dettagli sulle memorie](docs/T-Deck-MAX.md#file-e-modalità-usb).

## Guida illustrata

Le schermate del simulatore usano dati di esempio. Apri una sezione per vedere i comandi e le immagini a risoluzione nativa.

<details open>
<summary><strong>01 · Primo accesso, Home e tastiere</strong></summary>

<table>
<tr>
<td width="62%"><strong>Avvio di jacceOS</strong><br>Accendi il T-Deck MAX e attendi la schermata di blocco. Al primo accesso crea un codice personale. Dopo ogni riavvio ti servirà per tornare alla Home.</td>
<td align="center"><img src="docs/screens/boot.png" width="138" alt="Avvio di jacceOS"></td>
</tr>
<tr>
<td width="62%"><strong>Crea il codice</strong><br>Al primo avvio scegli un PIN di sei cifre o una frase più lunga. Usa da 6 a 64 caratteri ASCII stampabili, almeno due diversi, senza spazi iniziali o finali. Non esiste un PIN di fabbrica.</td>
<td align="center"><img src="docs/screens/enroll.png" width="138" alt="Crea un codice"></td>
</tr>
<tr>
<td width="62%"><strong>Schermata di blocco</strong><br>Controlla ora, data, batteria e stato delle radio senza aprire le app. Tocca <code>Sblocca</code> per inserire il codice o <code>Riposo</code> per lasciare sul display soltanto lo sfondo e il messaggio di riattivazione.</td>
<td align="center"><img src="docs/screens/lockscreen.png" width="138" alt="Blocco e riposo"></td>
</tr>
<tr>
<td width="62%"><strong>Dalla notifica alla chat</strong><br>Con il solo conteggio il nome e il testo restano privati. Con le anteprime puoi leggere una riga di SMS o LXMF. Tocca la scheda e inserisci il PIN per aprire il messaggio.</td>
<td align="center"><img src="docs/screens/lock-count.png" width="122" alt="Solo conteggio"> <img src="docs/screens/lock-lxmf.png" width="122" alt="Anteprima LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>Sblocco</strong><br>Passa dal tastierino numerico alla tastiera completa con il pulsante in basso. Puoi anche scrivere con la tastiera fisica. Il comando di emergenza resta accessibile sullo schermo bloccato.</td>
<td align="center"><img src="docs/screens/unlock-keyboard.png" width="122" alt="Sblocco con frase"> <img src="docs/screens/unlock.png" width="122" alt="Sblocco con codice"></td>
</tr>
<tr>
<td width="62%"><strong>Verifica del codice</strong><br>Il primo sblocco dopo un riavvio può richiedere alcuni secondi. Ogni tentativo errato allunga l’attesa fino a cinque minuti. Il riavvio conserva il conteggio degli errori.</td>
<td align="center"><img src="docs/screens/unlock-check.png" width="138" alt="Verifica del codice"></td>
</tr>
<tr>
<td width="62%"><strong>Home e scorciatoie</strong><br>Tocca un’icona o premi la lettera nel riquadro. Con <code>M</code> apri Messaggi, con <code>U</code> Utilità e con <code>S</code> Impostazioni. La freccia in alto a sinistra riporta al livello precedente.</td>
<td align="center"><img src="docs/screens/home.png" width="138" alt="Avvio app"></td>
</tr>
<tr>
<td width="62%"><strong>Controlli rapidi</strong><br>Tocca la barra di stato per gestire modem LTE, Wi-Fi, LoRa, GNSS, Bluetooth, audio, luce della tastiera e inversione. Ogni tocco su LTE cambia modalità. L’icona SD indica lo stato della scheda. Regola il volume locale da 0 a 100% e la luce dello schermo da 0 a 3. La chiamata ha un volume separato.</td>
<td align="center"><img src="docs/screens/quick-controls-it.png" width="138" alt="Controlli rapidi"></td>
</tr>
<tr>
<td width="62%"><strong>Inversione dello schermo</strong><br>Con <code>Inverti</code> scambi il bianco e il nero su tutto il pannello a inchiostro elettronico. L’effetto si estende alla schermata di avvio, al tastierino del PIN e ai giochi.</td>
<td align="center"><img src="docs/screens/inverted.png" width="138" alt="Inversione"></td>
</tr>
<tr>
<td width="62%"><strong>Tastiera fisica e touch</strong><br>La tastiera a schermo lascia visibile il campo attivo. Sulla tastiera fisica usa <code>Shift</code> per le maiuscole e <code>SYM</code> o <code>Alt</code> per i simboli stampati. Premi il modificatore una volta o tienilo premuto. Con <code>SYM + MIC</code> scrivi zero.</td>
<td align="center"><img src="docs/screens/keyboard.png" width="122" alt="Tastiera"> <img src="docs/screens/keyboard-shift.png" width="122" alt="Maiuscole"></td>
</tr>
<tr>
<td width="62%"><strong>Numeri, segni e simboli</strong><br>Con <code>123</code> apri numeri e punteggiatura. Sfoglia le pagine dei simboli per parentesi, valute e frazioni. Le frecce spostano il cursore senza chiudere la tastiera.</td>
<td align="center"><img src="docs/screens/keyboard-numbers.png" width="92" alt="Cifre e punteggiatura"> <img src="docs/screens/keyboard-symbols.png" width="92" alt="Simboli"> <img src="docs/screens/keyboard-more.png" width="92" alt="Altri caratteri"></td>
</tr>
<tr>
<td width="62%"><strong>Lettere accentate</strong><br>Le pagine dedicate alle lettere accentate includono anche le maiuscole. Dopo aver scritto, nascondi la tastiera per controllare i campi del modulo prima di salvare.</td>
<td align="center"><img src="docs/screens/keyboard-accents.png" width="122" alt="Accenti"> <img src="docs/screens/keyboard-capitals.png" width="122" alt="Accenti maiuscoli"></td>
</tr>
</table>

</details>

<details>
<summary><strong>02 · Telefono, contatti e SMS</strong></summary>

<table>
<tr>
<td width="62%"><strong>Chiamate in vivavoce</strong><br>Inserisci il numero con il prefisso internazionale e tocca <code>Chiama</code>. Per le chiamate ordinarie seleziona <code>LTE voce</code> o <code>LTE v+d</code>. Servono una SIM compatibile e la registrazione alla rete dell’operatore.</td>
<td align="center"><img src="docs/screens/phone.png" width="138" alt="Composizione"></td>
</tr>
<tr>
<td width="62%"><strong>Registro chiamate</strong><br>Apri <code>Recenti</code> per distinguere le chiamate ricevute, effettuate e perse. Ogni riga riporta l’ora o il giorno e, quando disponibile, la durata. Tocca una voce per riportare il numero nel tastierino.</td>
<td align="center"><img src="docs/screens/recent-calls.png" width="138" alt="Chiamate recenti"></td>
</tr>
<tr>
<td width="62%"><strong>Risposta e segreteria</strong><br>Il nome compare se il numero è in rubrica. Puoi rispondere, rifiutare o scegliere <code>Segreteria</code>. Quest’ultima azione rifiuta la chiamata e dipende dall’inoltro su occupato configurato con l’operatore.</td>
<td align="center"><img src="docs/screens/incoming-call.png" width="138" alt="Chiamata in arrivo"></td>
</tr>
<tr>
<td width="62%"><strong>Durante la chiamata</strong><br>Controlla il nome o il numero e la durata della chiamata. Usa <code>Muto</code> per disattivare il microfono, i pulsanti del volume per regolare il vivavoce e <code>Termina</code> per chiudere.</td>
<td align="center"><img src="docs/screens/active-call.png" width="138" alt="Chiamata in corso"></td>
</tr>
<tr>
<td width="62%"><strong>Toni DTMF</strong><br>Durante la chiamata apri <code>Tasti</code> per rispondere ai menu vocali automatici. Il tastierino invia cifre, asterisco e cancelletto. Puoi nasconderlo e tornare ai comandi della chiamata.</td>
<td align="center"><img src="docs/screens/dtmf.png" width="138" alt="Tastierino DTMF durante la chiamata"></td>
</tr>
<tr>
<td width="62%"><strong>Rubrica condivisa</strong><br>Con <code>Aggiungi</code> salva un nome e almeno un recapito. Puoi inserire un numero di telefono, un indirizzo LXMF di 32 cifre esadecimali o entrambi. Così un singolo contatto può essere raggiungibile anche fuori dalla rete cellulare.</td>
<td align="center"><img src="docs/screens/contacts.png" width="122" alt="Rubrica"> <img src="docs/screens/new-contact.png" width="122" alt="Nuovo contatto"></td>
</tr>
<tr>
<td width="62%"><strong>Scheda del contatto</strong><br>Usa i pulsanti accanto al recapito per avviare una chiamata, inviare un SMS o aprire una conversazione LXMF. Con <code>Modifica</code> puoi correggere nome, numero o destinazione mesh.</td>
<td align="center"><img src="docs/screens/contact.png" width="138" alt="Azioni contatto"></td>
</tr>
<tr>
<td width="62%"><strong>Scegli il canale</strong><br>In Messaggi, <code>X</code> apre gli SMS e <code>R</code> apre il menu LoRa per LXMF e RRC. Per uno scambio tra dispositivi vicini trovi Chat BT ed ESP-NOW. Ogni canale ha requisiti e garanzie di consegna diversi.</td>
<td align="center"><img src="docs/screens/messaging.png" width="138" alt="Messaggi"></td>
</tr>
<tr>
<td width="62%"><strong>Nuovo SMS</strong><br>Scegli una conversazione per riprenderla dall’ultimo messaggio oppure tocca <code>Nuovo</code>. Puoi digitare un numero o scegliere un contatto. Gli SMS ordinari sono leggibili dall’operatore.</td>
<td align="center"><img src="docs/screens/sms.png" width="122" alt="Conversazioni SMS"> <img src="docs/screens/sms-new.png" width="122" alt="Nuovo SMS"></td>
</tr>
<tr>
<td width="62%"><strong>Contatore degli SMS</strong><br>Il contatore tiene conto della codifica GSM-7 o UCS-2. Alcuni caratteri riducono lo spazio per segmento. jacceOS chiede conferma per un invio multiplo e consente fino a otto segmenti per volta.</td>
<td align="center"><img src="docs/screens/sms-thread.png" width="138" alt="SMS con Bob"></td>
</tr>
<tr>
<td width="62%"><strong>Dal messaggio alla rubrica</strong><br>Apri <code>Info</code> per controllare chi ha inviato il messaggio. Puoi richiamare il numero, aprire la scheda esistente o salvare il mittente con un nome riconoscibile.</td>
<td align="center"><img src="docs/screens/sms-info.png" width="122" alt="Informazioni SMS"> <img src="docs/screens/sms-add.png" width="122" alt="Aggiungi numero ai contatti"></td>
</tr>
</table>

</details>

<details>
<summary><strong>03 · Messaggi privati e nodo LXMF</strong></summary>

<table>
<tr>
<td width="62%"><strong>Messaggi → LoRa</strong><br>Da qui apri i messaggi diretti, le stanze RRC e il pannello del nodo. Reticulum può usare LoRa senza SIM né Internet oppure un collegamento IP configurato. La destinazione deve essere raggiungibile attraverso la rete scelta.</td>
<td align="center"><img src="docs/screens/lora-messages.png" width="138" alt="Messaggi LoRa"></td>
</tr>
<tr>
<td width="62%"><strong>Nome LXMF</strong><br>Scegli il nome da includere negli annunci LXMF oppure lascia il campo vuoto per usare quello del dispositivo. Per identificare con certezza un contatto confronta l’indirizzo completo attraverso un canale fidato.</td>
<td align="center"><img src="docs/screens/lxmf-name.png" width="138" alt="Nome LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>LXMF diretto</strong><br>Le conversazioni mostrano mittente, ora, anteprima e messaggi da leggere. Con <code>Annuncia</code> segnali la tua presenza sulle interfacce attive. <code>Nodo</code> apre i dati di rete senza passare dalle impostazioni.</td>
<td align="center"><img src="docs/screens/lxmf.png" width="138" alt="Conversazioni LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>Scegli il destinatario</strong><br>Con <code>Nuovo</code> trovi sia la rubrica sia i nodi ascoltati sulla mesh. Gli indirizzi abbreviati aiutano a distinguere i nomi uguali. Il conteggio degli hop indica i passaggi del percorso radio.</td>
<td align="center"><img src="docs/screens/lxmf-new.png" width="122" alt="Nuovo messaggio LXMF"> <img src="docs/screens/lxmf-heard.png" width="122" alt="Destinatari sulla mesh"></td>
</tr>
<tr>
<td width="62%"><strong>Conversazione e consegna</strong><br>Scrivi il testo e tocca la freccia per inviarlo. Ogni fumetto riporta l’ora e i dati disponibili sul trasporto o sulla consegna. Se manca un collegamento, i messaggi in coda devono attendere una via disponibile.</td>
<td align="center"><img src="docs/screens/lxmf-thread.png" width="138" alt="Messaggio e audio LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>Note vocali LXMF</strong><br>Usa l’icona audio accanto al testo o il tasto <code>MIC</code> per registrare fino a 15 secondi. jacceOS comprime l’audio con Codec2. Scegli se inviare o scartare. Tocca il messaggio vocale ricevuto per ascoltarlo. Sono brevi registrazioni, senza una chiamata in diretta.</td>
<td align="center"><img src="docs/screens/keyboard-chat.png" width="122" alt="Tastiera in conversazione"> <img src="docs/screens/lxmf-voice.png" width="122" alt="Nota vocale pronta per l’invio"></td>
</tr>
<tr>
<td width="62%"><strong>Indirizzo e riservatezza</strong><br>In <code>Info</code> trovi l’indirizzo LXMF completo e puoi salvarlo in rubrica. Reticulum cifra il contenuto da un’estremità all’altra. Se è disponibile un nodo di propagazione, può conservare il messaggio cifrato per un destinatario offline.</td>
<td align="center"><img src="docs/screens/lxmf-info.png" width="122" alt="Dettagli LXMF"> <img src="docs/screens/lxmf-add.png" width="122" alt="Aggiungi destinazione ai contatti"></td>
</tr>
<tr>
<td width="62%"><strong>Pannello del nodo</strong><br>Controlla l’ultimo annuncio, le interfacce e la sincronizzazione con il nodo di propagazione. Puoi inviare un altro annuncio, avviare una sincronizzazione e vedere quanti nodi e percorsi sono noti.</td>
<td align="center"><img src="docs/screens/lxmf-node.png" width="138" alt="Nodo LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>Nodi ascoltati</strong><br>Per ogni annuncio puoi leggere tempo trascorso, hop e, quando disponibili, potenza ricevuta in dBm e rapporto segnale/rumore. <code>PN</code> identifica un nodo di propagazione. Tocca una destinazione per esaminarla o salvarla.</td>
<td align="center"><img src="docs/screens/lxmf-peers.png" width="138" alt="Nodi ascoltati"></td>
</tr>
<tr>
<td width="62%"><strong>Interfacce di rete</strong><br>Leggi frequenza, larghezza di banda e stato della radio. Confronta gli stati di Wi-Fi, LTE e nodo TCP per capire se Reticulum ha una via IP oltre alla radio.</td>
<td align="center"><img src="docs/screens/interfaces.png" width="138" alt="Interfacce"></td>
</tr>
</table>

</details>

<details>
<summary><strong>04 · Stanze RRC e chat di prossimità</strong></summary>

<table>
<tr>
<td width="62%"><strong>Scopri un hub RRC</strong><br>Scegli un hub annunciato sulla mesh. L’elenco indica il trasporto, il numero di hop e gli hub già salvati. Tocca una voce per connetterti, salvarla o rimuoverla dai preferiti.</td>
<td align="center"><img src="docs/screens/rrc-usb.png" width="138" alt="Chat RRC"></td>
</tr>
<tr>
<td width="62%"><strong>Connessione per indirizzo</strong><br>Se l’hub non appare, chiedi al gestore la destinazione del servizio RRC di 32 cifre esadecimali. L’host e la porta del nodo TCP si configurano a parte in Reticulum su IP.</td>
<td align="center"><img src="docs/screens/rrc-usb-address.png" width="138" alt="Indirizzo hub"></td>
</tr>
<tr>
<td width="62%"><strong>Nickname e connessione</strong><br>Imposta il nome che vedranno in stanza. Il pannello dell’hub permette di cambiare destinazione o disconnettersi. Disconnettersi interrompe la partecipazione alle stanze fino alla connessione successiva.</td>
<td align="center"><img src="docs/screens/rrc-hub.png" width="122" alt="Hub"> <img src="docs/screens/rrc-nickname.png" width="122" alt="Nickname"></td>
</tr>
<tr>
<td width="62%"><strong>Elenco delle stanze</strong><br>Dopo la connessione, aggiorna <code>Tutte le stanze</code> per chiedere l’elenco all’hub. Nelle tue stanze trovi le conversazioni e i conteggi dei messaggi da leggere. Considera ogni testo visibile agli altri partecipanti e al gestore dell’hub.</td>
<td align="center"><img src="docs/screens/rrc-rooms.png" width="122" alt="Stanze"> <img src="docs/screens/rrc-connected.png" width="122" alt="Stanze dell’hub RRC"></td>
</tr>
<tr>
<td width="62%"><strong>Entra, scrivi, esci</strong><br>Puoi entrare per nome anche senza elenco. Se il nome è nuovo, l’hub potrebbe creare la stanza. Rispetta il limite in byte indicato dall’hub. Uscendo conservi i messaggi locali. Cancellarli qui lascia intatte le copie degli altri.</td>
<td align="center"><img src="docs/screens/rrc-join.png" width="122" alt="Entra in una stanza"> <img src="docs/screens/rrc-chat.png" width="122" alt="Conversazione nella stanza #hut"></td>
</tr>
<tr>
<td width="62%"><strong>Bluetooth Low Energy</strong><br>In Connessioni trovi il comando BLE e l’accesso a Chat BT. La funzione è dedicata allo scambio di dati. Cuffie e microfoni Bluetooth non sono supportati.</td>
<td align="center"><img src="docs/screens/bluetooth.png" width="138" alt="Bluetooth"></td>
</tr>
<tr>
<td width="62%"><strong>Chat BT sperimentale</strong><br>L’interfaccia prevede un nome personalizzato, la ricerca di un dispositivo vicino e il confronto di un codice a sei cifre. Accetta l’abbinamento solo se i codici coincidono. Uscire o bloccare chiude la sessione.</td>
<td align="center"><img src="docs/screens/bluetooth-chat.png" width="122" alt="Chat BT"> <img src="docs/screens/bluetooth-name.png" width="122" alt="Nome Chat BT"></td>
</tr>
<tr>
<td width="62%"><strong>Abbinamento e file BLE</strong><br>Il simulatore mostra l’abbinamento, la chat e la selezione dei file. Il protocollo prevede testi fino a 120 byte, secondo il collegamento, e file fino a 4 KiB tra due dispositivi. Sulla scheda usa <code>/jacce/bt-outbox/</code> per gli invii e <code>/jacce/bt-inbox/</code> per i file accettati.</td>
<td align="center"><img src="docs/screens/bluetooth-pair.png" width="92" alt="Verifica codice Bluetooth"> <img src="docs/screens/bluetooth-conversation.png" width="92" alt="Chat BT con dispositivo associato"> <img src="docs/screens/bluetooth-files.png" width="92" alt="Invio file via Bluetooth"></td>
</tr>
<tr>
<td width="62%"><strong>Accedi a ESP-NOW</strong><br>Attiva il Wi-Fi su dispositivi compatibili e usa lo stesso canale radio. Scegli un nome e inserisci la stessa chiave casuale di 128 bit, scritta con 32 cifre esadecimali. Puoi comunicare senza accesso a Internet.</td>
<td align="center"><img src="docs/screens/esp-now.png" width="92" alt="Abilita ESP-NOW"> <img src="docs/screens/esp-now-name.png" width="92" alt="Nome ESP-NOW"> <img src="docs/screens/esp-now-key.png" width="92" alt="Chiave della stanza"></td>
</tr>
<tr>
<td width="62%"><strong>Stanza ESP-NOW</strong><br>Invia fino a 160 byte per messaggio. Chi conosce la chiave può scrivere con qualsiasi nome. La stanza conserva in memoria fino a 12 righe e le cancella quando esci. Non ci sono inoltro tra nodi o ricevute di consegna.</td>
<td align="center"><img src="docs/screens/esp-now-chat.png" width="138" alt="Stanza ESP-NOW"></td>
</tr>
</table>

</details>

<details>
<summary><strong>05 · Utilità, sveglie e agenda</strong></summary>

<table>
<tr>
<td width="62%"><strong>Utilità</strong><br>Dalla Home premi <code>U</code>. Nella griglia trovi la calcolatrice, l’agenda, le note, le mappe, il lettore di feed e la sveglia. Le lettere accanto alle icone funzionano anche dentro questo menu.</td>
<td align="center"><img src="docs/screens/utilities.png" width="138" alt="Utilità"></td>
</tr>
<tr>
<td width="62%"><strong>Otto sveglie indipendenti</strong><br>Verifica data, ora locale e fuso prima di salvare una sveglia. Imposta ora e minuti, scegli una sola volta o ogni giorno e seleziona una delle tre melodie interne. Tocca una sveglia salvata per modificarla, disattivarla o eliminarla.</td>
<td align="center"><img src="docs/screens/alarms.png" width="122" alt="Sveglie"> <img src="docs/screens/alarm.png" width="122" alt="Configurazione della sveglia"></td>
</tr>
<tr>
<td width="62%"><strong>Suoneria dalla scheda</strong><br>Con <code>File audio</code> scegli un MP3 o un WAV PCM compatibile dalla microSD. Se la scheda è assente o il brano non parte, la sveglia usa la melodia interna selezionata.</td>
<td align="center"><img src="docs/screens/alarm-file.png" width="92" alt="Suoneria da microSD"> <img src="docs/screens/alarm-audio.png" width="92" alt="Scegli suoneria da microSD"> <img src="docs/screens/alarm-custom.png" width="92" alt="Suoneria personalizzata e melodia di riserva"></td>
</tr>
<tr>
<td width="62%"><strong>Rinvio e arresto</strong><br>Rinvia di nove minuti o ferma la sveglia. Anche in blocco o riposo può interrompere audio, registrazioni e SSH, superare il muto e portare temporaneamente il volume almeno al 75%. Durante una chiamata vibra se la vibrazione è attiva. A dispositivo spento non suona. Verifica prima il risveglio sul tuo esemplare.</td>
<td align="center"><img src="docs/screens/alarm-ringing.png" width="138" alt="Sveglia e rinvio"></td>
</tr>
<tr>
<td width="62%"><strong>Calcolatrice scientifica</strong><br>Inserisci un’espressione con parentesi e potenze. Apri <code>SCI</code> per radici, logaritmi, costanti e funzioni trigonometriche. Passa da gradi a radianti con <code>DEG</code> o <code>RAD</code>. In gradi, <code>sin(30)+2^3</code> dà 8,5.</td>
<td align="center"><img src="docs/screens/calculator.png" width="122" alt="Calcolatrice"> <img src="docs/screens/calculator-expression.png" width="122" alt="Espressioni e trigonometria"></td>
</tr>
<tr>
<td width="62%"><strong>Naviga nel calendario</strong><br>La settimana parte dal lunedì. Usa le frecce singole per cambiare mese e le doppie per cambiare anno. Tocca il titolo per andare direttamente a un mese e un anno, oppure <code>Oggi</code> per tornare alla data corrente.</td>
<td align="center"><img src="docs/screens/calendar.png" width="122" alt="Calendario"> <img src="docs/screens/calendar-jump.png" width="122" alt="Vai ad anno e mese"></td>
</tr>
<tr>
<td width="62%"><strong>Evento e attività collegata</strong><br>Tocca un giorno per salvare un evento locale fino a 96 caratteri. Puoi registrarne uno per data. Spunta <code>Mostra anche in Attività</code> per ritrovarlo nell’elenco con la sua data. Completandolo aggiorni lo stesso evento senza creare duplicati.</td>
<td align="center"><img src="docs/screens/calendar-event.png" width="122" alt="Evento collegato alle attività"> <img src="docs/screens/calendar-tasks.png" width="122" alt="Attività collegate al calendario"></td>
</tr>
<tr>
<td width="62%"><strong>Attività indipendenti</strong><br>Per un impegno senza scadenza, scegli <code>Nuovo</code> in Attività. Salva fino a 64 voci di 120 caratteri ciascuna. Spunta una voce per completarla, tocca il testo per correggerlo o il cestino per eliminarla.</td>
<td align="center"><img src="docs/screens/task-editor.png" width="122" alt="Aggiungi attività"> <img src="docs/screens/task-list.png" width="122" alt="Elenco attività"></td>
</tr>
<tr>
<td width="62%"><strong>Note di testo</strong><br>Scrivi fino a 64 appunti locali di 120 caratteri ciascuno. Riapri una nota per correggerla. Le registrazioni hanno un accesso dedicato in fondo all’elenco.</td>
<td align="center"><img src="docs/screens/notes.png" width="122" alt="Note"> <img src="docs/screens/note-editor.png" width="122" alt="Scrivi nota"></td>
</tr>
<tr>
<td width="62%"><strong>Registrazioni locali</strong><br>Inserisci la microSD, autorizza il microfono e tocca <code>Registra</code>. Il registratore salva fino a cinque minuti in WAV PCM mono a 8 kHz in <code>/Voice/</code>. Riascolta i file dall’elenco anche con il microfono disattivato. Queste note restano separate dai messaggi LXMF.</td>
<td align="center"><img src="docs/screens/voice-notes.png" width="122" alt="Note vocali"> <img src="docs/screens/voice-notes-sd.png" width="122" alt="Note vocali senza scheda"></td>
</tr>
</table>

</details>

<details>
<summary><strong>06 · Mappe, feed, musica e lettura</strong></summary>

<table>
<tr>
<td width="62%"><strong>Posizione locale</strong><br>In Utilità → Navigazione attiva <code>GPS locale</code> per la sessione. Attendi un segnale valido per leggere latitudine e longitudine. Puoi consultare una carta dalla microSD anche senza ricezione satellitare.</td>
<td align="center"><img src="docs/screens/navigation.png" width="122" alt="Navigazione e GPS"> <img src="docs/screens/gps.png" width="122" alt="Coordinate GPS"></td>
</tr>
<tr>
<td width="62%"><strong>Carte offline</strong><br>Apri una carta monocromatica PBM P4 fino a 224 × 240 pixel. Per mostrare la posizione usa una carta equirettangolare con il nord in alto. Affianca a <code>carta.pbm</code> il file <code>carta.pbm.bounds</code> con quattro valori in gradi decimali separati da spazi, nell’ordine ovest, sud, est, nord.</td>
<td align="center"><img src="docs/screens/map.png" width="122" alt="Mappa PBM"> <img src="docs/screens/gps-map.png" width="122" alt="Posizione sulla mappa"></td>
</tr>
<tr>
<td width="62%"><strong>Lettore RSS e Atom</strong><br>Salva l’URL diretto di un feed tra i preferiti. Toccalo per scaricare gli aggiornamenti via Wi-Fi o LTE. Seleziona un titolo per leggere sintesi e collegamento. Il lettore gestisce fino a 16 preferiti e 32 voci per feed.</td>
<td align="center"><img src="docs/screens/rss.png" width="122" alt="Lettore RSS e Atom"> <img src="docs/screens/rss-add.png" width="122" alt="Aggiungi feed"></td>
</tr>
<tr>
<td width="62%"><strong>Media</strong><br>Dalla Home premi <code>E</code>. Nel menu usa <code>P</code> per il lettore della microSD, <code>S</code> per la radio in rete o <code>L</code> per la biblioteca. Solo la radio web richiede una connessione IP.</td>
<td align="center"><img src="docs/screens/media.png" width="138" alt="Media"></td>
</tr>
<tr>
<td width="62%"><strong>Lettore musicale</strong><br>Sfoglia le cartelle, apri un brano e tocca <code>Riproduci</code>. Il lettore supporta MP3 e WAV PCM a 16 bit, mono o stereo, da 8 a 48 kHz. Puoi arrestare il brano dalla stessa schermata.</td>
<td align="center"><img src="docs/screens/player.png" width="122" alt="Brani sulla scheda"> <img src="docs/screens/playback.png" width="122" alt="Riproduzione locale"></td>
</tr>
<tr>
<td width="62%"><strong>Radio web</strong><br>Salva l’URL HTTP o HTTPS diretto di un flusso MP3. Se un indirizzo apre la pagina dell’emittente, cerca quello del flusso audio. Reindirizzamenti, playlist, AAC e HLS non sono supportati.</td>
<td align="center"><img src="docs/screens/radio.png" width="122" alt="Radio web"> <img src="docs/screens/radio-add.png" width="122" alt="Aggiungi radio"></td>
</tr>
<tr>
<td width="62%"><strong>Stazioni e informazioni sul brano</strong><br>Conserva fino a 16 stazioni preferite. Se l’emittente invia metadati ICY, durante l’ascolto puoi vedere titolo, stazione e bitrate. Il contatore indica i byte ricevuti nella sessione corrente.</td>
<td align="center"><img src="docs/screens/radio-favorites.png" width="122" alt="Preferiti radio"> <img src="docs/screens/radio-playing.png" width="122" alt="Metadati ICY"></td>
</tr>
<tr>
<td width="62%"><strong>Biblioteca</strong><br>Leggi pagine di testo, Markdown sorgente, CSV, log e immagini PBM. Negli archivi ZIP ed EPUB puoi aprire piccoli file TXT, HTML o XHTML come testo, fino a 8 KiB. Per i PDF prepara prima le pagine sul computer con <code>scripts/prepare-document.py</code>.</td>
<td align="center"><img src="docs/screens/library.png" width="122" alt="Biblioteca"> <img src="docs/screens/reader.png" width="122" alt="Lettura"></td>
</tr>
</table>

</details>

<details>
<summary><strong>07 · File, movimento, PING, TRACEROUTE e SSH</strong></summary>

<table>
<tr>
<td width="62%"><strong>PING</strong><br>Inserisci un nome host o un indirizzo IPv4 e tocca <code>Avvia</code>. Ogni riga indica il tempo di andata e ritorno in millisecondi. RX/TX confronta le risposte ricevute con le richieste inviate.</td>
<td align="center"><img src="docs/screens/ping.png" width="148" alt="PING"></td>
</tr>
<tr>
<td width="62%"><strong>TRACEROUTE</strong><br>Inserisci la destinazione e avvia la prova. Un asterisco indica un salto senza risposta entro il tempo previsto. Il percorso può proseguire anche dopo un asterisco. Il simbolo <code>!</code> indica una destinazione irraggiungibile.</td>
<td align="center"><img src="docs/screens/traceroute.png" width="148" alt="TRACEROUTE"></td>
</tr>
<tr>
<td width="62%"><strong>Le unità del MAX</strong><br>Apri Strumenti → File e tocca <code>Unità</code> per passare da microSD a Interna. L’elenco mostra fino a 24 voci per pagina. Tocca una cartella per aprirla e <code>Cartella superiore</code> per risalire di un livello.</td>
<td align="center"><img src="docs/screens/tools.png" width="122" alt="Strumenti"> <img src="docs/screens/files.png" width="122" alt="File"></td>
</tr>
<tr>
<td width="62%"><strong>Nuova cartella</strong><br>Entra nella posizione desiderata, scegli <code>Nuova cartella</code> e scrivi il nome. Puoi così tenere separati registrazioni, testi e carte senza collegare la scheda a un computer.</td>
<td align="center"><img src="docs/screens/new-folder.png" width="138" alt="Crea cartella"></td>
</tr>
<tr>
<td width="62%"><strong>Anteprima ed eliminazione</strong><br>Apri un documento per controllarne il contenuto. Scorri il testo prima di scegliere se rinominare, copiare o eliminare il file. Per eliminarlo occorre confermare. La cartella riservata <code>/jacce/</code> resta fuori dal gestore file.</td>
<td align="center"><img src="docs/screens/file-actions.png" width="122" alt="Azioni sui file"> <img src="docs/screens/file-preview.png" width="122" alt="Anteprima testo"></td>
</tr>
<tr>
<td width="62%"><strong>Estrai da un archivio</strong><br>La Biblioteca elenca i file del pacchetto. Per estrarli usa Strumenti → File. Scegli una voce ZIP o EPUB fino a 8 KiB, senza compressione o con Deflate. Indica un percorso libero per il file da estrarre. Gli archivi cifrati e ZIP64 non sono supportati.</td>
<td align="center"><img src="docs/screens/archive.png" width="138" alt="Contenuto di un archivio ZIP"></td>
</tr>
<tr>
<td width="62%"><strong>Rinomina, sposta e copia</strong><br>Modifica il percorso di destinazione per rinominare o spostare un file. Con <code>Copia</code> crei un secondo file lasciando intatto l’originale. Scegli un nome libero per evitare conflitti con i file esistenti.</td>
<td align="center"><img src="docs/screens/rename.png" width="122" alt="Rinomina"> <img src="docs/screens/copy.png" width="122" alt="Copia"></td>
</tr>
<tr>
<td width="62%"><strong>Contapassi</strong><br>Scegli un obiettivo fra 1.000 e 20.000 passi. Puoi fermare e riavviare il conteggio senza perdere il totale. In <code>Avanzate</code> trovi il comando per azzerarlo.</td>
<td align="center"><img src="docs/screens/steps.png" width="138" alt="Contapassi"></td>
</tr>
<tr>
<td width="62%"><strong>Risveglio con il movimento</strong><br>Puoi attivare il risveglio con un movimento indipendentemente dal conteggio dei passi. La voce dedicata alle cadute apre le impostazioni. Per impostare i destinatari apri Impostazioni → Avvisi e SOS → Emergenza.</td>
<td align="center"><img src="docs/screens/motion.png" width="138" alt="Risveglio e cadute"></td>
</tr>
<tr>
<td width="62%"><strong>Accesso SSH-2</strong><br>Per collegarti al tuo server inserisci host, porta, utente e password. Confronta l’impronta SHA256 della chiave host ECDSA o RSA con una fonte indipendente e fidata. Il client verifica l’impronta prima di inviare la password e non la memorizza.</td>
<td align="center"><img src="docs/screens/ssh.png" width="122" alt="Connessione SSH"> <img src="docs/screens/ssh-fingerprint.png" width="122" alt="Impronta host"></td>
</tr>
<tr>
<td width="62%"><strong>Terminale a righe</strong><br>Invia una riga per volta, leggi le risposte e usa <code>Interrompi</code> per inviare Ctrl+C. <code>Chiudi</code>, il blocco, una chiamata o una sveglia possono terminare la sessione. Il client usa l’autenticazione con password e non offre SFTP o un terminale grafico.</td>
<td align="center"><img src="docs/screens/ssh-terminal.png" width="138" alt="Terminale"></td>
</tr>
</table>

</details>

<details>
<summary><strong>08 · Giochi e classifiche</strong></summary>

<table>
<tr>
<td width="62%"><strong>Sala giochi</strong><br>Apri Giochi e scegli un titolo. Durante la partita <code>B</code> attiva o disattiva la musica e <code>M</code> gli effetti sonori. La barra spaziatrice mette in pausa e riprende la partita.</td>
<td align="center"><img src="docs/screens/games.png" width="138" alt="Giochi"></td>
</tr>
<tr>
<td width="62%"><strong>Trail</strong><br>Usa <code>W A S D</code> per cambiare direzione e raccogliere i segnali. Ogni raccolta allunga la scia e lascia meno spazio per la prossima curva. Evita bordi e incroci con la tua traccia.</td>
<td align="center"><img src="docs/screens/trail.png" width="138" alt="Trail"></td>
</tr>
<tr>
<td width="62%"><strong>Rebound</strong><br>Lancia la palla con <code>W</code> o Invio. Sposta la barra con <code>A</code> e <code>D</code> per rimandarla verso i bersagli. Tieni d’occhio le vite rimaste e usa <code>S</code> per una pausa.</td>
<td align="center"><img src="docs/screens/rebound.png" width="138" alt="Rebound"></td>
</tr>
<tr>
<td width="62%"><strong>Stack</strong><br>Sposta il pezzo con <code>A D</code>, ruotalo con <code>P L</code> e usa <code>S</code> per scendere di una casella o <code>W</code> per la caduta immediata. Con <code>O</code> o <code>H</code> metti un pezzo in riserva. Completa righe intere per liberare spazio.</td>
<td align="center"><img src="docs/screens/stack.png" width="138" alt="Stack"></td>
</tr>
<tr>
<td width="62%"><strong>Pausa e uscita</strong><br>Il tasto touch sinistro sospende il gioco e chiede conferma prima di uscire. Premi un tasto per continuare. Confermando l’uscita perdi la partita in corso.</td>
<td align="center"><img src="docs/screens/pause.png" width="138" alt="Pausa"></td>
</tr>
<tr>
<td width="62%"><strong>Record locali</strong><br>Ogni gioco conserva i dieci punteggi migliori. Se entri in classifica, firma il risultato con tre lettere o cifre prima di iniziare una nuova partita.</td>
<td align="center"><img src="docs/screens/trail-scores.png" width="122" alt="Classifica Trail"> <img src="docs/screens/stack-scores.png" width="122" alt="Classifica Stack"></td>
</tr>
</table>

</details>

<details>
<summary><strong>09 · Impostazioni, ora, tasti, USB e schermo</strong></summary>

<table>
<tr>
<td width="62%"><strong>Cerca un’impostazione</strong><br>Premi <code>S</code> dalla Home e tocca <code>Cerca</code>. Scrivi una parola come “ora”, “font” o “PIN” per saltare alla pagina corrispondente. Il pulsante <code>?</code> apre l’aiuto della schermata quando disponibile.</td>
<td align="center"><img src="docs/screens/settings.png" width="122" alt="Impostazioni"> <img src="docs/screens/settings-search.png" width="122" alt="Cerca impostazione"></td>
</tr>
<tr>
<td width="62%"><strong>Lingua</strong><br>Scegli italiano, inglese o spagnolo. La scelta si applica subito e resta salvata. Anche la ricerca delle impostazioni riconosce le etichette nella lingua scelta.</td>
<td align="center"><img src="docs/screens/language.png" width="122" alt="Lingue"> <img src="docs/screens/spanish.png" width="122" alt="Spagnolo"></td>
</tr>
<tr>
<td width="62%"><strong>Nome del dispositivo e scorciatoie</strong><br>In <code>Dispositivo e tasti</code> scegli un nome fino a 16 caratteri. LXMF, RRC, Chat BT ed ESP-NOW lo usano dove manca un nome personalizzato. Puoi nascondere le lettere delle scorciatoie sulle icone.</td>
<td align="center"><img src="docs/screens/device.png" width="122" alt="Dispositivo e tasti"> <img src="docs/screens/device-name.png" width="122" alt="Nome dispositivo"></td>
</tr>
<tr>
<td width="62%"><strong>Fuso orario e GNSS</strong><br>Seleziona il fuso locale per calendario e sveglie. Puoi attivare il ricevitore GNSS per correggere l’orologio via satellite. Dopo una perdita completa di alimentazione controlla l’ora prima di impostare una sveglia.</td>
<td align="center"><img src="docs/screens/clock.png" width="122" alt="Data e ora"> <img src="docs/screens/time-zone.png" width="122" alt="Fuso orario"></td>
</tr>
<tr>
<td width="62%"><strong>Impostazione manuale</strong><br>Senza rete o ricezione satellitare usa il tastierino per inserire anno, mese, giorno, ora e minuti nel formato locale a 24 ore. Se attivi, GNSS e NTP potranno correggere il valore.</td>
<td align="center"><img src="docs/screens/clock-entry.png" width="138" alt="Imposta orologio"></td>
</tr>
<tr>
<td width="62%"><strong>Ora di rete</strong><br>Attiva NTP automatico, controlla lo stato e scegli un server per nome o IPv4. Puoi ripristinare <code>pool.ntp.org</code>. Il servizio usa una connessione IP attiva senza avviare LTE solo per l’ora. NTP qui non è autenticato.</td>
<td align="center"><img src="docs/screens/ntp.png" width="122" alt="Ora di rete"> <img src="docs/screens/ntp-server.png" width="122" alt="Server NTP"></td>
</tr>
<tr>
<td width="62%"><strong>Feedback e ripristino dei tasti</strong><br>Imposta separatamente vibrazione e suono per la digitazione e i comandi. I profili delle notifiche restano indipendenti. <code>Ripristina predefiniti</code> riporta le scorciatoie dei tasti alle azioni iniziali.</td>
<td align="center"><img src="docs/screens/keys.png" width="122" alt="Tasti e feedback"> <img src="docs/screens/keys-reset.png" width="122" alt="Ripristina tasti"></td>
</tr>
<tr>
<td width="62%"><strong>Tasto laterale BOOT</strong><br>A dispositivo sbloccato assegna al tocco singolo il blocco, il ritorno alla Home o nessuna azione. Da bloccato richiama il PIN. Cinque pressioni rapide conservano l’accesso al pannello di emergenza con qualsiasi assegnazione.</td>
<td align="center"><img src="docs/screens/side-key.png" width="122" alt="Tasto laterale"> <img src="docs/screens/keys-help.png" width="122" alt="Aiuto BOOT"></td>
</tr>
<tr>
<td width="62%"><strong>Tre tasti touch</strong><br>Personalizza cuore, cerchio e invio. Puoi assegnare Indietro, Home, azione principale, pagina su o giù, LXMF, nodo, sincronizzazione, blocco e nota vocale. Seleziona <code>Nessuna</code> per disattivare un tasto.</td>
<td align="center"><img src="docs/screens/left-key.png" width="92" alt="Tasto sinistro"> <img src="docs/screens/center-key-lxmf.png" width="92" alt="Centro e messaggi"> <img src="docs/screens/right-key-voice.png" width="92" alt="Destra e nota vocale"></td>
</tr>
<tr>
<td width="62%"><strong>Accensione e reset</strong><br>Il pulsante di accensione agisce sul circuito di alimentazione. <code>RST</code> riavvia l’hardware e non è programmabile. Tenere premuto BOOT durante il reset attiva la modalità di caricamento del firmware.</td>
<td align="center"><img src="docs/screens/keys-reset-help.png" width="138" alt="Aiuto RST"></td>
</tr>
<tr>
<td width="62%"><strong>Autorizza la configurazione USB</strong><br>Collega un computer fidato, sblocca il MAX e scegli <code>Seriale</code>. Seleziona la porta nel browser. Sul MAX apri Dispositivo e tasti → Configurazione USB. Tocca <code>Avvia</code> e conferma. La finestra di ricezione dura due minuti e accetta una sola configurazione.</td>
<td align="center"><img src="docs/screens/usb-it-settings.png" width="122" alt="Configurazione USB"> <img src="docs/screens/usb-consent.png" width="122" alt="Autorizza sessione"></td>
</tr>
<tr>
<td width="62%"><strong>Controlla e applica</strong><br>Verifica sul T-Deck MAX i valori ricevuti. Le password e le frasi segrete sono oscurate. Tocca <code>Applica</code> o annulla. Il blocco o l’uscita chiudono la sessione. Controlla poi lo stato della rete e le impostazioni salvate.</td>
<td align="center"><img src="docs/screens/usb-review.png" width="138" alt="Verifica configurazione"></td>
</tr>
<tr>
<td width="62%"><strong>Illuminazione e pulizia del pannello</strong><br>Regola la luce frontale e quella della tastiera separatamente. Se restano tracce di una schermata, scegli <code>Pulisci schermo</code> per forzare un aggiornamento completo del pannello.</td>
<td align="center"><img src="docs/screens/display.png" width="122" alt="Schermo e font"> <img src="docs/screens/refresh.png" width="122" alt="Pulizia e-paper"></td>
</tr>
<tr>
<td width="62%"><strong>Caratteri e leggibilità</strong><br>Confronta Open Sans, Atkinson, DejaVu Mono e ProgCleanCo nell’anteprima. Scegli testo compatto, standard o grande. La barra di stato conserva la propria dimensione e i pulsanti adattano il testo allo spazio disponibile.</td>
<td align="center"><img src="docs/screens/fonts.png" width="122" alt="Famiglie di caratteri"> <img src="docs/screens/font-size.png" width="122" alt="Dimensione testo"></td>
</tr>
<tr>
<td width="62%"><strong>Sfondi integrati</strong><br>Scegli il rifugio, la parabola o il Cyberdeck. Puoi tornare alla schermata di blocco per vedere come si dispongono immagine, ora e data.</td>
<td align="center"><img src="docs/screens/wallpapers.png" width="92" alt="Sfondi"> <img src="docs/screens/wallpaper-dish.png" width="92" alt="Sfondo parabola"> <img src="docs/screens/wallpaper-cyberdeck.png" width="92" alt="Sfondo cyberdeck"></td>
</tr>
<tr>
<td width="62%"><strong>Sfondo personale</strong><br>Prepara un BMP monocromatico a 1 bit da 240 × 320 pixel con <code>scripts/lockscreen-wallpaper.py</code>. Copialo in <code>/jacce/lockscreen.bmp</code> sulla microSD e scegli <code>Importa da SD</code>. Chiunque può vedere l’immagine senza inserire il codice.</td>
<td align="center"><img src="docs/screens/wallpaper-import.png" width="138" alt="Importa sfondo"></td>
</tr>
<tr>
<td width="62%"><strong>Informazioni</strong><br>Apri <code>Info</code> per verificare la versione di jacceOS e controllare batteria e memoria in uso. Qui trovi anche il riferimento al progetto di origine.</td>
<td align="center"><img src="docs/screens/about.png" width="138" alt="Informazioni"></td>
</tr>
<tr>
<td width="62%"><strong>Riavvio e spegnimento</strong><br>Dal menu Energia scegli se riavviare o spegnere. Per lo spegnimento completo scollega l’alimentazione USB. Il pannello conserva l’ultima immagine anche senza alimentazione. Per riaccendere tieni premuto il tasto di accensione.</td>
<td align="center"><img src="docs/screens/power.png" width="122" alt="Alimentazione"> <img src="docs/screens/off.png" width="122" alt="Spegnimento"></td>
</tr>
<tr>
<td width="62%"><strong>Riposo</strong><br>In riposo il display smette di aggiornare l’orologio e le luci si spengono. Tocca il pannello o usa il risveglio con movimento se attivo. Il dispositivo torna alla schermata di blocco. Le radio e i servizi attivi possono continuare a consumare energia.</td>
<td align="center"><img src="docs/screens/sleep.png" width="138" alt="Riposo"></td>
</tr>
</table>

</details>

<details>
<summary><strong>10 · Wi-Fi, rete mobile e SIM</strong></summary>

<table>
<tr>
<td width="62%"><strong>Connessioni</strong><br>Controlla da un’unica pagina LoRa, Wi-Fi, Bluetooth, modem e SIM. Su un dispositivo appena configurato Wi-Fi, modem e dati mobili partono disattivati. Accendi solo i collegamenti che ti servono.</td>
<td align="center"><img src="docs/screens/connections.png" width="138" alt="Connessioni"></td>
</tr>
<tr>
<td width="62%"><strong>Reti Wi-Fi salvate</strong><br>jacceOS prova fino a otto reti salvate nell’ordine indicato. L’ultima aggiunta ha la precedenza. Tocca una rete per cambiare le impostazioni IP o dimenticarla. Le password Wi-Fi sono conservate in chiaro nella memoria del dispositivo.</td>
<td align="center"><img src="docs/screens/wifi.png" width="122" alt="Wi-Fi"> <img src="docs/screens/wifi-saved.png" width="122" alt="Reti salvate"></td>
</tr>
<tr>
<td width="62%"><strong>Scansione e reti nascoste</strong><br>Scegli <code>Aggiungi rete</code> e avvia la scansione. Se la rete è nascosta, apri <code>Altra rete</code> e digita il nome esatto e la password. Lascia vuota la password soltanto per una rete aperta.</td>
<td align="center"><img src="docs/screens/wifi-scan.png" width="122" alt="Ricerca reti"> <img src="docs/screens/wifi-hidden.png" width="122" alt="Aggiungi rete nascosta"></td>
</tr>
<tr>
<td width="62%"><strong>DHCP e IPv4 statica</strong><br>Con DHCP la rete assegna indirizzo e DNS. Per una configurazione manuale inserisci un indirizzo libero, maschera, gateway, DNS primario e un eventuale DNS secondario. Ogni rete conserva la propria configurazione.</td>
<td align="center"><img src="docs/screens/wifi-ip.png" width="122" alt="DHCP o IPv4 statica"> <img src="docs/screens/wifi-static.png" width="122" alt="Configurazione IPv4"></td>
</tr>
<tr>
<td width="62%"><strong>Modem e registrazione</strong><br>Controlla operatore e stato del modem. Spegnere il modem interrompe chiamate ordinarie, SMS e dati cellulari. Se ti servono chiamate e SMS senza dati scegli <code>LTE voce</code>.</td>
<td align="center"><img src="docs/screens/mobile.png" width="122" alt="Rete mobile"> <img src="docs/screens/modem-off.png" width="122" alt="Spegni modem"></td>
</tr>
<tr>
<td width="62%"><strong>Dati mobili su richiesta</strong><br>Seleziona <code>LTE dati</code> o <code>LTE v+d</code>. In <code>Connessioni → Rete mobile → Dati mobili</code> scegli <code>Su richiesta</code>. Se la priorità di rete lo permette, le app, la sincronizzazione e i messaggi in coda da 15 secondi possono avviare i dati LTE. <code>Sync periodico</code> è disattivato per impostazione iniziale. Puoi scegliere 15 o 30 minuti, 1 o 2 ore.</td>
<td align="center"><img src="docs/screens/mobile-data.png" width="138" alt="Modalità dati mobili"></td>
</tr>
<tr>
<td width="62%"><strong>Stato SIM, PIN e PUK</strong><br>Aggiorna i dati della SIM per verificare rete, gestore e tentativi rimasti, quando disponibili. Se richiesto inserisci il PIN della SIM. Per sbloccarla usa il PUK dell’operatore e conferma un nuovo PIN. Tentativi errati possono bloccare la scheda definitivamente.</td>
<td align="center"><img src="docs/screens/sim.png" width="92" alt="SIM"> <img src="docs/screens/sim-pin.png" width="92" alt="PIN SIM"> <img src="docs/screens/sim-puk.png" width="92" alt="Sblocco SIM con PUK"></td>
</tr>
<tr>
<td width="62%"><strong>Diagnostica modem</strong><br>Apri <code>Connessioni → Rete mobile → Avanzate → Diagnostica modem</code>. Controlla operatore, tecnologia radio, stato IMS e collegamento dati. Usa il tasto di aggiornamento per rileggere i valori e <code>Vai alla sezione</code> per raggiungere i dettagli. La schermata usa dati simulati.</td>
<td align="center"><img src="docs/screens/modem-it.png" width="138" alt="Diagnostica modem simulata"></td>
</tr>
<tr>
<td width="62%"><strong>Servizi USSD</strong><br>Inserisci un codice fornito dall’operatore per consultarne i servizi. Leggi la risposta o annulla la richiesta dalla pagina SIM. La disponibilità dipende da rete e modem. Le applicazioni SIM Toolkit non sono supportate.</td>
<td align="center"><img src="docs/screens/ussd.png" width="122" alt="USSD"> <img src="docs/screens/ussd-reply.png" width="122" alt="Risposta USSD"></td>
</tr>
<tr>
<td width="62%"><strong>Consumo dati</strong><br>Controlla i byte PPP ricevuti e trasmessi su LTE. Il totale, il mese corrente e il contatore parziale sono separati. <code>Azzera contatore</code> agisce solo sul parziale. Il mese richiede una data valida. Il conteggio esclude Wi-Fi, voce e SMS e può differire dalla fatturazione.</td>
<td align="center"><img src="docs/screens/data-totals.png" width="122" alt="Traffico ricevuto e trasmesso"> <img src="docs/screens/data-reset.png" width="122" alt="Azzera contatore"></td>
</tr>
</table>

</details>

<details>
<summary><strong>11 · LoRa e impostazioni Reticulum</strong></summary>

<table>
<tr>
<td width="62%"><strong>Radio e profilo LoRa</strong><br>Puoi tenere attiva la ricezione e disattivare la trasmissione separatamente. Controlla regione, frequenza, larghezza di banda, fattore di espansione e codifica. I nodi devono usare parametri compatibili. Questa pagina mostra il profilo impostato nel firmware.</td>
<td align="center"><img src="docs/screens/lora.png" width="122" alt="Impostazioni LoRa"> <img src="docs/screens/lora-profile.png" width="122" alt="Profilo radio"></td>
</tr>
<tr>
<td width="62%"><strong>Antenna e potenza</strong><br>Se usi il connettore SMA, collega un’antenna adatta alla banda prima di selezionarla. Verifica antenna, potenza irradiata e tempo di trasmissione consentiti nella tua zona prima di abilitare l’invio. I valori mostrati sono esempi del simulatore.</td>
<td align="center"><img src="docs/screens/lora-power.png" width="122" alt="Potenza di trasmissione"> <img src="docs/screens/lora-antenna.png" width="122" alt="Antenna interna o SMA"></td>
</tr>
<tr>
<td width="62%"><strong>Identità e annunci</strong><br>Controlla nome e indirizzo LXMF. Per rendere il nodo individuabile puoi annunciarlo ogni 30 minuti, una, due o sei ore. Disattivando la periodicità puoi ancora inviare un annuncio manuale dal nodo LXMF.</td>
<td align="center"><img src="docs/screens/reticulum.png" width="122" alt="Reticulum"> <img src="docs/screens/announce.png" width="122" alt="Frequenza annunci"></td>
</tr>
<tr>
<td width="62%"><strong>Nodo di trasporto TCP</strong><br>Apri Connessioni → Reticulum → Reticulum su IP e inserisci host e porta del nodo indicato dal gestore. Questo collegamento trasporta traffico Reticulum. Per entrare in una stanza devi anche scegliere un hub RRC. Per rimuovere il nodo TCP lascia vuoto l’host.</td>
<td align="center"><img src="docs/screens/reticulum-ip.png" width="122" alt="Reticulum su IP"> <img src="docs/screens/tcp-node.png" width="122" alt="Nodo TCP"></td>
</tr>
<tr>
<td width="62%"><strong>Priorità della connessione</strong><br>Dai la precedenza a Wi-Fi o LTE lasciando l’altro collegamento come alternativa, oppure limita il traffico a uno dei due. Reticulum usa un solo collegamento IP per volta.</td>
<td align="center"><img src="docs/screens/uplink.png" width="138" alt="Priorità connessione"></td>
</tr>
<tr>
<td width="62%"><strong>Nodo di propagazione</strong><br>Con la selezione automatica il dispositivo cerca un nodo che conservi i messaggi LXMF quando sei irraggiungibile. Controlla quale nodo ha trovato e scegli <code>Sync ora</code> per recuperare i messaggi senza attendere la sincronizzazione periodica.</td>
<td align="center"><img src="docs/screens/propagation.png" width="138" alt="Nodo di propagazione"></td>
</tr>
<tr>
<td width="62%"><strong>Codici di accesso IFAC</strong><br>In Avanzate imposta separatamente il nome di rete e la frase segreta per LoRa e TCP. I valori devono coincidere con quelli degli altri nodi sulla stessa interfaccia. Lascia entrambi i campi vuoti per disabilitare IFAC su quell’interfaccia.</td>
<td align="center"><img src="docs/screens/ifac-lora.png" width="122" alt="Codice di accesso LoRa"> <img src="docs/screens/ifac-tcp.png" width="122" alt="Codice di accesso TCP"></td>
</tr>
<tr>
<td width="62%"><strong>Stamp e chiavi ratchet</strong><br>Richiedere gli stamp scarta annunci e richieste di percorso privi di uno stamp valido. Con i ratchet obbligatori, attivi di default, i messaggi destinati a te devono usare la chiave ratchet salvo quelli su link. Alcuni nodi potrebbero risultare incompatibili.</td>
<td align="center"><img src="docs/screens/reticulum-advanced.png" width="122" alt="Opzioni di sicurezza"> <img src="docs/screens/ratchet-help.png" width="122" alt="Aiuto ratchet"></td>
</tr>
</table>

</details>

<details>
<summary><strong>12 · Notifiche, suonerie e vibrazioni</strong></summary>

<table>
<tr>
<td width="62%"><strong>Avvisi e SOS</strong><br>Apri Notifiche per regolare chiamate, messaggi, stanze e avvisi del dispositivo. Dal pannello puoi anche disattivare l’audio e scegliere se mostrare i banner dei messaggi. Il muto lascia attive le vibrazioni configurate se <code>Gestione energia → Suono e vibrazione → Vibrazione</code> è attiva.</td>
<td align="center"><img src="docs/screens/alerts.png" width="122" alt="Avvisi e SOS"> <img src="docs/screens/notifications.png" width="122" alt="Notifiche"></td>
</tr>
<tr>
<td width="62%"><strong>Anteprime</strong><br>In Home e blocco schermo scegli se nascondere i messaggi, mostrare il conteggio o includere il testo. Anche a riposo il pannello e-paper può conservare l’ultima immagine.</td>
<td align="center"><img src="docs/screens/lock-settings.png" width="122" alt="Notifiche"> <img src="docs/screens/lock-options.png" width="122" alt="Anteprime"></td>
</tr>
<tr>
<td width="62%"><strong>Profilo per evento</strong><br>Apri un evento e scegli silenzio, solo suono, sola vibrazione o entrambi. Con <code>Prova</code> ascolti e senti l’effetto della configurazione prima di usarla.</td>
<td align="center"><img src="docs/screens/message-alerts.png" width="122" alt="Avvisi chiamate e messaggi"> <img src="docs/screens/alert-mode.png" width="122" alt="Modalità avviso"></td>
</tr>
<tr>
<td width="62%"><strong>SMS, LXMF e Chat BT</strong><br>Assegna avvisi diversi ai messaggi cellulari, ai messaggi privati sulla mesh e alla chat Bluetooth. Puoi riconoscere il canale dal suono o dal ritmo anche con il display bloccato.</td>
<td align="center"><img src="docs/screens/alert-sms.png" width="92" alt="Avviso SMS"> <img src="docs/screens/alert-lxmf.png" width="92" alt="Avviso LXMF"> <img src="docs/screens/alert-bluetooth.png" width="92" alt="Avviso chat BT"></td>
</tr>
<tr>
<td width="62%"><strong>Profili per stanza RRC</strong><br>Imposta un profilo comune e personalizza le stanze dopo l’ingresso. jacceOS distingue fino a 12 eccezioni per indirizzo dell’hub e nome della stanza. Ripristina il profilo comune per rimuovere un’eccezione.</td>
<td align="center"><img src="docs/screens/room-alerts.png" width="122" alt="Avvisi canali"> <img src="docs/screens/alert-rrc.png" width="122" alt="Avviso RRC"></td>
</tr>
<tr>
<td width="62%"><strong>Chiamata in arrivo o persa</strong><br>Configura separatamente la suoneria di una chiamata e l’avviso quando non rispondi. Durante lo squillo puoi premere un tasto fisico per silenziare l’avviso senza accettare la chiamata.</td>
<td align="center"><img src="docs/screens/alert-call.png" width="122" alt="Avviso chiamata in arrivo"> <img src="docs/screens/alert-missed.png" width="122" alt="Avviso chiamata persa"></td>
</tr>
<tr>
<td width="62%"><strong>Batteria e alimentazione</strong><br>In Avvisi dispositivo assegna segnali diversi alla batteria scarica e all’inizio della ricarica. Puoi lasciare silenzioso uno dei due e associare all’altro una vibrazione o una melodia.</td>
<td align="center"><img src="docs/screens/device-alerts.png" width="122" alt="Avvisi dispositivo"> <img src="docs/screens/alert-battery.png" width="122" alt="Avviso batteria scarica"></td>
</tr>
<tr>
<td width="62%"><strong>Allerte, cadute e invii falliti</strong><br>Personalizza gli avvisi per allerta pubblica, possibile caduta o invio fallito. Il profilo regola come vieni avvisato. Il rilevamento delle cadute e i destinatari si impostano nella pagina Emergenza.</td>
<td align="center"><img src="docs/screens/alert-public.png" width="92" alt="Allerta pubblica"> <img src="docs/screens/alert-fall.png" width="92" alt="Avviso caduta"> <img src="docs/screens/alert-failed.png" width="92" alt="Avviso invio fallito"></td>
</tr>
<tr>
<td width="62%"><strong>Messaggi di allerta pubblica</strong><br>Se il modem riceve un’allerta pubblica compatibile, jacceOS ne mostra testo e identificativo anche a schermo bloccato. Una chiamata ha la precedenza. Segna il messaggio come letto per chiuderlo. La ricezione non è garantita.</td>
<td align="center"><img src="docs/screens/cell-broadcast.png" width="138" alt="Simulazione di un avviso Cell Broadcast"></td>
</tr>
<tr>
<td width="62%"><strong>Suonerie integrate</strong><br>Scegli tra undici melodie. I nomi richiamano gli eventi predefiniti, ma puoi assegnare qualsiasi melodia a ciascun profilo.</td>
<td align="center"><img src="docs/screens/ringtones.png" width="92" alt="Suonerie messaggi"> <img src="docs/screens/ringtones-calls.png" width="92" alt="Suonerie chiamate"> <img src="docs/screens/ringtones-device.png" width="92" alt="Suonerie dispositivo"></td>
</tr>
<tr>
<td width="62%"><strong>Suonerie WAV sulla microSD</strong><br>Copia i file in <code>/jacce/ringtones/</code> e scegli <code>WAV da microSD</code> nel profilo. Usa PCM a 16 bit little-endian, mono o stereo, a 8 o 16 kHz. L’avviso usa fino a otto secondi. Se il file manca o non è valido, torna alla melodia interna.</td>
<td align="center"><img src="docs/screens/call-alerts.png" width="122" alt="Avvisi chiamate"> <img src="docs/screens/alert-charging.png" width="122" alt="Avviso ricarica"></td>
</tr>
<tr>
<td width="62%"><strong>Componi una melodia</strong><br>Scegli il tempo in BPM, poi usa <code>1–7</code> per le note, <code>0</code> per una pausa, <code>8/9</code> per la durata, <code>*</code> per l’ottava, <code>#</code> per il diesis e <code>.</code> per il punto. Puoi annullare l’ultimo passo, ascoltare e salvare fino a 24 eventi in otto secondi.</td>
<td align="center"><img src="docs/screens/melody.png" width="122" alt="Componi melodia"> <img src="docs/screens/melody-help.png" width="122" alt="Aiuto compositore"></td>
</tr>
<tr>
<td width="62%"><strong>Schemi di vibrazione</strong><br>Abbina uno degli undici schemi al suono scelto oppure usalo da solo. Il ritmo si può cambiare senza modificare la suoneria.</td>
<td align="center"><img src="docs/screens/vibrations.png" width="92" alt="Vibrazioni messaggi"> <img src="docs/screens/vibrations-calls.png" width="92" alt="Vibrazioni chiamate"> <img src="docs/screens/vibrations-device.png" width="92" alt="Vibrazioni dispositivo"></td>
</tr>
<tr>
<td width="62%"><strong>Componi una vibrazione</strong><br>Alterna impulsi e pause tra 60 e 1.500 millisecondi ciascuno. Ad esempio, <code>250,100,250</code> produce due impulsi brevi. Prova e salva fino a 24 intervalli per una durata complessiva fino a otto secondi.</td>
<td align="center"><img src="docs/screens/vibration.png" width="138" alt="Componi vibrazione"></td>
</tr>
</table>

</details>

<details>
<summary><strong>13 · Blocco, privacy ed emergenze</strong></summary>

<table>
<tr>
<td width="62%"><strong>Blocco automatico</strong><br>In Sicurezza e privacy → Blocco schermo imposta l’attesa a 30 secondi, un minuto o cinque minuti. Per chiudere subito la sessione usa <code>Blocca ora</code> o il tasto BOOT con l’assegnazione predefinita.</td>
<td align="center"><img src="docs/screens/security.png" width="122" alt="Sicurezza e privacy"> <img src="docs/screens/lock-timeout.png" width="122" alt="Intervallo di blocco"></td>
</tr>
<tr>
<td width="62%"><strong>Cambia codice</strong><br>Inserisci il codice attuale, scegli il nuovo e ripetilo per conferma. Il codice del dispositivo è indipendente dal PIN della SIM.</td>
<td align="center"><img src="docs/screens/screen-lock.png" width="122" alt="Blocco schermo"> <img src="docs/screens/change-code.png" width="122" alt="Cambia codice"></td>
</tr>
<tr>
<td width="62%"><strong>Protezione dei dati</strong><br>Il blocco limita l’accesso all’interfaccia. jacceOS cifra con AES-GCM le nuove voci del registro telefonico sulla microSD. La flash, gli altri file e gli accessi fisici tramite USB o JTAG restano fuori da questa protezione.</td>
<td align="center"><img src="docs/screens/lock-now.png" width="122" alt="Blocca ora"> <img src="docs/screens/screen-lock-help.png" width="122" alt="Limiti del blocco"></td>
</tr>
<tr>
<td width="62%"><strong>Silenzio radio</strong><br>Blocca le nuove trasmissioni LoRa, spegne il Wi-Fi e richiede lo spegnimento del modem. Una trasmissione LoRa in corso può terminare. Una chiamata di emergenza confermata può riattivare temporaneamente il modem.</td>
<td align="center"><img src="docs/screens/privacy.png" width="122" alt="Silenzio radio e microfono"> <img src="docs/screens/privacy-help.png" width="122" alt="Aiuto silenzio radio"></td>
</tr>
<tr>
<td width="62%"><strong>Microfono delle note vocali</strong><br>Disabilita la registrazione di nuove note. Il microfono resta fisicamente collegato. Il modem gestisce separatamente il microfono delle chiamate.</td>
<td align="center"><img src="docs/screens/microphone-help.png" width="138" alt="Aiuto microfono"></td>
</tr>
<tr>
<td width="62%"><strong>Limiti delle funzioni SOS</strong><br><strong>Tieni a disposizione un telefono funzionante. Non fare chiamate di prova al 112.</strong> Le funzioni di emergenza non sono state validate da un capo all’altro su hardware reale. Rete, alimentazione, copertura e stato del modem possono impedire una chiamata o la consegna di un avviso.</td>
<td align="center"><img src="docs/screens/emergency.png" width="122" alt="Impostazioni emergenza"> <img src="docs/screens/emergency-help.png" width="122" alt="Aiuto emergenza"></td>
</tr>
<tr>
<td width="62%"><strong>Contatto di emergenza</strong><br>Seleziona un numero dalla rubrica o inserisci da 6 a 15 cifre con un eventuale <code>+</code> iniziale. Il contatto serve per il cursore SOS e, se scegli l’opzione, per gli SMS di caduta. Il numero resta nascosto sullo schermo bloccato.</td>
<td align="center"><img src="docs/screens/emergency-contact.png" width="122" alt="Scegli contatto di emergenza"> <img src="docs/screens/emergency-number.png" width="122" alt="Numero di emergenza"></td>
</tr>
<tr>
<td width="62%"><strong>Destinatario LXMF</strong><br>Scegli un contatto della mesh o digita le 32 cifre esadecimali della destinazione. Il destinatario LXMF può essere diverso dal contatto telefonico. Verifica gli indirizzi prima di abilitare l’avviso.</td>
<td align="center"><img src="docs/screens/emergency-peer.png" width="122" alt="Scegli contatto LXMF"> <img src="docs/screens/emergency-destination.png" width="122" alt="Destinatario LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>Pannello di emergenza</strong><br>Premi rapidamente BOOT cinque volte, anche a schermo bloccato. L’apertura da sola non avvia chiamate. Tre cursori separati permettono di chiamare il contatto SOS, richiedere il 112 o spegnere il dispositivo. Ogni azione richiede uno scorrimento completo.</td>
<td align="center"><img src="docs/screens/sos.png" width="138" alt="Cursori di emergenza"></td>
</tr>
<tr>
<td width="62%"><strong>Chiamata di emergenza</strong><br>La schermata di conferma ricorda di usare il 112 solo in una vera emergenza. La chiamata usa il modem cellulare, con comandi per microfono, volume e chiusura. Le immagini mostrano una simulazione. Se il dispositivo non risponde, usa subito un altro telefono.</td>
<td align="center"><img src="docs/screens/sos-confirm.png" width="122" alt="Conferma chiamata di emergenza"> <img src="docs/screens/emergency-call.png" width="122" alt="Chiamata di emergenza"></td>
</tr>
<tr>
<td width="62%"><strong>Rilevamento delle cadute</strong><br>Configura almeno un destinatario e scegli SMS, LXMF o entrambi. Il sensore cerca una sequenza di accelerazione ridotta, impatto e immobilità. Può ignorare una caduta o attivarsi se lasci cadere il dispositivo. Non è un dispositivo medico.</td>
<td align="center"><img src="docs/screens/fall-alerts.png" width="138" alt="Impostazioni caduta"></td>
</tr>
<tr>
<td width="62%"><strong>Annulla un falso allarme</strong><br>Hai dieci secondi per annullare con il cursore. Poi jacceOS tenta di avvisare i destinatari scelti rispettando il silenzio radio. L’ultima posizione GPS con orario UTC può essere datata o mancare. <strong>Il rilevamento non chiama mai automaticamente il 112.</strong></td>
<td align="center"><img src="docs/screens/fall-countdown.png" width="138" alt="Annulla allarme caduta"></td>
</tr>
</table>

</details>

## Da Pescara all’Appennino

[Metro Olografix](https://olografix.org/) è un’associazione di cultura hacker fondata a Pescara nel 1994. All’epoca, per scambiarsi messaggi si poteva chiamare con un modem una BBS gestita da persone della propria città. Oggi, per contribuire a una rete locale, si può mettere un nodo radio sul tetto e collegare due versanti di una valle.

Da questa esperienza nasce [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/), un progetto per mantenere le comunità in contatto anche dove manca la copertura o si interrompono i collegamenti ordinari. Le sperimentazioni con LoRa a 868 MHz interessano Pescara, Chieti, la costa adriatica e l’entroterra aquilano. Accanto alla rete Meshtastic, l’associazione sperimenta [Reticulum](https://reticulum.network/). Sono reti distinte, con protocolli diversi anche quando condividono la stessa tecnologia radio.

È su questa rete Reticulum che Michelangelo ha sviluppato [Bothy](https://github.com/Metro-Olografix/bothy), da cui deriva jacce. La base tecnica viene da [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) e dalle implementazioni di Reticulum e [LXMF](https://github.com/markqvist/LXMF) di Mark Qvist. Con LoRa si può raggiungere un altro nodo compatibile senza un operatore telefonico, se esiste un percorso radio. Con Wi-Fi o LTE si può entrare nella stessa rete tramite un’interfaccia TCP. Le stanze di gruppo richiedono un servizio RRC raggiungibile, come [rrcd](https://github.com/Metro-Olografix/rrcd).

## Dal bothy allo jacce

Nelle Highlands scozzesi, un *bothy* è un riparo spartano, spesso un vecchio edificio rurale in pietra. Molti di questi rifugi, un tempo usati da pastori e lavoratori delle tenute, rimangono aperti gratuitamente a chi attraversa la montagna. Di solito mancano elettricità e acqua corrente. Chi passa trova un tetto e lascia il posto in ordine per il prossimo viandante. È l’immagine che ha dato il nome a Bothy.

Sui pascoli alti dell’Abruzzo aquilano, durante l’estate i pastori avevano bisogno di un posto dove raccogliere il gregge la notte, dormire e lavorare il latte. Lo **stazzo** poteva comprendere un recinto e una capanna, costruiti con la pietra disponibile sul posto. Lungo i percorsi della transumanza questi luoghi tornavano a vivere a ogni stagione di pascolo.

Il nome **jacce** riprende la voce locale *iaccë*, attestata a Scanno, in provincia dell’Aquila, con il significato di «stazzo». La parola è rimasta sulla carta geografica nei nomi *Iaccë dë lla Rjéië* e *Iaccë dë lla Sparvèra*. La grafia del progetto rende con la j il suono della i iniziale. Il nome può indicare l’intero luogo della sosta pastorale, recinto compreso. Il legame con il rifugio scozzese è l’idea di una sosta in montagna, dove si può contare sulle risorse del posto e sul lavoro di chi è passato prima.

**Per approfondire** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, voci 78 e 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

## Compilazione

Su Linux x86-64, anche in WSL, usa Python 3.12 con `venv` e `pip`, un compilatore C/C++, Git, Bash, curl e coreutils. Scegli cartelle di lavoro esterne alla repo. Il primo comando recupera il firmware Bosch, il secondo verifica i pacchetti, installa gli strumenti e compila per ESP32-S3.

```bash
bash scripts/fetch-bhi260ap.sh
python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

Trovi l’immagine completa in `../jacce-build/jacce-0.5b-14-T-Deck-MAX-full.bin` e l’applicazione in `../jacce-build/build/jacce.bin`. Puoi riutilizzare le dipendenze scegliendo una nuova cartella di compilazione vuota. Il [nucleo del protocollo](protocol/) comprende l’archivio Xtensa e i relativi sorgenti. Per ricostruirlo con la toolchain indicata nella [scheda di provenienza](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt) usa `bash scripts/fetch-core-sources.sh` e poi `bash protocol/build-xtensa-jacce.sh` con le dipendenze Cargo già in cache.

Per preparare la pagina USB completa con il firmware verificato e le librerie locali, esegui `python3 scripts/prepare-web.py ../jacce-web` scegliendo una cartella di destinazione nuova. Servi la cartella tramite HTTPS.

### Simulatore e test

Servono CMake, un compilatore C++17, zlib, Python, Pillow e NumPy. Per il configuratore usa Node.js 22. Il simulatore senza finestra esegue le stesse schermate del firmware con dati di esempio. Per la versione interattiva installa anche SDL2 e compila con `-DJACCE_HEADLESS_ONLY=OFF`.

```bash
python3 scripts/verify-release.py
python3 tests/test_max_target.py
node --test tests/usb_web/serial.test.cjs tests/usb_web/installer.test.mjs
python3 scripts/check-localizations.py
python3 scripts/check-pixel-icons.py
python3 scripts/check-packed-ink.py
cmake -S sim -B build/sim -DJACCE_HEADLESS_ONLY=ON -DJACCE_TEST_PACKED_INK=ON
cmake --build build/sim -j4
ctest --test-dir build/sim --output-on-failure
cmake -S tests/host -B build/host
cmake --build build/host -j4
ctest --test-dir build/host --output-on-failure
```

## Licenza e ringraziamenti

Il progetto jacce mantiene la [Reticulum License](LICENSE) di [Bothy](https://github.com/Metro-Olografix/bothy). Il testo integrale include il copyright di Ratspeak LLC, richiede di conservare gli avvisi ed esclude l’uso in sistemi progettati per arrecare deliberatamente danno alle persone e nella creazione di dataset per l’addestramento di modelli linguistici e di altri sistemi di intelligenza artificiale o apprendimento automatico. Consulta anche [NOTICE](NOTICE) e le [licenze dei componenti](THIRD_PARTY_NOTICES.md).

Grazie a [Michelangelo (@michelangelomo)](https://github.com/michelangelomo) per aver creato Bothy e averne condiviso il codice. Grazie alle persone di Metro Olografix e Abruzzo Off-Grid che ospitano i nodi, montano le antenne e verificano i collegamenti sul campo, a Mark Qvist per Reticulum e LXMF e a Ratspeak per il lavoro sui dispositivi portatili.
