[Italiano](guide.it.md) · [**English**](guide.en.md) · [Español](guide.es.md) &nbsp; · &nbsp; [← jacceOS](../README.md)

# Illustrated guide · jacceOS 0.5e

> [!CAUTION]
> **Do not rely on jacceOS as your only way to get help in an emergency.** Keep a working phone within reach. Emergency calls, including 112, and SOS alerts have not been tested end to end on physical hardware. Storage mode suspends phone service. **Never make test calls to emergency numbers.**

The images come from the simulator and use sample data. Select an image to enlarge it. A few labels have been translated for the guide and may differ slightly from the installed version.

[Installation](#install-or-update-from-your-browser) · [USB setup](#configure-your-max-in-the-browser) · [Files](#transfer-files-over-usb) · [RRC](#connecting-to-rrc-chat) · [Power profiles](#power-profiles) · [Tasks](#task-manager) · [RSS](#rss-and-atom) · [Modem](#modem-software) · [Backup](#microsd-backup)

## Contents

1. [First unlock, Home and keyboards](#1-first-unlock-home-and-keyboards)
2. [Phone, contacts and SMS](#2-phone-contacts-and-sms)
3. [Private messages and the LXMF node](#3-private-messages-and-the-lxmf-node)
4. [RRC rooms and nearby chat](#4-rrc-rooms-and-nearby-chat)
5. [Utilities, alarms and planner](#5-utilities-alarms-and-planner)
6. [Maps, feeds, music and reading](#6-maps-feeds-music-and-reading)
7. [Files, motion, PING, TRACEROUTE and SSH](#7-files-motion-ping-traceroute-and-ssh)
8. [Games and scores](#8-games-and-scores)
9. [Settings, USB and battery life](#9-settings-usb-and-battery-life)
10. [Wi-Fi, LTE and SIM](#10-wi-fi-lte-and-sim)
11. [LoRa and Reticulum settings](#11-lora-and-reticulum-settings)
12. [Notifications, ringtones and vibration](#12-notifications-ringtones-and-vibration)
13. [Locking, privacy and emergencies](#13-locking-privacy-and-emergencies)

[Project origins](#from-pescara-to-the-apennines) · [From a bothy to a jacce](#from-a-bothy-to-a-jacce)

## 1. First unlock, Home and keyboards

[Help and languages](#help-and-languages) · [Starting jacceOS](#starting-jacceos) · [Home and shortcuts](#home-and-shortcuts) · [Task manager](#task-manager) · [Physical and touch keyboards](#physical-and-touch-keyboards) · [Emergency](#emergency)

### Help and languages

Choose English, Italian or Spanish in **Settings → Device → General → Language**. Tap **Find** on the first page of Settings to look up an option. Use **?** for help with the current screen. The [USB configurator](https://shapeless-knt.github.io/jacce/#en) also supports all three languages.

### Starting jacceOS

Power on the MAX and wait for the lock screen. Create a personal passcode on first use. You will need it to reach Home after each restart.

<img src="screens/en/boot.png" width="202" alt="jacceOS boot">

**Create a passcode**

On first use, choose a six-digit PIN or a longer passphrase. Use 6–64 printable ASCII characters with at least two distinct characters and no leading or trailing spaces. There is no factory PIN.

<img src="screens/en/enroll.png" width="202" alt="Create a passcode">

**Lock screen**

Start on the arrow handle at the left. Drag it to the right at least three quarters of the way along the track, then lift your finger. Start entering your PIN within 5 seconds. The keypad closes after 20 seconds of inactivity. Press **Backspace** with the field empty to return to the lock screen immediately. Press BOOT once on the lock screen to put the MAX to sleep.

<img src="screens/en/lockscreen.png" width="182" alt="Lock screen"> <img src="screens/en/lock-sliding.png" width="182" alt="Slide to unlock"> <img src="screens/en/lock-pin.png" width="182" alt="Unlock with PIN">

**From a notification to the chat**

With counts only, the name and message stay private. Text previews show one line of an SMS or LXMF message. Tap the card, drag the arrow to the right, then enter your PIN to open the message.

<img src="screens/en/lock-count.png" width="196" alt="Counts only"> <img src="screens/en/lock-lxmf.png" width="196" alt="LXMF preview">

**Unlocking**

Switch between the number pad and the full keyboard using the bottom button. You can also type on the physical keys.

<img src="screens/en/unlock-keyboard.png" width="196" alt="Unlock with passphrase"> <img src="screens/en/unlock.png" width="196" alt="PIN pad"> <img src="screens/en/emergency-pad.png" width="196" alt="Empty emergency keypad">

**Checking your code**

The first unlock after a restart may take a few seconds. Failed attempts increase the delay up to five minutes. Restarting preserves the failure count.

<img src="screens/en/unlock-check.png" width="202" alt="Checking the passcode">

### Emergency

On the PIN screen, tap **Emergency**. A blank 3×4 keypad opens with no contacts or call history. As in [Phone](#speakerphone-calls), the letters help you find the digits. The bottom row has `*`, `0` and `#`. Hold `0` to enter `+`.

You can call only the permitted numbers. Enter digits only, without `*`, `#` or `+`. Tap the button to the right of the number to delete the last character or hold it to clear everything. Press the call button to try the call or **Cancel** to leave.

The keypad recognizes **112** and **911**. When the modem confirms there is no SIM, it also accepts **000, 08, 110, 999, 118 and 119**, as specified in [3GPP TS 22.101 §10.1.1](https://www.etsi.org/deliver/etsi_TS/122100_122199/122101/19.03.00_60/ts_122101v190300p.pdf#page=31). When the current network’s country code is confirmed as **222**, it also accepts **113, 115 and 118**. The list may omit local or carrier-specific numbers. A connection is not guaranteed.

### Home and shortcuts

Unlock the device and tap **Open apps** on the Home screen. In **Applications**, tap an icon or press its boxed letter. Use `M` for Messaging, `U` for Utilities or `S` for Settings. The top-left arrow takes you back one level.

<img src="screens/en/home.png" width="196" alt="Home screen"> <img src="screens/en/apps.png" width="196" alt="Applications and shortcuts">

**Quick controls**

Tap the status bar to control the modem, Wi-Fi, LoRa, GNSS, BLE, sound, keyboard light and display inversion. The first tile opens cellular services and, when the modem is on, radio technology. Adjust local playback from 0 to 100% and the frontlight from 0 to 3. Calls have a separate volume control. The status bar also shows the state of the microSD card.

<img src="screens/en/quick-controls.png" width="202" alt="Quick controls">

**Display inversion**

Use `Invert` to swap black and white across the e-paper display. The change applies to the boot screen, PIN pad and games too.

<img src="screens/en/inverted.png" width="202" alt="Inverted display">

### Task manager

Unlock the MAX, tap the status bar and choose **Tasks**. Foreground and running apps appear first, followed by apps with data still in memory. Tap a name to return to the app. Use the arrows to change pages and the center button to refresh the readings.

To free memory, save your work, tap **×** next to an app and confirm with **Close**. Closing an app can disconnect a session. If the row says **Busy**, finish the recording, copy or other protected operation in that app first. If the task manager opened automatically, wait a few seconds after closing an app and retry the original operation.

Each pair of numbers shows free space and the largest free block in KiB. **RAM** is internal memory, **PSRAM** is external memory and **UI** is the graphics area, counted separately. An app may need one contiguous block. Per-app figures are estimates. Some reserved space becomes available only to the same function.

### Physical and touch keyboards

The on-screen keyboard keeps the active field in view. On the physical keyboard, use `Shift` for capitals and `SYM` or `Alt` for printed symbols. Tap a modifier once or hold it down. Press `SYM + MIC` to type zero.

<img src="screens/en/keyboard.png" width="196" alt="Touch keyboard"> <img src="screens/en/keyboard-shift.png" width="196" alt="Uppercase keyboard">

**Numbers, punctuation and symbols**

Tap `123` for numbers and punctuation. Step through the symbol pages for brackets, currency signs and fractions. The arrows move the cursor without closing the keyboard.

<img src="screens/en/keyboard-numbers.png" width="182" alt="Numbers and punctuation"> <img src="screens/en/keyboard-symbols.png" width="182" alt="Symbol keyboard"> <img src="screens/en/keyboard-more.png" width="182" alt="More symbols">

**Accented letters**

The accented-letter pages include capital letters. Hide the keyboard when you finish typing to review the form before saving.

<img src="screens/en/keyboard-accents.png" width="196" alt="Accents"> <img src="screens/en/keyboard-capitals.png" width="196" alt="Uppercase accents">

[↑ Contents](#contents) · [Italiano](guide.it.md#1-primo-accesso-home-e-tastiere) · [Español](guide.es.md#1-primer-desbloqueo-inicio-y-teclados)

## 2. Phone, contacts and SMS

[SMS history](#sms-history) · [Speakerphone calls](#speakerphone-calls) · [DTMF tones](#dtmf-tones) · [Call recording](#call-recording) · [Shared address book](#shared-address-book) · [Start an SMS](#start-an-sms)

### SMS history

Open **Messaging → SMS** and choose a conversation. The MAX searches internal storage and the microSD for received and sent texts, including older pages. For new texts, the MAX remembers what you’ve read across restarts. Older texts without a read status appear as read. You need the original files and their keys to read them. The MAX cannot recover deleted texts or messages it never saved.

### Speakerphone calls

In **Phone**, the keypad has 3 columns and 4 rows. The letters from `2 ABC` to `9 WXYZ` are a guide. Tapping one of these keys enters only the digit. The bottom row has `*`, `0` and `#`. Hold `0` to enter `+` before a country code. Tap the button to the right of the number to delete one character or hold it to clear the entire number.

Enter a number with its country code and tap `Call`. For ordinary calls, select `Voice and SMS` or `Voice, SMS and data`. You need a compatible SIM and registration on your carrier’s network.

<img src="screens/en/phone.png" width="202" alt="Phone dial pad"> <img src="screens/en/phone-add.png" width="184" alt="Add number">

With an empty dial field, **Contacts** opens the address book. As you type, **Add** saves a new number and **Edit** opens a matching contact. The dialer recognizes +39 and 0039 for Italian numbers. **Recent** uses the current contact names.

**Recent calls**

Open `Recent` to see incoming, outgoing and missed calls. Each entry shows a time or day and the duration when available. Tap an entry to put the number back on the dial pad.

<img src="screens/en/recent-calls.png" width="202" alt="Call history">

**Answering and voicemail**

Saved numbers appear with their contact names. Answer, decline or choose `Voicemail`. The voicemail action declines the call and relies on your carrier’s forwarding on busy.

<img src="screens/en/incoming-call.png" width="202" alt="Incoming call">

**During a call**

Check the contact or number and elapsed call time. Use `Mute` to silence the microphone, the volume buttons to adjust the speakerphone and `Hang up` to end the call.

<img src="screens/en/active-call.png" width="202" alt="In-call controls">

### DTMF tones

During a call, tap **Keys** to respond to automated voice menus. The keys on the 3×4 keypad are in the same positions as in **Phone** and **Emergency**. Tap a digit, `*` or `#` to send its tone. Holding `0` sends only zero.

Tap **Hide keys** or press **Esc** or **Back** to return to the audio and recording controls. **REC** stays visible while you record. **Hang up** ends the call even with the keypad open.

<img src="screens/en/dtmf.png" width="202" alt="DTMF keypad">

### Call recording

Recording is off on first install. Set a PIN, insert a microSD card and open **Settings → Connections → Cellular → Phone → Call recording**. Read the notice. Check that you have all necessary permissions for each call, even if you saved prior permission. A local tone does not establish consent.

Choose **Manual** or **Automatic** with filters for direction, unknown numbers or contacts. Review per-call confirmation and emergency number exclusion. Choose AMR to save space or WAV for PCM. During a connected call, press **R** to start or stop and **P** to pause. Resuming starts a new segment. Look for **REC** and use **Phone → Recent → Recordings** for playback. You can also open **Recordings** under **Connections → Cellular → Phone** in Settings.

<img src="screens/en/call-legal.png" width="184" alt="Notice"> <img src="screens/en/call-recording.png" width="184" alt="Active recording">

> [!WARNING]
> The MAX requests both voices in modem mode 3. Verify both on an authorized test call. The microSD archive uses AES-256-GCM. A reset can leave unencrypted temporary audio on the modem. Exports are also unencrypted.

### Shared address book

Choose `Add` and enter a name with at least one way to reach the person. Save a phone number, a 32-digit hexadecimal LXMF address or both. This lets you keep a mesh address alongside a cellular number.

<img src="screens/en/contacts.png" width="196" alt="Address book"> <img src="screens/en/new-contact.png" width="196" alt="Add a contact">

**Contact card**

Use the buttons beside each address to call, send an SMS or open an LXMF conversation. Tap `Edit` to correct the name, phone number or mesh destination.

<img src="screens/en/contact.png" width="202" alt="Contact details">

**Pick a channel**

In Messaging, `X` opens SMS and `R` opens the LoRa menu for LXMF and RRC. BT Chat and ESP-NOW are for nearby devices. Each channel has different requirements and delivery behavior.

<img src="screens/en/messaging.png" width="202" alt="Messaging menu">

### Start an SMS

Select a thread to continue from the latest message or tap `New`. You can type a number or choose a saved contact. Your carrier can read ordinary SMS messages.

<img src="screens/en/sms.png" width="196" alt="SMS inbox"> <img src="screens/en/sms-new.png" width="196" alt="New text message">

**SMS length and billing units**

The counter accounts for GSM-7 or UCS-2 encoding. Some characters reduce the space per segment. jacceOS asks before sending a multipart text and allows up to eight segments per send.

<img src="screens/en/sms-thread.png" width="202" alt="SMS thread">

**From a message to Contacts**

Open `Info` to check the sender. You can call the number, open an existing contact or save a new sender under a familiar name.

<img src="screens/en/sms-info.png" width="196" alt="Sender details"> <img src="screens/en/sms-add.png" width="196" alt="Save sender">

[↑ Contents](#contents) · [Italiano](guide.it.md#2-telefono-contatti-e-sms) · [Español](guide.es.md#2-teléfono-contactos-y-sms)

## 3. Private messages and the LXMF node

**Messaging → LoRa**

Open direct messages, RRC rooms and the node panel here. Reticulum can use LoRa without a SIM or Internet, or a configured IP connection. A route to the destination is needed over the chosen network.

<img src="screens/en/lora-messages.png" width="202" alt="LoRa messaging menu"> <img src="screens/en/ux-lora.png" width="202" alt="LoRa conversations">

**LXMF name**

Choose the name to include in LXMF announces or leave it blank to use the device name. Verify a contact by comparing the full address through a trusted channel.

<img src="screens/en/lxmf-name.png" width="202" alt="LXMF name">

### LXMF Direct

Threads show the sender, time, a preview and unread messages. Open **LXMF node** to check network status and tap **Announce** to advertise your destination on the active interfaces.

<img src="screens/en/lxmf.png" width="202" alt="LXMF inbox">

**Choose a recipient**

Tap `New` to browse both your contacts and nodes heard on the mesh. Short addresses help distinguish identical names. The hop count shows how many steps a route takes.

<img src="screens/en/lxmf-new.png" width="196" alt="New LXMF message"> <img src="screens/en/lxmf-heard.png" width="196" alt="Heard destinations">

**Conversation and delivery**

Enter text and tap the arrow to send. Each bubble shows a time and available transport or delivery details. Queued messages wait for an available route when connectivity drops.

<img src="screens/en/lxmf-thread.png" width="202" alt="LXMF thread">

**LXMF voice notes**

Use the audio icon beside the text field or the `MIC` key to record up to 15 seconds. jacceOS compresses the audio with Codec2. Send or discard the clip. Tap an incoming voice note to play it. Each clip travels as a message with no live call.

<img src="screens/en/keyboard-chat.png" width="196" alt="Voice note button beside the text field"> <img src="screens/en/lxmf-voice.png" width="196" alt="Voice note ready to send">

**Address and privacy**

Open `Info` to see the full LXMF address and save it to Contacts. Reticulum encrypts the content end to end. An available propagation node can hold the encrypted message for an offline recipient.

<img src="screens/en/lxmf-info.png" width="196" alt="LXMF destination details"> <img src="screens/en/lxmf-add.png" width="196" alt="Save a mesh contact">

### Node dashboard

Check the last announce, interfaces and propagation sync. Send a fresh announce, request a sync and check the number of heard nodes and known paths.

<img src="screens/en/lxmf-node.png" width="202" alt="LXMF node">

**Heard nodes**

See the age and hop count of each announce, plus received power in dBm and signal-to-noise ratio when available. `PN` marks a propagation node. Tap a destination to inspect or save it.

<img src="screens/en/lxmf-peers.png" width="202" alt="Heard nodes">

**Network interfaces**

Read the frequency, bandwidth and radio state. Check Wi-Fi, LTE and the TCP node together to see whether Reticulum has an IP route as well as a radio link.

<img src="screens/en/interfaces.png" width="202" alt="Network interfaces">

[↑ Contents](#contents) · [Italiano](guide.it.md#3-messaggi-privati-e-nodo-lxmf) · [Español](guide.es.md#3-mensajes-privados-y-nodo-lxmf)

## 4. RRC rooms and nearby chat

[Connecting to RRC Chat](#connecting-to-rrc-chat) · [Hub commands and replies](#hub-commands-and-replies) · [Pick up where you left off](#pick-up-where-you-left-off) · [Discover an RRC hub](#discover-an-rrc-hub) · [BLE](#ble) · [Join ESP-NOW](#join-esp-now)

### Connecting to RRC Chat

1. Open **Messaging → LoRa → RRC Chat**. Choose an announced hub or enter the 32-digit hexadecimal RRC service destination supplied by the operator. For TCP, also set the host and port under **Settings → Connections → Reticulum → IP transport**.
2. Join the rooms you want to follow. By default, the MAX looks for the saved service over Wi-Fi, then LTE, then LoRa. It respects your enabled radios, IP priority, disabled mobile data and radio silence.
3. After a restart or an interruption, the MAX tries to reconnect and rejoins saved rooms when possible. The power profile affects the delay between attempts. Delivery requires a working route to a reachable service.

**Leave** removes one room from automatic recovery. **Disconnect** suspends recovery for the entire session. An RRC session over TCP can keep LTE data active while the screen is locked, even in **On demand** mode.

### Hub commands and replies

In **Messaging → LoRa → RRC Chat**, open a room and choose **More → Commands**, or type `/help` and press Enter. Choose `/who` to ask the hub who’s in the room.

<img src="screens/en/commands-menu.png" width="196" alt="RRC room command menu"> <img src="screens/en/commands-who.png" width="196" alt="Hub reply to the /who request">

Open **More → Hub replies** to scroll through each part of the reply and read any errors. The hub may restrict `/who` to operators. **Known members** lists people your MAX has seen in the room. They may have left since then.

### Pick up where you left off

In **Messaging → LoRa**, separate counts show how many unread messages you have in **LXMF Direct** and **RRC Chat**. Open **RRC Chat** and choose a room with a number next to its name. The **Unread** marker shows where to start reading.

<img src="screens/en/lora-messages.png" width="182" alt="LoRa menu with separate LXMF and RRC counts"> <img src="screens/en/ux-rooms.png" width="182" alt="Room list with unread counts"> <img src="screens/en/ux-room.png" width="182" alt="Room history with the Unread marker">

Tap the underlined nickname for sender details. You can add the sender to Contacts only with a usable LXMF address. Times use HH:MM. Messages from other days also show DD/MM/YY.

The MAX opens saved messages from internal storage even while reconnecting. The count drops as messages come into view on the unlocked screen. If you skip a page, the messages you skipped stay unread. Use the down arrow to jump to the latest message and mark everything up to it as read in that room. Registration replies stay in **More → Hub replies**. Reconnecting adds no local history notices to the chat.

Tap **Older messages** at the top or **Newer messages** at the bottom to change pages. If you see **History unavailable**, tap **Try again**. Room history shows what the MAX received and saved. Messages sent during an outage may be missing.

Use the same paging controls for **SMS** and **LXMF Direct**. For a long LXMF message, tap **Full message**, then **Next part** or **Previous part**.

### Discover an RRC hub

Choose a hub announced on the mesh. The list shows transport, hop count and saved hubs. Tap an entry to connect, bookmark it or forget it.

<img src="screens/en/rrc-usb.png" width="202" alt="RRC hubs">

**Connect by address**

If the hub is missing, ask its operator for the RRC service destination, a 32-digit hexadecimal value. Set the TCP transport host and port separately under Reticulum over IP.

<img src="screens/en/rrc-usb-address.png" width="202" alt="RRC service address">

**Nickname and connection**

Set the name people will see in the room. Use the hub panel to change destinations or disconnect. Disconnecting leaves all rooms until you connect again.

<img src="screens/en/rrc-hub.png" width="196" alt="Hub selection"> <img src="screens/en/rrc-nickname.png" width="196" alt="RRC nickname">

**Room directory**

Once connected, refresh `All rooms` to ask the hub for its directory. Your rooms show conversations and unread counts. Assume other members and the hub operator can read anything you post.

<img src="screens/en/rrc-rooms.png" width="196" alt="Room directory"> <img src="screens/en/rrc-connected.png" width="196" alt="Connected RRC hub">

**Join, write and leave**

You can join by name even without a directory. The hub may create a room for an unknown name. Keep messages within its byte limit. Leaving keeps your local messages. Clearing them locally leaves other people’s copies intact.

<img src="screens/en/rrc-join.png" width="196" alt="Join by name"> <img src="screens/en/rrc-chat.png" width="196" alt="Conversation in #rrc">

### BLE

Open **Connections** for the BLE switch and the **BT Chat** shortcut. The radio supports data exchange. It cannot connect to headphones or microphones.

<img src="screens/en/bluetooth.png" width="202" alt="BLE settings">

**BT Chat**

Choose a name, find a nearby MAX and compare the six-digit codes. Accept pairing only if both codes match. Leaving the app or locking the MAX stops discovery. An established secure connection can stay open in the background. Between radio events, the CPU can sleep while the main crystal oscillator keeps running.

<img src="screens/en/bluetooth-chat.png" width="196" alt="BLE discovery"> <img src="screens/en/bluetooth-name.png" width="196" alt="BLE name">

**BLE pairing and files**

The simulator shows pairing, chat and file selection. The protocol is designed for two devices, messages of up to 120 bytes depending on the link, and files of up to 4 KiB. Card folders are `/jacce/bt-outbox/` for sending and `/jacce/bt-inbox/` for accepted files.

<img src="screens/en/bluetooth-pair.png" width="182" alt="BLE pairing code"> <img src="screens/en/bluetooth-conversation.png" width="182" alt="Simulated BLE conversation"> <img src="screens/en/bluetooth-files.png" width="182" alt="BLE file picker">

### Join ESP-NOW

Enable Wi-Fi on compatible devices using the same radio channel. Pick a name and enter the same random 128-bit key as 32 hexadecimal digits. The room works without Internet access.

<img src="screens/en/esp-now.png" width="182" alt="Enable Wi-Fi for ESP-NOW"> <img src="screens/en/esp-now-name.png" width="182" alt="ESP-NOW display name"> <img src="screens/en/esp-now-key.png" width="182" alt="ESP-NOW room key">

**ESP-NOW room**

Send up to 160 bytes per message. Anyone with the room key can post under any name. The room keeps up to 12 lines in memory and clears them when you leave. There is no forwarding between nodes or delivery receipt.

<img src="screens/en/esp-now-chat.png" width="202" alt="Encrypted ESP-NOW room">

### BitchX · IRC   /   BitchR · RRC

Open **BitchX** for IRC. Use `/server +irc.example.org 6697 fox` for TLS. Substitute your server and nickname, then enter a channel with `/join #radio`. Type `/help` to explore commands.

For RRC, open **BitchR** and pick a hub and room. Use `/window 1` to return to the hub and `/queue` to check pending messages.

| BitchX · IRC | IRC command | BitchR · RRC | RRC room |
| :---: | :---: | :---: | :---: |
| <img src="screens/en/bitchx.png" width="174" alt="BitchX · IRC"> | <img src="screens/en/bitchx-input.png" width="174" alt="IRC command"> | <img src="screens/en/bitchr.png" width="174" alt="BitchR · RRC"> | <img src="screens/en/bitchr-chat.png" width="174" alt="RRC room"> |


**Switching apps** · Connected BitchX and BitchR sessions can keep receiving messages. Disconnect from the server when you are done. Leave an ESP-NOW room to stop receiving its messages.

[↑ Contents](#contents) · [Italiano](guide.it.md#4-stanze-rrc-e-chat-di-prossimità) · [Español](guide.es.md#4-salas-rrc-y-chat-de-proximidad)

## 5. Utilities, alarms and planner

[Eight independent alarms](#eight-independent-alarms) · [Navigate the calendar](#navigate-the-calendar) · [Text notes](#text-notes)

**Utilities**

Press **U** on Home for Utilities, including Files and the step counter. RSS is in Media.

<img src="screens/en/utilities.png" width="202" alt="Utilities menu">

### Eight independent alarms

Check the date, local time and time zone before saving an alarm. Set the hour and minute, choose once or daily, then pick one of three built-in tunes. Tap a saved alarm to edit, disable or delete it.

<img src="screens/en/alarms.png" width="196" alt="Alarm list"> <img src="screens/en/alarm.png" width="196" alt="Alarm settings">

**Alarm sound from microSD**

Open `Ringtone` → `Audio file` and select an MP3 or compatible PCM WAV on the microSD. Choose a fallback tone in case the card is missing or the track cannot play.

<img src="screens/en/alarm-file.png" width="182" alt="Missing microSD card"> <img src="screens/en/alarm-audio.png" width="182" alt="Choose alarm audio"> <img src="screens/en/alarm-custom.png" width="182" alt="Custom sound with fallback">

**Snooze and stop**

Snooze for nine minutes or stop the alarm. Even while locked or asleep, it can interrupt playback, recording and SSH, override mute and temporarily raise volume to at least 75%. It vibrates during calls if vibration is enabled. It cannot ring when powered off. Test wake-up on your device first.

<img src="screens/en/alarm-ringing.png" width="202" alt="Snooze and stop">

**Scientific calculator**

Enter an expression with parentheses and powers. Open `SCI` for roots, logarithms, constants and trigonometry. Switch between degrees and radians with `DEG` or `RAD`. In degrees, `sin(30)+2^3` gives 8.5.

<img src="screens/en/calculator.png" width="196" alt="Calculator"> <img src="screens/en/calculator-expression.png" width="196" alt="Scientific expression">

### Navigate the calendar

Weeks start on Monday. Use the arrows to change the month and `-1 year` or `+1 year` to change the year. Tap the month heading to jump to a specific month and year, or `Today` to return to the current date.

<img src="screens/en/calendar.png" width="196" alt="Calendar grid"> <img src="screens/en/calendar-jump.png" width="196" alt="Jump to date">

**Link an event to a task**

Tap a day to save one local event of up to 96 characters for that date. Check `Also show in Tasks` to put the dated entry on your task list. Completing it updates the same calendar event without creating a duplicate.

<img src="screens/en/calendar-event.png" width="196" alt="Event and task checkbox"> <img src="screens/en/calendar-tasks.png" width="196" alt="Linked task">

**Standalone tasks**

In Tasks, tap `New` to add an item without a deadline. Save up to 64 tasks of 120 characters each. Check the box to mark a task complete. Tap the text to open the editor, where you can change the task or tap `Delete`.

<img src="screens/en/task-editor.png" width="196" alt="New task"> <img src="screens/en/task-list.png" width="196" alt="Standalone task">

### Text notes

Save up to 64 local notes of 120 characters each. Tap a note to edit it. Open `Voice notes` at the top of the list to record or play a clip.

<img src="screens/en/notes.png" width="196" alt="Notes list"> <img src="screens/en/note-editor.png" width="196" alt="Note editor">

**Local recordings**

In Notes → Voice notes choose internal storage, microSD or automatic rollover. Allow microphone access and tap Record. Radio and player stop. Recording continues in the background. Tap Stop to save in `/Voice/`. U25 notes use AU with 8 kHz mono G.711 µ-law at about 480 kB per minute. HW indicates I²S compression and SW indicates software fallback.

In Notes or **Settings → Device → Microphone & voice notes**, choose **U25** for compressed notes or **U22** for short WAV notes with the modem on. U22 uses temporary unencrypted modem storage. Check the estimated time for each destination before you start.

Open an AU clip or a previous WAV recording to play, pause, stop or skip 10 or 60 seconds in either direction. To delete a recording, tap Delete, check the confirmation box and press OK. Deletion is irreversible. Local recordings are separate from LXMF messages.

<img src="screens/en/voice-notes.png" width="196" alt="Voice recorder"> <img src="screens/en/voice-notes-sd.png" width="196" alt="Recording requires microSD">

<img src="screens/en/voice-controls.png" width="184" alt="Playback controls"> <img src="screens/en/voice-delete.png" width="184" alt="Confirm deletion">

[↑ Contents](#contents) · [Italiano](guide.it.md#5-utilità-sveglie-e-agenda) · [Español](guide.es.md#5-utilidades-alarmas-y-agenda)

## 6. Maps, feeds, music and reading

[Offline maps](#offline-maps) · [RSS and Atom](#rss-and-atom) · [Media](#media) · [Library](#library)

**Local position**

In Utilities → Navigation, turn on `GNSS`, then `Local GPS` for this session. Latitude and longitude appear once the receiver has a fix. You can view maps on the microSD without satellite reception.

<img src="screens/en/navigation.png" width="196" alt="Local GPS switch"> <img src="screens/en/gps.png" width="196" alt="GPS coordinates">

### Offline maps

Open a monochrome P4 PBM map up to 224 × 240 pixels. To plot a fix, use a north-up equirectangular map. Place `map.pbm.bounds` next to `map.pbm` with four space-separated values in decimal degrees, ordered west, south, east, north.

<img src="screens/en/map.png" width="196" alt="Offline PBM map"> <img src="screens/en/gps-map.png" width="196" alt="Simulated position marker">

### RSS and Atom

1. Open **Media → RSS → Add favorite**. Enter the direct URL of an RSS or Atom feed, which usually differs from the website address, and tap **Save favorite**.
2. Tap the address to open the feed. If it is not already in memory, the MAX downloads it over Wi-Fi or mobile data. Tap a headline to read the summary and link. Choose **Refresh** for the latest version or **Retry** after a failed attempt.
3. For automatic updates, tap the **RSS** row under a favorite and choose an interval from 1 to 1,440 minutes. Choose **Off** for manual updates only. **Maximum savings** pauses background updates. To delete an address, choose **Remove favorite**. When both Wi-Fi and mobile data are disabled, scheduled background updates wait until you enable a data service.

You can save up to 16 favorites and read up to 32 entries per feed, even while listening to the radio. The reader keeps up to three feeds in memory. Closing RSS in [Tasks](#task-manager) releases the feed data and pauses updates until you reopen it. Favorites and intervals stay saved.

<img src="screens/en/rss.png" width="196" alt="RSS and Atom reader"> <img src="screens/en/rss-add.png" width="196" alt="Add a feed">

### Media

Press **E** on Home, then **P** for Player, **S** for web radio, **L** for Library or **R** for RSS. Radio and feed updates need an IP connection.

<img src="screens/en/media.png" width="202" alt="Media menu">

**Local player**

Browse folders, open a track and tap `Play`. The player supports MP3 and 16-bit PCM WAV, mono or stereo, from 8 to 48 kHz. Stop playback on the same screen. You can also open µ-law AU and AMR-NB files. Playback continues when you switch apps.

<img src="screens/en/player.png" width="196" alt="Music browser"> <img src="screens/en/playback.png" width="196" alt="Local playback">

**Internet radio**

Save a direct HTTP or HTTPS URL for an MP3 stream. If a link opens the station website, look for its audio stream address. Redirects, playlists, AAC and HLS are unsupported. Radio keeps playing in the background. After a disconnect it retries every 3 seconds for up to 15 minutes. Stop cancels retries too.

<img src="screens/en/radio.png" width="196" alt="Internet radio"> <img src="screens/en/radio-add.png" width="196" alt="Add station">

**Stations and track details**

Keep up to 16 favorite stations. When a station supplies ICY metadata, the player shows the track title, station and bitrate. A counter shows bytes received during the current session.

<img src="screens/en/radio-favorites.png" width="196" alt="Saved stations"> <img src="screens/en/radio-playing.png" width="196" alt="ICY metadata and session traffic">

### Library

Read plain text, Markdown source, CSV files, logs and PBM images. Browse ZIP and EPUB archives and read small TXT, HTML or XHTML entries as text, up to 8 KiB. For PDFs, prepare pages on your computer first with [`scripts/prepare-document.py`](../scripts/prepare-document.py).

<img src="screens/en/library.png" width="196" alt="Library"> <img src="screens/en/reader.png" width="196" alt="Text reader">

[↑ Contents](#contents) · [Italiano](guide.it.md#6-mappe-feed-musica-e-lettura) · [Español](guide.es.md#6-mapas-noticias-música-y-lectura)

## 7. Files, motion, PING, TRACEROUTE and SSH

[Tools and web radio](#tools-and-web-radio) · [PING](#ping) · [Browse MAX drives](#browse-max-drives) · [Step counter](#step-counter) · [SSH-2 connection](#ssh-2-connection)

### Tools and web radio

- **PING** sends five ICMP requests to a host. See the replies, packet loss and minimum, average and maximum round-trip times.
- **TRACEROUTE** follows the route to an IPv4 destination, showing each responding router’s address and round-trip time for up to 30 hops.
- Open **Media → Stream** to listen to web radio. See [Media](#media) to add a station.

Open **Tools** and press **P** for PING or **T** for TRACEROUTE. Both apps use the active Wi-Fi or LTE connection.

<img src="screens/en/tools.png" width="158" alt="Tools"> <img src="screens/en/ping.png" width="158" alt="PING"> <img src="screens/en/traceroute.png" width="158" alt="TRACEROUTE"> <img src="screens/en/stream-icy.png" width="158" alt="Web radio">

### PING

PING and TRACEROUTE repeat until stopped. **Balanced** and **Eco quick** allow them to continue in the background. **Maximum savings** stops them when you leave the app. SSH sessions can stay open when you switch apps. Close the session when you are done.

Enter a hostname or IPv4 address and tap `Start`. Each row shows the round-trip time in milliseconds. RX/TX compares replies received with requests sent.

<img src="screens/en/ping.png" width="202" alt="PING">

**TRACEROUTE**

Enter a destination and start the trace. An asterisk marks a hop that did not reply in time. Later hops can still respond. An exclamation mark indicates an unreachable destination.

<img src="screens/en/traceroute.png" width="202" alt="TRACEROUTE">

### Browse MAX drives

Open **Utilities → Files**. Tap Internal, Modem or microSD to expand the tree. Tap again to collapse. Folders appear before files on each page. Internal paths start with `int:/` and card paths with `/`.

<img src="screens/en/files-drives.png" width="184" alt="Drives"> <img src="screens/en/files.png" width="184" alt="Folder tree">

**New folder**

Open the desired location, choose `New folder` and enter a name. Organize recordings, documents and maps without moving the card to a computer.

<img src="screens/en/new-folder.png" width="202" alt="New folder">

**Tap or hold**

Tap a file to open its viewer. Hold a file or folder for properties and actions. Unknown formats show the panel with **Open** disabled. A dash means a date is unavailable. Only empty folders can be deleted. The system folder `/jacce/` stays hidden.

<img src="screens/en/file-actions.png" width="196" alt="File actions"> <img src="screens/en/file-preview.png" width="196" alt="Text preview">

**Extract an archive entry**

Tap a ZIP and choose an entry to extract. Enter an unused path. Stored and Deflate entries up to 8 KiB are supported. Encrypted archives and ZIP64 are unsupported. EPUB files open in Library.

<img src="screens/en/archive.png" width="202" alt="ZIP entries">

**Rename, move and copy**

**Rename** changes only the name. **Copy as** accepts a full path. For multiple files, tap **Select**, mark the files and choose **Copy** or **Cut**. Open the destination and tap **Paste**. Review the list and confirm. Copying continues after you leave. Existing names block the transfer. Across drives, the MAX verifies each copy before removing the original.

<img src="screens/en/rename.png" width="196" alt="Rename destination"> <img src="screens/en/copy.png" width="196" alt="Copy destination">

<img src="screens/en/files-multi.png" width="184" alt="Selection"> <img src="screens/en/files-folder.png" width="184" alt="Destination"> <img src="screens/en/files-paste.png" width="184" alt="Confirmation">

> [!WARNING]
> **Modem** requires your PIN. Opening a supported file requires approval to copy it unencrypted to `/Modem/` on microSD. Anyone with the card can read it. Deleting modem system files may disable functions.

### Step counter

Choose a target between 1,000 and 20,000 steps. Stop and start counting without losing the total. Open `Advanced` to reset the counter.

<img src="screens/en/steps.png" width="202" alt="Steps and target">

**Motion wake**

Motion wake works even when step counting is off. Adjust it in **Settings → Device → Motion**. To enable fall alerts, open **Settings → Notifications → Emergency & SOS**, set an SMS or LXMF recipient and confirm that you want to enable fall detection.

<img src="screens/en/motion.png" width="202" alt="Motion controls">

### SSH-2 connection

Enter the host, user and password. To change port 22, open `Advanced`. Verify the SHA256 host key fingerprint with a trusted source before entering it. If the fingerprint differs, MAX stops before sending the password. Check the discrepancy with the server administrator before retrying.

<img src="screens/en/ssh.png" width="196" alt="SSH connection details"> <img src="screens/en/ssh-fingerprint.png" width="196" alt="Server fingerprint">

**Line terminal**

Send one line at a time, read the output and use `Interrupt` for Ctrl+C. Closing, locking, a call or an alarm can end the session. The client uses password authentication. SFTP and graphical terminal applications are unsupported.

<img src="screens/en/ssh-terminal.png" width="202" alt="Terminal status">

[↑ Contents](#contents) · [Italiano](guide.it.md#7-file-movimento-ping-traceroute-e-ssh) · [Español](guide.es.md#7-archivos-movimiento-ping-traceroute-y-ssh)

## 8. Games and scores

### Games menu

Open Games and pick a title. During play, `B` toggles music and `M` toggles sound effects. Press the space bar to pause or resume.

<img src="screens/en/games.png" width="202" alt="Games menu">

**Trail**

Steer with `W A S D` to collect signals. Each pickup lengthens the trail, leaving less room for the next turn. Avoid the edges and your own trail.

<img src="screens/en/trail.png" width="202" alt="Trail">

**Rebound**

Launch with `W` or Enter. Move the paddle with `A` and `D` to send the ball back at the targets. Watch your remaining lives and use `S` to pause.

<img src="screens/en/rebound.png" width="202" alt="Rebound">

**Stack**

Move with `A D` and turn with `P L`. Use `S` for a single step down or `W` for an instant drop. Press `O` or `H` to hold a piece. Fill complete rows to clear space.

<img src="screens/en/stack.png" width="202" alt="Stack">

### Pause and exit

The left touch key pauses play and asks before exiting. Press a key to resume. Confirming exit discards the current game.

<img src="screens/en/pause.png" width="202" alt="Exit confirmation">

**Local high scores**

Each game keeps its ten highest scores. If you qualify, enter three letters or digits before starting your next game.

<img src="screens/en/trail-scores.png" width="196" alt="Trail scores"> <img src="screens/en/stack-scores.png" width="196" alt="Stack scores">

[↑ Contents](#contents) · [Italiano](guide.it.md#8-giochi-e-classifiche) · [Español](guide.es.md#8-juegos-y-puntuaciones)

## 9. Settings, USB and battery life

[Find a setting](#find-a-setting) · [Power profiles](#power-profiles) · [Choose a USB mode](#choose-a-usb-mode) · [Install or update from your browser](#install-or-update-from-your-browser) · [Configure your MAX in the browser](#configure-your-max-in-the-browser) · [Transfer files over USB](#transfer-files-over-usb) · [Time zone and GNSS](#time-zone-and-gnss) · [Key feedback and defaults](#key-feedback-and-defaults) · [Authorize USB setup](#authorize-usb-setup) · [Lighting and screen refresh](#lighting-and-screen-refresh) · [Restart and power off](#restart-and-power-off)

### Find a setting

Press `S` on the Applications screen to open **Settings**. All four sections, **Find** and **?** fit on the first page. Open a section and scroll to see more options. The top-left arrow takes you back one level.

- **Device** covers language, clock, display, keys, motion and microphone. Change the PIN, create a backup or shut down the MAX here.
- **Connections** controls radios, SIM and calls, internet priority, GNSS and USB modes.
- **Notifications** lets you choose sounds, vibrations and lock screen previews. Set your SOS contacts here too.
- **Energy** shows battery status, runtime and power use. Choose a power profile here.

Tap **Find** and enter a term such as `PIN`, `LoRa` or `USB`. Tap a result to open the corresponding page. Use **?** for help.

<img src="screens/en/settings.png" width="196" alt="Settings menu"> <img src="screens/en/settings-search.png" width="196" alt="Settings search">

| Device | Connections |
| :---: | :---: |
| <img src="screens/en/settings-device.png" width="196" alt="Device"> | <img src="screens/en/settings-connections.png" width="196" alt="Connections"> |
| **Notifications** | **Energy** |
| <img src="screens/en/settings-notifications.png" width="196" alt="Notifications"> | <img src="screens/en/settings-energy.png" width="196" alt="Energy"> |

### Power profiles

Open **Settings → Energy → Power profile**. **Balanced** is the default. Choose **Eco quick** for more frequent checks or **Maximum savings** for less background activity. All three profiles keep your choice of radio services.

| Profile | Lights turn off after inactivity | Requested minimum CPU frequency in standby | Idle SSH / IRC receive intervals |
| --- | ---: | ---: | ---: |
| Eco quick | 45 s | 40 MHz | 30 / 50 ms |
| Balanced | 30 s | 20 MHz | 125 / 125 ms |
| Maximum savings | 15 s | 10 MHz | 250 / 250 ms |

The CPU values apply when the MAX is locked or asleep on battery power, with no mobile data session or active transfer. The MAX automatically selects a supported frequency and can run at up to 240 MHz. While a mobile data connection is opening, established or closing, only **Maximum savings** requests a 40 MHz minimum between tasks. Active transfers keep their usual timing.

The **Energy** screen shows the remaining charge and estimated runtime. For a standby estimate, leave the MAX locked for at least 10 minutes with the same radios active. Open **Battery life** to check current and standby consumption. Adjust the modem check interval in **Power saving**. Enable **Energy log** on microSD to [compare battery use on your MAX](energy.md) (in Italian). Turn it off after testing. See **Diagnostics** for detailed readings.

In **Utilities → Steps**, tap **Stop counting** to keep your current total. To turn off the sensor completely, also disable motion wake in **Device → Motion** and fall detection in **Notifications → Emergency & SOS**. This disables automatic fall alerts.

<img src="screens/en/energy.png" width="158" alt="Energy"> <img src="screens/en/energy-profiles.png" width="158" alt="Power profile"> <img src="screens/en/steps-stopped.png" width="158" alt="Steps paused"> <img src="screens/en/energy-help.png" width="158" alt="Help">

### Choose a USB mode

<img src="screens/en/usb-choice.png" width="196" alt="Charge only, Serial and Storage"> <img src="screens/en/usb-settings.png" width="196" alt="Default mode, timeout and file access">

The MAX shows the USB prompt when it detects power at the port, even from a wall charger. You can leave the MAX locked to charge it. For data transfers, use a trusted computer and a data cable.

Open **Settings → Connections → USB** to adjust how the MAX handles a connection. Use **Current mode** to reopen the prompt.

- Under **Default mode**, read the security warning and confirm before setting **Serial** or **Storage** as the default. If the MAX is unlocked, the computer could gain access to the port or files automatically when the countdown ends.
- **Selection timeout** starts at 10 seconds. Choose 1 to 120 seconds or set it to **0** to keep the prompt open without a countdown or automatic selection.
- Under **File access**, you can require the device passcode or a separate USB password for **Storage**, or turn off this extra check. If enabled, the check applies even after the timeout. Changing protection requires the device passcode. Use 6–64 printable ASCII characters for the separate password, with at least two distinct characters and no leading or trailing spaces. USB access control does not encrypt files.

**Unlock the MAX with your PIN to authorize Serial or Storage.** This also applies when the timer expires. Locking the MAX ends browser setup. If you have already authorized **Serial**, the port remains available while the MAX is locked and can resume after a software or USB reset on the same connection. The MAX starts locked. Wait for the computer to detect the port again, then reopen it in your program.

Use only a trusted computer. Unplugging the cable, shutting down the computer or suspending USB for an extended period can end the session even if charging continues. Choose **Charge only** to revoke access immediately. **Storage** and [USB tethering](USB-LTE.md) each need exclusive access to the port. [Modem maintenance](#modem-software) requires separate approval on the unlocked MAX.

<img src="screens/en/baseband-usb.png" width="196" alt="Confirmation for USB modem maintenance">

The built-in ROM bootloader operates independently of jacceOS. The computer may briefly detect a USB port during reset. To enter the bootloader, hold **BOOT**, press and release **RESET**, then release **BOOT**.

### Install or update from your browser

The [USB page](https://shapeless-knt.github.io/jacce/#en) always opens on **Install or update**. To change settings only, click [**Configure**](#configure-your-max-in-the-browser). Use a trusted computer and a browser with Web Serial support. Check the physical board for a **MAX with an A7682E modem**. USB identifies only the chip.

| Operation | When to choose it |
| --- | --- |
| **App update** | To keep settings, keys and files. Requires a recognized jacceOS app and a stable, active `app0` slot. |
| **Full installation** | To initialize a blank MAX or start over. **Erases all 16 MiB of internal flash.** Losing the original keys can make encrypted files on the card unreadable. |

**Already running the previous 0.5e?** Back up your MAX and choose **App update**. The installer recognizes the earlier image and writes only the app. You can also use [`scripts/update-app.py`](../scripts/update-app.py) with `--port` and your serial port. Run it first without `--write` to check the device and save a private flash copy. Add `--write` to install the update. Both methods preserve settings, keys and files.

**If the MAX has no backup menu**, copy the card’s files separately and choose **App update** first, if compatible. Back up from the updated version before proceeding with a full installation. If App update is unavailable and you want to keep your data, stop before erasing flash.

**Before a full installation**

**Back up to microSD before installation** is on by default. Complete these steps **before clicking Connect and check**.

1. On the MAX, go to **Settings → Device → [Backup & restore](#microsd-backup) → Create backup**. Enter the passcode only on the MAX, choose **Next → Restart** and keep the card inserted. When the lock screen returns, unlock the device and look for “Backup saved to /jacce.txt.” on the backup page.
2. Choose [**Storage**](#transfer-files-over-usb). In the browser, use **Select jacce.txt** to open `/jacce.txt` at the root of **jacce microSD**, or select a local copy of the same file. Keep a separate copy. The page checks the encrypted file’s structure on your computer without asking for your PIN or uploading the file. The MAX authenticates the contents during restore.
3. If you used Storage, safely eject every MAX drive from your computer. Wait for the restart and unlock the device. Creating a backup ends the serial session even if the cable stays connected. Select **Serial** again under **Connections → USB → Current mode**. Now check the box in the browser to confirm that this is the latest backup from **this MAX** and that you have switched back to Serial.

If you have no data to keep, for example on a blank MAX, clear **Back up to microSD before installation** and confirm **Proceed without a microSD backup** only if you accept losing your data and keys. The private flash backup is still required.

**Connect and write**

1. Keep the battery attached, close serial monitors and connect one MAX with a data cable. If the USB prompt appears, unlock the MAX and choose **Serial**. Confirm the model, click **Connect and check** and select the MAX USB Serial/JTAG port. The check restarts the device and pauses calls and messaging.
2. Before each write, click **Save and verify flash copy · 16 MiB** to save the 16 MiB flash image as a `.bin` file on your computer. It can contain keys and passwords. If the browser downloads it, select it again for a local comparison. This file excludes the microSD.
3. Review your selection. To update, click **Update only the app**. A full installation requires two confirmations. Click **I understand, continue**, then type `MAX` and click **Erase all flash and install** only if you intend to delete all internal data.
4. Keep the cable connected through final verification. The page checks the SHA-256 digest before writing and reads back the bytes afterwards. After restart, check **Settings → Device → General → About**. To recover your data after a full installation, set a local passcode and choose [**Restore backup**](#microsd-backup) on the MAX.

### Configure your MAX in the browser

1. Choose **Configure**. Fill in only the sections you want to change, even before connecting. **Check settings** validates the format locally. The browser does not read the settings stored on your MAX.
2. You can add one Wi-Fi network per transfer and configure LTE services, power profiles, sensors, display, keys and alerts. Under **Reticulum and RRC chat**, enter the TCP host and port, IFAC credentials if needed, and the 32-digit hexadecimal RRC destination. **Remove** clears IFAC on the selected interface only. **LoRa** has separate radio and IFAC settings.
3. Unlock the MAX and choose **Serial**. Connect in the browser and select the port. On the MAX, go to **Settings → Connections → USB**. Under **Configure from computer**, tap **Start → Yes**.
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

<img src="screens/en/drive-single.png" width="196" alt="Internal only"> <img src="screens/en/drive-double.png" width="196" alt="Internal and microSD">

**To finish transferring files**, wait for writes to complete and safely eject **all** MAX drives on the computer. If you see two drives, you can eject one and keep using the other. Once the MAX confirms ejection of the last drive to the computer, it restarts in **Charge only**. You can leave the cable connected. The USB prompt stays closed for this connection even if you set **Storage** as the default. To reopen it, go to **Connections → USB → Current mode**.

Some computers finish ejecting the drives without sending the eject command to the MAX. If the **Storage** screen stays open, unplug USB **only after** the computer confirms it is safe to remove all drives.

[Storage details](T-Deck-MAX.md#file-e-modalità-usb).

**Language**

In **Device → General → Language**, choose Italian, English or Spanish. Your choice takes effect immediately and is saved. Settings search also recognizes labels in the selected language.

<img src="screens/en/language.png" width="196" alt="Language choices"> <img src="screens/en/language-help.png" width="196" alt="Help with menu languages">

**Device name and shortcuts**

In **Device → General → About → Device name**, choose a name of up to 16 characters. LXMF, RRC, BT Chat and ESP-NOW use it unless you set a separate name. In **Device → Keyboard & buttons**, you can hide the shortcut letters on app icons.

<img src="screens/en/device.png" width="196" alt="General"> <img src="screens/en/device-name.png" width="196" alt="Device name">

### Time zone and GNSS

In **Device → General → Date & time**, select your local time zone for the calendar and alarms. Enable the GNSS receiver to correct the clock from satellites. After a complete loss of power, check the time before setting an alarm.

<img src="screens/en/clock.png" width="196" alt="Date and time"> <img src="screens/en/time-zone.png" width="196" alt="Time zone">

**Set the clock manually**

Without a network or satellite fix, enter the year, month, day, hour and minute in local 24-hour time. GNSS and NTP may correct the value if enabled.

<img src="screens/en/clock-entry.png" width="202" alt="Manual clock entry">

**Network time**

Enable automatic NTP, check the sync status and choose a server by name or IPv4 address. You can restore `pool.ntp.org`. Time sync uses an active IP link without opening LTE just for the clock. NTP here is unauthenticated.

<img src="screens/en/ntp.png" width="196" alt="Network time"> <img src="screens/en/ntp-server.png" width="196" alt="NTP server">

### Key feedback and defaults

Open **Notifications → Sounds & haptics** to set vibration and sound for typing and controls separately. Notification profiles remain independent. Under **Device → Keyboard & buttons**, choose `Restore defaults` to restore the initial button assignments.

<img src="screens/en/keys.png" width="196" alt="Key settings"> <img src="screens/en/keys-reset.png" width="196" alt="Restore defaults">

**BOOT side button**

When unlocked, assign one press to lock, return Home or do nothing. On the lock screen press BOOT once to sleep and again to wake. If the PIN pad is open, BOOT closes it. Five quick presses still open the emergency panel with any assignment.

<img src="screens/en/side-key.png" width="196" alt="Side key mapping"> <img src="screens/en/keys-help.png" width="196" alt="BOOT behavior">

**Three touch keys**

Customize the heart, circle and enter keys. Assign Back, Home, primary action, page up or down, LXMF, node status, sync, lock or voice note. Select `None` to disable a key.

<img src="screens/en/left-key.png" width="182" alt="Left touch key"> <img src="screens/en/center-key-lxmf.png" width="182" alt="Center key shortcuts"> <img src="screens/en/right-key-voice.png" width="182" alt="Right key voice note">

**Power and reset buttons**

The power button acts on the power circuit. `RST` resets the hardware and cannot be reassigned. Holding BOOT during reset enters firmware download mode.

<img src="screens/en/keys-reset-help.png" width="202" alt="Hardware reset help">

### Authorize USB setup

Connect a trusted computer, unlock the MAX and choose `Serial`. Select the port in the browser. On the MAX, open Connections → USB → Configure from computer. Tap `Start` and confirm. The receiving window lasts two minutes and accepts one configuration.

<img src="screens/en/usb-settings.png" width="196" alt="USB configuration"> <img src="screens/en/usb-consent.png" width="196" alt="USB consent">

**Review and apply**

Check the received values on the MAX. Passwords and passphrases are hidden. Tap `Apply` or cancel. Locking or leaving closes the session. Check network status and saved settings afterward.

<img src="screens/en/usb-review.png" width="202" alt="Review before applying">

### Lighting and screen refresh

Adjust the frontlight in **Device → Display & text**. For the keyboard, open **Device → Keyboard & buttons → Keyboard light**. If traces of an earlier screen remain, choose `Clean the screen` to force a full e-paper refresh.

<img src="screens/en/display.png" width="196" alt="Display and fonts"> <img src="screens/en/refresh.png" width="196" alt="Full display refresh">

**Fonts and readability**

Preview Open Sans, Atkinson, DejaVu Mono and ProgCleanCo. Choose compact, standard or large text. The status bar keeps its own size and buttons fit their labels to the available space.

<img src="screens/en/fonts.png" width="196" alt="Font families"> <img src="screens/en/font-size.png" width="196" alt="Text size">

**Built-in wallpapers**

Select the shelter, dish or Cyberdeck. Return to the lock screen to see how the picture, clock and date fit together.

<img src="screens/en/wallpapers.png" width="182" alt="Wallpaper picker"> <img src="screens/en/wallpaper-dish.png" width="182" alt="Dish wallpaper"> <img src="screens/en/wallpaper-cyberdeck.png" width="182" alt="Cyberdeck wallpaper">

**Custom wallpaper**

Prepare a 240 × 320 one-bit monochrome BMP with [`scripts/lockscreen-wallpaper.py`](../scripts/lockscreen-wallpaper.py). Copy it to `/jacce/lockscreen.bmp` on microSD and choose `Import from SD`. Anyone can see the picture without the passcode.

<img src="screens/en/wallpaper-import.png" width="202" alt="Import wallpaper">

**About**

Open **Settings → Device → General → About** to see the jacceOS version and modem model. Scroll past the credits to check the battery level and whether a microSD card is present.

<img src="screens/en/about.png" width="202" alt="About jacceOS">

### Restart and power off

Open **Settings → Device → Restart & power off** to restart or shut down. Unplug USB power for a full shutdown. The panel retains its last image without power. Hold the power button to start again.

<img src="screens/en/power.png" width="196" alt="Power menu"> <img src="screens/en/off.png" width="196" alt="Shutdown screen">

**Sleep**

On battery power, a prolonged network search stops blinking once the lock screen has been idle for the time set by the [power profile](#power-profiles). Signal strength and the network indicator still update. The clock and notifications update in place.

Press BOOT once on the lock screen. In sleep, the clock stops refreshing on screen and the lights go out. Tap the display or use motion wake if enabled. The device returns to the lock screen. Active radios and services may continue drawing power.

<img src="screens/en/sleep.png" width="202" alt="Sleep screen">

[↑ Contents](#contents) · [Italiano](guide.it.md#9-impostazioni-usb-e-autonomia) · [Español](guide.es.md#9-ajustes-usb-y-autonomía)

## 10. Wi-Fi, LTE and SIM

[Signal strength](#signal-strength) · [LTE in Quick controls](#lte-in-quick-controls) · [Connectivity and battery life](#connectivity-and-battery-life) · [Connections](#connections) · [Modem and network registration](#modem-and-network-registration) · [SIM status, PIN and PUK](#sim-status-pin-and-puk) · [APN and mobile data](#apn-and-mobile-data) · [Modem software](#modem-software) · [AT console](#at-console)

### Signal strength

**Wi-Fi in the status bar.** On the Home and lock screens, in menus and in apps, the Wi-Fi icon is crossed out when off, gray when on but disconnected, and blinks like LTE while connecting. Signal bars use the same thresholds as **Settings → Connections → Wi-Fi** without extra scans.

| Bars | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Signal (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 or unknown |

- **Mobile network.** The bars show signal strength and the badge identifies the current network. The MAX distinguishes cellular search, no signal and modem off. See the [hardware guide](T-Deck-MAX.md).
- **SMS and data.** SMS supports accents and multipart messages. Choose the [SIM Internet profile](apn-directory.md), check data usage and [share LTE over USB](USB-LTE.md).

### LTE in Quick controls

Tap the status bar, then the top-left tile. Choose your services or, with the modem on, open **Network technology** to change your preference. The same services are available under **Settings → Connections → Cellular → Cellular services**.

| Choice | Services on the MAX |
| --- | --- |
| **Off** | Modem off. |
| **Data only** | Mobile data only. You can read saved texts. The MAX disables outgoing ordinary calls and SMS sending. |
| **Voice and SMS** | Calls and SMS without mobile data. |
| **Voice, SMS and data** | Calls, SMS and data. |

**Data only is a device setting.** The network may still deliver calls and messages. The MAX silences incoming calls without rejecting them and stores incoming SMS without alerts. Calls may appear as missed. Select **Voice and SMS** or **Voice, SMS and data** to make calls and send texts. Emergency controls remain available. When you enable data again, the MAX remembers your choice of **On demand** or **Always on**.

### Connectivity and battery life

**Network startup and recovery.** When the MAX restarts with a powered modem, it checks for an existing CMUX command channel before using the power key. After a call or modem recovery, a pending data request can resume as soon as the line is free. The firmware never redials the number.

**LTE data.** If the modem repeatedly rejects IPv4 negotiation on a dual-stack profile, the MAX can switch to IPv4 on the same Internet APN. It checks the SIM, IMS registration and pending operations first. The change briefly restarts the radio and can interrupt service. It leaves the IMS profile intact.

**Receiving calls with the screen locked.** Select **Voice and SMS** or **Voice, SMS and data**. The modem can signal calls and messages while the CPU sleeps. Under **Energy → Power saving → Modem check interval**, choose the limit for the backup check. In standby the interval also depends on the power profile. Choose **3 s** for frequent checks if the wake signal is unreliable. Longer intervals may miss short calls in that case. Service and VoLTE depend on coverage, SIM, carrier and modem.

### Connections

Open **Settings → Connections** to turn on Wi-Fi, BLE, LoRa and GNSS. Select **Cellular** for the modem and SIM. On a fresh setup, Wi-Fi, modem power and mobile data start off. Enable the connections you need, then choose which one apps should try first in **Internet priority**.

<img src="screens/en/connections.png" width="202" alt="Connections menu">

**Saved Wi-Fi networks**

jacceOS tries up to eight saved networks in the order shown, starting with the most recently added. Tap a network to change its IP settings or forget it. Wi-Fi passwords are stored in plaintext on the device.

<img src="screens/en/wifi.png" width="196" alt="Wi-Fi status"> <img src="screens/en/wifi-saved.png" width="196" alt="Saved network actions">

**Scanning and hidden networks**

Choose `Add network` and scan. For a hidden network, open `Other network` and enter the exact name and password. Leave the password blank only for an open network.

<img src="screens/en/wifi-scan.png" width="196" alt="Scan for networks"> <img src="screens/en/wifi-hidden.png" width="196" alt="Hidden network">

**DHCP and static IPv4**

DHCP assigns the address and DNS automatically. For a manual configuration enter an unused address, mask, gateway, primary DNS and an optional secondary DNS. Each network keeps its own settings.

<img src="screens/en/wifi-ip.png" width="196" alt="DHCP and static options"> <img src="screens/en/wifi-static.png" width="196" alt="Static IPv4 form">

### Modem and network registration

Open **Settings → Connections → Cellular** to check the current network and signal. If the modem is off, choose a service under **Cellular services**. To change networks, use an unlocked SIM and wait for calls and other modem operations to finish.

**Network technology** sets the networks the modem may use. Choose **Automatic** for both 4G LTE and 2G GSM, **4G LTE only** for LTE cells or **2G GSM only** for GSM cells. Tap **Apply** to confirm. Calls on LTE alone require VoLTE. The GSM network negotiates GPRS or EDGE for data. There is no separate switch for either one. Available choices depend on the modem.

The check mark shows the preference confirmed by the modem. **Current network** and the label at the top left of the signal bars show the detected technology. **2G** means GSM, **G** means GPRS, **E** means EDGE and **4G** means LTE. The label disappears if registration is lost or the modem reports conflicting information during a handover. To check internet access, look at **Data link** in **Diagnostics** and refresh a feed over mobile data with Wi-Fi off.

**2G availability.** You need GSM coverage, access for your SIM and packet service from your carrier for data. A confirmed preference does not guarantee registration. If the modem stops responding after a 2G selection, the MAX may try to recover using **Automatic**. Check the actual network before relying on service.

**Network selection** controls which carrier to use. It is independent of the radio technology.

1. Tap **Automatic** and confirm to let the modem and SIM choose.
2. For manual selection, tap **Scan networks**. The modem checks its status, disconnects temporarily and tries to restore the previous selection after the search. **This may take several minutes and delay calls, including SOS.** Start when you can do without service.
3. Check each network’s name, numeric code and technology. The same carrier can appear more than once. Tap a selectable network, confirm and wait for the result. Your SIM needs permission to join. Roaming charges may apply.
4. Manual selection stays with that SIM. If you leave coverage, return to **Automatic**. If you still have no signal, check **Network technology** too.

To choose a particular GSM network while allowing both radio technologies, leave **Network technology → Automatic** selected. Under **Network selection → Scan networks**, choose your carrier’s **GSM** or **EDGE** entry and tap **Apply**. An available entry means the MAX detected the network. Wait for registration before using data. To let the modem choose freely again, set **Network selection** to **Automatic** as well.

If the modem shuts down unexpectedly, **Restart modem** lets you try again without changing your voice or data settings. For a voltage alert, check the battery and power first. If the modem is still on, wait for stable power before switching it off and back on in **Cellular services**.

Check **Phone → Voice & IMS** for VoLTE availability. **Mobile data** includes [APN and connection settings](#apn-and-mobile-data) and **Data usage**.

The screenshots show sample networks in the simulator.

<img src="screens/en/radio-technology.png" width="196" alt="Network technology"> <img src="screens/en/operator-scan.png" width="196" alt="Network selection"> <img src="screens/en/quick-gsm.png" width="196" alt="GSM quick controls">

If the modem stops responding during registration, open **Cellular → Network technology** or **Network selection → Network recovery**. Choose **Automatic** or **4G LTE only** and confirm. The modem saves this choice. The phone checks the SIM, applies the choice as soon as the modem responds and reads it back. Confirming the mode does not guarantee coverage. If a search succeeds but reconnection fails, the list stays visible with a warning until the session or SIM changes.

<img src="screens/en/recover-network.png" width="196" alt="Mobile network recovery">

<img src="screens/en/mobile.png" width="196" alt="Cellular"> <img src="screens/en/modem-off.png" width="196" alt="Modem shutdown">

### APN and mobile data

1. Open **Settings → Connections → Cellular → Mobile data → Access point** to check the profile. Before changing it, select **Cellular services → Voice and SMS**, finish any calls and wait for data to disconnect. Keep the modem on and the SIM unlocked.
2. Choose **Recheck APN** for an automatic check or **Manual APN** to enter your carrier’s internet APN. Use up to 62 letters, digits, dots or hyphens. Leave out passwords, IMS and MMS profiles. Save and confirm. The radio may restart.
3. Check the value read back from the modem, then enable the data services you want. **IPv4 for PPP** limits the profile to IPv4 and may interrupt IPv6 and VoLTE. Use **Recheck APN** to restore IPv4 and IPv6 on the saved profile.

**On-demand mobile data**

Select **Data only** or **Voice, SMS and data**. Choose **On demand** under **Settings → Connections → Cellular → Mobile data → Connection**. If your internet priority allows it, apps, syncs and messages queued for 15 seconds can start a mobile data session. **Periodic sync** is off by default. Choose 15 or 30 minutes, one hour or two hours. To keep the connection open, choose **Always on**, which uses more battery.

<img src="screens/en/mobile-data.png" width="202" alt="Mobile data modes">

### SIM status, PIN and PUK

Open **Settings → Connections → Cellular → SIM**. Refresh SIM information to check the network, provider and remaining attempts where available. Enter the SIM PIN when requested. To unblock the SIM use the carrier’s PUK and confirm a new PIN. Repeated mistakes can permanently block the card.

<img src="screens/en/sim.png" width="182" alt="SIM status"> <img src="screens/en/sim-pin.png" width="182" alt="SIM PIN"> <img src="screens/en/sim-puk.png" width="182" alt="SIM PUK">

**Modem diagnostics**

Open **Settings → Connections → Cellular → Diagnostics**. Check the carrier, active technology, data link, APN and VoLTE availability. For details, select **Network & signal**, **Registration**, **SMS** or **Recent events**. Refresh the readings as needed.

<img src="screens/en/modem.png" width="202" alt="Simulated modem diagnostics">

### Modem software

Open **Settings → Connections → Cellular → Modem** to read the model and revision. Tap **Supported features** to see which commands the modem recognized. **+** means available, **−** unavailable and **?** untested. Support for a GSM or IMS command does not guarantee network service.

Updating jacceOS leaves modem software unchanged. To update the modem, obtain an official LFOTA differential package, called a *delta*, for the exact hardware variant, source revision and target revision. Downgrades and branch changes require a dedicated delta and manufacturer approval. A full MADL image requires the modem’s native USB port. Never use it as a delta.

1. Finish calls, SIM operations and tethering. Select **Cellular services → Voice and SMS**, wait for data to disconnect and connect USB with the battery at 60% or higher. Maintenance suspends all calls, including emergency calls. Keep another phone available.
2. Open **Modem → Firmware** and choose one transfer method.
   - **From microSD**, prepare `/lfota.bin` and `/jacce/lfota.txt` with the [maintenance utility](baseband-cli.md) and choose **Check microSD delta**. If the manifest specifies an HTTPS address, you can instead check the date, time and connection and choose **Download delta**. Check **Verified target** before choosing **Install delta → Start**.
   - **Over serial**, select **Serial**, close other programs using the port and tap **Baseband USB → Start**. Run `scripts/jacce-baseband.py` with `--port` and the port name. Add `--offline` to read only the revision and LFOTA support. For a transfer, follow the [catalog instructions](baseband-cli.md#con-il-computer). Authorize each new session on the MAX.
3. Before writing, compare the operation, revisions and SHA-256 on the display with information obtained from the supplier through an independent channel. If all details match, hold **BOOT** for 3 seconds within 90 seconds. When in doubt, let the prompt expire. Keep power, cable and card connected until the final revision check.

### AT console

Open **Settings → Connections → Cellular → Modem → AT console**. **Command list** offers 30 queries in five groups. You can also type or edit a single line of up to 160 ASCII characters. Use uppercase for the command name. Try `AT+CSQ` for signal strength or `AT+CGPADDR=1` for the IP address of the first context. Tap **Send** and read the reply. Support varies by modem version.

<img src="screens/en/at-console.png" width="196" alt="AT command"> <img src="screens/en/at-groups.png" width="196" alt="Command categories"> <img src="screens/en/at-reply.png" width="196" alt="Modem response">

Commands that can change modem settings require confirmation. They may disrupt service or persist changes outside the jacce backup profile. Keep credentials out of commands and protect replies containing personal information. Send one command at a time. Use the dedicated menus for networks, SIM, SMS and calls. The console restricts interactive commands and commands that interfere with modem communication.

**USSD services**

Enter a carrier-provided code to query a service. Read the reply or cancel the request on the SIM page. Availability depends on your network and modem. SIM Toolkit applications are unsupported.

<img src="screens/en/ussd.png" width="196" alt="USSD request"> <img src="screens/en/ussd-reply.png" width="196" alt="USSD response">

**Data usage**

Open **Cellular → Mobile data → Data usage**. Check PPP bytes received and sent over the mobile network. Lifetime, current month and resettable totals are separate. `Reset counter` clears only the resettable figure. The monthly total needs a valid date. Counts exclude Wi-Fi, voice and SMS and can differ from carrier billing.

<img src="screens/en/data-totals.png" width="196" alt="Received and transmitted bytes"> <img src="screens/en/data-reset.png" width="196" alt="Confirm partial reset">

**USB tethering**

With mobile data active and the USB cable connected, finish calls and modem operations. In **Settings → Connections → USB → USB tethering**, choose **RNDIS** or **ECM** according to your computer’s support, then confirm. Sharing stops USB serial and may incur data charges. To stop sharing, reopen the same option and confirm the restart.

[↑ Contents](#contents) · [Italiano](guide.it.md#10-wi-fi-lte-e-sim) · [Español](guide.es.md#10-wi-fi-lte-y-sim)

## 11. LoRa and Reticulum settings

[Gravity and Reticulum routes](#gravity-and-reticulum-routes) · [LoRa radio and profile](#lora-radio-and-profile) · [TCP transport node](#tcp-transport-node) · [IFAC access codes](#ifac-access-codes)

### Gravity and Reticulum routes

Open **Settings → Connections → Reticulum → Routing**. Enter a signed 32-bit integer for **LoRa**, **TCP via Wi-Fi** and **TCP via LTE**, then tap **Save**. All three default to `0`. Keep them at zero to use the default route preferences.

In this example, LoRa is set to `1`, TCP via Wi-Fi to `2` and TCP via LTE to `-1`. On equivalent routes the MAX favors TCP over LoRa when using Wi-Fi, and LoRa over TCP when using LTE.

When two announces have the same emission timestamp and the new route has the same number of hops or fewer, a strictly higher Gravity value can make the new route preferable. A newer announce still takes priority. **Connections → Internet priority** selects the IP connection separately. Only the active uplink counts for TCP.

<img src="screens/en/quick-controls.png" width="196" alt="Quick controls with voice, SMS and data"> <img src="screens/en/gravity.png" width="196" alt="Gravity for LoRa and TCP">

### LoRa radio and profile

Open **Settings → Connections → LoRa**. You can leave reception on and disable transmission separately. Check the region, frequency, bandwidth, spreading factor and coding rate. Nodes need compatible parameters. This page shows the radio profile set in the firmware.

<img src="screens/en/lora.png" width="196" alt="LoRa radio settings"> <img src="screens/en/lora-profile.png" width="196" alt="Radio profile">

**Antenna and power**

Open **Connections → LoRa** for **Transmit power** and **Antenna**. If using SMA, connect an antenna suited to the band before selecting it. Check the antenna, radiated power and airtime allowed in your location before enabling transmission. Values shown are simulator examples.

<img src="screens/en/lora-power.png" width="196" alt="Transmit power"> <img src="screens/en/lora-antenna.png" width="196" alt="Antenna choices">

**Identity and announces**

Open **Connections → Reticulum**. Review the LXMF name and address. In **Announcements**, advertise the node every 30 minutes or every one, two or six hours. If you turn periodic announces off, you can still send one manually from the LXMF node panel.

<img src="screens/en/reticulum.png" width="196" alt="Reticulum settings"> <img src="screens/en/announce.png" width="196" alt="Announce interval">

### TCP transport node

Open Settings → Connections → Reticulum → IP transport and enter the host and port supplied by the operator. This link carries Reticulum traffic. To join a room you must also choose an RRC hub. Clear the host field to remove the TCP node.

<img src="screens/en/reticulum-ip.png" width="196" alt="Reticulum over IP"> <img src="screens/en/tcp-node.png" width="196" alt="TCP transport details">

**Internet priority**

Open **Settings → Connections → Internet priority**. Check the active connection, then choose which link to try first, Wi-Fi or cellular. You can also restrict access to one of them. The choice applies to all apps. Enable each connection separately. Reticulum uses one IP link at a time.

<img src="screens/en/uplink.png" width="202" alt="Internet priority">

**Propagation node**

Open **Reticulum → Propagation node**. Automatic selection looks for a node that can store LXMF messages while you are unreachable. Check which node was found and tap `Sync now` to retrieve messages without waiting for a scheduled sync.

<img src="screens/en/propagation.png" width="202" alt="Propagation sync">

### IFAC access codes

In **Connections → Reticulum → Security**, set the network name and passphrase separately for LoRa and TCP. Match the other nodes on each interface. Leave both fields empty to disable IFAC for that interface.

<img src="screens/en/ifac-lora.png" width="196" alt="LoRa IFAC"> <img src="screens/en/ifac-tcp.png" width="196" alt="TCP IFAC">

**Stamps and ratchet keys**

Requiring stamps discards announces and path requests without a valid stamp. Ratchets are required by default, so messages addressed to you must use a ratchet key except over an established link. Some peers may be incompatible.

<img src="screens/en/reticulum-advanced.png" width="196" alt="Security"> <img src="screens/en/ratchet-help.png" width="196" alt="Stamp and ratchet help">

[↑ Contents](#contents) · [Italiano](guide.it.md#11-lora-e-impostazioni-reticulum) · [Español](guide.es.md#11-ajustes-de-lora-y-reticulum)

## 12. Notifications, ringtones and vibration

[Reading and notifications](#reading-and-notifications) · [Alerts and SOS](#alerts-and-sos) · [Per-event profiles](#per-event-profiles) · [Built-in ringtones](#built-in-ringtones) · [Vibration patterns](#vibration-patterns)

### Reading and notifications

<img src="screens/en/lockscreen.png" width="158" alt="Lock screen"> <img src="screens/en/lock-message.png" width="158" alt="Notification"> <img src="screens/en/unlock.png" width="158" alt="Unlock"> <img src="screens/en/lock-opened.png" width="158" alt="Message">

- **Lock screen notifications.** The wallpaper stays clear until there is an alert. Tap the card, drag the arrow to the right, then enter your PIN to open the selected message. In **Settings → Notifications → Banners & previews**, choose hidden, counts only or a text preview.

When the MAX is unlocked, choose **Tap for details** on a long system alert to read the full text. Message alerts open the conversation.

### Alerts and SOS

Open **Settings → Notifications**. Under **Sounds & haptics**, adjust sound and vibration for the device and choose your key feedback. Muted alerts can still vibrate if vibration is on both here and in the event profile.

<img src="screens/en/alerts.png" width="196" alt="Notifications"> <img src="screens/en/notifications.png" width="196" alt="Notification settings">

**Previews**

In **Banners & previews**, choose whether to show message banners. On the lock screen, hide notifications, show counts only or include a line of text. The e-paper display can retain its last image while asleep.

<img src="screens/en/lock-settings.png" width="196" alt="Notifications"> <img src="screens/en/lock-options.png" width="196" alt="Previews">

### Per-event profiles

Open an event and select silent, sound only, vibration only or both. Use `Test` to hear and feel how that profile behaves.

<img src="screens/en/message-alerts.png" width="196" alt="Call and message profiles"> <img src="screens/en/alert-mode.png" width="196" alt="Alert modes">

**SMS, LXMF and BT Chat**

Open **Notifications → Messages**. Give cellular texts, private mesh messages and BT Chat distinct alerts. You can identify a channel from the sound or rhythm even while the screen is locked.

<img src="screens/en/alert-sms.png" width="182" alt="SMS profile"> <img src="screens/en/alert-lxmf.png" width="182" alt="LXMF profile"> <img src="screens/en/alert-bluetooth.png" width="182" alt="BT Chat profile">

**RRC room profiles**

Open **Notifications → RRC channels**. Set a common profile and customize individual rooms after joining. jacceOS stores up to 12 overrides by hub address and room name. Restore the channel default to remove an override.

<img src="screens/en/room-alerts.png" width="196" alt="Room overrides"> <img src="screens/en/alert-rrc.png" width="196" alt="RRC profile">

**Incoming and missed calls**

Open **Notifications → Calls**. Set a ringtone and a separate missed-call alert. While ringing, press a physical key to silence the alert without answering.

<img src="screens/en/alert-call.png" width="196" alt="Incoming call profile"> <img src="screens/en/alert-missed.png" width="196" alt="Missed call profile">

**Battery and charging**

In **Notifications → System alerts**, distinguish a low battery from the start of charging. Leave one silent and assign a vibration or tune to the other.

<img src="screens/en/device-alerts.png" width="196" alt="Device alert profiles"> <img src="screens/en/alert-battery.png" width="196" alt="Low battery profile">

**Warnings, falls and send failures**

Open **System alerts** to set alerts for public warnings or possible falls. For a failed send, open **Messages → Delivery failed**. Set up fall detection and recipients separately in **Emergency & SOS**.

<img src="screens/en/alert-public.png" width="182" alt="Public warning profile"> <img src="screens/en/alert-fall.png" width="182" alt="Fall profile"> <img src="screens/en/alert-failed.png" width="182" alt="Send failure profile">

**Cell broadcast warnings**

When the modem receives a compatible public warning, jacceOS shows the text and message ID even while locked. A call takes priority. Mark the message as read to dismiss it. Reception is not guaranteed.

<img src="screens/en/cell-broadcast.png" width="202" alt="Simulated cell broadcast">

### Built-in ringtones

Choose from eleven melodies. Their names reflect the default events, but you can assign any tune to any profile.

<img src="screens/en/ringtones.png" width="182" alt="Message ringtones"> <img src="screens/en/ringtones-calls.png" width="182" alt="Call ringtones"> <img src="screens/en/ringtones-device.png" width="182" alt="Device ringtones">

**WAV alerts on microSD**

Place files in `/jacce/ringtones/` and select `Select WAV from SD` in the profile. Use 16-bit little-endian PCM, mono or stereo, at 8 or 16 kHz. The alert uses up to eight seconds. If the file is missing or invalid the built-in tune plays instead.

<img src="screens/en/call-alerts.png" width="196" alt="Call profiles"> <img src="screens/en/alert-charging.png" width="196" alt="WAV selector in an alert profile">

**Compose a melody**

Set the tempo in BPM. Use `1–7` for notes, `0` for a rest, `8/9` for length, `*` for octave, `#` for a sharp and `.` for a dotted note. Undo the last step, preview and save up to 24 events in eight seconds.

<img src="screens/en/melody.png" width="196" alt="Melody editor"> <img src="screens/en/melody-help.png" width="196" alt="Composer controls">

### Vibration patterns

Pair one of eleven vibration patterns with your chosen sound or use it alone. Change the rhythm without changing the ringtone.

<img src="screens/en/vibrations.png" width="182" alt="Message vibration patterns"> <img src="screens/en/vibrations-calls.png" width="182" alt="Call vibration patterns"> <img src="screens/en/vibrations-device.png" width="182" alt="Device vibration patterns">

**Compose a vibration**

Alternate pulses and pauses of 60–1,500 milliseconds each. For instance, `250,100,250` creates two short pulses. Test and save a sequence of up to 24 intervals within eight seconds.

<img src="screens/en/vibration.png" width="202" alt="Vibration editor">

[↑ Contents](#contents) · [Italiano](guide.it.md#12-notifiche-suonerie-e-vibrazioni) · [Español](guide.es.md#12-notificaciones-tonos-y-vibración)

## 13. Locking, privacy and emergencies

[microSD backup](#microsd-backup) · [Moving to a new generation](#moving-to-a-new-generation) · [Automatic lock](#automatic-lock) · [Radio silence](#radio-silence) · [SOS limitations](#sos-limitations) · [Fall detection](#fall-detection)

### microSD backup

Insert a writable microSD before startup. Connect power and check that the battery is at least 20% charged and at 3.5 V or higher. Save your changes and finish calls, recordings, chat sessions and transfers. Open **Settings → Device → Backup & restore**. Stay on this page while the MAX reads the settings. The maintenance restart pauses phone service and radios. Keep power connected and the card inserted until the lock screen returns.

<img src="screens/en/backup-menu.png" width="196" alt="microSD backup"> <img src="screens/en/backup-restore.png" width="196" alt="Current and backup codes"> <img src="screens/en/backup-confirm.png" width="196" alt="Confirm restore">

1. Choose **Create backup**, enter your device passcode, select **Next** and confirm the restart. The verified file replaces `/jacce.txt` at the card root. Keep the original passcode even if you later change it.
2. Choose **Restore backup** and enter both the current passcode and the backup passcode, even if they match. Set a local passcode first on a new MAX. Confirm only after checking the card. Newer data will be lost.
3. Unlock with **the backup passcode**. Reopen this page to see the result. If recovery is pending, reinsert the same card, connect power and let the MAX finish.

Version 0.5e saves settings and data in one encrypted **JBK5** text file, `/jacce.txt`. Keep a second copy in a secure place and transfer the file without editing it or converting line endings. Only if the file is absent does the MAX look for `/jacce.jbk` in formats JBK1 through JBK4. Restoring also reinstates automatic call recording rules previously authorized and active in the backup.

**APN and call volume.** With the original SIM inserted, jacce reads both automatically after confirmation. No call or manual APN entry is required. If the modem was off, it may briefly turn on and connect to the network. Radio silence keeps it off and allows only previously verified values. You can cancel during the read. The SIM profile also stores the radio technology and automatic or manual network selection. An older archive cannot recover settings it never recorded.

Restoring replaces settings, identities, keys, messages, internal data and the entire `/jacce`, `/Voice` and `/.jacce051` folders. Before confirming, save anything you want to keep on another card. The operating system, modem firmware, SIM-only data, AT parameters outside managed profiles and personal files outside jacce folders are excluded. [Contents and space requirements](backup.md).

### Moving to a new generation

1. Create a fresh backup with 0.5e and check the result on the backup page. Set the original card aside. For the first startup, prepare another microSD with only `/jacce.txt` and enough free space to reconstruct the data.
2. To move from a 4 MiB to an 8 MiB application slot, follow the installation instructions for the target release. It must explicitly support **JBK5** and 0.5e data. An app-only update keeps the existing partition layout.
3. Create a local passcode if prompted, restore the backup and unlock the MAX with the backup passcode. Check messages, identities, LoRa settings, alarms and recordings. Avoid running two devices with the same identity at the same time.
4. The backup page shows the local result and modem status separately. With the original SIM inserted and the modem on, wait for the APN, IP family and network preferences to be checked before using data or making calls. For multiple profiles, insert each SIM in turn. A profile remains pending until its matching SIM is present.

### Automatic lock

In **Device → Security & privacy → Auto-lock**, choose 30 seconds, one minute or five minutes. To lock immediately, use `Lock now` or BOOT with its default assignment.

<img src="screens/en/security.png" width="196" alt="Security menu"> <img src="screens/en/lock-timeout.png" width="196" alt="Lock timeout">

**Change the passcode**

Enter the current passcode, choose a new one and repeat it for confirmation. The device passcode is separate from the SIM PIN.

<img src="screens/en/screen-lock.png" width="196" alt="Screen lock"> <img src="screens/en/change-code.png" width="196" alt="Change passcode">

**Data protection**

The lock restricts access to the interface. jacceOS encrypts new phone journal entries on microSD using AES-GCM. This protection does not extend to flash storage, other files or physical access through USB or JTAG.

<img src="screens/en/lock-now.png" width="196" alt="Lock now"> <img src="screens/en/screen-lock-help.png" width="196" alt="Screen lock limitations">

### Radio silence

Turn on **Settings → Connections → Radio silence** to block new LoRa transmissions, turn off Wi-Fi and request modem shutdown. A LoRa transmission already in progress may finish. A confirmed emergency call can temporarily reactivate the modem.

<img src="screens/en/privacy.png" width="196" alt="Radio silence"> <img src="screens/en/privacy-help.png" width="196" alt="Radio silence help">

**Voice-note microphone**

Open **Device → Microphone & voice notes**. Disable new voice-note recordings. This software setting leaves the microphone physically connected. The modem handles the call microphone separately.

<img src="screens/en/microphone-help.png" width="202" alt="Microphone help">

### SOS limitations

> [!CAUTION]
> **Keep a working phone available. Never make test calls to emergency numbers.** The emergency functions have no end-to-end hardware validation. Network availability, power, coverage and modem state can prevent calls or alert delivery.
>
> Fall detection can send alerts to the contacts you choose. **It never calls 112 automatically.**

<img src="screens/en/emergency.png" width="196" alt="Emergency settings"> <img src="screens/en/emergency-help.png" width="196" alt="Emergency control help">

**Emergency contact**

Open **Settings → Notifications → Emergency & SOS**. Select a number from Contacts or enter 6–15 digits with an optional leading `+`. This contact is used by the SOS slider and, if enabled, by fall alert texts. The number stays hidden on the locked screen.

<img src="screens/en/emergency-contact.png" width="196" alt="Select phone contact"> <img src="screens/en/emergency-number.png" width="196" alt="Emergency phone number">

**LXMF recipient**

Choose a mesh contact or enter the destination’s 32 hexadecimal digits. The LXMF recipient can differ from the phone contact. Check both addresses before enabling alerts.

<img src="screens/en/emergency-peer.png" width="196" alt="Select mesh contact"> <img src="screens/en/emergency-destination.png" width="196" alt="LXMF recipient">

**Emergency panel**

Press BOOT five times quickly, even while locked. Opening the panel alone places no call. Separate sliders let you call the SOS contact, request 112 or power off. Start on the left knob and lift your finger at or beyond three quarters of the track. To cancel, slide back to the middle before lifting.

<img src="screens/en/sos.png" width="202" alt="Emergency sliders">

**Emergency call**

To dial from the PIN screen, tap [Emergency](#emergency). The call uses the cellular modem. You can adjust the volume and hang up. Once connected, you can also mute the microphone. The image shows a simulation. If the device fails, use another phone immediately.

<img src="screens/en/sos-confirm.png" width="196" alt="Number entered in the simulator"> <img src="screens/en/emergency-call.png" width="196" alt="Simulated emergency call">

### Fall detection

Open **Notifications → Emergency & SOS**. Set at least one recipient and choose SMS, LXMF or both. The sensor looks for reduced acceleration followed by impact and stillness. It can miss a fall or trigger when the device is dropped. It is not a medical device.

<img src="screens/en/fall-alerts.png" width="202" alt="Fall alert options">

**Cancel a false alarm**

You have ten seconds to cancel using the slider. jacceOS then attempts to notify the selected recipients, respecting radio silence. The last GPS fix and its UTC timestamp may be stale or missing. **Fall detection never automatically calls 112.**

<img src="screens/en/fall-countdown.png" width="202" alt="Fall alert countdown">

[↑ Contents](#contents) · [Italiano](guide.it.md#13-blocco-privacy-ed-emergenze) · [Español](guide.es.md#13-bloqueo-privacidad-y-emergencias)

## From Pescara to the Apennines

[Metro Olografix](https://olografix.org/) is a hacker association founded in Pescara, Italy, in 1994. Back then, exchanging messages could mean dialling into a bulletin board run by someone in your town. Today, putting a radio node on a rooftop can connect people on opposite sides of a valley.

[Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) carries that tradition forward. Its aim is to help communities stay in touch where coverage is poor or existing networks fail. The association has been experimenting with 868 MHz LoRa links around Pescara and Chieti, along the Adriatic coast and inland towards L’Aquila. Its Meshtastic and [Reticulum](https://reticulum.network/) networks use distinct protocols, even when they share the same radio technology.

Michelangelo developed [Bothy](https://github.com/Metro-Olografix/bothy), the basis of jacce, on this Reticulum network. The technical foundations come from [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) and Mark Qvist’s reference implementations of Reticulum and [LXMF](https://github.com/markqvist/LXMF). Over LoRa you can reach another compatible node without a mobile provider whenever a radio path exists. On Wi-Fi or LTE, you can join the same network over TCP. Group conversations need a reachable RRC service such as [rrcd](https://github.com/Metro-Olografix/rrcd).

## From a bothy to a jacce

A Scottish *bothy* is a simple shelter in the hills, often a stone building once used by shepherds or estate workers. Many are now left unlocked for walkers to use free of charge. Most have no electricity or running water. Travellers get a roof over their heads and leave the place ready for the next person. That custom inspired the name Bothy.

On the high summer pastures of Abruzzo, shepherds needed somewhere to gather their flocks at night, sleep and process milk. A *stazzo* could include a sheepfold and a hut built from local stone. These places came back to life each grazing season as the flocks moved between winter and summer pastures.

**jacce** draws on the word *iaccë*, recorded in the dialect of Scanno, in the province of L’Aquila, with the meaning of *stazzo*. It survives in the place names *Iaccë dë lla Rjéië* and *Iaccë dë lla Sparvèra*. The j in the project name stands for the initial sound of the English word *yes*. A *jacce* can refer to the whole pastoral site, including the enclosure. What links it to a Scottish bothy is the idea of a stopping place in the mountains, built with local resources and sustained by the work of those who came before.

**Further reading** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, entries 78 and 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)
