[Italiano](README.md) · [**English**](README.en.md) · [Español](README.es.md) &nbsp; | &nbsp; [Download](#download-jacceos) · [USB setup](#usb-setup) · [Illustrated guide](#illustrated-guide) · [Build](#build) · [License](#license-and-credits)

![jacceOS 0.5b-14 for T-Deck MAX · shapeless-kNt/jacce](docs/jacceos.svg)

# jacce

[shapeless-kNt/jacce](https://github.com/shapeless-kNt/jacce) · [jacceOS 0.5b-14 · T-Deck MAX](https://github.com/shapeless-kNt/jacce/releases/tag/0.5b-14)

**jacce** is an independent fork of [Bothy](https://github.com/Metro-Olografix/bothy) for the **LILYGO T-Deck MAX**. Its operating system, **jacceOS**, lets you exchange messages and voice notes over Reticulum and LXMF, join RRC rooms and manage SMS with the A7682E modem. Type on the physical keyboard or the e-paper touchscreen. The interface supports English, Italian and Spanish.

[![Install and configure jacce via USB](web/configure-en.svg)](https://shapeless-knt.github.io/jacce/#en)

## New in 0.5b-14

**USB storage** now closes when the MAX confirms ejection of the last drive to the computer. You can leave the cable connected. The MAX restarts in **Charge only** without showing the USB prompt again.

On first use, the MAX defaults to **Charge only** after 10 seconds. With a data cable, choose **Serial** to configure your MAX or **Storage** to transfer files. An app update from 0.5b-13 keeps your saved USB preferences.

<table>
<tr>
<td align="center"><img src="docs/screens/usb-en-choice.png" width="172" alt="Charge only, Serial and Storage"><br>When you connect</td>
<td align="center"><img src="docs/screens/usb-en-settings.png" width="172" alt="Default mode, timeout and file access"><br>USB Configuration</td>
</tr>
</table>

You can also install or update the firmware in your browser on the [USB page](#usb-setup). To change settings only, open **Configure** and fill in the sections you need.

### SMS history and RRC commands

Open **Messaging → SMS** and choose a conversation. The MAX searches internal storage and the microSD for received and sent texts, including older pages. For new texts, the MAX remembers what you’ve read across restarts. Older texts without a read status appear as read. You need the original files and their keys to read them. The MAX cannot recover deleted texts or messages it never saved.

In **Messaging → LoRa → RRC Chat**, open a room and choose **More → Commands**, or type `/help` and press Enter. Choose `/who` to ask the hub who’s in the room.

<table>
<tr>
<td align="center"><img src="docs/screens/commands-en-menu.png" width="172" alt="RRC room command menu"><br>Room commands</td>
<td align="center"><img src="docs/screens/commands-en-who.png" width="172" alt="Hub reply to the /who request"><br>Reply to /who</td>
</tr>
</table>

Open **More → Hub replies** to scroll through each part of the reply and read any errors. The hub may restrict `/who` to operators. **Known members** lists people your MAX has seen in the room. They may have left since then.

When the MAX is unlocked, choose **Tap for details** on a long system alert to read the full text. Message alerts open the conversation.

### Pick up where you left off

In **Messaging → LoRa**, separate counts show how many unread messages you have in **LXMF Direct** and **RRC Chat**. Open **RRC Chat** and choose a room with a number next to its name. The **Unread** marker shows where to start reading.

<table>
<tr>
<td align="center"><img src="docs/screens/ux-en-lora.png" width="172" alt="LoRa menu with separate LXMF and RRC counts"><br>Unread by service</td>
<td align="center"><img src="docs/screens/ux-en-rooms.png" width="172" alt="Room list with unread counts"><br>Unread by room</td>
<td align="center"><img src="docs/screens/ux-en-room.png" width="172" alt="Room history with the Unread marker"><br>First unread message</td>
</tr>
</table>

The MAX opens saved messages from internal storage even while reconnecting. The count drops as messages come into view on the unlocked screen. If you skip a page, the messages you skipped stay unread.

Tap **Older messages** at the top or **Newer messages** at the bottom to change pages. If you see **History unavailable**, tap **Try again**. Room history shows what the MAX received and saved. Messages sent during an outage may be missing.

Use the same paging controls for **SMS** and **LXMF Direct**. For a long LXMF message, tap **Full message**, then **Next part** or **Previous part**.

## Feature guide

**Wi-Fi in the status bar.** On the Home and lock screens, in menus and in apps, the Wi-Fi icon is crossed out when off, gray when on but disconnected, and blinks like LTE while connecting. Signal bars use the same thresholds as **Settings → Connections → Wi-Fi** without extra scans.

| Bars | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Signal (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 or unknown |

### LTE in Quick controls

Tap the status bar. Each tap on the LTE tile advances to the next mode. To select a mode directly, open **Settings → Connections → Mobile network → LTE mode**.

| Tile | Services on the MAX |
| --- | --- |
| **LTE off** | Modem off. |
| **LTE data** | Mobile data only. You can read saved texts. The MAX disables outgoing ordinary calls and SMS sending. |
| **LTE voice** | Calls and SMS without mobile data. |
| **LTE v+d** | Calls, SMS and data. Tap again to return to **LTE off**. |

**Data only is a device setting.** The network may still deliver calls and messages. The MAX silences incoming calls without rejecting them and stores incoming SMS without alerts. Calls may appear as missed. Select **LTE voice** or **LTE v+d** to make calls and send texts. Emergency controls remain available. When you enable data again, the MAX remembers your choice of **On demand** or **Always on**.

### Gravity and Reticulum routes

Open **Settings → Connections → Reticulum → Advanced → Gravity**. Enter a signed 32-bit integer for **LoRa**, **TCP via Wi-Fi** and **TCP via LTE**, then tap **Save**. All three default to `0`. Keep them at zero to use the default route preferences.

In this example, LoRa is set to `1`, TCP via Wi-Fi to `2` and TCP via LTE to `-1`. On equivalent routes the MAX favors TCP over LoRa when using Wi-Fi, and LoRa over TCP when using LTE.

When two announces have the same emission timestamp and the new route has the same number of hops or fewer, a strictly higher Gravity value can make the new route preferable. A newer announce still takes priority. **Uplink priority** selects the IP connection separately. Only the active uplink counts for TCP.

<img src="docs/screens/quick-controls-en.png" width="172" alt="Quick controls with voice, SMS and data"> <img src="docs/screens/gravity-en.png" width="172" alt="Gravity for LoRa and TCP">

### Connecting to RRC Chat

1. Open **Messaging → LoRa → RRC Chat**. Choose an announced hub or enter the 32-digit hexadecimal RRC service destination supplied by the operator. For TCP, also set the host and port under **Connections → Reticulum → Reticulum over IP**.
2. Join the rooms you want to follow. By default, the MAX looks for the saved service over Wi-Fi, then LTE, then LoRa. It respects your enabled radios, IP priority, disabled mobile data and radio silence.
3. After a restart or an interruption, the MAX tries to reconnect and rejoins saved rooms when possible. The power profile affects the delay between attempts. Delivery requires a working route to a reachable service.

**Leave** removes one room from automatic recovery. **Disconnect** suspends recovery for the entire session. An RRC session over TCP can keep LTE data active while the screen is locked, even in **On demand** mode.

### Help and languages

Choose English, Italian or Spanish in **Settings → Language**. Tap **?** on a screen or **Help** in a selection menu. Look under **Advanced** for less common options. The [USB configurator](https://shapeless-knt.github.io/jacce/#en) also supports all three languages.

### Connectivity and battery life

**Network startup and recovery.** When the MAX restarts with a powered modem, it checks for an existing CMUX command channel before using the power key. After a call or modem recovery, a pending data request can resume as soon as the line is free. The firmware never redials the number.

**LTE data.** If the modem repeatedly rejects IPv4 negotiation on a dual-stack profile, the MAX can switch to IPv4 on the same Internet APN. It checks the SIM, IMS registration and pending operations first. The change briefly restarts the radio and can interrupt service. It leaves the IMS profile intact.

**The modem keeps listening when the screen is locked.** With the modem on, all power profiles keep the modem’s internal UART active. To receive calls and SMS, select **LTE voice** or **LTE v+d**. When the modem is idle, the MAX schedules a backup call check every 3 seconds. After an LTE session, it checks again for calls and messages and can close the data channel while keeping the command channel open. Service and VoLTE availability depend on coverage, SIM, carrier and modem.

Choose **Maximum savings** in **Settings → Energy management → Power profile** to reduce optional checks and background activity while keeping your selected radios enabled. The CPU can drop to 40 MHz when idle if the peripherals allow it. **Balanced** is the default. **Performance** prioritizes responsiveness.

Select **LTE data** or **LTE v+d** to access **Energy management → Background activity → Mobile data**. Choose **On demand** to connect when needed. **Always on** uses more battery. For calls and SMS only, choose **LTE voice** in Quick controls. Check current and remaining charge in **Energy management → Advanced**. Use the microSD log to [compare battery use on your MAX](docs/energy.md) (in Italian). Actual battery life depends on your network and apps.

In **Tools → Steps**, tap **Stop counting** to keep your current total. To power down the sensor completely, also turn off motion wake and fall detection under **Advanced**. This disables automatic fall alerts.

<img src="docs/screens/energy-en.png" width="172" alt="Energy management"> <img src="docs/screens/energy-profiles-en.png" width="172" alt="Power profile"> <img src="docs/screens/steps-stopped-en.png" width="172" alt="Steps paused"> <img src="docs/screens/energy-help-en.png" width="172" alt="Help">

### Tools and web radio

- **PING** sends five ICMP requests to a host. See the replies, packet loss and minimum, average and maximum round-trip times.
- **TRACEROUTE** follows the route to an IPv4 destination, showing each responding router’s address and round-trip time for up to 30 hops.
- **Web radio** and the MP3 player share buffers in PSRAM. The decoder’s workspace is reserved at startup.

Open **Tools** and press **P** for PING or **T** for TRACEROUTE. Both apps use the active Wi-Fi or LTE connection.

<table>
<tr>
<td align="center"><img src="docs/screens/tools.png" width="172" alt="Tools"><br>Tools</td>
<td align="center"><img src="docs/screens/ping.png" width="172" alt="PING"><br>PING</td>
<td align="center"><img src="docs/screens/traceroute.png" width="172" alt="TRACEROUTE"><br>TRACEROUTE</td>
<td align="center"><img src="docs/screens/stream-icy.png" width="172" alt="Web radio"><br>Web radio</td>
</tr>
</table>

### Notifications and connectivity

<table>
<tr>
<td align="center"><img src="docs/screens/lock-clear-en.png" width="172" alt="Lock screen"><br>Lock screen</td>
<td align="center"><img src="docs/screens/lock-message-en.png" width="172" alt="Notification"><br>Notification</td>
<td align="center"><img src="docs/screens/lock-pin-en.png" width="172" alt="Unlock"><br>Unlock</td>
<td align="center"><img src="docs/screens/lock-opened-en.png" width="172" alt="Message"><br>Message</td>
</tr>
</table>

- **Lock screen notifications.** The wallpaper stays clear until there is an alert. Tap a card and enter your PIN to open the selected message. In **Settings → Alerts & SOS → Notifications → Home & lock screen**, choose hidden, counts only or a text preview.
- **Mobile network.** The bars show signal strength and the badge identifies the current network. The MAX distinguishes cellular search, no signal and modem off. See the [A7682E hardware profile](docs/T-Deck-MAX.md).
- **SMS and data.** SMS supports accents and multipart messages. Choose the [SIM Internet profile](docs/apn-directory.md), check data usage and [share LTE over USB](docs/USB-LTE.md).
- **USB setup.** Choose Serial on the unlocked MAX, select the port in your browser, fill in the settings and send them when the MAX is ready. Review the changes on the device before saving.

## Download jacceOS

Download the [main branch archive](https://github.com/shapeless-kNt/jacce/archive/refs/heads/main.zip) for firmware, tools and source code. For earlier models, see [previous releases](https://github.com/shapeless-kNt/jacce/releases).

> [!IMPORTANT]
> Use these images only on a **LILYGO T-Deck MAX with SIMCom A7682E**, ESP32-S3, 16 MiB flash and 8 MiB PSRAM. Check the [model and pin assignments](src/boards/tdeckmax/config/BoardConfig.h). Keep the battery connected when powering the modem over USB. Voice service depends on the SIM, network and operator profile. Keep a phone available for emergencies.

| File | Address | Use |
| --- | --- | --- |
| [Full firmware](release/jacce-0.5b-14-T-Deck-MAX-full.bin) | `0x0` | First installation. **Overwrites NVS settings** and the application. |
| [Application](release/jacce-0.5b-14-T-Deck-MAX-app.bin) | `0x10000` | Update with a compatible bootloader, [matching partitions](partitions/jacce-16mb.csv) and active `app0`. |
| [SHA-256](release/SHA256SUMS) · [LGPL libraries](release/jacce-0.5b-14-library-sources.tar.xz) | Computer | File verification and library sources. |

### Update over USB

You can update just the application over USB from **0.5b-7**, **0.5b-8**, **0.5b-9**, **0.5b-10**, **0.5b-11**, **0.5b-12** or **0.5b-13**. Use the script and application image from the same **0.5b-14** archive to keep your settings and RRC history in internal storage.

Extract the archive, save your microSD data, close the serial monitor and connect one MAX with a data cable. If the USB prompt appears, unlock the MAX and choose **Serial**. In PowerShell, from the project directory, replace `COM5` with your own port.

```powershell
py -m pip install esptool==5.7.0
py .\scripts\update-app.py --port COM5 --write
```

The [updater](scripts/update-app.py) checks the chip, partitions, version and active slot. It saves a private copy under `%USERPROFILE%\jacce-backups` and writes only the application. Omit `--write` to check and back up the device. For a first installation, back up the flash before using the full image. [Modem maintenance](docs/baseband-cli.md) is separate.

## USB setup

[![Install and configure jacce via USB](web/configure-en.svg)](https://shapeless-knt.github.io/jacce/#en)

### Choose a USB mode

The MAX shows the USB prompt when it detects power at the port, even from a wall charger. You can leave the MAX locked to charge it. For data transfers, use a trusted computer and a data cable.

Open **Settings → Device & controls → USB Configuration** to adjust how the MAX handles a connection. Use **Choose USB mode** to reopen the prompt.

- Under **Default mode**, read the security warning and confirm before setting **Serial** or **Storage** as the default. If the MAX is unlocked, the computer could gain access to the port or files automatically when the countdown ends.
- **USB timeout** starts at 10 seconds. Choose 1 to 120 seconds or set it to **0** to keep the prompt open without a countdown or automatic selection.
- Under **File access**, you can require the device passcode or a separate USB password for **Storage**, or turn off this extra check. If enabled, the check applies even after the timeout. Changing protection requires the device passcode. Use 6–64 printable ASCII characters for the separate password, with at least two distinct characters and no leading or trailing spaces. USB access control does not encrypt files.

**When the MAX is locked, both Serial and Storage require you to unlock it with your PIN, even after the timeout.** Locking the MAX again closes USB serial and ends any browser setup session. Start [LTE tethering](docs/USB-LTE.md) and [modem maintenance](docs/baseband-cli.md) separately on the unlocked MAX.

The ESP32-S3 ROM bootloader operates independently of jacceOS. The computer may briefly detect a USB port during reset. To enter the bootloader, hold **BOOT**, press and release **RESET**, then release **BOOT**.

### Install or update from your browser

1. On a trusted computer, open the [USB page](https://shapeless-knt.github.io/jacce/#en) in a browser with Web Serial support. Click **Install or update**. Check the physical board for **T-Deck MAX with an A7682E modem**. USB identifies the chip. Confirm the model and choose the operation.
   - **App update** keeps settings, keys and files. It requires a recognized jacceOS app and a stable, active `app0` slot.
   - **Full installation** erases all 16 MiB of internal flash, even if jacceOS is already installed. Losing the keys can make encrypted files on the microSD unreadable. This is the only option for blank flash or different firmware.
2. Keep the battery attached. Back up the microSD separately, close serial monitors and connect the MAX with a data cable. If the USB prompt appears, unlock the MAX and choose **Serial**. Click **Connect and check** and select the ESP32 USB Serial/JTAG port. The check restarts the MAX and temporarily interrupts calls and messaging.
3. Before writing, click **Save and verify backup**. The private 16 MiB flash backup can contain keys and passwords. If the browser downloads the file, select it again when prompted so the page can verify it locally.
4. Review your selection. To update, click **Update only the app**. A full installation requires two confirmations. Click **I understand, continue**, then type `MAX` and click **Erase all flash and install** only if you intend to delete all internal data.
5. Keep the cable connected through final verification. The page checks the SHA-256 digest before writing and reads back the bytes afterwards. If verification fails, stop and read the explanation. After restart, check **Settings → About** and choose **Serial** to configure your MAX.

### Configure your MAX in the browser

1. Choose **Configure**. Fill in only the sections you want to change, even before connecting. **Check settings** validates the format locally. The browser does not read the settings stored on your MAX. Use version 0.5b-14 for the full set of fields.
2. You can add one Wi-Fi network per transfer and configure LTE services, power profiles, sensors, display, keys and alerts. Under **Reticulum and RRC chat**, enter the TCP host and port, IFAC credentials if needed, and the 32-digit hexadecimal RRC destination. **Remove** clears IFAC on the selected interface only. **LoRa** has separate radio and IFAC settings.
3. Unlock the MAX and choose **Serial**. Click **Connect T-Deck MAX** in the browser and select the port. On the MAX, go to **Settings → Device & controls → USB Configuration → Start → Yes**.
4. Once the MAX is ready, click **Send settings**. Review the changes on the device and tap **Apply** within two minutes of tapping **Start**. Tap **Cancel** to discard them. Settings travel over the cable using `JACCE-CONFIG/1`. Manage your PIN, storage access, antenna selection and fall alert activation directly on the MAX.

### Transfer files over USB

> [!WARNING]
> **Storage mode restarts the MAX and pauses phone service and apps.** You may miss calls during transfers.

Unlock the MAX, choose **Storage** and enter the password if prompted. After the restart, the computer detects the available drives via USB Mass Storage. Use the computer’s file manager to copy, create, rename and delete files and folders.

Without a card, the computer sees only **jacce Internal**. If the MAX detects a card, it also presents **jacce microSD**. The computer may display volume labels instead of USB drive names. The MAX preserves existing FAT labels. To change cards, return to **Charge only** first. Swap the microSD while the cable is unplugged, reconnect the MAX and choose **Storage** again.

| Drive | Contents |
| --- | --- |
| **jacce Internal** | A persistent FAT12 volume for personal files. It may be empty even if the MAX already has messages. Settings, keys and private databases stay separate. The MAX needs at least 2.125 MiB free to create the volume on first use. Capacity ranges from 0.5 to 4 MiB depending on available space. After restart, open **Files → Drive → Internal**. |
| **jacce microSD** | The entire card, including any app archives. Insert it before connecting and use a format both the MAX and the computer can read. The MAX preserves the original format and volume label. If the computer offers to format the card, cancel and check the card first. |

**To finish transferring files**, wait for writes to complete and safely eject **all** MAX drives on the computer. If you see two drives, you can eject one and keep using the other. Once the MAX confirms ejection of the last drive to the computer, it restarts in **Charge only**. You can leave the cable connected. The USB prompt stays closed for this connection even if you set **Storage** as the default. To reopen it, go to **USB Configuration → Choose USB mode**.

Some computers finish ejecting the drives without sending the eject command to the MAX. If the **Storage** screen stays open, unplug USB **only after** the computer confirms it is safe to remove all drives.

The USB buffer holds 4 KiB. The MAX groups consecutive sectors and completes writes before acknowledging them to the computer. Speed depends on the storage medium and the type of transfer.

[Storage details](docs/T-Deck-MAX.md#file-e-modalità-usb).

## Illustrated guide

Open a section to see the controls and native-resolution screens. The simulator uses sample data. Most images show the Italian interface.

<details open>
<summary><strong>01 · First unlock, Home and keyboards</strong></summary>

<table>
<tr>
<td width="62%"><strong>Starting jacceOS</strong><br>Power on the T-Deck MAX and wait for the lock screen. Create a personal passcode on first use. You will need it to reach Home after each restart.</td>
<td align="center"><img src="docs/screens/boot.png" width="138" alt="jacceOS boot"></td>
</tr>
<tr>
<td width="62%"><strong>Create a passcode</strong><br>On first use, choose a six-digit PIN or a longer passphrase. Use 6–64 printable ASCII characters with at least two distinct characters and no leading or trailing spaces. There is no factory PIN.</td>
<td align="center"><img src="docs/screens/enroll.png" width="138" alt="Create a passcode"></td>
</tr>
<tr>
<td width="62%"><strong>Lock screen</strong><br>Check the time, date, battery and radio status without opening an app. Tap <code>Unlock</code> to enter your code or <code>Sleep</code> to leave only the wallpaper and wake prompt on the display.</td>
<td align="center"><img src="docs/screens/lockscreen.png" width="138" alt="Lock screen"></td>
</tr>
<tr>
<td width="62%"><strong>From a notification to the chat</strong><br>With counts only, the name and message stay private. Text previews show one line of an SMS or LXMF message. Tap the card and enter your PIN to open the message.</td>
<td align="center"><img src="docs/screens/lock-count-en.png" width="122" alt="Counts only"> <img src="docs/screens/lock-lxmf-en.png" width="122" alt="LXMF preview"></td>
</tr>
<tr>
<td width="62%"><strong>Unlocking</strong><br>Switch between the number pad and the full keyboard using the bottom button. You can also type on the physical keys. The emergency control stays available while locked.</td>
<td align="center"><img src="docs/screens/unlock-keyboard.png" width="122" alt="Unlock with passphrase"> <img src="docs/screens/unlock.png" width="122" alt="PIN pad"></td>
</tr>
<tr>
<td width="62%"><strong>Checking your code</strong><br>The first unlock after a restart may take a few seconds. Failed attempts increase the delay up to five minutes. Restarting preserves the failure count.</td>
<td align="center"><img src="docs/screens/unlock-check.png" width="138" alt="Checking the passcode"></td>
</tr>
<tr>
<td width="62%"><strong>Home and shortcuts</strong><br>Tap an icon or press its boxed letter. Use <code>M</code> for Messaging, <code>U</code> for Utilities or <code>S</code> for Settings. The top-left arrow takes you back one level.</td>
<td align="center"><img src="docs/screens/home.png" width="138" alt="Home screen"></td>
</tr>
<tr>
<td width="62%"><strong>Quick controls</strong><br>Tap the status bar for the LTE modem, Wi-Fi, LoRa, GNSS, Bluetooth, audio, keyboard lighting and inversion. Each tap on LTE changes the mode. The SD icon shows card status. Adjust local playback from 0 to 100% and the frontlight from 0 to 3. Calls have a separate volume control.</td>
<td align="center"><img src="docs/screens/quick-controls-en.png" width="138" alt="Quick controls"></td>
</tr>
<tr>
<td width="62%"><strong>Display inversion</strong><br>Use <code>Invert</code> to swap black and white across the e-paper display. The change applies to the boot screen, PIN pad and games too.</td>
<td align="center"><img src="docs/screens/inverted.png" width="138" alt="Inverted display"></td>
</tr>
<tr>
<td width="62%"><strong>Physical and touch keyboards</strong><br>The on-screen keyboard keeps the active field in view. On the physical keyboard, use <code>Shift</code> for capitals and <code>SYM</code> or <code>Alt</code> for printed symbols. Tap a modifier once or hold it down. Press <code>SYM + MIC</code> to type zero.</td>
<td align="center"><img src="docs/screens/keyboard.png" width="122" alt="Touch keyboard"> <img src="docs/screens/keyboard-shift.png" width="122" alt="Uppercase keyboard"></td>
</tr>
<tr>
<td width="62%"><strong>Numbers, punctuation and symbols</strong><br>Tap <code>123</code> for numbers and punctuation. Step through the symbol pages for brackets, currency signs and fractions. The arrows move the cursor without closing the keyboard.</td>
<td align="center"><img src="docs/screens/keyboard-numbers.png" width="92" alt="Numbers and punctuation"> <img src="docs/screens/keyboard-symbols.png" width="92" alt="Symbol keyboard"> <img src="docs/screens/keyboard-more.png" width="92" alt="More symbols"></td>
</tr>
<tr>
<td width="62%"><strong>Accented letters</strong><br>The accented-letter pages include capital letters. Hide the keyboard when you finish typing to review the form before saving.</td>
<td align="center"><img src="docs/screens/keyboard-accents.png" width="122" alt="Accents"> <img src="docs/screens/keyboard-capitals.png" width="122" alt="Uppercase accents"></td>
</tr>
</table>

</details>

<details>
<summary><strong>02 · Phone, contacts and SMS</strong></summary>

<table>
<tr>
<td width="62%"><strong>Speakerphone calls</strong><br>Enter a number with its country code and tap <code>Call</code>. For ordinary calls, select <code>LTE voice</code> or <code>LTE v+d</code>. You need a compatible SIM and registration on your carrier’s network.</td>
<td align="center"><img src="docs/screens/phone.png" width="138" alt="Phone dial pad"></td>
</tr>
<tr>
<td width="62%"><strong>Recent calls</strong><br>Open <code>Recent</code> to see incoming, outgoing and missed calls. Each entry shows a time or day and the duration when available. Tap an entry to put the number back on the dial pad.</td>
<td align="center"><img src="docs/screens/recent-calls.png" width="138" alt="Call history"></td>
</tr>
<tr>
<td width="62%"><strong>Answering and voicemail</strong><br>Saved numbers appear with their contact names. Answer, decline or choose <code>Voicemail</code>. The voicemail action declines the call and relies on your carrier’s forwarding on busy.</td>
<td align="center"><img src="docs/screens/incoming-call.png" width="138" alt="Incoming call"></td>
</tr>
<tr>
<td width="62%"><strong>During a call</strong><br>Check the contact or number and elapsed call time. Use <code>Mute</code> to silence the microphone, the volume buttons to adjust the speakerphone and <code>Hang up</code> to end the call.</td>
<td align="center"><img src="docs/screens/active-call.png" width="138" alt="In-call controls"></td>
</tr>
<tr>
<td width="62%"><strong>DTMF tones</strong><br>During a call, tap <code>Keys</code> to respond to automated voice menus. The keypad sends digits, star and hash tones. Hide it to return to the call controls.</td>
<td align="center"><img src="docs/screens/dtmf.png" width="138" alt="DTMF keypad"></td>
</tr>
<tr>
<td width="62%"><strong>Shared address book</strong><br>Choose <code>Add</code> and enter a name with at least one way to reach the person. Save a phone number, a 32-digit hexadecimal LXMF address or both. This lets you keep a mesh address alongside a cellular number.</td>
<td align="center"><img src="docs/screens/contacts.png" width="122" alt="Address book"> <img src="docs/screens/new-contact.png" width="122" alt="Add a contact"></td>
</tr>
<tr>
<td width="62%"><strong>Contact card</strong><br>Use the buttons beside each address to call, send an SMS or open an LXMF conversation. Tap <code>Edit</code> to correct the name, phone number or mesh destination.</td>
<td align="center"><img src="docs/screens/contact.png" width="138" alt="Contact details"></td>
</tr>
<tr>
<td width="62%"><strong>Pick a channel</strong><br>In Messaging, <code>X</code> opens SMS and <code>R</code> opens the LoRa menu for LXMF and RRC. BT Chat and ESP-NOW are for nearby devices. Each channel has different requirements and delivery behavior.</td>
<td align="center"><img src="docs/screens/messaging.png" width="138" alt="Messaging menu"></td>
</tr>
<tr>
<td width="62%"><strong>Start an SMS</strong><br>Select a thread to continue from the latest message or tap <code>New</code>. You can type a number or choose a saved contact. Your carrier can read ordinary SMS messages.</td>
<td align="center"><img src="docs/screens/sms.png" width="122" alt="SMS inbox"> <img src="docs/screens/sms-new.png" width="122" alt="New text message"></td>
</tr>
<tr>
<td width="62%"><strong>SMS length and billing units</strong><br>The counter accounts for GSM-7 or UCS-2 encoding. Some characters reduce the space per segment. jacceOS asks before sending a multipart text and allows up to eight segments per send.</td>
<td align="center"><img src="docs/screens/sms-thread.png" width="138" alt="SMS thread"></td>
</tr>
<tr>
<td width="62%"><strong>From a message to Contacts</strong><br>Open <code>Info</code> to check the sender. You can call the number, open an existing contact or save a new sender under a familiar name.</td>
<td align="center"><img src="docs/screens/sms-info.png" width="122" alt="Sender details"> <img src="docs/screens/sms-add.png" width="122" alt="Save sender"></td>
</tr>
</table>

</details>

<details>
<summary><strong>03 · Private messages and the LXMF node</strong></summary>

<table>
<tr>
<td width="62%"><strong>Messaging → LoRa</strong><br>Open direct messages, RRC rooms and the node panel here. Reticulum can use LoRa without a SIM or Internet, or a configured IP connection. A route to the destination is needed over the chosen network.</td>
<td align="center"><img src="docs/screens/lora-messages.png" width="138" alt="LoRa messaging menu"></td>
</tr>
<tr>
<td width="62%"><strong>LXMF name</strong><br>Choose the name to include in LXMF announces or leave it blank to use the device name. Verify a contact by comparing the full address through a trusted channel.</td>
<td align="center"><img src="docs/screens/lxmf-name.png" width="138" alt="LXMF name"></td>
</tr>
<tr>
<td width="62%"><strong>LXMF Direct</strong><br>Threads show the sender, time, a preview and unread messages. Tap <code>Announce</code> to advertise your destination on active interfaces. <code>Node</code> opens network details without a trip to Settings.</td>
<td align="center"><img src="docs/screens/lxmf.png" width="138" alt="LXMF inbox"></td>
</tr>
<tr>
<td width="62%"><strong>Choose a recipient</strong><br>Tap <code>New</code> to browse both your contacts and nodes heard on the mesh. Short addresses help distinguish identical names. The hop count shows how many steps a route takes.</td>
<td align="center"><img src="docs/screens/lxmf-new.png" width="122" alt="New LXMF message"> <img src="docs/screens/lxmf-heard.png" width="122" alt="Heard destinations"></td>
</tr>
<tr>
<td width="62%"><strong>Conversation and delivery</strong><br>Enter text and tap the arrow to send. Each bubble shows a time and available transport or delivery details. Queued messages wait for an available route when connectivity drops.</td>
<td align="center"><img src="docs/screens/lxmf-thread.png" width="138" alt="LXMF thread"></td>
</tr>
<tr>
<td width="62%"><strong>LXMF voice notes</strong><br>Use the audio icon beside the text field or the <code>MIC</code> key to record up to 15 seconds. jacceOS compresses the audio with Codec2. Send or discard the clip. Tap an incoming voice note to play it. Each clip travels as a message with no live call.</td>
<td align="center"><img src="docs/screens/keyboard-chat.png" width="122" alt="Voice note button beside the text field"> <img src="docs/screens/lxmf-voice.png" width="122" alt="Voice note ready to send"></td>
</tr>
<tr>
<td width="62%"><strong>Address and privacy</strong><br>Open <code>Info</code> to see the full LXMF address and save it to Contacts. Reticulum encrypts the content end to end. An available propagation node can hold the encrypted message for an offline recipient.</td>
<td align="center"><img src="docs/screens/lxmf-info.png" width="122" alt="LXMF destination details"> <img src="docs/screens/lxmf-add.png" width="122" alt="Save a mesh contact"></td>
</tr>
<tr>
<td width="62%"><strong>Node dashboard</strong><br>Check the last announce, interfaces and propagation sync. Send a fresh announce, request a sync and check the number of heard nodes and known paths.</td>
<td align="center"><img src="docs/screens/lxmf-node.png" width="138" alt="LXMF node"></td>
</tr>
<tr>
<td width="62%"><strong>Heard nodes</strong><br>See the age and hop count of each announce, plus received power in dBm and signal-to-noise ratio when available. <code>PN</code> marks a propagation node. Tap a destination to inspect or save it.</td>
<td align="center"><img src="docs/screens/lxmf-peers.png" width="138" alt="Heard nodes"></td>
</tr>
<tr>
<td width="62%"><strong>Network interfaces</strong><br>Read the frequency, bandwidth and radio state. Check Wi-Fi, LTE and the TCP node together to see whether Reticulum has an IP route as well as a radio link.</td>
<td align="center"><img src="docs/screens/interfaces.png" width="138" alt="Network interfaces"></td>
</tr>
</table>

</details>

<details>
<summary><strong>04 · RRC rooms and nearby chat</strong></summary>

<table>
<tr>
<td width="62%"><strong>Discover an RRC hub</strong><br>Choose a hub announced on the mesh. The list shows transport, hop count and saved hubs. Tap an entry to connect, bookmark it or forget it.</td>
<td align="center"><img src="docs/screens/rrc-usb.png" width="138" alt="RRC hubs"></td>
</tr>
<tr>
<td width="62%"><strong>Connect by address</strong><br>If the hub is missing, ask its operator for the RRC service destination, a 32-digit hexadecimal value. Set the TCP transport host and port separately under Reticulum over IP.</td>
<td align="center"><img src="docs/screens/rrc-usb-address.png" width="138" alt="RRC service address"></td>
</tr>
<tr>
<td width="62%"><strong>Nickname and connection</strong><br>Set the name people will see in the room. Use the hub panel to change destinations or disconnect. Disconnecting leaves all rooms until you connect again.</td>
<td align="center"><img src="docs/screens/rrc-hub.png" width="122" alt="Hub selection"> <img src="docs/screens/rrc-nickname.png" width="122" alt="RRC nickname"></td>
</tr>
<tr>
<td width="62%"><strong>Room directory</strong><br>Once connected, refresh <code>All rooms</code> to ask the hub for its directory. Your rooms show conversations and unread counts. Assume other members and the hub operator can read anything you post.</td>
<td align="center"><img src="docs/screens/rrc-rooms.png" width="122" alt="Room directory"> <img src="docs/screens/rrc-connected.png" width="122" alt="Connected RRC hub"></td>
</tr>
<tr>
<td width="62%"><strong>Join, write and leave</strong><br>You can join by name even without a directory. The hub may create a room for an unknown name. Keep messages within its byte limit. Leaving keeps your local messages. Clearing them locally leaves other people’s copies intact.</td>
<td align="center"><img src="docs/screens/rrc-join.png" width="122" alt="Join by name"> <img src="docs/screens/rrc-chat.png" width="122" alt="Conversation in the hut room"></td>
</tr>
<tr>
<td width="62%"><strong>Bluetooth Low Energy</strong><br>Connections contains the BLE switch and a shortcut to BT Chat. The radio is used for data exchange. Bluetooth headphones and microphones are unsupported.</td>
<td align="center"><img src="docs/screens/bluetooth.png" width="138" alt="BLE settings"></td>
</tr>
<tr>
<td width="62%"><strong>Experimental BT Chat</strong><br>The interface provides a custom name, nearby discovery and six-digit numeric comparison. Only accept pairing when both codes match. Leaving or locking ends the session.</td>
<td align="center"><img src="docs/screens/bluetooth-chat.png" width="122" alt="Bluetooth discovery"> <img src="docs/screens/bluetooth-name.png" width="122" alt="Bluetooth name"></td>
</tr>
<tr>
<td width="62%"><strong>BLE pairing and files</strong><br>The simulator shows pairing, chat and file selection. The protocol is designed for two devices, messages of up to 120 bytes depending on the link, and files of up to 4 KiB. Card folders are <code>/jacce/bt-outbox/</code> for sending and <code>/jacce/bt-inbox/</code> for accepted files.</td>
<td align="center"><img src="docs/screens/bluetooth-pair.png" width="92" alt="Bluetooth pairing code"> <img src="docs/screens/bluetooth-conversation.png" width="92" alt="Simulated Bluetooth conversation"> <img src="docs/screens/bluetooth-files.png" width="92" alt="Bluetooth file picker"></td>
</tr>
<tr>
<td width="62%"><strong>Join ESP-NOW</strong><br>Enable Wi-Fi on compatible devices using the same radio channel. Pick a name and enter the same random 128-bit key as 32 hexadecimal digits. The room works without Internet access.</td>
<td align="center"><img src="docs/screens/esp-now.png" width="92" alt="Enable Wi-Fi for ESP-NOW"> <img src="docs/screens/esp-now-name.png" width="92" alt="ESP-NOW display name"> <img src="docs/screens/esp-now-key.png" width="92" alt="ESP-NOW room key"></td>
</tr>
<tr>
<td width="62%"><strong>ESP-NOW room</strong><br>Send up to 160 bytes per message. Anyone with the room key can post under any name. The room keeps up to 12 lines in memory and clears them when you leave. There is no forwarding between nodes or delivery receipt.</td>
<td align="center"><img src="docs/screens/esp-now-chat.png" width="138" alt="Encrypted ESP-NOW room"></td>
</tr>
</table>

</details>

<details>
<summary><strong>05 · Utilities, alarms and planner</strong></summary>

<table>
<tr>
<td width="62%"><strong>Utilities</strong><br>Press <code>U</code> on Home. The grid contains the calculator, planner, notes, maps, feed reader and alarm. The letters beside the icons work inside this menu too.</td>
<td align="center"><img src="docs/screens/utilities.png" width="138" alt="Utilities menu"></td>
</tr>
<tr>
<td width="62%"><strong>Eight independent alarms</strong><br>Check the date, local time and time zone before saving an alarm. Set the hour and minute, choose once or daily, then pick one of three built-in tunes. Tap a saved alarm to edit, disable or delete it.</td>
<td align="center"><img src="docs/screens/alarms.png" width="122" alt="Alarm list"> <img src="docs/screens/alarm.png" width="122" alt="Alarm settings"></td>
</tr>
<tr>
<td width="62%"><strong>Alarm sound from microSD</strong><br>Use <code>Audio file</code> to choose a compatible MP3 or PCM WAV on the card. If the card is missing or the track fails to play, the alarm uses the selected internal melody.</td>
<td align="center"><img src="docs/screens/alarm-file.png" width="92" alt="Missing microSD card"> <img src="docs/screens/alarm-audio.png" width="92" alt="Choose alarm audio"> <img src="docs/screens/alarm-custom.png" width="92" alt="Custom sound with fallback"></td>
</tr>
<tr>
<td width="62%"><strong>Snooze and stop</strong><br>Snooze for nine minutes or stop the alarm. Even while locked or asleep, it can interrupt playback, recording and SSH, override mute and temporarily raise volume to at least 75%. It vibrates during calls if vibration is enabled. It cannot ring when powered off. Test wake-up on your device first.</td>
<td align="center"><img src="docs/screens/alarm-ringing.png" width="138" alt="Snooze and stop"></td>
</tr>
<tr>
<td width="62%"><strong>Scientific calculator</strong><br>Enter an expression with parentheses and powers. Open <code>SCI</code> for roots, logarithms, constants and trigonometry. Switch between degrees and radians with <code>DEG</code> or <code>RAD</code>. In degrees, <code>sin(30)+2^3</code> gives 8.5.</td>
<td align="center"><img src="docs/screens/calculator.png" width="122" alt="Calculator"> <img src="docs/screens/calculator-expression.png" width="122" alt="Scientific expression"></td>
</tr>
<tr>
<td width="62%"><strong>Navigate the calendar</strong><br>Weeks start on Monday. Use single arrows to change the month and double arrows to change the year. Tap the heading to jump to a month and year, or <code>Today</code> to return to the current date.</td>
<td align="center"><img src="docs/screens/calendar.png" width="122" alt="Calendar grid"> <img src="docs/screens/calendar-jump.png" width="122" alt="Jump to date"></td>
</tr>
<tr>
<td width="62%"><strong>Link an event to a task</strong><br>Tap a day to save one local event of up to 96 characters for that date. Check <code>Also show in Tasks</code> to put the dated entry on your task list. Completing it updates the same calendar event without creating a duplicate.</td>
<td align="center"><img src="docs/screens/calendar-event.png" width="122" alt="Event and task checkbox"> <img src="docs/screens/calendar-tasks.png" width="122" alt="Linked task"></td>
</tr>
<tr>
<td width="62%"><strong>Standalone tasks</strong><br>For an item without a deadline, tap <code>New</code> in Tasks. Save up to 64 entries of 120 characters each. Check an item to mark it done, tap the text to edit it or the bin to delete it.</td>
<td align="center"><img src="docs/screens/task-editor.png" width="122" alt="New task"> <img src="docs/screens/task-list.png" width="122" alt="Standalone task"></td>
</tr>
<tr>
<td width="62%"><strong>Text notes</strong><br>Keep up to 64 local notes of 120 characters each. Reopen a note to edit it. A separate entry at the bottom of the list opens recordings.</td>
<td align="center"><img src="docs/screens/notes.png" width="122" alt="Notes list"> <img src="docs/screens/note-editor.png" width="122" alt="Note editor"></td>
</tr>
<tr>
<td width="62%"><strong>Local recordings</strong><br>Insert a microSD card, allow microphone access and tap <code>Record</code>. Each clip lasts up to five minutes and is saved as 8 kHz mono PCM WAV in <code>/Voice/</code>. Play existing clips even with recording disabled. The recorder keeps local clips separate from LXMF messages.</td>
<td align="center"><img src="docs/screens/voice-notes.png" width="122" alt="Voice recorder"> <img src="docs/screens/voice-notes-sd.png" width="122" alt="Recording requires microSD"></td>
</tr>
</table>

</details>

<details>
<summary><strong>06 · Maps, feeds, music and reading</strong></summary>

<table>
<tr>
<td width="62%"><strong>Local position</strong><br>In Utilities → Navigation, enable <code>Local GPS</code> for this session. Wait for a valid fix to see latitude and longitude. You can still view a map from microSD without satellite reception.</td>
<td align="center"><img src="docs/screens/navigation.png" width="122" alt="Local GPS switch"> <img src="docs/screens/gps.png" width="122" alt="GPS coordinates"></td>
</tr>
<tr>
<td width="62%"><strong>Offline maps</strong><br>Open a monochrome P4 PBM map up to 224 × 240 pixels. To plot a fix, use a north-up equirectangular map. Place <code>map.pbm.bounds</code> next to <code>map.pbm</code> with four space-separated values in decimal degrees, ordered west, south, east, north.</td>
<td align="center"><img src="docs/screens/map.png" width="122" alt="Offline PBM map"> <img src="docs/screens/gps-map.png" width="122" alt="Simulated position marker"></td>
</tr>
<tr>
<td width="62%"><strong>RSS and Atom reader</strong><br>Save a direct feed URL as a favorite. Tap the feed to fetch updates over Wi-Fi or LTE. Choose a headline to read its summary and link. The reader handles up to 16 favorites and 32 entries per feed.</td>
<td align="center"><img src="docs/screens/rss.png" width="122" alt="RSS and Atom reader"> <img src="docs/screens/rss-add.png" width="122" alt="Add a feed"></td>
</tr>
<tr>
<td width="62%"><strong>Media</strong><br>Press <code>E</code> on Home. In the Media menu use <code>P</code> for the microSD player, <code>S</code> for streaming or <code>L</code> for the library. Only streaming needs an IP connection.</td>
<td align="center"><img src="docs/screens/media.png" width="138" alt="Media menu"></td>
</tr>
<tr>
<td width="62%"><strong>Local player</strong><br>Browse folders, open a track and tap <code>Play</code>. The player supports MP3 and 16-bit PCM WAV, mono or stereo, from 8 to 48 kHz. Stop playback on the same screen.</td>
<td align="center"><img src="docs/screens/player.png" width="122" alt="Music browser"> <img src="docs/screens/playback.png" width="122" alt="Local playback"></td>
</tr>
<tr>
<td width="62%"><strong>Internet radio</strong><br>Save a direct HTTP or HTTPS URL for an MP3 stream. If a link opens the station website, look for its audio stream address. Redirects, playlists, AAC and HLS are unsupported.</td>
<td align="center"><img src="docs/screens/radio.png" width="122" alt="Internet radio"> <img src="docs/screens/radio-add.png" width="122" alt="Add station"></td>
</tr>
<tr>
<td width="62%"><strong>Stations and track details</strong><br>Keep up to 16 favorite stations. When a station supplies ICY metadata, the player shows the track title, station and bitrate. A counter shows bytes received during the current session.</td>
<td align="center"><img src="docs/screens/radio-favorites.png" width="122" alt="Saved stations"> <img src="docs/screens/radio-playing.png" width="122" alt="ICY metadata and session traffic"></td>
</tr>
<tr>
<td width="62%"><strong>Library</strong><br>Read plain text, Markdown source, CSV files, logs and PBM images. Browse ZIP and EPUB archives and read small TXT, HTML or XHTML entries as text, up to 8 KiB. For PDFs, prepare pages on your computer first with <code>scripts/prepare-document.py</code>.</td>
<td align="center"><img src="docs/screens/library.png" width="122" alt="Library"> <img src="docs/screens/reader.png" width="122" alt="Text reader"></td>
</tr>
</table>

</details>

<details>
<summary><strong>07 · Files, motion, PING, TRACEROUTE and SSH</strong></summary>

<table>
<tr>
<td width="62%"><strong>PING</strong><br>Enter a hostname or IPv4 address and tap <code>Start</code>. Each row shows the round-trip time in milliseconds. RX/TX compares replies received with requests sent.</td>
<td align="center"><img src="docs/screens/ping.png" width="148" alt="PING"></td>
</tr>
<tr>
<td width="62%"><strong>TRACEROUTE</strong><br>Enter a destination and start the trace. An asterisk marks a hop that did not reply in time. Later hops can still respond. An exclamation mark indicates an unreachable destination.</td>
<td align="center"><img src="docs/screens/traceroute.png" width="148" alt="TRACEROUTE"></td>
</tr>
<tr>
<td width="62%"><strong>Browse MAX drives</strong><br>Open Tools → Files and tap <code>Drive</code> to switch between microSD and Internal. The list shows up to 24 entries per page. Tap a folder to open it and <code>Up one folder</code> to go up a level.</td>
<td align="center"><img src="docs/screens/tools.png" width="122" alt="Tools menu"> <img src="docs/screens/files.png" width="122" alt="Storage browser"></td>
</tr>
<tr>
<td width="62%"><strong>New folder</strong><br>Open the desired location, choose <code>New folder</code> and enter a name. Organize recordings, documents and maps without moving the card to a computer.</td>
<td align="center"><img src="docs/screens/new-folder.png" width="138" alt="New folder"></td>
</tr>
<tr>
<td width="62%"><strong>Preview and delete</strong><br>Open a document to check its contents. Scroll through the text before choosing whether to rename, copy or delete the file. Deletion requires confirmation. The reserved <code>/jacce/</code> folder stays outside the file manager.</td>
<td align="center"><img src="docs/screens/file-actions.png" width="122" alt="File actions"> <img src="docs/screens/file-preview.png" width="122" alt="Text preview"></td>
</tr>
<tr>
<td width="62%"><strong>Extract an archive entry</strong><br>Library lists the files in an archive. To extract one, use Tools → Files. Choose a stored or Deflate entry up to 8 KiB in a ZIP or EPUB. Specify an unused destination path for the extracted file. Encrypted archives and ZIP64 are unsupported.</td>
<td align="center"><img src="docs/screens/archive.png" width="138" alt="ZIP entries"></td>
</tr>
<tr>
<td width="62%"><strong>Rename, move and copy</strong><br>Edit the destination path to rename or move a file. Choose <code>Copy</code> to make a second copy. Pick an unused name to avoid conflicts with existing files.</td>
<td align="center"><img src="docs/screens/rename.png" width="122" alt="Rename destination"> <img src="docs/screens/copy.png" width="122" alt="Copy destination"></td>
</tr>
<tr>
<td width="62%"><strong>Step counter</strong><br>Choose a target between 1,000 and 20,000 steps. Stop and start counting without losing the total. Open <code>Advanced</code> to reset the counter.</td>
<td align="center"><img src="docs/screens/steps.png" width="138" alt="Steps and target"></td>
</tr>
<tr>
<td width="62%"><strong>Motion wake</strong><br>Enable motion wake independently of step counting. The fall detection entry opens Settings. Set recipients under Settings → Alerts &amp; SOS → Emergency.</td>
<td align="center"><img src="docs/screens/motion.png" width="138" alt="Motion controls"></td>
</tr>
<tr>
<td width="62%"><strong>SSH-2 connection</strong><br>To connect to your server, enter the host, port, user and password. Check the SHA256 fingerprint of the ECDSA or RSA host key against an independent trusted source. The client verifies it before sending the password and does not store the password.</td>
<td align="center"><img src="docs/screens/ssh.png" width="122" alt="SSH connection details"> <img src="docs/screens/ssh-fingerprint.png" width="122" alt="Server fingerprint"></td>
</tr>
<tr>
<td width="62%"><strong>Line terminal</strong><br>Send one line at a time, read the output and use <code>Interrupt</code> for Ctrl+C. Closing, locking, a call or an alarm can end the session. The client uses password authentication. SFTP and graphical terminal applications are unsupported.</td>
<td align="center"><img src="docs/screens/ssh-terminal.png" width="138" alt="Terminal status"></td>
</tr>
</table>

</details>

<details>
<summary><strong>08 · Games and scores</strong></summary>

<table>
<tr>
<td width="62%"><strong>Games menu</strong><br>Open Games and pick a title. During play, <code>B</code> toggles music and <code>M</code> toggles sound effects. Press the space bar to pause or resume.</td>
<td align="center"><img src="docs/screens/games.png" width="138" alt="Games menu"></td>
</tr>
<tr>
<td width="62%"><strong>Trail</strong><br>Steer with <code>W A S D</code> to collect signals. Each pickup lengthens the trail, leaving less room for the next turn. Avoid the edges and your own trail.</td>
<td align="center"><img src="docs/screens/trail.png" width="138" alt="Trail"></td>
</tr>
<tr>
<td width="62%"><strong>Rebound</strong><br>Launch with <code>W</code> or Enter. Move the paddle with <code>A</code> and <code>D</code> to send the ball back at the targets. Watch your remaining lives and use <code>S</code> to pause.</td>
<td align="center"><img src="docs/screens/rebound.png" width="138" alt="Rebound"></td>
</tr>
<tr>
<td width="62%"><strong>Stack</strong><br>Move with <code>A D</code> and turn with <code>P L</code>. Use <code>S</code> for a single step down or <code>W</code> for an instant drop. Press <code>O</code> or <code>H</code> to hold a piece. Fill complete rows to clear space.</td>
<td align="center"><img src="docs/screens/stack.png" width="138" alt="Stack"></td>
</tr>
<tr>
<td width="62%"><strong>Pause and exit</strong><br>The left touch key pauses play and asks before exiting. Press a key to resume. Confirming exit discards the current game.</td>
<td align="center"><img src="docs/screens/pause.png" width="138" alt="Exit confirmation"></td>
</tr>
<tr>
<td width="62%"><strong>Local high scores</strong><br>Each game keeps its ten highest scores. If you qualify, enter three letters or digits before starting your next game.</td>
<td align="center"><img src="docs/screens/trail-scores.png" width="122" alt="Trail scores"> <img src="docs/screens/stack-scores.png" width="122" alt="Stack scores"></td>
</tr>
</table>

</details>

<details>
<summary><strong>09 · Settings, clock, buttons, USB and display</strong></summary>

<table>
<tr>
<td width="62%"><strong>Find a setting</strong><br>On Home press <code>S</code>, then tap <code>Find</code>. Type a term such as “time”, “font” or “PIN” to jump to a matching page. The <code>?</code> button opens help for the current screen where available.</td>
<td align="center"><img src="docs/screens/settings.png" width="122" alt="Settings menu"> <img src="docs/screens/settings-search.png" width="122" alt="Settings search"></td>
</tr>
<tr>
<td width="62%"><strong>Language</strong><br>Choose Italian, English or Spanish. Your choice takes effect immediately and is saved. Settings search also recognizes labels in the selected language.</td>
<td align="center"><img src="docs/screens/language.png" width="122" alt="Language choices"> <img src="docs/screens/spanish.png" width="122" alt="Spanish interface"></td>
</tr>
<tr>
<td width="62%"><strong>Device name and shortcuts</strong><br>In <code>Device &amp; controls</code> choose a name of up to 16 characters. LXMF, RRC, BT Chat and ESP-NOW use it unless you set a separate name. You can hide the shortcut letters on app icons.</td>
<td align="center"><img src="docs/screens/device.png" width="122" alt="Device and controls"> <img src="docs/screens/device-name.png" width="122" alt="Device name"></td>
</tr>
<tr>
<td width="62%"><strong>Time zone and GNSS</strong><br>Select your local time zone for the calendar and alarms. Enable the GNSS receiver to correct the clock from satellites. After a complete loss of power, check the time before setting an alarm.</td>
<td align="center"><img src="docs/screens/clock.png" width="122" alt="Date and time"> <img src="docs/screens/time-zone.png" width="122" alt="Time zone"></td>
</tr>
<tr>
<td width="62%"><strong>Set the clock manually</strong><br>Without a network or satellite fix, enter the year, month, day, hour and minute in local 24-hour time. GNSS and NTP may correct the value if enabled.</td>
<td align="center"><img src="docs/screens/clock-entry.png" width="138" alt="Manual clock entry"></td>
</tr>
<tr>
<td width="62%"><strong>Network time</strong><br>Enable automatic NTP, check the sync status and choose a server by name or IPv4 address. You can restore <code>pool.ntp.org</code>. Time sync uses an active IP link without opening LTE just for the clock. NTP here is unauthenticated.</td>
<td align="center"><img src="docs/screens/ntp.png" width="122" alt="Network time"> <img src="docs/screens/ntp-server.png" width="122" alt="NTP server"></td>
</tr>
<tr>
<td width="62%"><strong>Key feedback and defaults</strong><br>Set vibration and sound for typing and controls separately. Notification profiles remain independent. Choose <code>Restore defaults</code> to restore the initial button assignments.</td>
<td align="center"><img src="docs/screens/keys.png" width="122" alt="Key settings"> <img src="docs/screens/keys-reset.png" width="122" alt="Restore defaults"></td>
</tr>
<tr>
<td width="62%"><strong>BOOT side button</strong><br>When unlocked, assign one press to lock, return Home or do nothing. When locked it toggles PIN entry. Five quick presses still open the emergency panel with any assignment.</td>
<td align="center"><img src="docs/screens/side-key.png" width="122" alt="Side key mapping"> <img src="docs/screens/keys-help.png" width="122" alt="BOOT behavior"></td>
</tr>
<tr>
<td width="62%"><strong>Three touch keys</strong><br>Customize the heart, circle and enter keys. Assign Back, Home, primary action, page up or down, LXMF, node status, sync, lock or voice note. Select <code>None</code> to disable a key.</td>
<td align="center"><img src="docs/screens/left-key.png" width="92" alt="Left touch key"> <img src="docs/screens/center-key-lxmf.png" width="92" alt="Center key shortcuts"> <img src="docs/screens/right-key-voice.png" width="92" alt="Right key voice note"></td>
</tr>
<tr>
<td width="62%"><strong>Power and reset buttons</strong><br>The power button acts on the power circuit. <code>RST</code> resets the hardware and cannot be reassigned. Holding BOOT during reset enters firmware download mode.</td>
<td align="center"><img src="docs/screens/keys-reset-help.png" width="138" alt="Hardware reset help"></td>
</tr>
<tr>
<td width="62%"><strong>Authorize USB setup</strong><br>Connect a trusted computer, unlock the MAX and choose <code>Serial</code>. Select the port in the browser. On the MAX, open Device &amp; controls → USB Configuration. Tap <code>Start</code> and confirm. The receiving window lasts two minutes and accepts one configuration.</td>
<td align="center"><img src="docs/screens/usb-en-settings.png" width="122" alt="USB configuration"> <img src="docs/screens/usb-consent.png" width="122" alt="USB consent"></td>
</tr>
<tr>
<td width="62%"><strong>Review and apply</strong><br>Check the received values on the T-Deck MAX. Passwords and passphrases are hidden. Tap <code>Apply</code> or cancel. Locking or leaving closes the session. Check network status and saved settings afterward.</td>
<td align="center"><img src="docs/screens/usb-review.png" width="138" alt="Review before applying"></td>
</tr>
<tr>
<td width="62%"><strong>Lighting and screen refresh</strong><br>Set the frontlight and keyboard lighting separately. If traces of an earlier screen remain, choose <code>Clean the screen</code> to force a full e-paper refresh.</td>
<td align="center"><img src="docs/screens/display.png" width="122" alt="Display and fonts"> <img src="docs/screens/refresh.png" width="122" alt="Full display refresh"></td>
</tr>
<tr>
<td width="62%"><strong>Fonts and readability</strong><br>Preview Open Sans, Atkinson, DejaVu Mono and ProgCleanCo. Choose compact, standard or large text. The status bar keeps its own size and buttons fit their labels to the available space.</td>
<td align="center"><img src="docs/screens/fonts.png" width="122" alt="Font families"> <img src="docs/screens/font-size.png" width="122" alt="Text size"></td>
</tr>
<tr>
<td width="62%"><strong>Built-in wallpapers</strong><br>Select the shelter, dish or Cyberdeck. Return to the lock screen to see how the picture, clock and date fit together.</td>
<td align="center"><img src="docs/screens/wallpapers.png" width="92" alt="Wallpaper picker"> <img src="docs/screens/wallpaper-dish.png" width="92" alt="Dish wallpaper"> <img src="docs/screens/wallpaper-cyberdeck.png" width="92" alt="Cyberdeck wallpaper"></td>
</tr>
<tr>
<td width="62%"><strong>Custom wallpaper</strong><br>Prepare a 240 × 320 one-bit monochrome BMP with <code>scripts/lockscreen-wallpaper.py</code>. Copy it to <code>/jacce/lockscreen.bmp</code> on microSD and choose <code>Import from SD</code>. Anyone can see the picture without the passcode.</td>
<td align="center"><img src="docs/screens/wallpaper-import.png" width="138" alt="Import wallpaper"></td>
</tr>
<tr>
<td width="62%"><strong>About</strong><br>Open <code>About</code> to identify your jacceOS version and check the battery and storage in use. The page also credits the original project.</td>
<td align="center"><img src="docs/screens/about.png" width="138" alt="About jacceOS"></td>
</tr>
<tr>
<td width="62%"><strong>Restart and power off</strong><br>Use the power menu to restart or shut down. Unplug USB power for a full shutdown. The panel retains its last image without power. Hold the power button to start again.</td>
<td align="center"><img src="docs/screens/power.png" width="122" alt="Power menu"> <img src="docs/screens/off.png" width="122" alt="Shutdown screen"></td>
</tr>
<tr>
<td width="62%"><strong>Sleep</strong><br>In sleep, the clock stops refreshing on screen and the lights go out. Tap the display or use motion wake if enabled. The device returns to the lock screen. Active radios and services may continue drawing power.</td>
<td align="center"><img src="docs/screens/sleep.png" width="138" alt="Sleep screen"></td>
</tr>
</table>

</details>

<details>
<summary><strong>10 · Wi-Fi, mobile network and SIM</strong></summary>

<table>
<tr>
<td width="62%"><strong>Connections</strong><br>Check LoRa, Wi-Fi, Bluetooth, the modem and SIM in one place. On a fresh setup, Wi-Fi, modem power and mobile data start off. Enable the links you need.</td>
<td align="center"><img src="docs/screens/connections.png" width="138" alt="Connections menu"></td>
</tr>
<tr>
<td width="62%"><strong>Saved Wi-Fi networks</strong><br>jacceOS tries up to eight saved networks in the order shown, starting with the most recently added. Tap a network to change its IP settings or forget it. Wi-Fi passwords are stored in plaintext on the device.</td>
<td align="center"><img src="docs/screens/wifi.png" width="122" alt="Wi-Fi status"> <img src="docs/screens/wifi-saved.png" width="122" alt="Saved network actions"></td>
</tr>
<tr>
<td width="62%"><strong>Scanning and hidden networks</strong><br>Choose <code>Add network</code> and scan. For a hidden network, open <code>Other network</code> and enter the exact name and password. Leave the password blank only for an open network.</td>
<td align="center"><img src="docs/screens/wifi-scan.png" width="122" alt="Scan for networks"> <img src="docs/screens/wifi-hidden.png" width="122" alt="Hidden network"></td>
</tr>
<tr>
<td width="62%"><strong>DHCP and static IPv4</strong><br>DHCP assigns the address and DNS automatically. For a manual configuration enter an unused address, mask, gateway, primary DNS and an optional secondary DNS. Each network keeps its own settings.</td>
<td align="center"><img src="docs/screens/wifi-ip.png" width="122" alt="DHCP and static options"> <img src="docs/screens/wifi-static.png" width="122" alt="Static IPv4 form"></td>
</tr>
<tr>
<td width="62%"><strong>Modem and network registration</strong><br>Check carrier and modem status. Switching the modem off stops ordinary calls, SMS and cellular data. For calls and SMS without mobile data, select <code>LTE voice</code>.</td>
<td align="center"><img src="docs/screens/mobile.png" width="122" alt="Mobile network"> <img src="docs/screens/modem-off.png" width="122" alt="Modem shutdown"></td>
</tr>
<tr>
<td width="62%"><strong>On-demand mobile data</strong><br>Select <code>LTE data</code> or <code>LTE v+d</code>. Choose <code>On demand</code> under <code>Connections → Mobile network → Mobile data</code>. If network priority allows, apps, syncs and messages queued for 15 seconds can start LTE data. <code>Timed sync</code> is off by default. Choose 15 or 30 minutes, 1 hour or 2 hours.</td>
<td align="center"><img src="docs/screens/mobile-data.png" width="138" alt="Mobile data modes"></td>
</tr>
<tr>
<td width="62%"><strong>SIM status, PIN and PUK</strong><br>Refresh SIM information to check the network, provider and remaining attempts where available. Enter the SIM PIN when requested. To unblock the SIM use the carrier’s PUK and confirm a new PIN. Repeated mistakes can permanently block the card.</td>
<td align="center"><img src="docs/screens/sim.png" width="92" alt="SIM status"> <img src="docs/screens/sim-pin.png" width="92" alt="SIM PIN"> <img src="docs/screens/sim-puk.png" width="92" alt="SIM PUK"></td>
</tr>
<tr>
<td width="62%"><strong>Modem diagnostics</strong><br>Open <code>Connections → Mobile network → Advanced → Modem diagnostics</code>. Check the carrier, radio technology, IMS registration and data link. Use the refresh button to update readings and <code>Go to section</code> for details. The screenshot uses simulated data.</td>
<td align="center"><img src="docs/screens/modem-en.png" width="138" alt="Simulated modem diagnostics"></td>
</tr>
<tr>
<td width="62%"><strong>USSD services</strong><br>Enter a carrier-provided code to query a service. Read the reply or cancel the request on the SIM page. Availability depends on your network and modem. SIM Toolkit applications are unsupported.</td>
<td align="center"><img src="docs/screens/ussd.png" width="122" alt="USSD request"> <img src="docs/screens/ussd-reply.png" width="122" alt="USSD response"></td>
</tr>
<tr>
<td width="62%"><strong>Data usage</strong><br>Check PPP bytes received and sent over LTE. Lifetime, current month and resettable totals are separate. <code>Reset counter</code> clears only the resettable figure. The monthly total needs a valid date. Counts exclude Wi-Fi, voice and SMS and can differ from carrier billing.</td>
<td align="center"><img src="docs/screens/data-totals.png" width="122" alt="Received and transmitted bytes"> <img src="docs/screens/data-reset.png" width="122" alt="Confirm partial reset"></td>
</tr>
</table>

</details>

<details>
<summary><strong>11 · LoRa and Reticulum settings</strong></summary>

<table>
<tr>
<td width="62%"><strong>LoRa radio and profile</strong><br>You can leave reception on and disable transmission separately. Check the region, frequency, bandwidth, spreading factor and coding rate. Nodes need compatible parameters. This page shows the radio profile set in the firmware.</td>
<td align="center"><img src="docs/screens/lora.png" width="122" alt="LoRa radio settings"> <img src="docs/screens/lora-profile.png" width="122" alt="Radio profile"></td>
</tr>
<tr>
<td width="62%"><strong>Antenna and power</strong><br>If using SMA, connect an antenna suited to the band before selecting it. Check the antenna, radiated power and airtime allowed in your location before enabling transmission. Values shown are simulator examples.</td>
<td align="center"><img src="docs/screens/lora-power.png" width="122" alt="Transmit power"> <img src="docs/screens/lora-antenna.png" width="122" alt="Antenna choices"></td>
</tr>
<tr>
<td width="62%"><strong>Identity and announces</strong><br>Review the LXMF name and address. Advertise the node every 30 minutes or every one, two or six hours. If you turn periodic announces off, you can still send one manually from the LXMF node panel.</td>
<td align="center"><img src="docs/screens/reticulum.png" width="122" alt="Reticulum settings"> <img src="docs/screens/announce.png" width="122" alt="Announce interval"></td>
</tr>
<tr>
<td width="62%"><strong>TCP transport node</strong><br>Open Connections → Reticulum → Reticulum over IP and enter the host and port supplied by the operator. This link carries Reticulum traffic. To join a room you must also choose an RRC hub. Clear the host field to remove the TCP node.</td>
<td align="center"><img src="docs/screens/reticulum-ip.png" width="122" alt="Reticulum over IP"> <img src="docs/screens/tcp-node.png" width="122" alt="TCP transport details"></td>
</tr>
<tr>
<td width="62%"><strong>Uplink priority</strong><br>Prefer Wi-Fi or LTE and keep the other as a fallback, or restrict traffic to just one. Reticulum uses one IP uplink at a time.</td>
<td align="center"><img src="docs/screens/uplink.png" width="138" alt="Uplink priority"></td>
</tr>
<tr>
<td width="62%"><strong>Propagation node</strong><br>Automatic selection looks for a node that can store LXMF messages while you are unreachable. Check which node was found and tap <code>Sync now</code> to retrieve messages without waiting for a scheduled sync.</td>
<td align="center"><img src="docs/screens/propagation.png" width="138" alt="Propagation sync"></td>
</tr>
<tr>
<td width="62%"><strong>IFAC access codes</strong><br>In Advanced, set the network name and passphrase separately for LoRa and TCP. Match the other nodes on each interface. Leave both fields empty to disable IFAC for that interface.</td>
<td align="center"><img src="docs/screens/ifac-lora.png" width="122" alt="LoRa IFAC"> <img src="docs/screens/ifac-tcp.png" width="122" alt="TCP IFAC"></td>
</tr>
<tr>
<td width="62%"><strong>Stamps and ratchet keys</strong><br>Requiring stamps discards announces and path requests without a valid stamp. Ratchets are required by default, so messages addressed to you must use a ratchet key except over an established link. Some peers may be incompatible.</td>
<td align="center"><img src="docs/screens/reticulum-advanced.png" width="122" alt="Advanced Reticulum options"> <img src="docs/screens/ratchet-help.png" width="122" alt="Stamp and ratchet help"></td>
</tr>
</table>

</details>

<details>
<summary><strong>12 · Notifications, ringtones and vibration</strong></summary>

<table>
<tr>
<td width="62%"><strong>Alerts and SOS</strong><br>Open Notifications to manage calls, messages, rooms and device alerts. The panel also lets you mute audio and choose whether to display message banners. Configured vibration stays active while muted if <code>Energy management → Sound &amp; vibration → Vibration</code> is on.</td>
<td align="center"><img src="docs/screens/alerts.png" width="122" alt="Alerts and SOS"> <img src="docs/screens/notifications.png" width="122" alt="Notification settings"></td>
</tr>
<tr>
<td width="62%"><strong>Previews</strong><br>Under Home &amp; lock screen, hide notifications, show counts or include a text preview. The e-paper display can retain its last image while asleep.</td>
<td align="center"><img src="docs/screens/lock-settings-en.png" width="122" alt="Notifications"> <img src="docs/screens/lock-options-en.png" width="122" alt="Previews"></td>
</tr>
<tr>
<td width="62%"><strong>Per-event profiles</strong><br>Open an event and select silent, sound only, vibration only or both. Use <code>Test</code> to hear and feel how that profile behaves.</td>
<td align="center"><img src="docs/screens/message-alerts.png" width="122" alt="Call and message profiles"> <img src="docs/screens/alert-mode.png" width="122" alt="Alert modes"></td>
</tr>
<tr>
<td width="62%"><strong>SMS, LXMF and BT Chat</strong><br>Give cellular texts, private mesh messages and Bluetooth chat distinct alerts. You can identify a channel from the sound or rhythm even while the screen is locked.</td>
<td align="center"><img src="docs/screens/alert-sms.png" width="92" alt="SMS profile"> <img src="docs/screens/alert-lxmf.png" width="92" alt="LXMF profile"> <img src="docs/screens/alert-bluetooth.png" width="92" alt="BT Chat profile"></td>
</tr>
<tr>
<td width="62%"><strong>RRC room profiles</strong><br>Set a common profile and customize individual rooms after joining. jacceOS stores up to 12 overrides by hub address and room name. Restore the channel default to remove an override.</td>
<td align="center"><img src="docs/screens/room-alerts.png" width="122" alt="Room overrides"> <img src="docs/screens/alert-rrc.png" width="122" alt="RRC profile"></td>
</tr>
<tr>
<td width="62%"><strong>Incoming and missed calls</strong><br>Set a ringtone and a separate missed-call alert. While ringing, press a physical key to silence the alert without answering.</td>
<td align="center"><img src="docs/screens/alert-call.png" width="122" alt="Incoming call profile"> <img src="docs/screens/alert-missed.png" width="122" alt="Missed call profile"></td>
</tr>
<tr>
<td width="62%"><strong>Battery and charging</strong><br>In Device alerts, distinguish a low battery from the start of charging. Leave one silent and assign a vibration or tune to the other.</td>
<td align="center"><img src="docs/screens/device-alerts.png" width="122" alt="Device alert profiles"> <img src="docs/screens/alert-battery.png" width="122" alt="Low battery profile"></td>
</tr>
<tr>
<td width="62%"><strong>Warnings, falls and send failures</strong><br>Customize public warning, possible fall and failed-send alerts. The profile controls how you are notified. Set up fall detection and recipients separately on the Emergency page.</td>
<td align="center"><img src="docs/screens/alert-public.png" width="92" alt="Public warning profile"> <img src="docs/screens/alert-fall.png" width="92" alt="Fall profile"> <img src="docs/screens/alert-failed.png" width="92" alt="Send failure profile"></td>
</tr>
<tr>
<td width="62%"><strong>Cell broadcast warnings</strong><br>When the modem receives a compatible public warning, jacceOS shows the text and message ID even while locked. A call takes priority. Mark the message as read to dismiss it. Reception is not guaranteed.</td>
<td align="center"><img src="docs/screens/cell-broadcast.png" width="138" alt="Simulated cell broadcast"></td>
</tr>
<tr>
<td width="62%"><strong>Built-in ringtones</strong><br>Choose from eleven melodies. Their names reflect the default events, but you can assign any tune to any profile.</td>
<td align="center"><img src="docs/screens/ringtones.png" width="92" alt="Message ringtones"> <img src="docs/screens/ringtones-calls.png" width="92" alt="Call ringtones"> <img src="docs/screens/ringtones-device.png" width="92" alt="Device ringtones"></td>
</tr>
<tr>
<td width="62%"><strong>WAV alerts on microSD</strong><br>Place files in <code>/jacce/ringtones/</code> and select <code>Select WAV from SD</code> in the profile. Use 16-bit little-endian PCM, mono or stereo, at 8 or 16 kHz. The alert uses up to eight seconds. If the file is missing or invalid the built-in tune plays instead.</td>
<td align="center"><img src="docs/screens/call-alerts.png" width="122" alt="Call profiles"> <img src="docs/screens/alert-charging.png" width="122" alt="WAV selector in an alert profile"></td>
</tr>
<tr>
<td width="62%"><strong>Compose a melody</strong><br>Set the tempo in BPM. Use <code>1–7</code> for notes, <code>0</code> for a rest, <code>8/9</code> for length, <code>*</code> for octave, <code>#</code> for a sharp and <code>.</code> for a dotted note. Undo the last step, preview and save up to 24 events in eight seconds.</td>
<td align="center"><img src="docs/screens/melody.png" width="122" alt="Melody editor"> <img src="docs/screens/melody-help.png" width="122" alt="Composer controls"></td>
</tr>
<tr>
<td width="62%"><strong>Vibration patterns</strong><br>Pair one of eleven vibration patterns with your chosen sound or use it alone. Change the rhythm without changing the ringtone.</td>
<td align="center"><img src="docs/screens/vibrations.png" width="92" alt="Message vibration patterns"> <img src="docs/screens/vibrations-calls.png" width="92" alt="Call vibration patterns"> <img src="docs/screens/vibrations-device.png" width="92" alt="Device vibration patterns"></td>
</tr>
<tr>
<td width="62%"><strong>Compose a vibration</strong><br>Alternate pulses and pauses of 60–1,500 milliseconds each. For instance, <code>250,100,250</code> creates two short pulses. Test and save a sequence of up to 24 intervals within eight seconds.</td>
<td align="center"><img src="docs/screens/vibration.png" width="138" alt="Vibration editor"></td>
</tr>
</table>

</details>

<details>
<summary><strong>13 · Locking, privacy and emergencies</strong></summary>

<table>
<tr>
<td width="62%"><strong>Automatic lock</strong><br>In Security &amp; privacy → Screen lock, choose 30 seconds, one minute or five minutes. To lock immediately, use <code>Lock now</code> or BOOT with its default assignment.</td>
<td align="center"><img src="docs/screens/security.png" width="122" alt="Security menu"> <img src="docs/screens/lock-timeout.png" width="122" alt="Lock timeout"></td>
</tr>
<tr>
<td width="62%"><strong>Change the passcode</strong><br>Enter the current passcode, choose a new one and repeat it for confirmation. The device passcode is separate from the SIM PIN.</td>
<td align="center"><img src="docs/screens/screen-lock.png" width="122" alt="Screen lock"> <img src="docs/screens/change-code.png" width="122" alt="Change passcode"></td>
</tr>
<tr>
<td width="62%"><strong>Data protection</strong><br>The lock restricts access to the interface. jacceOS encrypts new phone journal entries on microSD using AES-GCM. This protection does not extend to flash storage, other files or physical access through USB or JTAG.</td>
<td align="center"><img src="docs/screens/lock-now.png" width="122" alt="Lock now"> <img src="docs/screens/screen-lock-help.png" width="122" alt="Screen lock limitations"></td>
</tr>
<tr>
<td width="62%"><strong>Radio silence</strong><br>Blocks new LoRa transmissions, turns off Wi-Fi and requests modem shutdown. A LoRa transmission already in progress may finish. A confirmed emergency call can temporarily reactivate the modem.</td>
<td align="center"><img src="docs/screens/privacy.png" width="122" alt="Privacy controls"> <img src="docs/screens/privacy-help.png" width="122" alt="Radio silence help"></td>
</tr>
<tr>
<td width="62%"><strong>Voice-note microphone</strong><br>Disable new voice-note recordings. This software setting leaves the microphone physically connected. The modem handles the call microphone separately.</td>
<td align="center"><img src="docs/screens/microphone-help.png" width="138" alt="Microphone help"></td>
</tr>
<tr>
<td width="62%"><strong>SOS limitations</strong><br><strong>Keep a working phone available. Never place a test call to 112.</strong> The emergency functions have no end-to-end hardware validation. Network availability, power, coverage and modem state can prevent calls or alert delivery.</td>
<td align="center"><img src="docs/screens/emergency.png" width="122" alt="Emergency settings"> <img src="docs/screens/emergency-help.png" width="122" alt="Emergency control help"></td>
</tr>
<tr>
<td width="62%"><strong>Emergency contact</strong><br>Select a number from Contacts or enter 6–15 digits with an optional leading <code>+</code>. This contact is used by the SOS slider and, if enabled, by fall alert texts. The number stays hidden on the locked screen.</td>
<td align="center"><img src="docs/screens/emergency-contact.png" width="122" alt="Select phone contact"> <img src="docs/screens/emergency-number.png" width="122" alt="Emergency phone number"></td>
</tr>
<tr>
<td width="62%"><strong>LXMF recipient</strong><br>Choose a mesh contact or enter the destination’s 32 hexadecimal digits. The LXMF recipient can differ from the phone contact. Check both addresses before enabling alerts.</td>
<td align="center"><img src="docs/screens/emergency-peer.png" width="122" alt="Select mesh contact"> <img src="docs/screens/emergency-destination.png" width="122" alt="LXMF recipient"></td>
</tr>
<tr>
<td width="62%"><strong>Emergency panel</strong><br>Press BOOT five times quickly, even while locked. Opening the panel alone places no call. Separate sliders let you call the SOS contact, request 112 or power off. Each action requires a full swipe.</td>
<td align="center"><img src="docs/screens/sos.png" width="138" alt="Emergency sliders"></td>
</tr>
<tr>
<td width="62%"><strong>Emergency call</strong><br>The confirmation screen reminds you to use 112 only in a real emergency. The call uses the cellular modem with controls for mute, volume and hang-up. These images show a simulation. If the device fails, use another phone immediately.</td>
<td align="center"><img src="docs/screens/sos-confirm.png" width="122" alt="Simulated emergency confirmation"> <img src="docs/screens/emergency-call.png" width="122" alt="Simulated emergency call"></td>
</tr>
<tr>
<td width="62%"><strong>Fall detection</strong><br>Set at least one recipient and choose SMS, LXMF or both. The sensor looks for reduced acceleration followed by impact and stillness. It can miss a fall or trigger when the device is dropped. It is not a medical device.</td>
<td align="center"><img src="docs/screens/fall-alerts.png" width="138" alt="Fall alert options"></td>
</tr>
<tr>
<td width="62%"><strong>Cancel a false alarm</strong><br>You have ten seconds to cancel using the slider. jacceOS then attempts to notify the selected recipients, respecting radio silence. The last GPS fix and its UTC timestamp may be stale or missing. <strong>Fall detection never automatically calls 112.</strong></td>
<td align="center"><img src="docs/screens/fall-countdown.png" width="138" alt="Fall alert countdown"></td>
</tr>
</table>

</details>

## From Pescara to the Apennines

[Metro Olografix](https://olografix.org/) is a hacker association founded in Pescara, Italy, in 1994. Back then, exchanging messages could mean dialling into a bulletin board run by someone in your town. Today, putting a radio node on a rooftop can connect people on opposite sides of a valley.

[Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) carries that tradition forward. Its aim is to help communities stay in touch where coverage is poor or existing networks fail. The association has been experimenting with 868 MHz LoRa links around Pescara and Chieti, along the Adriatic coast and inland towards L’Aquila. Its Meshtastic and [Reticulum](https://reticulum.network/) networks use distinct protocols, even when they share the same radio technology.

Michelangelo developed [Bothy](https://github.com/Metro-Olografix/bothy), the basis of jacce, on this Reticulum network. The technical foundations come from [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) and Mark Qvist’s reference implementations of Reticulum and [LXMF](https://github.com/markqvist/LXMF). Over LoRa you can reach another compatible node without a mobile provider whenever a radio path exists. On Wi-Fi or LTE, you can join the same network over TCP. Group conversations need a reachable RRC service such as [rrcd](https://github.com/Metro-Olografix/rrcd).

## From a bothy to a jacce

A Scottish *bothy* is a simple shelter in the hills, often a stone building once used by shepherds or estate workers. Many are now left unlocked for walkers to use free of charge. Most have no electricity or running water. Travellers get a roof over their heads and leave the place ready for the next person. That custom inspired the name Bothy.

On the high summer pastures of Abruzzo, shepherds needed somewhere to gather their flocks at night, sleep and process milk. A *stazzo* could include a sheepfold and a hut built from local stone. These places came back to life each grazing season as the flocks moved between winter and summer pastures.

**jacce** draws on the word *iaccë*, recorded in the dialect of Scanno, in the province of L’Aquila, with the meaning of *stazzo*. It survives in the place names *Iaccë dë lla Rjéië* and *Iaccë dë lla Sparvèra*. The j in the project name stands for the initial sound of the English word *yes*. A *jacce* can refer to the whole pastoral site, including the enclosure. What links it to a Scottish bothy is the idea of a stopping place in the mountains, built with local resources and sustained by the work of those who came before.

**Further reading** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, entries 78 and 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

## Build

On Linux x86-64, including under WSL, install Python 3.12 with `venv` and `pip`, a C/C++ toolchain, Git, Bash, curl and coreutils. Keep work directories outside the repository. The first command retrieves the Bosch firmware. The second verifies downloads, sets up the toolchain and builds for ESP32-S3.

```bash
bash scripts/fetch-bhi260ap.sh
python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

The merged image is at `../jacce-build/jacce-0.5b-14-T-Deck-MAX-full.bin` and the application at `../jacce-build/build/jacce.bin`. Reuse the dependency directory with a fresh build directory. The [protocol core](protocol/) includes the Xtensa library and its source. To rebuild with the [specified toolchain](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), run `bash scripts/fetch-core-sources.sh` followed by `bash protocol/build-xtensa-jacce.sh` with Cargo dependencies cached.

To stage the USB page with the verified firmware and local libraries, run `python3 scripts/prepare-web.py ../jacce-web` with a new destination directory. Serve that directory over HTTPS.

### Simulator and tests

Install CMake, a C++17 compiler, zlib, Python, Pillow and NumPy. Use Node.js 22 for the USB configurator tests. The headless simulator runs the firmware UI with sample data. For an interactive window install SDL2 and configure with `-DJACCE_HEADLESS_ONLY=OFF`.

```bash
python3 scripts/verify-release.py
python3 tests/test_max_target.py
node --test tests/usb_web/serial.test.cjs tests/usb_web/installer.test.mjs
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

## License and credits

The jacce project retains the [Reticulum License](LICENSE) from [Bothy](https://github.com/Metro-Olografix/bothy). The full terms include the Ratspeak LLC copyright and require preservation of the notices. They exclude use in systems designed to deliberately harm people and in creating datasets for AI, machine learning or language model training. See [NOTICE](NOTICE) and [third-party licenses](THIRD_PARTY_NOTICES.md).

Thank you to [Michelangelo (@michelangelomo)](https://github.com/michelangelomo) for creating Bothy and sharing its source. Thanks to the people at Metro Olografix and Abruzzo Off-Grid who host nodes, install antennas and test links in the field, to Mark Qvist for Reticulum and LXMF, and to Ratspeak for the handheld software.
