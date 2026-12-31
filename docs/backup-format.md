# JBK5 · Contratto di compatibilità per la prossima generazione

[Uso e ripristino](backup.md) · [Lettore e transazione](../src/boards/tdeckmax/app/BackupTransaction.h) · [Test di migrazione](../tests/host/backup/roundtrip.cpp)

Il lettore della 0.5e accetta JBK1, JBK2, JBK3, JBK4 e JBK5. Lo scrittore produce solo il file di testo cifrato JBK5. Ogni versione nuova che dichiari la migrazione dalla 0.5e deve continuare a leggere questi formati e interpretare i dati delle applicazioni. Il numero di versione del firmware, l’indirizzo della partizione sorgente e il numero degli slot non sono criteri di compatibilità dell’archivio.

## Cambiare dimensione all’applicazione

- Conservare il lettore di queste versioni, i limiti e i test. Su una flash da 16 MiB due slot da 8 MiB occuperebbero da soli l’intera flash. Un solo slot da 8 MiB a `0x10000` lascia intatta l’attuale partizione dati a `0x810000`. La scelta di slot, aggiornamenti e rollback spetta al firmware di destinazione.
- Il lettore cerca una sola partizione dati scrivibile chiamata `littlefs`, sottotipo `0x82` storico o `0x83` nativo, con cifratura hardware della partizione disabilitata. Blocchi da 4.096 byte. La dimensione dell’applicazione non impone un limite al volume dati. L’indice temporaneo richiede 8 byte di RAM per settore, oltre ai buffer. Il file di lavoro deve poter contenere 40 byte più 4.112 byte per settore entro gli offset positivi a 32 bit con segno. Il sistema può usare sia una posizione diversa sia una dimensione diversa. I controlli devono continuare a usare la tabella attiva. Non copiare offset dall’archivio.
- Conservare le chiavi e i tipi NVS, i formati interni delle singole applicazioni e la semantica dei percorsi. In caso di modifiche preparare convertitori espliciti per ogni formato interessato, ad esempio dati binari delle sveglie, registro SMS, credenziali, identità, storico RRC e file interni del disco USB. Una modifica alla struttura dei dati richiede prove ulteriori anche se la dimensione della flash è invariata.
- La lettura delle bozze e del registro temporaneo supporta JUI1, JUI2 e JUI3. JUI2 conserva anche il profilo di registrazione autenticato e l’identificativo della build di origine. JUI3 estende la struttura con gruppi di risposte private legati a identità e hub, bozze delle sessioni e profilo opzionale. Conservare tutti e tre i lettori. Per i salvataggi precedenti si riconoscono i cinque identificativi ELF delle 0.5c-2 supportate e quelli delle prime sette 0.5d. Il profilo viene riconosciuto esclusivamente se l’autenticazione riesce. Un profilo sconosciuto resta nei dati NVS. Il ripristino esplicitamente confermato con i codici trasferisce lo stato autenticato delle regole, comprese quelle automatiche. Una sospensione preesistente resta tale. Un normale avvio non riassegna autorizzazioni.
- Conservare la versione che ha iniziato un ripristino fino alla fine della transazione. Un file di recupero è legato al dispositivo e alla configurazione locale di memoria. Per migrare basta `jacce.txt`.

## File di testo JBK5

[BackupText.h](../src/boards/tdeckmax/app/BackupText.h) definisce due documenti ASCII con righe terminate da LF, senza BOM. Il file sulla scheda ha la seguente struttura. Le parentesi angolari indicano campi da sostituire.

```text
jacceOS encrypted backup JBK5
020:<Base64 dei 32 byte di intestazione>
[ciphertext]
<righe dei blocchi autenticati>
[end]
```

Dopo l’autenticazione e la decifratura, la concatenazione dei dati restituisce il documento seguente, sempre testuale. Il sistema lo genera e lo legge in memoria a blocchi. Sulla scheda non viene mai scritto un documento di configurazione decifrato.

