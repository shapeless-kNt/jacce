# Condividere la connessione LTE via USB

Con **jacceOS 0.5e** il T-Deck MAX con A7682E può condividere la connessione dati della SIM con un computer tramite USB-C. La condivisione usa IPv4 e dura fino al riavvio. La disponibilità dipende dal piano dati e dai driver del computer.

**Collega solo un computer fidato e lascia la batteria inserita.** Il traffico del computer, inclusi gli aggiornamenti automatici, può generare costi sulla SIM. Prima di iniziare, termina chiamate, invii di SMS e operazioni di manutenzione del modem.

Se stai usando **Archivio**, attendi la fine delle scritture ed espelli in sicurezza tutte le unità del MAX dal computer. Dopo aver confermato l’espulsione dell’ultima unità, il MAX si riavvia in **Solo ricarica** senza riproporre la scelta USB. Puoi lasciare il cavo collegato. Se il computer non invia il comando al dispositivo e il MAX resta in **Archivio**, scollega il cavo solo dopo la conferma di rimozione sicura di tutte le unità. [Trasferire file via USB](guide.it.md#trasferire-file-via-usb).

## Avviare e interrompere la condivisione

1. Apri **Impostazioni → Connessioni → Cellulare**. Scegli **Servizi cellulari → Voce, SMS e dati** e imposta **Dati cellulare → Connessione → Sempre attivo**. Puoi usare anche **Solo dati** se vuoi [sospendere l’accesso a chiamate e SMS](T-Deck-MAX.md#connessione-e-servizi).
2. Torna in **Connessioni** e apri **Priorità Internet**. Se è collegato anche il Wi-Fi, scegli **Cellulare, poi Wi-Fi**. Attendi che **Connessione Internet attuale** indichi **Cellulare**. Le tacche del segnale indicano solo la ricezione radio.
3. Se il cavo dati USB-C è già collegato dopo l’espulsione, puoi proseguire. Altrimenti collegalo e scegli **Solo ricarica**. Sblocca il MAX per attivare la condivisione separatamente. In **Connessioni → USB → Tethering USB** scegli **RNDIS** oppure **ECM** in base al driver di rete USB del computer e conferma con **Avvia**. Se il computer non rileva una scheda di rete, riavvia il MAX e prova l’altra modalità.
4. Sul computer lascia automatici indirizzo IPv4 e DNS. Il gateway è `192.168.244.1` con prefisso `/24`. Evita sovrapposizioni con reti locali e VPN.
5. Per terminare, riapri **Connessioni → USB → Tethering USB** e scegli **Riavvia**. Al riavvio il MAX propone di nuovo la [scelta USB](guide.it.md#scegliere-la-modalità-usb). Se vuoi usare la porta seriale USB, sblocca il MAX e scegli **Seriale**. Ripristina la modalità dati e la priorità di rete precedenti.

La condivisione richiede una connessione LTE attiva e può aumentare i consumi. Dopo il riavvio scegli **Cellulare → Dati cellulare → Connessione → Su richiesta** se usi Internet solo ogni tanto, oppure **Servizi cellulari → Voce e SMS** se ti servono solo chiamate e SMS. La scelta dei servizi cellulari rimane indipendente dal [profilo energetico](energy.md).

Il [controller USB OTG condivide il PHY con Serial/JTAG](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/usb_device.html). Durante il tethering il computer usa la presa USB per la rete. La porta seriale e i [comandi per l’orologio](T-Deck-MAX.md#sincronizzare-lorologio-dal-computer) restano indisponibili. Dopo il riavvio la porta seriale USB può cambiare nome. Per usare la [manutenzione della baseband](baseband-cli.md) termina prima la condivisione.

## Se la connessione non parte

- **Il modem risponde `CONNECT` ma PPP resta senza indirizzo.** Controlla l’[APN Internet](apn-directory.md). Se il piano lo consente, valuta [IPv4 per PPP](apn-directory.md#ipv4-per-ppp). Il cambio riavvia la radio e può interrompere IPv6 e VoLTE.
- **Il computer non riceve un indirizzo.** Controlla cavo, driver, modalità RNDIS o ECM e DHCP. Il servizio blocca l’avvio se un indirizzo IP o DNS di PPP appartiene già alla rete `192.168.244.0/24`.
- **La sessione termina.** La perdita della rete, un cambio di IP o DNS, lo scollegamento o un errore di inizializzazione possono interrompere la condivisione. Per tornare alle altre modalità USB, riapri **Tethering USB** e scegli **Riavvia**. Controlla la connessione LTE prima di riattivare la condivisione.

## Connessioni e DNS

Il MAX conserva separatamente i server DNS del Wi-Fi e del collegamento cellulare PPP. Scarta i due indirizzi del collegamento in apertura prima di configurare la nuova sessione. Quando cambia la rete preferita, applica i DNS dell’interfaccia attiva e li riallinea anche se il rinnovo DHCP modifica gli indirizzi senza cambiare la rete.

Se perdi la risoluzione dei nomi, controlla **Impostazioni → Connessioni → Priorità Internet** e verifica l’indirizzo IP della rete attiva. In **Cellulare → Dati cellulare** controlla **Link dati**. Se disattivi i dati mentre il modem negozia la connessione, aspetta la conclusione della richiesta prima di riattivarli. Per condividere una nuova sessione con il computer segui ancora la procedura di avvio USB.

## Percorso dei dati

Secondo lo [schema elettrico, fogli 1, 2 e 5](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/blob/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/hardware/T-Deck%20Pro%20Max%20V0.1%2025-09-11/T-Deck%20Pro%20Max%20V0.1%2025-09-11.pdf), la presa USB-C raggiunge l’ESP32-S3. [TinyUSB](https://github.com/hathach/tinyusb/tree/0.20.0/examples/device/net_lwip_webserver) espone al computer una scheda di rete. L’ESP32-S3 assegna gli indirizzi tramite DHCP, comunica il DNS IPv4 ottenuto da PPP e traduce gli indirizzi tramite NAPT. L’inoltro verso Wi-Fi e il traffico di ritorno senza traduzione sono bloccati.

Il modem comunica via UART a 115200 baud. CMUX separa PPP e comandi AT. La velocità della UART limita il trasferimento anche su un collegamento USB più veloce. Le interfacce USB native del modem restano separate. Per un prodotto commerciale servono identificatori USB VID/PID assegnati al prodotto.
