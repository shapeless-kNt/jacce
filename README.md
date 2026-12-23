[**Italiano**](README.md) · [English](README.en.md) · [Español](README.es.md) &nbsp; · &nbsp; [Installa](#aggiornamento-da-usb) · [Configura](#configurazione-usb) · [Trasferisci file](#trasferire-file-via-usb) · [Guida](docs/guide.it.md)

![jacceOS 0.5b-15 per T-Deck MAX · shapeless-kNt/jacce](docs/jacceos.svg)

# jacceOS per T-Deck MAX

Con **jacceOS** puoi scambiare messaggi e note vocali via LXMF, partecipare alle stanze RRC su Reticulum e usare chiamate, SMS e dati LTE. Scrivi con la tastiera fisica o sullo schermo a inchiostro elettronico.

[![Installa e configura jacce via USB](web/configure-it.svg)](https://shapeless-knt.github.io/jacce/#it)

[Novità della 0.5b-15](release/NOTES.md#italiano) · [Scarica il firmware](#scarica-jacceos) · [Compila dai sorgenti](#compilazione)

## Aggiornamento da USB

Usa questo firmware solo su **LILYGO T-Deck MAX con modem SIMCom A7682E**, ESP32-S3, 16 MiB di flash e 8 MiB di PSRAM. Verifica il [modello della scheda](src/boards/tdeckmax/config/BoardConfig.h). La porta USB identifica solo il chip.

> [!WARNING]
> Per conservare file, chiavi e impostazioni scegli **Aggiornamento app** su un MAX compatibile. **Installazione completa** cancella tutti i 16 MiB della flash. Senza le chiavi originali potresti perdere l’accesso agli archivi cifrati sulla microSD.

1. Fai una copia separata dei dati della microSD, lascia collegata la batteria e chiudi i monitor seriali. Collega un solo MAX con un cavo dati. Se appare la scelta USB, sbloccalo e scegli **Seriale**.
2. Apri la [pagina USB](https://shapeless-knt.github.io/jacce/#it) da un computer fidato con un browser compatibile con Web Serial. Premi **Installa o aggiorna**, scegli l’operazione, conferma il modello e premi **Connetti e verifica**. Il MAX si riavvia e la telefonia si interrompe.
3. Premi **Salva e verifica copia**. Custodisci il backup in privato perché può contenere chiavi e password.
4. Controlla la scelta prima di scrivere. Per l’installazione completa servono due conferme, inclusa la digitazione di `MAX`. Lascia il cavo inserito fino alla verifica finale. Se il controllo fallisce, fermati e leggi l’errore.

[Installazione passo per passo](docs/guide.it.md#installazione-e-aggiornamento-dal-browser) · [Aggiornamento da terminale](#scarica-jacceos)

## Configurazione USB

Per cambiare solo le impostazioni apri **Configura** nella [pagina USB](https://shapeless-knt.github.io/jacce/#it). Compila i campi che ti interessano. Il browser non legge le impostazioni salvate.

1. Sblocca il MAX, scegli **Seriale** e premi **Connetti T-Deck MAX** nel browser.
2. Sul MAX apri **Impostazioni → Dispositivo e tasti → Configurazione USB → Avvia → Sì**.
3. Premi **Invia configurazione** nel browser. Controlla le modifiche sul MAX e tocca **Applica** entro due minuti dall’avvio della sessione.

### Scegliere la modalità USB

Dopo 10 secondi il MAX passa a **Solo ricarica** per impostazione predefinita. Con il dispositivo bloccato, **Seriale** e **Archivio** richiedono lo sblocco anche allo scadere dell’attesa. Il blocco chiude la porta seriale.

Per cambiare modalità a cavo inserito, apri **Configurazione USB → Scegli modalità USB**. Nel menu USB puoi regolare l’attesa e proteggere l’accesso ai file con un codice. Il codice non cifra i file. Se confermi Seriale o Archivio come modalità predefinita, un computer potrebbe accedere automaticamente al MAX sbloccato.

[Impostazioni e password USB](docs/guide.it.md#scegliere-la-modalità-usb) · [Configurazione dal browser](docs/guide.it.md#configurare-il-max-dal-browser)

## Trasferire file via USB

**Archivio riavvia il MAX e sospende la telefonia e le app. Puoi perdere chiamate.**

1. Inserisci l’eventuale microSD prima di collegare il cavo. Sblocca il MAX e scegli **Archivio**.
2. Apri **jacce Internal** per i file personali. Può essere vuota perché impostazioni, chiavi e database privati restano separati. **jacce microSD** mostra l’intera scheda se riconosciuta. Annulla eventuali richieste di formattazione.
3. Attendi la fine delle scritture ed **espelli tutte le unità del MAX** dal computer. Quando riceve e conferma l’ultima espulsione, il MAX si riavvia in **Solo ricarica** senza riproporre la scelta USB. Puoi lasciare il cavo inserito.

Se il MAX rimane in Archivio, scollega il cavo solo dopo che il computer ha confermato la rimozione sicura di tutte le unità. [Dettagli sulle memorie](docs/guide.it.md#trasferire-file-via-usb)

## Guida illustrata

[Apri i 13 capitoli della guida](docs/guide.it.md) oppure scegli un’attività.

| Attività | Da dove iniziare |
| --- | --- |
| [Primo avvio](docs/guide.it.md#1-primo-accesso-home-e-tastiere) | Crea il codice personale. Non esiste un PIN di fabbrica. |
| [Chiamate e SMS](docs/guide.it.md#lte-dai-controlli-rapidi) | Tocca la barra di stato e scegli **LTE voce** o **LTE v+d**. |
| [Messaggi diretti](docs/guide.it.md#3-messaggi-privati-e-nodo-lxmf) | Apri **Messaggi → LoRa → LXMF diretto**. |
| [Stanze RRC](docs/guide.it.md#collegarsi-a-chat-rrc) | Apri **Messaggi → LoRa → Chat RRC**, scegli l’hub ed entra in una stanza. |
| [Autonomia](docs/guide.it.md#profili-energetici) | Scegli **Impostazioni → Gestione energia → Profilo energetico → Massimo risparmio**. |

Per le [emergenze](docs/guide.it.md#13-blocco-privacy-ed-emergenze) tieni a disposizione un telefono funzionante. Copertura, SIM e operatore condizionano il servizio. Non effettuare chiamate di prova al 112.

### Gravity e percorsi Reticulum

Per impostazione predefinita il MAX cerca l’hub salvato via Wi-Fi, poi via LTE e infine via LoRa, secondo le radio abilitate. In **Impostazioni → Connessioni → Reticulum → Avanzate → Gravity** puoi [regolare la preferenza tra percorsi](docs/guide.it.md#gravity-e-percorsi-reticulum). Per scegliere la rete IP usa **Priorità uplink**.

## Scarica jacceOS

[Pacchetto 0.5b-15](https://github.com/shapeless-kNt/jacce/releases/tag/0.5b-15) · [Tutte le versioni](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [Sorgenti LGPL](release/jacce-0.5b-15-library-sources.tar.xz)

| Immagine | Indirizzo | Uso |
| --- | --- | --- |
| [Applicazione](release/jacce-0.5b-15-T-Deck-MAX-app.bin) | `0x10000` | Aggiornamento con bootloader compatibile, [partizioni corrispondenti](partitions/jacce-16mb.csv) e slot `app0` attivo e stabile. |
| [Firmware completo](release/jacce-0.5b-15-T-Deck-MAX-full.bin) | `0x0` | Prima installazione. Sovrascrive le impostazioni NVS e l’applicazione. |

<details>
<summary>Aggiornare solo l’app da terminale</summary>

Estrai il [pacchetto completo del progetto](https://github.com/shapeless-kNt/jacce/releases/download/0.5b-15/jacce-0.5b-15.zip). Usa lo script e l’immagine dello stesso pacchetto.

Salva i dati della microSD, chiudi il monitor seriale e collega un solo MAX con un cavo dati. Se compare la scelta USB, sblocca il MAX e scegli **Seriale**. Da PowerShell nella cartella del progetto sostituisci `COM5` con la tua porta.

```powershell
py -m pip install esptool==5.7.0
py .\scripts\update-app.py --port COM5 --write
```

Lo [script](scripts/update-app.py) verifica chip, partizioni, versione e slot attivo. Crea una copia privata in `%USERPROFILE%\jacce-backups` e scrive solo l’applicazione. Ometti `--write` per eseguire esclusivamente la verifica e la copia. Per una prima installazione salva prima la flash e usa il firmware completo. La [manutenzione del modem](docs/baseband-cli.md) è separata.

</details>

## Compilazione

[Scheda hardware](docs/T-Deck-MAX.md) · [Consumi](docs/energy.md) · [APN](docs/apn-directory.md) · [Tethering USB](docs/USB-LTE.md) · [Manutenzione modem](docs/baseband-cli.md)

<details>
<summary>Compilare il firmware, preparare il sito ed eseguire i test</summary>

Su Linux x86-64, anche in WSL, usa Python 3.12 con `venv` e `pip`, un compilatore C/C++, Git, Bash, curl e coreutils. Scegli cartelle di lavoro esterne alla repo. Il primo comando recupera il firmware Bosch, il secondo verifica i pacchetti, installa gli strumenti e compila per ESP32-S3.

Per usare la stessa data di compilazione della 0.5b-15, imposta `SOURCE_DATE_EPOCH` come nel comando seguente.

```bash
bash scripts/fetch-bhi260ap.sh
SOURCE_DATE_EPOCH=1797985672 python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

Trovi l’immagine completa in `../jacce-build/jacce-0.5b-15-T-Deck-MAX-full.bin` e l’applicazione in `../jacce-build/build/jacce.bin`. Puoi riutilizzare le dipendenze scegliendo una nuova cartella di compilazione vuota. Il [nucleo del protocollo](protocol/) comprende l’archivio Xtensa e i relativi sorgenti. Per ricostruirlo con la toolchain indicata nella [scheda di provenienza](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt) usa `bash scripts/fetch-core-sources.sh` e poi `bash protocol/build-xtensa-jacce.sh` con le dipendenze Cargo già in cache.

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

## Licenza e ringraziamenti

**jacce** deriva da [Bothy](https://github.com/Metro-Olografix/bothy), creato da [Michelangelo](https://github.com/michelangelomo). [Le origini del progetto e del nome](docs/guide.it.md#da-pescara-allappennino) raccontano il contributo di Metro Olografix, Abruzzo Off-Grid, Mark Qvist e Ratspeak.

La [Reticulum License](LICENSE) richiede di conservare gli avvisi ed esclude l’uso in sistemi progettati per arrecare deliberatamente danno alle persone e nella creazione di dataset per l’addestramento di modelli linguistici e di altri sistemi di IA o apprendimento automatico. Consulta [NOTICE](NOTICE) e le [licenze dei componenti](THIRD_PARTY_NOTICES.md).