```text
jacceOS configuration 1
[preferences]
<righe NVS con tipi e valori>
[littlefs]
<righe dell’albero JFS1 e della sua impronta>
[microSD]
<righe SD>
[end]
```

Ogni riga dati usa tre cifre esadecimali minuscole, un separatore `:`, Base64 standard con padding e LF. Il numero indica i byte prima della codifica, da 1 a 3.072. Tutte le righe dati di ogni sezione, tranne l’ultima, contengono 3.072 byte prima della codifica. La rappresentazione è canonica. Il lettore ricodifica e confronta il testo, esige l’ordine esatto delle sezioni e rifiuta dati dopo il terminatore. La codifica conserva anche valori binari, byte nulli, grandi archivi e caratteri Unicode senza conversioni locali. La protezione del contenuto dipende da AES-GCM e dal codice scelto.

Il ripristino cerca prima `jacce.txt`, poi un’eventuale copia in rotazione `jacce.prev`, infine il vecchio `jacce.jbk`. Un file trovato e illeggibile interrompe l’operazione. Le copie JBK1–4 conservano il formato binario originale. Il ricevente deve supportare JBK5 per importare il nuovo testo.

## Struttura dei campi codificati

Tutti gli interi sono senza segno e little endian, salvo diversa indicazione. Le dimensioni sono in byte. Gli identificativi di versione del formato sono byte numerici, non cifre ASCII.

| Ordine | Elemento | Schema |
| --- | --- | --- |
| 1 | [Intestazione](../src/boards/tdeckmax/app/BackupArchive.h) | 32 byte. `JBK`, versione da 1 a 5, `MAX`, profilo 1, sale casuale di 16 byte e prefisso casuale di 8 byte. |
| 2 | Blocchi autenticati | Lunghezza u32, dati cifrati fino a 16.384 byte e tag di 16 byte. Il blocco vuoto finale è obbligatorio e conclude il flusso autenticato. Per JBK5 segue la chiusura del documento esterno. |
| 3 | Flusso logico dentro i blocchi | JBK5 contiene il documento a sezioni descritto sopra. JBK3 e JBK4 contengono NVS, albero JFS1, impronta di 32 byte dell’albero e cartelle SD. JBK2 include anche un descrittore JVOL e l’immagine di origine subito prima dell’albero. In JBK1 ci sono solo NVS, immagine di esattamente `0x7f0000` byte e cartelle SD. |

PBKDF2-HMAC-SHA256 usa il codice originale e il sale per 600.000 iterazioni, producendo 32 byte. AES-256-GCM usa come nonce il prefisso e il numero del blocco u32, che parte da zero. I dati autenticati associati comprendono l’intera intestazione, il numero del blocco e la lunghezza u32. Autenticare prima dell’uso e rifiutare i formati sconosciuti.

**[Preferenze NVS](../src/boards/tdeckmax/app/BackupPreferences.h)**. Un u32 indica la dimensione complessiva dei record. Ogni record contiene namespace e nome, ciascuno su 16 byte con terminazione nulla, tipo NVS u8, byte riservato zero, lunghezza u16 e valore. Le stringhe comprendono il terminatore. Sono vietati duplicati. È obbligatorio un record di autenticazione del proprietario. Il blocco NVS ha un limite di 48 KiB, 630 record, 4.000 byte per stringa e 20.480 per blob. In fase di installazione si controlla la capacità effettiva della partizione ricevente, tenendo conto dei namespace presenti, del registro di transazione e della pagina di compattazione. Il lettore non modifica bootloader, dati OTA, calibrazioni e registri della piattaforma.

**[Profili modem JBK4 e JBK5](../src/boards/tdeckmax/app/ModemProfileCodec.h)**. In `jacce_sim`, `air_key` è la chiave di 32 byte e `air_v1` contiene il record autenticato dal codec telefonico con contesto `jacce.modem.network.v1`. I due blob viaggiano nella stessa protezione esterna del backup. Il testo in chiaro in memoria inizia con `JMP`, versione numerica u8 (1 o 2) e numero di profili u8 da 1 a 8. Ogni profilo comprende impronta SIM di 32 byte distinta e non nulla, stato IMS u8 (0, 1 o 255), modalità CNMP u8 (2, 13, 38 o 255), flag IPv4 u8, lunghezza u8 e nome APN da 0 a 62 byte. 255 indica un valore sconosciuto. Il flag IPv4 richiede un nome valido. Senza APN è necessario almeno un dato radio.

