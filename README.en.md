[Italiano](README.md) · [**English**](README.en.md) · [Español](README.es.md) &nbsp; · &nbsp; [Illustrated guide](#illustrated-guide) · [USB installation and setup](#update-over-usb) · [Download jacceOS](#download-jacceos) · [Build](#build)

![jacceOS 0.5c-2 for T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5c.svg)

# jacceOS 0.5c-2 · LILYGO T-Deck MAX

Join an RRC room over LoRa, send private messages with LXMF or use your SIM for calls, SMS and LTE data. jacceOS is an independent fork of [Bothy](https://github.com/Metro-Olografix/bothy) built for the MAX’s physical keyboard and e-paper display.

[![Install and configure jacce via USB](web/configure-en.svg)](https://shapeless-knt.github.io/jacce/#en)

[What’s new in 0.5c-2](release/NOTES.md#english) · [Read the guide on one page](docs/guide.en.md) · [ZIP](https://github.com/shapeless-kNt/jacce/releases/download/0.5c-2/jacce-0.5c-2.zip) · [SHA-256](release/SHA256SUMS)

| Home | RRC chat | Files | Voice notes |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/en/home.png" width="172" alt="Home"> | <img src="docs/screens/en/ux-room.png" width="172" alt="RRC chat"> | <img src="docs/screens/en/files.png" width="172" alt="Files"> | <img src="docs/screens/en/voice-controls.png" width="172" alt="Voice notes"> |

> [!CAUTION]
> **Do not rely on jacceOS as your only way to get help in an emergency.** Keep a working phone within reach. Emergency calls and SOS alerts have not been tested end to end on physical hardware. Storage mode suspends phone service. **Never place a test call to [112](https://digital-strategy.ec.europa.eu/en/policies/112).**

## New in 0.5c-2

- **Files** · Tap to open or hold for properties. Copy or move multiple files in the background. Modem access requires your PIN.
- **Audio and RSS** · Listen to the radio while reading the news. Choose a refresh interval for each feed and a microphone for voice notes.
- **Phone** · Save a number from the dialer. Optional call recording requires a PIN and microSD. Read the notice and verify both voices on an authorized test call first.
- **RRC** · Tap a nickname for sender details. Add the sender to Contacts when an LXMF address is available.

## Getting started

On first boot, create your passcode. Tap **Open apps** on the Home screen. Tap the status bar to choose which radios to use.

| Task | Where to start |
| --- | --- |
| [First steps](docs/guide.en.md#1-first-unlock-home-and-keyboards) | Create a passcode. There is no factory PIN. |
| [Calls and SMS](docs/guide.en.md#lte-in-quick-controls) | Tap the status bar and choose **LTE voice** or **LTE v+d**. |
| [Direct messages](docs/guide.en.md#3-private-messages-and-the-lxmf-node) | Open **Messaging → LoRa → LXMF Direct**. |
| [RRC rooms](docs/guide.en.md#connecting-to-rrc-chat) | Open **Messaging → LoRa → RRC Chat**, select a hub and join a room. |
| [Battery life](docs/guide.en.md#power-profiles) | Select **Settings → Energy management → Power profile → Maximum savings**. |

## Illustrated guide

<!-- guide:start -->

**Communication**

- [01 · First unlock, Home and keyboards](docs/guide.en.md#1-first-unlock-home-and-keyboards)
- [02 · Phone, contacts and SMS](docs/guide.en.md#2-phone-contacts-and-sms)
- [03 · Private messages and the LXMF node](docs/guide.en.md#3-private-messages-and-the-lxmf-node)
- [04 · RRC rooms and nearby chat](docs/guide.en.md#4-rrc-rooms-and-nearby-chat)

**Apps and tools**

- [05 · Utilities, alarms and planner](docs/guide.en.md#5-utilities-alarms-and-planner)
- [06 · Maps, feeds, music and reading](docs/guide.en.md#6-maps-feeds-music-and-reading)
- [07 · Files, motion, PING, TRACEROUTE and SSH](docs/guide.en.md#7-files-motion-ping-traceroute-and-ssh)
- [08 · Games and scores](docs/guide.en.md#8-games-and-scores)

**Device and networks**

- [09 · Settings, USB and battery life](docs/guide.en.md#9-settings-usb-and-battery-life)
- [10 · Wi-Fi, LTE and SIM](docs/guide.en.md#10-wi-fi-lte-and-sim)
- [11 · LoRa and Reticulum settings](docs/guide.en.md#11-lora-and-reticulum-settings)
- [12 · Notifications, ringtones and vibration](docs/guide.en.md#12-notifications-ringtones-and-vibration)
- [13 · Locking, privacy and emergencies](docs/guide.en.md#13-locking-privacy-and-emergencies)

<!-- guide:end -->

## Update over USB

If jacceOS is already installed, unlock the device and choose **Serial**. Open the [USB page](https://shapeless-knt.github.io/jacce/#en) on a trusted computer. You can update the firmware or just change settings.

> [!WARNING]
> Choose **App update** to keep files, keys and settings. **Full installation erases all internal flash memory.** Save and verify the backup before proceeding and back up the microSD separately.

<details>
<summary><strong>Update the app or install from scratch</strong></summary>

Use this firmware only on a **LILYGO T-Deck MAX with a SIMCom A7682E modem**, ESP32-S3, 16 MiB of flash and 8 MiB of PSRAM. Check the [board model](src/boards/tdeckmax/config/BoardConfig.h). USB identifies only the chip.

> Choose **App update** on a compatible MAX to keep files, keys and settings. **Full installation** erases all 16 MiB of flash. Losing the original keys can make encrypted archives on the microSD unreadable.

1. Back up the microSD separately, keep the battery attached and close serial monitors. Connect a single MAX with a data cable. If the USB prompt appears, unlock the MAX and choose **Serial**.
2. Open the [USB page](https://shapeless-knt.github.io/jacce/#en) on a trusted computer in a browser with Web Serial support. Click **Install or update**, select the operation, confirm the model and click **Connect and check**. The MAX restarts and phone service pauses.
3. Click **Save and verify backup**. Keep the backup private because it can contain keys and passwords.
4. Check your selection before writing. A full installation requires two confirmations, including typing `MAX`. Keep the cable connected through final verification. If the check fails, stop and read the error.

[Step-by-step installation](docs/guide.en.md#install-or-update-from-your-browser) · [Command-line update](#download-jacceos)

</details>

### USB setup

<details>
<summary><strong>Configure the device and choose a USB mode</strong></summary>

To change settings only, open **Configure** on the [USB page](https://shapeless-knt.github.io/jacce/#en). Fill in the fields you want to change. The browser does not read your saved settings.

1. Unlock the MAX, choose **Serial** and click **Connect T-Deck MAX** in the browser.
2. On the MAX, go to **Settings → Device & controls → USB Configuration → Start → Yes**.
3. Click **Send settings** in the browser. Review the changes on the MAX and tap **Apply** within two minutes of starting the session.

### Default USB mode

The MAX defaults to **Charge only** after 10 seconds. If the device is locked, **Serial** and **Storage** require you to unlock it even after the timer expires. Locking ends browser setup. Your chosen USB mode stays active until you unplug the cable or the port loses power.

Go to **USB Configuration → Choose USB mode** to switch modes with the cable connected. In the same menu you can adjust the timer and require a passcode for file access. The passcode does not encrypt files. If you confirm Serial or Storage as the default, a computer may get automatic access to an unlocked MAX.

[USB settings and passwords](docs/guide.en.md#choose-a-usb-mode) · [Browser setup](docs/guide.en.md#configure-your-max-in-the-browser)

</details>

<details>
<summary><strong>Copy files and eject drives</strong></summary>

**Storage restarts the MAX and pauses phone service and apps. You may miss calls.**

1. If using a microSD, insert it before connecting the cable. Unlock the MAX and choose **Storage**.
2. Open **jacce Internal** for personal files. It can be empty because settings, keys and private databases stay separate. **jacce microSD** exposes the entire card if detected. Cancel any prompts to format a drive.
3. Wait for writes to complete and **safely eject all MAX drives** on the computer. When the MAX receives and confirms the last ejection, it restarts in **Charge only** without reopening the USB prompt. You can leave the cable connected.

If the MAX stays in Storage, unplug only after the computer confirms safe removal of every drive. [Storage details](docs/guide.en.md#transfer-files-over-usb)

</details>

## Download jacceOS

[0.5c-2 release](https://github.com/shapeless-kNt/jacce/releases/tag/0.5c-2) · [All releases](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [LGPL sources](release/jacce-0.5c-2-library-sources.tar.xz)

| Image | Address | Use |
| --- | --- | --- |
| [Application](release/jacce-0.5c-2-T-Deck-MAX-app.bin) | `0x10000` | Update with a compatible bootloader, [matching partitions](partitions/jacce-16mb.csv) and a stable, active `app0` slot. |
| [Full firmware](release/jacce-0.5c-2-T-Deck-MAX-full.bin) | `0x0` | First installation. Overwrites NVS settings and the application. |

<details>
<summary>Update only the app from the command line</summary>

Extract the [complete project archive](https://github.com/shapeless-kNt/jacce/releases/download/0.5c-2/jacce-0.5c-2.zip). Use the script and application image from the same package.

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

This build example sets a fixed date for dependencies that read `SOURCE_DATE_EPOCH`.

```bash
bash scripts/fetch-bhi260ap.sh
SOURCE_DATE_EPOCH=1797985672 python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

The merged image is at `../jacce-build/jacce-0.5c-2-T-Deck-MAX-full.bin` and the application at `../jacce-build/build/jacce.bin`. Reuse the dependency directory with a fresh build directory. The [protocol core](protocol/) includes the Xtensa library and its source. To rebuild with the [specified toolchain](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), run `bash scripts/fetch-core-sources.sh` followed by `bash protocol/build-xtensa-jacce.sh` with Cargo dependencies cached.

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

## Call Recording — Legal Notice

jacceOS provides call recording functionality for lawful purposes only. Recording laws vary between jurisdictions and may require the prior consent of all participants.

Before recording any conversation, users must ensure compliance with all applicable laws and obtain any legally required consent.

Call recording is disabled by default. Recordings are stored locally on the user's device and are never transmitted to the developers.

jacceOS is not intended for unauthorized interception, covert surveillance or unlawful monitoring of third parties.

Users are responsible for the lawful use, storage, protection and disclosure of their recordings.

> A reset can leave unencrypted temporary audio on the modem. Anyone with the microSD can read exported files.

<details>
<summary>The story of jacce · Abruzzo and Metro Olografix</summary>

## From Pescara to the Apennines

[Metro Olografix](https://olografix.org/) is a hacker association founded in Pescara, Italy, in 1994. Back then, exchanging messages could mean dialling into a bulletin board run by someone in your town. Today, putting a radio node on a rooftop can connect people on opposite sides of a valley.

[Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) carries that tradition forward. Its aim is to help communities stay in touch where coverage is poor or existing networks fail. The association has been experimenting with 868 MHz LoRa links around Pescara and Chieti, along the Adriatic coast and inland towards L’Aquila. Its Meshtastic and [Reticulum](https://reticulum.network/) networks use distinct protocols, even when they share the same radio technology.

Michelangelo developed [Bothy](https://github.com/Metro-Olografix/bothy), the basis of jacce, on this Reticulum network. The technical foundations come from [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) and Mark Qvist’s reference implementations of Reticulum and [LXMF](https://github.com/markqvist/LXMF). Over LoRa you can reach another compatible node without a mobile provider whenever a radio path exists. On Wi-Fi or LTE, you can join the same network over TCP. Group conversations need a reachable RRC service such as [rrcd](https://github.com/Metro-Olografix/rrcd).

## From a bothy to a jacce

A Scottish *bothy* is a simple shelter in the hills, often a stone building once used by shepherds or estate workers. Many are now left unlocked for walkers to use free of charge. Most have no electricity or running water. Travellers get a roof over their heads and leave the place ready for the next person. That custom inspired the name Bothy.

On the high summer pastures of Abruzzo, shepherds needed somewhere to gather their flocks at night, sleep and process milk. A *stazzo* could include a sheepfold and a hut built from local stone. These places came back to life each grazing season as the flocks moved between winter and summer pastures.

**jacce** draws on the word *iaccë*, recorded in the dialect of Scanno, in the province of L’Aquila, with the meaning of *stazzo*. It survives in the place names *Iaccë dë lla Rjéië* and *Iaccë dë lla Sparvèra*. The j in the project name stands for the initial sound of the English word *yes*. A *jacce* can refer to the whole pastoral site, including the enclosure. What links it to a Scottish bothy is the idea of a stopping place in the mountains, built with local resources and sustained by the work of those who came before.

**Further reading** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, entries 78 and 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

</details>

## License and credits

The jacce project retains the [Reticulum License](LICENSE) from [Bothy](https://github.com/Metro-Olografix/bothy). The full terms include the Ratspeak LLC copyright and require preservation of the notices. They exclude use in systems designed to deliberately harm people and in creating datasets for AI, machine learning or language model training. See [NOTICE](NOTICE) and [third-party licenses](THIRD_PARTY_NOTICES.md).

Thank you to [Michelangelo (@michelangelomo)](https://github.com/michelangelomo) for creating Bothy and sharing its source. Thanks to the people at Metro Olografix and Abruzzo Off-Grid who host nodes, install antennas and test links in the field, to Mark Qvist for Reticulum and LXMF, and to Ratspeak for the handheld software.

Thanks to the authors of [BitchX](https://sourceforge.net/projects/bitchx/files/ircii-pana/bitchx-1.2.1/), especially Colten Edwards (panasync) and Kevin Easton (caf), and to NeURo for [BitchR](https://github.com/Metro-Olografix/bitchr).

### BitchX license

The [original text](licenses/BitchX.txt) includes the artwork credits and the BitchR redraw.

<details>
<summary><strong>Read the full license</strong></summary>

```text
BitchX artwork, including the BitchR redraw by kNt (shapeless).

Copyright (c) 1990 Michael Sandroff.
Copyright (c) 1991, 1992 Troy Rollo.
Copyright (c) 1992-1996 Matthew Green.
Copyright 1993, 1997 Jeremy Nelson.
Copyright 1994 Jake Khuon.
Copyright 1995, 1998 Jeremy Nelson and others ("EPIC Software Labs").
Copyright 1996-2004 Colten Edwards et al.
Copyright 2008-2012 Kevin Easton et al.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:
1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.
3. The names of the author(s) may not be used to endorse or promote
   products derived from this software without specific prior written
   permission.

THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
SUCH DAMAGE.
```

</details>
