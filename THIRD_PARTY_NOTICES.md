# jacce 0.5e · Third-party notices

## BitchR and BitchX

The monochrome banners adapt BitchX 1.2.1, doc/misc/bitchx.asc (Xavier, panasync) and all 25 BitchR redraws by kNt (shapeless), including 21-bitchx-BitchR.asc. See the [artwork notice and license](licenses/BitchX.txt). The embedded clients are independent implementations. The command references were BitchR by NeURo and [BitchX 1.2.1](https://sourceforge.net/projects/bitchx/files/ircii-pana/bitchx-1.2.1/).

## USB networking and storage

The device stack includes a subset of [TinyUSB 0.20.0](https://github.com/hathach/tinyusb/tree/0.20.0), copyright hathach and contributors. See the [MIT license](src/usbnet/tinyusb/LICENSE) and individual source notices. The source subset is included under `src/usbnet/tinyusb`. Local changes cover the disk endpoint FIFO allocation, command validation, aborts and error reporting. The SHA-256 of the [upstream archive](https://codeload.github.com/hathach/tinyusb/tar.gz/refs/tags/0.20.0) is `fa33ec5a29d75e5a033ad5cdf4a91ad0bb19005f6daed0d93fd293e9f3d052b4`.

## Protocol and firmware

The [Reticulum License](LICENSE) and [original copyright notice](NOTICE) apply to the firmware and its derivatives. The protocol bindings and the core include work by [Ratspeak](https://github.com/ratspeak/ratspeak-handheld) and ports of [Reticulum](https://github.com/markqvist/Reticulum) and [LXMF](https://github.com/markqvist/LXMF) by Mark Qvist. The notices in [licenses/THIRD-PARTY.txt](licenses/THIRD-PARTY.txt) and the [dependency manifest](licenses/manifest.json) accompany that code. They cover additional configurations of the upstream software. jacceOS does not include rsLXST or RNode firmware. Voice notes use Codec2.

The [Xtensa archive](protocol/prebuilt/jacce-xtensa-esp32s3/small/libratspeak_protocol.a) uses the small profile. Its embedded diagnostic path prefix is mapped to `/jacce/jacce/`. The [source identifiers and archive digest](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt) identify the included component. The [routing patch](protocol/patches/rns-interface-routing.patch) adds interface gravity, selection of nearer validated routes at equal gravity, targeted discovery and a temporary IP route for RRC. The [preparation script](scripts/prepare-rns.sh) checks the patched dependency against its pinned commit. Unicode casing data in `protocol/src/rrc_unicode.rs` is adapted from Rust core with checked indexing. Copyright The Rust Project Developers, MIT or Apache-2.0. See the Rust core entry in the bundled notices.

## Internet APN directory

The [APN directory](docs/apn-directory.md) includes adapted data under Apache 2.0 and public-domain data. Distribute the [source credits, attribution and license](licenses/ApnDirectory.txt) with the firmware.

## Components and assets

| Component | Terms and source |
| --- | --- |
| ESP-IDF 5.5.7, ESP32-S3 Wi-Fi, PHY and Bluetooth | [Apache 2.0](licenses/ESP-IDF.txt) and component notices in the [SDK distribution](https://github.com/espressif/esp-idf/releases/tag/v5.5.7) |
| Arduino-ESP32 4.0.0 | [LGPL 2.1](licenses/LGPL-2.1.txt), [source](https://github.com/espressif/arduino-esp32/tree/4.0.0) |
| LVGL 8.3.11 | [MIT](licenses/LVGL.txt) |
| Codec2, David Rowe and contributors | [LGPL 2.1](licenses/LGPL-2.1.txt), [source](https://github.com/drowe67/codec2/tree/310777b1c6f1af0bc7c72f5b32f80f6fd9136962). Codebook header template copyright 2017 Tomas Hardin. |
| minimp3 | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/), [source](https://github.com/lieff/minimp3/tree/1e6bba12c4e0a9dbe6f6df3f2b63948afd408a13), supplied without warranty |
| Adafruit TCA8418 and BusIO | [TCA8418](licenses/Adafruit-TCA8418.txt), [BusIO](licenses/Adafruit-BusIO.txt) |
| ArduinoJson 7.4.3 | [MIT](licenses/ArduinoJson.txt) |
| LittleFS | [Espressif component by Brian Pugh](licenses/esp-littlefs.txt), [filesystem](licenses/littlefs.txt) |
| ESP networking and BLE | [lwIP](licenses/lwIP.txt), [NimBLE](licenses/NimBLE.txt), [TinyCrypt](licenses/TinyCrypt.txt) |
| SSH and TLS | [libssh2 1.11.1](licenses/libssh2-COPYING.txt), [Mbed TLS](licenses/MbedTLS.txt) under the Apache 2.0 option |
| BHI260AP | [Bosch Sensortec SensorAPI](licenses/Bosch-SensorAPI.txt), [repository license](src/boards/tdeckmax/hal/bosch/LICENSE), [RAM image](https://github.com/boschsensortec/BHI2xy_SensorAPI/tree/177681d120ac42760c9f19505697ccd5c7103e87/firmware/bhi260ap) |
| SX1262 timing | [Semtech Clear BSD](licenses/Semtech.txt) |
| Bitmap fonts | [Font sources, transformations and terms](licenses/INK-FONTS.md) |

## Rebuilding and relinking

The [library source bundle](release/jacce-0.5e-library-sources.tar.xz) contains the Arduino core, ESP32-S3 variant, Arduino libraries and Codec2 sources for this target. It retains their copyright notices. The [build script](scripts/build-local-idf.py) applies Arduino component dependency and USB build settings in the output tree. It also gives the PPP connection timeout diagnostic a descriptive label in the local copy of the ESP-IDF network interface. For exclusive USB storage it includes [DiskPort.inc](src/usbnet/DiskPort.inc) in the build copy of the LittleFS port. The native file operations use the existing mount and its lock. Run `python3 tests/usbnet/run.py --deps ../jacce-deps` to test interrupted writes against the pinned filesystem. The [dependency installer](scripts/setup-idf.py) records URLs and SHA-256 digests for complete upstream packages. The [Codec2 generator](scripts/fetch-codec2.sh) derives the codebooks.

You may modify the linked LGPL libraries for your own use and reverse engineer the combined work to debug those modifications under the LGPL. Keep all notices with redistributed copies. To relink, install the dependencies once, unpack the source bundle into the dependency directory, edit the library sources under `../jacce-deps/fw/`, then build into a fresh output directory. If you change codebook inputs, regenerate and review the corresponding checksums in the generator.

```bash
bash scripts/fetch-bhi260ap.sh
python3 scripts/setup-idf.py --deps ../jacce-deps
tar -xJf release/jacce-0.5e-library-sources.tar.xz -C ../jacce-deps/fw
```

After applying your changes, run the following command.

```bash
python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-relinked --jobs 4
```

## USB web installer

The installer serves unmodified distributions of [esptool-js 0.7.1](https://github.com/espressif/esptool-js/tree/v0.7.1) (Apache-2.0) and [js-md5 0.8.3](https://github.com/emn178/js-md5) (MIT). The loader bundle includes [esp-flasher-stub 1.2.2](https://github.com/espressif/esp-flasher-stub/releases/tag/v1.2.2) (Apache-2.0 or MIT), pako 2.1.0 (MIT and Zlib) and atob-lite 2.0.0 (MIT). The [notices and licenses](web/vendor/NOTICES.txt) accompany the page. The staging script verifies both JavaScript distributions against their pinned hashes.

## OpenCORE AMR-NB

The T-Deck MAX player uses the narrowband decoder from OpenCORE AMR 0.1.6 (PacketVideo). The [decoder sources](src/audio/opencore-amrnb-0.1.6.tar.gz) are included with the project under the [Apache License 2.0](licenses/OpenCORE-AMR.txt). The [build recipe](src/audio/amr.cmake) records the source archive digest. The modem handles call encoding.

## Bothy

This project is a fork of [Bothy](https://github.com/Metro-Olografix/bothy). It includes work by Michelangelo and the Bothy contributors through [8f0b7f8](https://github.com/Metro-Olografix/bothy/commit/8f0b7f8473ed5b45fb7f0d4a95e1c3b3599099bb), adapted for jacceOS under the [Reticulum License](LICENSE). See [NOTICE](NOTICE) for the original credits.
