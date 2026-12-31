[Italiano](README.md) · [**English**](README.en.md) · [Español](README.es.md) &nbsp; · &nbsp; [Illustrated guide](#illustrated-guide) · [USB installation and setup](#update-over-usb) · [Download jacceOS](#download-jacceos) · [Build](#build)

![jacceOS 0.5d for T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5d.svg)

**jacceOS 0.5d** brings radio messaging, phone calls and maps to the **T-Deck MAX**. Beyond cellular coverage, you can send private LXMF messages over LoRa and [Reticulum](https://reticulum.network/) or join an RRC room if the network can reach its hub. A compatible SIM and network coverage give you calls, SMS and mobile data.

[![Install and configure jacce via USB](web/configure-en.svg)](https://shapeless-knt.github.io/jacce/#en)

[What’s new in 0.5d](release/NOTES.md#english) · [Read the guide on one page](docs/guide.en.md) · [Firmware](release/) · [SHA-256](release/SHA256SUMS)

[Getting started](#getting-started) · [Settings](#settings-at-a-glance) · [Mobile network](#mobile-network) · [Tasks and RSS](#tasks-and-rss) · [Backup](#backup-and-restore)

| Home | RRC chat | GPS map | Voice notes |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/en/home.png" width="172" alt="Home"> | <img src="docs/screens/en/ux-room.png" width="172" alt="RRC chat"> | <img src="docs/screens/en/gps-map.png" width="172" alt="GPS map"> | <img src="docs/screens/en/voice-controls.png" width="172" alt="Voice notes"> |

> [!CAUTION]
> **Do not rely on jacceOS as your only way to get help in an emergency.** Keep a working phone within reach. Emergency calls, including 112, and SOS alerts have not been tested end to end on physical hardware. Storage mode suspends phone service. **Never make test calls to emergency numbers.**

## Getting started

1. **Set your passcode.** Choose a six-digit PIN or a longer passphrase at first boot. Your SIM PIN is separate. To unlock, drag the arrow to the right and release it at least three quarters of the way along the track. Start typing within 5 seconds. The keypad then closes after 20 seconds of inactivity.
2. **Choose how to connect.** Tap the status bar for quick controls. Turn on the radios you need and adjust the screen light, keyboard light and volume independently. In **Messaging → LoRa**, choose **LXMF Direct** to write to one person or **RRC Chat** to pick a hub and room.
3. **Open apps from Home.** Press `S` for Settings, `U` for Utilities or `E` for Media. Offline maps, notes, alarms and the calendar work without a network connection.

### Lock screen, calls and SOS

**Calls and texts.** Phone and SMS share the same contacts. Open **Recent** to call a number again or **Messaging → SMS** to continue a conversation. Recording requires modem support and the consent applicable to the call.

On the lock screen, press **BOOT** once to put the display to sleep. Five quick presses open the SOS panel. Its sliders also confirm on release at or beyond three quarters of the track.

Tap **[Emergency](docs/guide.en.md#emergency)** on the PIN screen for a blank keypad with no contacts or history. The SIM and network determine which numbers the keypad accepts. Phone, emergency and in-call keypads share the same 3×4 layout, with letter groups on the number keys and `*`, `0` and `#` on the bottom row. During a call, show the keypad to send DTMF tones and hide it to return to the audio controls.

## Settings at a glance

All eight sections fit on one screen. Tap **Find** to go straight to a setting by name. Tap **?** for help on the current page where available.

| Section | What you can change |
| --- | --- |
| [Mobile network](#mobile-network) | Services, radio technology, carrier, data, SIM and diagnostics |
| Connections | Wi-Fi, nearby devices, LoRa and Reticulum |
| Phone | Calls, audio and recording rules |
| Alerts & SOS | Notifications, ringtones, vibration, emergency contacts and fall detection |
| [Security & privacy](#backup-and-restore) | Passcode, screen lock, visible information and microSD backup |
| Energy management | Power profiles, sensors and background activity |
| Display & fonts | Lighting, typeface, text size and wallpaper |
| Device & controls | Language, clock, buttons, USB, device information and logs |

### Messages and radio paths

Under **Connections → LoRa**, check region, frequency, bandwidth, spreading factor, coding rate, power and antenna. You can control reception and transmission independently. Nodes need matching radio settings. Open [LXMF](docs/guide.en.md#3-private-messages-and-the-lxmf-node) for voice notes and direct messages.

Under **Connections → Reticulum**, add a TCP node, set IFAC access codes and adjust path preferences with **Gravity**. TCP can run over Wi-Fi or LTE. [RRC rooms](docs/guide.en.md#4-rrc-rooms-and-nearby-chat) also require a reachable hub. Experimental BLE chat pairs nearby devices. Local Wi-Fi rooms use a shared channel and key.

### Mobile network

The first tile in quick controls opens mobile services. With the modem on, you can also choose radio technology there. Open **Settings → Mobile network** for SIM and carrier options.

| To choose… | Open | Options |
| --- | --- | --- |
| Services | **Voice & data** | Off · Data only · Voice and SMS · Voice, SMS and data |
| Allowed networks | **Radio technology** | Automatic, 4G LTE only or 2G GSM only |
| Carrier | **Network selection** | Automatic or **Scan networks**. Compare names, codes, technologies and availability. Confirm your choice for this SIM. |
| Data connection | **Mobile data** | Automatic or manual APN, on-demand or always-on data, usage and USB tethering |
| Access and voice | **SIM** and **IMS and calls** | PIN, PUK, carrier, IMS status and VoLTE |

**Reading the signal bars.** The check mark shows your preference. The label at the top left of the bars shows the access technology the network has confirmed. **4G** means LTE, **2G** GSM, **G** GPRS and **E** EDGE. The network negotiates GPRS and EDGE. The label stays blank until the technology is known. Calls on LTE alone require VoLTE.

Scanning interrupts service for up to several minutes and can delay SOS calls. The MAX checks the connection afterwards. A network listed in the scan may decline registration. Availability of 2G depends on the modem, SIM, carrier and local coverage. To return to automatic service, check both **Radio technology** and **Network selection**.

**Modem diagnostics** shows signal, registration, events, firmware and detected capabilities. In **AT console**, choose from 30 queries in five groups or enter a supported command of up to 160 ASCII characters. Send `AT+CSQ` to read signal strength.

### Tasks and RSS

- **Status bar → Tasks** lists apps and estimates how much memory each uses. Tap a name to return to that app or **×** to close it after confirmation. Save edits first. Finish recordings and file transfers in their own apps. jacceOS can offer the same list when memory runs low.
- The [memory panel](docs/tasks.md) shows free space and the largest contiguous block in KiB for RAM, PSRAM and the graphics pool. Graphics and the RSS reader each have dedicated workspace.
- **Media → RSS** reads RSS and Atom feeds over Wi-Fi or mobile data. Save up to 16 favorites, set refresh intervals and open a headline to read the summary. The reader caches up to three feeds. Closing RSS from Tasks pauses updates until you reopen it and keeps your subscriptions.

| In-call keypad | Network selection | RSS feeds | microSD backup |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/en/dtmf.png" width="172" alt="In-call keypad"> | <img src="docs/screens/en/operator-scan.png" width="172" alt="Network selection"> | <img src="docs/screens/en/rss.png" width="172" alt="RSS feeds"> | <img src="docs/screens/en/backup-menu.png" width="172" alt="microSD backup"> |

## Backup and restore

**Settings → Security & privacy → microSD backup** writes a single text file, `/jacce.txt`, encrypted with your current passcode. The **JBK5** archive stores settings, lights and key assignments, radio profiles, identities and keys, contacts, conversations, drafts, recordings and files managed by jacce. It excludes firmware and free space. SIM-only data, private modem files and unrelated personal files on the card stay separate.

1. **Back up.** Insert the card before startup, keep the original SIM in the MAX and connect power. Save open edits and end calls. **Create backup** reads the APN and call volume while the modem is idle, without placing a call. It may power up the modem briefly. Radio silence allows only previously verified values.
2. **Keep a second copy.** Wait for verification and copy `jacce.txt` to another drive. Each successful backup replaces the previous file. Profiles for up to eight SIMs retain the APN, IP family, IMS status, radio preference and carrier selection. The restore process does not replay AT commands outside the managed profile.
3. **Restore.** Select **Restore backup** and enter the current passcode followed by the backup passcode. Confirmation replaces data and keys on the MAX and the `/jacce`, `/Voice` and `/.jacce051` folders. It also restores previously authorized automatic recording rules. Leave power and the card connected until the lock screen returns. Unlock with the backup passcode and check the modem profile separately with the matching SIM.

**Moving from 4 to 8 MiB.** This size refers to the application slot. The receiving firmware must support JBK5 and provide an installation procedure for its own partition layout. For the first boot, prepare a card containing only `jacce.txt`. If this file is absent, 0.5d can also read a binary archive at `/jacce.jbk`.

[Procedure and limits](docs/backup.md) · [Included data](docs/backup-audit.md) · [File format](docs/backup-format.md)

## Illustrated guide

[Read the complete guide](docs/guide.en.md) or go straight to a chapter.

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

The [USB page](https://shapeless-knt.github.io/jacce/#en) always opens on **Install or update**. Use a trusted computer and a browser with Web Serial support. To change settings only, click **Configure**.

> [!WARNING]
> **App update** keeps your files, keys and settings. **Full installation erases all 16 MiB of internal flash.** Back up the microSD files separately. Losing the original keys can make encrypted archives on the card unreadable.

If your version predates 0.5d, choose **App update** first, if compatible. After restart, create the [encrypted microSD backup](#backup-and-restore). Only then consider a full installation. If App update is unavailable and you want to keep your data, stop before erasing flash.

<details>
<summary><strong>Update the app or install from scratch</strong></summary>

Use this firmware only on a **T-Deck MAX with an A7682E modem**, ESP32-S3, 16 MiB of flash and 8 MiB of PSRAM. Check the [board model](src/boards/tdeckmax/config/BoardConfig.h). USB identifies only the chip.

**Before a full installation**, the page selects **Back up to microSD before installation** by default.

1. On the MAX, go to **Settings → Security & privacy → microSD backup → Create backup**. Enter the passcode only on the MAX, select **Next → Restart** and check the result on the backup page after restart.
2. Choose **Storage** and use the browser to open `/jacce.txt` at the root of **jacce microSD**, or select a local copy. The page checks the file structure on your computer without asking for your PIN or uploading the file. The MAX authenticates the contents during restore.
3. If you used Storage, safely eject every MAX drive and wait for the restart. Unlock the MAX and choose **Serial** again. Confirm in the browser that this is the latest backup from this MAX and that you have switched back to Serial.

For a blank MAX, you can clear the option and confirm **Proceed without a microSD backup**. Do this only if you accept losing your data and keys.

**For both operations**

1. Keep the battery attached, close serial monitors and connect one MAX with a data cable. If the USB prompt appears, unlock the MAX and choose **Serial**. Confirm the model and click **Connect and check**. The MAX restarts and phone service pauses.
2. Before each write, you must click **Save and verify flash copy · 16 MiB**. Keep the `.bin` file private on your computer. It can contain keys and passwords and excludes the microSD.
3. Check your selection before writing. A full installation requires two confirmations, including typing `MAX`. Keep the cable connected through final verification. If the check fails, stop and read the error.

[Step-by-step installation](docs/guide.en.md#install-or-update-from-your-browser) · [Command-line update](#download-jacceos)

</details>

### USB setup

An authorized **Serial** session can resume after a software restart or USB reset while the cable stays connected and powered. The MAX starts locked. Unplugging the cable or cutting power to the port ends the session. A prolonged USB suspension can also revoke access.

<details>
<summary><strong>Configure the device and choose a USB mode</strong></summary>

To change settings only, open **Configure** on the [USB page](https://shapeless-knt.github.io/jacce/#en). Fill in the fields you want to change. The browser does not read your saved settings.

1. Unlock the MAX, choose **Serial** and click **Connect T-Deck MAX** in the browser.
2. On the MAX, go to **Settings → Device & controls → USB Configuration → Start → Yes**.
3. Click **Send settings** in the browser. Review the changes on the MAX and tap **Apply** within two minutes of starting the session.

### Default USB mode

The MAX defaults to **Charge only** after 10 seconds. Unlock the MAX to start a new Serial or Storage session. Locking ends browser setup.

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

### Modem maintenance

Updating jacceOS leaves the modem firmware unchanged. Open **Modem diagnostics** to see detected features. The MAX cross-checks revision details even if the modem reports a short identifier. It checks audio, recording and file access capabilities separately.

To [upgrade, downgrade or switch modem firmware branches](docs/baseband-cli.md) over **microSD** or **Serial**, obtain an official LFOTA delta for the exact source and target revisions. The package is supplied separately. Check the hardware variant and SHA-256 digest, save the modem files and confirm on the device. Phone service pauses during maintenance. The modem can restart while the MAX keeps the authorized serial session open.

## Download jacceOS

[0.5d release](release/) · [All releases](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [LGPL sources](release/jacce-0.5d-library-sources.tar.xz)

| Image | Address | Use |
| --- | --- | --- |
| [Application](release/jacce-0.5d-T-Deck-MAX-app.bin) | `0x10000` | Update with a compatible bootloader, [matching partitions](partitions/jacce-16mb.csv) and a stable, active `app0` slot. |
| [Full firmware](release/jacce-0.5d-T-Deck-MAX-full.bin) | `0x0` | First installation. Overwrites NVS settings and the application. |

<details>
<summary>Update only the app from the command line</summary>

Extract the complete project archive **jacce-0.5d.zip**. Use the script and application image from the same package.

Save your microSD data, close the serial monitor and connect one MAX with a data cable. If the USB prompt appears, unlock the MAX and choose **Serial**. From a terminal in the project directory, replace `COM5` with your port.

```sh
python3 -m pip install esptool==5.7.0
python3 scripts/update-app.py --port COM5 --write
```

The [updater](scripts/update-app.py) checks the chip, partitions, version and active slot. It saves a private copy under `~/jacce-backups` and writes only the application. Omit `--write` to check and back up the device. For a first installation, back up the flash before using the full image. [Modem maintenance](docs/baseband-cli.md) is separate.

</details>

## Build

Technical notes in Italian · [Hardware](docs/T-Deck-MAX.md) · [Power use](docs/energy.md) · [APN](docs/apn-directory.md) · [USB tethering](docs/USB-LTE.md) · [Modem maintenance](docs/baseband-cli.md)

<details>
<summary>Build the firmware, prepare the website and run tests</summary>

Use an x86-64 environment compatible with the project toolchain, Python 3.12 with `venv` and `pip`, a C/C++ compiler, Git, Bash, curl and coreutils. Keep working directories outside the repository. The first command retrieves the motion sensor firmware. The second verifies downloads, sets up the toolchain and builds for ESP32-S3.

This build example sets a fixed date for dependencies that read `SOURCE_DATE_EPOCH`.

```bash
bash scripts/fetch-bhi260ap.sh
SOURCE_DATE_EPOCH=1797985672 python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

The merged image is at `../jacce-build/jacce-0.5d-T-Deck-MAX-full.bin` and the application at `../jacce-build/build/jacce.bin`. Reuse the dependency directory with a fresh build directory. The [protocol core](protocol/) includes the Xtensa library and its source. To rebuild with the [specified toolchain](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), run `bash scripts/fetch-core-sources.sh` followed by `bash protocol/build-xtensa-jacce.sh` with Cargo dependencies cached.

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

## Project origins

The project has its roots in Abruzzo, Italy. [Metro Olografix](https://olografix.org/), a hacker community founded in Pescara in 1994, started [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) to keep communities connected when conventional networks go down. Michelangelo developed [Bothy](https://github.com/Metro-Olografix/bothy) on this network. **jacce** began as an independent fork of Bothy.

The name connects two mountain traditions. A *bothy* is a simple shelter in the Scottish Highlands. In Scanno, high in the Apennines, *iaccë* means *stazzo*, a place where shepherds spent the night with their flocks. [The story of jacce](docs/guide.en.md#from-pescara-to-the-apennines)

## Call Recording — Legal Notice

jacceOS provides call recording functionality for lawful purposes only. Recording laws vary between jurisdictions and may require the prior consent of all participants.

Before recording any conversation, users must ensure compliance with all applicable laws and obtain any legally required consent.

Call recording is disabled by default. Recordings are stored locally on the user's device and are never transmitted to the developers.

jacceOS is not intended for unauthorized interception, covert surveillance or unlawful monitoring of third parties.

Users are responsible for the lawful use, storage, protection and disclosure of their recordings.

> A reset can leave unencrypted temporary audio on the modem. Anyone with the microSD can read exported files.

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
