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

## Lettura e aggiornamento dei feed

In **Media → RSS**, apri un preferito per leggere i titoli già disponibili. Con **Aggiorna** richiedi una nuova copia. Per scegliere la frequenza dei controlli, tocca la riga **RSS** sotto il preferito e scegli un intervallo da 1 a 1.440 minuti. Con **No** gli aggiornamenti sono manuali.

Le richieste programmate in background attendono che sia abilitato il Wi-Fi o il servizio dati mobili. Il profilo **Massimo risparmio** sospende gli aggiornamenti automatici. Puoi continuare ad aprire i feed salvati in memoria e ad aggiornarli manualmente con una connessione disponibile.

## Attività e consumo

Apri **Impostazioni → Energia → Autonomia** per osservare la corrente della batteria. Per capire quanto incide un’app, confronta due periodi con le stesse radio, la stessa copertura e lo stesso uso dello schermo. Nel secondo periodo chiudi l’attività dal gestore. La dimensione in KiB descrive la memoria occupata e da sola non indica il consumo di energia. Consulta la [guida ai profili energetici](energy.md#cpu-e-periferiche) per interpretare le misure.
