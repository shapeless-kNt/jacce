# jacce 0.5a · Third-party notices

## Protocol and firmware

The [Reticulum License](LICENSE) and [original copyright notice](NOTICE) apply to the firmware and its derivatives. The protocol bindings and the core include work by [Ratspeak](https://github.com/ratspeak/ratspeak-handheld) and ports of [Reticulum](https://github.com/markqvist/Reticulum) and [LXMF](https://github.com/markqvist/LXMF) by Mark Qvist. The notices in [licenses/THIRD-PARTY.txt](licenses/THIRD-PARTY.txt) and the [dependency manifest](licenses/manifest.json) accompany that code. They cover additional configurations of the upstream software. jacceOS does not include rsLXST or RNode firmware. Voice notes use Codec2.

The [Xtensa archive](protocol/prebuilt/jacce-xtensa-esp32s3/small/libratspeak_protocol.a) uses the small profile. Its embedded diagnostic path prefix is mapped to `/jacce/jacce/`. The [source identifiers and archive digest](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt) identify the included component. Unicode casing data in `protocol/src/rrc_unicode.rs` is adapted from Rust core with checked indexing. Copyright The Rust Project Developers, MIT or Apache-2.0. See the Rust core entry in the bundled notices.

## Components and assets

| Component | Terms and source |
| --- | --- |
| ESP-IDF 5.5.6, ESP32-S3 Wi-Fi, PHY and Bluetooth | [Apache 2.0](licenses/ESP-IDF.txt) and component notices in the [SDK distribution](https://github.com/pioarduino/esp-idf/releases/tag/v5.5.6.261115) |
| Arduino-ESP32 3.3.13 | [LGPL 2.1](licenses/LGPL-2.1.txt), [source](https://github.com/espressif/arduino-esp32/tree/3.3.13) |
| LVGL 8.3.11 | [MIT](licenses/LVGL.txt) |
| Codec2, David Rowe and contributors | [LGPL 2.1](licenses/LGPL-2.1.txt), [source](https://github.com/drowe67/codec2/tree/310777b1c6f1af0bc7c72f5b32f80f6fd9136962). Codebook header template copyright 2017 Tomas Hardin. |
| minimp3 | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/), [source](https://github.com/lieff/minimp3/tree/1e6bba12c4e0a9dbe6f6df3f2b63948afd408a13), supplied without warranty |
| Adafruit TCA8418 and BusIO | [TCA8418](licenses/Adafruit-TCA8418.txt), [BusIO](licenses/Adafruit-BusIO.txt) |
| ArduinoJson 7.4.3 | [MIT](licenses/ArduinoJson.txt) |
| LittleFS | [Espressif component by Brian Pugh](licenses/esp-littlefs.txt), [filesystem](licenses/littlefs.txt) |
| ESP networking and BLE | [lwIP](licenses/lwIP.txt), [NimBLE](licenses/NimBLE.txt), [TinyCrypt](licenses/TinyCrypt.txt) |
| SSH and TLS | [libssh2 1.11.1](licenses/libssh2-COPYING.txt), [Mbed TLS](licenses/MbedTLS.txt) under the Apache 2.0 option |
| BHI260AP | [Bosch Sensortec SensorAPI](licenses/Bosch-SensorAPI.txt), [repository license](src/boards/tdeckpro/hal/bosch/LICENSE), [RAM image](https://github.com/boschsensortec/BHI2xy_SensorAPI/tree/177681d120ac42760c9f19505697ccd5c7103e87/firmware/bhi260ap) |
| SX1262 timing | [Semtech Clear BSD](licenses/Semtech.txt) |
| Bitmap fonts | [Font sources, transformations and terms](licenses/INK-FONTS.md) |

## Rebuilding and relinking

The [library source bundle](release/jacce-0.5a-library-sources.tar.xz) contains the Arduino core, ESP32-S3 variant, Arduino libraries and Codec2 sources for this target. It retains their copyright notices. The [build script](scripts/build-local-idf.py) applies Arduino component dependency and USB build settings in the output tree. It also gives the PPP connection timeout diagnostic a descriptive label in the local copy of the ESP-IDF network interface. The [dependency installer](scripts/setup-idf.py) records URLs and SHA-256 digests for complete upstream packages. The [Codec2 generator](scripts/fetch-codec2.sh) derives the codebooks.

You may modify the linked LGPL libraries for your own use and reverse engineer the combined work to debug those modifications under the LGPL. Keep all notices with redistributed copies. To relink, install the dependencies once, unpack the source bundle into the dependency directory, edit the library sources under `../jacce-deps/fw/`, then build into a fresh output directory. If you change codebook inputs, regenerate and review the corresponding checksums in the generator.

```bash
bash scripts/fetch-bhi260ap.sh
python3 scripts/setup-idf.py --deps ../jacce-deps
tar -xJf release/jacce-0.5a-library-sources.tar.xz -C ../jacce-deps/fw
```

After applying your changes, run the following command.

```bash
python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-relinked --jobs 4
```
