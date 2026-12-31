# Gestione attività e diagnosi della memoria

Tocca la barra di stato e scegli **Attività**. In inglese la voce è **Tasks**, in spagnolo **Tareas**. La lista degli impegni in **Utilità** rimane separata. Il simbolo della microSD resta nella barra. Il gestore è disponibile sul dispositivo sbloccato, fuori dalle chiamate e dalle schermate di emergenza.

- Il nome riporta all’app. Le righe in primo piano e in esecuzione precedono quelle che conservano solo dati in memoria. A parità di stato l’ordine segue l’occupazione decrescente.
- Il pulsante × richiede conferma. La chiusura può interrompere una connessione e perdere modifiche non salvate. Le operazioni protette mostrano **In uso**. Concludi una registrazione o una copia dalla sua app.
- Il pulsante centrale aggiorna la lettura. Usa le frecce per le altre pagine. I servizi interrompibili completano la chiusura in modo cooperativo. Può volerci qualche secondo prima che la memoria torni disponibile.
- Quando serve più memoria, il sistema può aprire il gestore alla prima occasione utile. Chiudi le attività superflue e riprova. Durante una conferma, il blocco o una chiamata hanno priorità le operazioni in corso.

## Come leggere i numeri

Ogni coppia indica memoria libera e dimensione del blocco libero più grande, in KiB. **RAM** è la memoria interna, **PSRAM** quella esterna generale, **UI** l’area grafica riservata nella PSRAM. L’area grafica è esclusa dal totale PSRAM indicato. Un blocco grande serve per le richieste contigue. La presenza di regioni distinte influenza il rapporto tra i numeri anche con poca frammentazione.

I valori per app sono stime basate su allocazioni grafiche attribuite alla pagina, navigazione, buffer e cache misurabili e stack noti dei lavori attivi. Non comprendono tutti gli oggetti C++, i servizi condivisi, i driver, i buffer di rete o il picco temporaneo di TLS. I valori non sono sommabili per ricostruire il consumo di sistema. Una riserva fissa smette di essere occupata dal lavoro e torna riutilizzabile per la stessa funzione, senza aumentare il totale generale. Le pagine grafiche liberano spazio nel pool UI.

La 0.5e separa le allocazioni grafiche a vita breve in un’area da 384 KiB. Se necessario, la grafica può usare altra PSRAM. RSS ha uno stack da 14 KiB dedicato e limita la cache XML a tre feed da 64 KiB ciascuno. La chiusura di RSS interrompe gli aggiornamenti fino alla riapertura, conservando abbonamenti e intervalli. La radio web riutilizza lo stack di ingresso e la coda audio. Il [servizio modem](baseband-cli.md) prepara il delta in pagine da 16 KiB.

## Verifica da seriale

Usa **Seriale** sul MAX con il computer autorizzato. Chiudi gli altri programmi sulla porta. Non usare il configuratore o la manutenzione del modem in contemporanea. Dalla radice del progetto con Python e pySerial 3.5 esegui

```powershell
py scripts/jacce-check.py --port COM7 --samples 5
py scripts/jacce-check.py --port COM7 --rss 10
```

Il primo comando legge l’uptime, le memorie in byte, gli errori di allocazione cumulativi, l’integrità dell’area grafica, gli indicatori di servizio e i gruppi di funzioni verificati. Il secondo esegue dieci volte una prova locale di ricezione e lettura su 65.536 byte generati in RAM. Ogni prova deve trovare 32 voci. Non apre URL, non legge abbonamenti e non verifica il comportamento del server remoto. La sonda può rispondere occupata durante altre attività.

Il telefono può restare bloccato. La sonda accetta solo `JACCE5 STATUS` e `JACCE5 RSS` e limita la frequenza. Non fornisce un terminale, identificativi personali o accesso ai file. L’autorizzazione alla porta può riprendere dopo un riavvio ordinario durante lo stesso collegamento. Il PC deve riaprire la porta dopo la nuova enumerazione. Senza alimentazione USB la sessione termina al rilevamento del distacco. Un computer spento può continuare a fornire alimentazione. Dopo la prima enumerazione, otto secondi senza attività USB fanno scadere la sessione anche in caso di sospensione prolungata. La prima enumerazione dispone di venti secondi. Archivio e tethering usano la stessa presa in modo esclusivo.