**Selezione dell’operatore.** Se nessuna SIM ha una scelta registrata, il codec conserva la versione 1 (JMP1). In JMP2, dopo l’APN di **ogni** profilo segue un u8. Il valore 255 indica scelta sconosciuta, 0 selezione automatica. Entrambi concludono il profilo. I valori 5 e 6 introducono altrettante cifre ASCII del codice PLMN, compresi gli eventuali zeri iniziali, poi un u8 AcT (0 GSM, 3 EDGE, 7 LTE o 255 non specificato). Rifiutare altri valori, profili troncati e byte residui. La modalità CNMP è indipendente (2 automatica, 13 solo GSM, 38 solo LTE). Leggendo JMP1 non si deduce un operatore manuale né si forza la selezione automatica. Per importare una tabella JMP2 il firmware di destinazione deve supportare questa revisione interna, anche se il formato esterno resta JBK5.

Il volume `jacce_ui/call_vol` è un u8 da 0 a 5. La prima revisione JBK4 poteva ometterlo. Questa revisione accetta i vecchi archivi e richiede il livello verificato prima di pubblicare una nuova copia. In JBK5 il volume è obbligatorio anche in lettura. La maschera opzionale `air_apn` identifica gli APN manuali o importati che vanno ricontrollati anche dopo la prima applicazione. Sono ammessi solo bit relativi a profili dotati di APN.

Solo nella copia esportata, `air_wait` u8 deve avere un bit per ciascun profilo presente e nessun altro bit. Senza profili mancano tabella, chiave e maschera. In presenza di `pdp_owner` il relativo APN è obbligatorio. Un errore di acquisizione pendente in `air_fault` impedisce l’esportazione. Il lettore valida i record prima della scrittura. Il [registro locale](../src/boards/tdeckmax/app/ModemProfileStore.h) azzera il singolo bit dopo la verifica della SIM e del risultato. Il ripristino locale può terminare prima di quello radio. Preservare la maschera residua in caso di riavvio e ripristinare quella precedente in caso di annullamento della transazione locale.

**[Descrittore JVOL, solo JBK2](../src/boards/tdeckmax/app/BackupVolume.h)**. 32 byte. Firma `JVOL`, tre versioni u8 pari a 1 per descrittore, NVS e albero, un byte di flag zero. Seguono sei u32 per dimensione slot app sorgente, capacità sorgente dei dati, settore, versione del formato su disco LittleFS e due campi riservati zero. L’immagine integrale è lunga esattamente quanto la capacità sorgente.

**[Albero JFS1](../src/boards/tdeckmax/app/BackupTree.h)**. Firma `JFS` e versione 1, attributo della radice e sequenza ricorsiva in ordine LittleFS. Il tag 0 conclude una directory. Il tag 1 apre una directory e il tag 2 introduce un file. Per entrambi seguono lunghezza del nome u16, nome senza terminatore e attributo. L’attributo `t` conserva la rappresentazione originale del tempo di modifica con lunghezza u16 e dati grezzi. `0xffff` indica assenza. Un file contiene poi lunghezza u32 e dati. Profondità massima 32 e percorso massimo 1.024 byte. Il digest SHA-256 copre il flusso JFS1 completo, dalla firma al terminatore della radice. Viene confrontato anche dopo aver rimontato il volume ricostruito.

**[Cartelle SD](../src/boards/tdeckmax/app/BackupSD.cpp)**. Firma `SD`, versione 1 e maschera delle tre radici in ordine `/jacce`, `/Voice`, `/.jacce051`. Per ogni radice presente seguono le voci. Tag come nell’albero interno, lunghezza del nome u8 e nome senza terminatore. Per i file seguono lunghezza u32, data di modifica i64 e contenuto. Le copie delle suonerie esterne usano nomi riservati nella prima radice.

