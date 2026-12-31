[**Italiano**](README.md) · [English](README.en.md) · [Español](README.es.md) &nbsp; · &nbsp; [Guida illustrata](#guida-illustrata) · [Installazione e configurazione USB](#aggiornamento-da-usb) · [Scarica jacceOS](#scarica-jacceos) · [Compilazione](#compilazione)

![jacceOS 0.5d per T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5d.svg)

**jacceOS 0.5d** porta messaggi radio, telefonia e mappe su **T-Deck MAX**. Dove manca il segnale cellulare, puoi inviare messaggi privati LXMF su LoRa e [Reticulum](https://reticulum.network/) o entrare in una stanza RRC se la rete raggiunge l’hub. Con una SIM e copertura compatibili puoi telefonare, inviare SMS e usare i dati mobili.

[![Installa e configura jacce via USB](web/configure-it.svg)](https://shapeless-knt.github.io/jacce/#it)

[Novità della 0.5d](release/NOTES.md#italiano) · [Apri la guida in un’unica pagina](docs/guide.it.md) · [Firmware](release/) · [SHA-256](release/SHA256SUMS)

[Primi passi](#da-dove-cominciare) · [Impostazioni](#impostazioni-a-colpo-docchio) · [Rete cellulare](#rete-cellulare) · [Attività e RSS](#attività-e-lettore-rss) · [Backup](#backup-e-ripristino)

| Home | Chat RRC | Mappa GPS | Note vocali |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/it/home.png" width="172" alt="Home"> | <img src="docs/screens/it/ux-room.png" width="172" alt="Chat RRC"> | <img src="docs/screens/it/gps-map.png" width="172" alt="Mappa GPS"> | <img src="docs/screens/it/voice-controls.png" width="172" alt="Note vocali"> |

> [!CAUTION]
> **In emergenza non affidarti soltanto a jacceOS.** Tieni a portata di mano un telefono funzionante. Le chiamate di emergenza, incluso il 112, e gli avvisi SOS non sono stati verificati dall’inizio alla fine su hardware reale. In modalità Archivio la telefonia è sospesa. **Non fare chiamate di prova ai numeri di emergenza.**

## Da dove cominciare

1. **Crea il codice di sblocco.** Al primo avvio scegli un PIN di sei cifre o una frase più lunga. È distinto dal PIN della SIM. Per sbloccare, trascina la freccia verso destra e rilascia dopo almeno tre quarti della barra. Inizia a digitare entro 5 secondi. Poi il tastierino si chiude dopo 20 secondi di inattività.
2. **Scegli come comunicare.** Tocca la barra di stato per aprire i controlli rapidi. Attiva le radio che ti servono e regola separatamente luce dello schermo, tastiera e volume. In **Messaggi → LoRa** scegli **LXMF diretto** per scrivere a una persona oppure **Chat RRC** per scegliere un hub e una stanza.
3. **Apri le app dalla Home.** Premi `S` per le impostazioni, `U` per le utilità o `E` per i media. Le mappe offline, le note, le sveglie e l’agenda restano disponibili anche senza rete.

### Blocco, telefono e SOS

**Chiamate e messaggi.** La rubrica è condivisa tra Telefono e SMS. Apri **Recenti** per richiamare un numero e **Messaggi → SMS** per riprendere una conversazione. Le opzioni di registrazione richiedono il supporto del modem e il consenso previsto per la chiamata.

Con il MAX bloccato, una pressione di **BOOT** mette lo schermo a riposo. Cinque pressioni rapide aprono il pannello SOS. Anche qui i cursori confermano l’azione al rilascio, da tre quarti della corsa in poi.

**[Emergency](docs/guide.it.md#emergency)** apre dal PIN un tastierino vuoto, senza rubrica o cronologia. Puoi comporre solo i numeri consentiti in base alla SIM e alla rete. Il tastierino 3×4 conserva la stessa disposizione in Telefono, in emergenza e durante le chiamate. Le lettere aiutano a trovare le cifre, con `*`, `0` e `#` nell’ultima riga. Durante la chiamata mostra i tasti per inviare toni DTMF e nascondili per tornare ai controlli audio.

## Impostazioni a colpo d’occhio

Le otto sezioni sono tutte nella prima schermata. Tocca **Cerca** per raggiungere una voce per nome o **?** per l’aiuto della pagina, quando disponibile.

| Sezione | Cosa puoi regolare |
| --- | --- |
| [Rete cellulare](#rete-cellulare) | Servizi, tecnologia radio, operatore, dati, SIM e diagnostica |
| Connessioni | Wi-Fi, collegamenti di prossimità, LoRa e Reticulum |
| Telefono | Chiamate, audio e regole di registrazione |
| Avvisi e SOS | Notifiche, suonerie, vibrazioni, destinatari di emergenza e allarme caduta |
| [Sicurezza e privacy](#backup-e-ripristino) | Codice di sblocco, blocco schermo, dati visibili e backup su microSD |
| Gestione energia | Profili di consumo, sensori e attività in background |
| Schermo e font | Illuminazione, caratteri, dimensioni del testo e sfondo |
| Dispositivo e tasti | Lingua, ora, tasti, USB, informazioni e registri |

### Messaggi e percorsi radio

In **Connessioni → LoRa** controlla regione, frequenza, larghezza di banda, fattore di espansione, codifica, potenza e antenna. Ricezione e trasmissione sono indipendenti. I nodi devono usare parametri compatibili. Per le note vocali e i messaggi diretti apri [LXMF](docs/guide.it.md#3-messaggi-privati-e-nodo-lxmf).

In **Connessioni → Reticulum** puoi aggiungere un nodo TCP, impostare i codici di accesso IFAC e regolare la preferenza dei percorsi con **Gravity**. Il collegamento TCP può usare Wi-Fi o LTE. Le [stanze RRC](docs/guide.it.md#4-stanze-rrc-e-chat-di-prossimità) richiedono anche un hub raggiungibile. La chat sperimentale via BLE permette di abbinare dispositivi vicini. Per le stanze locali su Wi-Fi usa lo stesso canale e la stessa chiave.

### Rete cellulare

Il primo pulsante dei controlli rapidi apre i servizi cellulari e, a modem acceso, la tecnologia radio. In **Impostazioni → Rete cellulare** trovi anche le opzioni per la SIM e l’operatore.

| Per scegliere… | Apri | Opzioni |
| --- | --- | --- |
| I servizi | **Voce e dati** | Spento · Solo dati · Voce e SMS · Voce, SMS e dati |
| Le reti ammesse | **Tecnologia radio** | Automatico, Solo LTE 4G o Solo GSM 2G |
| L’operatore | **Selezione rete** | Automatico oppure **Cerca reti**. Confronta nome, codice, tecnologia e disponibilità. Conferma la rete da associare alla SIM. |
| La connessione dati | **Dati cellulare** | APN automatico o manuale, connessione su richiesta o sempre attiva, consumo dati e tethering USB |
| L’accesso e la voce | **SIM** e **IMS e chiamate** | PIN, PUK, gestore, stato IMS e VoLTE |

**Leggere le tacche.** La spunta indica la tua preferenza. In alto a sinistra delle tacche compare la tecnologia confermata dalla rete. **4G** indica LTE, **2G** GSM, **G** GPRS ed **E** EDGE. La rete negozia GPRS ed EDGE. La sigla resta nascosta finché manca una conferma. In modalità solo LTE le chiamate richiedono VoLTE.

La ricerca interrompe il servizio per alcuni minuti e può ritardare anche una chiamata SOS. Al termine il MAX verifica la riconnessione. Vedere una rete nell’elenco non garantisce di potersi registrare. La disponibilità del 2G dipende da modem, SIM, operatore e copertura. Per tornare alla scelta automatica controlla sia **Tecnologia radio** sia **Selezione rete**.

**Diagnostica modem** mostra segnale, registrazione, eventi, versione e funzioni rilevate. In **Console AT** scegli una delle 30 interrogazioni in cinque gruppi o inserisci un comando supportato di massimo 160 caratteri ASCII. Per leggere il segnale invia `AT+CSQ`.

### Attività e lettore RSS

- **Barra di stato → Attività** mostra le app in uso e la memoria stimata per funzione. Tocca il nome per tornare all’app o **×** per chiuderla dopo conferma. Salva prima le modifiche. Termina registrazioni e copie nell’app di origine. Quando serve memoria jacceOS può proporre la stessa schermata.
- **[Memoria](docs/tasks.md)** mostra per RAM, PSRAM e area grafica i KiB liberi e il blocco contiguo più grande. La grafica dispone di un’area dedicata e il lettore RSS di uno spazio di lavoro riservato.
- **Media → RSS** legge feed RSS e Atom tramite Wi-Fi o dati mobili. Salva fino a 16 preferiti, scegli gli intervalli e apri un titolo per leggerne la sintesi. La cache conserva fino a tre feed. Chiudendo il lettore da Attività sospendi gli aggiornamenti fino alla riapertura e conservi gli abbonamenti.

| Tastierino in chiamata | Selezione rete | Feed RSS | Backup su microSD |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/it/dtmf.png" width="172" alt="Tastierino in chiamata"> | <img src="docs/screens/it/operator-scan.png" width="172" alt="Selezione rete"> | <img src="docs/screens/it/rss.png" width="172" alt="Feed RSS"> | <img src="docs/screens/it/backup-menu.png" width="172" alt="Backup su microSD"> |

## Backup e ripristino

**Impostazioni → Sicurezza e privacy → Backup su microSD** salva in `/jacce.txt` un unico file di testo cifrato con il codice di sblocco in uso. Il formato **JBK5** raccoglie preferenze, luci e tasti, profili radio, identità e chiavi, rubriche, conversazioni, bozze, registrazioni e file gestiti da jacce. Il firmware e lo spazio libero restano esclusi. Restano separati i dati conservati solo sulla SIM, i file privati del modem e gli altri file personali della scheda.

1. **Salva.** Inserisci la scheda prima dell’avvio, lascia la SIM originale nel MAX e collega l’alimentazione. Salva le modifiche aperte e termina le chiamate. Con **Crea backup** il MAX legge a riposo APN e volume di chiamata, senza dover telefonare. Può accendere brevemente il modem. In silenzio radio usa solo valori già verificati.
2. **Conserva una seconda copia.** Attendi la verifica e duplica `jacce.txt` su un altro supporto. Ogni salvataggio riuscito sostituisce il precedente. I profili di un massimo di otto SIM conservano APN, famiglia IP, stato IMS, tecnologia e selezione dell’operatore. I comandi AT esterni al profilo gestito non vengono ripetuti.
3. **Ripristina.** Scegli **Ripristina backup**, inserisci il codice attuale e quello della copia. La conferma sostituisce dati e chiavi del MAX e le cartelle `/jacce`, `/Voice` e `/.jacce051`. Ripristina anche le regole autorizzate di registrazione automatica. Lascia alimentazione e scheda collegate fino al blocco. Usa il codice della copia e verifica separatamente l’esito del profilo modem con la SIM corrispondente.

**Migrazione da 4 a 8 MiB.** La dimensione riguarda lo spazio dell’app. Il trasferimento richiede un firmware di destinazione compatibile con JBK5 e la procedura dedicata alle sue partizioni. Per il primo avvio prepara una scheda con il solo `jacce.txt`. Se il file manca, la 0.5d riconosce anche gli archivi binari `/jacce.jbk`.

[Procedura e limiti](docs/backup.md) · [Dati inclusi](docs/backup-audit.md) · [Formato del file](docs/backup-format.md)

## Guida illustrata

[Leggi la guida completa](docs/guide.it.md) oppure apri direttamente un capitolo.

<!-- guide:start -->

**Comunicare**

- [01 · Primo accesso, Home e tastiere](docs/guide.it.md#1-primo-accesso-home-e-tastiere)
- [02 · Telefono, contatti e SMS](docs/guide.it.md#2-telefono-contatti-e-sms)
- [03 · Messaggi privati e nodo LXMF](docs/guide.it.md#3-messaggi-privati-e-nodo-lxmf)
- [04 · Stanze RRC e chat di prossimità](docs/guide.it.md#4-stanze-rrc-e-chat-di-prossimità)

**App e strumenti**

- [05 · Utilità, sveglie e agenda](docs/guide.it.md#5-utilità-sveglie-e-agenda)
- [06 · Mappe, feed, musica e lettura](docs/guide.it.md#6-mappe-feed-musica-e-lettura)
- [07 · File, movimento, PING, TRACEROUTE e SSH](docs/guide.it.md#7-file-movimento-ping-traceroute-e-ssh)
- [08 · Giochi e classifiche](docs/guide.it.md#8-giochi-e-classifiche)

**Dispositivo e reti**

- [09 · Impostazioni, USB e autonomia](docs/guide.it.md#9-impostazioni-usb-e-autonomia)
- [10 · Wi-Fi, LTE e SIM](docs/guide.it.md#10-wi-fi-lte-e-sim)
- [11 · LoRa e impostazioni Reticulum](docs/guide.it.md#11-lora-e-impostazioni-reticulum)
- [12 · Notifiche, suonerie e vibrazioni](docs/guide.it.md#12-notifiche-suonerie-e-vibrazioni)
- [13 · Blocco, privacy ed emergenze](docs/guide.it.md#13-blocco-privacy-ed-emergenze)

<!-- guide:end -->

## Aggiornamento da USB

La [pagina USB](https://shapeless-knt.github.io/jacce/#it) si apre sempre su **Installa o aggiorna**. Usa un computer fidato e un browser con Web Serial. Per cambiare solo le impostazioni premi **Configura**.

> [!WARNING]
> **Aggiornamento app** conserva file, chiavi e impostazioni. **Installazione completa cancella tutti i 16 MiB di flash interna.** Copia separatamente i file della microSD. Senza le chiavi originali gli archivi cifrati sulla scheda possono diventare illeggibili.

Se la versione installata precede la 0.5d, scegli prima **Aggiornamento app**, se compatibile. Dopo il riavvio crea il [backup cifrato su microSD](#backup-e-ripristino). Solo dopo valuta l’installazione completa. Se l’aggiornamento app non è disponibile e vuoi conservare i dati, fermati prima di cancellare la flash.

<details>
<summary><strong>Aggiornare l’app o installare da zero</strong></summary>

Usa questo firmware solo su **T-Deck MAX con modem A7682E**, ESP32-S3, 16 MiB di flash e 8 MiB di PSRAM. Verifica il [modello della scheda](src/boards/tdeckmax/config/BoardConfig.h). La porta USB identifica solo il chip.

**Prima dell’installazione completa** trovi già selezionato **Salva su microSD prima di installare**.

1. Sul MAX apri **Impostazioni → Sicurezza e privacy → Backup su microSD → Crea backup**. Inserisci il codice solo sul MAX, scegli **Avanti → Riavvia** e verifica l’esito nella pagina di backup dopo il riavvio.
2. Scegli **Archivio** e apri nel browser `/jacce.txt` nella radice di **jacce microSD**, oppure seleziona un duplicato locale. La pagina controlla la struttura del file sul computer, senza chiedere il PIN o inviare il file. Il MAX autentica il contenuto al ripristino.
3. Se hai usato Archivio, espelli tutte le unità del MAX e attendi il riavvio. Sblocca il MAX e seleziona di nuovo **Seriale**. Conferma nel browser che il file è l’ultima copia di questo MAX e che sei tornato in Seriale.

Per un MAX vuoto puoi disattivare l’opzione e confermare **Procedi senza backup su microSD**. Scegli questa strada solo se accetti la perdita di dati e chiavi.

**Per entrambe le operazioni**

1. Lascia la batteria collegata, chiudi i monitor seriali e collega un solo MAX con un cavo dati. Se appare la scelta USB, sblocca il MAX e scegli **Seriale**. Conferma il modello e premi **Connetti e verifica**. Il MAX si riavvia e la telefonia si interrompe.
2. Prima di ogni scrittura devi premere **Salva e verifica la copia della flash · 16 MiB**. Custodisci il file `.bin` sul computer. Può contenere chiavi e password e non comprende la microSD.
3. Controlla la scelta prima di scrivere. Per l’installazione completa servono due conferme, inclusa la digitazione di `MAX`. Lascia il cavo inserito fino alla verifica finale. Se il controllo fallisce, fermati e leggi l’errore.

[Installazione passo per passo](docs/guide.it.md#installazione-e-aggiornamento-dal-browser) · [Aggiornamento da terminale](#scarica-jacceos)

</details>

### Configurazione USB

Una sessione **Seriale** autorizzata può riprendere dopo un riavvio software o un reset USB se il cavo resta collegato e alimentato. Il MAX riparte bloccato. Scollegando il cavo o togliendo alimentazione alla porta chiudi la sessione. Anche una sospensione USB prolungata può revocarla.

<details>
<summary><strong>Configurare il dispositivo e scegliere la modalità USB</strong></summary>

Per cambiare solo le impostazioni apri **Configura** nella [pagina USB](https://shapeless-knt.github.io/jacce/#it). Compila i campi che ti interessano. Il browser non legge le impostazioni salvate.

1. Sblocca il MAX, scegli **Seriale** e premi **Connetti T-Deck MAX** nel browser.
2. Sul MAX apri **Impostazioni → Dispositivo e tasti → Configurazione USB → Avvia → Sì**.
3. Premi **Invia configurazione** nel browser. Controlla le modifiche sul MAX e tocca **Applica** entro due minuti dall’avvio della sessione.

### Modalità USB predefinita

Dopo 10 secondi il MAX passa a **Solo ricarica** per impostazione predefinita. Una nuova sessione Seriale o Archivio richiede lo sblocco. Il blocco interrompe la configurazione dal browser.

Per cambiare modalità a cavo inserito, apri **Configurazione USB → Scegli modalità USB**. Nel menu USB puoi regolare l’attesa e proteggere l’accesso ai file con un codice. Il codice non cifra i file. Se confermi Seriale o Archivio come modalità predefinita, un computer potrebbe accedere automaticamente al MAX sbloccato.

[Impostazioni e password USB](docs/guide.it.md#scegliere-la-modalità-usb) · [Configurazione dal browser](docs/guide.it.md#configurare-il-max-dal-browser)

</details>

<details>
<summary><strong>Copiare file ed espellere le unità</strong></summary>

**Archivio riavvia il MAX e sospende la telefonia e le app. Puoi perdere chiamate.**

1. Inserisci l’eventuale microSD prima di collegare il cavo. Sblocca il MAX e scegli **Archivio**.
2. Apri **jacce Internal** per i file personali. Può essere vuota perché impostazioni, chiavi e database privati restano separati. **jacce microSD** mostra l’intera scheda se riconosciuta. Annulla eventuali richieste di formattazione.
3. Attendi la fine delle scritture ed **espelli tutte le unità del MAX** dal computer. Quando riceve e conferma l’ultima espulsione, il MAX si riavvia in **Solo ricarica** senza riproporre la scelta USB. Puoi lasciare il cavo inserito.

Se il MAX rimane in Archivio, scollega il cavo solo dopo che il computer ha confermato la rimozione sicura di tutte le unità. [Dettagli sulle memorie](docs/guide.it.md#trasferire-file-via-usb)

</details>

### Manutenzione del modem

L’aggiornamento di jacceOS lascia invariato il firmware del modem. In **Diagnostica modem** puoi consultare le funzioni rilevate. Il MAX confronta i dati della revisione anche quando il modem restituisce un identificativo breve. Verifica separatamente le funzioni audio, di registrazione e di accesso ai file.

Per [aggiornare il modem, tornare a una revisione precedente o cambiare ramo](docs/baseband-cli.md) tramite **microSD** o **Seriale** occorre un pacchetto differenziale LFOTA ufficiale per la coppia esatta di revisioni. Il pacchetto va procurato separatamente. Verifica variante e impronta SHA-256, salva i file del modem e conferma sul dispositivo. Durante la manutenzione la telefonia è sospesa. Il modem può riavviarsi mentre il MAX mantiene la sessione seriale autorizzata.

## Scarica jacceOS

[Pacchetto 0.5d](release/) · [Tutte le versioni](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [Sorgenti LGPL](release/jacce-0.5d-library-sources.tar.xz)

| Immagine | Indirizzo | Uso |
| --- | --- | --- |
| [Applicazione](release/jacce-0.5d-T-Deck-MAX-app.bin) | `0x10000` | Aggiornamento con bootloader compatibile, [partizioni corrispondenti](partitions/jacce-16mb.csv) e slot `app0` attivo e stabile. |
| [Firmware completo](release/jacce-0.5d-T-Deck-MAX-full.bin) | `0x0` | Prima installazione. Sovrascrive le impostazioni NVS e l’applicazione. |

<details>
<summary>Aggiornare solo l’app da terminale</summary>

Estrai il pacchetto completo del progetto **jacce-0.5d.zip**. Usa lo script e l’immagine dello stesso pacchetto.

Salva i dati della microSD, chiudi il monitor seriale e collega un solo MAX con un cavo dati. Se compare la scelta USB, sblocca il MAX e scegli **Seriale**. Nel terminale, dalla cartella del progetto, sostituisci `COM5` con la tua porta.

```sh
python3 -m pip install esptool==5.7.0
python3 scripts/update-app.py --port COM5 --write
```

Lo [script](scripts/update-app.py) verifica chip, partizioni, versione e slot attivo. Crea una copia privata in `~/jacce-backups` e scrive solo l’applicazione. Ometti `--write` per eseguire esclusivamente la verifica e la copia. Per una prima installazione salva prima la flash e usa il firmware completo. La [manutenzione del modem](docs/baseband-cli.md) è separata.

</details>

## Compilazione

[Scheda hardware](docs/T-Deck-MAX.md) · [Consumi](docs/energy.md) · [APN](docs/apn-directory.md) · [Tethering USB](docs/USB-LTE.md) · [Manutenzione modem](docs/baseband-cli.md)

<details>
<summary>Compilare il firmware, preparare il sito ed eseguire i test</summary>

Usa un ambiente x86-64 compatibile con gli strumenti di compilazione del progetto, Python 3.12 con `venv` e `pip`, un compilatore C/C++, Git, Bash, curl e coreutils. Scegli cartelle di lavoro esterne al progetto. Il primo comando recupera il firmware del sensore di movimento. Il secondo verifica i pacchetti, installa gli strumenti e compila per ESP32-S3.

Esempio di compilazione con data fissata per le dipendenze che leggono `SOURCE_DATE_EPOCH`.

```bash
bash scripts/fetch-bhi260ap.sh
SOURCE_DATE_EPOCH=1797985672 python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

Trovi l’immagine completa in `../jacce-build/jacce-0.5d-T-Deck-MAX-full.bin` e l’applicazione in `../jacce-build/build/jacce.bin`. Puoi riutilizzare le dipendenze scegliendo una nuova cartella di compilazione vuota. Il [nucleo del protocollo](protocol/) comprende l’archivio Xtensa e i relativi sorgenti. Per ricostruirlo con la toolchain indicata nella [scheda di provenienza](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt) usa `bash scripts/fetch-core-sources.sh` e poi `bash protocol/build-xtensa-jacce.sh` con le dipendenze Cargo già in cache.

Per preparare la pagina USB completa con il firmware verificato e le librerie locali, esegui `python3 scripts/prepare-web.py ../jacce-web` scegliendo una cartella di destinazione nuova. Servi la cartella tramite HTTPS.

### Simulatore e test

Servono CMake, un compilatore C++17, zlib, Python, Pillow e NumPy. Per il configuratore usa Node.js 22. Il simulatore senza finestra esegue le stesse schermate del firmware con dati di esempio. Per la versione interattiva installa anche SDL2 e compila con `-DJACCE_HEADLESS_ONLY=OFF`.

```bash
python3 scripts/verify-release.py
python3 tests/test_max_target.py
python3 tests/usbnet/run.py --deps ../jacce-deps
JACCE_USB_STAGE=../jacce-web node --test tests/usb_web/serial.test.cjs tests/usb_web/installer.test.mjs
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

</details>

## Origini del progetto

Le radici del progetto sono in Abruzzo. A Pescara, l’associazione di cultura hacker [Metro Olografix](https://olografix.org/), fondata nel 1994, ha avviato [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) per tenere in contatto le comunità anche quando le reti tradizionali si interrompono. Su questa rete Michelangelo ha sviluppato [Bothy](https://github.com/Metro-Olografix/bothy). **jacce** ne è un fork indipendente.

Il nome unisce due tradizioni di montagna. Nelle Highlands scozzesi, un *bothy* è un rifugio spartano. A Scanno, sull’Appennino abruzzese, *iaccë* significa «stazzo», il luogo dove i pastori si fermavano per la notte con il gregge. [La storia di jacce](docs/guide.it.md#da-pescara-allappennino)

## Registrazione delle chiamate · Avvertenza legale

jacceOS consente di registrare le chiamate esclusivamente per finalità lecite. Le norme variano a seconda della giurisdizione e possono richiedere il consenso preventivo di tutti i partecipanti.

Prima di registrare una conversazione, verifica le leggi applicabili e ottieni tutti i consensi necessari.

La registrazione è disabilitata per impostazione predefinita. Le registrazioni restano sul dispositivo e non vengono mai trasmesse agli sviluppatori.

jacceOS non è destinato all’intercettazione non autorizzata, alla sorveglianza occulta o al monitoraggio illecito di terzi.

Sei responsabile dell’uso, della conservazione, della protezione e della divulgazione delle registrazioni.

> Il modem può conservare audio temporaneo in chiaro dopo un reset. Le esportazioni sulla scheda sono leggibili da chi ha accesso alla microSD.

<details>
<summary>English legal notice</summary>

## Call Recording — Legal Notice

jacceOS provides call recording functionality for lawful purposes only. Recording laws vary between jurisdictions and may require the prior consent of all participants.

Before recording any conversation, users must ensure compliance with all applicable laws and obtain any legally required consent.

Call recording is disabled by default. Recordings are stored locally on the user's device and are never transmitted to the developers.

jacceOS is not intended for unauthorized interception, covert surveillance or unlawful monitoring of third parties.

Users are responsible for the lawful use, storage, protection and disclosure of their recordings.

</details>

## Licenza e ringraziamenti

Il progetto jacce mantiene la [Reticulum License](LICENSE) di [Bothy](https://github.com/Metro-Olografix/bothy). Il testo integrale include il copyright di Ratspeak LLC, richiede di conservare gli avvisi ed esclude l’uso in sistemi progettati per arrecare deliberatamente danno alle persone e nella creazione di dataset per l’addestramento di modelli linguistici e di altri sistemi di intelligenza artificiale o apprendimento automatico. Consulta anche [NOTICE](NOTICE) e le [licenze dei componenti](THIRD_PARTY_NOTICES.md).

Grazie a [Michelangelo (@michelangelomo)](https://github.com/michelangelomo) per aver creato Bothy e averne condiviso il codice. Grazie alle persone di Metro Olografix e Abruzzo Off-Grid che ospitano i nodi, montano le antenne e verificano i collegamenti sul campo, a Mark Qvist per Reticulum e LXMF e a Ratspeak per il lavoro sui dispositivi portatili.

Grazie agli autori di [BitchX](https://sourceforge.net/projects/bitchx/files/ircii-pana/bitchx-1.2.1/), in particolare a Colten Edwards (panasync) e Kevin Easton (caf), e a NeURo per [BitchR](https://github.com/Metro-Olografix/bitchr).

### Licenza di BitchX

Il [testo originale](licenses/BitchX.txt) comprende i crediti per la grafica e il ridisegno di BitchR.

<details>
<summary><strong>Leggi la licenza integrale</strong></summary>

```text
BitchX artwork, including the BitchR redraw by kNt (shapeless).

Copyright (c) 1990 Michael Sandroff.
Copyright (c) 1991, 1992 Troy Rollo.
Copyright (c) 1992-1996 Matthew Green.
Copyright 1993, 1997 Jeremy Nelson.
Copyright 1994 Jake Khuon.
Copyright 1995, 1998 Jeremy Nelson and others ("EPIC Software Labs").
Copyright 1996-2004 Colten Edwards et al.
Copyright 2008-2012 Kevin Easton et al.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:
1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.
3. The names of the author(s) may not be used to endorse or promote
   products derived from this software without specific prior written
   permission.

THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
SUCH DAMAGE.
```

</details>
