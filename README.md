[**English**](README.md) · [Italiano](README.it.md) · [Español](README.es.md) &nbsp; · &nbsp; [Get started](#getting-started) · [Build](#build) · [Illustrated guide](#illustrated-guide) · [Firmware](release/) · [Release notes](release/NOTES.md#english)

![jacceOS for T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5e.svg)

[![Install and configure jacce via USB](web/configure-en.svg)](https://shapeless-knt.github.io/jacce/#en)

**jacce** is a fork of [Bothy](https://github.com/Metro-Olografix/bothy), Michelangelo’s project for handheld radio communication. Building on his work, **jacceOS** aims to be a complete, independent operating system for the **T-Deck MAX**. A phone, a radio messenger and offline maps share one e-paper display, a physical keyboard and touch controls.

The built-in tools let you work without a computer. On the trail, find your GNSS position on a map stored on microSD, record a voice note and send your coordinates to a friend by radio. Back at camp, play the note, organize your files and create an encrypted backup, all on the MAX.

Beyond mobile coverage, two devices with a LoRa path can exchange private LXMF messages over [Reticulum](https://reticulum.network/). A reachable RRC hub lets a group meet in a shared room. Back in coverage, a compatible SIM provides calls, SMS and mobile data. Wi-Fi and mobile data can also carry Reticulum traffic over TCP.

The project has its roots in Abruzzo, Italy. [Metro Olografix](https://olografix.org/), a hacker community founded in Pescara in 1994, started [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) to keep communities connected when conventional networks go down. Michelangelo developed Bothy.

The name connects two mountain traditions. A *bothy* is a simple shelter in the Scottish Highlands. In Scanno, high in the Apennines, *iaccë* means *stazzo*, a place where shepherds spent the night with their flocks. [The story of jacce](docs/guide.en.md#from-pescara-to-the-apennines)

| Home | RRC chat | GPS map | Voice notes |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/en/home.png" width="172" alt="Home"> | <img src="docs/screens/en/ux-room.png" width="172" alt="RRC chat"> | <img src="docs/screens/en/gps-map.png" width="172" alt="GPS map"> | <img src="docs/screens/en/voice-controls.png" width="172" alt="Voice notes"> |

| In-call keypad | Network selection | Quick controls | microSD backup |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/en/dtmf.png" width="172" alt="In-call keypad"> | <img src="docs/screens/en/operator-scan.png" width="172" alt="Network selection"> | <img src="docs/screens/en/quick-controls.png" width="172" alt="Quick controls"> | <img src="docs/screens/en/backup-menu.png" width="172" alt="microSD backup"> |

*Screens from the simulator with sample data. Select an image to enlarge it.*

> [!CAUTION]
> **Do not rely on jacceOS as your only way to get help in an emergency.** Keep a working phone within reach. Emergency calls, including 112, and SOS alerts have not been tested end to end on physical hardware. Storage mode suspends phone service. **Never make test calls to emergency numbers.**

## Getting started

On a trusted computer, open the [USB page](https://shapeless-knt.github.io/jacce/#en) in a browser with Web Serial. Check the [board](src/boards/tdeckmax/config/BoardConfig.h) for the A7682E modem and 16 MiB flash. Keep the battery attached, use a USB data cable and select **Serial** on the unlocked MAX when prompted.

- **Install or update.** Choose **App update** to keep your data on a compatible MAX. **Full installation erases all internal storage, including keys.** First save your [microSD backup](docs/guide.en.md#microsd-backup). Follow the prompts to save and verify the private flash copy and keep the cable connected through final verification.
- **Configure.** Select the fields you want to change and connect. Open **Settings → Connections → USB** on the MAX and tap **Start** under **Configure from computer**. Send the settings from the browser, review them on the MAX and tap **Apply**.

[Installation walkthrough](docs/guide.en.md#install-or-update-from-your-browser) · [USB setup](docs/guide.en.md#configure-your-max-in-the-browser) · [All releases](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS)

## Build

Use an x86-64 environment supported by [the build script](scripts/setup-idf.py), Python 3.12+ with `venv` and `pip`, a C/C++ compiler, Git, Bash, curl and coreutils. From the project root, choose a new output directory outside the source tree.

```bash
bash scripts/fetch-bhi260ap.sh
python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

The application is in `../jacce-build/build/jacce.bin`. The merged image is in `../jacce-build/`. See the [protocol sources](protocol/), [command-line updater](scripts/update-app.py) and [simulator](sim/).

## Illustrated guide

[Open the illustrated guide](docs/guide.en.md) or go straight to [Settings](docs/guide.en.md#find-a-setting), [Tasks](docs/guide.en.md#task-manager), [RSS](docs/guide.en.md#rss-and-atom) or [Backup and restore](docs/guide.en.md#microsd-backup).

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

Technical references in Italian · [Hardware](docs/T-Deck-MAX.md) · [Energy](docs/energy.md) · [APN](docs/apn-directory.md) · [USB tethering](docs/USB-LTE.md) · [Modem maintenance](docs/baseband-cli.md) · [Backup format](docs/backup-format.md)

## Call Recording — Legal Notice

jacceOS provides call recording functionality for lawful purposes only. Recording laws vary between jurisdictions and may require the prior consent of all participants.

Before recording any conversation, users must ensure compliance with all applicable laws and obtain any legally required consent.

Call recording is disabled by default. Recordings are stored locally on the user's device and are never transmitted to the developers.

jacceOS is not intended for unauthorized interception, covert surveillance or unlawful monitoring of third parties.

Users are responsible for the lawful use, storage, protection and disclosure of their recordings.

> A reset can leave unencrypted temporary audio on the modem. Anyone with the microSD can read exported files.

## Radio use and data protection

Check the permitted frequencies, power and transmission times for your location. Connect the appropriate antenna before transmitting. Keep flash copies and exported files private. Store the passcode used to create each encrypted backup separately from the file.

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