**Funzioni del modem** distingue i comandi riconosciuti da quelli non disponibili o non ancora verificati. Il riconoscimento del comando GSM non dimostra l’aggancio. La disponibilità del comando di registrazione non certifica la qualità delle due voci. La manutenzione richiede sempre autorizzazione locale e conferma fisica prima della scrittura.

## Collaudo su rete reale dopo un aggiornamento

L’installazione ordinaria non avvia prove sulla rete. Un installatore di collaudo può richiedere una singola prova sulla scheda in fase di aggiornamento. La richiesta è volatile, viene consumata una volta all’avvio e richiede una sessione seriale già autorizzata. I comandi della sonda diagnostica non possono avviarla. Non esiste un comando per immettere un indirizzo Internet o un comando AT dal telefono bloccato.

La prova accende il modem utilizzando le preferenze correnti di voce e dati. Rispetta il silenzio radio. Con la rete dati domestica disponibile legge via HTTPS due feed pubblici. Tenta la lettura di un terzo feed sulla rete 2G domestica quando è possibile verificare l’aggancio e aprire PPP. Se non ha avviato quel trasferimento, lo tenta dopo il rientro su LTE. I trasferimenti consumano traffico dati. Per il primo aggancio attende fino a 195 secondi. Ogni fonte ha una finestra indipendente. Ogni prova usa un indirizzo fisso e può riprovare una volta per un errore temporaneo di trasporto o una risposta incompleta. Il collaudo rifiuta i reindirizzamenti e verifica la fine della risposta, i titoli e le descrizioni. Non cambia gli abbonamenti RSS. La seriale riporta solo misure aggregate.

Il collaudo di selezione manuale richiede il modem qualificato, la modalità automatica iniziale, una SIM riconosciuta, l’operatore domestico e le bande iniziali previste. Se deve accendere il modem, rinvia la riapplicazione della scelta manuale GSM salvata. Conserva l’APN e le scelte salvate. Un profilo in corso di importazione ha la precedenza.

Il MAX sospende PPP e verifica che la linea sia libera. Registra localmente la necessità di ripristinare la selezione iniziale sulla stessa SIM. Prima della scansione verifica il distacco della rete e l’assenza di contesti dati attivi. Può selezionare solo una voce GSM disponibile per l’operatore domestico, identificato prima del distacco. Usa la tecnologia restituita dalla scansione senza riagganciare LTE tra i due comandi. Mantiene la preferenza radio e le bande iniziali. Non effettua chiamate e non invia SMS.

Se la lista completa non contiene una voce utilizzabile, il collaudo ammette fino a tre scansioni totali. Fra una scansione e la successiva ripristina la selezione iniziale e attende almeno 30 secondi. Dopo l’invio di una scelta manuale non effettua altre scansioni. In 2G controlla periodicamente la cella e la registrazione dati prima di autorizzare il trasferimento.

La prova distingue la modalità radio richiesta dalla tecnologia della cella, la registrazione voce da quella dati e la presenza di un indirizzo IP dall’esito di una lettura HTTPS. Non attribuisce al 2G una lettura completata dopo un cambio di tecnologia. Il collegamento USB mostra solo contatori, codici di esito e dati aggregati, senza pubblicare l’elenco delle reti o gli identificativi della SIM.

Al termine ripristina la selezione automatica e le bande iniziali. Verifica il risultato prima di eliminare la ricevuta. Se l’alimentazione viene interrotta, la verifica riprende alla successiva accensione del modem con la stessa SIM. La ricevuta resta esclusa dal backup trasferibile. Attendere la conferma del ripristino prima di cambiare SIM o installare una versione precedente. Un’installazione ordinaria non cambia le bande e non avvia questo collaudo.

Durante il collaudo la sonda registra anche la prima richiesta di memoria fallita, con dimensione in byte, requisiti, istante e fase di avvio. Le misure sulla memoria riservata al risparmio energetico indicano il blocco massimo disponibile prima della configurazione e il consumo netto osservato. Le letture delle linee RX e RI indicano lo stato logico campionato. Non misurano la tensione ai pin del modem. I contatori di scadenza distinguono le selezioni di rete dalle letture di stato, senza trasmettere il codice dell’operatore o l’identificativo della SIM.
