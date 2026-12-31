[English](README.md) · [**Italiano**](README.it.md) · [Español](README.es.md) &nbsp; · &nbsp; [Da dove cominciare](#da-dove-cominciare) · [Compilazione](#compilazione) · [Guida illustrata](#guida-illustrata) · [Firmware](release/) · [Note di versione](release/NOTES.md#italiano)

![jacceOS per T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5e.svg)

[![Installa e configura jacce via USB](web/configure-it.svg)](https://shapeless-knt.github.io/jacce/#it)

**jacce** è un fork di [Bothy](https://github.com/Metro-Olografix/bothy), il progetto di Michelangelo per comunicare via radio con un dispositivo tascabile. Da questa base nasce **jacceOS**, con l’obiettivo di offrire al **T-Deck MAX** un sistema operativo completo e indipendente. Telefonia, messaggistica e mappe offline condividono lo schermo a inchiostro elettronico, la tastiera fisica e i comandi tattili.

Gli strumenti integrati permettono di lavorare senza un computer. Sul sentiero puoi trovare la tua posizione con il GNSS su una carta salvata sulla microSD, registrare una nota vocale e inviare le coordinate a un compagno via radio. Al ritorno puoi riascoltare la nota, riordinare i file e creare un backup cifrato dal MAX.

Fuori copertura cellulare, due dispositivi collegati via LoRa possono scambiarsi messaggi privati LXMF su [Reticulum](https://reticulum.network/). Per parlare in gruppo in una stanza RRC serve un hub raggiungibile. Dove c’è copertura, con una SIM compatibile puoi telefonare, inviare SMS e usare i dati mobili. Anche il Wi-Fi e i dati mobili possono trasportare il traffico Reticulum via TCP.

Le radici del progetto sono in Abruzzo. A Pescara, l’associazione di cultura hacker [Metro Olografix](https://olografix.org/), fondata nel 1994, ha avviato [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) per tenere in contatto le comunità anche quando le reti tradizionali si interrompono. Su questa rete Michelangelo ha sviluppato Bothy.

Il nome unisce due tradizioni di montagna. Nelle Highlands scozzesi, un *bothy* è un rifugio spartano. A Scanno, sull’Appennino abruzzese, *iaccë* significa «stazzo», il luogo dove i pastori si fermavano per la notte con il gregge. [La storia di jacce](docs/guide.it.md#da-pescara-allappennino)

| Home | Chat RRC | Mappa GPS | Note vocali |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/it/home.png" width="172" alt="Home"> | <img src="docs/screens/it/ux-room.png" width="172" alt="Chat RRC"> | <img src="docs/screens/it/gps-map.png" width="172" alt="Mappa GPS"> | <img src="docs/screens/it/voice-controls.png" width="172" alt="Note vocali"> |

| Tastierino in chiamata | Selezione rete | Controlli rapidi | Backup su microSD |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/it/dtmf.png" width="172" alt="Tastierino in chiamata"> | <img src="docs/screens/it/operator-scan.png" width="172" alt="Selezione rete"> | <img src="docs/screens/it/quick-controls.png" width="172" alt="Controlli rapidi"> | <img src="docs/screens/it/backup-menu.png" width="172" alt="Backup su microSD"> |

*Schermate del simulatore con dati di esempio. Seleziona un’immagine per ingrandirla.*

> [!CAUTION]
> **In emergenza non affidarti soltanto a jacceOS.** Tieni a portata di mano un telefono funzionante. Le chiamate di emergenza, incluso il 112, e gli avvisi SOS non sono stati verificati dall’inizio alla fine su hardware reale. In modalità Archivio la telefonia è sospesa. **Non fare chiamate di prova ai numeri di emergenza.**

## Da dove cominciare

Da un computer fidato apri la [pagina USB](https://shapeless-knt.github.io/jacce/#it) con un browser che supporta Web Serial. Verifica che la [scheda](src/boards/tdeckmax/config/BoardConfig.h) abbia il modem A7682E e 16 MiB di flash. Lascia la batteria collegata, usa un cavo USB dati e, quando richiesto, sblocca il MAX e scegli **Seriale**.

- **Installa o aggiorna.** Scegli **Aggiornamento app** per conservare i dati su un MAX compatibile. **L’installazione completa cancella tutta la memoria interna, comprese le chiavi.** Prima crea il [backup su microSD](docs/guide.it.md#backup-su-microsd). Segui le istruzioni per salvare e verificare la copia privata della flash e lascia il cavo collegato fino alla verifica finale.
- **Configura.** Compila i campi da modificare e connettiti. Sul MAX apri **Impostazioni → Connessioni → USB** e tocca **Avvia** sotto **Configura dal computer**. Invia le impostazioni dal browser, controllale sul MAX e tocca **Applica**.

[Installazione passo per passo](docs/guide.it.md#installazione-e-aggiornamento-dal-browser) · [Configurazione USB](docs/guide.it.md#configurare-il-max-dal-browser) · [Tutte le versioni](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS)

## Compilazione

Usa un ambiente x86-64 compatibile con lo [script di compilazione](scripts/setup-idf.py), Python 3.12 o successivo con `venv` e `pip`, un compilatore C/C++, Git, Bash, curl e coreutils. Dalla radice del progetto scegli una nuova cartella di destinazione esterna ai sorgenti.

```bash
bash scripts/fetch-bhi260ap.sh
python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

Trovi l’applicazione in `../jacce-build/build/jacce.bin` e l’immagine completa in `../jacce-build/`. Consulta anche i [sorgenti del protocollo](protocol/), lo [script di aggiornamento](scripts/update-app.py) e il [simulatore](sim/).

## Guida illustrata

[Apri la guida illustrata](docs/guide.it.md) oppure vai direttamente a [Impostazioni](docs/guide.it.md#cerca-unimpostazione), [Attività](docs/guide.it.md#gestione-attività), [RSS](docs/guide.it.md#rss-e-atom) o [Backup e ripristino](docs/guide.it.md#backup-su-microsd).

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

Approfondimenti · [Hardware](docs/T-Deck-MAX.md) · [Energia](docs/energy.md) · [APN](docs/apn-directory.md) · [Tethering USB](docs/USB-LTE.md) · [Manutenzione modem](docs/baseband-cli.md) · [Formato del backup](docs/backup-format.md)

## Registrazione delle chiamate · Avvertenza legale

jacceOS consente di registrare le chiamate esclusivamente per finalità lecite. Le norme variano a seconda della giurisdizione e possono richiedere il consenso preventivo di tutti i partecipanti.

Prima di registrare una conversazione, verifica le leggi applicabili e ottieni tutti i consensi necessari.

La registrazione è disabilitata per impostazione predefinita. Le registrazioni restano sul dispositivo e non vengono mai trasmesse agli sviluppatori.

jacceOS non è destinato all’intercettazione non autorizzata, alla sorveglianza occulta o al monitoraggio illecito di terzi.

Sei responsabile dell’uso, della conservazione, della protezione e della divulgazione delle registrazioni.

> Il modem può conservare audio temporaneo in chiaro dopo un reset. Le esportazioni sulla scheda sono leggibili da chi ha accesso alla microSD.

## Uso della radio e protezione dei dati

Verifica le frequenze, le potenze e i tempi di trasmissione consentiti nella tua zona. Collega l’antenna adatta prima di trasmettere. Proteggi le copie della flash e i file esportati. Conserva il codice usato per ogni backup cifrato separatamente dal file.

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
