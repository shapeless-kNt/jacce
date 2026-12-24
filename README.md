[**Italiano**](README.md) · [English](README.en.md) · [Español](README.es.md) &nbsp; · &nbsp; [Guida illustrata](#guida-illustrata) · [Installazione e configurazione USB](#aggiornamento-da-usb) · [Scarica jacceOS](#scarica-jacceos) · [Compilazione](#compilazione)

![jacceOS 0.5c-2 per T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5c.svg)

# jacceOS 0.5c-2 · LILYGO T-Deck MAX

Scrivi in una stanza RRC via LoRa, scambia messaggi privati con LXMF o usa la SIM per chiamate, SMS e dati LTE. jacceOS è un fork indipendente di [Bothy](https://github.com/Metro-Olografix/bothy), pensato per la tastiera fisica e lo schermo e-paper del MAX.

[![Installa e configura jacce via USB](web/configure-it.svg)](https://shapeless-knt.github.io/jacce/#it)

[Novità della 0.5c-2](release/NOTES.md#italiano) · [Apri la guida in un’unica pagina](docs/guide.it.md) · [ZIP](https://github.com/shapeless-kNt/jacce/releases/download/0.5c-2/jacce-0.5c-2.zip) · [SHA-256](release/SHA256SUMS)

| Home | Chat RRC | File | Note vocali |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/it/home.png" width="172" alt="Home"> | <img src="docs/screens/it/ux-room.png" width="172" alt="Chat RRC"> | <img src="docs/screens/it/files.png" width="172" alt="File"> | <img src="docs/screens/it/voice-controls.png" width="172" alt="Note vocali"> |

> [!CAUTION]
> **In emergenza non affidarti soltanto a jacceOS.** Tieni a portata di mano un telefono funzionante. Le chiamate di emergenza e gli avvisi SOS non sono stati verificati dall’inizio alla fine su hardware reale. In modalità Archivio la telefonia è sospesa. **Non fare chiamate di prova al [112](https://digital-strategy.ec.europa.eu/it/policies/112).**

## Novità della 0.5c-2

- **File** · Tocca per aprire, tieni premuto per le proprietà. Puoi copiare o spostare più file in background. Il modem richiede il PIN.
- **Audio e RSS** · Ascolta la radio mentre leggi le notizie. Scegli un intervallo per ogni feed e il microfono per le note vocali.
- **Telefono** · Salva un numero dal tastierino. La registrazione facoltativa richiede PIN e microSD. Prima dell’uso leggi l’avvertenza e verifica entrambe le voci con una prova autorizzata.
- **RRC** · Tocca un nickname per vedere i dati disponibili. Se il mittente ha un indirizzo LXMF puoi aggiungerlo ai contatti.

## Da dove cominciare

Al primo avvio crea il tuo codice di sblocco. Sulla Home tocca **Apri app**. Dalla barra di stato puoi scegliere le radio da usare.

| Attività | Da dove iniziare |
| --- | --- |
| [Primo avvio](docs/guide.it.md#1-primo-accesso-home-e-tastiere) | Crea il codice personale. Non esiste un PIN di fabbrica. |
| [Chiamate e SMS](docs/guide.it.md#lte-dai-controlli-rapidi) | Tocca la barra di stato e scegli **LTE voce** o **LTE v+d**. |
| [Messaggi diretti](docs/guide.it.md#3-messaggi-privati-e-nodo-lxmf) | Apri **Messaggi → LoRa → LXMF diretto**. |
| [Stanze RRC](docs/guide.it.md#collegarsi-a-chat-rrc) | Apri **Messaggi → LoRa → Chat RRC**, scegli l’hub ed entra in una stanza. |
| [Autonomia](docs/guide.it.md#profili-energetici) | Scegli **Impostazioni → Gestione energia → Profilo energetico → Massimo risparmio**. |

## Guida illustrata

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

Se jacceOS è già installato, sblocca il dispositivo e scegli **Seriale**. Apri la [pagina USB](https://shapeless-knt.github.io/jacce/#it) da un computer fidato. Puoi aggiornare il firmware o cambiare solo le impostazioni.

> [!WARNING]
> Per conservare file, chiavi e impostazioni scegli **Aggiornamento app**. L’**installazione completa cancella tutta la memoria flash interna**. Prima di procedere salva e verifica la copia di sicurezza, poi copia la microSD separatamente.

<details>
<summary><strong>Aggiornare l’app o installare da zero</strong></summary>

Usa questo firmware solo su **LILYGO T-Deck MAX con modem SIMCom A7682E**, ESP32-S3, 16 MiB di flash e 8 MiB di PSRAM. Verifica il [modello della scheda](src/boards/tdeckmax/config/BoardConfig.h). La porta USB identifica solo il chip.

> Per conservare file, chiavi e impostazioni scegli **Aggiornamento app** su un MAX compatibile. **Installazione completa** cancella tutti i 16 MiB della flash. Senza le chiavi originali potresti perdere l’accesso agli archivi cifrati sulla microSD.

1. Fai una copia separata dei dati della microSD, lascia collegata la batteria e chiudi i monitor seriali. Collega un solo MAX con un cavo dati. Se appare la scelta USB, sbloccalo e scegli **Seriale**.
2. Apri la [pagina USB](https://shapeless-knt.github.io/jacce/#it) da un computer fidato con un browser compatibile con Web Serial. Premi **Installa o aggiorna**, scegli l’operazione, conferma il modello e premi **Connetti e verifica**. Il MAX si riavvia e la telefonia si interrompe.
3. Premi **Salva e verifica copia**. Custodisci il backup in privato perché può contenere chiavi e password.
4. Controlla la scelta prima di scrivere. Per l’installazione completa servono due conferme, inclusa la digitazione di `MAX`. Lascia il cavo inserito fino alla verifica finale. Se il controllo fallisce, fermati e leggi l’errore.

[Installazione passo per passo](docs/guide.it.md#installazione-e-aggiornamento-dal-browser) · [Aggiornamento da terminale](#scarica-jacceos)

</details>

### Configurazione USB

<details>
<summary><strong>Configurare il dispositivo e scegliere la modalità USB</strong></summary>

Per cambiare solo le impostazioni apri **Configura** nella [pagina USB](https://shapeless-knt.github.io/jacce/#it). Compila i campi che ti interessano. Il browser non legge le impostazioni salvate.

1. Sblocca il MAX, scegli **Seriale** e premi **Connetti T-Deck MAX** nel browser.
2. Sul MAX apri **Impostazioni → Dispositivo e tasti → Configurazione USB → Avvia → Sì**.
3. Premi **Invia configurazione** nel browser. Controlla le modifiche sul MAX e tocca **Applica** entro due minuti dall’avvio della sessione.

### Modalità USB predefinita

Dopo 10 secondi il MAX passa a **Solo ricarica** per impostazione predefinita. Con il dispositivo bloccato, **Seriale** e **Archivio** richiedono lo sblocco anche allo scadere dell’attesa. Il blocco chiude la configurazione dal browser. La modalità USB scelta resta attiva fino a quando scolleghi il cavo o viene a mancare l’alimentazione USB.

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

## Scarica jacceOS

[Pacchetto 0.5c-2](https://github.com/shapeless-kNt/jacce/releases/tag/0.5c-2) · [Tutte le versioni](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [Sorgenti LGPL](release/jacce-0.5c-2-library-sources.tar.xz)

| Immagine | Indirizzo | Uso |
| --- | --- | --- |
| [Applicazione](release/jacce-0.5c-2-T-Deck-MAX-app.bin) | `0x10000` | Aggiornamento con bootloader compatibile, [partizioni corrispondenti](partitions/jacce-16mb.csv) e slot `app0` attivo e stabile. |
| [Firmware completo](release/jacce-0.5c-2-T-Deck-MAX-full.bin) | `0x0` | Prima installazione. Sovrascrive le impostazioni NVS e l’applicazione. |

<details>
<summary>Aggiornare solo l’app da terminale</summary>

Estrai il [pacchetto completo del progetto](https://github.com/shapeless-kNt/jacce/releases/download/0.5c-2/jacce-0.5c-2.zip). Usa lo script e l’immagine dello stesso pacchetto.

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

Esempio di compilazione con data fissata per le dipendenze che leggono `SOURCE_DATE_EPOCH`.

```bash
bash scripts/fetch-bhi260ap.sh
SOURCE_DATE_EPOCH=1797985672 python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

Trovi l’immagine completa in `../jacce-build/jacce-0.5c-2-T-Deck-MAX-full.bin` e l’applicazione in `../jacce-build/build/jacce.bin`. Puoi riutilizzare le dipendenze scegliendo una nuova cartella di compilazione vuota. Il [nucleo del protocollo](protocol/) comprende l’archivio Xtensa e i relativi sorgenti. Per ricostruirlo con la toolchain indicata nella [scheda di provenienza](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt) usa `bash scripts/fetch-core-sources.sh` e poi `bash protocol/build-xtensa-jacce.sh` con le dipendenze Cargo già in cache.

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

<details>
<summary>Le origini di jacce · Abruzzo e Metro Olografix</summary>

## Da Pescara all’Appennino

[Metro Olografix](https://olografix.org/) è un’associazione di cultura hacker fondata a Pescara nel 1994. All’epoca, per scambiarsi messaggi si poteva chiamare con un modem una BBS gestita da persone della propria città. Oggi, per contribuire a una rete locale, si può mettere un nodo radio sul tetto e collegare due versanti di una valle.

Da questa esperienza nasce [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/), un progetto per mantenere le comunità in contatto anche dove manca la copertura o si interrompono i collegamenti ordinari. Le sperimentazioni con LoRa a 868 MHz interessano Pescara, Chieti, la costa adriatica e l’entroterra aquilano. Accanto alla rete Meshtastic, l’associazione sperimenta [Reticulum](https://reticulum.network/). Sono reti distinte, con protocolli diversi anche quando condividono la stessa tecnologia radio.

È su questa rete Reticulum che Michelangelo ha sviluppato [Bothy](https://github.com/Metro-Olografix/bothy), da cui deriva jacce. La base tecnica viene da [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) e dalle implementazioni di Reticulum e [LXMF](https://github.com/markqvist/LXMF) di Mark Qvist. Con LoRa si può raggiungere un altro nodo compatibile senza un operatore telefonico, se esiste un percorso radio. Con Wi-Fi o LTE si può entrare nella stessa rete tramite un’interfaccia TCP. Le stanze di gruppo richiedono un servizio RRC raggiungibile, come [rrcd](https://github.com/Metro-Olografix/rrcd).

## Dal bothy allo jacce

Nelle Highlands scozzesi, un *bothy* è un riparo spartano, spesso un vecchio edificio rurale in pietra. Molti di questi rifugi, un tempo usati da pastori e lavoratori delle tenute, rimangono aperti gratuitamente a chi attraversa la montagna. Di solito mancano elettricità e acqua corrente. Chi passa trova un tetto e lascia il posto in ordine per il prossimo viandante. È l’immagine che ha dato il nome a Bothy.

Sui pascoli alti dell’Abruzzo aquilano, durante l’estate i pastori avevano bisogno di un posto dove raccogliere il gregge la notte, dormire e lavorare il latte. Lo **stazzo** poteva comprendere un recinto e una capanna, costruiti con la pietra disponibile sul posto. Lungo i percorsi della transumanza questi luoghi tornavano a vivere a ogni stagione di pascolo.

Il nome **jacce** riprende la voce locale *iaccë*, attestata a Scanno, in provincia dell’Aquila, con il significato di «stazzo». La parola è rimasta sulla carta geografica nei nomi *Iaccë dë lla Rjéië* e *Iaccë dë lla Sparvèra*. La grafia del progetto rende con la j il suono della i iniziale. Il nome può indicare l’intero luogo della sosta pastorale, recinto compreso. Il legame con il rifugio scozzese è l’idea di una sosta in montagna, dove si può contare sulle risorse del posto e sul lavoro di chi è passato prima.

**Per approfondire** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, voci 78 e 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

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
