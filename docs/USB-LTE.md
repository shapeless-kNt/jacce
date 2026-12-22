# Condividere la connessione LTE via USB

Con **jacceOS 0.5b-11** il T-Deck MAX con A7682E può condividere la connessione dati della SIM con un computer tramite USB-C. La condivisione usa IPv4 e dura fino al riavvio. La disponibilità dipende dal piano dati e dai driver del computer.

**Collega solo un computer fidato e lascia la batteria inserita.** Il traffico del computer, inclusi gli aggiornamenti automatici, può generare costi sulla SIM. Prima di iniziare, termina chiamate, invii di SMS e operazioni di manutenzione del modem.

## Avviare e interrompere la condivisione

1. Apri **Impostazioni → Connessioni → Rete mobile**. Scegli **Modalità LTE → Voce, SMS e dati** e imposta **Dati mobili → Sempre attivo**. Puoi usare anche **Solo dati** se vuoi [sospendere l’accesso a chiamate e SMS](T-Deck-MAX.md#connessione-e-servizi).
2. Torna in **Connessioni** e apri **Reticulum → Reticulum su IP**. Se è collegato anche il Wi-Fi, scegli **Priorità uplink → LTE, poi Wi-Fi**. Attendi che **Connessione** indichi **via LTE**. Le tacche di segnale indicano solo la ricezione radio.
3. Collega un cavo USB-C dati. In **Connessioni → Rete mobile → Avanzate → Tethering USB** scegli **RNDIS** oppure **ECM** in base al driver di rete USB del computer e conferma con **Avvia**. Se il computer non rileva una scheda di rete, riavvia il MAX e prova l’altra modalità.
4. Sul computer lascia automatici indirizzo IPv4 e DNS. Il gateway è `192.168.244.1` con prefisso `/24`. Evita sovrapposizioni con reti locali e VPN.
5. Per terminare, riapri **Rete mobile → Avanzate → Tethering USB** e scegli **Riavvia**. Alla ripartenza torna disponibile la porta seriale USB. Ripristina la modalità dati e la priorità di rete precedenti.

La condivisione richiede una connessione LTE attiva e può aumentare i consumi. Dopo il riavvio scegli **Rete mobile → Dati mobili → Su richiesta** se usi Internet solo ogni tanto, oppure **Modalità LTE → Voce e SMS** se ti servono solo chiamate e SMS. Con il modem acceso la porta seriale resta in ascolto con tutti i [profili energetici](energy.md).

Il [controller USB OTG condivide il PHY con Serial/JTAG](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/usb_device.html). Durante il tethering la seriale può scomparire e al riavvio può cambiare nome. Per usare la [manutenzione della baseband](baseband-cli.md) termina prima la condivisione.

## Se la connessione non parte

- **Il modem risponde `CONNECT` ma PPP resta senza indirizzo.** Controlla l’[APN Internet](apn-directory.md). Se il piano lo consente, valuta [IPv4 per PPP](apn-directory.md#ipv4-per-ppp). Il cambio riavvia la radio e può interrompere IPv6 e VoLTE.
- **Il computer non riceve un indirizzo.** Controlla cavo, driver, modalità RNDIS o ECM e DHCP. Il servizio blocca l’avvio se un indirizzo IP o DNS di PPP appartiene già alla rete `192.168.244.0/24`.
- **La sessione termina.** La perdita della rete, un cambio di IP o DNS, lo scollegamento o un errore di inizializzazione possono interrompere la condivisione. Se la seriale resta indisponibile, riapri **Tethering USB** e scegli **Riavvia**. Controlla la connessione LTE prima di riattivare la condivisione.

## Percorso dei dati

Secondo lo [schema LILYGO, fogli 1, 2 e 5](https://github.com/Xinyuan-LilyGO/T-Deck-MAX/blob/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/hardware/T-Deck%20Pro%20Max%20V0.1%2025-09-11/T-Deck%20Pro%20Max%20V0.1%2025-09-11.pdf), la presa USB-C raggiunge l’ESP32-S3. [TinyUSB](https://github.com/hathach/tinyusb/tree/0.20.0/examples/device/net_lwip_webserver) espone al computer una scheda di rete. L’ESP32-S3 assegna gli indirizzi tramite DHCP, comunica il DNS IPv4 ottenuto da PPP e traduce gli indirizzi tramite NAPT. L’inoltro verso Wi-Fi e il traffico di ritorno senza traduzione sono bloccati.

Il modem comunica via UART a 115200 baud. CMUX separa PPP e comandi AT. La velocità della UART limita il trasferimento anche su un collegamento USB più veloce. Le interfacce USB native del modem restano separate. Per un prodotto commerciale servono identificatori USB VID/PID assegnati al prodotto.
