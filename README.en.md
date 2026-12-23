[Italiano](README.md) · [**English**](README.en.md) · [Español](README.es.md) &nbsp; · &nbsp; [Illustrated guide](#illustrated-guide) · [USB installation and setup](#update-over-usb) · [Download jacceOS](#download-jacceos) · [Build](#build)

![jacceOS 0.5c for T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5c.svg)

# jacce · jacceOS 0.5c

**jacce** is an independent fork of [Bothy](https://github.com/Metro-Olografix/bothy) for the **LILYGO T-Deck MAX**. Its operating system, **jacceOS**, lets you exchange messages and voice notes over Reticulum and LXMF, join RRC rooms and use calls, SMS and LTE data with the A7682E modem. Type on the physical keyboard or the e-paper touchscreen. The interface supports English, Italian and Spanish.

> [!CAUTION]
> **Do not rely on jacceOS as your only way to get help in an emergency.** Keep a working phone within reach. Emergency calls and SOS alerts have not been tested end to end on physical hardware. Storage mode suspends phone service. **Never place a test call to [112](https://digital-strategy.ec.europa.eu/en/policies/112).**

[![Install and configure jacce via USB](web/configure-en.svg)](https://shapeless-knt.github.io/jacce/#en)

[What’s new in 0.5c](release/NOTES.md#english) · [Read the guide on one page](docs/guide.en.md)

| Startup | Home | RRC rooms | About |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/en/boot.png" width="174" alt="Startup"> | <img src="docs/screens/en/home.png" width="174" alt="Home"> | <img src="docs/screens/en/ux-rooms.png" width="174" alt="RRC rooms"> | <img src="docs/screens/en/about.png" width="174" alt="About"> |

## First steps with 0.5c

| What would you like to do? | On the T-Deck MAX |
| :--- | :--- |
| [Update](#update-over-usb) | To update a compatible MAX choose **App** at `0x10000`. Check the partition layout and back up first. |
| [Install](#download-jacceos) | For first installation use **Full** at `0x0`. It overwrites NVS settings and the app. Make a full backup before writing. |
| [USB](https://shapeless-knt.github.io/jacce/#en) | Locking ends browser setup. Your chosen USB mode stays active until you unplug the cable or the port loses power. |
| [RRC](docs/guide.en.md#4-rrc-rooms-and-nearby-chat) | Use the down arrow to jump to the latest message and mark everything up to it as read in that room. Registration replies stay in **More → Hub replies**. Reconnecting adds no local history notices to the chat. |

**BitchX · IRC** &nbsp; / &nbsp; **BitchR · RRC** &nbsp; · &nbsp; Two keyboard clients. See chapter 4 for your first commands.

## From Pescara to the Apennines

[Metro Olografix](https://olografix.org/) is a hacker association founded in Pescara, Italy, in 1994. Back then, exchanging messages could mean dialling into a bulletin board run by someone in your town. Today, putting a radio node on a rooftop can connect people on opposite sides of a valley.

[Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) carries that tradition forward. Its aim is to help communities stay in touch where coverage is poor or existing networks fail. The association has been experimenting with 868 MHz LoRa links around Pescara and Chieti, along the Adriatic coast and inland towards L’Aquila. Its Meshtastic and [Reticulum](https://reticulum.network/) networks use distinct protocols, even when they share the same radio technology.

Michelangelo developed [Bothy](https://github.com/Metro-Olografix/bothy), the basis of jacce, on this Reticulum network. The technical foundations come from [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) and Mark Qvist’s reference implementations of Reticulum and [LXMF](https://github.com/markqvist/LXMF). Over LoRa you can reach another compatible node without a mobile provider whenever a radio path exists. On Wi-Fi or LTE, you can join the same network over TCP. Group conversations need a reachable RRC service such as [rrcd](https://github.com/Metro-Olografix/rrcd).

## From a bothy to a jacce

A Scottish *bothy* is a simple shelter in the hills, often a stone building once used by shepherds or estate workers. Many are now left unlocked for walkers to use free of charge. Most have no electricity or running water. Travellers get a roof over their heads and leave the place ready for the next person. That custom inspired the name Bothy.

On the high summer pastures of Abruzzo, shepherds needed somewhere to gather their flocks at night, sleep and process milk. A *stazzo* could include a sheepfold and a hut built from local stone. These places came back to life each grazing season as the flocks moved between winter and summer pastures.

**jacce** draws on the word *iaccë*, recorded in the dialect of Scanno, in the province of L’Aquila, with the meaning of *stazzo*. It survives in the place names *Iaccë dë lla Rjéië* and *Iaccë dë lla Sparvèra*. The j in the project name stands for the initial sound of the English word *yes*. A *jacce* can refer to the whole pastoral site, including the enclosure. What links it to a Scottish bothy is the idea of a stopping place in the mountains, built with local resources and sustained by the work of those who came before.

**Further reading** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, entries 78 and 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

## Getting started

On first boot, create your passcode. Tap **Open apps** on the Home screen. Tap the status bar to choose which radios to use.

At a mountain hut with neither Wi-Fi nor cellular coverage, you can still join an RRC room if there’s a LoRa path to its hub. Once you have Wi-Fi or LTE again, jacceOS tries to reach the same hub through your configured TCP node. You can read saved messages while it reconnects.

| Task | Where to start |
| --- | --- |
| [First steps](docs/guide.en.md#1-first-unlock-home-and-keyboards) | Create a passcode. There is no factory PIN. |
| [Calls and SMS](docs/guide.en.md#lte-in-quick-controls) | Tap the status bar and choose **LTE voice** or **LTE v+d**. |
| [Direct messages](docs/guide.en.md#3-private-messages-and-the-lxmf-node) | Open **Messaging → LoRa → LXMF Direct**. |
| [RRC rooms](docs/guide.en.md#connecting-to-rrc-chat) | Open **Messaging → LoRa → RRC Chat**, select a hub and join a room. |
| [Battery life](docs/guide.en.md#power-profiles) | Select **Settings → Energy management → Power profile → Maximum savings**. |

## Illustrated guide

Expand a chapter to read it here, or [open the full guide with its contents](docs/guide.en.md) to search across all sections.

[First boot](docs/guide.en.md#starting-jacceos) · [SMS and calls](docs/guide.en.md#sms-history) · [LXMF](docs/guide.en.md#lxmf-direct) · [RRC Chat](docs/guide.en.md#connecting-to-rrc-chat) · [Battery life](docs/guide.en.md#power-profiles) · [LTE](docs/guide.en.md#lte-in-quick-controls) · [Emergencies](docs/guide.en.md#sos-limitations)

The images come from the simulator and use sample data. Select an image to enlarge it. A few labels have been translated for the guide and may differ slightly from the installed version.

<!-- guide:start -->

### Communication

<details>
<summary><strong>01 · First unlock, Home and keyboards</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#1-first-unlock-home-and-keyboards)

[Help and languages](docs/guide.en.md#help-and-languages) · [Starting jacceOS](docs/guide.en.md#starting-jacceos) · [Home and shortcuts](docs/guide.en.md#home-and-shortcuts) · [Physical and touch keyboards](docs/guide.en.md#physical-and-touch-keyboards)

#### Help and languages

Choose English, Italian or Spanish in **Settings → Language**. Tap **?** on a screen or **Help** in a selection menu. Look under **Advanced** for less common options. The [USB configurator](https://shapeless-knt.github.io/jacce/#en) also supports all three languages.

#### Starting jacceOS

Power on the T-Deck MAX and wait for the lock screen. Create a personal passcode on first use. You will need it to reach Home after each restart.

<img src="docs/screens/en/boot.png" width="202" alt="jacceOS boot">

**Create a passcode**

On first use, choose a six-digit PIN or a longer passphrase. Use 6–64 printable ASCII characters with at least two distinct characters and no leading or trailing spaces. There is no factory PIN.

<img src="docs/screens/en/enroll.png" width="202" alt="Create a passcode">

**Lock screen**

Check the time, date, battery and radio status without opening an app. Tap `Unlock` to enter your code or `Sleep` to leave only the wallpaper and wake prompt on the display.

<img src="docs/screens/en/lockscreen.png" width="202" alt="Lock screen"> <img src="docs/screens/en/lock-pin.png" width="202" alt="Unlock with PIN">

**From a notification to the chat**

With counts only, the name and message stay private. Text previews show one line of an SMS or LXMF message. Tap the card and enter your PIN to open the message.

<img src="docs/screens/en/lock-count.png" width="196" alt="Counts only"> <img src="docs/screens/en/lock-lxmf.png" width="196" alt="LXMF preview">

**Unlocking**

Switch between the number pad and the full keyboard using the bottom button. You can also type on the physical keys. The emergency control stays available while locked.

<img src="docs/screens/en/unlock-keyboard.png" width="196" alt="Unlock with passphrase"> <img src="docs/screens/en/unlock.png" width="196" alt="PIN pad">

**Checking your code**

The first unlock after a restart may take a few seconds. Failed attempts increase the delay up to five minutes. Restarting preserves the failure count.

<img src="docs/screens/en/unlock-check.png" width="202" alt="Checking the passcode">

#### Home and shortcuts

Unlock the device and tap **Open apps** on the Home screen. In **Applications**, tap an icon or press its boxed letter. Use `M` for Messaging, `U` for Utilities or `S` for Settings. The top-left arrow takes you back one level.

<img src="docs/screens/en/home.png" width="196" alt="Home screen"> <img src="docs/screens/en/apps.png" width="196" alt="Applications and shortcuts">

**Quick controls**

Tap the status bar for the LTE modem, Wi-Fi, LoRa, GNSS, Bluetooth, audio, keyboard lighting and inversion. Each tap on LTE changes the mode. The SD icon shows card status. Adjust local playback from 0 to 100% and the frontlight from 0 to 3. Calls have a separate volume control.

<img src="docs/screens/en/quick-controls.png" width="202" alt="Quick controls">

**Display inversion**

Use `Invert` to swap black and white across the e-paper display. The change applies to the boot screen, PIN pad and games too.

<img src="docs/screens/en/inverted.png" width="202" alt="Inverted display">

#### Physical and touch keyboards

The on-screen keyboard keeps the active field in view. On the physical keyboard, use `Shift` for capitals and `SYM` or `Alt` for printed symbols. Tap a modifier once or hold it down. Press `SYM + MIC` to type zero.

<img src="docs/screens/en/keyboard.png" width="196" alt="Touch keyboard"> <img src="docs/screens/en/keyboard-shift.png" width="196" alt="Uppercase keyboard">

**Numbers, punctuation and symbols**

Tap `123` for numbers and punctuation. Step through the symbol pages for brackets, currency signs and fractions. The arrows move the cursor without closing the keyboard.

<img src="docs/screens/en/keyboard-numbers.png" width="182" alt="Numbers and punctuation"> <img src="docs/screens/en/keyboard-symbols.png" width="182" alt="Symbol keyboard"> <img src="docs/screens/en/keyboard-more.png" width="182" alt="More symbols">

**Accented letters**

The accented-letter pages include capital letters. Hide the keyboard when you finish typing to review the form before saving.

<img src="docs/screens/en/keyboard-accents.png" width="196" alt="Accents"> <img src="docs/screens/en/keyboard-capitals.png" width="196" alt="Uppercase accents">

</details>

<details>
<summary><strong>02 · Phone, contacts and SMS</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#2-phone-contacts-and-sms)

[SMS history](docs/guide.en.md#sms-history) · [Speakerphone calls](docs/guide.en.md#speakerphone-calls) · [Shared address book](docs/guide.en.md#shared-address-book) · [Start an SMS](docs/guide.en.md#start-an-sms)

#### SMS history

Open **Messaging → SMS** and choose a conversation. The MAX searches internal storage and the microSD for received and sent texts, including older pages. For new texts, the MAX remembers what you’ve read across restarts. Older texts without a read status appear as read. You need the original files and their keys to read them. The MAX cannot recover deleted texts or messages it never saved.

#### Speakerphone calls

Enter a number with its country code and tap `Call`. For ordinary calls, select `LTE voice` or `LTE v+d`. You need a compatible SIM and registration on your carrier’s network.

<img src="docs/screens/en/phone.png" width="202" alt="Phone dial pad">

**Recent calls**

Open `Recent` to see incoming, outgoing and missed calls. Each entry shows a time or day and the duration when available. Tap an entry to put the number back on the dial pad.

<img src="docs/screens/en/recent-calls.png" width="202" alt="Call history">

**Answering and voicemail**

Saved numbers appear with their contact names. Answer, decline or choose `Voicemail`. The voicemail action declines the call and relies on your carrier’s forwarding on busy.

<img src="docs/screens/en/incoming-call.png" width="202" alt="Incoming call">

**During a call**

Check the contact or number and elapsed call time. Use `Mute` to silence the microphone, the volume buttons to adjust the speakerphone and `Hang up` to end the call.

<img src="docs/screens/en/active-call.png" width="202" alt="In-call controls">

**DTMF tones**

During a call, tap `Keys` to respond to automated voice menus. The keypad sends digits, star and hash tones. Hide it to return to the call controls.

<img src="docs/screens/en/dtmf.png" width="202" alt="DTMF keypad">

#### Shared address book

Choose `Add` and enter a name with at least one way to reach the person. Save a phone number, a 32-digit hexadecimal LXMF address or both. This lets you keep a mesh address alongside a cellular number.

<img src="docs/screens/en/contacts.png" width="196" alt="Address book"> <img src="docs/screens/en/new-contact.png" width="196" alt="Add a contact">

**Contact card**

Use the buttons beside each address to call, send an SMS or open an LXMF conversation. Tap `Edit` to correct the name, phone number or mesh destination.

<img src="docs/screens/en/contact.png" width="202" alt="Contact details">

**Pick a channel**

In Messaging, `X` opens SMS and `R` opens the LoRa menu for LXMF and RRC. BT Chat and ESP-NOW are for nearby devices. Each channel has different requirements and delivery behavior.

<img src="docs/screens/en/messaging.png" width="202" alt="Messaging menu">

#### Start an SMS

Select a thread to continue from the latest message or tap `New`. You can type a number or choose a saved contact. Your carrier can read ordinary SMS messages.

<img src="docs/screens/en/sms.png" width="196" alt="SMS inbox"> <img src="docs/screens/en/sms-new.png" width="196" alt="New text message">

**SMS length and billing units**

The counter accounts for GSM-7 or UCS-2 encoding. Some characters reduce the space per segment. jacceOS asks before sending a multipart text and allows up to eight segments per send.

<img src="docs/screens/en/sms-thread.png" width="202" alt="SMS thread">

**From a message to Contacts**

Open `Info` to check the sender. You can call the number, open an existing contact or save a new sender under a familiar name.

<img src="docs/screens/en/sms-info.png" width="196" alt="Sender details"> <img src="docs/screens/en/sms-add.png" width="196" alt="Save sender">

</details>

<details>
<summary><strong>03 · Private messages and the LXMF node</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#3-private-messages-and-the-lxmf-node)

**Messaging → LoRa**

Open direct messages, RRC rooms and the node panel here. Reticulum can use LoRa without a SIM or Internet, or a configured IP connection. A route to the destination is needed over the chosen network.

<img src="docs/screens/en/lora-messages.png" width="202" alt="LoRa messaging menu"> <img src="docs/screens/en/ux-lora.png" width="202" alt="LoRa conversations">

**LXMF name**

Choose the name to include in LXMF announces or leave it blank to use the device name. Verify a contact by comparing the full address through a trusted channel.

<img src="docs/screens/en/lxmf-name.png" width="202" alt="LXMF name">

#### LXMF Direct

Threads show the sender, time, a preview and unread messages. Open **LXMF node** to check network status and tap **Announce** to advertise your destination on the active interfaces.

<img src="docs/screens/en/lxmf.png" width="202" alt="LXMF inbox">

**Choose a recipient**

Tap `New` to browse both your contacts and nodes heard on the mesh. Short addresses help distinguish identical names. The hop count shows how many steps a route takes.

<img src="docs/screens/en/lxmf-new.png" width="196" alt="New LXMF message"> <img src="docs/screens/en/lxmf-heard.png" width="196" alt="Heard destinations">

**Conversation and delivery**

Enter text and tap the arrow to send. Each bubble shows a time and available transport or delivery details. Queued messages wait for an available route when connectivity drops.

<img src="docs/screens/en/lxmf-thread.png" width="202" alt="LXMF thread">

**LXMF voice notes**

Use the audio icon beside the text field or the `MIC` key to record up to 15 seconds. jacceOS compresses the audio with Codec2. Send or discard the clip. Tap an incoming voice note to play it. Each clip travels as a message with no live call.

<img src="docs/screens/en/keyboard-chat.png" width="196" alt="Voice note button beside the text field"> <img src="docs/screens/en/lxmf-voice.png" width="196" alt="Voice note ready to send">

**Address and privacy**

Open `Info` to see the full LXMF address and save it to Contacts. Reticulum encrypts the content end to end. An available propagation node can hold the encrypted message for an offline recipient.

<img src="docs/screens/en/lxmf-info.png" width="196" alt="LXMF destination details"> <img src="docs/screens/en/lxmf-add.png" width="196" alt="Save a mesh contact">

#### Node dashboard

Check the last announce, interfaces and propagation sync. Send a fresh announce, request a sync and check the number of heard nodes and known paths.

<img src="docs/screens/en/lxmf-node.png" width="202" alt="LXMF node">

**Heard nodes**

See the age and hop count of each announce, plus received power in dBm and signal-to-noise ratio when available. `PN` marks a propagation node. Tap a destination to inspect or save it.

<img src="docs/screens/en/lxmf-peers.png" width="202" alt="Heard nodes">

**Network interfaces**

Read the frequency, bandwidth and radio state. Check Wi-Fi, LTE and the TCP node together to see whether Reticulum has an IP route as well as a radio link.

<img src="docs/screens/en/interfaces.png" width="202" alt="Network interfaces">

</details>

<details>
<summary><strong>04 · RRC rooms and nearby chat</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#4-rrc-rooms-and-nearby-chat)

[Connecting to RRC Chat](docs/guide.en.md#connecting-to-rrc-chat) · [Hub commands and replies](docs/guide.en.md#hub-commands-and-replies) · [Pick up where you left off](docs/guide.en.md#pick-up-where-you-left-off) · [Discover an RRC hub](docs/guide.en.md#discover-an-rrc-hub) · [Bluetooth Low Energy](docs/guide.en.md#bluetooth-low-energy) · [Join ESP-NOW](docs/guide.en.md#join-esp-now)

#### Connecting to RRC Chat

1. Open **Messaging → LoRa → RRC Chat**. Choose an announced hub or enter the 32-digit hexadecimal RRC service destination supplied by the operator. For TCP, also set the host and port under **Connections → Reticulum → Reticulum over IP**.
2. Join the rooms you want to follow. By default, the MAX looks for the saved service over Wi-Fi, then LTE, then LoRa. It respects your enabled radios, IP priority, disabled mobile data and radio silence.
3. After a restart or an interruption, the MAX tries to reconnect and rejoins saved rooms when possible. The power profile affects the delay between attempts. Delivery requires a working route to a reachable service.

**Leave** removes one room from automatic recovery. **Disconnect** suspends recovery for the entire session. An RRC session over TCP can keep LTE data active while the screen is locked, even in **On demand** mode.

#### Hub commands and replies

In **Messaging → LoRa → RRC Chat**, open a room and choose **More → Commands**, or type `/help` and press Enter. Choose `/who` to ask the hub who’s in the room.

<img src="docs/screens/en/commands-menu.png" width="196" alt="RRC room command menu"> <img src="docs/screens/en/commands-who.png" width="196" alt="Hub reply to the /who request">

Open **More → Hub replies** to scroll through each part of the reply and read any errors. The hub may restrict `/who` to operators. **Known members** lists people your MAX has seen in the room. They may have left since then.

#### Pick up where you left off

In **Messaging → LoRa**, separate counts show how many unread messages you have in **LXMF Direct** and **RRC Chat**. Open **RRC Chat** and choose a room with a number next to its name. The **Unread** marker shows where to start reading.

<img src="docs/screens/en/lora-messages.png" width="182" alt="LoRa menu with separate LXMF and RRC counts"> <img src="docs/screens/en/ux-rooms.png" width="182" alt="Room list with unread counts"> <img src="docs/screens/en/ux-room.png" width="182" alt="Room history with the Unread marker">

The MAX opens saved messages from internal storage even while reconnecting. The count drops as messages come into view on the unlocked screen. If you skip a page, the messages you skipped stay unread. Use the down arrow to jump to the latest message and mark everything up to it as read in that room. Registration replies stay in **More → Hub replies**. Reconnecting adds no local history notices to the chat.

Tap **Older messages** at the top or **Newer messages** at the bottom to change pages. If you see **History unavailable**, tap **Try again**. Room history shows what the MAX received and saved. Messages sent during an outage may be missing.

Use the same paging controls for **SMS** and **LXMF Direct**. For a long LXMF message, tap **Full message**, then **Next part** or **Previous part**.

#### Discover an RRC hub

Choose a hub announced on the mesh. The list shows transport, hop count and saved hubs. Tap an entry to connect, bookmark it or forget it.

<img src="docs/screens/en/rrc-usb.png" width="202" alt="RRC hubs">

**Connect by address**

If the hub is missing, ask its operator for the RRC service destination, a 32-digit hexadecimal value. Set the TCP transport host and port separately under Reticulum over IP.

<img src="docs/screens/en/rrc-usb-address.png" width="202" alt="RRC service address">

**Nickname and connection**

Set the name people will see in the room. Use the hub panel to change destinations or disconnect. Disconnecting leaves all rooms until you connect again.

<img src="docs/screens/en/rrc-hub.png" width="196" alt="Hub selection"> <img src="docs/screens/en/rrc-nickname.png" width="196" alt="RRC nickname">

**Room directory**

Once connected, refresh `All rooms` to ask the hub for its directory. Your rooms show conversations and unread counts. Assume other members and the hub operator can read anything you post.

<img src="docs/screens/en/rrc-rooms.png" width="196" alt="Room directory"> <img src="docs/screens/en/rrc-connected.png" width="196" alt="Connected RRC hub">

**Join, write and leave**

You can join by name even without a directory. The hub may create a room for an unknown name. Keep messages within its byte limit. Leaving keeps your local messages. Clearing them locally leaves other people’s copies intact.

<img src="docs/screens/en/rrc-join.png" width="196" alt="Join by name"> <img src="docs/screens/en/rrc-chat.png" width="196" alt="Conversation in #rrc">

#### Bluetooth Low Energy

Connections contains the BLE switch and a shortcut to BT Chat. The radio is used for data exchange. Bluetooth headphones and microphones are unsupported.

<img src="docs/screens/en/bluetooth.png" width="202" alt="BLE settings">

**Experimental BT Chat**

The interface provides a custom name, nearby discovery and six-digit numeric comparison. Only accept pairing when both codes match. Leaving or locking ends the session.

<img src="docs/screens/en/bluetooth-chat.png" width="196" alt="Bluetooth discovery"> <img src="docs/screens/en/bluetooth-name.png" width="196" alt="Bluetooth name">

**BLE pairing and files**

The simulator shows pairing, chat and file selection. The protocol is designed for two devices, messages of up to 120 bytes depending on the link, and files of up to 4 KiB. Card folders are `/jacce/bt-outbox/` for sending and `/jacce/bt-inbox/` for accepted files.

<img src="docs/screens/en/bluetooth-pair.png" width="182" alt="Bluetooth pairing code"> <img src="docs/screens/en/bluetooth-conversation.png" width="182" alt="Simulated Bluetooth conversation"> <img src="docs/screens/en/bluetooth-files.png" width="182" alt="Bluetooth file picker">

#### Join ESP-NOW

Enable Wi-Fi on compatible devices using the same radio channel. Pick a name and enter the same random 128-bit key as 32 hexadecimal digits. The room works without Internet access.

<img src="docs/screens/en/esp-now.png" width="182" alt="Enable Wi-Fi for ESP-NOW"> <img src="docs/screens/en/esp-now-name.png" width="182" alt="ESP-NOW display name"> <img src="docs/screens/en/esp-now-key.png" width="182" alt="ESP-NOW room key">

**ESP-NOW room**

Send up to 160 bytes per message. Anyone with the room key can post under any name. The room keeps up to 12 lines in memory and clears them when you leave. There is no forwarding between nodes or delivery receipt.

<img src="docs/screens/en/esp-now-chat.png" width="202" alt="Encrypted ESP-NOW room">

#### BitchX · IRC   /   BitchR · RRC

Open **BitchX** for IRC. Use `/server +irc.example.org 6697 fox` for TLS. Substitute your server and nickname, then enter a channel with `/join #radio`. Type `/help` to explore commands.

For RRC, open **BitchR** and pick a hub and room. Use `/window 1` to return to the hub and `/queue` to check pending messages.

| BitchX · IRC | IRC command | BitchR · RRC | RRC room |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/en/bitchx.png" width="174" alt="BitchX · IRC"> | <img src="docs/screens/en/bitchx-input.png" width="174" alt="IRC command"> | <img src="docs/screens/en/bitchr.png" width="174" alt="BitchR · RRC"> | <img src="docs/screens/en/bitchr-chat.png" width="174" alt="RRC room"> |

</details>

### Apps and tools

<details>
<summary><strong>05 · Utilities, alarms and planner</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#5-utilities-alarms-and-planner)

[Eight independent alarms](docs/guide.en.md#eight-independent-alarms) · [Navigate the calendar](docs/guide.en.md#navigate-the-calendar) · [Text notes](docs/guide.en.md#text-notes)

**Utilities**

Press `U` on Home. The grid contains the calculator, planner, notes, maps, feed reader and alarm. The letters beside the icons work inside this menu too.

<img src="docs/screens/en/utilities.png" width="202" alt="Utilities menu">

#### Eight independent alarms

Check the date, local time and time zone before saving an alarm. Set the hour and minute, choose once or daily, then pick one of three built-in tunes. Tap a saved alarm to edit, disable or delete it.

<img src="docs/screens/en/alarms.png" width="196" alt="Alarm list"> <img src="docs/screens/en/alarm.png" width="196" alt="Alarm settings">

**Alarm sound from microSD**

Open `Ringtone` → `Audio file` and select an MP3 or compatible PCM WAV on the microSD. Choose a fallback tone in case the card is missing or the track cannot play.

<img src="docs/screens/en/alarm-file.png" width="182" alt="Missing microSD card"> <img src="docs/screens/en/alarm-audio.png" width="182" alt="Choose alarm audio"> <img src="docs/screens/en/alarm-custom.png" width="182" alt="Custom sound with fallback">

**Snooze and stop**

Snooze for nine minutes or stop the alarm. Even while locked or asleep, it can interrupt playback, recording and SSH, override mute and temporarily raise volume to at least 75%. It vibrates during calls if vibration is enabled. It cannot ring when powered off. Test wake-up on your device first.

<img src="docs/screens/en/alarm-ringing.png" width="202" alt="Snooze and stop">

**Scientific calculator**

Enter an expression with parentheses and powers. Open `SCI` for roots, logarithms, constants and trigonometry. Switch between degrees and radians with `DEG` or `RAD`. In degrees, `sin(30)+2^3` gives 8.5.

<img src="docs/screens/en/calculator.png" width="196" alt="Calculator"> <img src="docs/screens/en/calculator-expression.png" width="196" alt="Scientific expression">

#### Navigate the calendar

Weeks start on Monday. Use the arrows to change the month and `-1 year` or `+1 year` to change the year. Tap the month heading to jump to a specific month and year, or `Today` to return to the current date.

<img src="docs/screens/en/calendar.png" width="196" alt="Calendar grid"> <img src="docs/screens/en/calendar-jump.png" width="196" alt="Jump to date">

**Link an event to a task**

Tap a day to save one local event of up to 96 characters for that date. Check `Also show in Tasks` to put the dated entry on your task list. Completing it updates the same calendar event without creating a duplicate.

<img src="docs/screens/en/calendar-event.png" width="196" alt="Event and task checkbox"> <img src="docs/screens/en/calendar-tasks.png" width="196" alt="Linked task">

**Standalone tasks**

In Tasks, tap `New` to add an item without a deadline. Save up to 64 tasks of 120 characters each. Check the box to mark a task complete. Tap the text to open the editor, where you can change the task or tap `Delete`.

<img src="docs/screens/en/task-editor.png" width="196" alt="New task"> <img src="docs/screens/en/task-list.png" width="196" alt="Standalone task">

#### Text notes

Save up to 64 local notes of 120 characters each. Tap a note to edit it. Open `Voice notes` at the top of the list to record or play a clip.

<img src="docs/screens/en/notes.png" width="196" alt="Notes list"> <img src="docs/screens/en/note-editor.png" width="196" alt="Note editor">

**Local recordings**

Insert a microSD card, allow microphone access and tap `Record`. Each clip lasts up to five minutes and is saved as 8 kHz mono PCM WAV in `/Voice/`. Play existing clips even with recording disabled. The recorder keeps local clips separate from LXMF messages.

<img src="docs/screens/en/voice-notes.png" width="196" alt="Voice recorder"> <img src="docs/screens/en/voice-notes-sd.png" width="196" alt="Recording requires microSD">

</details>

<details>
<summary><strong>06 · Maps, feeds, music and reading</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#6-maps-feeds-music-and-reading)

[Offline maps](docs/guide.en.md#offline-maps) · [Media](docs/guide.en.md#media) · [Library](docs/guide.en.md#library)

**Local position**

In Utilities → Navigation, turn on `GNSS`, then `Local GPS` for this session. Latitude and longitude appear once the receiver has a fix. You can view maps on the microSD without satellite reception.

<img src="docs/screens/en/navigation.png" width="196" alt="Local GPS switch"> <img src="docs/screens/en/gps.png" width="196" alt="GPS coordinates">

#### Offline maps

Open a monochrome P4 PBM map up to 224 × 240 pixels. To plot a fix, use a north-up equirectangular map. Place `map.pbm.bounds` next to `map.pbm` with four space-separated values in decimal degrees, ordered west, south, east, north.

<img src="docs/screens/en/map.png" width="196" alt="Offline PBM map"> <img src="docs/screens/en/gps-map.png" width="196" alt="Simulated position marker">

**RSS and Atom reader**

Save a direct feed URL as a favorite. Tap the feed to fetch updates over Wi-Fi or LTE. Choose a headline to read its summary and link. The reader handles up to 16 favorites and 32 entries per feed.

<img src="docs/screens/en/rss.png" width="196" alt="RSS and Atom reader"> <img src="docs/screens/en/rss-add.png" width="196" alt="Add a feed">

#### Media

Press `E` on Home. In the Media menu use `P` for the microSD player, `S` for streaming or `L` for the library. Only streaming needs an IP connection.

<img src="docs/screens/en/media.png" width="202" alt="Media menu">

**Local player**

Browse folders, open a track and tap `Play`. The player supports MP3 and 16-bit PCM WAV, mono or stereo, from 8 to 48 kHz. Stop playback on the same screen.

<img src="docs/screens/en/player.png" width="196" alt="Music browser"> <img src="docs/screens/en/playback.png" width="196" alt="Local playback">

**Internet radio**

Save a direct HTTP or HTTPS URL for an MP3 stream. If a link opens the station website, look for its audio stream address. Redirects, playlists, AAC and HLS are unsupported.

<img src="docs/screens/en/radio.png" width="196" alt="Internet radio"> <img src="docs/screens/en/radio-add.png" width="196" alt="Add station">

**Stations and track details**

Keep up to 16 favorite stations. When a station supplies ICY metadata, the player shows the track title, station and bitrate. A counter shows bytes received during the current session.

<img src="docs/screens/en/radio-favorites.png" width="196" alt="Saved stations"> <img src="docs/screens/en/radio-playing.png" width="196" alt="ICY metadata and session traffic">

#### Library

Read plain text, Markdown source, CSV files, logs and PBM images. Browse ZIP and EPUB archives and read small TXT, HTML or XHTML entries as text, up to 8 KiB. For PDFs, prepare pages on your computer first with [`scripts/prepare-document.py`](scripts/prepare-document.py).

<img src="docs/screens/en/library.png" width="196" alt="Library"> <img src="docs/screens/en/reader.png" width="196" alt="Text reader">

</details>

<details>
<summary><strong>07 · Files, motion, PING, TRACEROUTE and SSH</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#7-files-motion-ping-traceroute-and-ssh)

[Tools and web radio](docs/guide.en.md#tools-and-web-radio) · [PING](docs/guide.en.md#ping) · [Browse MAX drives](docs/guide.en.md#browse-max-drives) · [Step counter](docs/guide.en.md#step-counter) · [SSH-2 connection](docs/guide.en.md#ssh-2-connection)

#### Tools and web radio

- **PING** sends five ICMP requests to a host. See the replies, packet loss and minimum, average and maximum round-trip times.
- **TRACEROUTE** follows the route to an IPv4 destination, showing each responding router’s address and round-trip time for up to 30 hops.
- Open **Media → Stream** to listen to web radio. See [Media](docs/guide.en.md#media) to add a station.

Open **Tools** and press **P** for PING or **T** for TRACEROUTE. Both apps use the active Wi-Fi or LTE connection.

<img src="docs/screens/en/tools.png" width="158" alt="Tools"> <img src="docs/screens/en/ping.png" width="158" alt="PING"> <img src="docs/screens/en/traceroute.png" width="158" alt="TRACEROUTE"> <img src="docs/screens/en/stream-icy.png" width="158" alt="Web radio">

#### PING

Enter a hostname or IPv4 address and tap `Start`. Each row shows the round-trip time in milliseconds. RX/TX compares replies received with requests sent.

<img src="docs/screens/en/ping.png" width="202" alt="PING">

**TRACEROUTE**

Enter a destination and start the trace. An asterisk marks a hop that did not reply in time. Later hops can still respond. An exclamation mark indicates an unreachable destination.

<img src="docs/screens/en/traceroute.png" width="202" alt="TRACEROUTE">

#### Browse MAX drives

Open Tools → Files and tap `Drive` to switch between microSD and Internal. The list shows up to 24 entries per page. Tap a folder to open it and `Up one folder` to go up a level.

<img src="docs/screens/en/tools.png" width="196" alt="Tools menu"> <img src="docs/screens/en/files.png" width="196" alt="Storage browser">

**New folder**

Open the desired location, choose `New folder` and enter a name. Organize recordings, documents and maps without moving the card to a computer.

<img src="docs/screens/en/new-folder.png" width="202" alt="New folder">

**Preview and delete**

Open a document to preview it. Tap `Advanced` to rename, copy or delete the file. Deletion requires confirmation. The reserved `/jacce/` folder stays outside the file manager.

<img src="docs/screens/en/file-actions.png" width="196" alt="File actions"> <img src="docs/screens/en/file-preview.png" width="196" alt="Text preview">

**Extract an archive entry**

Library lists the files in an archive. To extract one, use Tools → Files. Choose a stored or Deflate entry up to 8 KiB in a ZIP or EPUB. Specify an unused destination path for the extracted file. Encrypted archives and ZIP64 are unsupported.

<img src="docs/screens/en/archive.png" width="202" alt="ZIP entries">

**Rename, move and copy**

Choose `Rename` to change the name or move the file within the same drive. To transfer it to another drive, choose `Copy`. Start the destination path with `/` for microSD or `int:/` for Internal. Use an unused name and verify the copy before deleting the original.

<img src="docs/screens/en/rename.png" width="196" alt="Rename destination"> <img src="docs/screens/en/copy.png" width="196" alt="Copy destination">

#### Step counter

Choose a target between 1,000 and 20,000 steps. Stop and start counting without losing the total. Open `Advanced` to reset the counter.

<img src="docs/screens/en/steps.png" width="202" alt="Steps and target">

**Motion wake**

Motion wake works independently of step counting. To enable fall alerts, first set an SMS or LXMF recipient under Settings → Alerts & SOS → Emergency. Return to Steps → Advanced, tap `Detect falls` and confirm.

<img src="docs/screens/en/motion.png" width="202" alt="Motion controls">

#### SSH-2 connection

Enter the host, user and password. To change port 22, open `Advanced`. Verify the SHA256 host key fingerprint with a trusted source before entering it. If the fingerprint differs, MAX stops before sending the password. Check the discrepancy with the server administrator before retrying.

<img src="docs/screens/en/ssh.png" width="196" alt="SSH connection details"> <img src="docs/screens/en/ssh-fingerprint.png" width="196" alt="Server fingerprint">

**Line terminal**

Send one line at a time, read the output and use `Interrupt` for Ctrl+C. Closing, locking, a call or an alarm can end the session. The client uses password authentication. SFTP and graphical terminal applications are unsupported.

<img src="docs/screens/en/ssh-terminal.png" width="202" alt="Terminal status">

</details>

<details>
<summary><strong>08 · Games and scores</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#8-games-and-scores)

#### Games menu

Open Games and pick a title. During play, `B` toggles music and `M` toggles sound effects. Press the space bar to pause or resume.

<img src="docs/screens/en/games.png" width="202" alt="Games menu">

**Trail**

Steer with `W A S D` to collect signals. Each pickup lengthens the trail, leaving less room for the next turn. Avoid the edges and your own trail.

<img src="docs/screens/en/trail.png" width="202" alt="Trail">

**Rebound**

Launch with `W` or Enter. Move the paddle with `A` and `D` to send the ball back at the targets. Watch your remaining lives and use `S` to pause.

<img src="docs/screens/en/rebound.png" width="202" alt="Rebound">

**Stack**

Move with `A D` and turn with `P L`. Use `S` for a single step down or `W` for an instant drop. Press `O` or `H` to hold a piece. Fill complete rows to clear space.

<img src="docs/screens/en/stack.png" width="202" alt="Stack">

#### Pause and exit

The left touch key pauses play and asks before exiting. Press a key to resume. Confirming exit discards the current game.

<img src="docs/screens/en/pause.png" width="202" alt="Exit confirmation">

**Local high scores**

Each game keeps its ten highest scores. If you qualify, enter three letters or digits before starting your next game.

<img src="docs/screens/en/trail-scores.png" width="196" alt="Trail scores"> <img src="docs/screens/en/stack-scores.png" width="196" alt="Stack scores">

</details>

### Device and networks

<details>
<summary><strong>09 · Settings, USB and battery life</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#9-settings-usb-and-battery-life)

[Power profiles](docs/guide.en.md#power-profiles) · [Choose a USB mode](docs/guide.en.md#choose-a-usb-mode) · [Install or update from your browser](docs/guide.en.md#install-or-update-from-your-browser) · [Configure your MAX in the browser](docs/guide.en.md#configure-your-max-in-the-browser) · [Transfer files over USB](docs/guide.en.md#transfer-files-over-usb) · [Find a setting](docs/guide.en.md#find-a-setting) · [Time zone and GNSS](docs/guide.en.md#time-zone-and-gnss) · [Key feedback and defaults](docs/guide.en.md#key-feedback-and-defaults) · [Authorize USB setup](docs/guide.en.md#authorize-usb-setup) · [Lighting and screen refresh](docs/guide.en.md#lighting-and-screen-refresh) · [Restart and power off](docs/guide.en.md#restart-and-power-off)

#### Power profiles

Choose **Maximum savings** in **Settings → Energy management → Power profile** to reduce optional checks and background activity while keeping your selected radios enabled. The CPU can drop to 40 MHz when idle if the peripherals allow it. **Balanced** is the default. **Performance** prioritizes responsiveness.

Select **LTE data** or **LTE v+d** to access **Energy management → Background activity → Mobile data**. Choose **On demand** to connect when needed. **Always on** uses more battery. For calls and SMS only, choose **LTE voice** in Quick controls. Check current and remaining charge in **Energy management → Advanced**. Use the microSD log to [compare battery use on your MAX](docs/energy.md) (in Italian). Actual battery life depends on your network and apps.

In **Tools → Steps**, tap **Stop counting** to keep your current total. To power down the sensor completely, also turn off motion wake and fall detection under **Advanced**. This disables automatic fall alerts.

<img src="docs/screens/en/energy.png" width="158" alt="Energy management"> <img src="docs/screens/en/energy-profiles.png" width="158" alt="Power profile"> <img src="docs/screens/en/steps-stopped.png" width="158" alt="Steps paused"> <img src="docs/screens/en/energy-help.png" width="158" alt="Help">

#### Choose a USB mode

<img src="docs/screens/en/usb-choice.png" width="196" alt="Charge only, Serial and Storage"> <img src="docs/screens/en/usb-settings.png" width="196" alt="Default mode, timeout and file access">

The MAX shows the USB prompt when it detects power at the port, even from a wall charger. You can leave the MAX locked to charge it. For data transfers, use a trusted computer and a data cable.

Open **Settings → Device & controls → USB Configuration** to adjust how the MAX handles a connection. Use **Choose USB mode** to reopen the prompt.

- Under **Default mode**, read the security warning and confirm before setting **Serial** or **Storage** as the default. If the MAX is unlocked, the computer could gain access to the port or files automatically when the countdown ends.
- **USB timeout** starts at 10 seconds. Choose 1 to 120 seconds or set it to **0** to keep the prompt open without a countdown or automatic selection.
- Under **File access**, you can require the device passcode or a separate USB password for **Storage**, or turn off this extra check. If enabled, the check applies even after the timeout. Changing protection requires the device passcode. Use 6–64 printable ASCII characters for the separate password, with at least two distinct characters and no leading or trailing spaces. USB access control does not encrypt files.

**When the MAX is locked, both Serial and Storage require you to unlock it with your PIN, even after the timeout.** Locking the MAX ends browser setup and keeps the authorized serial port active until you unplug the cable or the port loses power. Start [LTE tethering](docs/USB-LTE.md) and [modem maintenance](docs/baseband-cli.md) separately on the unlocked MAX.

The ESP32-S3 ROM bootloader operates independently of jacceOS. The computer may briefly detect a USB port during reset. To enter the bootloader, hold **BOOT**, press and release **RESET**, then release **BOOT**.

#### Install or update from your browser

1. On a trusted computer, open the [USB page](https://shapeless-knt.github.io/jacce/#en) in a browser with Web Serial support. Click **Install or update**. Check the physical board for **T-Deck MAX with an A7682E modem**. USB identifies the chip. Confirm the model and choose the operation.
   - **App update** keeps settings, keys and files. It requires a recognized jacceOS app and a stable, active `app0` slot.
   - **Full installation** erases all 16 MiB of internal flash, even if jacceOS is already installed. Losing the keys can make encrypted files on the microSD unreadable. This is the only option for blank flash or different firmware.
2. Keep the battery attached. Back up the microSD separately, close serial monitors and connect the MAX with a data cable. If the USB prompt appears, unlock the MAX and choose **Serial**. Click **Connect and check** and select the ESP32 USB Serial/JTAG port. The check restarts the MAX and temporarily interrupts calls and messaging.
3. Before writing, click **Save and verify backup**. The private 16 MiB flash backup can contain keys and passwords. If the browser downloads the file, select it again when prompted so the page can verify it locally.
4. Review your selection. To update, click **Update only the app**. A full installation requires two confirmations. Click **I understand, continue**, then type `MAX` and click **Erase all flash and install** only if you intend to delete all internal data.
5. Keep the cable connected through final verification. The page checks the SHA-256 digest before writing and reads back the bytes afterwards. If verification fails, stop and read the explanation. After restart, check **Settings → About** and choose **Serial** to configure your MAX.

#### Configure your MAX in the browser

1. Choose **Configure**. Fill in only the sections you want to change, even before connecting. **Check settings** validates the format locally. The browser does not read the settings stored on your MAX. Use version 0.5c for the full set of fields.
2. You can add one Wi-Fi network per transfer and configure LTE services, power profiles, sensors, display, keys and alerts. Under **Reticulum and RRC chat**, enter the TCP host and port, IFAC credentials if needed, and the 32-digit hexadecimal RRC destination. **Remove** clears IFAC on the selected interface only. **LoRa** has separate radio and IFAC settings.
3. Unlock the MAX and choose **Serial**. Click **Connect T-Deck MAX** in the browser and select the port. On the MAX, go to **Settings → Device & controls → USB Configuration → Start → Yes**.
4. Once the MAX is ready, click **Send settings**. Review the changes on the device and tap **Apply** within two minutes of tapping **Start**. Tap **Cancel** to discard them. Settings travel over the cable using `JACCE-CONFIG/1`. Manage your PIN, storage access, antenna selection and fall alert activation directly on the MAX.

#### Transfer files over USB

> **Storage mode restarts the MAX and pauses phone service and apps.** You may miss calls during transfers.

Unlock the MAX, choose **Storage** and enter the password if prompted. After the restart, the computer detects the available drives via USB Mass Storage. Use the computer’s file manager to copy, create, rename and delete files and folders.

Without a card, the computer sees only **jacce Internal**. If the MAX detects a card, it also presents **jacce microSD**. The computer may display volume labels instead of USB drive names. The MAX preserves existing FAT labels. To change cards, return to **Charge only** first. Swap the microSD while the cable is unplugged, reconnect the MAX and choose **Storage** again.

| Drive | Contents |
| --- | --- |
| **jacce Internal** | A persistent FAT12 volume for personal files. It may be empty even if the MAX already has messages. Settings, keys and private databases stay separate. The MAX needs at least 2.125 MiB free to create the volume on first use. Capacity ranges from 0.5 to 4 MiB depending on available space. After restart, open **Files → Drive → Internal**. |
| **jacce microSD** | The entire card, including any app archives. Insert it before connecting and use a format both the MAX and the computer can read. The MAX preserves the original format and volume label. If the computer offers to format the card, cancel and check the card first. |

<img src="docs/screens/en/drive-single.png" width="196" alt="Internal only"> <img src="docs/screens/en/drive-double.png" width="196" alt="Internal and microSD">

**To finish transferring files**, wait for writes to complete and safely eject **all** MAX drives on the computer. If you see two drives, you can eject one and keep using the other. Once the MAX confirms ejection of the last drive to the computer, it restarts in **Charge only**. You can leave the cable connected. The USB prompt stays closed for this connection even if you set **Storage** as the default. To reopen it, go to **USB Configuration → Choose USB mode**.

Some computers finish ejecting the drives without sending the eject command to the MAX. If the **Storage** screen stays open, unplug USB **only after** the computer confirms it is safe to remove all drives.

[Storage details](docs/T-Deck-MAX.md#file-e-modalità-usb).

#### Find a setting

On Home press `S`, then tap `Find`. Type a term such as “time”, “font” or “PIN” to jump to a matching page. The `?` button opens help for the current screen where available.

<img src="docs/screens/en/settings.png" width="196" alt="Settings menu"> <img src="docs/screens/en/settings-search.png" width="196" alt="Settings search">

**Language**

Choose Italian, English or Spanish. Your choice takes effect immediately and is saved. Settings search also recognizes labels in the selected language.

<img src="docs/screens/en/language.png" width="196" alt="Language choices"> <img src="docs/screens/en/language-help.png" width="196" alt="Help with menu languages">

**Device name and shortcuts**

In `Device & controls` choose a name of up to 16 characters. LXMF, RRC, BT Chat and ESP-NOW use it unless you set a separate name. You can hide the shortcut letters on app icons.

<img src="docs/screens/en/device.png" width="196" alt="Device and controls"> <img src="docs/screens/en/device-name.png" width="196" alt="Device name">

#### Time zone and GNSS

Select your local time zone for the calendar and alarms. Enable the GNSS receiver to correct the clock from satellites. After a complete loss of power, check the time before setting an alarm.

<img src="docs/screens/en/clock.png" width="196" alt="Date and time"> <img src="docs/screens/en/time-zone.png" width="196" alt="Time zone">

**Set the clock manually**

Without a network or satellite fix, enter the year, month, day, hour and minute in local 24-hour time. GNSS and NTP may correct the value if enabled.

<img src="docs/screens/en/clock-entry.png" width="202" alt="Manual clock entry">

**Network time**

Enable automatic NTP, check the sync status and choose a server by name or IPv4 address. You can restore `pool.ntp.org`. Time sync uses an active IP link without opening LTE just for the clock. NTP here is unauthenticated.

<img src="docs/screens/en/ntp.png" width="196" alt="Network time"> <img src="docs/screens/en/ntp-server.png" width="196" alt="NTP server">

#### Key feedback and defaults

Set vibration and sound for typing and controls separately. Notification profiles remain independent. Choose `Restore defaults` to restore the initial button assignments.

<img src="docs/screens/en/keys.png" width="196" alt="Key settings"> <img src="docs/screens/en/keys-reset.png" width="196" alt="Restore defaults">

**BOOT side button**

When unlocked, assign one press to lock, return Home or do nothing. When locked it toggles PIN entry. Five quick presses still open the emergency panel with any assignment.

<img src="docs/screens/en/side-key.png" width="196" alt="Side key mapping"> <img src="docs/screens/en/keys-help.png" width="196" alt="BOOT behavior">

**Three touch keys**

Customize the heart, circle and enter keys. Assign Back, Home, primary action, page up or down, LXMF, node status, sync, lock or voice note. Select `None` to disable a key.

<img src="docs/screens/en/left-key.png" width="182" alt="Left touch key"> <img src="docs/screens/en/center-key-lxmf.png" width="182" alt="Center key shortcuts"> <img src="docs/screens/en/right-key-voice.png" width="182" alt="Right key voice note">

**Power and reset buttons**

The power button acts on the power circuit. `RST` resets the hardware and cannot be reassigned. Holding BOOT during reset enters firmware download mode.

<img src="docs/screens/en/keys-reset-help.png" width="202" alt="Hardware reset help">

#### Authorize USB setup

Connect a trusted computer, unlock the MAX and choose `Serial`. Select the port in the browser. On the MAX, open Device & controls → USB Configuration. Tap `Start` and confirm. The receiving window lasts two minutes and accepts one configuration.

<img src="docs/screens/en/usb-settings.png" width="196" alt="USB configuration"> <img src="docs/screens/en/usb-consent.png" width="196" alt="USB consent">

**Review and apply**

Check the received values on the T-Deck MAX. Passwords and passphrases are hidden. Tap `Apply` or cancel. Locking or leaving closes the session. Check network status and saved settings afterward.

<img src="docs/screens/en/usb-review.png" width="202" alt="Review before applying">

#### Lighting and screen refresh

Set the frontlight and keyboard lighting separately. If traces of an earlier screen remain, choose `Clean the screen` to force a full e-paper refresh.

<img src="docs/screens/en/display.png" width="196" alt="Display and fonts"> <img src="docs/screens/en/refresh.png" width="196" alt="Full display refresh">

**Fonts and readability**

Preview Open Sans, Atkinson, DejaVu Mono and ProgCleanCo. Choose compact, standard or large text. The status bar keeps its own size and buttons fit their labels to the available space.

<img src="docs/screens/en/fonts.png" width="196" alt="Font families"> <img src="docs/screens/en/font-size.png" width="196" alt="Text size">

**Built-in wallpapers**

Select the shelter, dish or Cyberdeck. Return to the lock screen to see how the picture, clock and date fit together.

<img src="docs/screens/en/wallpapers.png" width="182" alt="Wallpaper picker"> <img src="docs/screens/en/wallpaper-dish.png" width="182" alt="Dish wallpaper"> <img src="docs/screens/en/wallpaper-cyberdeck.png" width="182" alt="Cyberdeck wallpaper">

**Custom wallpaper**

Prepare a 240 × 320 one-bit monochrome BMP with [`scripts/lockscreen-wallpaper.py`](scripts/lockscreen-wallpaper.py). Copy it to `/jacce/lockscreen.bmp` on microSD and choose `Import from SD`. Anyone can see the picture without the passcode.

<img src="docs/screens/en/wallpaper-import.png" width="202" alt="Import wallpaper">

**About**

Open **Settings → About**. Under **This device** you’ll find the jacceOS version and modem model. Scroll past the credits to check the battery level and whether a microSD card is present.

<img src="docs/screens/en/about.png" width="202" alt="About jacceOS">

#### Restart and power off

Use the power menu to restart or shut down. Unplug USB power for a full shutdown. The panel retains its last image without power. Hold the power button to start again.

<img src="docs/screens/en/power.png" width="196" alt="Power menu"> <img src="docs/screens/en/off.png" width="196" alt="Shutdown screen">

**Sleep**

In sleep, the clock stops refreshing on screen and the lights go out. Tap the display or use motion wake if enabled. The device returns to the lock screen. Active radios and services may continue drawing power.

<img src="docs/screens/en/sleep.png" width="202" alt="Sleep screen">

</details>

<details>
<summary><strong>10 · Wi-Fi, LTE and SIM</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#10-wi-fi-lte-and-sim)

[Signal strength](docs/guide.en.md#signal-strength) · [LTE in Quick controls](docs/guide.en.md#lte-in-quick-controls) · [Connectivity and battery life](docs/guide.en.md#connectivity-and-battery-life) · [Connections](docs/guide.en.md#connections) · [Modem and network registration](docs/guide.en.md#modem-and-network-registration) · [SIM status, PIN and PUK](docs/guide.en.md#sim-status-pin-and-puk)

#### Signal strength

**Wi-Fi in the status bar.** On the Home and lock screens, in menus and in apps, the Wi-Fi icon is crossed out when off, gray when on but disconnected, and blinks like LTE while connecting. Signal bars use the same thresholds as **Settings → Connections → Wi-Fi** without extra scans.

| Bars | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Signal (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 or unknown |

- **Mobile network.** The bars show signal strength and the badge identifies the current network. The MAX distinguishes cellular search, no signal and modem off. See the [A7682E hardware profile](docs/T-Deck-MAX.md).
- **SMS and data.** SMS supports accents and multipart messages. Choose the [SIM Internet profile](docs/apn-directory.md), check data usage and [share LTE over USB](docs/USB-LTE.md).

#### LTE in Quick controls

Tap the status bar. Each tap on the LTE tile advances to the next mode. To select a mode directly, open **Settings → Connections → Mobile network → LTE mode**.

| Tile | Services on the MAX |
| --- | --- |
| **LTE off** | Modem off. |
| **LTE data** | Mobile data only. You can read saved texts. The MAX disables outgoing ordinary calls and SMS sending. |
| **LTE voice** | Calls and SMS without mobile data. |
| **LTE v+d** | Calls, SMS and data. Tap again to return to **LTE off**. |

**Data only is a device setting.** The network may still deliver calls and messages. The MAX silences incoming calls without rejecting them and stores incoming SMS without alerts. Calls may appear as missed. Select **LTE voice** or **LTE v+d** to make calls and send texts. Emergency controls remain available. When you enable data again, the MAX remembers your choice of **On demand** or **Always on**.

#### Connectivity and battery life

**Network startup and recovery.** When the MAX restarts with a powered modem, it checks for an existing CMUX command channel before using the power key. After a call or modem recovery, a pending data request can resume as soon as the line is free. The firmware never redials the number.

**LTE data.** If the modem repeatedly rejects IPv4 negotiation on a dual-stack profile, the MAX can switch to IPv4 on the same Internet APN. It checks the SIM, IMS registration and pending operations first. The change briefly restarts the radio and can interrupt service. It leaves the IMS profile intact.

**The modem keeps listening when the screen is locked.** With the modem on, all power profiles keep the modem’s internal UART active. To receive calls and SMS, select **LTE voice** or **LTE v+d**. When the modem is idle, the MAX schedules a backup call check every 3 seconds. After an LTE session, it checks again for calls and messages and can close the data channel while keeping the command channel open. Service and VoLTE availability depend on coverage, SIM, carrier and modem.

#### Connections

Check LoRa, Wi-Fi, Bluetooth, the modem and SIM in one place. On a fresh setup, Wi-Fi, modem power and mobile data start off. Enable the links you need.

<img src="docs/screens/en/connections.png" width="202" alt="Connections menu">

**Saved Wi-Fi networks**

jacceOS tries up to eight saved networks in the order shown, starting with the most recently added. Tap a network to change its IP settings or forget it. Wi-Fi passwords are stored in plaintext on the device.

<img src="docs/screens/en/wifi.png" width="196" alt="Wi-Fi status"> <img src="docs/screens/en/wifi-saved.png" width="196" alt="Saved network actions">

**Scanning and hidden networks**

Choose `Add network` and scan. For a hidden network, open `Other network` and enter the exact name and password. Leave the password blank only for an open network.

<img src="docs/screens/en/wifi-scan.png" width="196" alt="Scan for networks"> <img src="docs/screens/en/wifi-hidden.png" width="196" alt="Hidden network">

**DHCP and static IPv4**

DHCP assigns the address and DNS automatically. For a manual configuration enter an unused address, mask, gateway, primary DNS and an optional secondary DNS. Each network keeps its own settings.

<img src="docs/screens/en/wifi-ip.png" width="196" alt="DHCP and static options"> <img src="docs/screens/en/wifi-static.png" width="196" alt="Static IPv4 form">

#### Modem and network registration

Check carrier and modem status. Switching the modem off stops ordinary calls, SMS and cellular data. For calls and SMS without mobile data, select `LTE voice`.

<img src="docs/screens/en/mobile.png" width="196" alt="Mobile network"> <img src="docs/screens/en/modem-off.png" width="196" alt="Modem shutdown">

**On-demand mobile data**

Select `LTE data` or `LTE v+d`. Choose `On demand` under `Connections → Mobile network → Mobile data`. If network priority allows, apps, syncs and messages queued for 15 seconds can start LTE data. `Timed sync` is off by default. Choose 15 or 30 minutes, 1 hour or 2 hours.

<img src="docs/screens/en/mobile-data.png" width="202" alt="Mobile data modes">

#### SIM status, PIN and PUK

Refresh SIM information to check the network, provider and remaining attempts where available. Enter the SIM PIN when requested. To unblock the SIM use the carrier’s PUK and confirm a new PIN. Repeated mistakes can permanently block the card.

<img src="docs/screens/en/sim.png" width="182" alt="SIM status"> <img src="docs/screens/en/sim-pin.png" width="182" alt="SIM PIN"> <img src="docs/screens/en/sim-puk.png" width="182" alt="SIM PUK">

**Modem diagnostics**

Open `Connections → Mobile network → Advanced → Modem diagnostics`. Check the carrier, radio technology, IMS registration and data link. Use the refresh button to update readings and `Go to section` for details. The screenshot uses simulated data.

<img src="docs/screens/en/modem.png" width="202" alt="Simulated modem diagnostics">

**USSD services**

Enter a carrier-provided code to query a service. Read the reply or cancel the request on the SIM page. Availability depends on your network and modem. SIM Toolkit applications are unsupported.

<img src="docs/screens/en/ussd.png" width="196" alt="USSD request"> <img src="docs/screens/en/ussd-reply.png" width="196" alt="USSD response">

**Data usage**

Check PPP bytes received and sent over LTE. Lifetime, current month and resettable totals are separate. `Reset counter` clears only the resettable figure. The monthly total needs a valid date. Counts exclude Wi-Fi, voice and SMS and can differ from carrier billing.

<img src="docs/screens/en/data-totals.png" width="196" alt="Received and transmitted bytes"> <img src="docs/screens/en/data-reset.png" width="196" alt="Confirm partial reset">

</details>

<details>
<summary><strong>11 · LoRa and Reticulum settings</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#11-lora-and-reticulum-settings)

[Gravity and Reticulum routes](docs/guide.en.md#gravity-and-reticulum-routes) · [LoRa radio and profile](docs/guide.en.md#lora-radio-and-profile) · [TCP transport node](docs/guide.en.md#tcp-transport-node) · [IFAC access codes](docs/guide.en.md#ifac-access-codes)

#### Gravity and Reticulum routes

Open **Settings → Connections → Reticulum → Advanced → Gravity**. Enter a signed 32-bit integer for **LoRa**, **TCP via Wi-Fi** and **TCP via LTE**, then tap **Save**. All three default to `0`. Keep them at zero to use the default route preferences.

In this example, LoRa is set to `1`, TCP via Wi-Fi to `2` and TCP via LTE to `-1`. On equivalent routes the MAX favors TCP over LoRa when using Wi-Fi, and LoRa over TCP when using LTE.

When two announces have the same emission timestamp and the new route has the same number of hops or fewer, a strictly higher Gravity value can make the new route preferable. A newer announce still takes priority. **Uplink priority** selects the IP connection separately. Only the active uplink counts for TCP.

<img src="docs/screens/en/quick-controls.png" width="196" alt="Quick controls with voice, SMS and data"> <img src="docs/screens/en/gravity.png" width="196" alt="Gravity for LoRa and TCP">

#### LoRa radio and profile

You can leave reception on and disable transmission separately. Check the region, frequency, bandwidth, spreading factor and coding rate. Nodes need compatible parameters. This page shows the radio profile set in the firmware.

<img src="docs/screens/en/lora.png" width="196" alt="LoRa radio settings"> <img src="docs/screens/en/lora-profile.png" width="196" alt="Radio profile">

**Antenna and power**

If using SMA, connect an antenna suited to the band before selecting it. Check the antenna, radiated power and airtime allowed in your location before enabling transmission. Values shown are simulator examples.

<img src="docs/screens/en/lora-power.png" width="196" alt="Transmit power"> <img src="docs/screens/en/lora-antenna.png" width="196" alt="Antenna choices">

**Identity and announces**

Review the LXMF name and address. Advertise the node every 30 minutes or every one, two or six hours. If you turn periodic announces off, you can still send one manually from the LXMF node panel.

<img src="docs/screens/en/reticulum.png" width="196" alt="Reticulum settings"> <img src="docs/screens/en/announce.png" width="196" alt="Announce interval">

#### TCP transport node

Open Connections → Reticulum → Reticulum over IP and enter the host and port supplied by the operator. This link carries Reticulum traffic. To join a room you must also choose an RRC hub. Clear the host field to remove the TCP node.

<img src="docs/screens/en/reticulum-ip.png" width="196" alt="Reticulum over IP"> <img src="docs/screens/en/tcp-node.png" width="196" alt="TCP transport details">

**Uplink priority**

Prefer Wi-Fi or LTE and keep the other as a fallback, or restrict traffic to just one. Reticulum uses one IP uplink at a time.

<img src="docs/screens/en/uplink.png" width="202" alt="Uplink priority">

**Propagation node**

Automatic selection looks for a node that can store LXMF messages while you are unreachable. Check which node was found and tap `Sync now` to retrieve messages without waiting for a scheduled sync.

<img src="docs/screens/en/propagation.png" width="202" alt="Propagation sync">

#### IFAC access codes

In Advanced, set the network name and passphrase separately for LoRa and TCP. Match the other nodes on each interface. Leave both fields empty to disable IFAC for that interface.

<img src="docs/screens/en/ifac-lora.png" width="196" alt="LoRa IFAC"> <img src="docs/screens/en/ifac-tcp.png" width="196" alt="TCP IFAC">

**Stamps and ratchet keys**

Requiring stamps discards announces and path requests without a valid stamp. Ratchets are required by default, so messages addressed to you must use a ratchet key except over an established link. Some peers may be incompatible.

<img src="docs/screens/en/reticulum-advanced.png" width="196" alt="Advanced Reticulum options"> <img src="docs/screens/en/ratchet-help.png" width="196" alt="Stamp and ratchet help">

</details>

<details>
<summary><strong>12 · Notifications, ringtones and vibration</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#12-notifications-ringtones-and-vibration)

[Reading and notifications](docs/guide.en.md#reading-and-notifications) · [Alerts and SOS](docs/guide.en.md#alerts-and-sos) · [Per-event profiles](docs/guide.en.md#per-event-profiles) · [Built-in ringtones](docs/guide.en.md#built-in-ringtones) · [Vibration patterns](docs/guide.en.md#vibration-patterns)

#### Reading and notifications

<img src="docs/screens/en/lockscreen.png" width="158" alt="Lock screen"> <img src="docs/screens/en/lock-message.png" width="158" alt="Notification"> <img src="docs/screens/en/unlock.png" width="158" alt="Unlock"> <img src="docs/screens/en/lock-opened.png" width="158" alt="Message">

- **Lock screen notifications.** The wallpaper stays clear until there is an alert. Tap a card and enter your PIN to open the selected message. In **Settings → Alerts & SOS → Notifications → Home & lock screen**, choose hidden, counts only or a text preview.

When the MAX is unlocked, choose **Tap for details** on a long system alert to read the full text. Message alerts open the conversation.

#### Alerts and SOS

Open Notifications to manage calls, messages, rooms and device alerts. The panel also lets you mute audio and choose whether to display message banners. Configured vibration stays active while muted if `Energy management → Sound & vibration → Vibration` is on.

<img src="docs/screens/en/alerts.png" width="196" alt="Alerts and SOS"> <img src="docs/screens/en/notifications.png" width="196" alt="Notification settings">

**Previews**

Under Home & lock screen, hide notifications, show counts or include a text preview. The e-paper display can retain its last image while asleep.

<img src="docs/screens/en/lock-settings.png" width="196" alt="Notifications"> <img src="docs/screens/en/lock-options.png" width="196" alt="Previews">

#### Per-event profiles

Open an event and select silent, sound only, vibration only or both. Use `Test` to hear and feel how that profile behaves.

<img src="docs/screens/en/message-alerts.png" width="196" alt="Call and message profiles"> <img src="docs/screens/en/alert-mode.png" width="196" alt="Alert modes">

**SMS, LXMF and BT Chat**

Give cellular texts, private mesh messages and Bluetooth chat distinct alerts. You can identify a channel from the sound or rhythm even while the screen is locked.

<img src="docs/screens/en/alert-sms.png" width="182" alt="SMS profile"> <img src="docs/screens/en/alert-lxmf.png" width="182" alt="LXMF profile"> <img src="docs/screens/en/alert-bluetooth.png" width="182" alt="BT Chat profile">

**RRC room profiles**

Set a common profile and customize individual rooms after joining. jacceOS stores up to 12 overrides by hub address and room name. Restore the channel default to remove an override.

<img src="docs/screens/en/room-alerts.png" width="196" alt="Room overrides"> <img src="docs/screens/en/alert-rrc.png" width="196" alt="RRC profile">

**Incoming and missed calls**

Set a ringtone and a separate missed-call alert. While ringing, press a physical key to silence the alert without answering.

<img src="docs/screens/en/alert-call.png" width="196" alt="Incoming call profile"> <img src="docs/screens/en/alert-missed.png" width="196" alt="Missed call profile">

**Battery and charging**

In Device alerts, distinguish a low battery from the start of charging. Leave one silent and assign a vibration or tune to the other.

<img src="docs/screens/en/device-alerts.png" width="196" alt="Device alert profiles"> <img src="docs/screens/en/alert-battery.png" width="196" alt="Low battery profile">

**Warnings, falls and send failures**

Customize public warning, possible fall and failed-send alerts. The profile controls how you are notified. Set up fall detection and recipients separately on the Emergency page.

<img src="docs/screens/en/alert-public.png" width="182" alt="Public warning profile"> <img src="docs/screens/en/alert-fall.png" width="182" alt="Fall profile"> <img src="docs/screens/en/alert-failed.png" width="182" alt="Send failure profile">

**Cell broadcast warnings**

When the modem receives a compatible public warning, jacceOS shows the text and message ID even while locked. A call takes priority. Mark the message as read to dismiss it. Reception is not guaranteed.

<img src="docs/screens/en/cell-broadcast.png" width="202" alt="Simulated cell broadcast">

#### Built-in ringtones

Choose from eleven melodies. Their names reflect the default events, but you can assign any tune to any profile.

<img src="docs/screens/en/ringtones.png" width="182" alt="Message ringtones"> <img src="docs/screens/en/ringtones-calls.png" width="182" alt="Call ringtones"> <img src="docs/screens/en/ringtones-device.png" width="182" alt="Device ringtones">

**WAV alerts on microSD**

Place files in `/jacce/ringtones/` and select `Select WAV from SD` in the profile. Use 16-bit little-endian PCM, mono or stereo, at 8 or 16 kHz. The alert uses up to eight seconds. If the file is missing or invalid the built-in tune plays instead.

<img src="docs/screens/en/call-alerts.png" width="196" alt="Call profiles"> <img src="docs/screens/en/alert-charging.png" width="196" alt="WAV selector in an alert profile">

**Compose a melody**

Set the tempo in BPM. Use `1–7` for notes, `0` for a rest, `8/9` for length, `*` for octave, `#` for a sharp and `.` for a dotted note. Undo the last step, preview and save up to 24 events in eight seconds.

<img src="docs/screens/en/melody.png" width="196" alt="Melody editor"> <img src="docs/screens/en/melody-help.png" width="196" alt="Composer controls">

#### Vibration patterns

Pair one of eleven vibration patterns with your chosen sound or use it alone. Change the rhythm without changing the ringtone.

<img src="docs/screens/en/vibrations.png" width="182" alt="Message vibration patterns"> <img src="docs/screens/en/vibrations-calls.png" width="182" alt="Call vibration patterns"> <img src="docs/screens/en/vibrations-device.png" width="182" alt="Device vibration patterns">

**Compose a vibration**

Alternate pulses and pauses of 60–1,500 milliseconds each. For instance, `250,100,250` creates two short pulses. Test and save a sequence of up to 24 intervals within eight seconds.

<img src="docs/screens/en/vibration.png" width="202" alt="Vibration editor">

</details>

<details>
<summary><strong>13 · Locking, privacy and emergencies</strong></summary>

[Open this chapter in the guide](docs/guide.en.md#13-locking-privacy-and-emergencies)

[Automatic lock](docs/guide.en.md#automatic-lock) · [Radio silence](docs/guide.en.md#radio-silence) · [SOS limitations](docs/guide.en.md#sos-limitations) · [Fall detection](docs/guide.en.md#fall-detection)

#### Automatic lock

In Security & privacy → Screen lock, choose 30 seconds, one minute or five minutes. To lock immediately, use `Lock now` or BOOT with its default assignment.

<img src="docs/screens/en/security.png" width="196" alt="Security menu"> <img src="docs/screens/en/lock-timeout.png" width="196" alt="Lock timeout">

**Change the passcode**

Enter the current passcode, choose a new one and repeat it for confirmation. The device passcode is separate from the SIM PIN.

<img src="docs/screens/en/screen-lock.png" width="196" alt="Screen lock"> <img src="docs/screens/en/change-code.png" width="196" alt="Change passcode">

**Data protection**

The lock restricts access to the interface. jacceOS encrypts new phone journal entries on microSD using AES-GCM. This protection does not extend to flash storage, other files or physical access through USB or JTAG.

<img src="docs/screens/en/lock-now.png" width="196" alt="Lock now"> <img src="docs/screens/en/screen-lock-help.png" width="196" alt="Screen lock limitations">

#### Radio silence

Blocks new LoRa transmissions, turns off Wi-Fi and requests modem shutdown. A LoRa transmission already in progress may finish. A confirmed emergency call can temporarily reactivate the modem.

<img src="docs/screens/en/privacy.png" width="196" alt="Privacy controls"> <img src="docs/screens/en/privacy-help.png" width="196" alt="Radio silence help">

**Voice-note microphone**

Disable new voice-note recordings. This software setting leaves the microphone physically connected. The modem handles the call microphone separately.

<img src="docs/screens/en/microphone-help.png" width="202" alt="Microphone help">

#### SOS limitations

> **Keep a working phone available. Never place a test call to 112.** The emergency functions have no end-to-end hardware validation. Network availability, power, coverage and modem state can prevent calls or alert delivery.
>
> Fall detection can send alerts to the contacts you choose. **It never calls 112 automatically.**

<img src="docs/screens/en/emergency.png" width="196" alt="Emergency settings"> <img src="docs/screens/en/emergency-help.png" width="196" alt="Emergency control help">

**Emergency contact**

Select a number from Contacts or enter 6–15 digits with an optional leading `+`. This contact is used by the SOS slider and, if enabled, by fall alert texts. The number stays hidden on the locked screen.

<img src="docs/screens/en/emergency-contact.png" width="196" alt="Select phone contact"> <img src="docs/screens/en/emergency-number.png" width="196" alt="Emergency phone number">

**LXMF recipient**

Choose a mesh contact or enter the destination’s 32 hexadecimal digits. The LXMF recipient can differ from the phone contact. Check both addresses before enabling alerts.

<img src="docs/screens/en/emergency-peer.png" width="196" alt="Select mesh contact"> <img src="docs/screens/en/emergency-destination.png" width="196" alt="LXMF recipient">

**Emergency panel**

Press BOOT five times quickly, even while locked. Opening the panel alone places no call. Separate sliders let you call the SOS contact, request 112 or power off. Each action requires a full swipe.

<img src="docs/screens/en/sos.png" width="202" alt="Emergency sliders">

**Emergency call**

The confirmation screen reminds you to use 112 only in a real emergency. The call uses the cellular modem. You can adjust the volume and hang up. Once connected, you can also mute the microphone. These images show a simulation. If the device fails, use another phone immediately.

<img src="docs/screens/en/sos-confirm.png" width="196" alt="Simulated emergency confirmation"> <img src="docs/screens/en/emergency-call.png" width="196" alt="Simulated emergency call">

#### Fall detection

Set at least one recipient and choose SMS, LXMF or both. The sensor looks for reduced acceleration followed by impact and stillness. It can miss a fall or trigger when the device is dropped. It is not a medical device.

<img src="docs/screens/en/fall-alerts.png" width="202" alt="Fall alert options">

**Cancel a false alarm**

You have ten seconds to cancel using the slider. jacceOS then attempts to notify the selected recipients, respecting radio silence. The last GPS fix and its UTC timestamp may be stale or missing. **Fall detection never automatically calls 112.**

<img src="docs/screens/en/fall-countdown.png" width="202" alt="Fall alert countdown">

</details>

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

[0.5c release](https://github.com/shapeless-kNt/jacce/releases/tag/0.5c) · [All releases](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [LGPL sources](release/jacce-0.5c-library-sources.tar.xz)

| Image | Address | Use |
| --- | --- | --- |
| [Application](release/jacce-0.5c-T-Deck-MAX-app.bin) | `0x10000` | Update with a compatible bootloader, [matching partitions](partitions/jacce-16mb.csv) and a stable, active `app0` slot. |
| [Full firmware](release/jacce-0.5c-T-Deck-MAX-full.bin) | `0x0` | First installation. Overwrites NVS settings and the application. |

<details>
<summary>Update only the app from the command line</summary>

Extract the [complete project archive](https://github.com/shapeless-kNt/jacce/releases/download/0.5c/jacce-0.5c.zip). Use the script and application image from the same package.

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

The merged image is at `../jacce-build/jacce-0.5c-T-Deck-MAX-full.bin` and the application at `../jacce-build/build/jacce.bin`. Reuse the dependency directory with a fresh build directory. The [protocol core](protocol/) includes the Xtensa library and its source. To rebuild with the [specified toolchain](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), run `bash scripts/fetch-core-sources.sh` followed by `bash protocol/build-xtensa-jacce.sh` with Cargo dependencies cached.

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
