# jacceOS 0.5a · T-Deck Pro

[Italiano](https://github.com/shapeless-kNt/jacce/blob/0.5a/README.md) · [English](https://github.com/shapeless-kNt/jacce/blob/0.5a/README.en.md)

## Italiano

[Configura jacceOS via USB](https://shapeless-knt.github.io/jacce/#it) · [Aggiornamento](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-T-Deck-Pro-app.bin) · [Firmware completo](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-T-Deck-Pro-full.bin)

**Correzione per il display e-ink.** Abbiamo sostituito le immagini Update e Full della 0.5a per un problema di aggiornamento dello schermo. Entrambe contengono la stessa applicazione, versione interna `0.5a-e2`. Il driver autonomo del pannello GDEQ031T10 ripristina i due profili per il refresh completo rapido e per quello parziale. Il tag `0.5a`, i nomi dei file e i link restano invariati. Scarica di nuovo il firmware e `SHA256SUMS`.

Firmware sperimentale per LILYGO T-Deck Pro con ESP32-S3, flash da 16 MiB e modem A7682E. Messaggi e note vocali LXMF, stanze RRC, LoRa, Wi-Fi, LTE, telefonia, SMS, strumenti locali, lettura, audio, giochi e configurazione USB. Interfaccia in italiano, inglese e spagnolo.

Verifica il profilo hardware e l’hash del file. Salva prima la flash e la microSD. Scegli una sola immagine. Per Update servono la tabella delle partizioni di jacceOS e lo slot attivo `app0`. Se hai già installato la Full 0.5a e lo slot attivo è `app0`, **basta Update (sola applicazione) a `0x10000`**. La Full a `0x0` sovrascrive le impostazioni NVS. La migrazione dei dati non è automatica.

La revisione `0.5a-e2` resta da verificare sul T-Deck Pro, in particolare per schermo, audio, telefono, sospensione e USB. Chat BT sperimentale. Non affidarti a questo dispositivo come unico mezzo per le emergenze.

## English

[Configure jacceOS over USB](https://shapeless-knt.github.io/jacce/#en) · [Update](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-T-Deck-Pro-app.bin) · [Full firmware](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-T-Deck-Pro-full.bin)

**E-paper display fix.** We replaced the original 0.5a Update and Full images to address a screen refresh issue. Both contain the same application with the internal version `0.5a-e2`. The standalone GDEQ031T10 driver restores the fast full and partial refresh profiles. The `0.5a` tag, filenames and links are unchanged. Download the firmware and `SHA256SUMS` again.

Experimental firmware for the LILYGO T-Deck Pro with ESP32-S3, 16 MiB flash and A7682E modem. LXMF messaging and voice notes, RRC rooms, LoRa, Wi-Fi, LTE, phone calls, SMS, local tools, reading, audio, games and USB setup. The interface supports English, Italian and Spanish.

Check the board profile and file hash. Back up flash and microSD first. Choose one image. Update requires the jacceOS partition table and an active `app0` slot. If you installed the original 0.5a Full image and `app0` is active, **flash only the Update image (application) at `0x10000`**. Flashing the Full image at `0x0` overwrites NVS settings. There is no automatic data migration.

Hardware testing of `0.5a-e2` is still pending, particularly for the display, audio, phone, sleep and USB. BT Chat is experimental. Keep an independent means of calling for help.

## Files

[jacce-0.5a.zip](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a.zip)

| File | Contents |
| --- | --- |
| `jacce-0.5a-T-Deck-Pro-full.bin` | ESP32-S3 merged firmware |
| `jacce-0.5a-T-Deck-Pro-app.bin` | ESP32-S3 application |
| [jacce-0.5a-library-sources.tar.xz](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/jacce-0.5a-library-sources.tar.xz) | Arduino-ESP32 and Codec2 source for relinking |
| [SHA256SUMS](https://github.com/shapeless-kNt/jacce/releases/download/0.5a/SHA256SUMS) | SHA-256 hashes of the three files above |

[Reticulum License](https://github.com/shapeless-kNt/jacce/blob/0.5a/LICENSE) · [NOTICE](https://github.com/shapeless-kNt/jacce/blob/0.5a/NOTICE) · [Third-party notices and relinking](https://github.com/shapeless-kNt/jacce/blob/0.5a/THIRD_PARTY_NOTICES.md)
