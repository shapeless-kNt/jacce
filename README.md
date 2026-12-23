[**Italiano**](README.md) · [English](README.en.md) · [Español](README.es.md) &nbsp; · &nbsp; [Guida illustrata](#guida-illustrata) · [Installazione e configurazione USB](#aggiornamento-da-usb) · [Scarica jacceOS](#scarica-jacceos) · [Compilazione](#compilazione)

![jacceOS 0.5c per T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5c.svg)

# jacce · jacceOS 0.5c

**jacce** è un fork indipendente di [Bothy](https://github.com/Metro-Olografix/bothy) per **LILYGO T-Deck MAX**. Il suo sistema operativo, **jacceOS**, permette di scambiare messaggi e note vocali tramite Reticulum e LXMF, partecipare alle stanze RRC e gestire chiamate, SMS e dati LTE con il modem A7682E. Puoi scrivere con la tastiera fisica o sullo schermo a inchiostro elettronico. L’interfaccia è disponibile in italiano, inglese e spagnolo.

> [!CAUTION]
> **In emergenza non affidarti soltanto a jacceOS.** Tieni a portata di mano un telefono funzionante. Le chiamate di emergenza e gli avvisi SOS non sono stati verificati dall’inizio alla fine su hardware reale. In modalità Archivio la telefonia è sospesa. **Non fare chiamate di prova al [112](https://digital-strategy.ec.europa.eu/it/policies/112).**

[![Installa e configura jacce via USB](web/configure-it.svg)](https://shapeless-knt.github.io/jacce/#it)

[Novità della 0.5c](release/NOTES.md#italiano) · [Apri la guida in un’unica pagina](docs/guide.it.md)

| Avvio | Home | Stanze RRC | Info |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/it/boot.png" width="174" alt="Avvio"> | <img src="docs/screens/it/home.png" width="174" alt="Home"> | <img src="docs/screens/it/ux-rooms.png" width="174" alt="Stanze RRC"> | <img src="docs/screens/it/about.png" width="174" alt="Info"> |

## Primi passi con la 0.5c

| Cosa vuoi fare? | Sul T-Deck MAX |
| :--- | :--- |
| [Aggiornare](#aggiornamento-da-usb) | Per aggiornare un MAX compatibile scegli **App** a `0x10000`. Verifica prima le partizioni e salva il backup. |
| [Installare](#scarica-jacceos) | Per la prima installazione usa **Full** a `0x0`. Sovrascrive le impostazioni NVS e l’app. Salva un backup completo prima di scrivere. |
| [USB](https://shapeless-knt.github.io/jacce/#it) | Il blocco chiude la configurazione dal browser. La modalità USB scelta resta attiva fino a quando scolleghi il cavo o viene a mancare l’alimentazione USB. |
| [RRC](docs/guide.it.md#4-stanze-rrc-e-chat-di-prossimità) | Con la freccia in giù vai all’ultimo messaggio e segni come letta tutta la cronologia della stanza fino a quel punto. Le risposte di registrazione restano in **Altro → Risposte hub**. La riconnessione non aggiunge avvisi sulla cronologia locale alla chat. |

**BitchX · IRC** &nbsp; / &nbsp; **BitchR · RRC** &nbsp; · &nbsp; Due client da tastiera. Apri il capitolo 4 per i primi comandi.

## Da Pescara all’Appennino

[Metro Olografix](https://olografix.org/) è un’associazione di cultura hacker fondata a Pescara nel 1994. All’epoca, per scambiarsi messaggi si poteva chiamare con un modem una BBS gestita da persone della propria città. Oggi, per contribuire a una rete locale, si può mettere un nodo radio sul tetto e collegare due versanti di una valle.

Da questa esperienza nasce [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/), un progetto per mantenere le comunità in contatto anche dove manca la copertura o si interrompono i collegamenti ordinari. Le sperimentazioni con LoRa a 868 MHz interessano Pescara, Chieti, la costa adriatica e l’entroterra aquilano. Accanto alla rete Meshtastic, l’associazione sperimenta [Reticulum](https://reticulum.network/). Sono reti distinte, con protocolli diversi anche quando condividono la stessa tecnologia radio.

È su questa rete Reticulum che Michelangelo ha sviluppato [Bothy](https://github.com/Metro-Olografix/bothy), da cui deriva jacce. La base tecnica viene da [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) e dalle implementazioni di Reticulum e [LXMF](https://github.com/markqvist/LXMF) di Mark Qvist. Con LoRa si può raggiungere un altro nodo compatibile senza un operatore telefonico, se esiste un percorso radio. Con Wi-Fi o LTE si può entrare nella stessa rete tramite un’interfaccia TCP. Le stanze di gruppo richiedono un servizio RRC raggiungibile, come [rrcd](https://github.com/Metro-Olografix/rrcd).

## Dal bothy allo jacce

Nelle Highlands scozzesi, un *bothy* è un riparo spartano, spesso un vecchio edificio rurale in pietra. Molti di questi rifugi, un tempo usati da pastori e lavoratori delle tenute, rimangono aperti gratuitamente a chi attraversa la montagna. Di solito mancano elettricità e acqua corrente. Chi passa trova un tetto e lascia il posto in ordine per il prossimo viandante. È l’immagine che ha dato il nome a Bothy.

Sui pascoli alti dell’Abruzzo aquilano, durante l’estate i pastori avevano bisogno di un posto dove raccogliere il gregge la notte, dormire e lavorare il latte. Lo **stazzo** poteva comprendere un recinto e una capanna, costruiti con la pietra disponibile sul posto. Lungo i percorsi della transumanza questi luoghi tornavano a vivere a ogni stagione di pascolo.

Il nome **jacce** riprende la voce locale *iaccë*, attestata a Scanno, in provincia dell’Aquila, con il significato di «stazzo». La parola è rimasta sulla carta geografica nei nomi *Iaccë dë lla Rjéië* e *Iaccë dë lla Sparvèra*. La grafia del progetto rende con la j il suono della i iniziale. Il nome può indicare l’intero luogo della sosta pastorale, recinto compreso. Il legame con il rifugio scozzese è l’idea di una sosta in montagna, dove si può contare sulle risorse del posto e sul lavoro di chi è passato prima.

**Per approfondire** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, voci 78 e 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

## Da dove cominciare

Al primo avvio crea il tuo codice di sblocco. Sulla Home tocca **Apri app**. Dalla barra di stato puoi scegliere le radio da usare.

Sei in un rifugio senza Wi-Fi né segnale cellulare. Puoi ancora scrivere in una stanza RRC se la rete LoRa raggiunge l’hub. Quando torni in copertura Wi-Fi o LTE, jacceOS prova a raggiungere lo stesso hub tramite il nodo TCP configurato. La cronologia salvata rimane consultabile anche mentre il collegamento si ristabilisce.

| Attività | Da dove iniziare |
| --- | --- |
| [Primo avvio](docs/guide.it.md#1-primo-accesso-home-e-tastiere) | Crea il codice personale. Non esiste un PIN di fabbrica. |
| [Chiamate e SMS](docs/guide.it.md#lte-dai-controlli-rapidi) | Tocca la barra di stato e scegli **LTE voce** o **LTE v+d**. |
| [Messaggi diretti](docs/guide.it.md#3-messaggi-privati-e-nodo-lxmf) | Apri **Messaggi → LoRa → LXMF diretto**. |
| [Stanze RRC](docs/guide.it.md#collegarsi-a-chat-rrc) | Apri **Messaggi → LoRa → Chat RRC**, scegli l’hub ed entra in una stanza. |
| [Autonomia](docs/guide.it.md#profili-energetici) | Scegli **Impostazioni → Gestione energia → Profilo energetico → Massimo risparmio**. |

## Guida illustrata

Espandi un capitolo per leggere le istruzioni qui, oppure [apri la guida completa con indice](docs/guide.it.md) per cercare in tutte le sezioni.

[Primo avvio](docs/guide.it.md#avvio-di-jacceos) · [SMS e chiamate](docs/guide.it.md#cronologia-sms) · [LXMF](docs/guide.it.md#lxmf-diretto) · [Chat RRC](docs/guide.it.md#collegarsi-a-chat-rrc) · [Autonomia](docs/guide.it.md#profili-energetici) · [LTE](docs/guide.it.md#lte-dai-controlli-rapidi) · [Emergenze](docs/guide.it.md#limiti-delle-funzioni-sos)

Le immagini provengono dal simulatore e usano dati di esempio. Seleziona un’immagine per ingrandirla. Alcune etichette sono tradotte per la guida e possono differire leggermente dalla versione installata.

<!-- guide:start -->

### Comunicare

<details>
<summary><strong>01 · Primo accesso, Home e tastiere</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#1-primo-accesso-home-e-tastiere)

[Guida e lingue](docs/guide.it.md#guida-e-lingue) · [Avvio di jacceOS](docs/guide.it.md#avvio-di-jacceos) · [Home e scorciatoie](docs/guide.it.md#home-e-scorciatoie) · [Tastiera fisica e touch](docs/guide.it.md#tastiera-fisica-e-touch)

#### Guida e lingue

In **Impostazioni → Lingua** scegli italiano, inglese o spagnolo. Tocca **?** nella schermata o **Aiuto** nel menu di scelta. Le opzioni meno frequenti si trovano in **Avanzate**. Il [configuratore USB](https://shapeless-knt.github.io/jacce/#it) ha gli stessi tre selettori di lingua.

#### Avvio di jacceOS

Accendi il T-Deck MAX e attendi la schermata di blocco. Al primo accesso crea un codice personale. Dopo ogni riavvio ti servirà per tornare alla Home.

<img src="docs/screens/it/boot.png" width="202" alt="Avvio di jacceOS">

**Crea il codice**

Al primo avvio scegli un PIN di sei cifre o una frase più lunga. Usa da 6 a 64 caratteri ASCII stampabili, almeno due diversi, senza spazi iniziali o finali. Non esiste un PIN di fabbrica.

<img src="docs/screens/it/enroll.png" width="202" alt="Crea un codice">

**Schermata di blocco**

Controlla ora, data, batteria e stato delle radio senza aprire le app. Tocca `Sblocca` per inserire il codice o `Riposo` per lasciare sul display soltanto lo sfondo e il messaggio di riattivazione.

<img src="docs/screens/it/lockscreen.png" width="202" alt="Blocco e riposo"> <img src="docs/screens/it/lock-pin.png" width="202" alt="Sblocco con PIN">

**Dalla notifica alla chat**

Con il solo conteggio il nome e il testo restano privati. Con le anteprime puoi leggere una riga di SMS o LXMF. Tocca la scheda e inserisci il PIN per aprire il messaggio.

<img src="docs/screens/it/lock-count.png" width="196" alt="Solo conteggio"> <img src="docs/screens/it/lock-lxmf.png" width="196" alt="Anteprima LXMF">

**Sblocco**

Passa dal tastierino numerico alla tastiera completa con il pulsante in basso. Puoi anche scrivere con la tastiera fisica. Il comando di emergenza resta accessibile sullo schermo bloccato.

<img src="docs/screens/it/unlock-keyboard.png" width="196" alt="Sblocco con frase"> <img src="docs/screens/it/unlock.png" width="196" alt="Sblocco con codice">

**Verifica del codice**

Il primo sblocco dopo un riavvio può richiedere alcuni secondi. Ogni tentativo errato allunga l’attesa fino a cinque minuti. Il riavvio conserva il conteggio degli errori.

<img src="docs/screens/it/unlock-check.png" width="202" alt="Verifica del codice">

#### Home e scorciatoie

Sblocca il dispositivo e tocca **Apri app** sulla Home. In **Applicazioni** tocca un’icona o premi la lettera nel riquadro. Con `M` apri Messaggi, con `U` Utilità e con `S` Impostazioni. La freccia in alto a sinistra riporta al livello precedente.

<img src="docs/screens/it/home.png" width="196" alt="Avvio app"> <img src="docs/screens/it/apps.png" width="196" alt="Applicazioni e scorciatoie">

**Controlli rapidi**

Tocca la barra di stato per gestire modem LTE, Wi-Fi, LoRa, GNSS, Bluetooth, audio, luce della tastiera e inversione. Ogni tocco su LTE cambia modalità. L’icona SD indica lo stato della scheda. Regola il volume locale da 0 a 100% e la luce dello schermo da 0 a 3. La chiamata ha un volume separato.

<img src="docs/screens/it/quick-controls.png" width="202" alt="Controlli rapidi">

**Inversione dello schermo**

Con `Inverti` scambi il bianco e il nero su tutto il pannello a inchiostro elettronico. L’effetto si estende alla schermata di avvio, al tastierino del PIN e ai giochi.

<img src="docs/screens/it/inverted.png" width="202" alt="Inversione">

#### Tastiera fisica e touch

La tastiera a schermo lascia visibile il campo attivo. Sulla tastiera fisica usa `Shift` per le maiuscole e `SYM` o `Alt` per i simboli stampati. Premi il modificatore una volta o tienilo premuto. Con `SYM + MIC` scrivi zero.

<img src="docs/screens/it/keyboard.png" width="196" alt="Tastiera"> <img src="docs/screens/it/keyboard-shift.png" width="196" alt="Maiuscole">

**Numeri, segni e simboli**

Con `123` apri numeri e punteggiatura. Sfoglia le pagine dei simboli per parentesi, valute e frazioni. Le frecce spostano il cursore senza chiudere la tastiera.

<img src="docs/screens/it/keyboard-numbers.png" width="182" alt="Cifre e punteggiatura"> <img src="docs/screens/it/keyboard-symbols.png" width="182" alt="Simboli"> <img src="docs/screens/it/keyboard-more.png" width="182" alt="Altri caratteri">

**Lettere accentate**

Le pagine dedicate alle lettere accentate includono anche le maiuscole. Dopo aver scritto, nascondi la tastiera per controllare i campi del modulo prima di salvare.

<img src="docs/screens/it/keyboard-accents.png" width="196" alt="Accenti"> <img src="docs/screens/it/keyboard-capitals.png" width="196" alt="Accenti maiuscoli">

</details>

<details>
<summary><strong>02 · Telefono, contatti e SMS</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#2-telefono-contatti-e-sms)

[Cronologia SMS](docs/guide.it.md#cronologia-sms) · [Chiamate in vivavoce](docs/guide.it.md#chiamate-in-vivavoce) · [Rubrica condivisa](docs/guide.it.md#rubrica-condivisa) · [Nuovo SMS](docs/guide.it.md#nuovo-sms)

#### Cronologia SMS

Apri **Messaggi → SMS** e scegli una conversazione. Il MAX cerca gli SMS ricevuti e inviati nella memoria interna e sulla microSD, anche oltre le pagine più recenti. Per i nuovi SMS ricorda quali hai letto anche dopo un riavvio. I vecchi SMS privi di questa informazione risultano già letti. Servono i file originali e le chiavi per leggerli. Gli SMS eliminati o mai salvati non si possono recuperare.

#### Chiamate in vivavoce

Inserisci il numero con il prefisso internazionale e tocca `Chiama`. Per le chiamate ordinarie seleziona `LTE voce` o `LTE v+d`. Servono una SIM compatibile e la registrazione alla rete dell’operatore.

<img src="docs/screens/it/phone.png" width="202" alt="Composizione">

**Registro chiamate**

Apri `Recenti` per distinguere le chiamate ricevute, effettuate e perse. Ogni riga riporta l’ora o il giorno e, quando disponibile, la durata. Tocca una voce per riportare il numero nel tastierino.

<img src="docs/screens/it/recent-calls.png" width="202" alt="Chiamate recenti">

**Risposta e segreteria**

Il nome compare se il numero è in rubrica. Puoi rispondere, rifiutare o scegliere `Segreteria`. Quest’ultima azione rifiuta la chiamata e dipende dall’inoltro su occupato configurato con l’operatore.

<img src="docs/screens/it/incoming-call.png" width="202" alt="Chiamata in arrivo">

**Durante la chiamata**

Controlla il nome o il numero e la durata della chiamata. Usa `Muto` per disattivare il microfono, i pulsanti del volume per regolare il vivavoce e `Termina` per chiudere.

<img src="docs/screens/it/active-call.png" width="202" alt="Chiamata in corso">

**Toni DTMF**

Durante la chiamata apri `Tasti` per rispondere ai menu vocali automatici. Il tastierino invia cifre, asterisco e cancelletto. Puoi nasconderlo e tornare ai comandi della chiamata.

<img src="docs/screens/it/dtmf.png" width="202" alt="Tastierino DTMF durante la chiamata">

#### Rubrica condivisa

Con `Aggiungi` salva un nome e almeno un recapito. Puoi inserire un numero di telefono, un indirizzo LXMF di 32 cifre esadecimali o entrambi. Così un singolo contatto può essere raggiungibile anche fuori dalla rete cellulare.

<img src="docs/screens/it/contacts.png" width="196" alt="Rubrica"> <img src="docs/screens/it/new-contact.png" width="196" alt="Nuovo contatto">

**Scheda del contatto**

Usa i pulsanti accanto al recapito per avviare una chiamata, inviare un SMS o aprire una conversazione LXMF. Con `Modifica` puoi correggere nome, numero o destinazione mesh.

<img src="docs/screens/it/contact.png" width="202" alt="Azioni contatto">

**Scegli il canale**

In Messaggi, `X` apre gli SMS e `R` apre il menu LoRa per LXMF e RRC. Per uno scambio tra dispositivi vicini trovi Chat BT ed ESP-NOW. Ogni canale ha requisiti e garanzie di consegna diversi.

<img src="docs/screens/it/messaging.png" width="202" alt="Messaggi">

#### Nuovo SMS

Scegli una conversazione per riprenderla dall’ultimo messaggio oppure tocca `Nuovo`. Puoi digitare un numero o scegliere un contatto. Gli SMS ordinari sono leggibili dall’operatore.

<img src="docs/screens/it/sms.png" width="196" alt="Conversazioni SMS"> <img src="docs/screens/it/sms-new.png" width="196" alt="Nuovo SMS">

**Contatore degli SMS**

Il contatore tiene conto della codifica GSM-7 o UCS-2. Alcuni caratteri riducono lo spazio per segmento. jacceOS chiede conferma per un invio multiplo e consente fino a otto segmenti per volta.

<img src="docs/screens/it/sms-thread.png" width="202" alt="SMS con Bob">

**Dal messaggio alla rubrica**

Apri `Info` per controllare chi ha inviato il messaggio. Puoi richiamare il numero, aprire la scheda esistente o salvare il mittente con un nome riconoscibile.

<img src="docs/screens/it/sms-info.png" width="196" alt="Informazioni SMS"> <img src="docs/screens/it/sms-add.png" width="196" alt="Aggiungi numero ai contatti">

</details>

<details>
<summary><strong>03 · Messaggi privati e nodo LXMF</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#3-messaggi-privati-e-nodo-lxmf)

**Messaggi → LoRa**

Da qui apri i messaggi diretti, le stanze RRC e il pannello del nodo. Reticulum può usare LoRa senza SIM né Internet oppure un collegamento IP configurato. La destinazione deve essere raggiungibile attraverso la rete scelta.

<img src="docs/screens/it/lora-messages.png" width="202" alt="Messaggi LoRa"> <img src="docs/screens/it/ux-lora.png" width="202" alt="Conversazioni LoRa">

**Nome LXMF**

Scegli il nome da includere negli annunci LXMF oppure lascia il campo vuoto per usare quello del dispositivo. Per identificare con certezza un contatto confronta l’indirizzo completo attraverso un canale fidato.

<img src="docs/screens/it/lxmf-name.png" width="202" alt="Nome LXMF">

#### LXMF diretto

Le conversazioni mostrano mittente, ora, anteprima e messaggi da leggere. Apri **Nodo LXMF** per controllare la rete e tocca **Annuncia** per segnalare la tua presenza sulle interfacce attive.

<img src="docs/screens/it/lxmf.png" width="202" alt="Conversazioni LXMF">

**Scegli il destinatario**

Con `Nuovo` trovi sia la rubrica sia i nodi ascoltati sulla mesh. Gli indirizzi abbreviati aiutano a distinguere i nomi uguali. Il conteggio degli hop indica i passaggi del percorso radio.

<img src="docs/screens/it/lxmf-new.png" width="196" alt="Nuovo messaggio LXMF"> <img src="docs/screens/it/lxmf-heard.png" width="196" alt="Destinatari sulla mesh">

**Conversazione e consegna**

Scrivi il testo e tocca la freccia per inviarlo. Ogni fumetto riporta l’ora e i dati disponibili sul trasporto o sulla consegna. Se manca un collegamento, i messaggi in coda devono attendere una via disponibile.

<img src="docs/screens/it/lxmf-thread.png" width="202" alt="Messaggio e audio LXMF">

**Note vocali LXMF**

Usa l’icona audio accanto al testo o il tasto `MIC` per registrare fino a 15 secondi. jacceOS comprime l’audio con Codec2. Scegli se inviare o scartare. Tocca il messaggio vocale ricevuto per ascoltarlo. Sono brevi registrazioni, senza una chiamata in diretta.

<img src="docs/screens/it/keyboard-chat.png" width="196" alt="Tastiera in conversazione"> <img src="docs/screens/it/lxmf-voice.png" width="196" alt="Nota vocale pronta per l’invio">

**Indirizzo e riservatezza**

In `Info` trovi l’indirizzo LXMF completo e puoi salvarlo in rubrica. Reticulum cifra il contenuto da un’estremità all’altra. Se è disponibile un nodo di propagazione, può conservare il messaggio cifrato per un destinatario offline.

<img src="docs/screens/it/lxmf-info.png" width="196" alt="Dettagli LXMF"> <img src="docs/screens/it/lxmf-add.png" width="196" alt="Aggiungi destinazione ai contatti">

#### Pannello del nodo

Controlla l’ultimo annuncio, le interfacce e la sincronizzazione con il nodo di propagazione. Puoi inviare un altro annuncio, avviare una sincronizzazione e vedere quanti nodi e percorsi sono noti.

<img src="docs/screens/it/lxmf-node.png" width="202" alt="Nodo LXMF">

**Nodi ascoltati**

Per ogni annuncio puoi leggere tempo trascorso, hop e, quando disponibili, potenza ricevuta in dBm e rapporto segnale/rumore. `PN` identifica un nodo di propagazione. Tocca una destinazione per esaminarla o salvarla.

<img src="docs/screens/it/lxmf-peers.png" width="202" alt="Nodi ascoltati">

**Interfacce di rete**

Leggi frequenza, larghezza di banda e stato della radio. Confronta gli stati di Wi-Fi, LTE e nodo TCP per capire se Reticulum ha una via IP oltre alla radio.

<img src="docs/screens/it/interfaces.png" width="202" alt="Interfacce">

</details>

<details>
<summary><strong>04 · Stanze RRC e chat di prossimità</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#4-stanze-rrc-e-chat-di-prossimità)

[Collegarsi a Chat RRC](docs/guide.it.md#collegarsi-a-chat-rrc) · [Comandi e risposte dell’hub](docs/guide.it.md#comandi-e-risposte-dellhub) · [Dove riprendere la lettura](docs/guide.it.md#dove-riprendere-la-lettura) · [Scopri un hub RRC](docs/guide.it.md#scopri-un-hub-rrc) · [Bluetooth Low Energy](docs/guide.it.md#bluetooth-low-energy) · [Accedi a ESP-NOW](docs/guide.it.md#accedi-a-esp-now)

#### Collegarsi a Chat RRC

1. In **Messaggi → LoRa → Chat RRC** scegli un hub annunciato o inserisci la destinazione del servizio RRC di 32 cifre esadecimali fornita dal gestore. Se usi TCP, imposta anche host e porta in **Connessioni → Reticulum → Reticulum su IP**.
2. Entra nelle stanze che vuoi seguire. Il MAX cerca il servizio salvato di norma prima via Wi-Fi, poi via LTE e infine via LoRa. Rispetta le radio abilitate, la priorità IP scelta, i dati disattivati e il silenzio radio.
3. Dopo un riavvio o un’interruzione, il MAX prova a ristabilire il collegamento e rientra nelle stanze salvate appena possibile. I tempi tra i tentativi dipendono dal profilo energetico. La consegna richiede un percorso e un servizio raggiungibile.

**Esci** rimuove una stanza dal ripristino automatico. **Disconnetti** lo sospende per l’intera sessione. Una sessione RRC via TCP può mantenere attivi i dati LTE anche con **Su richiesta** e lo schermo bloccato.

#### Comandi e risposte dell’hub

In **Messaggi → LoRa → Chat RRC** apri una stanza e scegli **Altro → Comandi**, oppure scrivi `/help` e premi Invio. Scegli `/who` per chiedere all’hub chi è nella stanza.

<img src="docs/screens/it/commands-menu.png" width="196" alt="Menu dei comandi della stanza RRC"> <img src="docs/screens/it/commands-who.png" width="196" alt="Risposta dell’hub alla richiesta /who">

In **Altro → Risposte hub** puoi scorrere tutte le parti della risposta e leggere eventuali errori. L’hub può riservare `/who` agli operatori. **Membri noti** mostra le persone che il MAX ha già visto nella stanza. La loro presenza attuale resta da verificare.

#### Dove riprendere la lettura

In **Messaggi → LoRa** trovi due contatori separati per **LXMF diretto** e **Chat RRC**. Apri **Chat RRC** e scegli la stanza con il numero accanto al nome. L’etichetta **Da leggere** indica da dove riprendere la lettura.

<img src="docs/screens/it/lora-messages.png" width="182" alt="Menu LoRa con i conteggi di LXMF e RRC"> <img src="docs/screens/it/ux-rooms.png" width="182" alt="Elenco delle stanze con i messaggi da leggere"> <img src="docs/screens/it/ux-room.png" width="182" alt="Cronologia con l’indicatore Da leggere">

Il MAX apre la cronologia salvata nella memoria interna anche durante la riconnessione. Il conteggio scende quando i messaggi sono visibili sullo schermo sbloccato. Se salti una pagina, i suoi messaggi restano da leggere. Con la freccia in giù vai all’ultimo messaggio e segni come letta tutta la cronologia della stanza fino a quel punto. Le risposte di registrazione restano in **Altro → Risposte hub**. La riconnessione non aggiunge avvisi sulla cronologia locale alla chat.

Per sfogliare la cronologia usa **Messaggi precedenti** in alto e **Messaggi successivi** in basso. Se compare **Cronologia non disponibile**, tocca **Riprova**. La stanza mostra i messaggi ricevuti e salvati dal MAX. Quelli inviati durante un’interruzione possono mancare.

Negli **SMS** e in **LXMF diretto** puoi sfogliare le conversazioni con gli stessi comandi. Per leggere un testo LXMF lungo tocca **Messaggio completo**, poi **Parte successiva** o **Parte precedente**.

#### Scopri un hub RRC

Scegli un hub annunciato sulla mesh. L’elenco indica il trasporto, il numero di hop e gli hub già salvati. Tocca una voce per connetterti, salvarla o rimuoverla dai preferiti.

<img src="docs/screens/it/rrc-usb.png" width="202" alt="Chat RRC">

**Connessione per indirizzo**

Se l’hub non appare, chiedi al gestore la destinazione del servizio RRC di 32 cifre esadecimali. L’host e la porta del nodo TCP si configurano a parte in Reticulum su IP.

<img src="docs/screens/it/rrc-usb-address.png" width="202" alt="Indirizzo hub">

**Nickname e connessione**

Imposta il nome che vedranno in stanza. Il pannello dell’hub permette di cambiare destinazione o disconnettersi. Disconnettersi interrompe la partecipazione alle stanze fino alla connessione successiva.

<img src="docs/screens/it/rrc-hub.png" width="196" alt="Hub"> <img src="docs/screens/it/rrc-nickname.png" width="196" alt="Nickname">

**Elenco delle stanze**

Dopo la connessione, aggiorna `Tutte le stanze` per chiedere l’elenco all’hub. Nelle tue stanze trovi le conversazioni e i conteggi dei messaggi da leggere. Considera ogni testo visibile agli altri partecipanti e al gestore dell’hub.

<img src="docs/screens/it/rrc-rooms.png" width="196" alt="Stanze"> <img src="docs/screens/it/rrc-connected.png" width="196" alt="Stanze dell’hub RRC">

**Entra, scrivi, esci**

Puoi entrare per nome anche senza elenco. Se il nome è nuovo, l’hub potrebbe creare la stanza. Rispetta il limite in byte indicato dall’hub. Uscendo conservi i messaggi locali. Cancellarli qui lascia intatte le copie degli altri.

<img src="docs/screens/it/rrc-join.png" width="196" alt="Entra in una stanza"> <img src="docs/screens/it/rrc-chat.png" width="196" alt="Conversazione nella stanza #rrc">

#### Bluetooth Low Energy

In Connessioni trovi il comando BLE e l’accesso a Chat BT. La funzione è dedicata allo scambio di dati. Cuffie e microfoni Bluetooth non sono supportati.

<img src="docs/screens/it/bluetooth.png" width="202" alt="Bluetooth">

**Chat BT sperimentale**

L’interfaccia prevede un nome personalizzato, la ricerca di un dispositivo vicino e il confronto di un codice a sei cifre. Accetta l’abbinamento solo se i codici coincidono. Uscire o bloccare chiude la sessione.

<img src="docs/screens/it/bluetooth-chat.png" width="196" alt="Chat BT"> <img src="docs/screens/it/bluetooth-name.png" width="196" alt="Nome Chat BT">

**Abbinamento e file BLE**

Il simulatore mostra l’abbinamento, la chat e la selezione dei file. Il protocollo prevede testi fino a 120 byte, secondo il collegamento, e file fino a 4 KiB tra due dispositivi. Sulla scheda usa `/jacce/bt-outbox/` per gli invii e `/jacce/bt-inbox/` per i file accettati.

<img src="docs/screens/it/bluetooth-pair.png" width="182" alt="Verifica codice Bluetooth"> <img src="docs/screens/it/bluetooth-conversation.png" width="182" alt="Chat BT con dispositivo associato"> <img src="docs/screens/it/bluetooth-files.png" width="182" alt="Invio file via Bluetooth">

#### Accedi a ESP-NOW

Attiva il Wi-Fi su dispositivi compatibili e usa lo stesso canale radio. Scegli un nome e inserisci la stessa chiave casuale di 128 bit, scritta con 32 cifre esadecimali. Puoi comunicare senza accesso a Internet.

<img src="docs/screens/it/esp-now.png" width="182" alt="Abilita ESP-NOW"> <img src="docs/screens/it/esp-now-name.png" width="182" alt="Nome ESP-NOW"> <img src="docs/screens/it/esp-now-key.png" width="182" alt="Chiave della stanza">

**Stanza ESP-NOW**

Invia fino a 160 byte per messaggio. Chi conosce la chiave può scrivere con qualsiasi nome. La stanza conserva in memoria fino a 12 righe e le cancella quando esci. Non ci sono inoltro tra nodi o ricevute di consegna.

<img src="docs/screens/it/esp-now-chat.png" width="202" alt="Stanza ESP-NOW">

#### BitchX · IRC   /   BitchR · RRC

Per IRC apri **BitchX**. Con `/server +irc.example.org 6697 fox` scegli TLS. Sostituisci il server e il nickname con i tuoi, poi entra con `/join #radio`. Usa `/help` per esplorare i comandi.

Per RRC apri **BitchR**, scegli un hub e una stanza. Con `/window 1` torni all’hub, con `/queue` controlli gli invii in attesa.

| BitchX · IRC | Comando IRC | BitchR · RRC | Stanza RRC |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/it/bitchx.png" width="174" alt="BitchX · IRC"> | <img src="docs/screens/it/bitchx-input.png" width="174" alt="Comando IRC"> | <img src="docs/screens/it/bitchr.png" width="174" alt="BitchR · RRC"> | <img src="docs/screens/it/bitchr-chat.png" width="174" alt="Stanza RRC"> |

</details>

### App e strumenti

<details>
<summary><strong>05 · Utilità, sveglie e agenda</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#5-utilità-sveglie-e-agenda)

[Otto sveglie indipendenti](docs/guide.it.md#otto-sveglie-indipendenti) · [Naviga nel calendario](docs/guide.it.md#naviga-nel-calendario) · [Note di testo](docs/guide.it.md#note-di-testo)

**Utilità**

Dalla Home premi `U`. Nella griglia trovi la calcolatrice, l’agenda, le note, le mappe, il lettore di feed e la sveglia. Le lettere accanto alle icone funzionano anche dentro questo menu.

<img src="docs/screens/it/utilities.png" width="202" alt="Utilità">

#### Otto sveglie indipendenti

Verifica data, ora locale e fuso prima di salvare una sveglia. Imposta ora e minuti, scegli una sola volta o ogni giorno e seleziona una delle tre melodie interne. Tocca una sveglia salvata per modificarla, disattivarla o eliminarla.

<img src="docs/screens/it/alarms.png" width="196" alt="Sveglie"> <img src="docs/screens/it/alarm.png" width="196" alt="Configurazione della sveglia">

**Suoneria dalla scheda**

Apri `Suoneria` → `File audio` e scegli un MP3 o un WAV PCM compatibile sulla microSD. Scegli una suoneria di riserva per quando la scheda è assente o il brano non parte.

<img src="docs/screens/it/alarm-file.png" width="182" alt="Suoneria da microSD"> <img src="docs/screens/it/alarm-audio.png" width="182" alt="Scegli suoneria da microSD"> <img src="docs/screens/it/alarm-custom.png" width="182" alt="Suoneria personalizzata e melodia di riserva">

**Rinvio e arresto**

Rinvia di nove minuti o ferma la sveglia. Anche in blocco o riposo può interrompere audio, registrazioni e SSH, superare il muto e portare temporaneamente il volume almeno al 75%. Durante una chiamata vibra se la vibrazione è attiva. A dispositivo spento non suona. Verifica prima il risveglio sul tuo esemplare.

<img src="docs/screens/it/alarm-ringing.png" width="202" alt="Sveglia e rinvio">

**Calcolatrice scientifica**

Inserisci un’espressione con parentesi e potenze. Apri `SCI` per radici, logaritmi, costanti e funzioni trigonometriche. Passa da gradi a radianti con `DEG` o `RAD`. In gradi, `sin(30)+2^3` dà 8,5.

<img src="docs/screens/it/calculator.png" width="196" alt="Calcolatrice"> <img src="docs/screens/it/calculator-expression.png" width="196" alt="Espressioni e trigonometria">

#### Naviga nel calendario

La settimana inizia il lunedì. Usa le frecce per cambiare mese e `-1 anno` o `+1 anno` per cambiare anno. Tocca il nome del mese per scegliere direttamente mese e anno, oppure `Oggi` per tornare alla data corrente.

<img src="docs/screens/it/calendar.png" width="196" alt="Calendario"> <img src="docs/screens/it/calendar-jump.png" width="196" alt="Vai ad anno e mese">

**Evento e attività collegata**

Tocca un giorno per salvare un evento locale fino a 96 caratteri. Puoi registrarne uno per data. Spunta `Mostra anche in Attività` per ritrovarlo nell’elenco con la sua data. Completandolo aggiorni lo stesso evento senza creare duplicati.

<img src="docs/screens/it/calendar-event.png" width="196" alt="Evento collegato alle attività"> <img src="docs/screens/it/calendar-tasks.png" width="196" alt="Attività collegate al calendario">

**Attività indipendenti**

In Attività tocca `Nuovo` per aggiungere un impegno senza scadenza. Puoi salvare fino a 64 attività di 120 caratteri ciascuna. Spunta la casella per completare un’attività. Tocca il testo per modificarla o scegli `Elimina` nella schermata di modifica.

<img src="docs/screens/it/task-editor.png" width="196" alt="Aggiungi attività"> <img src="docs/screens/it/task-list.png" width="196" alt="Elenco attività">

#### Note di testo

Puoi salvare fino a 64 note locali di 120 caratteri ciascuna. Tocca una nota per modificarla. Apri `Note vocali` in cima all’elenco per registrare o riascoltare un messaggio.

<img src="docs/screens/it/notes.png" width="196" alt="Note"> <img src="docs/screens/it/note-editor.png" width="196" alt="Scrivi nota">

**Registrazioni locali**

Inserisci la microSD, autorizza il microfono e tocca `Registra`. Il registratore salva fino a cinque minuti in WAV PCM mono a 8 kHz in `/Voice/`. Riascolta i file dall’elenco anche con il microfono disattivato. Queste note restano separate dai messaggi LXMF.

<img src="docs/screens/it/voice-notes.png" width="196" alt="Note vocali"> <img src="docs/screens/it/voice-notes-sd.png" width="196" alt="Note vocali senza scheda">

</details>

<details>
<summary><strong>06 · Mappe, feed, musica e lettura</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#6-mappe-feed-musica-e-lettura)

[Carte offline](docs/guide.it.md#carte-offline) · [Media](docs/guide.it.md#media) · [Biblioteca](docs/guide.it.md#biblioteca)

**Posizione locale**

In Utilità → Navigazione attiva `GNSS`, poi `GPS locale` per la sessione. Latitudine e longitudine appaiono appena il ricevitore rileva la posizione. Puoi consultare le carte sulla microSD anche senza ricezione satellitare.

<img src="docs/screens/it/navigation.png" width="196" alt="Navigazione e GPS"> <img src="docs/screens/it/gps.png" width="196" alt="Coordinate GPS">

#### Carte offline

Apri una carta monocromatica PBM P4 fino a 224 × 240 pixel. Per mostrare la posizione usa una carta equirettangolare con il nord in alto. Affianca a `carta.pbm` il file `carta.pbm.bounds` con quattro valori in gradi decimali separati da spazi, nell’ordine ovest, sud, est, nord.

<img src="docs/screens/it/map.png" width="196" alt="Mappa PBM"> <img src="docs/screens/it/gps-map.png" width="196" alt="Posizione sulla mappa">

**Lettore RSS e Atom**

Salva l’URL diretto di un feed tra i preferiti. Toccalo per scaricare gli aggiornamenti via Wi-Fi o LTE. Seleziona un titolo per leggere sintesi e collegamento. Il lettore gestisce fino a 16 preferiti e 32 voci per feed.

<img src="docs/screens/it/rss.png" width="196" alt="Lettore RSS e Atom"> <img src="docs/screens/it/rss-add.png" width="196" alt="Aggiungi feed">

#### Media

Dalla Home premi `E`. Nel menu usa `P` per il lettore della microSD, `S` per la radio in rete o `L` per la biblioteca. Solo la radio web richiede una connessione IP.

<img src="docs/screens/it/media.png" width="202" alt="Media">

**Lettore musicale**

Sfoglia le cartelle, apri un brano e tocca `Riproduci`. Il lettore supporta MP3 e WAV PCM a 16 bit, mono o stereo, da 8 a 48 kHz. Puoi arrestare il brano dalla stessa schermata.

<img src="docs/screens/it/player.png" width="196" alt="Brani sulla scheda"> <img src="docs/screens/it/playback.png" width="196" alt="Riproduzione locale">

**Radio web**

Salva l’URL HTTP o HTTPS diretto di un flusso MP3. Se un indirizzo apre la pagina dell’emittente, cerca quello del flusso audio. Reindirizzamenti, playlist, AAC e HLS non sono supportati.

<img src="docs/screens/it/radio.png" width="196" alt="Radio web"> <img src="docs/screens/it/radio-add.png" width="196" alt="Aggiungi radio">

**Stazioni e informazioni sul brano**

Conserva fino a 16 stazioni preferite. Se l’emittente invia metadati ICY, durante l’ascolto puoi vedere titolo, stazione e bitrate. Il contatore indica i byte ricevuti nella sessione corrente.

<img src="docs/screens/it/radio-favorites.png" width="196" alt="Preferiti radio"> <img src="docs/screens/it/radio-playing.png" width="196" alt="Metadati ICY">

#### Biblioteca

Leggi pagine di testo, Markdown sorgente, CSV, log e immagini PBM. Negli archivi ZIP ed EPUB puoi aprire piccoli file TXT, HTML o XHTML come testo, fino a 8 KiB. Per i PDF prepara prima le pagine sul computer con [`scripts/prepare-document.py`](scripts/prepare-document.py).

<img src="docs/screens/it/library.png" width="196" alt="Biblioteca"> <img src="docs/screens/it/reader.png" width="196" alt="Lettura">

</details>

<details>
<summary><strong>07 · File, movimento, PING, TRACEROUTE e SSH</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#7-file-movimento-ping-traceroute-e-ssh)

[Strumenti e radio web](docs/guide.it.md#strumenti-e-radio-web) · [PING](docs/guide.it.md#ping) · [Le unità del MAX](docs/guide.it.md#le-unità-del-max) · [Contapassi](docs/guide.it.md#contapassi) · [Accesso SSH-2](docs/guide.it.md#accesso-ssh-2)

#### Strumenti e radio web

- **PING** misura la latenza verso un host con cinque richieste ICMP. Mostra le risposte ricevute, la perdita di pacchetti e i tempi minimo, medio e massimo.
- **TRACEROUTE** mostra il percorso verso una destinazione IPv4, con l’indirizzo e il tempo di risposta di ogni nodo che risponde, fino a 30 salti.
- Apri **Media → Radio web** per ascoltare una stazione. Per aggiungerne una, segui la procedura in [Media](docs/guide.it.md#media).

Apri **Strumenti** e premi **P** per PING o **T** per TRACEROUTE. Entrambe le app usano la connessione Wi-Fi o LTE attiva.

<img src="docs/screens/it/tools.png" width="158" alt="Strumenti"> <img src="docs/screens/it/ping.png" width="158" alt="PING"> <img src="docs/screens/it/traceroute.png" width="158" alt="TRACEROUTE"> <img src="docs/screens/it/stream-icy.png" width="158" alt="Radio web">

#### PING

Inserisci un nome host o un indirizzo IPv4 e tocca `Avvia`. Ogni riga indica il tempo di andata e ritorno in millisecondi. RX/TX confronta le risposte ricevute con le richieste inviate.

<img src="docs/screens/it/ping.png" width="202" alt="PING">

**TRACEROUTE**

Inserisci la destinazione e avvia la prova. Un asterisco indica un salto senza risposta entro il tempo previsto. Il percorso può proseguire anche dopo un asterisco. Il simbolo `!` indica una destinazione irraggiungibile.

<img src="docs/screens/it/traceroute.png" width="202" alt="TRACEROUTE">

#### Le unità del MAX

Apri Strumenti → File e tocca `Unità` per passare da microSD a Interna. L’elenco mostra fino a 24 voci per pagina. Tocca una cartella per aprirla e `Cartella superiore` per risalire di un livello.

<img src="docs/screens/it/tools.png" width="196" alt="Strumenti"> <img src="docs/screens/it/files.png" width="196" alt="File">

**Nuova cartella**

Entra nella posizione desiderata, scegli `Nuova cartella` e scrivi il nome. Puoi così tenere separati registrazioni, testi e carte senza collegare la scheda a un computer.

<img src="docs/screens/it/new-folder.png" width="202" alt="Crea cartella">

**Anteprima ed eliminazione**

Apri un documento per leggerne l’anteprima. Tocca `Avanzate` per rinominare, copiare o eliminare il file. Per eliminarlo occorre confermare. La cartella riservata `/jacce/` resta fuori dal gestore file.

<img src="docs/screens/it/file-actions.png" width="196" alt="Azioni sui file"> <img src="docs/screens/it/file-preview.png" width="196" alt="Anteprima testo">

**Estrai da un archivio**

La Biblioteca elenca i file del pacchetto. Per estrarli usa Strumenti → File. Scegli una voce ZIP o EPUB fino a 8 KiB, senza compressione o con Deflate. Indica un percorso libero per il file da estrarre. Gli archivi cifrati e ZIP64 non sono supportati.

<img src="docs/screens/it/archive.png" width="202" alt="Contenuto di un archivio ZIP">

**Rinomina, sposta e copia**

Usa `Rinomina` per cambiare il nome o spostare il file sulla stessa unità. Per passare da un’unità all’altra scegli `Copia`. Inizia il percorso con `/` per la microSD o `int:/` per la memoria interna. Scegli un nome libero e verifica la copia prima di eliminare l’originale.

<img src="docs/screens/it/rename.png" width="196" alt="Rinomina"> <img src="docs/screens/it/copy.png" width="196" alt="Copia">

#### Contapassi

Scegli un obiettivo fra 1.000 e 20.000 passi. Puoi fermare e riavviare il conteggio senza perdere il totale. In `Avanzate` trovi il comando per azzerarlo.

<img src="docs/screens/it/steps.png" width="202" alt="Contapassi">

**Risveglio con il movimento**

Il risveglio con un movimento funziona anche a conteggio fermo. Per gli avvisi di caduta imposta prima un destinatario SMS o LXMF in Impostazioni → Avvisi e SOS → Emergenza. Torna in Contapassi → Avanzate, tocca `Rileva cadute` e conferma.

<img src="docs/screens/it/motion.png" width="202" alt="Risveglio e cadute">

#### Accesso SSH-2

Inserisci host, utente e password. Per cambiare la porta 22 apri `Avanzate`. Verifica l’impronta SHA256 della chiave host con una fonte fidata prima di inserirla. Se l’impronta è diversa, MAX si ferma prima di inviare la password. Chiarisci la differenza con chi gestisce il server prima di riprovare.

<img src="docs/screens/it/ssh.png" width="196" alt="Connessione SSH"> <img src="docs/screens/it/ssh-fingerprint.png" width="196" alt="Impronta host">

**Terminale a righe**

Invia una riga per volta, leggi le risposte e usa `Interrompi` per inviare Ctrl+C. `Chiudi`, il blocco, una chiamata o una sveglia possono terminare la sessione. Il client usa l’autenticazione con password e non offre SFTP o un terminale grafico.

<img src="docs/screens/it/ssh-terminal.png" width="202" alt="Terminale">

</details>

<details>
<summary><strong>08 · Giochi e classifiche</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#8-giochi-e-classifiche)

#### Sala giochi

Apri Giochi e scegli un titolo. Durante la partita `B` attiva o disattiva la musica e `M` gli effetti sonori. La barra spaziatrice mette in pausa e riprende la partita.

<img src="docs/screens/it/games.png" width="202" alt="Giochi">

**Trail**

Usa `W A S D` per cambiare direzione e raccogliere i segnali. Ogni raccolta allunga la scia e lascia meno spazio per la prossima curva. Evita bordi e incroci con la tua traccia.

<img src="docs/screens/it/trail.png" width="202" alt="Trail">

**Rebound**

Lancia la palla con `W` o Invio. Sposta la barra con `A` e `D` per rimandarla verso i bersagli. Tieni d’occhio le vite rimaste e usa `S` per una pausa.

<img src="docs/screens/it/rebound.png" width="202" alt="Rebound">

**Stack**

Sposta il pezzo con `A D`, ruotalo con `P L` e usa `S` per scendere di una casella o `W` per la caduta immediata. Con `O` o `H` metti un pezzo in riserva. Completa righe intere per liberare spazio.

<img src="docs/screens/it/stack.png" width="202" alt="Stack">

#### Pausa e uscita

Il tasto touch sinistro sospende il gioco e chiede conferma prima di uscire. Premi un tasto per continuare. Confermando l’uscita perdi la partita in corso.

<img src="docs/screens/it/pause.png" width="202" alt="Pausa">

**Record locali**

Ogni gioco conserva i dieci punteggi migliori. Se entri in classifica, firma il risultato con tre lettere o cifre prima di iniziare una nuova partita.

<img src="docs/screens/it/trail-scores.png" width="196" alt="Classifica Trail"> <img src="docs/screens/it/stack-scores.png" width="196" alt="Classifica Stack">

</details>

### Dispositivo e reti

<details>
<summary><strong>09 · Impostazioni, USB e autonomia</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#9-impostazioni-usb-e-autonomia)

[Profili energetici](docs/guide.it.md#profili-energetici) · [Scegliere la modalità USB](docs/guide.it.md#scegliere-la-modalità-usb) · [Installazione e aggiornamento dal browser](docs/guide.it.md#installazione-e-aggiornamento-dal-browser) · [Configurare il MAX dal browser](docs/guide.it.md#configurare-il-max-dal-browser) · [Trasferire file via USB](docs/guide.it.md#trasferire-file-via-usb) · [Cerca un’impostazione](docs/guide.it.md#cerca-unimpostazione) · [Fuso orario e GNSS](docs/guide.it.md#fuso-orario-e-gnss) · [Feedback e ripristino dei tasti](docs/guide.it.md#feedback-e-ripristino-dei-tasti) · [Autorizza la configurazione USB](docs/guide.it.md#autorizza-la-configurazione-usb) · [Illuminazione e pulizia del pannello](docs/guide.it.md#illuminazione-e-pulizia-del-pannello) · [Riavvio e spegnimento](docs/guide.it.md#riavvio-e-spegnimento)

#### Profili energetici

In **Impostazioni → Gestione energia → Profilo energetico** scegli **Massimo risparmio** per ridurre i controlli facoltativi e il lavoro in background con le radio selezionate. La CPU può scendere a 40 MHz quando il dispositivo è inattivo e le periferiche lo consentono. **Bilanciato** è il profilo predefinito. **Prestazioni** privilegia la rapidità di risposta.

Scegli **LTE dati** o **LTE v+d** per visualizzare **Gestione energia → Attività in background → Dati mobili**. Seleziona **Su richiesta** per collegarti quando serve. **Sempre attivo** consuma di più. Per le sole chiamate e gli SMS scegli **LTE voce** nei controlli rapidi. In **Gestione energia → Avanzate** controlla corrente e carica residua. Il registro su microSD ti permette di [confrontare i consumi sul tuo MAX](docs/energy.md). L’autonomia effettiva va misurata con la tua rete e le tue app.

In **Strumenti → Contapassi** tocca **Ferma conteggio** per conservare i passi già contati. Per spegnere del tutto il sensore, disattiva anche risveglio con movimento e rilevamento cadute in **Avanzate**. Questo disattiva anche gli avvisi automatici di caduta.

<img src="docs/screens/it/energy.png" width="158" alt="Gestione energia"> <img src="docs/screens/it/energy-profiles.png" width="158" alt="Profilo energetico"> <img src="docs/screens/it/steps-stopped.png" width="158" alt="Contapassi disattivato"> <img src="docs/screens/it/energy-help.png" width="158" alt="Aiuto">

#### Scegliere la modalità USB

<img src="docs/screens/it/usb-choice.png" width="196" alt="Solo ricarica, Seriale e Archivio"> <img src="docs/screens/it/usb-settings.png" width="196" alt="Modalità predefinita, attesa e accesso ai file">

Il MAX mostra la scelta quando rileva alimentazione sulla presa USB, anche con un semplice caricatore. Per ricaricare il dispositivo puoi lasciarlo bloccato. Per scambiare dati usa un computer fidato e un cavo dati.

In **Impostazioni → Dispositivo e tasti → Configurazione USB** puoi riaprire il menu con **Scegli modalità USB** e regolare le seguenti opzioni.

- In **Modalità predefinita**, per impostare **Seriale** o **Archivio** leggi l’avviso di sicurezza e conferma. Con il MAX sbloccato, il computer potrebbe ottenere accesso automatico alla porta o ai file allo scadere dell’attesa.
- Il valore iniziale di **Attesa USB** è 10 secondi. Scegli da 1 a 120 secondi oppure **0** per lasciare la scelta aperta senza conto alla rovescia e senza selezione automatica.
- In **Accesso ai file** puoi richiedere per **Archivio** il codice di sblocco o una password USB dedicata, oppure lasciare disattivata questa verifica aggiuntiva. Se attiva, serve anche allo scadere dell’attesa. Per cambiare la protezione serve il codice di sblocco. Scegli una password di 6–64 caratteri ASCII stampabili, senza spazi alle estremità e con almeno due caratteri diversi. La protezione dell’accesso non cifra i file.

**Se il MAX è bloccato, Seriale e Archivio richiedono lo sblocco con il PIN anche allo scadere dell’attesa.** Il blocco chiude la configurazione dal browser e lascia attiva la porta seriale già autorizzata. La sessione termina quando scolleghi il cavo o la porta smette di fornire alimentazione. Il [tethering LTE](docs/USB-LTE.md) e la [manutenzione del modem](docs/baseband-cli.md) si avviano separatamente dal MAX sbloccato.

Il bootloader nella ROM dell’ESP32-S3 funziona indipendentemente da jacceOS. Al reset il computer può rilevare brevemente una porta USB. Per entrare nel bootloader tieni premuto **BOOT**, premi e rilascia **RESET**, poi rilascia **BOOT**.

#### Installazione e aggiornamento dal browser

1. Apri la [pagina USB](https://shapeless-knt.github.io/jacce/#it) da un computer fidato con un browser che supporta Web Serial. Premi **Installa o aggiorna**. Verifica fisicamente che la scheda sia un **T-Deck MAX con modem A7682E**. La porta USB identifica il chip. Conferma il modello e scegli l’operazione.
   - **Aggiornamento app** conserva impostazioni, chiavi e file. Richiede un’app jacceOS riconosciuta e lo slot `app0` attivo e stabile.
   - **Installazione completa** cancella tutti i 16 MiB di flash interna, anche con jacceOS già installato. Senza le chiavi potresti perdere l’accesso ai file cifrati sulla microSD. Con flash vuota o altro firmware è l’unica opzione disponibile.
2. Lascia la batteria collegata. Salva a parte il contenuto della microSD, chiudi i monitor seriali e collega il MAX con un cavo dati. Se appare la scelta USB, sblocca il MAX e scegli **Seriale**. Premi **Connetti e verifica** e scegli la porta USB Serial/JTAG dell’ESP32. Il controllo riavvia il MAX e interrompe temporaneamente la telefonia e i messaggi.
3. Prima della scrittura premi **Salva e verifica copia**. La copia privata dei 16 MiB di flash può contenere chiavi e password. Se il browser scarica il file, selezionalo di nuovo quando richiesto per il confronto locale.
4. Controlla l’operazione scelta. Per aggiornare premi **Aggiorna solo l’app**. Per l’installazione completa servono due conferme. Premi **Ho capito, continua**, poi digita `MAX` e premi **Cancella tutta la flash e installa** solo se intendi eliminare tutti i dati interni.
5. Tieni collegato il cavo fino alla verifica finale. La pagina controlla l’impronta SHA-256 prima della scrittura e rilegge quanto ha scritto. Se la verifica fallisce, fermati e leggi il motivo. Al riavvio controlla **Impostazioni → Info** e scegli **Seriale** se vuoi configurare il MAX.

#### Configurare il MAX dal browser

1. Scegli **Configura**. Compila solo le sezioni da cambiare, anche prima di collegarti. Con **Verifica impostazioni** puoi controllare il formato sul computer. Il browser non legge le impostazioni salvate. Usa la 0.5c per tutti i campi.
2. Puoi aggiungere una rete Wi-Fi per invio, scegliere i servizi LTE, impostare il profilo energetico, i sensori, lo schermo, i tasti e gli avvisi. In **Reticulum e chat RRC** inserisci host e porta TCP, eventuali dati IFAC e la destinazione RRC di 32 cifre esadecimali. L’opzione **Rimuovi** cancella l’IFAC solo per l’interfaccia scelta. In **LoRa** trovi la radio e il suo IFAC separato.
3. Sblocca il MAX e scegli **Seriale**. Nel browser premi **Connetti T-Deck MAX** e seleziona la porta. Sul MAX apri **Impostazioni → Dispositivo e tasti → Configurazione USB → Avvia → Sì**.
4. Premi **Invia configurazione** quando il MAX è pronto. Rivedi le modifiche sul dispositivo e tocca **Applica** entro due minuti da **Avvia**. Con **Annulla** scarti l’invio. I dati passano via cavo con `JACCE-CONFIG/1`. PIN, accesso alle memorie, antenna e attivazione degli avvisi di caduta si gestiscono sul MAX.

#### Trasferire file via USB

> **Archivio riavvia il MAX e sospende la telefonia e le app.** Puoi perdere chiamate durante il trasferimento.

Sblocca il MAX, scegli **Archivio** e inserisci la password se richiesta. Dopo il riavvio il computer vede le unità disponibili tramite USB Mass Storage. Puoi copiare, creare, rinominare e cancellare file e cartelle direttamente dal gestore file del computer.

Senza microSD, il computer vede solo **jacce Internal**. Se il MAX riconosce la scheda, vede anche **jacce microSD**. Il computer può mostrare le etichette dei volumi al posto dei nomi USB. Il MAX lascia inalterate le etichette FAT esistenti. Per cambiare scheda, torna prima in **Solo ricarica**. Sostituisci la microSD a cavo scollegato, ricollega il MAX e scegli di nuovo **Archivio**.

| Unità | Contenuto |
| --- | --- |
| **jacce Internal** | Volume FAT12 persistente per i file personali. Può essere vuoto anche se hai già messaggi sul MAX. Impostazioni, chiavi e database privati restano separati. Alla prima apertura servono almeno 2,125 MiB liberi per creare il volume, da 0,5 a 4 MiB secondo lo spazio disponibile. Dopo il riavvio apri **File → Unità → Interna**. |
| **jacce microSD** | Scheda intera, compresi eventuali archivi delle app. Inseriscila prima del collegamento e usa un formato leggibile sul MAX e sul computer. Il MAX mantiene il formato e l’etichetta originali. Se il computer propone di formattarla, annulla e controlla la scheda. |

<img src="docs/screens/it/drive-single.png" width="196" alt="Solo memoria interna"> <img src="docs/screens/it/drive-double.png" width="196" alt="Memoria interna e microSD">

**Per terminare il trasferimento**, attendi che le scritture finiscano ed espelli in sicurezza **tutte** le unità del MAX dal computer. Se sono presenti due unità, puoi espellerne una e continuare a usare l’altra. Dopo aver confermato al computer l’espulsione dell’ultima unità, il MAX si riavvia in **Solo ricarica**. Puoi lasciare il cavo collegato. Per questa connessione la scelta USB resta chiusa anche se avevi impostato **Archivio** come predefinito. Puoi riaprirla con **Configurazione USB → Scegli modalità USB**.

Se il computer completa l’espulsione senza inviare il comando al MAX, la schermata **Archivio** rimane visibile. In questo caso scollega il cavo **solo dopo** la conferma di rimozione sicura di tutte le unità sul computer.

[Dettagli sulle memorie](docs/T-Deck-MAX.md#file-e-modalità-usb).

#### Cerca un’impostazione

Premi `S` dalla Home e tocca `Cerca`. Scrivi una parola come “ora”, “font” o “PIN” per saltare alla pagina corrispondente. Il pulsante `?` apre l’aiuto della schermata quando disponibile.

<img src="docs/screens/it/settings.png" width="196" alt="Impostazioni"> <img src="docs/screens/it/settings-search.png" width="196" alt="Cerca impostazione">

**Lingua**

Scegli italiano, inglese o spagnolo. La scelta si applica subito e resta salvata. Anche la ricerca delle impostazioni riconosce le etichette nella lingua scelta.

<img src="docs/screens/it/language.png" width="196" alt="Lingue"> <img src="docs/screens/it/language-help.png" width="196" alt="Aiuto sulla lingua dei menu">

**Nome del dispositivo e scorciatoie**

In `Dispositivo e tasti` scegli un nome fino a 16 caratteri. LXMF, RRC, Chat BT ed ESP-NOW lo usano dove manca un nome personalizzato. Puoi nascondere le lettere delle scorciatoie sulle icone.

<img src="docs/screens/it/device.png" width="196" alt="Dispositivo e tasti"> <img src="docs/screens/it/device-name.png" width="196" alt="Nome dispositivo">

#### Fuso orario e GNSS

Seleziona il fuso locale per calendario e sveglie. Puoi attivare il ricevitore GNSS per correggere l’orologio via satellite. Dopo una perdita completa di alimentazione controlla l’ora prima di impostare una sveglia.

<img src="docs/screens/it/clock.png" width="196" alt="Data e ora"> <img src="docs/screens/it/time-zone.png" width="196" alt="Fuso orario">

**Impostazione manuale**

Senza rete o ricezione satellitare usa il tastierino per inserire anno, mese, giorno, ora e minuti nel formato locale a 24 ore. Se attivi, GNSS e NTP potranno correggere il valore.

<img src="docs/screens/it/clock-entry.png" width="202" alt="Imposta orologio">

**Ora di rete**

Attiva NTP automatico, controlla lo stato e scegli un server per nome o IPv4. Puoi ripristinare `pool.ntp.org`. Il servizio usa una connessione IP attiva senza avviare LTE solo per l’ora. NTP qui non è autenticato.

<img src="docs/screens/it/ntp.png" width="196" alt="Ora di rete"> <img src="docs/screens/it/ntp-server.png" width="196" alt="Server NTP">

#### Feedback e ripristino dei tasti

Imposta separatamente vibrazione e suono per la digitazione e i comandi. I profili delle notifiche restano indipendenti. `Ripristina predefiniti` riporta le scorciatoie dei tasti alle azioni iniziali.

<img src="docs/screens/it/keys.png" width="196" alt="Tasti e feedback"> <img src="docs/screens/it/keys-reset.png" width="196" alt="Ripristina tasti">

**Tasto laterale BOOT**

A dispositivo sbloccato assegna al tocco singolo il blocco, il ritorno alla Home o nessuna azione. Da bloccato richiama il PIN. Cinque pressioni rapide conservano l’accesso al pannello di emergenza con qualsiasi assegnazione.

<img src="docs/screens/it/side-key.png" width="196" alt="Tasto laterale"> <img src="docs/screens/it/keys-help.png" width="196" alt="Aiuto BOOT">

**Tre tasti touch**

Personalizza cuore, cerchio e invio. Puoi assegnare Indietro, Home, azione principale, pagina su o giù, LXMF, nodo, sincronizzazione, blocco e nota vocale. Seleziona `Nessuna` per disattivare un tasto.

<img src="docs/screens/it/left-key.png" width="182" alt="Tasto sinistro"> <img src="docs/screens/it/center-key-lxmf.png" width="182" alt="Centro e messaggi"> <img src="docs/screens/it/right-key-voice.png" width="182" alt="Destra e nota vocale">

**Accensione e reset**

Il pulsante di accensione agisce sul circuito di alimentazione. `RST` riavvia l’hardware e non è programmabile. Tenere premuto BOOT durante il reset attiva la modalità di caricamento del firmware.

<img src="docs/screens/it/keys-reset-help.png" width="202" alt="Aiuto RST">

#### Autorizza la configurazione USB

Collega un computer fidato, sblocca il MAX e scegli `Seriale`. Seleziona la porta nel browser. Sul MAX apri Dispositivo e tasti → Configurazione USB. Tocca `Avvia` e conferma. La finestra di ricezione dura due minuti e accetta una sola configurazione.

<img src="docs/screens/it/usb-settings.png" width="196" alt="Configurazione USB"> <img src="docs/screens/it/usb-consent.png" width="196" alt="Autorizza sessione">

**Controlla e applica**

Verifica sul T-Deck MAX i valori ricevuti. Le password e le frasi segrete sono oscurate. Tocca `Applica` o annulla. Il blocco o l’uscita chiudono la sessione. Controlla poi lo stato della rete e le impostazioni salvate.

<img src="docs/screens/it/usb-review.png" width="202" alt="Verifica configurazione">

#### Illuminazione e pulizia del pannello

Regola la luce frontale e quella della tastiera separatamente. Se restano tracce di una schermata, scegli `Pulisci schermo` per forzare un aggiornamento completo del pannello.

<img src="docs/screens/it/display.png" width="196" alt="Schermo e font"> <img src="docs/screens/it/refresh.png" width="196" alt="Pulizia e-paper">

**Caratteri e leggibilità**

Confronta Open Sans, Atkinson, DejaVu Mono e ProgCleanCo nell’anteprima. Scegli testo compatto, standard o grande. La barra di stato conserva la propria dimensione e i pulsanti adattano il testo allo spazio disponibile.

<img src="docs/screens/it/fonts.png" width="196" alt="Famiglie di caratteri"> <img src="docs/screens/it/font-size.png" width="196" alt="Dimensione testo">

**Sfondi integrati**

Scegli il rifugio, la parabola o il Cyberdeck. Puoi tornare alla schermata di blocco per vedere come si dispongono immagine, ora e data.

<img src="docs/screens/it/wallpapers.png" width="182" alt="Sfondi"> <img src="docs/screens/it/wallpaper-dish.png" width="182" alt="Sfondo parabola"> <img src="docs/screens/it/wallpaper-cyberdeck.png" width="182" alt="Sfondo cyberdeck">

**Sfondo personale**

Prepara un BMP monocromatico a 1 bit da 240 × 320 pixel con [`scripts/lockscreen-wallpaper.py`](scripts/lockscreen-wallpaper.py). Copialo in `/jacce/lockscreen.bmp` sulla microSD e scegli `Importa da SD`. Chiunque può vedere l’immagine senza inserire il codice.

<img src="docs/screens/it/wallpaper-import.png" width="202" alt="Importa sfondo">

**Informazioni**

In **Impostazioni → Info**, sotto **Questo dispositivo**, trovi la versione di jacceOS e il modello del modem. Scorri oltre i riconoscimenti per controllare la batteria e la presenza della microSD.

<img src="docs/screens/it/about.png" width="202" alt="Informazioni">

#### Riavvio e spegnimento

Dal menu Energia scegli se riavviare o spegnere. Per lo spegnimento completo scollega l’alimentazione USB. Il pannello conserva l’ultima immagine anche senza alimentazione. Per riaccendere tieni premuto il tasto di accensione.

<img src="docs/screens/it/power.png" width="196" alt="Alimentazione"> <img src="docs/screens/it/off.png" width="196" alt="Spegnimento">

**Riposo**

In riposo il display smette di aggiornare l’orologio e le luci si spengono. Tocca il pannello o usa il risveglio con movimento se attivo. Il dispositivo torna alla schermata di blocco. Le radio e i servizi attivi possono continuare a consumare energia.

<img src="docs/screens/it/sleep.png" width="202" alt="Riposo">

</details>

<details>
<summary><strong>10 · Wi-Fi, LTE e SIM</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#10-wi-fi-lte-e-sim)

[Stato del segnale](docs/guide.it.md#stato-del-segnale) · [LTE dai controlli rapidi](docs/guide.it.md#lte-dai-controlli-rapidi) · [Connessione e autonomia](docs/guide.it.md#connessione-e-autonomia) · [Connessioni](docs/guide.it.md#connessioni) · [Modem e registrazione](docs/guide.it.md#modem-e-registrazione) · [Stato SIM, PIN e PUK](docs/guide.it.md#stato-sim-pin-e-puk)

#### Stato del segnale

**Wi-Fi nella barra di stato.** Sulla Home, nella schermata di blocco, nei menu e nelle app, l’icona è barrata se il Wi-Fi è spento, grigia se è acceso senza rete e lampeggia come LTE durante la connessione. Le tacche usano le stesse soglie di **Impostazioni → Connessioni → Wi-Fi**, senza nuove scansioni.

| Tacche | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Segnale (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 o sconosciuto |

- **Rete mobile.** Le barre seguono il segnale e la sigla indica la rete in uso. Il MAX distingue la ricerca della cella, l’assenza di segnale e il modem spento. La [scheda hardware](docs/T-Deck-MAX.md) descrive il profilo A7682E.
- **SMS e dati.** I messaggi supportano accenti e testi in più parti. Puoi scegliere il [profilo Internet della SIM](docs/apn-directory.md), controllare i consumi e [condividere la connessione LTE via USB](docs/USB-LTE.md).

#### LTE dai controlli rapidi

Tocca la barra di stato. Ogni tocco sul riquadro LTE passa alla modalità successiva. Puoi anche sceglierla direttamente in **Impostazioni → Connessioni → Rete mobile → Modalità LTE**.

| Riquadro | Servizi sul MAX |
| --- | --- |
| **LTE off** | Modem spento. |
| **LTE dati** | Solo dati mobili. Puoi consultare gli SMS salvati. Chiamate ordinarie in uscita e invio di SMS sono disattivati. |
| **LTE voce** | Chiamate e SMS, senza dati mobili. |
| **LTE v+d** | Chiamate, SMS e dati mobili. Il tocco successivo torna a **LTE off**. |

**Solo dati riguarda il MAX.** La rete può ancora inoltrare chiamate e messaggi. Il MAX silenzia le chiamate in arrivo senza rifiutarle e conserva gli SMS ricevuti senza avvisi. Puoi trovare chiamate perse. Per chiamare e inviare SMS scegli **LTE voce** o **LTE v+d**. I comandi di emergenza restano disponibili. Quando riattivi i dati, il MAX ricorda la scelta tra **Su richiesta** e **Sempre attivo**.

#### Connessione e autonomia

**Avvio e ripresa della rete.** Quando il MAX si riavvia con il modem ancora acceso, cerca il canale di comando CMUX già aperto prima di intervenire sul tasto di alimentazione. Dopo una chiamata o il recupero del modem, una richiesta dati attiva può ripartire appena la linea è libera. Il firmware non ricompone il numero.

**Dati LTE.** Se il modem rifiuta ripetutamente la configurazione IPv4 su un profilo a doppia pila, il MAX può passare automaticamente a IPv4 sullo stesso APN Internet. Verifica prima la SIM, la registrazione IMS e le operazioni in corso. Il cambio riavvia brevemente la radio e può interrompere la reperibilità. Il profilo IMS resta invariato.

**Il modem resta in ascolto anche a schermo bloccato.** Con il modem acceso, tutti i profili energetici mantengono attiva la UART interna del modem. Per ricevere chiamate e SMS seleziona **LTE voce** o **LTE v+d**. Quando il modem è inattivo, il MAX programma un controllo chiamate di riserva ogni 3 secondi. Dopo una sessione LTE ricontrolla chiamate e messaggi e può chiudere il solo canale dati. La disponibilità del servizio e di VoLTE dipende da copertura, SIM, operatore e modem.

#### Connessioni

Controlla da un’unica pagina LoRa, Wi-Fi, Bluetooth, modem e SIM. Su un dispositivo appena configurato Wi-Fi, modem e dati mobili partono disattivati. Accendi solo i collegamenti che ti servono.

<img src="docs/screens/it/connections.png" width="202" alt="Connessioni">

**Reti Wi-Fi salvate**

jacceOS prova fino a otto reti salvate nell’ordine indicato. L’ultima aggiunta ha la precedenza. Tocca una rete per cambiare le impostazioni IP o dimenticarla. Le password Wi-Fi sono conservate in chiaro nella memoria del dispositivo.

<img src="docs/screens/it/wifi.png" width="196" alt="Wi-Fi"> <img src="docs/screens/it/wifi-saved.png" width="196" alt="Reti salvate">

**Scansione e reti nascoste**

Scegli `Aggiungi rete` e avvia la scansione. Se la rete è nascosta, apri `Altra rete` e digita il nome esatto e la password. Lascia vuota la password soltanto per una rete aperta.

<img src="docs/screens/it/wifi-scan.png" width="196" alt="Ricerca reti"> <img src="docs/screens/it/wifi-hidden.png" width="196" alt="Aggiungi rete nascosta">

**DHCP e IPv4 statica**

Con DHCP la rete assegna indirizzo e DNS. Per una configurazione manuale inserisci un indirizzo libero, maschera, gateway, DNS primario e un eventuale DNS secondario. Ogni rete conserva la propria configurazione.

<img src="docs/screens/it/wifi-ip.png" width="196" alt="DHCP o IPv4 statica"> <img src="docs/screens/it/wifi-static.png" width="196" alt="Configurazione IPv4">

#### Modem e registrazione

Controlla operatore e stato del modem. Spegnere il modem interrompe chiamate ordinarie, SMS e dati cellulari. Se ti servono chiamate e SMS senza dati scegli `LTE voce`.

<img src="docs/screens/it/mobile.png" width="196" alt="Rete mobile"> <img src="docs/screens/it/modem-off.png" width="196" alt="Spegni modem">

**Dati mobili su richiesta**

Seleziona `LTE dati` o `LTE v+d`. In `Connessioni → Rete mobile → Dati mobili` scegli `Su richiesta`. Se la priorità di rete lo permette, le app, la sincronizzazione e i messaggi in coda da 15 secondi possono avviare i dati LTE. `Sync periodico` è disattivato per impostazione iniziale. Puoi scegliere 15 o 30 minuti, 1 o 2 ore.

<img src="docs/screens/it/mobile-data.png" width="202" alt="Modalità dati mobili">

#### Stato SIM, PIN e PUK

Aggiorna i dati della SIM per verificare rete, gestore e tentativi rimasti, quando disponibili. Se richiesto inserisci il PIN della SIM. Per sbloccarla usa il PUK dell’operatore e conferma un nuovo PIN. Tentativi errati possono bloccare la scheda definitivamente.

<img src="docs/screens/it/sim.png" width="182" alt="SIM"> <img src="docs/screens/it/sim-pin.png" width="182" alt="PIN SIM"> <img src="docs/screens/it/sim-puk.png" width="182" alt="Sblocco SIM con PUK">

**Diagnostica modem**

Apri `Connessioni → Rete mobile → Avanzate → Diagnostica modem`. Controlla operatore, tecnologia radio, stato IMS e collegamento dati. Usa il tasto di aggiornamento per rileggere i valori e `Vai alla sezione` per raggiungere i dettagli. La schermata usa dati simulati.

<img src="docs/screens/it/modem.png" width="202" alt="Diagnostica modem simulata">

**Servizi USSD**

Inserisci un codice fornito dall’operatore per consultarne i servizi. Leggi la risposta o annulla la richiesta dalla pagina SIM. La disponibilità dipende da rete e modem. Le applicazioni SIM Toolkit non sono supportate.

<img src="docs/screens/it/ussd.png" width="196" alt="USSD"> <img src="docs/screens/it/ussd-reply.png" width="196" alt="Risposta USSD">

**Consumo dati**

Controlla i byte PPP ricevuti e trasmessi su LTE. Il totale, il mese corrente e il contatore parziale sono separati. `Azzera contatore` agisce solo sul parziale. Il mese richiede una data valida. Il conteggio esclude Wi-Fi, voce e SMS e può differire dalla fatturazione.

<img src="docs/screens/it/data-totals.png" width="196" alt="Traffico ricevuto e trasmesso"> <img src="docs/screens/it/data-reset.png" width="196" alt="Azzera contatore">

</details>

<details>
<summary><strong>11 · LoRa e impostazioni Reticulum</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#11-lora-e-impostazioni-reticulum)

[Gravity e percorsi Reticulum](docs/guide.it.md#gravity-e-percorsi-reticulum) · [Radio e profilo LoRa](docs/guide.it.md#radio-e-profilo-lora) · [Nodo di trasporto TCP](docs/guide.it.md#nodo-di-trasporto-tcp) · [Codici di accesso IFAC](docs/guide.it.md#codici-di-accesso-ifac)

#### Gravity e percorsi Reticulum

Apri **Impostazioni → Connessioni → Reticulum → Avanzate → Gravity**. Inserisci un numero intero con segno a 32 bit per **LoRa**, **TCP via Wi-Fi** e **TCP via LTE**, poi tocca **Salva**. I tre valori partono da `0`. Lasciali a zero per mantenere le preferenze predefinite.

Nell’esempio, LoRa vale `1`, TCP via Wi-Fi `2` e TCP via LTE `-1`. A parità di percorso il MAX preferisce TCP a LoRa quando usa il Wi-Fi, e LoRa a TCP quando usa LTE.

Se due annunci hanno lo stesso istante di emissione e il nuovo percorso ha un numero di salti uguale o inferiore, un valore Gravity strettamente maggiore può far preferire il nuovo percorso. Un annuncio più recente resta prioritario. **Priorità uplink** sceglie separatamente il collegamento IP. Per TCP conta solo quello attivo.

<img src="docs/screens/it/quick-controls.png" width="196" alt="Controlli rapidi con voce, SMS e dati"> <img src="docs/screens/it/gravity.png" width="196" alt="Gravity per LoRa e TCP">

#### Radio e profilo LoRa

Puoi tenere attiva la ricezione e disattivare la trasmissione separatamente. Controlla regione, frequenza, larghezza di banda, fattore di espansione e codifica. I nodi devono usare parametri compatibili. Questa pagina mostra il profilo impostato nel firmware.

<img src="docs/screens/it/lora.png" width="196" alt="Impostazioni LoRa"> <img src="docs/screens/it/lora-profile.png" width="196" alt="Profilo radio">

**Antenna e potenza**

Se usi il connettore SMA, collega un’antenna adatta alla banda prima di selezionarla. Verifica antenna, potenza irradiata e tempo di trasmissione consentiti nella tua zona prima di abilitare l’invio. I valori mostrati sono esempi del simulatore.

<img src="docs/screens/it/lora-power.png" width="196" alt="Potenza di trasmissione"> <img src="docs/screens/it/lora-antenna.png" width="196" alt="Antenna interna o SMA">

**Identità e annunci**

Controlla nome e indirizzo LXMF. Per rendere il nodo individuabile puoi annunciarlo ogni 30 minuti, una, due o sei ore. Disattivando la periodicità puoi ancora inviare un annuncio manuale dal nodo LXMF.

<img src="docs/screens/it/reticulum.png" width="196" alt="Reticulum"> <img src="docs/screens/it/announce.png" width="196" alt="Frequenza annunci">

#### Nodo di trasporto TCP

Apri Connessioni → Reticulum → Reticulum su IP e inserisci host e porta del nodo indicato dal gestore. Questo collegamento trasporta traffico Reticulum. Per entrare in una stanza devi anche scegliere un hub RRC. Per rimuovere il nodo TCP lascia vuoto l’host.

<img src="docs/screens/it/reticulum-ip.png" width="196" alt="Reticulum su IP"> <img src="docs/screens/it/tcp-node.png" width="196" alt="Nodo TCP">

**Priorità della connessione**

Dai la precedenza a Wi-Fi o LTE lasciando l’altro collegamento come alternativa, oppure limita il traffico a uno dei due. Reticulum usa un solo collegamento IP per volta.

<img src="docs/screens/it/uplink.png" width="202" alt="Priorità connessione">

**Nodo di propagazione**

Con la selezione automatica il dispositivo cerca un nodo che conservi i messaggi LXMF quando sei irraggiungibile. Controlla quale nodo ha trovato e scegli `Sync ora` per recuperare i messaggi senza attendere la sincronizzazione periodica.

<img src="docs/screens/it/propagation.png" width="202" alt="Nodo di propagazione">

#### Codici di accesso IFAC

In Avanzate imposta separatamente il nome di rete e la frase segreta per LoRa e TCP. I valori devono coincidere con quelli degli altri nodi sulla stessa interfaccia. Lascia entrambi i campi vuoti per disabilitare IFAC su quell’interfaccia.

<img src="docs/screens/it/ifac-lora.png" width="196" alt="Codice di accesso LoRa"> <img src="docs/screens/it/ifac-tcp.png" width="196" alt="Codice di accesso TCP">

**Stamp e chiavi ratchet**

Richiedere gli stamp scarta annunci e richieste di percorso privi di uno stamp valido. Con i ratchet obbligatori, attivi di default, i messaggi destinati a te devono usare la chiave ratchet salvo quelli su link. Alcuni nodi potrebbero risultare incompatibili.

<img src="docs/screens/it/reticulum-advanced.png" width="196" alt="Opzioni di sicurezza"> <img src="docs/screens/it/ratchet-help.png" width="196" alt="Aiuto ratchet">

</details>

<details>
<summary><strong>12 · Notifiche, suonerie e vibrazioni</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#12-notifiche-suonerie-e-vibrazioni)

[Lettura e notifiche](docs/guide.it.md#lettura-e-notifiche) · [Avvisi e SOS](docs/guide.it.md#avvisi-e-sos) · [Profilo per evento](docs/guide.it.md#profilo-per-evento) · [Suonerie integrate](docs/guide.it.md#suonerie-integrate) · [Schemi di vibrazione](docs/guide.it.md#schemi-di-vibrazione)

#### Lettura e notifiche

<img src="docs/screens/it/lockscreen.png" width="158" alt="Schermo bloccato"> <img src="docs/screens/it/lock-message.png" width="158" alt="Notifica"> <img src="docs/screens/it/unlock.png" width="158" alt="Sblocco"> <img src="docs/screens/it/lock-opened.png" width="158" alt="Messaggio">

- **Notifiche sulla schermata di blocco.** Lo sfondo resta libero finché non arriva un avviso. Tocca la scheda e inserisci il PIN per aprire il messaggio selezionato. In **Impostazioni → Avvisi e SOS → Notifiche → Home e blocco schermo** puoi nascondere le anteprime, vedere solo il conteggio o aggiungere il testo.

Quando il MAX è sbloccato, scegli **Tocca per i dettagli** sugli avvisi di sistema lunghi per leggere il testo completo. Gli avvisi dei messaggi aprono la conversazione.

#### Avvisi e SOS

Apri Notifiche per regolare chiamate, messaggi, stanze e avvisi del dispositivo. Dal pannello puoi anche disattivare l’audio e scegliere se mostrare i banner dei messaggi. Il muto lascia attive le vibrazioni configurate se `Gestione energia → Suono e vibrazione → Vibrazione` è attiva.

<img src="docs/screens/it/alerts.png" width="196" alt="Avvisi e SOS"> <img src="docs/screens/it/notifications.png" width="196" alt="Notifiche">

**Anteprime**

In Home e blocco schermo scegli se nascondere i messaggi, mostrare il conteggio o includere il testo. Anche a riposo il pannello e-paper può conservare l’ultima immagine.

<img src="docs/screens/it/lock-settings.png" width="196" alt="Notifiche"> <img src="docs/screens/it/lock-options.png" width="196" alt="Anteprime">

#### Profilo per evento

Apri un evento e scegli silenzio, solo suono, sola vibrazione o entrambi. Con `Prova` ascolti e senti l’effetto della configurazione prima di usarla.

<img src="docs/screens/it/message-alerts.png" width="196" alt="Avvisi chiamate e messaggi"> <img src="docs/screens/it/alert-mode.png" width="196" alt="Modalità avviso">

**SMS, LXMF e Chat BT**

Assegna avvisi diversi ai messaggi cellulari, ai messaggi privati sulla mesh e alla chat Bluetooth. Puoi riconoscere il canale dal suono o dal ritmo anche con il display bloccato.

<img src="docs/screens/it/alert-sms.png" width="182" alt="Avviso SMS"> <img src="docs/screens/it/alert-lxmf.png" width="182" alt="Avviso LXMF"> <img src="docs/screens/it/alert-bluetooth.png" width="182" alt="Avviso chat BT">

**Profili per stanza RRC**

Imposta un profilo comune e personalizza le stanze dopo l’ingresso. jacceOS distingue fino a 12 eccezioni per indirizzo dell’hub e nome della stanza. Ripristina il profilo comune per rimuovere un’eccezione.

<img src="docs/screens/it/room-alerts.png" width="196" alt="Avvisi canali"> <img src="docs/screens/it/alert-rrc.png" width="196" alt="Avviso RRC">

**Chiamata in arrivo o persa**

Configura separatamente la suoneria di una chiamata e l’avviso quando non rispondi. Durante lo squillo puoi premere un tasto fisico per silenziare l’avviso senza accettare la chiamata.

<img src="docs/screens/it/alert-call.png" width="196" alt="Avviso chiamata in arrivo"> <img src="docs/screens/it/alert-missed.png" width="196" alt="Avviso chiamata persa">

**Batteria e alimentazione**

In Avvisi dispositivo assegna segnali diversi alla batteria scarica e all’inizio della ricarica. Puoi lasciare silenzioso uno dei due e associare all’altro una vibrazione o una melodia.

<img src="docs/screens/it/device-alerts.png" width="196" alt="Avvisi dispositivo"> <img src="docs/screens/it/alert-battery.png" width="196" alt="Avviso batteria scarica">

**Allerte, cadute e invii falliti**

Personalizza gli avvisi per allerta pubblica, possibile caduta o invio fallito. Il profilo regola come vieni avvisato. Il rilevamento delle cadute e i destinatari si impostano nella pagina Emergenza.

<img src="docs/screens/it/alert-public.png" width="182" alt="Allerta pubblica"> <img src="docs/screens/it/alert-fall.png" width="182" alt="Avviso caduta"> <img src="docs/screens/it/alert-failed.png" width="182" alt="Avviso invio fallito">

**Messaggi di allerta pubblica**

Se il modem riceve un’allerta pubblica compatibile, jacceOS ne mostra testo e identificativo anche a schermo bloccato. Una chiamata ha la precedenza. Segna il messaggio come letto per chiuderlo. La ricezione non è garantita.

<img src="docs/screens/it/cell-broadcast.png" width="202" alt="Simulazione di un avviso Cell Broadcast">

#### Suonerie integrate

Scegli tra undici melodie. I nomi richiamano gli eventi predefiniti, ma puoi assegnare qualsiasi melodia a ciascun profilo.

<img src="docs/screens/it/ringtones.png" width="182" alt="Suonerie messaggi"> <img src="docs/screens/it/ringtones-calls.png" width="182" alt="Suonerie chiamate"> <img src="docs/screens/it/ringtones-device.png" width="182" alt="Suonerie dispositivo">

**Suonerie WAV sulla microSD**

Copia i file in `/jacce/ringtones/` e scegli `WAV da microSD` nel profilo. Usa PCM a 16 bit little-endian, mono o stereo, a 8 o 16 kHz. L’avviso usa fino a otto secondi. Se il file manca o non è valido, torna alla melodia interna.

<img src="docs/screens/it/call-alerts.png" width="196" alt="Avvisi chiamate"> <img src="docs/screens/it/alert-charging.png" width="196" alt="Avviso ricarica">

**Componi una melodia**

Scegli il tempo in BPM, poi usa `1–7` per le note, `0` per una pausa, `8/9` per la durata, `*` per l’ottava, `#` per il diesis e `.` per il punto. Puoi annullare l’ultimo passo, ascoltare e salvare fino a 24 eventi in otto secondi.

<img src="docs/screens/it/melody.png" width="196" alt="Componi melodia"> <img src="docs/screens/it/melody-help.png" width="196" alt="Aiuto compositore">

#### Schemi di vibrazione

Abbina uno degli undici schemi al suono scelto oppure usalo da solo. Il ritmo si può cambiare senza modificare la suoneria.

<img src="docs/screens/it/vibrations.png" width="182" alt="Vibrazioni messaggi"> <img src="docs/screens/it/vibrations-calls.png" width="182" alt="Vibrazioni chiamate"> <img src="docs/screens/it/vibrations-device.png" width="182" alt="Vibrazioni dispositivo">

**Componi una vibrazione**

Alterna impulsi e pause tra 60 e 1.500 millisecondi ciascuno. Ad esempio, `250,100,250` produce due impulsi brevi. Prova e salva fino a 24 intervalli per una durata complessiva fino a otto secondi.

<img src="docs/screens/it/vibration.png" width="202" alt="Componi vibrazione">

</details>

<details>
<summary><strong>13 · Blocco, privacy ed emergenze</strong></summary>

[Apri questo capitolo nella guida](docs/guide.it.md#13-blocco-privacy-ed-emergenze)

[Blocco automatico](docs/guide.it.md#blocco-automatico) · [Silenzio radio](docs/guide.it.md#silenzio-radio) · [Limiti delle funzioni SOS](docs/guide.it.md#limiti-delle-funzioni-sos) · [Rilevamento delle cadute](docs/guide.it.md#rilevamento-delle-cadute)

#### Blocco automatico

In Sicurezza e privacy → Blocco schermo imposta l’attesa a 30 secondi, un minuto o cinque minuti. Per chiudere subito la sessione usa `Blocca ora` o il tasto BOOT con l’assegnazione predefinita.

<img src="docs/screens/it/security.png" width="196" alt="Sicurezza e privacy"> <img src="docs/screens/it/lock-timeout.png" width="196" alt="Intervallo di blocco">

**Cambia codice**

Inserisci il codice attuale, scegli il nuovo e ripetilo per conferma. Il codice del dispositivo è indipendente dal PIN della SIM.

<img src="docs/screens/it/screen-lock.png" width="196" alt="Blocco schermo"> <img src="docs/screens/it/change-code.png" width="196" alt="Cambia codice">

**Protezione dei dati**

Il blocco limita l’accesso all’interfaccia. jacceOS cifra con AES-GCM le nuove voci del registro telefonico sulla microSD. La flash, gli altri file e gli accessi fisici tramite USB o JTAG restano fuori da questa protezione.

<img src="docs/screens/it/lock-now.png" width="196" alt="Blocca ora"> <img src="docs/screens/it/screen-lock-help.png" width="196" alt="Limiti del blocco">

#### Silenzio radio

Blocca le nuove trasmissioni LoRa, spegne il Wi-Fi e richiede lo spegnimento del modem. Una trasmissione LoRa in corso può terminare. Una chiamata di emergenza confermata può riattivare temporaneamente il modem.

<img src="docs/screens/it/privacy.png" width="196" alt="Silenzio radio e microfono"> <img src="docs/screens/it/privacy-help.png" width="196" alt="Aiuto silenzio radio">

**Microfono delle note vocali**

Disabilita la registrazione di nuove note. Il microfono resta fisicamente collegato. Il modem gestisce separatamente il microfono delle chiamate.

<img src="docs/screens/it/microphone-help.png" width="202" alt="Aiuto microfono">

#### Limiti delle funzioni SOS

> **Tieni a disposizione un telefono funzionante. Non fare chiamate di prova al 112.** Le funzioni di emergenza non sono state validate da un capo all’altro su hardware reale. Rete, alimentazione, copertura e stato del modem possono impedire una chiamata o la consegna di un avviso.
>
> Il rilevamento cadute può inviare avvisi ai contatti configurati. **Non chiama automaticamente il 112.**

<img src="docs/screens/it/emergency.png" width="196" alt="Impostazioni emergenza"> <img src="docs/screens/it/emergency-help.png" width="196" alt="Aiuto emergenza">

**Contatto di emergenza**

Seleziona un numero dalla rubrica o inserisci da 6 a 15 cifre con un eventuale `+` iniziale. Il contatto serve per il cursore SOS e, se scegli l’opzione, per gli SMS di caduta. Il numero resta nascosto sullo schermo bloccato.

<img src="docs/screens/it/emergency-contact.png" width="196" alt="Scegli contatto di emergenza"> <img src="docs/screens/it/emergency-number.png" width="196" alt="Numero di emergenza">

**Destinatario LXMF**

Scegli un contatto della mesh o digita le 32 cifre esadecimali della destinazione. Il destinatario LXMF può essere diverso dal contatto telefonico. Verifica gli indirizzi prima di abilitare l’avviso.

<img src="docs/screens/it/emergency-peer.png" width="196" alt="Scegli contatto LXMF"> <img src="docs/screens/it/emergency-destination.png" width="196" alt="Destinatario LXMF">

**Pannello di emergenza**

Premi rapidamente BOOT cinque volte, anche a schermo bloccato. L’apertura da sola non avvia chiamate. Tre cursori separati permettono di chiamare il contatto SOS, richiedere il 112 o spegnere il dispositivo. Ogni azione richiede uno scorrimento completo.

<img src="docs/screens/it/sos.png" width="202" alt="Cursori di emergenza">

**Chiamata di emergenza**

La schermata di conferma ricorda di usare il 112 solo in una vera emergenza. La chiamata usa il modem cellulare. Puoi regolare il volume e riagganciare. A chiamata attiva puoi anche silenziare il microfono. Le immagini mostrano una simulazione. Se il dispositivo non risponde, usa subito un altro telefono.

<img src="docs/screens/it/sos-confirm.png" width="196" alt="Conferma chiamata di emergenza"> <img src="docs/screens/it/emergency-call.png" width="196" alt="Chiamata di emergenza">

#### Rilevamento delle cadute

Configura almeno un destinatario e scegli SMS, LXMF o entrambi. Il sensore cerca una sequenza di accelerazione ridotta, impatto e immobilità. Può ignorare una caduta o attivarsi se lasci cadere il dispositivo. Non è un dispositivo medico.

<img src="docs/screens/it/fall-alerts.png" width="202" alt="Impostazioni caduta">

**Annulla un falso allarme**

Hai dieci secondi per annullare con il cursore. Poi jacceOS tenta di avvisare i destinatari scelti rispettando il silenzio radio. L’ultima posizione GPS con orario UTC può essere datata o mancare. **Il rilevamento non chiama mai automaticamente il 112.**

<img src="docs/screens/it/fall-countdown.png" width="202" alt="Annulla allarme caduta">

</details>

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

[Pacchetto 0.5c](https://github.com/shapeless-kNt/jacce/releases/tag/0.5c) · [Tutte le versioni](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [Sorgenti LGPL](release/jacce-0.5c-library-sources.tar.xz)

| Immagine | Indirizzo | Uso |
| --- | --- | --- |
| [Applicazione](release/jacce-0.5c-T-Deck-MAX-app.bin) | `0x10000` | Aggiornamento con bootloader compatibile, [partizioni corrispondenti](partitions/jacce-16mb.csv) e slot `app0` attivo e stabile. |
| [Firmware completo](release/jacce-0.5c-T-Deck-MAX-full.bin) | `0x0` | Prima installazione. Sovrascrive le impostazioni NVS e l’applicazione. |

<details>
<summary>Aggiornare solo l’app da terminale</summary>

Estrai il [pacchetto completo del progetto](https://github.com/shapeless-kNt/jacce/releases/download/0.5c/jacce-0.5c.zip). Usa lo script e l’immagine dello stesso pacchetto.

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

Trovi l’immagine completa in `../jacce-build/jacce-0.5c-T-Deck-MAX-full.bin` e l’applicazione in `../jacce-build/build/jacce.bin`. Puoi riutilizzare le dipendenze scegliendo una nuova cartella di compilazione vuota. Il [nucleo del protocollo](protocol/) comprende l’archivio Xtensa e i relativi sorgenti. Per ricostruirlo con la toolchain indicata nella [scheda di provenienza](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt) usa `bash scripts/fetch-core-sources.sh` e poi `bash protocol/build-xtensa-jacce.sh` con le dipendenze Cargo già in cache.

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
