# Manutenzione del modem A7682E

Con **jacceOS 0.5e** puoi leggere la revisione del modem sul T-Deck MAX e verificare il supporto di `AT+LFOTA`. L’installazione di jacceOS aggiorna l’ESP32-S3 e lascia invariato il firmware del modem, detto *baseband*.

**Per aggiornare il modem serve un delta LFOTA ufficiale per la coppia esatta di revisioni.** Il progetto non include delta. Prima di procedere ottieni dal produttore del modem o della scheda la conferma della variante, le note della versione, la dimensione, lo SHA-256 tramite un canale fidato e le istruzioni di recupero. Il riconoscimento del comando LFOTA e la corrispondenza di un hash locale non certificano la compatibilità del pacchetto.

Per configurare la rete consulta prima [APN Internet e registrazione IMS](T-Deck-MAX.md#apn-internet-e-registrazione-ims). L’aggiornamento della baseband non garantisce la disponibilità di VoLTE.

## Prima della manutenzione

Se usi **Archivio**, termina le scritture ed espelli in sicurezza tutte le unità dal computer. Il MAX conferma l’espulsione dell’ultima unità e si riavvia in **Solo ricarica** senza mostrare di nuovo la scelta USB. Puoi lasciare il cavo collegato. Se il computer non invia il comando al MAX e la schermata **Archivio** resta aperta, scollega il cavo solo dopo che il computer ha confermato la rimozione sicura di tutte le unità. Attendi il riavvio prima di autorizzare la manutenzione.

- Usa un cavo USB dati stabile e lascia inserita la batteria, carica almeno al **60%**. Evita hub instabili, sospensione del computer, riavvii e scollegamenti. Se il modem si spegne o compaiono avvisi di tensione, verifica prima l’alimentazione.
- Tieni il modem attivo. Termina chiamate, invii di SMS, sessioni USSD e operazioni sulla SIM. Interrompi il [tethering USB](USB-LTE.md). Prima della manutenzione scegli **Impostazioni → Connessioni → Cellulare → Servizi cellulari → Voce e SMS** e attendi la chiusura di PPP.
- Il dispositivo richiede una batteria rilevata, tensione tra 3.800 e 4.400 mV, temperatura tra 5 e 45 °C e memoria PSRAM sufficiente per l’intero delta. Durante la manutenzione i normali servizi mobili restano indisponibili.

Il MAX riserva la memoria in pagine da 16 KiB, con l’ultima ridotta alla dimensione necessaria. Un delta da 5 MiB richiede 320 pagine e un indice di 1.280 byte. La frammentazione può ancora impedire l’allocazione di una pagina. Se la prenotazione fallisce, il MAX libera i blocchi e interrompe la procedura prima dell’invio al modem. Il limite di 5 MiB è un limite software e non indica la capacità della partizione FOTA del modem.

Il MAX calcola lo SHA-256 sull’intero contenuto in memoria prima del consenso e lo ripete dopo la conferma fisica. Il trasferimento successivo verso il modem legge solo le pagine verificate. Non viene riletto alcun dato dalla scheda o dal computer durante la scrittura.

## Leggere la revisione dal computer

Il [programma per PC](../scripts/jacce-baseband.py) richiede Python 3.9 o successivo e pySerial per il collegamento USB. Esegui i comandi PowerShell dalla **radice del repository**, dove si trova la directory `scripts`. Se il tuo sistema usa `python3`, sostituisci `py` con `python3` e indica la porta seriale del MAX.

```powershell
py -m pip install pyserial==3.5
```

1. Sblocca il MAX e seleziona **Seriale** sul computer fidato. Chiudi il monitor seriale e ogni applicazione che usa la porta. Se il MAX è già in Seriale, lascia il cavo collegato.
2. Apri **Impostazioni → Connessioni → Cellulare → Modem → Firmware**. Tocca **Baseband USB → Avvia**. Solo lo schermo del telefono può autorizzare il servizio. Il telefono si blocca e la manutenzione prende il controllo del modem. Durante la manutenzione l'interfaccia normale e i servizi telefonici, incluse le chiamate di emergenza, sono sospesi. Tieni disponibile un altro telefono.
3. Avvia il programma entro 150 secondi. Il rilevamento iniziale dura fino a 60 secondi. Usa la porta assegnata al MAX dal sistema. L'esempio impiega COM7.

```powershell
$porta = "COM7"
py ./scripts/jacce-baseband.py --port $porta --offline
```

Con `--offline` il programma legge revisione e supporto LFOTA senza scaricare file. Al termine restituisce la UART alla telefonia. La manutenzione può spegnere e riaccendere il modem. L’ESP32-S3 resta in esecuzione e mantiene la porta seriale già autorizzata. Lo schermo torna bloccato. Ripeti l’autorizzazione sul MAX per ogni nuova sessione. Il distacco del cavo, lo spegnimento del computer o una sospensione prolungata della USB revocano la sessione. Il protocollo `LIVE` riserva la seriale alla manutenzione fino alla fine della sessione. Per la [sincronizzazione dell’orologio](T-Deck-MAX.md#sincronizzare-lorologio-dal-computer) torna prima alla modalità ordinaria e sblocca il MAX.

**Identificazione della B15 e della B18.** Per una revisione abbreviata il MAX incrocia modello e build di `SIMCOMATI`, sottoversione di `CSUB` e riferimento radio di `*READVER`. La B15V01 del 19 novembre 2024 con RF V102210927 viene identificata come `A011B15V01A7682M7_A7682E_V102210927`. La destinazione B18V03 corrisponde alla build del 30 giugno 2026. La verifica si ripete prima della scrittura e sul modem riavviato. Valori mancanti, non riconosciuti o incoerenti impediscono di usare una revisione abbreviata. Il codice tecnico non identifica il P/N commerciale. Su microSD il nome breve può selezionare un download candidato. Il trasferimento al modem richiede comunque la verifica completa.

**Compatibilità B18.** La 0.5e riconosce le funzioni già qualificate sulla B15. Sulla B18 verifica i comandi disponibili per registrazione delle chiamate, note tramite U22 e gestione dei file del modem. Controlla **Cellulare → Modem → Funzioni supportate** dopo la manutenzione. Una risposta positiva al test del comando non prova il funzionamento completo. Il servizio GSM 900 e la conservazione dei dati interni richiedono conferma. Prima della manutenzione copia altrove i file del modem che vuoi conservare.

Senza `--offline`, la sola lettura con `--port` può anche scaricare nella directory corrente il [pacchetto completo MADL](#archivio-completo-madl) quando trova una revisione candidata. La richiesta al servizio esterno indicato in [`MADL_URL`](../scripts/jacce-baseband.py) riguarda il file pubblico e omette gli identificativi del dispositivo e della SIM.

Per ottenere una bozza in inglese da sottoporre al [produttore del modem](https://www.simcom.com/contact.html), usa il comando seguente. La bozza resta sul computer. Il programma non invia messaggi e non scarica file.

```powershell
py ./scripts/jacce-baseband.py --port $porta --request
```

Se manca la revisione completa, interrompi la procedura. Evita di dedurre il suffisso del modello dal nome di un archivio.

## Scegliere come preparare il delta

Puoi inviare il delta dalla porta seriale `LIVE`, leggerlo direttamente dalla microSD oppure scaricarlo sul MAX tramite HTTPS. Tutti i percorsi richiedono un comando separato per l’installazione e la [conferma fisica](#conferma-fisica-e-recupero).

| Operazione | Revisioni ammesse | Dichiarazione nel catalogo |
| --- | --- | --- |
| Upgrade | Stesso ramo, numero B maggiore | Schema 1 oppure schema 2 con `UPGRADE` |
| Downgrade | Stesso ramo, numero B minore | Schema 2 con `DOWNGRADE` e riferimento del produttore |
| Crossgrade | Ramo diverso oppure stesso ramo e stesso numero B con Vxx diversa | Schema 2 con `CROSSGRADE` e riferimento del produttore |

Il codice hardware M6 o M7 e il riferimento RF devono coincidere in tutti i casi. Downgrade e crossgrade richiedono due revisioni complete con entrambe le qualifiche Vxx. Il valore Vxx identifica una variante e non indica un ordine cronologico. Per tornare alla versione precedente serve un secondo delta ufficiale per il percorso inverso. L’archivio della partenza e il delta di andata non consentono il ripristino.

**Prima di un downgrade o crossgrade** chiedi al produttore del modem l’autorizzazione per quello specifico P/N, il delta, le versioni esatte, l’hash e le istruzioni per un eventuale recupero USB nativo. Verifica il riferimento della pratica tramite un canale indipendente. Il MAX controlla il formato del riferimento e lo mostra al proprietario. Non dispone di una chiave pubblica con cui verificarne l’autenticità. L’assenza di conferma del produttore o di una via di recupero è motivo per fermarsi.

### Con il computer

Conserva catalogo e delta in una cartella privata, fuori dal repository. Compila il [catalogo JSON](#schema-del-catalogo) con i dati confermati dal fornitore.

```powershell
$catalogo = Read-Host "Percorso completo del catalogo JSON"
```

Se possiedi già il file locale, procedi alla verifica. Se hai ricevuto un URL HTTPS diretto, puoi scaricare il file con la rete del computer, anche a dispositivo scollegato.

```powershell
$url = Read-Host "URL HTTPS diretto del delta"
$origine = Read-Host "Revisione completa di partenza"
$destinazione = Read-Host "Revisione completa di arrivo"
py ./scripts/jacce-baseband.py --fetch-delta $url --catalog $catalogo --source $origine --target $destinazione
```

Usa un URL senza segreti o credenziali. Il programma confronta entrambe le revisioni con il catalogo, verifica il certificato TLS e rifiuta reindirizzamenti, risposte parziali o compresse. Controlla dimensione, formato e SHA-256 prima di rendere disponibile il file accanto al catalogo. Se il file esiste, lo verifica senza sostituirlo. Sui sistemi POSIX la cartella deve supportare i collegamenti fisici.

**Verifica senza trasferimento.** Entra in **Baseband USB** ed esegui il comando seguente. Il programma seleziona il delta per l’esatta revisione letta dal modem.

```powershell
py ./scripts/jacce-baseband.py --port $porta --catalog $catalogo
```

**Trasferimento.** Confronta origine, destinazione, numero di byte e hash con i dati del fornitore. Solo se coincidono rientra in **Baseband USB** e richiedi l’invio all’ESP32-S3. Il programma accetta `--apply` soltanto se il MAX dichiara `LIVE`. Le revisioni precedenti permettono la sola verifica e possono riavviare il MAX già entrando nel servizio.

```powershell
py ./scripts/jacce-baseband.py --port $porta --catalog $catalogo --apply
```

Per downgrade e crossgrade aggiungi rispettivamente `--operation downgrade` o `--operation crossgrade` sia all’anteprima sia al comando con `--apply`. L’operazione predefinita è `upgrade`. Una scelta in conflitto con il catalogo interrompe il trasferimento prima del primo blocco.

Attendi la richiesta sul display e segui le indicazioni di [conferma e recupero](#conferma-fisica-e-recupero).

### Da una microSD locale, anche senza rete

Per preparare la scheda su PC, metti catalogo e delta originale nella stessa cartella e collega la microSD con un lettore. Non è necessario collegare il MAX. Indica la radice della scheda e le due revisioni complete.

```powershell
$catalogo = Read-Host "Percorso del catalogo JSON"
$scheda = Read-Host "Radice della microSD o cartella di preparazione"
$origine = Read-Host "Revisione completa di partenza"
$destinazione = Read-Host "Revisione completa di arrivo"
py ./scripts/jacce-baseband.py --prepare-sd $scheda --catalog $catalogo --source $origine --target $destinazione
```

Anche per `--prepare-sd` aggiungi `--operation downgrade` o `--operation crossgrade` quando necessario. Il programma controlla entrambi i nomi prima di scrivere. Se esistono file diversi si ferma senza sostituirli. Prima pubblica il delta verificato in **`/lfota.bin`** e lo rilegge, poi crea **`/jacce/lfota.txt`**. La preparazione locale non usa rete, porta seriale o pySerial.

Puoi anche copiare direttamente il delta originale con questi nomi e creare a mano il manifesto in ASCII senza BOM. Usa esattamente due righe con un singolo spazio tra i campi e terminatori LF o CRLF. Per un upgrade il formato è il seguente.

```text
LFOTA1 ORIGINE DESTINAZIONE NUMERO_DI_BYTE SHA256_MINUSCOLO
LOCAL
```

Per le altre due operazioni usa `LFOTA2` con l’operazione e il riferimento confermato dal produttore. Sostituisci i segnaposto. Per il cambio di ramo o variante sostituisci `DOWNGRADE` con `CROSSGRADE`.

```text
LFOTA2 DOWNGRADE SIMCOM-RIFERIMENTO ORIGINE DESTINAZIONE NUMERO_DI_BYTE SHA256_MINUSCOLO
LOCAL
```

Espelli la scheda dal computer, inseriscila nel MAX e scegli **Verifica delta su microSD** in **Impostazioni → Connessioni → Cellulare → Modem → Firmware**. Il percorso `LOCAL` legge soltanto `/lfota.bin`. Nessun URL, orologio sincronizzato o servizio dati è richiesto. Lascia la scheda inserita. Verifica la destinazione, disattiva i dati mobili e collega l’alimentazione USB. Seleziona **Installa delta → Avvia**. Alla rilettura il manifesto deve coincidere interamente con quello verificato. Il MAX verifica ancora sorgente, dimensione e hash sul contenuto caricato in memoria prima di chiedere il consenso. Il solo inserimento della scheda non installa nulla.

### Scaricare il delta sulla microSD tramite HTTPS

1. Su una microSD fidata crea `/jacce/lfota.txt` in ASCII senza BOM. Servono due righe, un solo spazio tra campi, terminatori LF o CRLF e al massimo 768 byte. Sostituisci i segnaposto con dati reali verificati.

```text
LFOTA1 REVISIONE_COMPLETA_DI_PARTENZA REVISIONE_COMPLETA_DI_DESTINAZIONE NUMERO_DI_BYTE SHA256_MINUSCOLO
https://server.example.invalid/percorso/delta.bin
```

2. Usa la stessa prima riga del [percorso locale](#da-una-microsd-locale-anche-senza-rete), inclusa la variante `LFOTA2` se necessaria. Segui i vincoli del [catalogo](#schema-del-catalogo) per revisioni, dimensioni e hash. Il dispositivo si fida del manifesto e non verifica una firma del produttore. L’URL HTTPS deve avere un nome DNS, la porta predefinita e un percorso, senza credenziali né frammenti. Sono ammessi al massimo 512 caratteri. Il server deve rispondere direttamente con stato 200 e un unico `Content-Length` esatto, senza compressione o codifica `chunked`.
3. Controlla data, ora, spazio disponibile e connessione Wi-Fi o LTE. Apri **Impostazioni → Connessioni → Cellulare → Modem → Firmware**. Tocca **Scarica delta**, verifica la rete indicata e conferma con **Scarica**. I dati mobili possono comportare costi. Il dispositivo verifica il certificato e rifiuta reindirizzamenti. Riserva `/jacce/lfota-stage.bin` al programma, che può sovrascriverlo. Lascia la microSD inserita.
4. Attendi il controllo del file riletto dalla scheda. Controlla **Versione verificata**, disattiva i dati mobili e collega l’USB. Torna alla sezione **Modem** della diagnostica e scegli **Installa delta → Avvia**. L’autorizzazione vale per un solo ingresso in manutenzione. Il dispositivo verifica nuovamente manifesto, file e revisione. Un normale riavvio o il solo inserimento della scheda non avviano l’installazione.

## Conferma fisica e recupero

1. Confronta sul display **operazione, revisione di partenza, riferimento del produttore se richiesto, destinazione e SHA-256** con i dati ottenuti dal fornitore tramite un canale indipendente. Se coincidono, tieni premuto **BOOT** per 3 secondi entro 90 secondi. In caso di dubbio lascia scadere la conferma.
2. Mantieni alimentato il dispositivo. Dopo `APPLY` il programma per PC attende fino a 60 minuti. La conferma finale richiede la rilettura del modello e della revisione di destinazione dopo il riavvio del modem.
3. Al ritorno in modalità normale controlla **Cellulare → Diagnostica**, registrazione sulla rete e servizi della SIM. Se un invio SMS ha esito incerto, controlla la ricezione prima di ritentare.

**Se la scrittura si interrompe o l’esito rimane incerto, mantieni collegati USB e batteria.** Non riavviare e non ripetere l’operazione. Una protezione persistente può sospendere il controllo del modem per 20 minuti anche dopo un riavvio di jacceOS. Attendi l’esito sul dispositivo e segui le istruzioni di recupero del fornitore. La scadenza del blocco da sola non certifica il completamento.

## Schema del catalogo

Il programma per PC accetta un file JSON UTF-8 fino a 1 MiB. L’esempio mostra la struttura. Lo zero e i segnaposto sono intenzionalmente invalidi.

```json
{
  "schema": 1,
  "model": "A7682E",
  "format": "LFOTA",
  "updates": [
    {
      "source": "REVISIONE_COMPLETA_DI_PARTENZA",
      "target": "REVISIONE_COMPLETA_DI_DESTINAZIONE",
      "file": "fbf_dfota.bin",
      "size": 0,
      "sha256": "SHA256_CONFERMATO_DAL_FORNITORE"
    }
  ]
}
```

- È ammessa una voce per sorgente, con nomi e hash distinti. Evita campi aggiuntivi o duplicati.
- `source` e `target` includono le qualifiche `Vxx` se presenti. Il programma riconosce A011 M7 da B10, A110 M6 e A124 M7. Servono la stessa variante M e lo stesso codice finale `A7682E_V` seguito da nove cifre. Lo schema 1 accetta solo numeri B crescenti nello stesso ramo.
- Per lo schema 2 imposta `"schema": 2` e aggiungi a ogni voce `"operation": "UPGRADE"`, `"operation": "DOWNGRADE"` oppure `"operation": "CROSSGRADE"`. Solo le ultime due richiedono anche `"approval": "SIMCOM-RIFERIMENTO"`. Sostituisci `RIFERIMENTO` con il codice della pratica, da 4 a 16 lettere maiuscole ASCII o cifre. L’approvazione deve riferirsi al singolo delta e dispositivo. Conserva separatamente la documentazione ricevuta.
- `file` è un file regolare accanto al catalogo. Il nome comprende da 1 a 128 lettere ASCII, cifre, trattini o trattini bassi, seguiti da `.bin`. Sono esclusi percorsi, collegamenti simbolici, nomi riservati e componenti MADL.
- `size` è un intero da 1.024 a 5.242.880 byte inclusi. `sha256` contiene 64 cifre esadecimali minuscole. I filtri escludono anche immagini e archivi riconosciuti.

## Archivio completo MADL

Per scaricare o verificare il [pacchetto pubblicato dal produttore della scheda](https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/docs/update_fw.md#A7682E) senza dispositivo usa il comando autonomo seguente. Un file esistente diverso viene conservato.

```powershell
py ./scripts/jacce-baseband.py --fetch-madl
```

| Campo | Valore controllato |
| --- | --- |
| Archivio | `A011B18A7682M7_A7682E_V102210927.rar` |
| Revisione nello ZIP interno | `A011B18V03A7682M7_A7682E_V102210927` |
| Byte | `21755128` |
| SHA-256 di riferimento | `b183344a01aef1511f685222c4dbbac39df858bc18656d4eda8658a9778bab7a` |

La corrispondenza del ramo A011, della variante M7 e del codice `A7682E_V102210927` con numero B da 10 a 17 indica solo una possibile destinazione. Chiedi conferma della compatibilità al produttore della scheda prima di procedere. Consulta anche l’[avvertenza del produttore su MADL 1.13](https://github.com/Xinyuan-LilyGO/LilyGo-Modem-Series/blob/main/docs/update_fw.md).

**Il RAR completo richiede la porta USB diretta del modem.** La [presa USB-C esterna](T-Deck-MAX.md#usb-c-porta-di-servizio-del-modem-e-madl) raggiunge l’ESP32-S3. Il programma non estrae né invia l’archivio. Evita di rinominare lo ZIP o i componenti interni per usarli come delta.

## Protocollo e riferimenti

La porta usa 115200 baud, 8N1, senza controllo di flusso. Il programma disattiva DTR e RTS prima dell’apertura. Le righe ASCII iniziano con `JACCE7` e terminano con LF. In lettura è ammesso CRLF. Durante il rilevamento il programma può ripetere `INFO`.

`BEGIN` specifica le revisioni, la dimensione e l’hash per gli upgrade. Per le altre operazioni sostituisci `BEGIN` con `DOWNGRADE SIMCOM-RIFERIMENTO` o `CROSSGRADE SIMCOM-RIFERIMENTO`. I blocchi `DATA` contengono l’offset decimale e al massimo 256 byte in esadecimale. `ACK` deve riportare l’offset successivo entro 10 secondi. Dopo `APPLY` il computer attende `CONFIRM`, eventuali `PROGRESS` e `DONE` con la destinazione esatta. Con il suffisso `LIVE` nella risposta a `INFO`, il programma attende anche `CLOSED` sullo stesso collegamento. Questo conferma la chiusura del servizio. La registrazione sulla rete va verificata a parte. Se il collegamento cade dopo `APPLY` il programma non ripete il trasferimento.

- [Schema del MAX](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/tree/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/hardware) per il passaggio da USB-C a UART e i punti TP3–TP6.
- [Nota A76XX FOTA, §§1.4, 1.5 e 3.3](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/blob/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/hardware/A76XX_series/A76XX%20Series_FOTA_Application%20Note_V1.02.pdf) e [manuale AT A76XX, §22.2.2](https://rbtronic.com.ua/simcom/LTE/A7672/A76XX%C2%A0Series_AT%C2%A0Command%C2%A0Manual_V2.04.pdf). Il supporto LFOTA dipende dal modello. Il firmware separa i blocchi UART di 256 byte con 60 ms e richiede la verifica del modem prima di `CRESET`.
- Per controllare il programma con risposte simulate, senza rete né dispositivo, esegui `py ./tests/test_baseband_tool.py` dalla radice del repository.
- In un ambiente POSIX puoi eseguire `python3 tests/baseband/test_sd.py /percorso/host/libmbedcrypto.a` con `IDF_PATH` configurato e la libreria Mbed TLS compilata per il computer. La prova prepara una scheda simulata e confronta l’hash Python con quello calcolato sul contenuto delle pagine dal codice del MAX.
