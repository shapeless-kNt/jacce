# Backup e ripristino su microSD · jacceOS 0.5e

[Guida illustrata](guide.it.md#backup-su-microsd) · [Note della versione](../release/NOTES.md#italiano) · [Aggiornamento del MAX](../README.it.md#da-dove-cominciare)

**Il ripristino sostituisce i dati di jacce sul MAX e sulla scheda.** Tornano anche il codice di sblocco, le chiavi e le autorizzazioni della copia. Se vuoi conservare lo stato corrente, prima fanne una copia su un’altra microSD. Evita di attivare contemporaneamente la stessa identità Reticulum su due apparati.

**Il solo file da trasferire è `/jacce.txt`.** La 0.5e lo crea e lo legge direttamente. È testo ASCII cifrato con il codice del MAX. Copialo senza modificarlo o convertirne i fine riga. I nomi delle impostazioni, i messaggi e i contenuti dei file sono all’interno della parte cifrata. Non occorre estrarre file o eseguire un convertitore su PC.

## Prima di installare da USB

La [pagina USB](https://shapeless-knt.github.io/jacce/#it) si apre sempre su **Installa o aggiorna**. Premi **Configura** per cambiare solo le impostazioni. Per installare, tieni distinte le due copie.

| Copia | Dove si crea | A cosa serve |
| --- | --- | --- |
| `/jacce.txt` su microSD | Sul MAX, con il codice di sblocco | Trasferire impostazioni e dati a un firmware compatibile. Puoi ripristinarla dal menu **Backup e ripristino**. |
| `.bin` da 16 MiB | Sul computer, prima di ogni scrittura USB | Conservare la flash interna di quel MAX. Può contenere chiavi e password. Non comprende la microSD e non si apre con **Ripristina backup**. |

**Se la versione installata precede la 0.5d**, copia a parte i file della scheda e usa prima **Aggiornamento app**, se compatibile. Conserva la copia privata della flash richiesta dal browser. Dopo il riavvio nella 0.5e, crea il backup su microSD seguendo i passaggi qui sotto. Se vuoi conservare i dati e l’aggiornamento app non è disponibile, fermati prima di cancellare la flash.

**Installazione completa** cancella tutti i dati interni, comprese le chiavi. L’opzione **Salva su microSD prima di installare** è già attiva. Prima di premere **Connetti e verifica**, crea e controlla la copia sul MAX. Se il dispositivo è vuoto o accetti di perdere dati e chiavi, puoi disattivare l’opzione e confermare **Procedi senza backup su microSD**. La copia privata della flash resta obbligatoria.

## Salvare

Lascia inserita la SIM originale. jacce legge l’APN e il volume a riposo, anche se non hai mai fatto una chiamata con questa versione. Prima di creare una nuova copia, conserva altrove quella che vuoi tenere.

1. Inserisci una microSD scrivibile prima dell’avvio. Se il MAX è partito senza scheda, inseriscila e riavvia. Collega l’alimentazione. La batteria deve essere rilevata, con almeno il 20% di carica e 3,5 V.
2. Sblocca il MAX. Termina chiamate, registrazioni, trasferimenti USB e sessioni attive di chat o terminale. Salva le modifiche aperte negli editor di note, calendario o contatti. Attendi che i messaggi in uscita e le modifiche in corso siano stati registrati.
3. Apri **Impostazioni → Dispositivo → Backup e ripristino → Crea backup**. Inserisci il codice di sblocco attuale solo sul MAX e scegli **Avanti → Riavvia**. Resta nella schermata di lettura fino al completamento. Prima del riavvio puoi annullare la lettura. Il blocco dello schermo o l’uscita dalla pagina la interrompono. Durante il riavvio di servizio la telefonia e le radio sono sospese.
4. Lascia alimentazione e scheda collegate fino al ritorno alla schermata di blocco. Sblocca il MAX e riapri la pagina di backup. Attendi la conferma **Backup salvato in /jacce.txt.** Il MAX rilegge e verifica l’archivio prima di sostituire la copia precedente. Conserva anche un duplicato su un altro supporto e custodisci il codice usato al momento del salvataggio.

### Controllare il file nella pagina USB

1. Per accedere alla scheda dal computer scegli [**Archivio**](guide.it.md#trasferire-file-via-usb) sul MAX. Puoi anche usare un lettore di schede o una copia locale di `jacce.txt`.
2. Nella pagina USB usa **Seleziona jacce.txt** e apri il file dalla radice di **jacce microSD** o il duplicato appena creato. Il browser controlla localmente la struttura del testo cifrato senza inviare il file né chiedere il PIN. Il controllo non stabilisce a quale MAX appartenga la copia, quanto sia recente o se il contenuto sia autentico. Il MAX autentica i dati al ripristino.
3. Se hai usato Archivio, espelli tutte le unità del MAX dal computer e attendi il riavvio. Il backup chiude la sessione seriale anche se il cavo resta inserito. Sblocca il MAX e scegli di nuovo **Seriale** in **Connessioni → USB → Modalità attuale**.
4. Conferma nel browser che il file è l’ultima copia di questo MAX e che sei tornato in Seriale. Premi **Connetti e verifica**. Prima della scrittura scegli **Salva e verifica la copia della flash · 16 MiB**. Se hai già aggiornato solo l’app, salva il nuovo `.bin` separatamente dalla copia precedente. [Completa l’installazione](guide.it.md#installazione-e-aggiornamento-dal-browser) e ripristina i dati dal MAX.

## Ripristinare

1. Usa questa revisione di jacceOS 0.5e o un firmware MAX che supporti esplicitamente JBK5. Questa revisione legge anche gli archivi JBK1, JBK2, JBK3 e JBK4 delle precedenti 0.5d. Su un MAX inizializzato da zero, imposta prima un codice locale. Per trasferire la copia basta il file `jacce.txt` nella radice di una scheda con spazio libero sufficiente.
2. Seleziona **Ripristina backup**. Se manca `/jacce.txt`, il MAX può leggere una vecchia copia `/jacce.jbk`. Un file di testo presente ma illeggibile blocca il ripristino. Inserisci prima il codice attuale del MAX, poi il codice che usavi al momento del salvataggio, anche se sono uguali. Controlla la scheda prima di confermare. I dati più recenti verranno sostituiti, compresi i file aggiunti nelle cartelle gestite.
3. Attendi i riavvii. Sblocca il MAX con **il codice del backup**. Controlla l’esito nella pagina di backup prima di creare una nuova copia. Verifica le impostazioni radio e le autorizzazioni ripristinate prima dell’uso.

## Profilo del modem

**Salvataggio automatico.** Dopo la conferma jacce interroga il modem A7682E in sola lettura. Se è spento, lo alimenta brevemente e lo spegne di nuovo. In questo intervallo potrebbe connettersi alla rete. La lettura non compone numeri, non invia SMS e non modifica il profilo dati. Con silenzio radio attivo il modem rimane spento. In questo caso il backup richiede profilo e volume già verificati.

- Con la SIM originale jacce controlla l’identità prima e dopo la lettura. Se usi più SIM, l’archivio comprende anche i profili verificati in precedenza. Una SIM assente non consente di ricostruire impostazioni mai acquisite. Se la SIM è bloccata, la lettura usa solo il profilo già verificato. jacce non prova i codici di sblocco della SIM.
- Se manca il livello di chiamata salvato, jacce legge il controllo audio del modem e lo converte nella scala 0–5 dell’interfaccia. Un valore già scelto o appena ripristinato ha precedenza sul livello di fabbrica dell’apparato di destinazione.
- In caso di chiamata, cambio SIM, lettura inaffidabile o dato necessario mancante, il salvataggio si interrompe prima della sostituzione di `/jacce.txt`. Attendi che il modem sia libero e riprova con la SIM originale.

**Ripristino.** La pagina di backup distingue l’esito del ripristino locale dallo stato del modem.

- Con la SIM corrispondente e la telefonia attiva, jacce verifica il profilo, applica le differenze supportate e rilegge i valori. Anche dopo un secondo riavvio o il ritorno di una SIM già importata, jacce ricontrolla l’APN e la famiglia IP. La radio può scollegarsi e riavviarsi. Attendi prima di avviare dati o chiamate.
- Senza la SIM corretta la richiesta resta in attesa anche dopo il riavvio. Con più profili, inserisci le altre SIM a turno. Se l’applicazione fallisce, controlla la SIM, l’alimentazione e lo stato della radio, chiudi le sessioni dati e riaccendi il modem. In caso di discordanza verifica le impostazioni del modem di destinazione.
- L’APN può essere quello digitato o quello trovato dalla ricerca automatica. jacce conserva nome effettivo e famiglia IP. Può riattivare IMS e confronta gli altri stati IMS senza forzare disattivazioni.
- **Tecnologia di rete** e **Selezione rete** sono due preferenze distinte. La prima consente l’uso di entrambe le tecnologie o limita il modem al solo 4G LTE o al solo 2G GSM. La seconda lascia la scelta dell’operatore alla SIM e al modem oppure indica il codice numerico della rete scelta a mano e, quando disponibile, la tecnologia di accesso. jacce controlla la scelta manuale anche al riavvio con la stessa SIM. Se la rete scelta non è più disponibile, apri **Impostazioni → Connessioni → Cellulare → Selezione rete** e scegli **Automatico**. Verifica anche **Tecnologia di rete**.
- I profili sono associati a un massimo di otto SIM. Esauriti gli otto posti, jacce rifiuta modifiche persistenti per un’ulteriore SIM e conserva le otto esistenti. Il volume scelto è comune al dispositivo e viene riapplicato alla prima chiamata ordinaria con scala audio supportata. Il salvataggio avviene anche senza chiamate. Il silenziamento del microfono dura solo per la chiamata corrente.
- La **Console AT** consente interventi diretti sul modem. L’archivio non è una copia della memoria privata del modem. Le modifiche a parametri esterni al profilo gestito da jacce non vengono ricostruite eseguendo nuovamente i comandi.

## Passare da 4 a 8 MiB

I 4 e gli 8 MiB sono lo spazio riservato all’applicazione. La [tabella attuale](../partitions/jacce-16mb.csv) ha due slot da 4 MiB e un’area separata per i dati. La 0.5e continua a usare questi slot. Gli indirizzi di scrittura del ripristino dipendono solo dalla tabella locale del MAX.

1. Prima di cambiare firmware crea un nuovo backup con **questa 0.5e**. Attendi la conferma di verifica, poi copia `jacce.txt` su un secondo supporto. Tieni l’originale da parte fino alla verifica sul nuovo sistema.
2. Usa la procedura di installazione della versione da 8 MiB quando sarà disponibile. Deve includere il lettore JBK5 e supportare i dati della 0.5e. L’aggiornatore 0.5e serve solo per la tabella attuale. Non usare un aggiornamento della sola app per cambiare le partizioni.
3. Per il primo avvio della nuova generazione usa una scheda con **il solo file di backup**, così il sistema non può importare in anticipo configurazioni o identità dalle vecchie cartelle. Crea un codice locale se richiesto. Ripristina la copia e sblocca il MAX con il codice del backup.
4. Verifica anche il profilo modem con le SIM originali. Controlla identità, profili LoRa, chat, bozze, registrazioni, sveglie e luminosità. La conferma iniziale ripristina anche le regole di registrazione automatica già autorizzate. Un profilo già sospeso rimane sospeso. I controlli per numero e contatto restano attivi.

Il MAX ricostruisce sempre i file in uno spazio temporaneo cifrato su microSD. Riapre il volume e confronta file, cartelle e orari con la copia prima di scrivere sulla memoria attiva. Una destinazione troppo piccola blocca la procedura. Lo stesso controllo si applica ai vecchi archivi JBK1, JBK2, JBK3 e JBK4.

La migrazione è stata provata su memoria simulata con LittleFS reale. Le tabelle da 8 MiB usate nelle prove sono esempi. La verifica con il firmware futuro e con il dispositivo fisico resta necessaria. [Specifiche e requisiti per la versione successiva](backup-format.md)

## Che cosa contiene il file

[Inventario e risultati delle verifiche](backup-audit.md)

| Area | Dati conservati |
| --- | --- |
| Interfaccia e comandi | Lingua, caratteri e dimensioni, sfondi, inversione, luce frontale e della tastiera, azioni dei tasti, suoni, vibrazione, volume, microfono, anteprime e blocco. |
| Radio e trasporto | Impostazioni LoRa salvate, inclusi regione, frequenza, banda, spreading factor, coding rate, preambolo, abilitazione della radio e del TX, potenza e antenna. Nomi, identità, chiavi, IFAC, annunci, nodi, priorità, propagazione, parametri Reticulum, LXMF e RRC. |
| Reti e accesso | Profili Wi-Fi con credenziali, indirizzi e DNS, preferenze LTE di jacce, Bluetooth e associazioni NimBLE memorizzate, ESP-NOW, impostazioni USB e credenziali locali. Alcune periferiche potrebbero richiedere un nuovo abbinamento con un MAX diverso. |
| Modem A7682E | APN Internet del CID 1, IPv4/IPv6 o IPv4 per PPP, stato IMS, tecnologia radio e operatore automatico o manuale verificati per SIM, volume di chiamata acquisito automaticamente da 0 a 5. |
| Comunicazioni | Cronologie ancora conservate dal sistema, inclusi SMS importati, messaggi LXMF e stanze RRC. Contatti, allegati e note vocali gestiti da jacce, registri di chiamata e delle sessioni, avvisi conservati, bozze SMS, LXMF, RRC, IRC, Bluetooth ed ESP-NOW. Le bozze restano bozze. Le risposte private RRC richiedono identità e hub corrispondenti. |
| Altre scelte | Sveglie, fuso orario, NTP, GPS, movimento, passi, contatori di traffico, registri energetici, profili di alimentazione, notifiche, opzioni di emergenza e preferenze delle applicazioni. |
| Archivi | Albero dei file attivi LittleFS, compresi quelli nascosti e il disco USB interno, più le cartelle `/jacce`, `/Voice` e `/.jacce051` con le relative sottocartelle. I file inseriti a mano in queste tre cartelle seguono il backup. È escluso il pacchetto di aggiornamento del modem `/jacce/lfota-stage.bin`. |

La copia include anche i file WAV e MP3 leggibili scelti per le otto sveglie fuori dalle cartelle gestite. Il percorso originale ha la precedenza. Se manca dopo il ripristino, jacce cerca la copia associata alla sveglia in `/jacce`. Il ripristino lascia intatte le altre cartelle musicali. Se mancavano sia l’originale sia una copia, rimane disponibile il tono interno.

La copertura segue i dati presenti in jacce al momento del salvataggio. Restano esclusi i messaggi mai importati dalla SIM, le informazioni custodite unicamente da SIM, modem o servizi remoti, PIN e PUK della SIM, i file estranei sulla scheda, il firmware e la calibrazione hardware. Non si riaprono chiamate, connessioni e operazioni in corso. Valgono i limiti abituali di conservazione delle cronologie. Restano esclusi anche i comandi e gli eventi effimeri mai registrati, come le azioni IRC `/me` e la chat DCC. Le esportazioni nella cartella separata `/Modem` restano sulla scheda. Conservane una copia a parte se ti servono. Dopo un backup o ripristino il MAX conserva anche le bozze e gli avvisi in un registro interno cifrato. Controlla le modifiche ogni 30 secondi durante il normale uso a dispositivo sbloccato e al riavvio o spegnimento dal menu. Una perdita improvvisa di alimentazione può perdere le modifiche successive all’ultima scrittura riuscita.

## Spazio e riservatezza

Per creare un JBK5 prevedi indicativamente il doppio dello spazio dei file interni attivi, delle cartelle gestite sulla microSD e degli audio esterni. Le due codifiche testuali aumentano lo spazio occupato di circa il 78% sui file grandi. Aggiungi un margine per preferenze, metadati, cifratura e allocazione FAT. Durante la verifica la copia precedente rimane presente.

Per il ripristino lascia spazio libero, oltre al file e alle cartelle attuali, per un’altra copia delle cartelle gestite e fino a due volte la capacità del volume dati di destinazione. Per JBK1 aggiungi ulteriori 8 MiB. Prevedi sempre margine per cifratura, record di servizio e cluster FAT, specialmente per molti file piccoli.

Il formato usa un singolo file fino a 4 GiB meno un byte. I limiti della scheda e del driver possono essere inferiori. La scansione supporta 16 livelli sotto le radici gestite, nomi fino a 255 byte e percorsi inferiori a 1.024 byte compreso il punto di montaggio. Il salvataggio si interrompe se non può completare o verificare la copia.

**Conserva il codice originale separato dal file.** Cambiare il codice sul MAX lascia invariata la protezione degli archivi precedenti. Un codice numerico breve è più esposto ai tentativi su una copia del file, dove il blocco temporaneo del MAX non interviene. Preferisci un codice lungo e unico. Senza quello originale non è previsto un recupero del file. La protezione riguarda l’archivio. I file in uso sulla scheda e le cartelle temporanee di ripristino conservano il formato delle rispettive applicazioni.

## Se qualcosa va storto

| Segnalazione | Come procedere |
| --- | --- |
| Dispositivo occupato | Chiudi le sessioni attive e attendi la fine delle operazioni. Riprova con il dispositivo sbloccato. |
| Codice del file errato o file danneggiato | Controlla il codice usato alla creazione e la copia originale. La verifica completa precede la sostituzione dei dati. |
| Spazio o errore di memoria | Controlla la scheda, lo spazio libero e la disponibilità della memoria interna. Conserva una seconda copia prima di riprovare. |
| Migrazione interrotta | Verifica che il nuovo volume possa contenere tutti i file e che la scheda abbia spazio anche per la conversione. La memoria attiva non è stata sostituita. |
| Ripristino interrotto | Ricollega l’alimentazione e reinserisci **la stessa microSD usata durante il ripristino**. Il MAX riprova all’avvio. Lascia intatti i file temporanei fino alla fine. Una copia del solo archivio su una scheda diversa non sostituisce una transazione in corso. |
| Ripristino parziale di bozze o chiamate | Riavvia prima di effettuare un nuovo salvataggio. Il MAX conserva lo stato cifrato per ritentarne la lettura. Se l’avviso persiste, conserva l’archivio originale. |

Una scheda fisicamente guasta o la corruzione del filesystem durante una scrittura possono impedire il recupero. Non formattare la scheda e non installare un altro firmware mentre è in corso il recupero.

## Note per la verifica tecnica

- [Preferenze](../src/boards/tdeckmax/app/BackupPreferences.h). Vengono enumerate le chiavi NVS di `jacce_*` e `nimble_bond`, mantenendo tipo e valore. Sono esclusi i marcatori tecnici `jacce_bb`, `jacce_btguard` e `jacce_boot`. Si controllano i valori riletti e si eliminano le chiavi utente assenti dalla copia. Nella versione attuale la partizione LittleFS smontata misura 8.323.072 byte a partire da `0x810000`. Il lettore rileva la posizione e la dimensione a ogni avvio di servizio.
- [Stato temporaneo](../src/boards/tdeckmax/app/BackupState.h). Prima del riavvio vengono sincronizzati i registri. Lo stato aggiuntivo dell’interfaccia, fino a 256 KiB prima della cifratura, viene autenticato e riletto in `/.jacce-backup.state`. Il salvataggio fallisce se non è possibile conservarlo integralmente.
- [Documento di testo JBK5](../src/boards/tdeckmax/app/BackupText.h). Dopo la cifratura il MAX scrive intestazione, blocchi in Base64 e terminatore. Anche il documento decifrato è testuale e separa le preferenze, i file interni e quelli della scheda. Vedi la [specifica](backup-format.md).
- [Formato JBK5/MAX](../src/boards/tdeckmax/app/BackupArchive.h). L’intestazione di 32 byte comprende 16 byte casuali di sale e un prefisso casuale di 8 byte. La derivazione usa PBKDF2-HMAC-SHA256 con 600.000 iterazioni, come indicato per questa funzione nella [guida OWASP](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html#pbkdf2). [Mbed TLS](https://mbed-tls.readthedocs.io/projects/api/en/v3.6.4/api/file/gcm_8h/) applica AES-256-GCM a blocchi fino a 16 KiB, con tag di 16 byte. Ogni blocco autentica intestazione, numero progressivo e lunghezza. Sono obbligatori un blocco finale autenticato di lunghezza zero e la fine fisica del file.
- [Scrittura e recupero](../src/boards/tdeckmax/app/BackupTransaction.h). Si chiude e rilegge `jacce.part` prima di ruotare l’archivio tramite `jacce.prev`. Per il ripristino si verificano l’archivio e le [cartelle preparate](../src/boards/tdeckmax/app/BackupSD.cpp), prima di intervenire sui dati attivi. Il registro interno `jb_replay` collega identificativo, impronta delle cartelle e chiave temporanea casuale al file cifrato `JCREPLAY.BIN`. In caso di interruzione, il MAX annulla le modifiche iniziali alle preferenze oppure completa la scrittura già autorizzata. Confronta e rilegge i settori da 4.096 byte. Le cartelle precedenti vengono rimosse dopo la verifica.
- Sono riservati sulla scheda anche `JCLFS.TMP`, `JCLFSOLD.TMP`, `JCSNAP.TMP`, `.jacce-restore-reserved-directory-space-for-installing-data-keep-card-in-device-until-restart.tmp`, `JCSNAP.TXN`, `JCBN1`, `JCBN2`, `JCBN3.ARC`, `JCBO1`, `JCBO2`, `JCBO3.ARC` e i nomi delle copie audio `.jab<slot>-<impronta>` in `/jacce`.

## Prove ripetibili senza MAX

In un ambiente POSIX, esegui i comandi dalla radice dei sorgenti. Imposta `IDF_PATH` sulla copia di ESP-IDF 5.5.7 e `ARDUINOJSON` sulla cartella `src` di ArduinoJson 7.4.3. Imposta `LITTLEFS` sulla cartella `fw/littlefs/src/littlefs` delle dipendenze del progetto. La suite usa Mbed TLS compilato per il computer e memorie di prova. I due script finali ricompilano i test con AddressSanitizer e UndefinedBehaviorSanitizer.

```bash
set -e
B="$(mktemp -d)"
cmake -S tests/phonejournal -B "$B" -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DMBEDTLS_SOURCE_DIR="$IDF_PATH/components/mbedtls/mbedtls" \
  -DLITTLEFS_SOURCE_DIR="$LITTLEFS" \
  -DARDUINOJSON_SOURCE_DIR="$ARDUINOJSON"
cmake --build "$B" --parallel 4
ctest --test-dir "$B" --output-on-failure
bash tests/host/backup/run.sh "$B/mbedtls/library/libmbedcrypto.a" "$LITTLEFS"
bash tests/host/run_backup_sd.sh "$B/mbedtls/library/libmbedcrypto.a"
python3 tests/host/backup/inventory.py
python3 scripts/verify-release.py
```

Le prove comprendono dati su più blocchi, PIN errato, alterazione, troncamento e riordino, tipi NVS, fallimenti durante la scrittura, interruzione di un settore, ripresa dopo il riavvio e rotazione delle cartelle. Per provare l’interfaccia attiva `JACCE_TEST_UI_MATRIX=ON` nella build del simulatore e seleziona i test con `ctest -R ui_backup_`.

## Collaudo su un MAX di prova

Usa dati di prova e conserva una copia indipendente. Configura la tastiera illuminata, un profilo radio personalizzato, una rete, una sveglia con audio esterno, messaggi e bozze diversi per canale. Crea il backup, verifica che `jacce.txt` inizi con `jacceOS encrypted backup JBK5` e termini con `[end]`, copialo su una seconda scheda e cambia PIN e preferenze. Verifica che il codice errato e una copia incompleta lascino lo stato corrente invariato. Ripristina la copia integra, verifica lo sblocco col PIN originale e confronta dati, file, chiavi pubbliche, profilo radio e riproduzione della sveglia. Controlla che i file esterni alla gestione di jacce siano rimasti invariati. Ripeti un avvio normale per verificare le preferenze persistenti. La simulazione delle interruzioni tra operazioni non copre il comportamento elettrico della scheda durante la perdita di alimentazione.

Per il modem usa una SIM di prova con un APN valido e annota il profilo iniziale. Prova separatamente l’APN manuale con IPv4/IPv6 e la scelta IPv4 per PPP. Parti da una versione senza livello di chiamata salvato. Esegui il backup direttamente, prima a modem acceso e poi a modem spento. Controlla che la lettura avvenga senza telefonate o modifiche, che conservi il livello rilevato e che il modem torni allo stato iniziale. Prova anche annullamento, SIM diversa e silenzio radio, verificando che il file precedente rimanga intatto se la lettura fallisce. Dopo il backup cambia il profilo, spegni il modem e ripristina. Verifica prima lo stato in attesa, poi che una SIM diversa mantenga le proprie impostazioni. Reinserisci la SIM originale e controlla nome APN, famiglia, IMS, tecnologia e operatore dopo il riaggancio. Verifica il volume con una nuova chiamata ordinaria e ripeti il controllo dopo un altro riavvio. Prova sia la selezione automatica sia una rete autorizzata scelta manualmente. Verifica che il codice numerico mantenga gli zeri iniziali e che la scelta segua solo la SIM corretta. Ripeti il passaggio a 8 MiB con la versione finale del firmware di destinazione.
