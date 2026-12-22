## jacceOS 0.5b-8 · LILYGO T-Deck MAX

[Italiano](https://github.com/shapeless-kNt/jacce/blob/main/README.md) · [English](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md) · [Español](https://github.com/shapeless-kNt/jacce/blob/main/README.es.md)

### Italiano

**Avvio dopo un reset.** Per prevenire blocchi all’avvio, il MAX disattiva le sorgenti di interrupt GPIO prima di registrare i gestori. Per la tastiera, smaltisce gli eventi in coda e verifica che la linea sia inattiva prima di collegare il gestore dell’interrupt. Il watchdog resta attivo. L’esito del riavvio dipende anche dalle condizioni del dispositivo.

**Modem e SMS.** Durante la scansione della SIM, il MAX controlla se ogni SMS è già salvato prima di calcolare lo spazio libero. La memoria interna lascia libero il bus del display. Il MAX alterna la ricezione di dati e il salvataggio degli SMS a brevi pause per lasciare tempo alle altre attività. La lettura del registro dei messaggi è limitata alla dimensione del file all’apertura. Dopo un intervento del watchdog delle attività, la diagnostica USB mostra gli indirizzi del codice in esecuzione senza includere i messaggi.

**Chat RRC.** Dopo un periodo di inattività, il MAX ora attende l’esito dell’ultima verifica del collegamento prima di ricreare la sessione. Se l’hub risponde in tempo, la sessione resta aperta. Se il collegamento è interrotto, il MAX tenta di riconnettersi. Durante un’interruzione la ricezione dei messaggi può fermarsi.

Su un MAX compatibile da 16 MiB con A7682E puoi passare direttamente dalla **0.5b-7** alla **0.5b-8**. Salva i dati della microSD, poi usa `scripts/update-app.py` della nuova versione. L’immagine completa sovrascrive le impostazioni NVS. [Istruzioni](https://github.com/shapeless-kNt/jacce/blob/main/README.md#scarica-jacceos)

### English

**Startup after a reset.** The MAX disables GPIO interrupt sources before registering their handlers. For the keyboard, it processes queued events and checks that the interrupt line is inactive before attaching the handler. The watchdog stays enabled. This change targets startup hangs. A successful restart still depends on hardware conditions.

**Modem and SMS.** During a SIM scan, the MAX checks for a saved copy of each SMS before calculating free space. Internal storage access leaves the display bus free. The MAX makes short pauses while receiving bursts of data and saving SMS messages so other tasks can run. Message log reads stop at the file size recorded on opening. After a task watchdog reset, USB diagnostics show code addresses without message content.

**RRC Chat.** After a period of inactivity, the MAX now waits for the final link check to finish before starting a new session. If the hub responds in time, the existing session stays open. If the link is lost, the MAX tries to reconnect. Message reception may pause during an outage.

On a compatible 16 MiB MAX with A7682E, you can update directly from **0.5b-7** to **0.5b-8**. Back up your microSD data, then run `scripts/update-app.py` from the new release. The full image overwrites NVS settings. [Instructions](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md#download-jacceos)

### Español

**Arranque tras un reinicio.** El MAX desactiva las fuentes de interrupción de los GPIO antes de registrar los controladores. En el caso del teclado, procesa los eventos pendientes y comprueba que la línea de interrupción esté inactiva antes de conectar el controlador. El watchdog sigue activo. El cambio busca evitar bloqueos durante el arranque. El resultado depende de las condiciones del dispositivo.

**Módem y SMS.** Durante la lectura de la SIM, el MAX comprueba si cada SMS ya está guardado antes de calcular el espacio libre. El acceso a la memoria interna deja libre el bus de la pantalla. El MAX hace pausas breves al recibir ráfagas de datos y guardar SMS para que puedan ejecutarse otras tareas. La lectura del registro de mensajes se limita al tamaño del archivo al abrirlo. Tras un reinicio por el watchdog de tareas, el diagnóstico USB muestra las direcciones del código en ejecución sin incluir los mensajes.

**Chat RRC.** Tras un periodo de inactividad, el MAX ahora espera a que termine la última comprobación del enlace antes de crear una nueva sesión. Si el hub responde a tiempo, la sesión sigue abierta. Si se pierde el enlace, el MAX intenta volver a conectarse. La recepción de mensajes puede interrumpirse mientras dure el corte.

En un MAX compatible de 16 MiB con A7682E, puedes pasar directamente de **0.5b-7** a **0.5b-8**. Haz una copia de los datos de la microSD y ejecuta `scripts/update-app.py` de la nueva versión. La imagen completa sobrescribe la configuración NVS. [Instrucciones](https://github.com/shapeless-kNt/jacce/blob/main/README.es.md#descargar-jacceos)
