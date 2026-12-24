# Note vocali sul T-Deck MAX · jacceOS 0.5c-2

## Microfoni e telefonate

U25 usa il codec ES8311 per le note AU descritte qui sotto. U22 usa il modem A7682E per brevi note WAV. Prima del trasferimento sul volume scelto, il WAV resta temporaneamente in chiaro sul modem. Un riavvio può lasciarne una copia.

Per le chiamate usa [Telefono](../docs/guide.it.md#registrazione-chiamate). Il firmware richiede la modalità 3 del modem per le due direzioni audio della telefonata.

Su INT il campo lunghezza AU è 0xffffffff, il lettore usa la dimensione del file. Il registratore controlla la chiusura prima di rinominare il file temporaneo. Il lettore regola il livello delle note in blocchi da 100 ms con guadagno massimo 16×, prima del volume generale. Il file originale resta invariato.

## Scelta

Le registrazioni locali usano un contenitore Sun AU e la compressione G.711 µ-law mono a 8 kHz. Un minuto richiede 480.024 byte, intestazione compresa. Con 10 MiB disponibili per i dati audio si passa da circa 10 min 55 s a 21 min 50 s. Il tempo mostrato sul dispositivo considera anche le riserve del filesystem. Il formato mantiene la banda telefonica e perde parte della precisione dei campioni. Non è indicato per l'alta fedeltà.

Il vantaggio specifico del MAX è un compressore nella periferica I²S. Il [manuale tecnico ESP32-S3, §28.10.2.5](https://documentation.espressif.com/esp32-s3_technical_reference_manual_en.pdf#page=1057) documenta la codifica in ricezione prima del DMA. La configurazione usa RX_PCM_BYPASS a 0 e RX_PCM_CONF a 3. Questi sono valori di registro. Nella toolchain ESP-IDF 5.5.7 del progetto la costante pubblica I2S_PCM_U_COMPRESS vale 4, valore che non entra nel campo a due bit. Il driver imposta esplicitamente il selettore hardware prima di abilitare il canale. Nel percorso PCM per gli altri servizi ripristina il bypass.

La [documentazione LILYGO](https://wiki.lilygo.cc/products/t-deck-series/t-deck-max/) identifica ESP32-S3, ES8311 e modem A7682E. Il [datasheet ES8311, registri 09 e 0A](https://download.kamami.pl/p1199750-ES8311.DS.pdf#page=17) descrive i formati seriali. L'ES8311 digitalizza la voce. L'S3 esegue il companding. La [tabella dei clock del driver Espressif](https://github.com/espressif/esp-bsp/blob/master/components/es8311/es8311.c) riporta i coefficienti per 8 kHz con MCLK 2,048 MHz e 16 kHz con MCLK 4,096 MHz. In entrambi i casi il rapporto è 256. La [RFC 3551, §4.5.14](https://www.rfc-editor.org/rfc/rfc3551.html#section-4.5.14) descrive PCMU a 8 bit. Il formato AU permette di mantenere il flusso a byte singolo e l'accesso diretto. [Riferimento Oracle per AU e µ-law](https://docs.oracle.com/cd/E86824_01/html/E54763/audiorecord-1.html).

## Formati considerati

Le dimensioni sono calcolate sul flusso, senza metadati, blocchi o indici. I valori sono decimali.

| Codifica | Dati al minuto | Osservazioni per il MAX |
| --- | ---: | --- |
| PCM mono 16 bit a 8 kHz | 960 kB | Precedenti registrazioni WAV |
| G.711 µ-law o A-law | 480 kB | Compressione hardware I²S, posizione ricavabile direttamente dal tempo |
| ADPCM 4 bit a 8 kHz | circa 240 kB | Software, servono punti di riavvio del predittore per i salti |
| AMR-NB 12,2 kbit/s | 91,5 kB | Codificatore software disponibile per S3, o possibile percorso separato nel modem |
| Opus a 12 kbit/s | circa 90 kB | Esempio a bitrate obiettivo, richiede codec software e contenitore adatto alla ricerca |
| Codec2 700C del progetto | 6 kB | Nel progetto 4 byte ogni 40 ms. Ottimizzato per la voce a bassissimo bitrate dei messaggi LXMF, con resa più sintetica |

I [benchmark Espressif su ESP32-S3R8](https://components.espressif.com/components/espressif/esp_audio_codec) misurano il carico dei codificatori software. Per G.711 µ-law e AMR-NB a 8 kHz mono riportano rispettivamente 0,33% e 17,81%. ADPCM e Opus sono misurati a 48 kHz stereo. Non è corretto trasferire quei numeri alla registrazione mono del MAX. Questi sono dati del produttore, non misure di jacceOS. [Opus](https://www.opus-codec.org/) offre bitrate variabili. Il profilo Codec2 è verificabile in [Codec2Voice.cpp](../src/audio/Codec2Voice.cpp) e [Codec2Voice.h](../src/audio/Codec2Voice.h).

Il [manuale SIMCom A76XX, AT+CREC, pp. 412–413](https://df.mchobby.be/HAT-GSM-4G-A7682E/A76XX_Series_AT_Command_Manual_V1_04.pdf#page=412) contempla file AMR o WAV locali al modem. Il manuale di famiglia da solo non conferma supporto sul firmware specifico, collegamento del microfono e trasferimento continuo verso entrambi i volumi del MAX. Per U22 occorrono il modem acceso e spazio libero nella sua memoria.

## Comportamento e limiti

- Registra interrompe il lettore e la radio, comprese le riconnessioni. La registrazione prosegue uscendo dall'app. La riproduzione interrotta non riparte automaticamente.
- Il percorso di cattura evita di alternare letture e scritture bloccanti sullo stesso codec. La coda in PSRAM contiene 512 blocchi da 20 ms, cioè 10,24 secondi. Attese più lunghe o un blocco del DMA possono ancora interrompere l'acquisizione. Non c'è una traccia hardware del guasto originario che permetta di attribuirlo a una causa unica.
- G.711u HW indica che il primo blocco rispetta la disposizione attesa dei byte del DMA. Se i byte alti sono inattesi o il blocco risulta tutto zero, il driver riapre il canale e codifica via software. In questo caso appare G.711u SW. Il controllo della disposizione non garantisce da solo la correttezza acustica.
- Il lettore gestisce i nuovi AU e i WAV PCM a 16 bit esistenti. I salti rispettano inizio e fine. Per cancellare occorrono Elimina, la casella di conferma e OK. Annulla lascia il file al suo posto.
- La registrazione automatica continua sulla microSD in una parte separata se si esaurisce lo spazio interno. Non converte né elimina i vecchi file. Le note LXMF mantengono il proprio codec.

## Verifica su scheda

1. Senza microSD, avvia la radio e registra su INT. Controlla che la radio si fermi, che il contatore avanzi e che Stop risponda con un tocco. Annota HW o SW.
2. Registra almeno 80 secondi parlando in momenti diversi. Esci da Note e rientra prima di fermare la registrazione. A 80 secondi il file atteso è circa 640 kB.
3. Controlla che il parlato sia intelligibile, a velocità normale e senza vuoti. Prova pausa, ripresa, salti di 10 e 60 secondi e Stop. Ripeti su microSD e con un vecchio WAV.
4. Su una nota di prova verifica Annulla, OK disabilitato senza spunta e la rimozione del solo file selezionato dopo la conferma.
