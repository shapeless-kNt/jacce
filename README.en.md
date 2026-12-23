[Italiano](README.md) · [**English**](README.en.md) · [Español](README.es.md) &nbsp; · &nbsp; [Install](#update-over-usb) · [Configure](#usb-setup) · [Transfer files](#transfer-files-over-usb) · [Guide](docs/guide.en.md)

![jacceOS 0.5b-15 for T-Deck MAX · shapeless-kNt/jacce](docs/jacceos.svg)

# jacceOS for T-Deck MAX

With **jacceOS** you can exchange messages and voice notes over LXMF, join RRC rooms on Reticulum and use calls, SMS and LTE data. Type on the physical keyboard or the e-paper touchscreen.

[![Install and configure jacce via USB](web/configure-en.svg)](https://shapeless-knt.github.io/jacce/#en)

[What’s new in 0.5b-15](release/NOTES.md#english) · [Download firmware](#download-jacceos) · [Build from source](#build)

## Update over USB

Use this firmware only on a **LILYGO T-Deck MAX with a SIMCom A7682E modem**, ESP32-S3, 16 MiB of flash and 8 MiB of PSRAM. Check the [board model](src/boards/tdeckmax/config/BoardConfig.h). USB identifies only the chip.

> [!WARNING]
> Choose **App update** on a compatible MAX to keep files, keys and settings. **Full installation** erases all 16 MiB of flash. Losing the original keys can make encrypted archives on the microSD unreadable.

1. Back up the microSD separately, keep the battery attached and close serial monitors. Connect a single MAX with a data cable. If the USB prompt appears, unlock the MAX and choose **Serial**.
2. Open the [USB page](https://shapeless-knt.github.io/jacce/#en) on a trusted computer in a browser with Web Serial support. Click **Install or update**, select the operation, confirm the model and click **Connect and check**. The MAX restarts and phone service pauses.
3. Click **Save and verify backup**. Keep the backup private because it can contain keys and passwords.
4. Check your selection before writing. A full installation requires two confirmations, including typing `MAX`. Keep the cable connected through final verification. If the check fails, stop and read the error.

[Step-by-step installation](docs/guide.en.md#install-or-update-from-your-browser) · [Command-line update](#download-jacceos)

## USB setup

To change settings only, open **Configure** on the [USB page](https://shapeless-knt.github.io/jacce/#en). Fill in the fields you want to change. The browser does not read your saved settings.

1. Unlock the MAX, choose **Serial** and click **Connect T-Deck MAX** in the browser.
2. On the MAX, go to **Settings → Device & controls → USB Configuration → Start → Yes**.
3. Click **Send settings** in the browser. Review the changes on the MAX and tap **Apply** within two minutes of starting the session.

### Choose a USB mode

The MAX defaults to **Charge only** after 10 seconds. If the device is locked, **Serial** and **Storage** require you to unlock it even after the timer expires. Locking the MAX closes the serial port.

Go to **USB Configuration → Choose USB mode** to switch modes with the cable connected. In the same menu you can adjust the timer and require a passcode for file access. The passcode does not encrypt files. If you confirm Serial or Storage as the default, a computer may get automatic access to an unlocked MAX.

[USB settings and passwords](docs/guide.en.md#choose-a-usb-mode) · [Browser setup](docs/guide.en.md#configure-your-max-in-the-browser)

## Transfer files over USB

**Storage restarts the MAX and pauses phone service and apps. You may miss calls.**

1. If using a microSD, insert it before connecting the cable. Unlock the MAX and choose **Storage**.
2. Open **jacce Internal** for personal files. It can be empty because settings, keys and private databases stay separate. **jacce microSD** exposes the entire card if detected. Cancel any prompts to format a drive.
3. Wait for writes to complete and **safely eject all MAX drives** on the computer. When the MAX receives and confirms the last ejection, it restarts in **Charge only** without reopening the USB prompt. You can leave the cable connected.

If the MAX stays in Storage, unplug only after the computer confirms safe removal of every drive. [Storage details](docs/guide.en.md#transfer-files-over-usb)

## Illustrated guide

[Browse all 13 chapters](docs/guide.en.md) or jump straight to a task.

| Task | Where to start |
| --- | --- |
| [First steps](docs/guide.en.md#1-first-unlock-home-and-keyboards) | Create a passcode. There is no factory PIN. |
| [Calls and SMS](docs/guide.en.md#lte-in-quick-controls) | Tap the status bar and choose **LTE voice** or **LTE v+d**. |
| [Direct messages](docs/guide.en.md#3-private-messages-and-the-lxmf-node) | Open **Messaging → LoRa → LXMF Direct**. |
| [RRC rooms](docs/guide.en.md#connecting-to-rrc-chat) | Open **Messaging → LoRa → RRC Chat**, select a hub and join a room. |
| [Battery life](docs/guide.en.md#power-profiles) | Select **Settings → Energy management → Power profile → Maximum savings**. |

Keep a working phone available for [emergencies](docs/guide.en.md#13-locking-privacy-and-emergencies). Service depends on coverage, SIM and carrier. Never place a test call to 112.

### Gravity and Reticulum routes

By default, the MAX looks for the saved hub over Wi-Fi, then LTE, then LoRa, using the radios you enable. Go to **Settings → Connections → Reticulum → Advanced → Gravity** to [adjust route preferences](docs/guide.en.md#gravity-and-reticulum-routes). Use **Uplink priority** to choose the IP connection.

## Download jacceOS

[0.5b-15 release](https://github.com/shapeless-kNt/jacce/releases/tag/0.5b-15) · [All releases](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [LGPL sources](release/jacce-0.5b-15-library-sources.tar.xz)

| Image | Address | Use |
| --- | --- | --- |
| [Application](release/jacce-0.5b-15-T-Deck-MAX-app.bin) | `0x10000` | Update with a compatible bootloader, [matching partitions](partitions/jacce-16mb.csv) and a stable, active `app0` slot. |
| [Full firmware](release/jacce-0.5b-15-T-Deck-MAX-full.bin) | `0x0` | First installation. Overwrites NVS settings and the application. |

<details>
<summary>Update only the app from the command line</summary>

Extract the [complete project archive](https://github.com/shapeless-kNt/jacce/releases/download/0.5b-15/jacce-0.5b-15.zip). Use the script and application image from the same package.

Save your microSD data, close the serial monitor and connect one MAX with a data cable. If the USB prompt appears, unlock the MAX and choose **Serial**. In PowerShell, from the project directory, replace `COM5` with your own port.

```powershell
py -m pip install esptool==5.7.0
py .\scripts\update-app.py --port COM5 --write
```

The [updater](scripts/update-app.py) checks the chip, partitions, version and active slot. It saves a private copy under `%USERPROFILE%\jacce-backups` and writes only the application. Omit `--write` to check and back up the device. For a first installation, back up the flash before using the full image. [Modem maintenance](docs/baseband-cli.md) is separate.

</details>

## Build

Technical notes in Italian · [Hardware](docs/T-Deck-MAX.md) · [Power use](docs/energy.md) · [APN](docs/apn-directory.md) · [USB tethering](docs/USB-LTE.md) · [Modem maintenance](docs/baseband-cli.md)

<details>
<summary>Build the firmware, prepare the website and run tests</summary>

On Linux x86-64, including under WSL, install Python 3.12 with `venv` and `pip`, a C/C++ toolchain, Git, Bash, curl and coreutils. Keep work directories outside the repository. The first command retrieves the Bosch firmware. The second verifies downloads, sets up the toolchain and builds for ESP32-S3.

To use the build date of 0.5b-15, set `SOURCE_DATE_EPOCH` as shown below.

```bash
bash scripts/fetch-bhi260ap.sh
SOURCE_DATE_EPOCH=1797985672 python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

The merged image is at `../jacce-build/jacce-0.5b-15-T-Deck-MAX-full.bin` and the application at `../jacce-build/build/jacce.bin`. Reuse the dependency directory with a fresh build directory. The [protocol core](protocol/) includes the Xtensa library and its source. To rebuild with the [specified toolchain](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), run `bash scripts/fetch-core-sources.sh` followed by `bash protocol/build-xtensa-jacce.sh` with Cargo dependencies cached.

To stage the USB page with the verified firmware and local libraries, run `python3 scripts/prepare-web.py ../jacce-web` with a new destination directory. Serve that directory over HTTPS.

### Simulator and tests

Install CMake, a C++17 compiler, zlib, Python, Pillow and NumPy. Use Node.js 22 for the USB configurator tests. The headless simulator runs the firmware UI with sample data. For an interactive window install SDL2 and configure with `-DJACCE_HEADLESS_ONLY=OFF`.

```bash
python3 scripts/verify-release.py
python3 tests/test_max_target.py
python3 tests/usbnet/run.py --deps ../jacce-deps
JACCE_USB_STAGE=../jacce-web node --test tests/usb_web/serial.test.cjs tests/usb_web/installer.test.mjs
python3 scripts/check-localizations.py
python3 scripts/check-pixel-icons.py
python3 scripts/check-packed-ink.py
cmake -S sim -B build/sim -DJACCE_HEADLESS_ONLY=ON -DJACCE_TEST_PACKED_INK=ON
cmake --build build/sim -j4
ctest --test-dir build/sim --output-on-failure
cmake -S tests/host -B build/host
cmake --build build/host -j4
ctest --test-dir build/host --output-on-failure
```

</details>

## License and credits

**jacce** is a fork of [Bothy](https://github.com/Metro-Olografix/bothy), created by [Michelangelo](https://github.com/michelangelomo). [The story behind the project and its name](docs/guide.en.md#from-pescara-to-the-apennines) covers contributions from Metro Olografix, Abruzzo Off-Grid, Mark Qvist and Ratspeak.

The [Reticulum License](LICENSE) requires preservation of notices and excludes use in systems designed to deliberately harm people and in creating datasets for AI, machine learning or language model training. See [NOTICE](NOTICE) and the [component licenses](THIRD_PARTY_NOTICES.md).