## Ricostruzione e controllo della destinazione

Il firmware verifica l’intero archivio prima della preparazione. Il [dispositivo di lavoro cifrato](../src/boards/tdeckmax/app/BackupScratch.h) usa una chiave indipendente e un indice volatile delle revisioni per ogni settore. Il codice crea il filesystem di destinazione **solo su questo supporto temporaneo**. JBK5, JBK4, JBK3 e JBK2 forniscono direttamente l’albero. La vecchia immagine di JBK2 viene autenticata e scartata. Il lettore rifiuta i marcatori interni di reset pendente. Il pacchetto modem di vecchi backup viene autenticato e scartato. JBK1 richiede un secondo supporto temporaneo per aprire in sola lettura l’immagine di origine.

Dopo il confronto dei dati il sistema prepara l’immagine locale di recupero cifrata. Con JTX2 questa immagine include la disposizione locale di app e dati. Il codice verifica la corrispondenza anche dopo un’interruzione. Le preferenze possono essere annullate prima della prima cancellazione di un settore. Dopo l’inizio della scrittura del volume, il recupero completa l’operazione sulla stessa scheda. Prima della rotazione delle cartelle il sistema rilegge l’intero intervallo scritto e confronta numero, tipi e contenuti delle preferenze. La copia temporanea locale viene eliminata al termine. Al primo caricamento il MAX trasforma la ricevuta di ripristino in una ricevuta ordinaria. I riavvii successivi recuperano lo stato dell’interfaccia senza ripetere l’importazione di preferenze o permessi.

## Criteri di collaudo

Le prove in [roundtrip.cpp](../tests/host/backup/roundtrip.cpp) utilizzano la libreria LittleFS del firmware. Controllano i cinque formati, i tipi NVS e le chiavi sconosciute, i file e i loro attributi, la ripresa dopo interruzione, il cambio di indirizzo con ripristino pendente e l’archivio originale invariato. Eseguire anche i [test di struttura](../tests/host/backup/tree.cpp), dei [settori temporanei](../tests/host/backup/scratch.cpp) e dello [stato delle applicazioni](../tests/phonejournal/test_backup_checkpoint.cpp). Le [istruzioni di prova](backup.md#prove-ripetibili-senza-max) indicano le dipendenze.

| App di destinazione | Inizio dati | Capacità dati | Risultato atteso |
| --- | --- | --- | --- |
| 8 MiB | `0x810000` | `0x7f0000` | Albero logico identico, file e attributi confrontati byte per byte |
| 8 MiB | `0x910000` | `0x6f0000` | Tutti i file, le directory e gli attributi coincidono |
| 8 MiB | `0x1010000` | `0xbf0000` | Stesso risultato su flash più grande |
| 5.636 KiB | `0x5a1000` | `0x270000` | Dimensione del firmware non multipla di 1 MiB |
| 12 MiB | `0x10000` | `0x800000` | Dati prima dell’applicazione |
| 32 MiB | `0x2010000` | `0x1100000` | Volume dati da 17 MiB, poi nuova copia e ritorno a 4 MiB |
| 8 MiB | `0x810000` | 64 KiB | Volume insufficiente per i file di prova. Nessuna scrittura attiva |
| 8 MiB | `0x800000` | 64 KiB | Area sovrapposta all’app. Nessuna scrittura attiva |

Queste tabelle simulano destinazioni possibili. Il pacchetto della 0.5e conserva i due slot da 4 MiB. Il collaudo finale dovrà usare l’immagine da 8 MiB effettiva, la sua tabella definitiva, una microSD fisica e dati di prova.

Il namespace `jacce_ts` conserva il limite temporale riservato da ciascuna identità LXMF. Fa parte del blocco delle preferenze. Un archivio meno recente che non contiene il limite resta leggibile. I nuovi invii iniziano una nuova sequenza, i tentativi relativi ai messaggi esistenti riusano il valore memorizzato.
