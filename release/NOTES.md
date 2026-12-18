# jacceOS 0.5a · T-Deck Pro

[Italiano](https://github.com/shapeless-kNt/jacce/blob/0.5a/README.md) · [English](https://github.com/shapeless-kNt/jacce/blob/0.5a/README.en.md)

## Italiano

[Configura jacceOS via USB](https://shapeless-knt.github.io/jacce/#it) · [Aggiornamento](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-T-Deck-Pro-app.bin) · [Firmware completo](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-T-Deck-Pro-full.bin)

Firmware sperimentale per LILYGO T-Deck Pro con ESP32-S3, flash da 16 MiB e modem A7682E. Messaggi e note vocali LXMF, stanze RRC, LoRa, Wi-Fi, LTE, telefonia, SMS, strumenti locali, lettura, audio, giochi e configurazione USB. Interfaccia in italiano, inglese e spagnolo.

Verifica il profilo hardware e il file SHA256SUMS. Salva prima la flash e la microSD. Scegli una sola immagine. Il file completo a `0x0` sovrascrive le impostazioni NVS. L’applicazione a `0x10000` richiede la tabella delle partizioni di jacceOS e lo slot attivo `app0`. La migrazione dei dati non è automatica.

Prove effettuate su computer e simulatore. Verifica fisica ancora necessaria per schermo, audio, telefono, sospensione e USB. Chat BT sperimentale. Non affidarti a questo dispositivo come unico mezzo per le emergenze.

## English

[Configure jacceOS over USB](https://shapeless-knt.github.io/jacce/#en) · [Update](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-T-Deck-Pro-app.bin) · [Full firmware](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-T-Deck-Pro-full.bin)

Experimental firmware for the LILYGO T-Deck Pro with ESP32-S3, 16 MiB flash and A7682E modem. LXMF messaging and voice notes, RRC rooms, LoRa, Wi-Fi, LTE, phone calls, SMS, local tools, reading, audio, games and USB setup. The interface supports English, Italian and Spanish.

Check the board profile and SHA256SUMS. Back up flash and microSD first. Choose one image. The full image at `0x0` overwrites NVS settings. The application at `0x10000` requires the jacceOS partition table and `app0` as the active slot. There is no automatic data migration.

Tested on a computer and in the simulator. The display, audio, phone, sleep and USB still need physical testing. BT Chat is experimental. Keep an independent means of calling for help.

## Files

[jacce-0.5a.zip](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a.zip)

| File | Contents |
| --- | --- |
| `jacce-0.5a-T-Deck-Pro-full.bin` | ESP32-S3 merged firmware |
| `jacce-0.5a-T-Deck-Pro-app.bin` | ESP32-S3 application |
| [jacce-0.5a-library-sources.tar.xz](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-library-sources.tar.xz) | Arduino-ESP32 and Codec2 source for relinking |
| [SHA256SUMS](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/SHA256SUMS) | SHA-256 hashes of the three files above |

[Reticulum License](https://github.com/shapeless-kNt/jacce/blob/0.5a/LICENSE) · [NOTICE](https://github.com/shapeless-kNt/jacce/blob/0.5a/NOTICE) · [Third-party notices and relinking](https://github.com/shapeless-kNt/jacce/blob/0.5a/THIRD_PARTY_NOTICES.md)
