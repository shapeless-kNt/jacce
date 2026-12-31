[**Italiano**](guide.it.md) · [English](guide.en.md) · [Español](guide.es.md) &nbsp; · &nbsp; [← jacceOS](../README.it.md)

# Guida illustrata · jacceOS 0.5e

> [!CAUTION]
> **In emergenza non affidarti soltanto a jacceOS.** Tieni a portata di mano un telefono funzionante. Le chiamate di emergenza, incluso il 112, e gli avvisi SOS non sono stati verificati dall’inizio alla fine su hardware reale. In modalità Archivio la telefonia è sospesa. **Non fare chiamate di prova ai numeri di emergenza.**

Le immagini provengono dal simulatore e usano dati di esempio. Seleziona un’immagine per ingrandirla. Alcune etichette sono tradotte per la guida e possono differire leggermente dalla versione installata.

[Installazione](#installazione-e-aggiornamento-dal-browser) · [Configurazione USB](#configurare-il-max-dal-browser) · [File](#trasferire-file-via-usb) · [RRC](#collegarsi-a-chat-rrc) · [Profili energetici](#profili-energetici) · [Attività](#gestione-attività) · [RSS](#rss-e-atom) · [Modem](#software-modem) · [Backup](#backup-su-microsd)

## Indice

1. [Primo accesso, Home e tastiere](#1-primo-accesso-home-e-tastiere)
2. [Telefono, contatti e SMS](#2-telefono-contatti-e-sms)
3. [Messaggi privati e nodo LXMF](#3-messaggi-privati-e-nodo-lxmf)
4. [Stanze RRC e chat di prossimità](#4-stanze-rrc-e-chat-di-prossimità)
5. [Utilità, sveglie e agenda](#5-utilità-sveglie-e-agenda)
6. [Mappe, feed, musica e lettura](#6-mappe-feed-musica-e-lettura)
7. [File, movimento, PING, TRACEROUTE e SSH](#7-file-movimento-ping-traceroute-e-ssh)
8. [Giochi e classifiche](#8-giochi-e-classifiche)
9. [Impostazioni, USB e autonomia](#9-impostazioni-usb-e-autonomia)
10. [Wi-Fi, LTE e SIM](#10-wi-fi-lte-e-sim)
11. [LoRa e impostazioni Reticulum](#11-lora-e-impostazioni-reticulum)
12. [Notifiche, suonerie e vibrazioni](#12-notifiche-suonerie-e-vibrazioni)
13. [Blocco, privacy ed emergenze](#13-blocco-privacy-ed-emergenze)

[Origini del progetto](#da-pescara-allappennino) · [Dal bothy allo jacce](#dal-bothy-allo-jacce)

## 1. Primo accesso, Home e tastiere

[Guida e lingue](#guida-e-lingue) · [Avvio di jacceOS](#avvio-di-jacceos) · [Home e scorciatoie](#home-e-scorciatoie) · [Gestione attività](#gestione-attività) · [Tastiera fisica e touch](#tastiera-fisica-e-touch) · [Emergency](#emergency)

### Guida e lingue

In **Impostazioni → Dispositivo → Generali → Lingua** scegli italiano, inglese o spagnolo. Per trovare un’opzione tocca **Cerca** nella prima pagina delle impostazioni. Il pulsante **?** apre la guida della schermata. Anche il [configuratore USB](https://shapeless-knt.github.io/jacce/#it) è disponibile nelle tre lingue.

### Avvio di jacceOS

Accendi il MAX e attendi la schermata di blocco. Al primo accesso crea un codice personale. Dopo ogni riavvio ti servirà per tornare alla Home.

<img src="screens/it/boot.png" width="202" alt="Avvio di jacceOS">

**Crea il codice**

Al primo avvio scegli un PIN di sei cifre o una frase più lunga. Usa da 6 a 64 caratteri ASCII stampabili, almeno due diversi, senza spazi iniziali o finali. Non esiste un PIN di fabbrica.

<img src="screens/it/enroll.png" width="202" alt="Crea un codice">

**Schermata di blocco**

Appoggia il dito sul cursore con la freccia a sinistra. Trascinalo verso destra per almeno tre quarti della barra, poi solleva il dito. Inizia a digitare il PIN entro 5 secondi. Il tastierino si chiude dopo 20 secondi di inattività. Se il campo è vuoto, premi **Backspace** per tornare subito al blocco. Per mettere il MAX a riposo premi BOOT una volta a schermo bloccato.

<img src="screens/it/lockscreen.png" width="182" alt="Blocco schermo"> <img src="screens/it/lock-sliding.png" width="182" alt="Scorri per sbloccare"> <img src="screens/it/lock-pin.png" width="182" alt="Sblocco con PIN">

**Dalla notifica alla chat**

Con il solo conteggio il nome e il testo restano privati. Con le anteprime puoi leggere una riga di SMS o LXMF. Tocca la scheda, trascina la freccia verso destra e inserisci il PIN per aprire il messaggio.

<img src="screens/it/lock-count.png" width="196" alt="Solo conteggio"> <img src="screens/it/lock-lxmf.png" width="196" alt="Anteprima LXMF">

**Sblocco**

Passa dal tastierino numerico alla tastiera completa con il pulsante in basso. Puoi anche scrivere con la tastiera fisica.

<img src="screens/it/unlock-keyboard.png" width="196" alt="Sblocco con frase"> <img src="screens/it/unlock.png" width="196" alt="Sblocco con codice"> <img src="screens/it/emergency-pad.png" width="196" alt="Tastierino di emergenza vuoto">

**Verifica del codice**

Il primo sblocco dopo un riavvio può richiedere alcuni secondi. Ogni tentativo errato allunga l’attesa fino a cinque minuti. Il riavvio conserva il conteggio degli errori.

<img src="screens/it/unlock-check.png" width="202" alt="Verifica del codice">

### Emergency

Dalla schermata del PIN tocca **Emergency**. Si apre un tastierino 3×4 vuoto, senza contatti né cronologia. Come in [Telefono](#chiamate-in-vivavoce), le lettere aiutano a trovare le cifre. In basso trovi `*`, `0` e `#`. Tieni premuto `0` per inserire `+`.

Puoi chiamare solo i numeri autorizzati, digitati senza `*`, `#` o `+`. Tocca il tasto a destra del numero per cancellare l’ultimo carattere o tienilo premuto per cancellare tutto. Premi il tasto di chiamata per avviare il tentativo oppure **Annulla** per uscire.

Il tastierino riconosce **112** e **911**. Se il modem conferma l’assenza della SIM, accetta anche **000, 08, 110, 999, 118 e 119**, come previsto da [3GPP TS 22.101 §10.1.1](https://www.etsi.org/deliver/etsi_TS/122100_122199/122101/19.03.00_60/ts_122101v190300p.pdf#page=31). Se la rete attuale ha il codice paese **222** confermato, accetta anche **113, 115 e 118**. L’elenco può non includere tutti i numeri locali o dell’operatore. La connessione non è garantita.

### Home e scorciatoie

Sblocca il dispositivo e tocca **Apri app** sulla Home. In **Applicazioni** tocca un’icona o premi la lettera nel riquadro. Con `M` apri Messaggi, con `U` Utilità e con `S` Impostazioni. La freccia in alto a sinistra riporta al livello precedente.

<img src="screens/it/home.png" width="196" alt="Avvio app"> <img src="screens/it/apps.png" width="196" alt="Applicazioni e scorciatoie">

**Controlli rapidi**

Tocca la barra di stato per gestire modem, Wi-Fi, LoRa, GNSS, BLE, audio, luce della tastiera e inversione. Il primo tasto apre i servizi cellulari e, con il modem acceso, la tecnologia radio. Regola il volume locale da 0 a 100% e la luce dello schermo da 0 a 3. Le chiamate hanno un volume separato. La barra mostra anche lo stato della microSD.

<img src="screens/it/quick-controls.png" width="202" alt="Controlli rapidi">

**Inversione dello schermo**

Con `Inverti` scambi il bianco e il nero su tutto il pannello a inchiostro elettronico. L’effetto si estende alla schermata di avvio, al tastierino del PIN e ai giochi.

<img src="screens/it/inverted.png" width="202" alt="Inversione">

### Gestione attività

A MAX sbloccato tocca la barra di stato, poi **Attività**. In cima trovi le app in primo piano e in esecuzione, seguite da quelle che conservano dati in memoria. Tocca il nome per tornare all’app. Le frecce cambiano pagina e il pulsante centrale aggiorna i valori.

Per liberare memoria salva le modifiche, tocca **×** accanto a un’app e conferma con **Chiudi**. La chiusura può interrompere una connessione. Se leggi **In uso**, concludi prima la registrazione, la copia o l’operazione protetta nell’app. Se il gestore si è aperto da solo, attendi qualche secondo dopo la chiusura e riprova l’operazione iniziale.

Ogni coppia di numeri indica, in KiB, lo spazio libero e il blocco libero più grande. **RAM** è la memoria interna, **PSRAM** quella esterna e **UI** l’area riservata alla grafica, conteggiata a parte. Un’app può aver bisogno di un singolo blocco contiguo. I valori per app sono stime e alcune riserve tornano disponibili solo per la stessa funzione. [Come leggere i consumi di memoria](tasks.md).

### Tastiera fisica e touch

La tastiera a schermo lascia visibile il campo attivo. Sulla tastiera fisica usa `Shift` per le maiuscole e `SYM` o `Alt` per i simboli stampati. Premi il modificatore una volta o tienilo premuto. Con `SYM + MIC` scrivi zero.

<img src="screens/it/keyboard.png" width="196" alt="Tastiera"> <img src="screens/it/keyboard-shift.png" width="196" alt="Maiuscole">

**Numeri, segni e simboli**

Con `123` apri numeri e punteggiatura. Sfoglia le pagine dei simboli per parentesi, valute e frazioni. Le frecce spostano il cursore senza chiudere la tastiera.

<img src="screens/it/keyboard-numbers.png" width="182" alt="Cifre e punteggiatura"> <img src="screens/it/keyboard-symbols.png" width="182" alt="Simboli"> <img src="screens/it/keyboard-more.png" width="182" alt="Altri caratteri">

**Lettere accentate**

Le pagine dedicate alle lettere accentate includono anche le maiuscole. Dopo aver scritto, nascondi la tastiera per controllare i campi del modulo prima di salvare.

<img src="screens/it/keyboard-accents.png" width="196" alt="Accenti"> <img src="screens/it/keyboard-capitals.png" width="196" alt="Accenti maiuscoli">

[↑ Indice](#indice) · [English](guide.en.md#1-first-unlock-home-and-keyboards) · [Español](guide.es.md#1-primer-desbloqueo-inicio-y-teclados)

## 2. Telefono, contatti e SMS

[Cronologia SMS](#cronologia-sms) · [Chiamate in vivavoce](#chiamate-in-vivavoce) · [Toni DTMF](#toni-dtmf) · [Registrazione chiamate](#registrazione-chiamate) · [Rubrica condivisa](#rubrica-condivisa) · [Nuovo SMS](#nuovo-sms)

### Cronologia SMS

Apri **Messaggi → SMS** e scegli una conversazione. Il MAX cerca gli SMS ricevuti e inviati nella memoria interna e sulla microSD, anche oltre le pagine più recenti. Per i nuovi SMS ricorda quali hai letto anche dopo un riavvio. I vecchi SMS privi di questa informazione risultano già letti. Servono i file originali e le chiavi per leggerli. Gli SMS eliminati o mai salvati non si possono recuperare.

### Chiamate in vivavoce

In **Telefono** il tastierino ha 3 colonne e 4 righe. Le lettere da `2 ABC` a `9 WXYZ` servono da riferimento. Ogni tocco inserisce solo la cifra. Nell’ultima riga trovi `*`, `0` e `#`. Tieni premuto `0` per inserire il `+` del prefisso internazionale. Il tasto a destra del numero cancella un carattere alla volta. Tienilo premuto per cancellare tutto.

Inserisci il numero con il prefisso internazionale e tocca `Chiama`. Per le chiamate ordinarie seleziona `Voce e SMS` o `Voce, SMS e dati`. Servono una SIM compatibile e la registrazione alla rete dell’operatore.

<img src="screens/it/phone.png" width="202" alt="Composizione"> <img src="screens/it/phone-add.png" width="184" alt="Aggiungi numero">

Con il campo vuoto, **Contatti** apre la rubrica. Mentre componi, il pulsante diventa **Aggiungi** per salvare il numero o **Modifica** se il MAX lo riconosce. Per i numeri italiani riconosce anche +39 e 0039. **Recenti** usa i nomi attuali della rubrica.

**Registro chiamate**

Apri `Recenti` per distinguere le chiamate ricevute, effettuate e perse. Ogni riga riporta l’ora o il giorno e, quando disponibile, la durata. Tocca una voce per riportare il numero nel tastierino.

<img src="screens/it/recent-calls.png" width="202" alt="Chiamate recenti">

**Risposta e segreteria**

Il nome compare se il numero è in rubrica. Puoi rispondere, rifiutare o scegliere `Segreteria`. Quest’ultima azione rifiuta la chiamata e dipende dall’inoltro su occupato configurato con l’operatore.

<img src="screens/it/incoming-call.png" width="202" alt="Chiamata in arrivo">

**Durante la chiamata**

Controlla il nome o il numero e la durata della chiamata. Usa `Silenzia` per disattivare il microfono, i pulsanti del volume per regolare il vivavoce e `Termina` per chiudere.

<img src="screens/it/active-call.png" width="202" alt="Chiamata in corso">

### Toni DTMF

Durante la chiamata tocca **Tasti** per rispondere ai menu vocali. I tasti del tastierino 3×4 occupano le stesse posizioni dei tastierini di **Telefono** ed **Emergency**. Tocca una cifra, `*` o `#` per inviare il tono corrispondente. Anche tenendo premuto `0` invii solo lo zero.

Tocca **Nascondi tasti** o premi **Esc** o **Indietro** per tornare ai comandi audio e di registrazione. Durante la registrazione resta visibile **REC**. **Termina** chiude la chiamata anche con il tastierino aperto.

<img src="screens/it/dtmf.png" width="202" alt="Tastierino DTMF durante la chiamata">

### Registrazione chiamate

La funzione è disattivata all’installazione. Imposta un PIN, inserisci una microSD e apri **Impostazioni → Connessioni → Cellulare → Telefono → Registrazione chiamate**. Leggi l’avvertenza. Prima di registrare verifica di avere tutte le autorizzazioni necessarie, anche se hai già salvato un consenso. Il tono locale non dimostra il consenso.

Scegli **Manuale** oppure **Automatica** con filtro per direzione, numeri sconosciuti o contatti. Controlla la conferma per chiamata e l’esclusione dei numeri di emergenza. Scegli AMR per risparmiare spazio o WAV per audio PCM. A chiamata connessa, **R** avvia o ferma, **P** mette in pausa. La ripresa crea un nuovo segmento. Controlla **REC** e apri **Telefono → Recenti → Registrazioni** per riascoltare. Puoi aprire **Registrazioni** anche dal menu **Connessioni → Cellulare → Telefono** nelle impostazioni.

<img src="screens/it/call-legal.png" width="184" alt="Avvertenza"> <img src="screens/it/call-recording.png" width="184" alt="Registrazione in corso">

> [!WARNING]
> Il MAX richiede al modem entrambe le voci in modalità 3. Verifica il risultato con una chiamata di prova autorizzata. L’archivio sulla microSD usa AES-256-GCM. Un reset può lasciare audio temporaneo in chiaro sul modem. Anche le esportazioni sono in chiaro.

### Rubrica condivisa

Con `Aggiungi` salva un nome e almeno un recapito. Puoi inserire un numero di telefono, un indirizzo LXMF di 32 cifre esadecimali o entrambi. Così un singolo contatto può essere raggiungibile anche fuori dalla rete cellulare.

<img src="screens/it/contacts.png" width="196" alt="Rubrica"> <img src="screens/it/new-contact.png" width="196" alt="Nuovo contatto">

**Scheda del contatto**

Usa i pulsanti accanto al recapito per avviare una chiamata, inviare un SMS o aprire una conversazione LXMF. Con `Modifica` puoi correggere nome, numero o destinazione mesh.

<img src="screens/it/contact.png" width="202" alt="Azioni contatto">

**Scegli il canale**

In Messaggi, `X` apre gli SMS e `R` apre il menu LoRa per LXMF e RRC. Per uno scambio tra dispositivi vicini trovi Chat BT ed ESP-NOW. Ogni canale ha requisiti e garanzie di consegna diversi.

<img src="screens/it/messaging.png" width="202" alt="Messaggi">

### Nuovo SMS

Scegli una conversazione per riprenderla dall’ultimo messaggio oppure tocca `Nuovo`. Puoi digitare un numero o scegliere un contatto. Gli SMS ordinari sono leggibili dall’operatore.

<img src="screens/it/sms.png" width="196" alt="Conversazioni SMS"> <img src="screens/it/sms-new.png" width="196" alt="Nuovo SMS">

**Contatore degli SMS**

Il contatore tiene conto della codifica GSM-7 o UCS-2. Alcuni caratteri riducono lo spazio per segmento. jacceOS chiede conferma per un invio multiplo e consente fino a otto segmenti per volta.

<img src="screens/it/sms-thread.png" width="202" alt="SMS con Bob">

**Dal messaggio alla rubrica**

Apri `Info` per controllare chi ha inviato il messaggio. Puoi richiamare il numero, aprire la scheda esistente o salvare il mittente con un nome riconoscibile.

<img src="screens/it/sms-info.png" width="196" alt="Informazioni SMS"> <img src="screens/it/sms-add.png" width="196" alt="Aggiungi numero ai contatti">

[↑ Indice](#indice) · [English](guide.en.md#2-phone-contacts-and-sms) · [Español](guide.es.md#2-teléfono-contactos-y-sms)

## 3. Messaggi privati e nodo LXMF

**Messaggi → LoRa**

Da qui apri i messaggi diretti, le stanze RRC e il pannello del nodo. Reticulum può usare LoRa senza SIM né Internet oppure un collegamento IP configurato. La destinazione deve essere raggiungibile attraverso la rete scelta.

<img src="screens/it/lora-messages.png" width="202" alt="Messaggi LoRa"> <img src="screens/it/ux-lora.png" width="202" alt="Conversazioni LoRa">

**Nome LXMF**

Scegli il nome da includere negli annunci LXMF oppure lascia il campo vuoto per usare quello del dispositivo. Per identificare con certezza un contatto confronta l’indirizzo completo attraverso un canale fidato.

<img src="screens/it/lxmf-name.png" width="202" alt="Nome LXMF">

### LXMF diretto

Le conversazioni mostrano mittente, ora, anteprima e messaggi da leggere. Apri **Nodo LXMF** per controllare la rete e tocca **Annuncia** per segnalare la tua presenza sulle interfacce attive.

<img src="screens/it/lxmf.png" width="202" alt="Conversazioni LXMF">

**Scegli il destinatario**

Con `Nuovo` trovi sia la rubrica sia i nodi ascoltati sulla mesh. Gli indirizzi abbreviati aiutano a distinguere i nomi uguali. Il conteggio degli hop indica i passaggi del percorso radio.

<img src="screens/it/lxmf-new.png" width="196" alt="Nuovo messaggio LXMF"> <img src="screens/it/lxmf-heard.png" width="196" alt="Destinatari sulla mesh">

**Conversazione e consegna**

Scrivi il testo e tocca la freccia per inviarlo. Ogni fumetto riporta l’ora e i dati disponibili sul trasporto o sulla consegna. Se manca un collegamento, i messaggi in coda devono attendere una via disponibile.

<img src="screens/it/lxmf-thread.png" width="202" alt="Messaggio e audio LXMF">

**Note vocali LXMF**

Usa l’icona audio accanto al testo o il tasto `MIC` per registrare fino a 15 secondi. jacceOS comprime l’audio con Codec2. Scegli se inviare o scartare. Tocca il messaggio vocale ricevuto per ascoltarlo. Sono brevi registrazioni, senza una chiamata in diretta.

<img src="screens/it/keyboard-chat.png" width="196" alt="Tastiera in conversazione"> <img src="screens/it/lxmf-voice.png" width="196" alt="Nota vocale pronta per l’invio">

**Indirizzo e riservatezza**

In `Info` trovi l’indirizzo LXMF completo e puoi salvarlo in rubrica. Reticulum cifra il contenuto da un’estremità all’altra. Se è disponibile un nodo di propagazione, può conservare il messaggio cifrato per un destinatario offline.

<img src="screens/it/lxmf-info.png" width="196" alt="Dettagli LXMF"> <img src="screens/it/lxmf-add.png" width="196" alt="Aggiungi destinazione ai contatti">

### Pannello del nodo

Controlla l’ultimo annuncio, le interfacce e la sincronizzazione con il nodo di propagazione. Puoi inviare un altro annuncio, avviare una sincronizzazione e vedere quanti nodi e percorsi sono noti.

<img src="screens/it/lxmf-node.png" width="202" alt="Nodo LXMF">

**Nodi ascoltati**

Per ogni annuncio puoi leggere tempo trascorso, hop e, quando disponibili, potenza ricevuta in dBm e rapporto segnale/rumore. `PN` identifica un nodo di propagazione. Tocca una destinazione per esaminarla o salvarla.

<img src="screens/it/lxmf-peers.png" width="202" alt="Nodi ascoltati">

**Interfacce di rete**

Leggi frequenza, larghezza di banda e stato della radio. Confronta gli stati di Wi-Fi, LTE e nodo TCP per capire se Reticulum ha una via IP oltre alla radio.

<img src="screens/it/interfaces.png" width="202" alt="Interfacce">

[↑ Indice](#indice) · [English](guide.en.md#3-private-messages-and-the-lxmf-node) · [Español](guide.es.md#3-mensajes-privados-y-nodo-lxmf)

## 4. Stanze RRC e chat di prossimità

[Collegarsi a Chat RRC](#collegarsi-a-chat-rrc) · [Comandi e risposte dell’hub](#comandi-e-risposte-dellhub) · [Dove riprendere la lettura](#dove-riprendere-la-lettura) · [Scopri un hub RRC](#scopri-un-hub-rrc) · [BLE](#ble) · [Accedi a ESP-NOW](#accedi-a-esp-now)

### Collegarsi a Chat RRC

1. In **Messaggi → LoRa → Chat RRC** scegli un hub annunciato o inserisci la destinazione del servizio RRC di 32 cifre esadecimali fornita dal gestore. Se usi TCP, imposta anche host e porta in **Impostazioni → Connessioni → Reticulum → Trasporto IP**.
2. Entra nelle stanze che vuoi seguire. Il MAX cerca il servizio salvato di norma prima via Wi-Fi, poi via LTE e infine via LoRa. Rispetta le radio abilitate, la priorità IP scelta, i dati disattivati e il silenzio radio.
3. Dopo un riavvio o un’interruzione, il MAX prova a ristabilire il collegamento e rientra nelle stanze salvate appena possibile. I tempi tra i tentativi dipendono dal profilo energetico. La consegna richiede un percorso e un servizio raggiungibile.

**Esci** rimuove una stanza dal ripristino automatico. **Disconnetti** lo sospende per l’intera sessione. Una sessione RRC via TCP può mantenere attivi i dati LTE anche con **Su richiesta** e lo schermo bloccato.

### Comandi e risposte dell’hub

In **Messaggi → LoRa → Chat RRC** apri una stanza e scegli **Altro → Comandi**, oppure scrivi `/help` e premi Invio. Scegli `/who` per chiedere all’hub chi è nella stanza.

<img src="screens/it/commands-menu.png" width="196" alt="Menu dei comandi della stanza RRC"> <img src="screens/it/commands-who.png" width="196" alt="Risposta dell’hub alla richiesta /who">

In **Altro → Risposte hub** puoi scorrere tutte le parti della risposta e leggere eventuali errori. L’hub può riservare `/who` agli operatori. **Membri noti** mostra le persone che il MAX ha già visto nella stanza. La loro presenza attuale resta da verificare.

### Dove riprendere la lettura

In **Messaggi → LoRa** trovi due contatori separati per **LXMF diretto** e **Chat RRC**. Apri **Chat RRC** e scegli la stanza con il numero accanto al nome. L’etichetta **Da leggere** indica da dove riprendere la lettura.

<img src="screens/it/lora-messages.png" width="182" alt="Menu LoRa con i conteggi di LXMF e RRC"> <img src="screens/it/ux-rooms.png" width="182" alt="Elenco delle stanze con i messaggi da leggere"> <img src="screens/it/ux-room.png" width="182" alt="Cronologia con l’indicatore Da leggere">

Tocca il nome sottolineato per vedere i dati disponibili. Puoi aggiungere il mittente ai contatti solo se ha un indirizzo LXMF utilizzabile. L’orario è in formato HH:MM. Per gli altri giorni compare anche la data GG/MM/AA.

Il MAX apre la cronologia salvata nella memoria interna anche durante la riconnessione. Il conteggio scende quando i messaggi sono visibili sullo schermo sbloccato. Se salti una pagina, i suoi messaggi restano da leggere. Con la freccia in giù vai all’ultimo messaggio e segni come letta tutta la cronologia della stanza fino a quel punto. Le risposte di registrazione restano in **Altro → Risposte hub**. La riconnessione non aggiunge avvisi sulla cronologia locale alla chat.

Per sfogliare la cronologia usa **Messaggi precedenti** in alto e **Messaggi successivi** in basso. Se compare **Cronologia non disponibile**, tocca **Riprova**. La stanza mostra i messaggi ricevuti e salvati dal MAX. Quelli inviati durante un’interruzione possono mancare.

Negli **SMS** e in **LXMF diretto** puoi sfogliare le conversazioni con gli stessi comandi. Per leggere un testo LXMF lungo tocca **Messaggio completo**, poi **Parte successiva** o **Parte precedente**.

### Scopri un hub RRC

Scegli un hub annunciato sulla mesh. L’elenco indica il trasporto, il numero di hop e gli hub già salvati. Tocca una voce per connetterti, salvarla o rimuoverla dai preferiti.

<img src="screens/it/rrc-usb.png" width="202" alt="Chat RRC">

**Connessione per indirizzo**

Se l’hub non appare, chiedi al gestore la destinazione del servizio RRC di 32 cifre esadecimali. L’host e la porta del nodo TCP si configurano a parte in Reticulum su IP.

<img src="screens/it/rrc-usb-address.png" width="202" alt="Indirizzo hub">

**Nickname e connessione**

Imposta il nome che vedranno in stanza. Il pannello dell’hub permette di cambiare destinazione o disconnettersi. Disconnettersi interrompe la partecipazione alle stanze fino alla connessione successiva.

<img src="screens/it/rrc-hub.png" width="196" alt="Hub"> <img src="screens/it/rrc-nickname.png" width="196" alt="Nickname">

**Elenco delle stanze**

Dopo la connessione, aggiorna `Tutte le stanze` per chiedere l’elenco all’hub. Nelle tue stanze trovi le conversazioni e i conteggi dei messaggi da leggere. Considera ogni testo visibile agli altri partecipanti e al gestore dell’hub.

<img src="screens/it/rrc-rooms.png" width="196" alt="Stanze"> <img src="screens/it/rrc-connected.png" width="196" alt="Stanze dell’hub RRC">

**Entra, scrivi, esci**

Puoi entrare per nome anche senza elenco. Se il nome è nuovo, l’hub potrebbe creare la stanza. Rispetta il limite in byte indicato dall’hub. Uscendo conservi i messaggi locali. Cancellarli qui lascia intatte le copie degli altri.

<img src="screens/it/rrc-join.png" width="196" alt="Entra in una stanza"> <img src="screens/it/rrc-chat.png" width="196" alt="Conversazione nella stanza #rrc">

### BLE

In **Connessioni** trovi il comando BLE e l’accesso a **Chat BT**. Questa radio serve allo scambio di dati. Non puoi usarla per collegare cuffie o microfoni.

<img src="screens/it/bluetooth.png" width="202" alt="BLE">

**Chat BT**

Scegli un nome, cerca un MAX nelle vicinanze e confronta i codici di sei cifre. Accetta l’abbinamento solo se coincidono. Uscendo dall’app o bloccando il MAX interrompi la ricerca. Un collegamento sicuro già stabilito può rimanere attivo in background. Tra due eventi radio la CPU può sospendersi mentre il quarzo principale resta acceso.

<img src="screens/it/bluetooth-chat.png" width="196" alt="Chat BT"> <img src="screens/it/bluetooth-name.png" width="196" alt="Nome Chat BT">

**Abbinamento e file BLE**

Il simulatore mostra l’abbinamento, la chat e la selezione dei file. Il protocollo prevede testi fino a 120 byte, secondo il collegamento, e file fino a 4 KiB tra due dispositivi. Sulla scheda usa `/jacce/bt-outbox/` per gli invii e `/jacce/bt-inbox/` per i file accettati.

<img src="screens/it/bluetooth-pair.png" width="182" alt="Verifica codice BLE"> <img src="screens/it/bluetooth-conversation.png" width="182" alt="Chat BT con dispositivo associato"> <img src="screens/it/bluetooth-files.png" width="182" alt="Invio file via BLE">

### Accedi a ESP-NOW

Attiva il Wi-Fi su dispositivi compatibili e usa lo stesso canale radio. Scegli un nome e inserisci la stessa chiave casuale di 128 bit, scritta con 32 cifre esadecimali. Puoi comunicare senza accesso a Internet.

<img src="screens/it/esp-now.png" width="182" alt="Abilita ESP-NOW"> <img src="screens/it/esp-now-name.png" width="182" alt="Nome ESP-NOW"> <img src="screens/it/esp-now-key.png" width="182" alt="Chiave della stanza">

**Stanza ESP-NOW**

Invia fino a 160 byte per messaggio. Chi conosce la chiave può scrivere con qualsiasi nome. La stanza conserva in memoria fino a 12 righe e le cancella quando esci. Non ci sono inoltro tra nodi o ricevute di consegna.

<img src="screens/it/esp-now-chat.png" width="202" alt="Stanza ESP-NOW">

### BitchX · IRC   /   BitchR · RRC

Per IRC apri **BitchX**. Con `/server +irc.example.org 6697 fox` scegli TLS. Sostituisci il server e il nickname con i tuoi, poi entra con `/join #radio`. Usa `/help` per esplorare i comandi.

Per RRC apri **BitchR**, scegli un hub e una stanza. Con `/window 1` torni all’hub, con `/queue` controlli gli invii in attesa.

| BitchX · IRC | Comando IRC | BitchR · RRC | Stanza RRC |
| :---: | :---: | :---: | :---: |
| <img src="screens/it/bitchx.png" width="174" alt="BitchX · IRC"> | <img src="screens/it/bitchx-input.png" width="174" alt="Comando IRC"> | <img src="screens/it/bitchr.png" width="174" alt="BitchR · RRC"> | <img src="screens/it/bitchr-chat.png" width="174" alt="Stanza RRC"> |


**Quando cambi app** · Le sessioni connesse di BitchX e BitchR possono restare attive e ricevere messaggi. Se hai finito, disconnettiti dal server. Anche per ESP-NOW, esci dalla stanza per interrompere la ricezione.

[↑ Indice](#indice) · [English](guide.en.md#4-rrc-rooms-and-nearby-chat) · [Español](guide.es.md#4-salas-rrc-y-chat-de-proximidad)

## 5. Utilità, sveglie e agenda

[Otto sveglie indipendenti](#otto-sveglie-indipendenti) · [Naviga nel calendario](#naviga-nel-calendario) · [Note di testo](#note-di-testo)

**Utilità**

Premi **U** dalla Home. Qui trovi anche File e Contapassi. RSS è in Media.

<img src="screens/it/utilities.png" width="202" alt="Utilità">

### Otto sveglie indipendenti

Verifica data, ora locale e fuso prima di salvare una sveglia. Imposta ora e minuti, scegli una sola volta o ogni giorno e seleziona una delle tre melodie interne. Tocca una sveglia salvata per modificarla, disattivarla o eliminarla.

<img src="screens/it/alarms.png" width="196" alt="Sveglie"> <img src="screens/it/alarm.png" width="196" alt="Configurazione della sveglia">

**Suoneria dalla scheda**

Apri `Suoneria` → `File audio` e scegli un MP3 o un WAV PCM compatibile sulla microSD. Scegli una suoneria di riserva per quando la scheda è assente o il brano non parte.

<img src="screens/it/alarm-file.png" width="182" alt="Suoneria da microSD"> <img src="screens/it/alarm-audio.png" width="182" alt="Scegli suoneria da microSD"> <img src="screens/it/alarm-custom.png" width="182" alt="Suoneria personalizzata e melodia di riserva">

**Rinvio e arresto**

Rinvia di nove minuti o ferma la sveglia. Anche in blocco o riposo può interrompere audio, registrazioni e SSH, superare il muto e portare temporaneamente il volume almeno al 75%. Durante una chiamata vibra se la vibrazione è attiva. A dispositivo spento non suona. Verifica prima il risveglio sul tuo esemplare.

<img src="screens/it/alarm-ringing.png" width="202" alt="Sveglia e rinvio">

**Calcolatrice scientifica**

Inserisci un’espressione con parentesi e potenze. Apri `SCI` per radici, logaritmi, costanti e funzioni trigonometriche. Passa da gradi a radianti con `DEG` o `RAD`. In gradi, `sin(30)+2^3` dà 8,5.

<img src="screens/it/calculator.png" width="196" alt="Calcolatrice"> <img src="screens/it/calculator-expression.png" width="196" alt="Espressioni e trigonometria">

### Naviga nel calendario

La settimana inizia il lunedì. Usa le frecce per cambiare mese e `-1 anno` o `+1 anno` per cambiare anno. Tocca il nome del mese per scegliere direttamente mese e anno, oppure `Oggi` per tornare alla data corrente.

<img src="screens/it/calendar.png" width="196" alt="Calendario"> <img src="screens/it/calendar-jump.png" width="196" alt="Vai ad anno e mese">

**Evento e attività collegata**

Tocca un giorno per salvare un evento locale fino a 96 caratteri. Puoi registrarne uno per data. Spunta `Mostra anche in Attività` per ritrovarlo nell’elenco con la sua data. Completandolo aggiorni lo stesso evento senza creare duplicati.

<img src="screens/it/calendar-event.png" width="196" alt="Evento collegato alle attività"> <img src="screens/it/calendar-tasks.png" width="196" alt="Attività collegate al calendario">

**Attività indipendenti**

In Attività tocca `Nuovo` per aggiungere un impegno senza scadenza. Puoi salvare fino a 64 attività di 120 caratteri ciascuna. Spunta la casella per completare un’attività. Tocca il testo per modificarla o scegli `Elimina` nella schermata di modifica.

<img src="screens/it/task-editor.png" width="196" alt="Aggiungi attività"> <img src="screens/it/task-list.png" width="196" alt="Elenco attività">

### Note di testo

Puoi salvare fino a 64 note locali di 120 caratteri ciascuna. Tocca una nota per modificarla. Apri `Note vocali` in cima all’elenco per registrare o riascoltare un messaggio.

<img src="screens/it/notes.png" width="196" alt="Note"> <img src="screens/it/note-editor.png" width="196" alt="Scrivi nota">

**Registrazioni locali**

In Note → Note vocali scegli la memoria interna, la microSD o il passaggio automatico dalla prima alla seconda. Autorizza il microfono e tocca Registra. La radio e il lettore si fermano. La registrazione prosegue in background. Tocca Stop per salvarla in `/Voice/`. Con U25 le note locali usano AU con G.711 µ-law mono a 8 kHz, circa 480 kB al minuto. HW indica la compressione I²S, SW la modalità software di riserva.

In Note o in **Impostazioni → Dispositivo → Microfono e note vocali** puoi scegliere **U25** per le note compresse oppure **U22** per brevi note WAV con modem attivo. U22 usa spazio temporaneo non cifrato nel modem. Controlla il tempo stimato per ogni memoria prima di iniziare.

Tocca una nota AU o un vecchio WAV per aprire il lettore. Puoi mettere in pausa, riprendere, fermare o saltare di 10 o 60 secondi. Per eliminare la nota, premi Elimina, spunta la conferma e premi OK. La cancellazione è irreversibile. Le note locali sono separate dai messaggi LXMF.

<img src="screens/it/voice-notes.png" width="196" alt="Note vocali"> <img src="screens/it/voice-notes-sd.png" width="196" alt="Note vocali senza scheda">

<img src="screens/it/voice-controls.png" width="184" alt="Comandi audio"> <img src="screens/it/voice-delete.png" width="184" alt="Conferma eliminazione">

[↑ Indice](#indice) · [English](guide.en.md#5-utilities-alarms-and-planner) · [Español](guide.es.md#5-utilidades-alarmas-y-agenda)

## 6. Mappe, feed, musica e lettura

[Carte offline](#carte-offline) · [RSS e Atom](#rss-e-atom) · [Media](#media) · [Biblioteca](#biblioteca)

**Posizione locale**

In Utilità → Navigazione attiva `GNSS`, poi `GPS locale` per la sessione. Latitudine e longitudine appaiono appena il ricevitore rileva la posizione. Puoi consultare le carte sulla microSD anche senza ricezione satellitare.

<img src="screens/it/navigation.png" width="196" alt="Navigazione e GPS"> <img src="screens/it/gps.png" width="196" alt="Coordinate GPS">

### Carte offline

Apri una carta monocromatica PBM P4 fino a 224 × 240 pixel. Per mostrare la posizione usa una carta equirettangolare con il nord in alto. Affianca a `carta.pbm` il file `carta.pbm.bounds` con quattro valori in gradi decimali separati da spazi, nell’ordine ovest, sud, est, nord.

<img src="screens/it/map.png" width="196" alt="Mappa PBM"> <img src="screens/it/gps-map.png" width="196" alt="Posizione sulla mappa">

### RSS e Atom

1. Apri **Media → RSS → Aggiungi preferito**. Inserisci l’URL diretto del feed RSS o Atom, distinto dall’indirizzo della pagina web, e tocca **Salva preferito**.
2. Tocca l’indirizzo per aprire il feed. Se non è già in memoria, il MAX lo scarica tramite Wi-Fi o dati mobili. Tocca un titolo per leggere il riepilogo e il collegamento. Usa **Aggiorna** per richiedere la versione più recente o **Riprova** dopo un tentativo fallito.
3. Per gli aggiornamenti automatici tocca la riga **RSS** sotto il preferito e scegli un intervallo da 1 a 1.440 minuti. Con **No** restano solo gli aggiornamenti manuali. **Massimo risparmio** sospende quelli in background. Per cancellare un indirizzo scegli **Rimuovi preferito**. Se il Wi-Fi e i dati mobili sono entrambi disattivati, gli aggiornamenti programmati in background attendono che tu riattivi uno dei due servizi.

Puoi salvare fino a 16 preferiti e leggere fino a 32 voci per feed, anche mentre ascolti la radio. Il lettore tiene in memoria fino a tre feed. Chiudendo RSS da [Attività](#gestione-attività) liberi la memoria della lettura e sospendi gli aggiornamenti fino alla riapertura. Preferiti e intervalli restano salvati.

<img src="screens/it/rss.png" width="196" alt="Lettore RSS e Atom"> <img src="screens/it/rss-add.png" width="196" alt="Aggiungi feed">

### Media

Dalla Home premi **E**. Scegli **P** per il lettore, **S** per la radio web, **L** per la biblioteca o **R** per RSS. Radio e aggiornamenti RSS richiedono una connessione IP.

<img src="screens/it/media.png" width="202" alt="Media">

**Lettore musicale**

Sfoglia le cartelle, apri un brano e tocca `Riproduci`. Il lettore supporta MP3 e WAV PCM a 16 bit, mono o stereo, da 8 a 48 kHz. Puoi arrestare il brano dalla stessa schermata. Puoi aprire anche AU µ-law e AMR-NB. La riproduzione continua quando cambi app.

<img src="screens/it/player.png" width="196" alt="Brani sulla scheda"> <img src="screens/it/playback.png" width="196" alt="Riproduzione locale">

**Radio web**

Salva l’URL HTTP o HTTPS diretto di un flusso MP3. Se un indirizzo apre la pagina dell’emittente, cerca quello del flusso audio. Reindirizzamenti, playlist, AAC e HLS non sono supportati. La radio continua in background. Se perde la connessione, tenta di riconnettersi ogni 3 secondi per un massimo di 15 minuti. Ferma interrompe anche i tentativi.

<img src="screens/it/radio.png" width="196" alt="Radio web"> <img src="screens/it/radio-add.png" width="196" alt="Aggiungi radio">

**Stazioni e informazioni sul brano**

Conserva fino a 16 stazioni preferite. Se l’emittente invia metadati ICY, durante l’ascolto puoi vedere titolo, stazione e bitrate. Il contatore indica i byte ricevuti nella sessione corrente.

<img src="screens/it/radio-favorites.png" width="196" alt="Preferiti radio"> <img src="screens/it/radio-playing.png" width="196" alt="Metadati ICY">

### Biblioteca

Leggi pagine di testo, Markdown sorgente, CSV, log e immagini PBM. Negli archivi ZIP ed EPUB puoi aprire piccoli file TXT, HTML o XHTML come testo, fino a 8 KiB. Per i PDF prepara prima le pagine sul computer con [`scripts/prepare-document.py`](../scripts/prepare-document.py).

<img src="screens/it/library.png" width="196" alt="Biblioteca"> <img src="screens/it/reader.png" width="196" alt="Lettura">

[↑ Indice](#indice) · [English](guide.en.md#6-maps-feeds-music-and-reading) · [Español](guide.es.md#6-mapas-noticias-música-y-lectura)

## 7. File, movimento, PING, TRACEROUTE e SSH

[Strumenti e radio web](#strumenti-e-radio-web) · [PING](#ping) · [Le unità del MAX](#le-unità-del-max) · [Contapassi](#contapassi) · [Accesso SSH-2](#accesso-ssh-2)

### Strumenti e radio web

- **PING** misura la latenza verso un host con cinque richieste ICMP. Mostra le risposte ricevute, la perdita di pacchetti e i tempi minimo, medio e massimo.
- **TRACEROUTE** mostra il percorso verso una destinazione IPv4, con l’indirizzo e il tempo di risposta di ogni nodo che risponde, fino a 30 salti.
- Apri **Media → Radio web** per ascoltare una stazione. Per aggiungerne una, segui la procedura in [Media](#media).

Apri **Strumenti** e premi **P** per PING o **T** per TRACEROUTE. Entrambe le app usano la connessione Wi-Fi o LTE attiva.

<img src="screens/it/tools.png" width="158" alt="Strumenti"> <img src="screens/it/ping.png" width="158" alt="PING"> <img src="screens/it/traceroute.png" width="158" alt="TRACEROUTE"> <img src="screens/it/stream-icy.png" width="158" alt="Radio web">

### PING

PING e TRACEROUTE ripetono la prova finché non li fermi. Nei profili **Bilanciato** ed **Eco rapido** continuano anche in background. Con **Massimo risparmio** si fermano quando esci dall’app. Una sessione SSH può rimanere aperta passando a un’altra app. Chiudila quando hai finito.

Inserisci un nome host o un indirizzo IPv4 e tocca `Avvia`. Ogni riga indica il tempo di andata e ritorno in millisecondi. RX/TX confronta le risposte ricevute con le richieste inviate.

<img src="screens/it/ping.png" width="202" alt="PING">

**TRACEROUTE**

Inserisci la destinazione e avvia la prova. Un asterisco indica un salto senza risposta entro il tempo previsto. Il percorso può proseguire anche dopo un asterisco. Il simbolo `!` indica una destinazione irraggiungibile.

<img src="screens/it/traceroute.png" width="202" alt="TRACEROUTE">

### Le unità del MAX

Apri **Utilità → File**. Tocca Interna, Modem o microSD per espandere l’albero. Tocca di nuovo per richiudere. Le cartelle precedono i file nella pagina. Il percorso interno inizia con `int:/`, quello della scheda con `/`.

<img src="screens/it/files-drives.png" width="184" alt="Unità"> <img src="screens/it/files.png" width="184" alt="Albero delle cartelle">

**Nuova cartella**

Entra nella posizione desiderata, scegli `Nuova cartella` e scrivi il nome. Puoi così tenere separati registrazioni, testi e carte senza collegare la scheda a un computer.

<img src="screens/it/new-folder.png" width="202" alt="Crea cartella">

**Tocco breve e pressione lunga**

Tocca un file per aprirlo nel lettore adatto. Tieni premuto un file o una cartella per le proprietà e le azioni. Se manca un lettore, si apre il pannello con **Apri** disabilitato. Un trattino indica una data non disponibile. Puoi eliminare soltanto cartelle vuote. La cartella di sistema `/jacce/` resta nascosta.

<img src="screens/it/file-actions.png" width="196" alt="Azioni sui file"> <img src="screens/it/file-preview.png" width="196" alt="Anteprima testo">

**Estrai da un archivio**

Tocca un file ZIP e scegli una voce da estrarre. Indica un percorso libero. Sono supportate voci fino a 8 KiB senza compressione o con Deflate. Gli archivi cifrati e ZIP64 non sono supportati. Gli EPUB si aprono nella Biblioteca.

<img src="screens/it/archive.png" width="202" alt="Contenuto di un archivio ZIP">

**Rinomina, sposta e copia**

**Rinomina** cambia solo il nome. **Copia come** accetta il percorso completo. Per più file, tocca **Seleziona**, spunta i file e scegli **Copia** o **Taglia**. Apri la cartella di destinazione e tocca **Incolla**. Verifica l’elenco e conferma. La copia continua se esci. Un nome già presente blocca il trasferimento. Tra unità diverse il MAX confronta ogni copia con l’originale prima di rimuoverlo.

<img src="screens/it/rename.png" width="196" alt="Rinomina"> <img src="screens/it/copy.png" width="196" alt="Copia">

<img src="screens/it/files-multi.png" width="184" alt="Selezione"> <img src="screens/it/files-folder.png" width="184" alt="Destinazione"> <img src="screens/it/files-paste.png" width="184" alt="Conferma">

> [!WARNING]
> **Modem** richiede il PIN. Per aprire un file compatibile devi autorizzare la copia in chiaro nella cartella `/Modem/` della microSD. Chi ha la scheda può leggerla. Eliminare file di sistema dal modem può impedirne il funzionamento.

### Contapassi

Scegli un obiettivo fra 1.000 e 20.000 passi. Puoi fermare e riavviare il conteggio senza perdere il totale. In `Avanzate` trovi il comando per azzerarlo.

<img src="screens/it/steps.png" width="202" alt="Contapassi">

**Risveglio con il movimento**

Il risveglio con un movimento funziona anche a conteggio fermo. Lo regoli in **Impostazioni → Dispositivo → Movimento**. Per gli avvisi di caduta apri **Impostazioni → Notifiche → Emergenza e SOS**, configura un destinatario SMS o LXMF e conferma l’attivazione del rilevamento.

<img src="screens/it/motion.png" width="202" alt="Risveglio e cadute">

### Accesso SSH-2

Inserisci host, utente e password. Per cambiare la porta 22 apri `Avanzate`. Verifica l’impronta SHA256 della chiave host con una fonte fidata prima di inserirla. Se l’impronta è diversa, MAX si ferma prima di inviare la password. Chiarisci la differenza con chi gestisce il server prima di riprovare.

<img src="screens/it/ssh.png" width="196" alt="Connessione SSH"> <img src="screens/it/ssh-fingerprint.png" width="196" alt="Impronta host">

**Terminale a righe**

Invia una riga per volta, leggi le risposte e usa `Interrompi` per inviare Ctrl+C. `Chiudi`, il blocco, una chiamata o una sveglia possono terminare la sessione. Il client usa l’autenticazione con password e non offre SFTP o un terminale grafico.

<img src="screens/it/ssh-terminal.png" width="202" alt="Terminale">

[↑ Indice](#indice) · [English](guide.en.md#7-files-motion-ping-traceroute-and-ssh) · [Español](guide.es.md#7-archivos-movimiento-ping-traceroute-y-ssh)

## 8. Giochi e classifiche

### Sala giochi

Apri Giochi e scegli un titolo. Durante la partita `B` attiva o disattiva la musica e `M` gli effetti sonori. La barra spaziatrice mette in pausa e riprende la partita.

<img src="screens/it/games.png" width="202" alt="Giochi">

**Trail**

Usa `W A S D` per cambiare direzione e raccogliere i segnali. Ogni raccolta allunga la scia e lascia meno spazio per la prossima curva. Evita bordi e incroci con la tua traccia.

<img src="screens/it/trail.png" width="202" alt="Trail">

**Rebound**

Lancia la palla con `W` o Invio. Sposta la barra con `A` e `D` per rimandarla verso i bersagli. Tieni d’occhio le vite rimaste e usa `S` per una pausa.

<img src="screens/it/rebound.png" width="202" alt="Rebound">

**Stack**

Sposta il pezzo con `A D`, ruotalo con `P L` e usa `S` per scendere di una casella o `W` per la caduta immediata. Con `O` o `H` metti un pezzo in riserva. Completa righe intere per liberare spazio.

<img src="screens/it/stack.png" width="202" alt="Stack">

### Pausa e uscita

Il tasto touch sinistro sospende il gioco e chiede conferma prima di uscire. Premi un tasto per continuare. Confermando l’uscita perdi la partita in corso.

<img src="screens/it/pause.png" width="202" alt="Pausa">

**Record locali**

Ogni gioco conserva i dieci punteggi migliori. Se entri in classifica, firma il risultato con tre lettere o cifre prima di iniziare una nuova partita.

<img src="screens/it/trail-scores.png" width="196" alt="Classifica Trail"> <img src="screens/it/stack-scores.png" width="196" alt="Classifica Stack">

[↑ Indice](#indice) · [English](guide.en.md#8-games-and-scores) · [Español](guide.es.md#8-juegos-y-puntuaciones)

## 9. Impostazioni, USB e autonomia

[Cerca un’impostazione](#cerca-unimpostazione) · [Profili energetici](#profili-energetici) · [Scegliere la modalità USB](#scegliere-la-modalità-usb) · [Installazione e aggiornamento dal browser](#installazione-e-aggiornamento-dal-browser) · [Configurare il MAX dal browser](#configurare-il-max-dal-browser) · [Trasferire file via USB](#trasferire-file-via-usb) · [Fuso orario e GNSS](#fuso-orario-e-gnss) · [Feedback e ripristino dei tasti](#feedback-e-ripristino-dei-tasti) · [Autorizza la configurazione USB](#autorizza-la-configurazione-usb) · [Illuminazione e pulizia del pannello](#illuminazione-e-pulizia-del-pannello) · [Riavvio e spegnimento](#riavvio-e-spegnimento)

### Cerca un’impostazione

Apri **Impostazioni** con `S` dalla schermata delle applicazioni. Le quattro sezioni, **Cerca** e **?** stanno tutte nella prima pagina. Apri una sezione e scorri per vedere le altre voci. La freccia in alto a sinistra ti riporta al livello precedente.

- **Dispositivo** riunisce lingua, orologio, schermo, tasti, movimento e microfono. Qui puoi cambiare il PIN, fare un backup o spegnere il MAX.
- **Connessioni** gestisce le radio, la SIM e le chiamate, la priorità Internet, il GNSS e le modalità USB.
- **Notifiche** permette di scegliere i suoni, la vibrazione e cosa mostrare a schermo bloccato. Qui imposti anche i contatti SOS.
- **Energia** mostra la batteria, l’autonomia e i consumi. Da qui puoi scegliere il profilo energetico.

Per trovare una voce tocca **Cerca** e scrivi, ad esempio, `PIN`, `LoRa` o `USB`. Tocca un risultato per aprire la relativa pagina. Usa **?** per consultare la guida.

<img src="screens/it/settings.png" width="196" alt="Impostazioni"> <img src="screens/it/settings-search.png" width="196" alt="Cerca impostazione">

| Dispositivo | Connessioni |
| :---: | :---: |
| <img src="screens/it/settings-device.png" width="196" alt="Dispositivo"> | <img src="screens/it/settings-connections.png" width="196" alt="Connessioni"> |
| **Notifiche** | **Energia** |
| <img src="screens/it/settings-notifications.png" width="196" alt="Notifiche"> | <img src="screens/it/settings-energy.png" width="196" alt="Energia"> |

### Profili energetici

Apri **Impostazioni → Energia → Profilo energetico**. **Bilanciato** è il profilo predefinito. Scegli **Eco rapido** per controlli più frequenti o **Massimo risparmio** per ridurre le attività in background. Tutti e tre i profili mantengono le radio che hai selezionato.

| Profilo | Spegnimento luci per inattività | Minimo CPU richiesto in standby | Attesa in ricezione inattiva SSH / IRC |
| --- | ---: | ---: | ---: |
| Eco rapido | 45 s | 40 MHz | 30 / 50 ms |
| Bilanciato | 30 s | 20 MHz | 125 / 125 ms |
| Massimo risparmio | 15 s | 10 MHz | 250 / 250 ms |

I valori per la CPU si riferiscono al MAX a batteria, bloccato o in riposo, senza sessioni dati mobili né trasferimenti in corso. Il MAX sceglie automaticamente una frequenza supportata e può salire fino a 240 MHz. Con una sessione dati mobile in apertura, attiva o in chiusura, solo **Massimo risparmio** richiede un minimo di 40 MHz durante le pause. I trasferimenti attivi mantengono i propri tempi.

La schermata **Energia** mostra la carica e le stime di autonomia. Per una stima a schermo bloccato lascia il MAX in blocco per almeno 10 minuti con le stesse radio attive. In **Autonomia** controlla corrente e consumi a riposo. In **Risparmio energetico** puoi regolare l’intervallo di controllo del modem. Per [confrontare i consumi sul tuo MAX](energy.md) attiva **Registro energia** su microSD. Disattivalo a fine prova. In **Diagnostica** trovi le misure di dettaglio.

In **Utilità → Contapassi** tocca **Ferma conteggio** per conservare i passi già contati. Per spegnere il sensore, disattiva anche il risveglio in **Dispositivo → Movimento** e il rilevamento delle cadute in **Notifiche → Emergenza e SOS**. Gli avvisi automatici di caduta si interrompono.

<img src="screens/it/energy.png" width="158" alt="Energia"> <img src="screens/it/energy-profiles.png" width="158" alt="Profilo energetico"> <img src="screens/it/steps-stopped.png" width="158" alt="Contapassi disattivato"> <img src="screens/it/energy-help.png" width="158" alt="Aiuto">

### Scegliere la modalità USB

<img src="screens/it/usb-choice.png" width="196" alt="Solo ricarica, Seriale e Archivio"> <img src="screens/it/usb-settings.png" width="196" alt="Modalità predefinita, attesa e accesso ai file">

Il MAX mostra la scelta quando rileva alimentazione sulla presa USB, anche con un semplice caricatore. Per ricaricare il dispositivo puoi lasciarlo bloccato. Per scambiare dati usa un computer fidato e un cavo dati.

In **Impostazioni → Connessioni → USB** puoi riaprire il menu con **Modalità attuale** e regolare le seguenti opzioni.

- In **Modalità predefinita**, per impostare **Seriale** o **Archivio** leggi l’avviso di sicurezza e conferma. Con il MAX sbloccato, il computer potrebbe ottenere accesso automatico alla porta o ai file allo scadere dell’attesa.
- Il valore iniziale di **Tempo di scelta** è 10 secondi. Scegli da 1 a 120 secondi oppure **0** per lasciare la scelta aperta senza conto alla rovescia e senza selezione automatica.
- In **Accesso ai file** puoi richiedere per **Archivio** il codice di sblocco o una password USB dedicata, oppure lasciare disattivata questa verifica aggiuntiva. Se attiva, serve anche allo scadere dell’attesa. Per cambiare la protezione serve il codice di sblocco. Scegli una password di 6–64 caratteri ASCII stampabili, senza spazi alle estremità e con almeno due caratteri diversi. La protezione dell’accesso non cifra i file.

**Per autorizzare Seriale o Archivio sblocca il MAX con il PIN.** La regola vale anche allo scadere dell’attesa. Il blocco interrompe la configurazione dal browser. Se avevi già autorizzato **Seriale**, la porta resta disponibile durante il blocco e può riattivarsi dopo un riavvio software o USB con lo stesso collegamento. Il MAX riparte bloccato. Attendi che il computer rilevi di nuovo la porta, poi riaprila nel programma.

Usa solo un computer fidato. Scollegare il cavo, spegnere il computer o sospendere a lungo la porta USB può terminare la sessione anche se il MAX continua a caricarsi. Per revocare subito l’accesso scegli **Solo ricarica**. **Archivio** e [tethering USB](USB-LTE.md) usano la porta in esclusiva. La [manutenzione del modem](#software-modem) richiede un’autorizzazione separata sul MAX sbloccato.

<img src="screens/it/baseband-usb.png" width="196" alt="Conferma per la manutenzione del modem via USB">

Il bootloader nella ROM del dispositivo funziona indipendentemente da jacceOS. Al reset il computer può rilevare brevemente una porta USB. Per entrare nel bootloader tieni premuto **BOOT**, premi e rilascia **RESET**, poi rilascia **BOOT**.

### Installazione e aggiornamento dal browser

La [pagina USB](https://shapeless-knt.github.io/jacce/#it) si apre sempre su **Installa o aggiorna**. Per cambiare solo le impostazioni, premi [**Configura**](#configurare-il-max-dal-browser). Usa un computer fidato e un browser con Web Serial. Verifica sulla scheda che sia un **MAX con modem A7682E**. La porta USB identifica solo il chip.

| Operazione | Quando sceglierla |
| --- | --- |
| **Aggiornamento app** | Per conservare impostazioni, chiavi e file. Richiede un’app jacceOS riconosciuta e lo slot `app0` attivo e stabile. |
| **Installazione completa** | Per inizializzare un MAX vuoto o ripartire da zero. **Cancella tutti i 16 MiB di flash interna.** Senza le chiavi originali i file cifrati sulla scheda possono diventare illeggibili. |

**Hai già la precedente 0.5e?** Crea un backup e scegli **Aggiornamento app**. Il programma riconosce l’immagine precedente e scrive solo l’applicazione. In alternativa usa [`scripts/update-app.py`](../scripts/update-app.py) con `--port` e la porta seriale del MAX. Avvialo prima senza `--write` per verificare il dispositivo e salvare una copia privata della flash. Aggiungi `--write` per installare l’aggiornamento. Entrambe le procedure conservano impostazioni, chiavi e file.

**Se sul MAX manca il menu di backup**, copia a parte i file della scheda e scegli prima **Aggiornamento app**, se compatibile. Crea il backup dalla nuova versione prima di un’eventuale installazione completa. Se non puoi aggiornare solo l’app e vuoi conservare i dati, fermati prima di cancellare la flash.

**Prima di un’installazione completa**

L’opzione **Salva su microSD prima di installare** è attiva per impostazione predefinita. Segui i passaggi **prima di premere Connetti e verifica**.

1. Sul MAX apri **Impostazioni → Dispositivo → [Backup e ripristino](#backup-su-microsd) → Crea backup**. Inserisci il codice solo sul MAX, scegli **Avanti → Riavvia** e lascia la scheda inserita. Al ritorno alla schermata di blocco, sblocca il dispositivo e verifica nella pagina di backup che compaia **Backup salvato in /jacce.txt.**
2. Scegli [**Archivio**](#trasferire-file-via-usb). Nel browser usa **Seleziona jacce.txt** per aprire `/jacce.txt` nella radice di **jacce microSD**, oppure seleziona una copia locale dello stesso file. Conserva un duplicato separato. La pagina controlla la struttura del file cifrato sul computer, senza chiedere il PIN né inviare il file. Il MAX autentica i dati al ripristino.
3. Se hai usato Archivio, espelli tutte le unità del MAX dal computer. Attendi il riavvio e sblocca il dispositivo. Il backup interrompe la sessione seriale anche a cavo collegato. Scegli nuovamente **Seriale** in **Connessioni → USB → Modalità attuale**. Ora spunta la casella nel browser per confermare che si tratta dell’ultima copia di **questo MAX** e che hai completato il passaggio a Seriale.

Se non hai dati da conservare, per esempio su un MAX vuoto, disattiva **Salva su microSD prima di installare** e conferma **Procedi senza backup su microSD** solo se accetti la perdita di dati e chiavi. La copia privata della flash resta obbligatoria.

**Connessione e scrittura**

1. Lascia la batteria collegata, chiudi i monitor seriali e collega un solo MAX con un cavo dati. Se appare la scelta USB, sblocca il MAX e scegli **Seriale**. Conferma il modello, premi **Connetti e verifica** e scegli la porta USB Serial/JTAG del MAX. Il controllo riavvia il dispositivo e sospende chiamate e messaggi.
2. Prima di ogni scrittura, scegli **Salva e verifica la copia della flash · 16 MiB** per conservare sul computer la flash da 16 MiB in un file `.bin`. Può contenere chiavi e password. Se il browser lo scarica, selezionalo di nuovo per il confronto locale. Questo file non include la microSD.
3. Controlla l’operazione scelta. Per aggiornare premi **Aggiorna solo l’app**. Per l’installazione completa servono due conferme. Premi **Ho capito, continua**, poi digita `MAX` e premi **Cancella tutta la flash e installa** solo se intendi eliminare tutti i dati interni.
4. Tieni il cavo collegato fino alla verifica finale. La pagina controlla l’impronta SHA-256 prima della scrittura e rilegge i dati scritti. Dopo il riavvio controlla **Impostazioni → Dispositivo → Generali → Info**. Per recuperare i dati dopo un’installazione completa, crea il codice locale e scegli [**Ripristina backup**](#backup-su-microsd) sul MAX.

### Configurare il MAX dal browser

1. Scegli **Configura**. Compila solo le sezioni da cambiare, anche prima di collegarti. Con **Verifica impostazioni** puoi controllare il formato sul computer. Il browser non legge le impostazioni salvate.
2. Puoi aggiungere una rete Wi-Fi per invio, scegliere i servizi LTE, impostare il profilo energetico, i sensori, lo schermo, i tasti e gli avvisi. In **Reticulum e chat RRC** inserisci host e porta TCP, eventuali dati IFAC e la destinazione RRC di 32 cifre esadecimali. L’opzione **Rimuovi** cancella l’IFAC solo per l’interfaccia scelta. In **LoRa** trovi la radio e il suo IFAC separato.
3. Sblocca il MAX e scegli **Seriale**. Avvia la connessione dal browser e seleziona la porta. Sul MAX apri **Impostazioni → Connessioni → USB**. Sotto **Configura dal computer** tocca **Avvia → Sì**.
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

<img src="screens/it/drive-single.png" width="196" alt="Solo memoria interna"> <img src="screens/it/drive-double.png" width="196" alt="Memoria interna e microSD">

**Per terminare il trasferimento**, attendi che le scritture finiscano ed espelli in sicurezza **tutte** le unità del MAX dal computer. Se sono presenti due unità, puoi espellerne una e continuare a usare l’altra. Dopo aver confermato al computer l’espulsione dell’ultima unità, il MAX si riavvia in **Solo ricarica**. Puoi lasciare il cavo collegato. Per questa connessione la scelta USB resta chiusa anche se avevi impostato **Archivio** come predefinito. Puoi riaprirla con **Connessioni → USB → Modalità attuale**.

Se il computer completa l’espulsione senza inviare il comando al MAX, la schermata **Archivio** rimane visibile. In questo caso scollega il cavo **solo dopo** la conferma di rimozione sicura di tutte le unità sul computer.

[Dettagli sulle memorie](T-Deck-MAX.md#file-e-modalità-usb).

**Lingua**

In **Dispositivo → Generali → Lingua** scegli italiano, inglese o spagnolo. La scelta si applica subito e resta salvata. Anche la ricerca delle impostazioni riconosce le etichette nella lingua scelta.

<img src="screens/it/language.png" width="196" alt="Lingue"> <img src="screens/it/language-help.png" width="196" alt="Aiuto sulla lingua dei menu">

**Nome del dispositivo e scorciatoie**

In **Dispositivo → Generali → Info → Nome dispositivo** scegli un nome fino a 16 caratteri. LXMF, RRC, Chat BT ed ESP-NOW lo usano dove manca un nome personalizzato. In **Dispositivo → Tastiera e pulsanti** puoi nascondere le lettere delle scorciatoie sulle icone.

<img src="screens/it/device.png" width="196" alt="Generali"> <img src="screens/it/device-name.png" width="196" alt="Nome dispositivo">

### Fuso orario e GNSS

In **Dispositivo → Generali → Data e ora** seleziona il fuso locale per calendario e sveglie. Puoi attivare il ricevitore GNSS per correggere l’orologio via satellite. Dopo una perdita completa di alimentazione controlla l’ora prima di impostare una sveglia.

<img src="screens/it/clock.png" width="196" alt="Data e ora"> <img src="screens/it/time-zone.png" width="196" alt="Fuso orario">

**Impostazione manuale**

Senza rete o ricezione satellitare usa il tastierino per inserire anno, mese, giorno, ora e minuti nel formato locale a 24 ore. Se attivi, GNSS e NTP potranno correggere il valore.

<img src="screens/it/clock-entry.png" width="202" alt="Imposta orologio">

**Ora di rete**

Attiva NTP automatico, controlla lo stato e scegli un server per nome o IPv4. Puoi ripristinare `pool.ntp.org`. Il servizio usa una connessione IP attiva senza avviare LTE solo per l’ora. NTP qui non è autenticato.

<img src="screens/it/ntp.png" width="196" alt="Ora di rete"> <img src="screens/it/ntp-server.png" width="196" alt="Server NTP">

### Feedback e ripristino dei tasti

Apri **Notifiche → Suoni e vibrazione** per regolare separatamente vibrazione e suono per la digitazione e i comandi. I profili delle notifiche restano indipendenti. In **Dispositivo → Tastiera e pulsanti** scegli `Ripristina predefiniti` per riportare i tasti alle azioni iniziali.

<img src="screens/it/keys.png" width="196" alt="Tasti e feedback"> <img src="screens/it/keys-reset.png" width="196" alt="Ripristina tasti">

**Tasto laterale BOOT**

A dispositivo sbloccato assegna al tocco singolo il blocco, il ritorno alla Home o nessuna azione. Nella schermata di blocco una pressione di BOOT mette il MAX a riposo e la successiva lo risveglia. Se il tastierino del PIN è aperto, BOOT lo chiude. Cinque pressioni rapide conservano l’accesso al pannello di emergenza con qualsiasi assegnazione.

<img src="screens/it/side-key.png" width="196" alt="Tasto laterale"> <img src="screens/it/keys-help.png" width="196" alt="Aiuto BOOT">

**Tre tasti touch**

Personalizza cuore, cerchio e invio. Puoi assegnare Indietro, Home, azione principale, pagina su o giù, LXMF, nodo, sincronizzazione, blocco e nota vocale. Seleziona `Nessuna` per disattivare un tasto.

<img src="screens/it/left-key.png" width="182" alt="Tasto sinistro"> <img src="screens/it/center-key-lxmf.png" width="182" alt="Centro e messaggi"> <img src="screens/it/right-key-voice.png" width="182" alt="Destra e nota vocale">

**Accensione e reset**

Il pulsante di accensione agisce sul circuito di alimentazione. `RST` riavvia l’hardware e non è programmabile. Tenere premuto BOOT durante il reset attiva la modalità di caricamento del firmware.

<img src="screens/it/keys-reset-help.png" width="202" alt="Aiuto RST">

### Autorizza la configurazione USB

Collega un computer fidato, sblocca il MAX e scegli `Seriale`. Seleziona la porta nel browser. Sul MAX apri Connessioni → USB → Configura dal computer. Tocca `Avvia` e conferma. La finestra di ricezione dura due minuti e accetta una sola configurazione.

<img src="screens/it/usb-settings.png" width="196" alt="Configurazione USB"> <img src="screens/it/usb-consent.png" width="196" alt="Autorizza sessione">

**Controlla e applica**

Verifica sul MAX i valori ricevuti. Le password e le frasi segrete sono oscurate. Tocca `Applica` o annulla. Il blocco o l’uscita chiudono la sessione. Controlla poi lo stato della rete e le impostazioni salvate.

<img src="screens/it/usb-review.png" width="202" alt="Verifica configurazione">

### Illuminazione e pulizia del pannello

Regola la luce frontale in **Dispositivo → Schermo e testo**. Per la tastiera apri **Dispositivo → Tastiera e pulsanti → Luce tastiera**. Se restano tracce di una schermata, scegli `Pulisci schermo` per forzare un aggiornamento completo del pannello.

<img src="screens/it/display.png" width="196" alt="Schermo e font"> <img src="screens/it/refresh.png" width="196" alt="Pulizia e-paper">

**Caratteri e leggibilità**

Confronta Open Sans, Atkinson, DejaVu Mono e ProgCleanCo nell’anteprima. Scegli testo compatto, standard o grande. La barra di stato conserva la propria dimensione e i pulsanti adattano il testo allo spazio disponibile.

<img src="screens/it/fonts.png" width="196" alt="Famiglie di caratteri"> <img src="screens/it/font-size.png" width="196" alt="Dimensione testo">

**Sfondi integrati**

Scegli il rifugio, la parabola o il Cyberdeck. Puoi tornare alla schermata di blocco per vedere come si dispongono immagine, ora e data.

<img src="screens/it/wallpapers.png" width="182" alt="Sfondi"> <img src="screens/it/wallpaper-dish.png" width="182" alt="Sfondo parabola"> <img src="screens/it/wallpaper-cyberdeck.png" width="182" alt="Sfondo cyberdeck">

**Sfondo personale**

Prepara un BMP monocromatico a 1 bit da 240 × 320 pixel con [`scripts/lockscreen-wallpaper.py`](../scripts/lockscreen-wallpaper.py). Copialo in `/jacce/lockscreen.bmp` sulla microSD e scegli `Importa da SD`. Chiunque può vedere l’immagine senza inserire il codice.

<img src="screens/it/wallpaper-import.png" width="202" alt="Importa sfondo">

**Informazioni**

In **Impostazioni → Dispositivo → Generali → Info** trovi la versione di jacceOS e il modello del modem. Scorri oltre i riconoscimenti per controllare la batteria e la presenza della microSD.

<img src="screens/it/about.png" width="202" alt="Informazioni">

### Riavvio e spegnimento

Apri **Impostazioni → Dispositivo → Riavvio e spegnimento** e scegli se riavviare o spegnere. Per lo spegnimento completo scollega l’alimentazione USB. Il pannello conserva l’ultima immagine anche senza alimentazione. Per riaccendere tieni premuto il tasto di accensione.

<img src="screens/it/power.png" width="196" alt="Alimentazione"> <img src="screens/it/off.png" width="196" alt="Spegnimento">

**Riposo**

A batteria, se la ricerca di una rete continua dopo il periodo di inattività del [profilo energetico](#profili-energetici), il simbolo sulla schermata di blocco smette di lampeggiare. Il segnale e la tecnologia di rete continuano ad aggiornarsi. L’orologio e le notifiche si aggiornano nei rispettivi riquadri.

Con la schermata di blocco visibile, premi brevemente BOOT una volta. In riposo il display smette di aggiornare l’orologio e le luci si spengono. Tocca il pannello o usa il risveglio con movimento se attivo. Il dispositivo torna alla schermata di blocco. Le radio e i servizi attivi possono continuare a consumare energia.

<img src="screens/it/sleep.png" width="202" alt="Riposo">

[↑ Indice](#indice) · [English](guide.en.md#9-settings-usb-and-battery-life) · [Español](guide.es.md#9-ajustes-usb-y-autonomía)

## 10. Wi-Fi, LTE e SIM

[Stato del segnale](#stato-del-segnale) · [LTE dai controlli rapidi](#lte-dai-controlli-rapidi) · [Connessione e autonomia](#connessione-e-autonomia) · [Connessioni](#connessioni) · [Modem e registrazione](#modem-e-registrazione) · [Stato SIM, PIN e PUK](#stato-sim-pin-e-puk) · [APN e dati](#apn-e-dati) · [Software modem](#software-modem) · [Console AT](#console-at)

### Stato del segnale

**Wi-Fi nella barra di stato.** Sulla Home, nella schermata di blocco, nei menu e nelle app, l’icona è barrata se il Wi-Fi è spento, grigia se è acceso senza rete e lampeggia come LTE durante la connessione. Le tacche usano le stesse soglie di **Impostazioni → Connessioni → Wi-Fi**, senza nuove scansioni.

| Tacche | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Segnale (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 o sconosciuto |

- **Rete cellulare.** Le barre seguono il segnale e la sigla indica la rete in uso. Il MAX distingue la ricerca della cella, l’assenza di segnale e il modem spento. La [scheda hardware](T-Deck-MAX.md) descrive il modem integrato.
- **SMS e dati.** I messaggi supportano accenti e testi in più parti. Puoi scegliere il [profilo Internet della SIM](apn-directory.md), controllare i consumi e [condividere la connessione LTE via USB](USB-LTE.md).

### LTE dai controlli rapidi

Tocca la barra di stato, poi il primo riquadro in alto a sinistra. Scegli i servizi o, con il modem acceso, apri **Tecnologia di rete** per cambiare la preferenza. Trovi gli stessi servizi in **Impostazioni → Connessioni → Cellulare → Servizi cellulari**.

| Scelta | Servizi sul MAX |
| --- | --- |
| **Spento** | Modem spento. |
| **Solo dati** | Solo dati mobili. Puoi consultare gli SMS salvati. Chiamate ordinarie in uscita e invio di SMS sono disattivati. |
| **Voce e SMS** | Chiamate e SMS, senza dati mobili. |
| **Voce, SMS e dati** | Chiamate, SMS e dati mobili. |

**Solo dati riguarda il MAX.** La rete può ancora inoltrare chiamate e messaggi. Il MAX silenzia le chiamate in arrivo senza rifiutarle e conserva gli SMS ricevuti senza avvisi. Puoi trovare chiamate perse. Per chiamare e inviare SMS scegli **Voce e SMS** o **Voce, SMS e dati**. I comandi di emergenza restano disponibili. Quando riattivi i dati, il MAX ricorda la scelta tra **Su richiesta** e **Sempre attivo**.

### Connessione e autonomia

**Avvio e ripresa della rete.** Quando il MAX si riavvia con il modem ancora acceso, cerca il canale di comando CMUX già aperto prima di intervenire sul tasto di alimentazione. Dopo una chiamata o il recupero del modem, una richiesta dati attiva può ripartire appena la linea è libera. Il firmware non ricompone il numero.

**Dati LTE.** Se il modem rifiuta ripetutamente la configurazione IPv4 su un profilo a doppia pila, il MAX può passare automaticamente a IPv4 sullo stesso APN Internet. Verifica prima la SIM, la registrazione IMS e le operazioni in corso. Il cambio riavvia brevemente la radio e può interrompere la reperibilità. Il profilo IMS resta invariato.

**Ricevere chiamate a schermo bloccato.** Scegli **Voce e SMS** o **Voce, SMS e dati**. Il modem può segnalare chiamate e messaggi anche mentre la CPU è sospesa. In **Energia → Risparmio energetico → Intervallo controllo modem** scegli il limite per il controllo di riserva. In standby l’intervallo dipende anche dal profilo energetico. Se il segnale di risveglio è intermittente, scegli **3 s** per controlli frequenti. In questo caso, con intervalli lunghi potresti perdere chiamate brevi. Il servizio e VoLTE dipendono da copertura, SIM, operatore e modem.

### Connessioni

Apri **Impostazioni → Connessioni** per attivare il Wi-Fi, il BLE, LoRa e il GNSS. In **Cellulare** trovi modem e SIM. Alla prima configurazione Wi-Fi, modem e dati mobili sono spenti. Attiva le connessioni che ti servono, poi scegli la precedenza per le app in **Priorità Internet**.

<img src="screens/it/connections.png" width="202" alt="Connessioni">

**Reti Wi-Fi salvate**

jacceOS prova fino a otto reti salvate nell’ordine indicato. L’ultima aggiunta ha la precedenza. Tocca una rete per cambiare le impostazioni IP o dimenticarla. Le password Wi-Fi sono conservate in chiaro nella memoria del dispositivo.

<img src="screens/it/wifi.png" width="196" alt="Wi-Fi"> <img src="screens/it/wifi-saved.png" width="196" alt="Reti salvate">

**Scansione e reti nascoste**

Scegli `Aggiungi rete` e avvia la scansione. Se la rete è nascosta, apri `Altra rete` e digita il nome esatto e la password. Lascia vuota la password soltanto per una rete aperta.

<img src="screens/it/wifi-scan.png" width="196" alt="Ricerca reti"> <img src="screens/it/wifi-hidden.png" width="196" alt="Aggiungi rete nascosta">

**DHCP e IPv4 statica**

Con DHCP la rete assegna indirizzo e DNS. Per una configurazione manuale inserisci un indirizzo libero, maschera, gateway, DNS primario e un eventuale DNS secondario. Ogni rete conserva la propria configurazione.

<img src="screens/it/wifi-ip.png" width="196" alt="DHCP o IPv4 statica"> <img src="screens/it/wifi-static.png" width="196" alt="Configurazione IPv4">

### Modem e registrazione

In **Impostazioni → Connessioni → Cellulare** controlla la rete in uso e il segnale. Se il modem è spento, scegli un servizio in **Servizi cellulari**. Per cambiare rete usa una SIM sbloccata e attendi la fine di chiamate e operazioni sul modem.

**Tecnologia di rete** stabilisce quali reti può usare il modem. Scegli **Automatico** per consentire 4G LTE e 2G GSM, **Solo LTE 4G** per limitarti alle celle LTE o **Solo GSM 2G** per quelle GSM. Tocca **Applica** per confermare. In solo LTE le chiamate richiedono VoLTE. GPRS ed EDGE sono modalità dati negoziate sulla rete GSM. Non si selezionano separatamente. Le opzioni disponibili dipendono dal modem.

La spunta indica la preferenza confermata dal modem. **Rete attuale** e la sigla in alto a sinistra delle tacche indicano la tecnologia rilevata. **2G** significa GSM, **G** GPRS, **E** EDGE e **4G** LTE. Quando la registrazione manca o i dati del modem non concordano durante un cambio di rete, le tacche restano senza sigla. Per verificare l’accesso a Internet controlla anche **Link dati** in **Diagnostica** e aggiorna un feed via rete cellulare con il Wi-Fi spento.

**Disponibilità del 2G.** Servono copertura GSM, accesso autorizzato dalla SIM e, per i dati, il servizio a pacchetto dell’operatore. La conferma della preferenza non garantisce la registrazione. Se il modem smette di rispondere dopo la scelta del 2G, il MAX può tentare il recupero su **Automatico**. Controlla la rete effettiva prima di contare sul servizio.

**Selezione rete** decide quale operatore usare. È una scelta distinta dalla tecnologia radio.

1. Per lasciare la scelta al modem e alla SIM, tocca **Automatico** e conferma.
2. Per scegliere a mano, tocca **Cerca reti**. La ricerca controlla lo stato di rete, si scollega temporaneamente e al termine prova a ripristinare la selezione iniziale. **Può richiedere alcuni minuti e ritardare le chiamate, anche SOS.** Avviala quando puoi restare senza servizio.
3. Controlla il nome, il codice numerico e la tecnologia di ogni rete. Lo stesso operatore può comparire più volte. Tocca una rete selezionabile, conferma e attendi l’esito. La SIM deve essere autorizzata e il roaming può comportare costi.
4. La scelta manuale resta associata alla SIM. Fuori copertura torna a **Automatico**. Se manca ancora il segnale, verifica anche **Tecnologia di rete**.

Per scegliere una rete GSM precisa mantenendo disponibili entrambe le tecnologie, lascia **Tecnologia di rete → Automatico**. In **Selezione rete → Cerca reti** scegli la riga **GSM** o **EDGE** del tuo operatore e tocca **Applica**. Una riga disponibile indica che il MAX ha rilevato la rete. Attendi la registrazione prima di usare i dati. Per tornare alla scelta libera, imposta **Automatico** anche in **Selezione rete**.

Se il modem si spegne da solo, **Riavvia modem** consente di riprovare senza cambiare le preferenze di voce e dati. Con un allarme di tensione controlla prima batteria e alimentazione. Se il modem è ancora acceso, attendi che l’alimentazione sia stabile prima di spegnerlo e riaccenderlo da **Servizi cellulari**.

In **Telefono → Voce e IMS** verifica la disponibilità di VoLTE. In **Dati cellulare** trovi [APN e connessione](#apn-e-dati) e **Consumo dati**.

Le reti nelle immagini sono esempi del simulatore.

<img src="screens/it/radio-technology.png" width="196" alt="Tecnologia di rete"> <img src="screens/it/operator-scan.png" width="196" alt="Selezione rete"> <img src="screens/it/quick-gsm.png" width="196" alt="Controlli rapidi GSM">

Se il modem smette di rispondere durante la registrazione, apri **Cellulare → Tecnologia di rete** oppure **Selezione rete → Ripristino rete**. Scegli **Automatico** o **Solo LTE 4G** e conferma. La scelta resta salvata nel modem. Il telefono controlla la SIM, applica la scelta alla prima occasione utile e la rilegge. La conferma della modalità non garantisce la copertura. Se la ricerca riesce ma la riconnessione fallisce, l’elenco resta visibile con un avviso finché non cambia la sessione o la SIM.

<img src="screens/it/recover-network.png" width="196" alt="Recupero della rete cellulare">

<img src="screens/it/mobile.png" width="196" alt="Cellulare"> <img src="screens/it/modem-off.png" width="196" alt="Spegni modem">

### APN e dati

1. Per controllare il profilo apri **Impostazioni → Connessioni → Cellulare → Dati cellulare → Punto di accesso**. Prima di modificarlo scegli **Servizi cellulari → Voce e SMS**, termina eventuali chiamate e attendi la disconnessione dei dati. Tieni il modem acceso e la SIM sbloccata.
2. Scegli **Ricontrolla APN** per il controllo automatico oppure **APN manuale** per inserire l’APN Internet dell’operatore. Usa al massimo 62 caratteri tra lettere, cifre, punti e trattini. Evita password e profili IMS o MMS. Salva e conferma. La radio può riavviarsi.
3. Controlla il valore letto dal modem e riattiva i servizi dati desiderati. **IPv4 per PPP** limita il profilo a IPv4 e può interrompere IPv6 e VoLTE. Con **Ricontrolla APN** puoi ripristinare IPv4 e IPv6 sul profilo salvato.

**Dati cellulare su richiesta**

Seleziona **Solo dati** o **Voce, SMS e dati**. In **Impostazioni → Connessioni → Cellulare → Dati cellulare → Connessione** scegli **Su richiesta**. Se la priorità Internet lo permette, le app, le sincronizzazioni e i messaggi in coda da 15 secondi possono attivare i dati mobili. **Sync periodico** è inizialmente disattivato. Puoi scegliere 15 o 30 minuti, una o due ore. Per tenere aperta la connessione scegli **Sempre attivo**, che consuma di più.

<img src="screens/it/mobile-data.png" width="202" alt="Modalità dati mobili">

### Stato SIM, PIN e PUK

Apri **Impostazioni → Connessioni → Cellulare → SIM**. Aggiorna i dati della SIM per verificare rete, gestore e tentativi rimasti, quando disponibili. Se richiesto inserisci il PIN della SIM. Per sbloccarla usa il PUK dell’operatore e conferma un nuovo PIN. Tentativi errati possono bloccare la scheda definitivamente.

<img src="screens/it/sim.png" width="182" alt="SIM"> <img src="screens/it/sim-pin.png" width="182" alt="PIN SIM"> <img src="screens/it/sim-puk.png" width="182" alt="Sblocco SIM con PUK">

**Diagnostica modem**

Apri **Impostazioni → Connessioni → Cellulare → Diagnostica**. Controlla l’operatore, la tecnologia in uso, il collegamento dati, l’APN e la disponibilità di VoLTE. Per approfondire scegli **Rete e segnale**, **Registrazione**, **SMS** o **Eventi recenti**. Aggiorna i valori se occorre.

<img src="screens/it/modem.png" width="202" alt="Diagnostica modem simulata">

### Software modem

Apri **Impostazioni → Connessioni → Cellulare → Modem** per leggere modello e revisione. Tocca **Funzioni supportate** per vedere quali comandi il modem ha riconosciuto. **+** indica una funzione disponibile, **−** una funzione non disponibile e **?** una funzione ancora da verificare. Il supporto di un comando GSM o IMS non garantisce il servizio sulla rete.

L’aggiornamento di jacceOS lascia invariato il software del modem. Per modificarlo occorre un pacchetto differenziale LFOTA ufficiale, detto *delta*, per la variante hardware e le revisioni esatte di partenza e arrivo. Un ritorno alla versione precedente o un cambio di ramo richiedono un delta dedicato e la conferma del produttore. L’immagine completa MADL richiede la porta USB nativa del modem. Non usarla come delta.

1. Prima della manutenzione termina chiamate, operazioni SIM e tethering. Scegli **Servizi cellulari → Voce e SMS**, attendi che i dati si disconnettano e collega l’USB con la batteria carica almeno al 60%. Durante la manutenzione anche le chiamate di emergenza sono sospese. Tieni disponibile un altro telefono.
2. Apri **Modem → Firmware** e scegli un metodo di trasferimento.
   - **Da microSD**, prepara `/lfota.bin` e `/jacce/lfota.txt` con [l’utilità di manutenzione](baseband-cli.md) e scegli **Verifica delta su microSD**. Con un manifesto che indica un indirizzo HTTPS, puoi invece usare **Scarica delta** dopo aver controllato data, ora e connessione. Controlla **Versione verificata** prima di scegliere **Installa delta → Avvia**.
   - **Da seriale**, scegli **Seriale**, chiudi gli altri programmi sulla porta e tocca **Baseband USB → Avvia**. Usa `scripts/jacce-baseband.py` con `--port` e il nome della porta. Aggiungi `--offline` per leggere solo la revisione e il supporto LFOTA. Per un trasferimento segui la [procedura con catalogo](baseband-cli.md#con-il-computer). Autorizza ogni nuova sessione sul MAX.
3. Prima di scrivere confronta operazione, revisioni e SHA-256 sullo schermo con i dati ricevuti dal fornitore tramite un canale indipendente. Se tutto coincide, tieni premuto **BOOT** per 3 secondi entro 90 secondi. Nel dubbio lascia scadere la richiesta. Mantieni alimentazione, cavo e scheda collegati fino alla lettura finale della revisione.

### Console AT

Apri **Impostazioni → Connessioni → Cellulare → Modem → Console AT**. Da **Elenco comandi** scegli una delle 30 interrogazioni suddivise in cinque gruppi. Puoi anche scrivere o modificare una riga di massimo 160 caratteri ASCII. Usa le maiuscole per il nome del comando. Per controllare il segnale scrivi `AT+CSQ`, per l’indirizzo IP del primo contesto `AT+CGPADDR=1`. Tocca **Invia** e leggi la risposta. Il supporto dipende dalla versione del modem.

<img src="screens/it/at-console.png" width="196" alt="Comando AT"> <img src="screens/it/at-groups.png" width="196" alt="Categorie AT"> <img src="screens/it/at-reply.png" width="196" alt="Risposta del modem">

I comandi che possono modificare il modem chiedono conferma. Possono interrompere il servizio o cambiare parametri persistenti che il backup di jacce non gestisce. Evita credenziali e proteggi le risposte contenenti dati personali. Non concatenare comandi. Usa le pagine dedicate per rete, SIM, SMS e telefonate. I comandi interattivi e quelli che interferiscono con la comunicazione del modem sono limitati.

**Servizi USSD**

Inserisci un codice fornito dall’operatore per consultarne i servizi. Leggi la risposta o annulla la richiesta dalla pagina SIM. La disponibilità dipende da rete e modem. Le applicazioni SIM Toolkit non sono supportate.

<img src="screens/it/ussd.png" width="196" alt="USSD"> <img src="screens/it/ussd-reply.png" width="196" alt="Risposta USSD">

**Consumo dati**

Apri **Cellulare → Dati cellulare → Consumo dati**. Controlla i byte PPP ricevuti e trasmessi sulla rete cellulare. Il totale, il mese corrente e il contatore parziale sono separati. `Azzera contatore` agisce solo sul parziale. Il mese richiede una data valida. Il conteggio esclude Wi-Fi, voce e SMS e può differire dalla fatturazione.

<img src="screens/it/data-totals.png" width="196" alt="Traffico ricevuto e trasmesso"> <img src="screens/it/data-reset.png" width="196" alt="Azzera contatore">

**Tethering USB**

Con i dati mobili attivi e il cavo collegato, termina chiamate e operazioni del modem. In **Impostazioni → Connessioni → USB → Tethering USB** scegli **RNDIS** o **ECM**, secondo il supporto del computer, poi conferma. La condivisione interrompe la seriale USB e può comportare costi per i dati. Per terminarla riapri la stessa voce e conferma il riavvio.

[↑ Indice](#indice) · [English](guide.en.md#10-wi-fi-lte-and-sim) · [Español](guide.es.md#10-wi-fi-lte-y-sim)

## 11. LoRa e impostazioni Reticulum

[Gravity e percorsi Reticulum](#gravity-e-percorsi-reticulum) · [Radio e profilo LoRa](#radio-e-profilo-lora) · [Nodo di trasporto TCP](#nodo-di-trasporto-tcp) · [Codici di accesso IFAC](#codici-di-accesso-ifac)

### Gravity e percorsi Reticulum

Apri **Impostazioni → Connessioni → Reticulum → Instradamento**. Inserisci un numero intero con segno a 32 bit per **LoRa**, **TCP via Wi-Fi** e **TCP via LTE**, poi tocca **Salva**. I tre valori partono da `0`. Lasciali a zero per mantenere le preferenze predefinite.

Nell’esempio, LoRa vale `1`, TCP via Wi-Fi `2` e TCP via LTE `-1`. A parità di percorso il MAX preferisce TCP a LoRa quando usa il Wi-Fi, e LoRa a TCP quando usa LTE.

Se due annunci hanno lo stesso istante di emissione e il nuovo percorso ha un numero di salti uguale o inferiore, un valore Gravity strettamente maggiore può far preferire il nuovo percorso. Un annuncio più recente resta prioritario. **Connessioni → Priorità Internet** sceglie separatamente il collegamento IP. Per TCP conta solo quello attivo.

<img src="screens/it/quick-controls.png" width="196" alt="Controlli rapidi con voce, SMS e dati"> <img src="screens/it/gravity.png" width="196" alt="Gravity per LoRa e TCP">

### Radio e profilo LoRa

Apri **Impostazioni → Connessioni → LoRa**. Puoi tenere attiva la ricezione e disattivare la trasmissione separatamente. Controlla regione, frequenza, larghezza di banda, fattore di espansione e codifica. I nodi devono usare parametri compatibili. Questa pagina mostra il profilo impostato nel firmware.

<img src="screens/it/lora.png" width="196" alt="Impostazioni LoRa"> <img src="screens/it/lora-profile.png" width="196" alt="Profilo radio">

**Antenna e potenza**

In **Connessioni → LoRa** trovi **Potenza TX** e **Antenna**. Se usi il connettore SMA, collega un’antenna adatta alla banda prima di selezionarla. Verifica antenna, potenza irradiata e tempo di trasmissione consentiti nella tua zona prima di abilitare l’invio. I valori mostrati sono esempi del simulatore.

<img src="screens/it/lora-power.png" width="196" alt="Potenza di trasmissione"> <img src="screens/it/lora-antenna.png" width="196" alt="Antenna interna o SMA">

**Identità e annunci**

Apri **Connessioni → Reticulum**. Controlla nome e indirizzo LXMF. In **Annunci** puoi annunciare il nodo ogni 30 minuti, una, due o sei ore. Disattivando la periodicità puoi ancora inviare un annuncio manuale dal nodo LXMF.

<img src="screens/it/reticulum.png" width="196" alt="Reticulum"> <img src="screens/it/announce.png" width="196" alt="Frequenza annunci">

### Nodo di trasporto TCP

Apri Impostazioni → Connessioni → Reticulum → Trasporto IP e inserisci host e porta del nodo indicato dal gestore. Questo collegamento trasporta traffico Reticulum. Per entrare in una stanza devi anche scegliere un hub RRC. Per rimuovere il nodo TCP lascia vuoto l’host.

<img src="screens/it/reticulum-ip.png" width="196" alt="Reticulum su IP"> <img src="screens/it/tcp-node.png" width="196" alt="Nodo TCP">

**Priorità Internet**

Apri **Impostazioni → Connessioni → Priorità Internet**. Controlla la connessione attiva e scegli se dare precedenza al Wi-Fi o alla rete cellulare, oppure usare una sola delle due. La scelta vale per tutte le app. Le connessioni si attivano separatamente. Reticulum usa un solo collegamento IP per volta.

<img src="screens/it/uplink.png" width="202" alt="Priorità Internet">

**Nodo di propagazione**

Apri **Reticulum → Nodo di propagazione**. Con la selezione automatica il dispositivo cerca un nodo che conservi i messaggi LXMF quando sei irraggiungibile. Controlla quale nodo ha trovato e scegli `Sync ora` per recuperare i messaggi senza attendere la sincronizzazione periodica.

<img src="screens/it/propagation.png" width="202" alt="Nodo di propagazione">

### Codici di accesso IFAC

In **Connessioni → Reticulum → Sicurezza** imposta separatamente il nome di rete e la frase segreta per LoRa e TCP. I valori devono coincidere con quelli degli altri nodi sulla stessa interfaccia. Lascia entrambi i campi vuoti per disabilitare IFAC su quell’interfaccia.

<img src="screens/it/ifac-lora.png" width="196" alt="Codice di accesso LoRa"> <img src="screens/it/ifac-tcp.png" width="196" alt="Codice di accesso TCP">

**Stamp e chiavi ratchet**

Richiedere gli stamp scarta annunci e richieste di percorso privi di uno stamp valido. Con i ratchet obbligatori, attivi di default, i messaggi destinati a te devono usare la chiave ratchet salvo quelli su link. Alcuni nodi potrebbero risultare incompatibili.

<img src="screens/it/reticulum-advanced.png" width="196" alt="Sicurezza"> <img src="screens/it/ratchet-help.png" width="196" alt="Aiuto ratchet">

[↑ Indice](#indice) · [English](guide.en.md#11-lora-and-reticulum-settings) · [Español](guide.es.md#11-ajustes-de-lora-y-reticulum)

## 12. Notifiche, suonerie e vibrazioni

[Lettura e notifiche](#lettura-e-notifiche) · [Avvisi e SOS](#avvisi-e-sos) · [Profilo per evento](#profilo-per-evento) · [Suonerie integrate](#suonerie-integrate) · [Schemi di vibrazione](#schemi-di-vibrazione)

### Lettura e notifiche

<img src="screens/it/lockscreen.png" width="158" alt="Schermo bloccato"> <img src="screens/it/lock-message.png" width="158" alt="Notifica"> <img src="screens/it/unlock.png" width="158" alt="Sblocco"> <img src="screens/it/lock-opened.png" width="158" alt="Messaggio">

- **Notifiche sulla schermata di blocco.** Lo sfondo resta libero finché non arriva un avviso. Tocca la scheda, trascina la freccia verso destra e inserisci il PIN per aprire il messaggio selezionato. In **Impostazioni → Notifiche → Banner e anteprime** puoi nascondere le anteprime, vedere solo il conteggio o aggiungere il testo.

Quando il MAX è sbloccato, scegli **Tocca per i dettagli** sugli avvisi di sistema lunghi per leggere il testo completo. Gli avvisi dei messaggi aprono la conversazione.

### Avvisi e SOS

Apri **Impostazioni → Notifiche**. In **Suoni e vibrazione** regola l’audio e la vibrazione per tutto il dispositivo e il feedback dei tasti. In modalità silenziosa gli avvisi possono ancora vibrare se hai attivato la vibrazione sia qui sia nel profilo dell’evento.

<img src="screens/it/alerts.png" width="196" alt="Notifiche"> <img src="screens/it/notifications.png" width="196" alt="Notifiche">

**Anteprime**

In **Banner e anteprime** scegli se mostrare i banner dei messaggi. Per la schermata di blocco puoi nascondere le notifiche, mostrare solo il conteggio o aggiungere una riga di testo. Il pannello può conservare l’ultima immagine anche a riposo.

<img src="screens/it/lock-settings.png" width="196" alt="Notifiche"> <img src="screens/it/lock-options.png" width="196" alt="Anteprime">

### Profilo per evento

Apri un evento e scegli silenzio, solo suono, sola vibrazione o entrambi. Con `Prova` ascolti e senti l’effetto della configurazione prima di usarla.

<img src="screens/it/message-alerts.png" width="196" alt="Avvisi chiamate e messaggi"> <img src="screens/it/alert-mode.png" width="196" alt="Modalità avviso">

**SMS, LXMF e Chat BT**

Apri **Notifiche → Messaggi**. Assegna avvisi diversi ai messaggi cellulari, ai messaggi privati sulla mesh e alla Chat BT. Puoi riconoscere il canale dal suono o dal ritmo anche con il display bloccato.

<img src="screens/it/alert-sms.png" width="182" alt="Avviso SMS"> <img src="screens/it/alert-lxmf.png" width="182" alt="Avviso LXMF"> <img src="screens/it/alert-bluetooth.png" width="182" alt="Avviso chat BT">

**Profili per stanza RRC**

Apri **Notifiche → Canali RRC**. Imposta un profilo comune e personalizza le stanze dopo l’ingresso. jacceOS distingue fino a 12 eccezioni per indirizzo dell’hub e nome della stanza. Ripristina il profilo comune per rimuovere un’eccezione.

<img src="screens/it/room-alerts.png" width="196" alt="Avvisi canali"> <img src="screens/it/alert-rrc.png" width="196" alt="Avviso RRC">

**Chiamata in arrivo o persa**

Apri **Notifiche → Chiamate**. Configura separatamente la suoneria di una chiamata e l’avviso quando non rispondi. Durante lo squillo puoi premere un tasto fisico per silenziare l’avviso senza accettare la chiamata.

<img src="screens/it/alert-call.png" width="196" alt="Avviso chiamata in arrivo"> <img src="screens/it/alert-missed.png" width="196" alt="Avviso chiamata persa">

**Batteria e alimentazione**

In **Notifiche → Avvisi di sistema** assegna segnali diversi alla batteria scarica e all’inizio della ricarica. Puoi lasciare silenzioso uno dei due e associare all’altro una vibrazione o una melodia.

<img src="screens/it/device-alerts.png" width="196" alt="Avvisi dispositivo"> <img src="screens/it/alert-battery.png" width="196" alt="Avviso batteria scarica">

**Allerte, cadute e invii falliti**

In **Avvisi di sistema** personalizza il segnale per un’allerta pubblica o una possibile caduta. Per i messaggi non consegnati apri **Messaggi → Invio fallito**. Il rilevamento delle cadute e i destinatari si impostano in **Emergenza e SOS**.

<img src="screens/it/alert-public.png" width="182" alt="Allerta pubblica"> <img src="screens/it/alert-fall.png" width="182" alt="Avviso caduta"> <img src="screens/it/alert-failed.png" width="182" alt="Avviso invio fallito">

**Messaggi di allerta pubblica**

Se il modem riceve un’allerta pubblica compatibile, jacceOS ne mostra testo e identificativo anche a schermo bloccato. Una chiamata ha la precedenza. Segna il messaggio come letto per chiuderlo. La ricezione non è garantita.

<img src="screens/it/cell-broadcast.png" width="202" alt="Simulazione di un avviso Cell Broadcast">

### Suonerie integrate

Scegli tra undici melodie. I nomi richiamano gli eventi predefiniti, ma puoi assegnare qualsiasi melodia a ciascun profilo.

<img src="screens/it/ringtones.png" width="182" alt="Suonerie messaggi"> <img src="screens/it/ringtones-calls.png" width="182" alt="Suonerie chiamate"> <img src="screens/it/ringtones-device.png" width="182" alt="Suonerie dispositivo">

**Suonerie WAV sulla microSD**

Copia i file in `/jacce/ringtones/` e scegli `WAV da microSD` nel profilo. Usa PCM a 16 bit little-endian, mono o stereo, a 8 o 16 kHz. L’avviso usa fino a otto secondi. Se il file manca o non è valido, torna alla melodia interna.

<img src="screens/it/call-alerts.png" width="196" alt="Avvisi chiamate"> <img src="screens/it/alert-charging.png" width="196" alt="Avviso ricarica">

**Componi una melodia**

Scegli il tempo in BPM, poi usa `1–7` per le note, `0` per una pausa, `8/9` per la durata, `*` per l’ottava, `#` per il diesis e `.` per il punto. Puoi annullare l’ultimo passo, ascoltare e salvare fino a 24 eventi in otto secondi.

<img src="screens/it/melody.png" width="196" alt="Componi melodia"> <img src="screens/it/melody-help.png" width="196" alt="Aiuto compositore">

### Schemi di vibrazione

Abbina uno degli undici schemi al suono scelto oppure usalo da solo. Il ritmo si può cambiare senza modificare la suoneria.

<img src="screens/it/vibrations.png" width="182" alt="Vibrazioni messaggi"> <img src="screens/it/vibrations-calls.png" width="182" alt="Vibrazioni chiamate"> <img src="screens/it/vibrations-device.png" width="182" alt="Vibrazioni dispositivo">

**Componi una vibrazione**

Alterna impulsi e pause tra 60 e 1.500 millisecondi ciascuno. Ad esempio, `250,100,250` produce due impulsi brevi. Prova e salva fino a 24 intervalli per una durata complessiva fino a otto secondi.

<img src="screens/it/vibration.png" width="202" alt="Componi vibrazione">

[↑ Indice](#indice) · [English](guide.en.md#12-notifications-ringtones-and-vibration) · [Español](guide.es.md#12-notificaciones-tonos-y-vibración)

## 13. Blocco, privacy ed emergenze

[Backup su microSD](#backup-su-microsd) · [Cambio di generazione](#cambio-di-generazione) · [Blocco automatico](#blocco-automatico) · [Silenzio radio](#silenzio-radio) · [Limiti delle funzioni SOS](#limiti-delle-funzioni-sos) · [Rilevamento delle cadute](#rilevamento-delle-cadute)

### Backup su microSD

Inserisci una microSD scrivibile prima dell’avvio. Collega l’alimentazione e verifica che la batteria sia almeno al 20% e a 3,5 V. Salva le modifiche aperte e termina chiamate, registrazioni, sessioni di chat e trasferimenti. Apri **Impostazioni → Dispositivo → Backup e ripristino**. Resta nella pagina durante la lettura. Il riavvio di servizio sospende telefonia e radio. Lascia alimentazione e scheda collegate fino al ritorno alla schermata di blocco.

<img src="screens/it/backup-menu.png" width="196" alt="Backup su microSD"> <img src="screens/it/backup-restore.png" width="196" alt="Codice attuale e codice del backup"> <img src="screens/it/backup-confirm.png" width="196" alt="Conferma del ripristino">

1. **Crea backup** chiede il codice di sblocco. Scegli **Avanti** e conferma il riavvio. La copia verificata sostituisce `/jacce.txt` nella radice della microSD. Se in seguito cambi il codice, conserva anche quello usato per il file.
2. **Ripristina backup** richiede il codice attuale del MAX e quello del file, anche quando coincidono. Su un MAX appena inizializzato crea prima il codice locale. Verifica di avere scelto la scheda giusta, poi conferma. Le modifiche successive al backup vanno perse.
3. Al termine sblocca il MAX con **il codice del backup**. Riapri la stessa pagina per rileggere l’esito. Se il MAX segnala un ripristino interrotto, reinserisci la stessa scheda, collega l’alimentazione e lascia completare il recupero.

La 0.5e salva configurazione e dati in un solo file di testo cifrato **JBK5**, `/jacce.txt`. Conservalo insieme a una seconda copia protetta e trasferiscilo senza aprirlo in un editor o modificarne le terminazioni di riga. Solo se il file è assente, il MAX cerca `/jacce.jbk` nei formati da JBK1 a JBK4. Il ripristino riattiva anche le regole di registrazione automatica delle chiamate già autorizzate e attive nella copia.

**APN e volume di chiamata.** Dopo la conferma, jacce li acquisisce automaticamente con la SIM originale inserita. Non serve telefonare né reinserire l’APN. Se era spento, il modem si accende temporaneamente e può connettersi alla rete. Il silenzio radio rimane attivo e permette di usare solo i valori già verificati. Durante la lettura puoi annullare l’operazione. Il profilo della SIM conserva anche la tecnologia radio e la scelta dell’operatore, automatica o manuale. Un archivio precedente privo di queste informazioni non può ricostruirle.

Il ripristino sostituisce impostazioni, identità, chiavi, messaggi, dati interni e le intere cartelle `/jacce`, `/Voice` e `/.jacce051`. Prima di confermare, salva su un’altra scheda ciò che vuoi conservare. Restano esclusi il sistema operativo, il firmware del modem, i dati presenti solo sulla SIM, i parametri AT estranei ai profili gestiti e i file personali esterni alle cartelle di jacce. [Contenuto e spazio necessario](backup.md).

### Cambio di generazione

1. Crea una copia aggiornata con la 0.5e e verifica l’esito nella pagina del backup. Metti da parte la scheda originale. Per il primo avvio prepara un’altra microSD con il solo `/jacce.txt` e spazio libero sufficiente per ricostruire i dati.
2. Per passare da uno spazio applicativo di 4 MiB a uno di 8 MiB usa la procedura di installazione della versione di destinazione. Deve dichiarare il supporto per **JBK5** e per i dati della 0.5e. L’aggiornamento della sola app mantiene la tabella delle partizioni esistente.
3. Crea il codice locale se richiesto, ripristina la copia e sblocca il MAX con il codice del backup. Verifica messaggi, identità, impostazioni LoRa, sveglie e registrazioni. Evita di attivare contemporaneamente la stessa identità su due dispositivi.
4. La pagina del backup indica separatamente l’esito locale e quello del modem. Con la SIM originale e il modem acceso, attendi la verifica di APN, famiglia IP e preferenze di rete prima di avviare dati o chiamate. Per più profili inserisci le SIM a turno. Se manca quella corretta, il profilo resta in attesa.

### Blocco automatico

In **Dispositivo → Sicurezza e privacy → Blocco automatico** imposta l’attesa a 30 secondi, un minuto o cinque minuti. Per chiudere subito la sessione usa `Blocca ora` o il tasto BOOT con l’assegnazione predefinita.

<img src="screens/it/security.png" width="196" alt="Sicurezza e privacy"> <img src="screens/it/lock-timeout.png" width="196" alt="Intervallo di blocco">

**Cambia codice**

Inserisci il codice attuale, scegli il nuovo e ripetilo per conferma. Il codice del dispositivo è indipendente dal PIN della SIM.

<img src="screens/it/screen-lock.png" width="196" alt="Blocco schermo"> <img src="screens/it/change-code.png" width="196" alt="Cambia codice">

**Protezione dei dati**

Il blocco limita l’accesso all’interfaccia. jacceOS cifra con AES-GCM le nuove voci del registro telefonico sulla microSD. La flash, gli altri file e gli accessi fisici tramite USB o JTAG restano fuori da questa protezione.

<img src="screens/it/lock-now.png" width="196" alt="Blocca ora"> <img src="screens/it/screen-lock-help.png" width="196" alt="Limiti del blocco">

### Silenzio radio

Attiva **Impostazioni → Connessioni → Silenzio radio** per bloccare le nuove trasmissioni LoRa, spegnere il Wi-Fi e chiedere lo spegnimento del modem. Una trasmissione LoRa già avviata può concludersi. Una chiamata di emergenza confermata può riattivare temporaneamente il modem.

<img src="screens/it/privacy.png" width="196" alt="Silenzio radio"> <img src="screens/it/privacy-help.png" width="196" alt="Aiuto silenzio radio">

**Microfono delle note vocali**

Apri **Dispositivo → Microfono e note vocali**. Disabilita la registrazione di nuove note. Il microfono resta fisicamente collegato. Il modem gestisce separatamente il microfono delle chiamate.

<img src="screens/it/microphone-help.png" width="202" alt="Aiuto microfono">

### Limiti delle funzioni SOS

> [!CAUTION]
> **Tieni a disposizione un telefono funzionante. Non fare chiamate di prova ai numeri di emergenza.** Le funzioni di emergenza non sono state validate da un capo all’altro su hardware reale. Rete, alimentazione, copertura e stato del modem possono impedire una chiamata o la consegna di un avviso.
>
> Il rilevamento cadute può inviare avvisi ai contatti configurati. **Non chiama automaticamente il 112.**

<img src="screens/it/emergency.png" width="196" alt="Impostazioni emergenza"> <img src="screens/it/emergency-help.png" width="196" alt="Aiuto emergenza">

**Contatto di emergenza**

Apri **Impostazioni → Notifiche → Emergenza e SOS**. Seleziona un numero dalla rubrica o inserisci da 6 a 15 cifre con un eventuale `+` iniziale. Il contatto serve per il cursore SOS e, se scegli l’opzione, per gli SMS di caduta. Il numero resta nascosto sullo schermo bloccato.

<img src="screens/it/emergency-contact.png" width="196" alt="Scegli contatto di emergenza"> <img src="screens/it/emergency-number.png" width="196" alt="Numero di emergenza">

**Destinatario LXMF**

Scegli un contatto della mesh o digita le 32 cifre esadecimali della destinazione. Il destinatario LXMF può essere diverso dal contatto telefonico. Verifica gli indirizzi prima di abilitare l’avviso.

<img src="screens/it/emergency-peer.png" width="196" alt="Scegli contatto LXMF"> <img src="screens/it/emergency-destination.png" width="196" alt="Destinatario LXMF">

**Pannello di emergenza**

Premi rapidamente BOOT cinque volte, anche a schermo bloccato. L’apertura da sola non avvia chiamate. Tre cursori separati permettono di chiamare il contatto SOS, richiedere il 112 o spegnere il dispositivo. Parti dal cursore a sinistra e solleva il dito dopo aver percorso almeno tre quarti della barra. Per annullare, torna al centro prima di sollevare il dito.

<img src="screens/it/sos.png" width="202" alt="Cursori di emergenza">

**Chiamata di emergenza**

Per comporre un numero dalla schermata del PIN, tocca [Emergency](#emergency). La chiamata usa il modem cellulare. Puoi regolare il volume e riagganciare. A chiamata attiva puoi anche silenziare il microfono. L’immagine mostra una simulazione. Se il dispositivo non risponde, usa subito un altro telefono.

<img src="screens/it/sos-confirm.png" width="196" alt="Numero composto nel simulatore"> <img src="screens/it/emergency-call.png" width="196" alt="Chiamata di emergenza">

### Rilevamento delle cadute

Apri **Notifiche → Emergenza e SOS**. Configura almeno un destinatario e scegli SMS, LXMF o entrambi. Il sensore cerca una sequenza di accelerazione ridotta, impatto e immobilità. Può ignorare una caduta o attivarsi se lasci cadere il dispositivo. Non è un dispositivo medico.

<img src="screens/it/fall-alerts.png" width="202" alt="Impostazioni caduta">

**Annulla un falso allarme**

Hai dieci secondi per annullare con il cursore. Poi jacceOS tenta di avvisare i destinatari scelti rispettando il silenzio radio. L’ultima posizione GPS con orario UTC può essere datata o mancare. **Il rilevamento non chiama mai automaticamente il 112.**

<img src="screens/it/fall-countdown.png" width="202" alt="Annulla allarme caduta">

[↑ Indice](#indice) · [English](guide.en.md#13-locking-privacy-and-emergencies) · [Español](guide.es.md#13-bloqueo-privacidad-y-emergencias)

## Da Pescara all’Appennino

[Metro Olografix](https://olografix.org/) è un’associazione di cultura hacker fondata a Pescara nel 1994. All’epoca, per scambiarsi messaggi si poteva chiamare con un modem una BBS gestita da persone della propria città. Oggi, per contribuire a una rete locale, si può mettere un nodo radio sul tetto e collegare due versanti di una valle.

Da questa esperienza nasce [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/), un progetto per mantenere le comunità in contatto anche dove manca la copertura o si interrompono i collegamenti ordinari. Le sperimentazioni con LoRa a 868 MHz interessano Pescara, Chieti, la costa adriatica e l’entroterra aquilano. Accanto alla rete Meshtastic, l’associazione sperimenta [Reticulum](https://reticulum.network/). Sono reti distinte, con protocolli diversi anche quando condividono la stessa tecnologia radio.

È su questa rete Reticulum che Michelangelo ha sviluppato [Bothy](https://github.com/Metro-Olografix/bothy), da cui deriva jacce. La base tecnica viene da [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) e dalle implementazioni di Reticulum e [LXMF](https://github.com/markqvist/LXMF) di Mark Qvist. Con LoRa si può raggiungere un altro nodo compatibile senza un operatore telefonico, se esiste un percorso radio. Con Wi-Fi o LTE si può entrare nella stessa rete tramite un’interfaccia TCP. Le stanze di gruppo richiedono un servizio RRC raggiungibile, come [rrcd](https://github.com/Metro-Olografix/rrcd).

## Dal bothy allo jacce

Nelle Highlands scozzesi, un *bothy* è un riparo spartano, spesso un vecchio edificio rurale in pietra. Molti di questi rifugi, un tempo usati da pastori e lavoratori delle tenute, rimangono aperti gratuitamente a chi attraversa la montagna. Di solito mancano elettricità e acqua corrente. Chi passa trova un tetto e lascia il posto in ordine per il prossimo viandante. È l’immagine che ha dato il nome a Bothy.

Sui pascoli alti dell’Abruzzo aquilano, durante l’estate i pastori avevano bisogno di un posto dove raccogliere il gregge la notte, dormire e lavorare il latte. Lo **stazzo** poteva comprendere un recinto e una capanna, costruiti con la pietra disponibile sul posto. Lungo i percorsi della transumanza questi luoghi tornavano a vivere a ogni stagione di pascolo.

Il nome **jacce** riprende la voce locale *iaccë*, attestata a Scanno, in provincia dell’Aquila, con il significato di «stazzo». La parola è rimasta sulla carta geografica nei nomi *Iaccë dë lla Rjéië* e *Iaccë dë lla Sparvèra*. La grafia del progetto rende con la j il suono della i iniziale. Il nome può indicare l’intero luogo della sosta pastorale, recinto compreso. Il legame con il rifugio scozzese è l’idea di una sosta in montagna, dove si può contare sulle risorse del posto e sul lavoro di chi è passato prima.

**Per approfondire** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, voci 78 e 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)
