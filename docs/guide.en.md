[Italiano](guide.it.md) · [**English**](guide.en.md) · [Español](guide.es.md) &nbsp; · &nbsp; [← jacceOS](../README.en.md)

# Illustrated guide · jacceOS

Screenshots use sample data from the simulator. Some examples show the Italian interface. Select an image to enlarge it.

[Installation](#install-or-update-from-your-browser) · [USB setup](#configure-your-max-in-the-browser) · [Files](#transfer-files-over-usb) · [RRC](#connecting-to-rrc-chat) · [Power profiles](#power-profiles)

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

### Help and languages

Choose English, Italian or Spanish in **Settings → Language**. Tap **?** on a screen or **Help** in a selection menu. Look under **Advanced** for less common options. The [USB configurator](https://shapeless-knt.github.io/jacce/#en) also supports all three languages.

### Starting jacceOS

Power on the T-Deck MAX and wait for the lock screen. Create a personal passcode on first use. You will need it to reach Home after each restart.

<img src="screens/boot-en.png" width="148" alt="jacceOS boot">

**Create a passcode**

On first use, choose a six-digit PIN or a longer passphrase. Use 6–64 printable ASCII characters with at least two distinct characters and no leading or trailing spaces. There is no factory PIN.

<img src="screens/enroll-en.png" width="148" alt="Create a passcode">

**Lock screen**

Check the time, date, battery and radio status without opening an app. Tap `Unlock` to enter your code or `Sleep` to leave only the wallpaper and wake prompt on the display.

<img src="screens/lockscreen.png" width="148" alt="Lock screen">

**From a notification to the chat**

With counts only, the name and message stay private. Text previews show one line of an SMS or LXMF message. Tap the card and enter your PIN to open the message.

<img src="screens/lock-count-en.png" width="148" alt="Counts only"> <img src="screens/lock-lxmf-en.png" width="148" alt="LXMF preview">

**Unlocking**

Switch between the number pad and the full keyboard using the bottom button. You can also type on the physical keys. The emergency control stays available while locked.

<img src="screens/unlock-keyboard-en.png" width="148" alt="Unlock with passphrase"> <img src="screens/unlock-en.png" width="148" alt="PIN pad">

**Checking your code**

The first unlock after a restart may take a few seconds. Failed attempts increase the delay up to five minutes. Restarting preserves the failure count.

<img src="screens/unlock-check.png" width="148" alt="Checking the passcode">

### Home and shortcuts

Unlock the device and tap **Open apps** on the Home screen. In **Applications**, tap an icon or press its boxed letter. Use `M` for Messaging, `U` for Utilities or `S` for Settings. The top-left arrow takes you back one level.

<img src="screens/home-en.png" width="148" alt="Home screen"> <img src="screens/apps-en.png" width="148" alt="Applications and shortcuts">

**Quick controls**

Tap the status bar for the LTE modem, Wi-Fi, LoRa, GNSS, Bluetooth, audio, keyboard lighting and inversion. Each tap on LTE changes the mode. The SD icon shows card status. Adjust local playback from 0 to 100% and the frontlight from 0 to 3. Calls have a separate volume control.

<img src="screens/quick-controls-en.png" width="148" alt="Quick controls">

**Display inversion**

Use `Invert` to swap black and white across the e-paper display. The change applies to the boot screen, PIN pad and games too.

<img src="screens/inverted-en.png" width="148" alt="Inverted display">

### Physical and touch keyboards

The on-screen keyboard keeps the active field in view. On the physical keyboard, use `Shift` for capitals and `SYM` or `Alt` for printed symbols. Tap a modifier once or hold it down. Press `SYM + MIC` to type zero.

<img src="screens/keyboard.png" width="148" alt="Touch keyboard"> <img src="screens/keyboard-shift.png" width="148" alt="Uppercase keyboard">

**Numbers, punctuation and symbols**

Tap `123` for numbers and punctuation. Step through the symbol pages for brackets, currency signs and fractions. The arrows move the cursor without closing the keyboard.

<img src="screens/keyboard-numbers.png" width="148" alt="Numbers and punctuation"> <img src="screens/keyboard-symbols.png" width="148" alt="Symbol keyboard"> <img src="screens/keyboard-more.png" width="148" alt="More symbols">

**Accented letters**

The accented-letter pages include capital letters. Hide the keyboard when you finish typing to review the form before saving.

<img src="screens/keyboard-accents.png" width="148" alt="Accents"> <img src="screens/keyboard-capitals.png" width="148" alt="Uppercase accents">

[↑ Contents](#contents) · [Italiano](guide.it.md#1-primo-accesso-home-e-tastiere) · [Español](guide.es.md#1-primer-desbloqueo-inicio-y-teclados)

## 2. Phone, contacts and SMS

### SMS history

Open **Messaging → SMS** and choose a conversation. The MAX searches internal storage and the microSD for received and sent texts, including older pages. For new texts, the MAX remembers what you’ve read across restarts. Older texts without a read status appear as read. You need the original files and their keys to read them. The MAX cannot recover deleted texts or messages it never saved.

### Speakerphone calls

Enter a number with its country code and tap `Call`. For ordinary calls, select `LTE voice` or `LTE v+d`. You need a compatible SIM and registration on your carrier’s network.

<img src="screens/phone-en.png" width="148" alt="Phone dial pad">

**Recent calls**

Open `Recent` to see incoming, outgoing and missed calls. Each entry shows a time or day and the duration when available. Tap an entry to put the number back on the dial pad.

<img src="screens/recent-calls.png" width="148" alt="Call history">

**Answering and voicemail**

Saved numbers appear with their contact names. Answer, decline or choose `Voicemail`. The voicemail action declines the call and relies on your carrier’s forwarding on busy.

<img src="screens/incoming-call.png" width="148" alt="Incoming call">

**During a call**

Check the contact or number and elapsed call time. Use `Mute` to silence the microphone, the volume buttons to adjust the speakerphone and `Hang up` to end the call.

<img src="screens/active-call-en.png" width="148" alt="In-call controls">

**DTMF tones**

During a call, tap `Keys` to respond to automated voice menus. The keypad sends digits, star and hash tones. Hide it to return to the call controls.

<img src="screens/dtmf-en.png" width="148" alt="DTMF keypad">

### Shared address book

Choose `Add` and enter a name with at least one way to reach the person. Save a phone number, a 32-digit hexadecimal LXMF address or both. This lets you keep a mesh address alongside a cellular number.

<img src="screens/contacts.png" width="148" alt="Address book"> <img src="screens/new-contact.png" width="148" alt="Add a contact">

**Contact card**

Use the buttons beside each address to call, send an SMS or open an LXMF conversation. Tap `Edit` to correct the name, phone number or mesh destination.

<img src="screens/contact.png" width="148" alt="Contact details">

**Pick a channel**

In Messaging, `X` opens SMS and `R` opens the LoRa menu for LXMF and RRC. BT Chat and ESP-NOW are for nearby devices. Each channel has different requirements and delivery behavior.

<img src="screens/messaging-en.png" width="148" alt="Messaging menu">

### Start an SMS

Select a thread to continue from the latest message or tap `New`. You can type a number or choose a saved contact. Your carrier can read ordinary SMS messages.

<img src="screens/sms.png" width="148" alt="SMS inbox"> <img src="screens/sms-new.png" width="148" alt="New text message">

**SMS length and billing units**

The counter accounts for GSM-7 or UCS-2 encoding. Some characters reduce the space per segment. jacceOS asks before sending a multipart text and allows up to eight segments per send.

<img src="screens/sms-thread.png" width="148" alt="SMS thread">

**From a message to Contacts**

Open `Info` to check the sender. You can call the number, open an existing contact or save a new sender under a familiar name.

<img src="screens/sms-info.png" width="148" alt="Sender details"> <img src="screens/sms-add.png" width="148" alt="Save sender">

[↑ Contents](#contents) · [Italiano](guide.it.md#2-telefono-contatti-e-sms) · [Español](guide.es.md#2-teléfono-contactos-y-sms)

## 3. Private messages and the LXMF node

**Messaging → LoRa**

Open direct messages, RRC rooms and the node panel here. Reticulum can use LoRa without a SIM or Internet, or a configured IP connection. A route to the destination is needed over the chosen network.

<img src="screens/lora-messages.png" width="148" alt="LoRa messaging menu">

**LXMF name**

Choose the name to include in LXMF announces or leave it blank to use the device name. Verify a contact by comparing the full address through a trusted channel.

<img src="screens/lxmf-name.png" width="148" alt="LXMF name">

### LXMF Direct

Threads show the sender, time, a preview and unread messages. Tap `Announce` to advertise your destination on active interfaces. `Node` opens network details without a trip to Settings.

<img src="screens/lxmf.png" width="148" alt="LXMF inbox">

**Choose a recipient**

Tap `New` to browse both your contacts and nodes heard on the mesh. Short addresses help distinguish identical names. The hop count shows how many steps a route takes.

<img src="screens/lxmf-new.png" width="148" alt="New LXMF message"> <img src="screens/lxmf-heard.png" width="148" alt="Heard destinations">

**Conversation and delivery**

Enter text and tap the arrow to send. Each bubble shows a time and available transport or delivery details. Queued messages wait for an available route when connectivity drops.

<img src="screens/lxmf-thread.png" width="148" alt="LXMF thread">

**LXMF voice notes**

Use the audio icon beside the text field or the `MIC` key to record up to 15 seconds. jacceOS compresses the audio with Codec2. Send or discard the clip. Tap an incoming voice note to play it. Each clip travels as a message with no live call.

<img src="screens/keyboard-chat.png" width="148" alt="Voice note button beside the text field"> <img src="screens/lxmf-voice.png" width="148" alt="Voice note ready to send">

**Address and privacy**

Open `Info` to see the full LXMF address and save it to Contacts. Reticulum encrypts the content end to end. An available propagation node can hold the encrypted message for an offline recipient.

<img src="screens/lxmf-info.png" width="148" alt="LXMF destination details"> <img src="screens/lxmf-add.png" width="148" alt="Save a mesh contact">

### Node dashboard

Check the last announce, interfaces and propagation sync. Send a fresh announce, request a sync and check the number of heard nodes and known paths.

<img src="screens/lxmf-node.png" width="148" alt="LXMF node">

**Heard nodes**

See the age and hop count of each announce, plus received power in dBm and signal-to-noise ratio when available. `PN` marks a propagation node. Tap a destination to inspect or save it.

<img src="screens/lxmf-peers.png" width="148" alt="Heard nodes">

**Network interfaces**

Read the frequency, bandwidth and radio state. Check Wi-Fi, LTE and the TCP node together to see whether Reticulum has an IP route as well as a radio link.

<img src="screens/interfaces.png" width="148" alt="Network interfaces">

[↑ Contents](#contents) · [Italiano](guide.it.md#3-messaggi-privati-e-nodo-lxmf) · [Español](guide.es.md#3-mensajes-privados-y-nodo-lxmf)

## 4. RRC rooms and nearby chat

### Connecting to RRC Chat

1. Open **Messaging → LoRa → RRC Chat**. Choose an announced hub or enter the 32-digit hexadecimal RRC service destination supplied by the operator. For TCP, also set the host and port under **Connections → Reticulum → Reticulum over IP**.
2. Join the rooms you want to follow. By default, the MAX looks for the saved service over Wi-Fi, then LTE, then LoRa. It respects your enabled radios, IP priority, disabled mobile data and radio silence.
3. After a restart or an interruption, the MAX tries to reconnect and rejoins saved rooms when possible. The power profile affects the delay between attempts. Delivery requires a working route to a reachable service.

**Leave** removes one room from automatic recovery. **Disconnect** suspends recovery for the entire session. An RRC session over TCP can keep LTE data active while the screen is locked, even in **On demand** mode.

### Hub commands and replies

In **Messaging → LoRa → RRC Chat**, open a room and choose **More → Commands**, or type `/help` and press Enter. Choose `/who` to ask the hub who’s in the room.

<img src="screens/commands-en-menu.png" width="148" alt="RRC room command menu"> <img src="screens/commands-en-who.png" width="148" alt="Hub reply to the /who request">

Open **More → Hub replies** to scroll through each part of the reply and read any errors. The hub may restrict `/who` to operators. **Known members** lists people your MAX has seen in the room. They may have left since then.

### Pick up where you left off

In **Messaging → LoRa**, separate counts show how many unread messages you have in **LXMF Direct** and **RRC Chat**. Open **RRC Chat** and choose a room with a number next to its name. The **Unread** marker shows where to start reading.

<img src="screens/ux-en-lora.png" width="148" alt="LoRa menu with separate LXMF and RRC counts"> <img src="screens/ux-en-rooms.png" width="148" alt="Room list with unread counts"> <img src="screens/ux-en-room.png" width="148" alt="Room history with the Unread marker">

The MAX opens saved messages from internal storage even while reconnecting. The count drops as messages come into view on the unlocked screen. If you skip a page, the messages you skipped stay unread.

Tap **Older messages** at the top or **Newer messages** at the bottom to change pages. If you see **History unavailable**, tap **Try again**. Room history shows what the MAX received and saved. Messages sent during an outage may be missing.

Use the same paging controls for **SMS** and **LXMF Direct**. For a long LXMF message, tap **Full message**, then **Next part** or **Previous part**.

### Discover an RRC hub

Choose a hub announced on the mesh. The list shows transport, hop count and saved hubs. Tap an entry to connect, bookmark it or forget it.

<img src="screens/rrc-usb-en.png" width="148" alt="RRC hubs">

**Connect by address**

If the hub is missing, ask its operator for the RRC service destination, a 32-digit hexadecimal value. Set the TCP transport host and port separately under Reticulum over IP.

<img src="screens/rrc-usb-address-en.png" width="148" alt="RRC service address">

**Nickname and connection**

Set the name people will see in the room. Use the hub panel to change destinations or disconnect. Disconnecting leaves all rooms until you connect again.

<img src="screens/rrc-hub.png" width="148" alt="Hub selection"> <img src="screens/rrc-nickname.png" width="148" alt="RRC nickname">

**Room directory**

Once connected, refresh `All rooms` to ask the hub for its directory. Your rooms show conversations and unread counts. Assume other members and the hub operator can read anything you post.

<img src="screens/rrc-rooms.png" width="148" alt="Room directory"> <img src="screens/rrc-connected.png" width="148" alt="Connected RRC hub">

**Join, write and leave**

You can join by name even without a directory. The hub may create a room for an unknown name. Keep messages within its byte limit. Leaving keeps your local messages. Clearing them locally leaves other people’s copies intact.

<img src="screens/rrc-join.png" width="148" alt="Join by name"> <img src="screens/rrc-chat.png" width="148" alt="Conversation in the hut room">

### Bluetooth Low Energy

Connections contains the BLE switch and a shortcut to BT Chat. The radio is used for data exchange. Bluetooth headphones and microphones are unsupported.

<img src="screens/bluetooth.png" width="148" alt="BLE settings">

**Experimental BT Chat**

The interface provides a custom name, nearby discovery and six-digit numeric comparison. Only accept pairing when both codes match. Leaving or locking ends the session.

<img src="screens/bluetooth-chat.png" width="148" alt="Bluetooth discovery"> <img src="screens/bluetooth-name.png" width="148" alt="Bluetooth name">

**BLE pairing and files**

The simulator shows pairing, chat and file selection. The protocol is designed for two devices, messages of up to 120 bytes depending on the link, and files of up to 4 KiB. Card folders are `/jacce/bt-outbox/` for sending and `/jacce/bt-inbox/` for accepted files.

<img src="screens/bluetooth-pair.png" width="148" alt="Bluetooth pairing code"> <img src="screens/bluetooth-conversation.png" width="148" alt="Simulated Bluetooth conversation"> <img src="screens/bluetooth-files.png" width="148" alt="Bluetooth file picker">

### Join ESP-NOW

Enable Wi-Fi on compatible devices using the same radio channel. Pick a name and enter the same random 128-bit key as 32 hexadecimal digits. The room works without Internet access.

<img src="screens/esp-now.png" width="148" alt="Enable Wi-Fi for ESP-NOW"> <img src="screens/esp-now-name.png" width="148" alt="ESP-NOW display name"> <img src="screens/esp-now-key.png" width="148" alt="ESP-NOW room key">

**ESP-NOW room**

Send up to 160 bytes per message. Anyone with the room key can post under any name. The room keeps up to 12 lines in memory and clears them when you leave. There is no forwarding between nodes or delivery receipt.

<img src="screens/esp-now-chat.png" width="148" alt="Encrypted ESP-NOW room">

[↑ Contents](#contents) · [Italiano](guide.it.md#4-stanze-rrc-e-chat-di-prossimità) · [Español](guide.es.md#4-salas-rrc-y-chat-de-proximidad)

## 5. Utilities, alarms and planner

**Utilities**

Press `U` on Home. The grid contains the calculator, planner, notes, maps, feed reader and alarm. The letters beside the icons work inside this menu too.

<img src="screens/utilities.png" width="148" alt="Utilities menu">

### Eight independent alarms

Check the date, local time and time zone before saving an alarm. Set the hour and minute, choose once or daily, then pick one of three built-in tunes. Tap a saved alarm to edit, disable or delete it.

<img src="screens/alarms.png" width="148" alt="Alarm list"> <img src="screens/alarm.png" width="148" alt="Alarm settings">

**Alarm sound from microSD**

Use `Audio file` to choose a compatible MP3 or PCM WAV on the card. If the card is missing or the track fails to play, the alarm uses the selected internal melody.

<img src="screens/alarm-file.png" width="148" alt="Missing microSD card"> <img src="screens/alarm-audio.png" width="148" alt="Choose alarm audio"> <img src="screens/alarm-custom.png" width="148" alt="Custom sound with fallback">

**Snooze and stop**

Snooze for nine minutes or stop the alarm. Even while locked or asleep, it can interrupt playback, recording and SSH, override mute and temporarily raise volume to at least 75%. It vibrates during calls if vibration is enabled. It cannot ring when powered off. Test wake-up on your device first.

<img src="screens/alarm-ringing.png" width="148" alt="Snooze and stop">

**Scientific calculator**

Enter an expression with parentheses and powers. Open `SCI` for roots, logarithms, constants and trigonometry. Switch between degrees and radians with `DEG` or `RAD`. In degrees, `sin(30)+2^3` gives 8.5.

<img src="screens/calculator.png" width="148" alt="Calculator"> <img src="screens/calculator-expression.png" width="148" alt="Scientific expression">

### Navigate the calendar

Weeks start on Monday. Use single arrows to change the month and double arrows to change the year. Tap the heading to jump to a month and year, or `Today` to return to the current date.

<img src="screens/calendar.png" width="148" alt="Calendar grid"> <img src="screens/calendar-jump.png" width="148" alt="Jump to date">

**Link an event to a task**

Tap a day to save one local event of up to 96 characters for that date. Check `Also show in Tasks` to put the dated entry on your task list. Completing it updates the same calendar event without creating a duplicate.

<img src="screens/calendar-event.png" width="148" alt="Event and task checkbox"> <img src="screens/calendar-tasks.png" width="148" alt="Linked task">

**Standalone tasks**

For an item without a deadline, tap `New` in Tasks. Save up to 64 entries of 120 characters each. Check an item to mark it done, tap the text to edit it or the bin to delete it.

<img src="screens/task-editor.png" width="148" alt="New task"> <img src="screens/task-list.png" width="148" alt="Standalone task">

### Text notes

Keep up to 64 local notes of 120 characters each. Reopen a note to edit it. A separate entry at the bottom of the list opens recordings.

<img src="screens/notes.png" width="148" alt="Notes list"> <img src="screens/note-editor.png" width="148" alt="Note editor">

**Local recordings**

Insert a microSD card, allow microphone access and tap `Record`. Each clip lasts up to five minutes and is saved as 8 kHz mono PCM WAV in `/Voice/`. Play existing clips even with recording disabled. The recorder keeps local clips separate from LXMF messages.

<img src="screens/voice-notes.png" width="148" alt="Voice recorder"> <img src="screens/voice-notes-sd.png" width="148" alt="Recording requires microSD">

[↑ Contents](#contents) · [Italiano](guide.it.md#5-utilità-sveglie-e-agenda) · [Español](guide.es.md#5-utilidades-alarmas-y-agenda)

## 6. Maps, feeds, music and reading

**Local position**

In Utilities → Navigation, enable `Local GPS` for this session. Wait for a valid fix to see latitude and longitude. You can still view a map from microSD without satellite reception.

<img src="screens/navigation.png" width="148" alt="Local GPS switch"> <img src="screens/gps.png" width="148" alt="GPS coordinates">

### Offline maps

Open a monochrome P4 PBM map up to 224 × 240 pixels. To plot a fix, use a north-up equirectangular map. Place `map.pbm.bounds` next to `map.pbm` with four space-separated values in decimal degrees, ordered west, south, east, north.

<img src="screens/map.png" width="148" alt="Offline PBM map"> <img src="screens/gps-map.png" width="148" alt="Simulated position marker">

**RSS and Atom reader**

Save a direct feed URL as a favorite. Tap the feed to fetch updates over Wi-Fi or LTE. Choose a headline to read its summary and link. The reader handles up to 16 favorites and 32 entries per feed.

<img src="screens/rss.png" width="148" alt="RSS and Atom reader"> <img src="screens/rss-add.png" width="148" alt="Add a feed">

### Media

Press `E` on Home. In the Media menu use `P` for the microSD player, `S` for streaming or `L` for the library. Only streaming needs an IP connection.

<img src="screens/media.png" width="148" alt="Media menu">

**Local player**

Browse folders, open a track and tap `Play`. The player supports MP3 and 16-bit PCM WAV, mono or stereo, from 8 to 48 kHz. Stop playback on the same screen.

<img src="screens/player.png" width="148" alt="Music browser"> <img src="screens/playback.png" width="148" alt="Local playback">

**Internet radio**

Save a direct HTTP or HTTPS URL for an MP3 stream. If a link opens the station website, look for its audio stream address. Redirects, playlists, AAC and HLS are unsupported.

<img src="screens/radio.png" width="148" alt="Internet radio"> <img src="screens/radio-add.png" width="148" alt="Add station">

**Stations and track details**

Keep up to 16 favorite stations. When a station supplies ICY metadata, the player shows the track title, station and bitrate. A counter shows bytes received during the current session.

<img src="screens/radio-favorites.png" width="148" alt="Saved stations"> <img src="screens/radio-playing.png" width="148" alt="ICY metadata and session traffic">

### Library

Read plain text, Markdown source, CSV files, logs and PBM images. Browse ZIP and EPUB archives and read small TXT, HTML or XHTML entries as text, up to 8 KiB. For PDFs, prepare pages on your computer first with [`scripts/prepare-document.py`](../scripts/prepare-document.py).

<img src="screens/library.png" width="148" alt="Library"> <img src="screens/reader.png" width="148" alt="Text reader">

[↑ Contents](#contents) · [Italiano](guide.it.md#6-mappe-feed-musica-e-lettura) · [Español](guide.es.md#6-mapas-noticias-música-y-lectura)

## 7. Files, motion, PING, TRACEROUTE and SSH

### Tools and web radio

- **PING** sends five ICMP requests to a host. See the replies, packet loss and minimum, average and maximum round-trip times.
- **TRACEROUTE** follows the route to an IPv4 destination, showing each responding router’s address and round-trip time for up to 30 hops.
- **Web radio** and the MP3 player share buffers in PSRAM. The decoder’s workspace is reserved at startup.

Open **Tools** and press **P** for PING or **T** for TRACEROUTE. Both apps use the active Wi-Fi or LTE connection.

<img src="screens/tools.png" width="148" alt="Tools"> <img src="screens/ping.png" width="148" alt="PING"> <img src="screens/traceroute.png" width="148" alt="TRACEROUTE"> <img src="screens/stream-icy.png" width="148" alt="Web radio">

### PING

Enter a hostname or IPv4 address and tap `Start`. Each row shows the round-trip time in milliseconds. RX/TX compares replies received with requests sent.

<img src="screens/ping.png" width="148" alt="PING">

**TRACEROUTE**

Enter a destination and start the trace. An asterisk marks a hop that did not reply in time. Later hops can still respond. An exclamation mark indicates an unreachable destination.

<img src="screens/traceroute.png" width="148" alt="TRACEROUTE">

### Browse MAX drives

Open Tools → Files and tap `Drive` to switch between microSD and Internal. The list shows up to 24 entries per page. Tap a folder to open it and `Up one folder` to go up a level.

<img src="screens/tools.png" width="148" alt="Tools menu"> <img src="screens/files.png" width="148" alt="Storage browser">

**New folder**

Open the desired location, choose `New folder` and enter a name. Organize recordings, documents and maps without moving the card to a computer.

<img src="screens/new-folder.png" width="148" alt="New folder">

**Preview and delete**

Open a document to check its contents. Scroll through the text before choosing whether to rename, copy or delete the file. Deletion requires confirmation. The reserved `/jacce/` folder stays outside the file manager.

<img src="screens/file-actions.png" width="148" alt="File actions"> <img src="screens/file-preview.png" width="148" alt="Text preview">

**Extract an archive entry**

Library lists the files in an archive. To extract one, use Tools → Files. Choose a stored or Deflate entry up to 8 KiB in a ZIP or EPUB. Specify an unused destination path for the extracted file. Encrypted archives and ZIP64 are unsupported.

<img src="screens/archive.png" width="148" alt="ZIP entries">

**Rename, move and copy**

Edit the destination path to rename or move a file. Choose `Copy` to make a second copy. Pick an unused name to avoid conflicts with existing files.

<img src="screens/rename.png" width="148" alt="Rename destination"> <img src="screens/copy.png" width="148" alt="Copy destination">

### Step counter

Choose a target between 1,000 and 20,000 steps. Stop and start counting without losing the total. Open `Advanced` to reset the counter.

<img src="screens/steps-en.png" width="148" alt="Steps and target">

**Motion wake**

Enable motion wake independently of step counting. The fall detection entry opens Settings. Set recipients under Settings → Alerts & SOS → Emergency.

<img src="screens/motion.png" width="148" alt="Motion controls">

### SSH-2 connection

To connect to your server, enter the host, port, user and password. Check the SHA256 fingerprint of the ECDSA or RSA host key against an independent trusted source. The client verifies it before sending the password and does not store the password.

<img src="screens/ssh.png" width="148" alt="SSH connection details"> <img src="screens/ssh-fingerprint.png" width="148" alt="Server fingerprint">

**Line terminal**

Send one line at a time, read the output and use `Interrupt` for Ctrl+C. Closing, locking, a call or an alarm can end the session. The client uses password authentication. SFTP and graphical terminal applications are unsupported.

<img src="screens/ssh-terminal.png" width="148" alt="Terminal status">

[↑ Contents](#contents) · [Italiano](guide.it.md#7-file-movimento-ping-traceroute-e-ssh) · [Español](guide.es.md#7-archivos-movimiento-ping-traceroute-y-ssh)

## 8. Games and scores

### Games menu

Open Games and pick a title. During play, `B` toggles music and `M` toggles sound effects. Press the space bar to pause or resume.

<img src="screens/games.png" width="148" alt="Games menu">

**Trail**

Steer with `W A S D` to collect signals. Each pickup lengthens the trail, leaving less room for the next turn. Avoid the edges and your own trail.

<img src="screens/trail.png" width="148" alt="Trail">

**Rebound**

Launch with `W` or Enter. Move the paddle with `A` and `D` to send the ball back at the targets. Watch your remaining lives and use `S` to pause.

<img src="screens/rebound.png" width="148" alt="Rebound">

**Stack**

Move with `A D` and turn with `P L`. Use `S` for a single step down or `W` for an instant drop. Press `O` or `H` to hold a piece. Fill complete rows to clear space.

<img src="screens/stack.png" width="148" alt="Stack">

### Pause and exit

The left touch key pauses play and asks before exiting. Press a key to resume. Confirming exit discards the current game.

<img src="screens/pause.png" width="148" alt="Exit confirmation">

**Local high scores**

Each game keeps its ten highest scores. If you qualify, enter three letters or digits before starting your next game.

<img src="screens/trail-scores.png" width="148" alt="Trail scores"> <img src="screens/stack-scores.png" width="148" alt="Stack scores">

[↑ Contents](#contents) · [Italiano](guide.it.md#8-giochi-e-classifiche) · [Español](guide.es.md#8-juegos-y-puntuaciones)

## 9. Settings, USB and battery life

### Power profiles

Choose **Maximum savings** in **Settings → Energy management → Power profile** to reduce optional checks and background activity while keeping your selected radios enabled. The CPU can drop to 40 MHz when idle if the peripherals allow it. **Balanced** is the default. **Performance** prioritizes responsiveness.

Select **LTE data** or **LTE v+d** to access **Energy management → Background activity → Mobile data**. Choose **On demand** to connect when needed. **Always on** uses more battery. For calls and SMS only, choose **LTE voice** in Quick controls. Check current and remaining charge in **Energy management → Advanced**. Use the microSD log to [compare battery use on your MAX](energy.md) (in Italian). Actual battery life depends on your network and apps.

In **Tools → Steps**, tap **Stop counting** to keep your current total. To power down the sensor completely, also turn off motion wake and fall detection under **Advanced**. This disables automatic fall alerts.

<img src="screens/energy-en.png" width="148" alt="Energy management"> <img src="screens/energy-profiles-en.png" width="148" alt="Power profile"> <img src="screens/steps-stopped-en.png" width="148" alt="Steps paused"> <img src="screens/energy-help-en.png" width="148" alt="Help">

### Choose a USB mode

<img src="screens/usb-en-choice.png" width="148" alt="Charge only, Serial and Storage"> <img src="screens/usb-en-settings.png" width="148" alt="Default mode, timeout and file access">

The MAX shows the USB prompt when it detects power at the port, even from a wall charger. You can leave the MAX locked to charge it. For data transfers, use a trusted computer and a data cable.

Open **Settings → Device & controls → USB Configuration** to adjust how the MAX handles a connection. Use **Choose USB mode** to reopen the prompt.

- Under **Default mode**, read the security warning and confirm before setting **Serial** or **Storage** as the default. If the MAX is unlocked, the computer could gain access to the port or files automatically when the countdown ends.
- **USB timeout** starts at 10 seconds. Choose 1 to 120 seconds or set it to **0** to keep the prompt open without a countdown or automatic selection.
- Under **File access**, you can require the device passcode or a separate USB password for **Storage**, or turn off this extra check. If enabled, the check applies even after the timeout. Changing protection requires the device passcode. Use 6–64 printable ASCII characters for the separate password, with at least two distinct characters and no leading or trailing spaces. USB access control does not encrypt files.

**When the MAX is locked, both Serial and Storage require you to unlock it with your PIN, even after the timeout.** Locking the MAX again closes USB serial and ends any browser setup session. Start [LTE tethering](USB-LTE.md) and [modem maintenance](baseband-cli.md) separately on the unlocked MAX.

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

1. Choose **Configure**. Fill in only the sections you want to change, even before connecting. **Check settings** validates the format locally. The browser does not read the settings stored on your MAX. Use version 0.5b-15 for the full set of fields.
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

<img src="screens/drive-en-single.png" width="148" alt="Internal only"> <img src="screens/drive-en-double.png" width="148" alt="Internal and microSD">

**To finish transferring files**, wait for writes to complete and safely eject **all** MAX drives on the computer. If you see two drives, you can eject one and keep using the other. Once the MAX confirms ejection of the last drive to the computer, it restarts in **Charge only**. You can leave the cable connected. The USB prompt stays closed for this connection even if you set **Storage** as the default. To reopen it, go to **USB Configuration → Choose USB mode**.

Some computers finish ejecting the drives without sending the eject command to the MAX. If the **Storage** screen stays open, unplug USB **only after** the computer confirms it is safe to remove all drives.

[Storage details](T-Deck-MAX.md#file-e-modalità-usb).

### Find a setting

On Home press `S`, then tap `Find`. Type a term such as “time”, “font” or “PIN” to jump to a matching page. The `?` button opens help for the current screen where available.

<img src="screens/settings-en.png" width="148" alt="Settings menu"> <img src="screens/settings-search-en.png" width="148" alt="Settings search">

**Language**

Choose Italian, English or Spanish. Your choice takes effect immediately and is saved. Settings search also recognizes labels in the selected language.

<img src="screens/language-en.png" width="148" alt="Language choices"> <img src="screens/spanish.png" width="148" alt="Spanish interface">

**Device name and shortcuts**

In `Device & controls` choose a name of up to 16 characters. LXMF, RRC, BT Chat and ESP-NOW use it unless you set a separate name. You can hide the shortcut letters on app icons.

<img src="screens/device.png" width="148" alt="Device and controls"> <img src="screens/device-name.png" width="148" alt="Device name">

### Time zone and GNSS

Select your local time zone for the calendar and alarms. Enable the GNSS receiver to correct the clock from satellites. After a complete loss of power, check the time before setting an alarm.

<img src="screens/clock.png" width="148" alt="Date and time"> <img src="screens/time-zone.png" width="148" alt="Time zone">

**Set the clock manually**

Without a network or satellite fix, enter the year, month, day, hour and minute in local 24-hour time. GNSS and NTP may correct the value if enabled.

<img src="screens/clock-entry.png" width="148" alt="Manual clock entry">

**Network time**

Enable automatic NTP, check the sync status and choose a server by name or IPv4 address. You can restore `pool.ntp.org`. Time sync uses an active IP link without opening LTE just for the clock. NTP here is unauthenticated.

<img src="screens/ntp.png" width="148" alt="Network time"> <img src="screens/ntp-server.png" width="148" alt="NTP server">

### Key feedback and defaults

Set vibration and sound for typing and controls separately. Notification profiles remain independent. Choose `Restore defaults` to restore the initial button assignments.

<img src="screens/keys.png" width="148" alt="Key settings"> <img src="screens/keys-reset.png" width="148" alt="Restore defaults">

**BOOT side button**

When unlocked, assign one press to lock, return Home or do nothing. When locked it toggles PIN entry. Five quick presses still open the emergency panel with any assignment.

<img src="screens/side-key.png" width="148" alt="Side key mapping"> <img src="screens/keys-help.png" width="148" alt="BOOT behavior">

**Three touch keys**

Customize the heart, circle and enter keys. Assign Back, Home, primary action, page up or down, LXMF, node status, sync, lock or voice note. Select `None` to disable a key.

<img src="screens/left-key.png" width="148" alt="Left touch key"> <img src="screens/center-key-lxmf.png" width="148" alt="Center key shortcuts"> <img src="screens/right-key-voice.png" width="148" alt="Right key voice note">

**Power and reset buttons**

The power button acts on the power circuit. `RST` resets the hardware and cannot be reassigned. Holding BOOT during reset enters firmware download mode.

<img src="screens/keys-reset-help.png" width="148" alt="Hardware reset help">

### Authorize USB setup

Connect a trusted computer, unlock the MAX and choose `Serial`. Select the port in the browser. On the MAX, open Device & controls → USB Configuration. Tap `Start` and confirm. The receiving window lasts two minutes and accepts one configuration.

<img src="screens/usb-en-settings.png" width="148" alt="USB configuration"> <img src="screens/usb-consent.png" width="148" alt="USB consent">

**Review and apply**

Check the received values on the T-Deck MAX. Passwords and passphrases are hidden. Tap `Apply` or cancel. Locking or leaving closes the session. Check network status and saved settings afterward.

<img src="screens/usb-review-en.png" width="148" alt="Review before applying">

### Lighting and screen refresh

Set the frontlight and keyboard lighting separately. If traces of an earlier screen remain, choose `Clean the screen` to force a full e-paper refresh.

<img src="screens/display-en.png" width="148" alt="Display and fonts"> <img src="screens/refresh.png" width="148" alt="Full display refresh">

**Fonts and readability**

Preview Open Sans, Atkinson, DejaVu Mono and ProgCleanCo. Choose compact, standard or large text. The status bar keeps its own size and buttons fit their labels to the available space.

<img src="screens/fonts.png" width="148" alt="Font families"> <img src="screens/font-size.png" width="148" alt="Text size">

**Built-in wallpapers**

Select the shelter, dish or Cyberdeck. Return to the lock screen to see how the picture, clock and date fit together.

<img src="screens/wallpapers.png" width="148" alt="Wallpaper picker"> <img src="screens/wallpaper-dish.png" width="148" alt="Dish wallpaper"> <img src="screens/wallpaper-cyberdeck.png" width="148" alt="Cyberdeck wallpaper">

**Custom wallpaper**

Prepare a 240 × 320 one-bit monochrome BMP with [`scripts/lockscreen-wallpaper.py`](../scripts/lockscreen-wallpaper.py). Copy it to `/jacce/lockscreen.bmp` on microSD and choose `Import from SD`. Anyone can see the picture without the passcode.

<img src="screens/wallpaper-import.png" width="148" alt="Import wallpaper">

**About**

Open **Settings → About**. Under **This device** you’ll find the jacceOS version and modem model. Scroll past the credits to check the battery level and whether a microSD card is present.

<img src="screens/about-en.png" width="148" alt="About jacceOS">

### Restart and power off

Use the power menu to restart or shut down. Unplug USB power for a full shutdown. The panel retains its last image without power. Hold the power button to start again.

<img src="screens/power.png" width="148" alt="Power menu"> <img src="screens/off.png" width="148" alt="Shutdown screen">

**Sleep**

In sleep, the clock stops refreshing on screen and the lights go out. Tap the display or use motion wake if enabled. The device returns to the lock screen. Active radios and services may continue drawing power.

<img src="screens/sleep.png" width="148" alt="Sleep screen">

[↑ Contents](#contents) · [Italiano](guide.it.md#9-impostazioni-usb-e-autonomia) · [Español](guide.es.md#9-ajustes-usb-y-autonomía)

## 10. Wi-Fi, LTE and SIM

### Signal strength

**Wi-Fi in the status bar.** On the Home and lock screens, in menus and in apps, the Wi-Fi icon is crossed out when off, gray when on but disconnected, and blinks like LTE while connecting. Signal bars use the same thresholds as **Settings → Connections → Wi-Fi** without extra scans.

| Bars | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Signal (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 or unknown |

- **Mobile network.** The bars show signal strength and the badge identifies the current network. The MAX distinguishes cellular search, no signal and modem off. See the [A7682E hardware profile](T-Deck-MAX.md).
- **SMS and data.** SMS supports accents and multipart messages. Choose the [SIM Internet profile](apn-directory.md), check data usage and [share LTE over USB](USB-LTE.md).

### LTE in Quick controls

Tap the status bar. Each tap on the LTE tile advances to the next mode. To select a mode directly, open **Settings → Connections → Mobile network → LTE mode**.

| Tile | Services on the MAX |
| --- | --- |
| **LTE off** | Modem off. |
| **LTE data** | Mobile data only. You can read saved texts. The MAX disables outgoing ordinary calls and SMS sending. |
| **LTE voice** | Calls and SMS without mobile data. |
| **LTE v+d** | Calls, SMS and data. Tap again to return to **LTE off**. |

**Data only is a device setting.** The network may still deliver calls and messages. The MAX silences incoming calls without rejecting them and stores incoming SMS without alerts. Calls may appear as missed. Select **LTE voice** or **LTE v+d** to make calls and send texts. Emergency controls remain available. When you enable data again, the MAX remembers your choice of **On demand** or **Always on**.

### Connectivity and battery life

**Network startup and recovery.** When the MAX restarts with a powered modem, it checks for an existing CMUX command channel before using the power key. After a call or modem recovery, a pending data request can resume as soon as the line is free. The firmware never redials the number.

**LTE data.** If the modem repeatedly rejects IPv4 negotiation on a dual-stack profile, the MAX can switch to IPv4 on the same Internet APN. It checks the SIM, IMS registration and pending operations first. The change briefly restarts the radio and can interrupt service. It leaves the IMS profile intact.

**The modem keeps listening when the screen is locked.** With the modem on, all power profiles keep the modem’s internal UART active. To receive calls and SMS, select **LTE voice** or **LTE v+d**. When the modem is idle, the MAX schedules a backup call check every 3 seconds. After an LTE session, it checks again for calls and messages and can close the data channel while keeping the command channel open. Service and VoLTE availability depend on coverage, SIM, carrier and modem.

### Connections

Check LoRa, Wi-Fi, Bluetooth, the modem and SIM in one place. On a fresh setup, Wi-Fi, modem power and mobile data start off. Enable the links you need.

<img src="screens/connections.png" width="148" alt="Connections menu">

**Saved Wi-Fi networks**

jacceOS tries up to eight saved networks in the order shown, starting with the most recently added. Tap a network to change its IP settings or forget it. Wi-Fi passwords are stored in plaintext on the device.

<img src="screens/wifi.png" width="148" alt="Wi-Fi status"> <img src="screens/wifi-saved.png" width="148" alt="Saved network actions">

**Scanning and hidden networks**

Choose `Add network` and scan. For a hidden network, open `Other network` and enter the exact name and password. Leave the password blank only for an open network.

<img src="screens/wifi-scan.png" width="148" alt="Scan for networks"> <img src="screens/wifi-hidden.png" width="148" alt="Hidden network">

**DHCP and static IPv4**

DHCP assigns the address and DNS automatically. For a manual configuration enter an unused address, mask, gateway, primary DNS and an optional secondary DNS. Each network keeps its own settings.

<img src="screens/wifi-ip.png" width="148" alt="DHCP and static options"> <img src="screens/wifi-static.png" width="148" alt="Static IPv4 form">

### Modem and network registration

Check carrier and modem status. Switching the modem off stops ordinary calls, SMS and cellular data. For calls and SMS without mobile data, select `LTE voice`.

<img src="screens/mobile-en.png" width="148" alt="Mobile network"> <img src="screens/modem-off-en.png" width="148" alt="Modem shutdown">

**On-demand mobile data**

Select `LTE data` or `LTE v+d`. Choose `On demand` under `Connections → Mobile network → Mobile data`. If network priority allows, apps, syncs and messages queued for 15 seconds can start LTE data. `Timed sync` is off by default. Choose 15 or 30 minutes, 1 hour or 2 hours.

<img src="screens/mobile-data-en.png" width="148" alt="Mobile data modes">

### SIM status, PIN and PUK

Refresh SIM information to check the network, provider and remaining attempts where available. Enter the SIM PIN when requested. To unblock the SIM use the carrier’s PUK and confirm a new PIN. Repeated mistakes can permanently block the card.

<img src="screens/sim-en.png" width="148" alt="SIM status"> <img src="screens/sim-pin.png" width="148" alt="SIM PIN"> <img src="screens/sim-puk.png" width="148" alt="SIM PUK">

**Modem diagnostics**

Open `Connections → Mobile network → Advanced → Modem diagnostics`. Check the carrier, radio technology, IMS registration and data link. Use the refresh button to update readings and `Go to section` for details. The screenshot uses simulated data.

<img src="screens/modem-en.png" width="148" alt="Simulated modem diagnostics">

**USSD services**

Enter a carrier-provided code to query a service. Read the reply or cancel the request on the SIM page. Availability depends on your network and modem. SIM Toolkit applications are unsupported.

<img src="screens/ussd.png" width="148" alt="USSD request"> <img src="screens/ussd-reply.png" width="148" alt="USSD response">

**Data usage**

Check PPP bytes received and sent over LTE. Lifetime, current month and resettable totals are separate. `Reset counter` clears only the resettable figure. The monthly total needs a valid date. Counts exclude Wi-Fi, voice and SMS and can differ from carrier billing.

<img src="screens/data-totals.png" width="148" alt="Received and transmitted bytes"> <img src="screens/data-reset.png" width="148" alt="Confirm partial reset">

[↑ Contents](#contents) · [Italiano](guide.it.md#10-wi-fi-lte-e-sim) · [Español](guide.es.md#10-wi-fi-lte-y-sim)

## 11. LoRa and Reticulum settings

### Gravity and Reticulum routes

Open **Settings → Connections → Reticulum → Advanced → Gravity**. Enter a signed 32-bit integer for **LoRa**, **TCP via Wi-Fi** and **TCP via LTE**, then tap **Save**. All three default to `0`. Keep them at zero to use the default route preferences.

In this example, LoRa is set to `1`, TCP via Wi-Fi to `2` and TCP via LTE to `-1`. On equivalent routes the MAX favors TCP over LoRa when using Wi-Fi, and LoRa over TCP when using LTE.

When two announces have the same emission timestamp and the new route has the same number of hops or fewer, a strictly higher Gravity value can make the new route preferable. A newer announce still takes priority. **Uplink priority** selects the IP connection separately. Only the active uplink counts for TCP.

<img src="screens/quick-controls-en.png" width="148" alt="Quick controls with voice, SMS and data"> <img src="screens/gravity-en.png" width="148" alt="Gravity for LoRa and TCP">

### LoRa radio and profile

You can leave reception on and disable transmission separately. Check the region, frequency, bandwidth, spreading factor and coding rate. Nodes need compatible parameters. This page shows the radio profile set in the firmware.

<img src="screens/lora.png" width="148" alt="LoRa radio settings"> <img src="screens/lora-profile.png" width="148" alt="Radio profile">

**Antenna and power**

If using SMA, connect an antenna suited to the band before selecting it. Check the antenna, radiated power and airtime allowed in your location before enabling transmission. Values shown are simulator examples.

<img src="screens/lora-power.png" width="148" alt="Transmit power"> <img src="screens/lora-antenna.png" width="148" alt="Antenna choices">

**Identity and announces**

Review the LXMF name and address. Advertise the node every 30 minutes or every one, two or six hours. If you turn periodic announces off, you can still send one manually from the LXMF node panel.

<img src="screens/reticulum.png" width="148" alt="Reticulum settings"> <img src="screens/announce.png" width="148" alt="Announce interval">

### TCP transport node

Open Connections → Reticulum → Reticulum over IP and enter the host and port supplied by the operator. This link carries Reticulum traffic. To join a room you must also choose an RRC hub. Clear the host field to remove the TCP node.

<img src="screens/reticulum-ip.png" width="148" alt="Reticulum over IP"> <img src="screens/tcp-node.png" width="148" alt="TCP transport details">

**Uplink priority**

Prefer Wi-Fi or LTE and keep the other as a fallback, or restrict traffic to just one. Reticulum uses one IP uplink at a time.

<img src="screens/uplink.png" width="148" alt="Uplink priority">

**Propagation node**

Automatic selection looks for a node that can store LXMF messages while you are unreachable. Check which node was found and tap `Sync now` to retrieve messages without waiting for a scheduled sync.

<img src="screens/propagation.png" width="148" alt="Propagation sync">

### IFAC access codes

In Advanced, set the network name and passphrase separately for LoRa and TCP. Match the other nodes on each interface. Leave both fields empty to disable IFAC for that interface.

<img src="screens/ifac-lora.png" width="148" alt="LoRa IFAC"> <img src="screens/ifac-tcp.png" width="148" alt="TCP IFAC">

**Stamps and ratchet keys**

Requiring stamps discards announces and path requests without a valid stamp. Ratchets are required by default, so messages addressed to you must use a ratchet key except over an established link. Some peers may be incompatible.

<img src="screens/reticulum-advanced.png" width="148" alt="Advanced Reticulum options"> <img src="screens/ratchet-help.png" width="148" alt="Stamp and ratchet help">

[↑ Contents](#contents) · [Italiano](guide.it.md#11-lora-e-impostazioni-reticulum) · [Español](guide.es.md#11-ajustes-de-lora-y-reticulum)

## 12. Notifications, ringtones and vibration

### Reading and notifications

<img src="screens/lock-clear-en.png" width="148" alt="Lock screen"> <img src="screens/lock-message-en.png" width="148" alt="Notification"> <img src="screens/lock-pin-en.png" width="148" alt="Unlock"> <img src="screens/lock-opened-en.png" width="148" alt="Message">

- **Lock screen notifications.** The wallpaper stays clear until there is an alert. Tap a card and enter your PIN to open the selected message. In **Settings → Alerts & SOS → Notifications → Home & lock screen**, choose hidden, counts only or a text preview.

When the MAX is unlocked, choose **Tap for details** on a long system alert to read the full text. Message alerts open the conversation.

### Alerts and SOS

Open Notifications to manage calls, messages, rooms and device alerts. The panel also lets you mute audio and choose whether to display message banners. Configured vibration stays active while muted if `Energy management → Sound & vibration → Vibration` is on.

<img src="screens/alerts.png" width="148" alt="Alerts and SOS"> <img src="screens/notifications.png" width="148" alt="Notification settings">

**Previews**

Under Home & lock screen, hide notifications, show counts or include a text preview. The e-paper display can retain its last image while asleep.

<img src="screens/lock-settings-en.png" width="148" alt="Notifications"> <img src="screens/lock-options-en.png" width="148" alt="Previews">

### Per-event profiles

Open an event and select silent, sound only, vibration only or both. Use `Test` to hear and feel how that profile behaves.

<img src="screens/message-alerts.png" width="148" alt="Call and message profiles"> <img src="screens/alert-mode.png" width="148" alt="Alert modes">

**SMS, LXMF and BT Chat**

Give cellular texts, private mesh messages and Bluetooth chat distinct alerts. You can identify a channel from the sound or rhythm even while the screen is locked.

<img src="screens/alert-sms.png" width="148" alt="SMS profile"> <img src="screens/alert-lxmf.png" width="148" alt="LXMF profile"> <img src="screens/alert-bluetooth.png" width="148" alt="BT Chat profile">

**RRC room profiles**

Set a common profile and customize individual rooms after joining. jacceOS stores up to 12 overrides by hub address and room name. Restore the channel default to remove an override.

<img src="screens/room-alerts.png" width="148" alt="Room overrides"> <img src="screens/alert-rrc.png" width="148" alt="RRC profile">

**Incoming and missed calls**

Set a ringtone and a separate missed-call alert. While ringing, press a physical key to silence the alert without answering.

<img src="screens/alert-call.png" width="148" alt="Incoming call profile"> <img src="screens/alert-missed.png" width="148" alt="Missed call profile">

**Battery and charging**

In Device alerts, distinguish a low battery from the start of charging. Leave one silent and assign a vibration or tune to the other.

<img src="screens/device-alerts.png" width="148" alt="Device alert profiles"> <img src="screens/alert-battery.png" width="148" alt="Low battery profile">

**Warnings, falls and send failures**

Customize public warning, possible fall and failed-send alerts. The profile controls how you are notified. Set up fall detection and recipients separately on the Emergency page.

<img src="screens/alert-public.png" width="148" alt="Public warning profile"> <img src="screens/alert-fall.png" width="148" alt="Fall profile"> <img src="screens/alert-failed.png" width="148" alt="Send failure profile">

**Cell broadcast warnings**

When the modem receives a compatible public warning, jacceOS shows the text and message ID even while locked. A call takes priority. Mark the message as read to dismiss it. Reception is not guaranteed.

<img src="screens/cell-broadcast.png" width="148" alt="Simulated cell broadcast">

### Built-in ringtones

Choose from eleven melodies. Their names reflect the default events, but you can assign any tune to any profile.

<img src="screens/ringtones.png" width="148" alt="Message ringtones"> <img src="screens/ringtones-calls.png" width="148" alt="Call ringtones"> <img src="screens/ringtones-device.png" width="148" alt="Device ringtones">

**WAV alerts on microSD**

Place files in `/jacce/ringtones/` and select `Select WAV from SD` in the profile. Use 16-bit little-endian PCM, mono or stereo, at 8 or 16 kHz. The alert uses up to eight seconds. If the file is missing or invalid the built-in tune plays instead.

<img src="screens/call-alerts.png" width="148" alt="Call profiles"> <img src="screens/alert-charging.png" width="148" alt="WAV selector in an alert profile">

**Compose a melody**

Set the tempo in BPM. Use `1–7` for notes, `0` for a rest, `8/9` for length, `*` for octave, `#` for a sharp and `.` for a dotted note. Undo the last step, preview and save up to 24 events in eight seconds.

<img src="screens/melody.png" width="148" alt="Melody editor"> <img src="screens/melody-help.png" width="148" alt="Composer controls">

### Vibration patterns

Pair one of eleven vibration patterns with your chosen sound or use it alone. Change the rhythm without changing the ringtone.

<img src="screens/vibrations.png" width="148" alt="Message vibration patterns"> <img src="screens/vibrations-calls.png" width="148" alt="Call vibration patterns"> <img src="screens/vibrations-device.png" width="148" alt="Device vibration patterns">

**Compose a vibration**

Alternate pulses and pauses of 60–1,500 milliseconds each. For instance, `250,100,250` creates two short pulses. Test and save a sequence of up to 24 intervals within eight seconds.

<img src="screens/vibration.png" width="148" alt="Vibration editor">

[↑ Contents](#contents) · [Italiano](guide.it.md#12-notifiche-suonerie-e-vibrazioni) · [Español](guide.es.md#12-notificaciones-tonos-y-vibración)

## 13. Locking, privacy and emergencies

### Automatic lock

In Security & privacy → Screen lock, choose 30 seconds, one minute or five minutes. To lock immediately, use `Lock now` or BOOT with its default assignment.

<img src="screens/security.png" width="148" alt="Security menu"> <img src="screens/lock-timeout.png" width="148" alt="Lock timeout">

**Change the passcode**

Enter the current passcode, choose a new one and repeat it for confirmation. The device passcode is separate from the SIM PIN.

<img src="screens/screen-lock.png" width="148" alt="Screen lock"> <img src="screens/change-code.png" width="148" alt="Change passcode">

**Data protection**

The lock restricts access to the interface. jacceOS encrypts new phone journal entries on microSD using AES-GCM. This protection does not extend to flash storage, other files or physical access through USB or JTAG.

<img src="screens/lock-now.png" width="148" alt="Lock now"> <img src="screens/screen-lock-help.png" width="148" alt="Screen lock limitations">

### Radio silence

Blocks new LoRa transmissions, turns off Wi-Fi and requests modem shutdown. A LoRa transmission already in progress may finish. A confirmed emergency call can temporarily reactivate the modem.

<img src="screens/privacy.png" width="148" alt="Privacy controls"> <img src="screens/privacy-help.png" width="148" alt="Radio silence help">

**Voice-note microphone**

Disable new voice-note recordings. This software setting leaves the microphone physically connected. The modem handles the call microphone separately.

<img src="screens/microphone-help.png" width="148" alt="Microphone help">

### SOS limitations

**Keep a working phone available. Never place a test call to 112.** The emergency functions have no end-to-end hardware validation. Network availability, power, coverage and modem state can prevent calls or alert delivery.

<img src="screens/emergency.png" width="148" alt="Emergency settings"> <img src="screens/emergency-help.png" width="148" alt="Emergency control help">

**Emergency contact**

Select a number from Contacts or enter 6–15 digits with an optional leading `+`. This contact is used by the SOS slider and, if enabled, by fall alert texts. The number stays hidden on the locked screen.

<img src="screens/emergency-contact.png" width="148" alt="Select phone contact"> <img src="screens/emergency-number.png" width="148" alt="Emergency phone number">

**LXMF recipient**

Choose a mesh contact or enter the destination’s 32 hexadecimal digits. The LXMF recipient can differ from the phone contact. Check both addresses before enabling alerts.

<img src="screens/emergency-peer.png" width="148" alt="Select mesh contact"> <img src="screens/emergency-destination.png" width="148" alt="LXMF recipient">

**Emergency panel**

Press BOOT five times quickly, even while locked. Opening the panel alone places no call. Separate sliders let you call the SOS contact, request 112 or power off. Each action requires a full swipe.

<img src="screens/sos.png" width="148" alt="Emergency sliders">

**Emergency call**

The confirmation screen reminds you to use 112 only in a real emergency. The call uses the cellular modem with controls for mute, volume and hang-up. These images show a simulation. If the device fails, use another phone immediately.

<img src="screens/sos-confirm.png" width="148" alt="Simulated emergency confirmation"> <img src="screens/emergency-call.png" width="148" alt="Simulated emergency call">

### Fall detection

Set at least one recipient and choose SMS, LXMF or both. The sensor looks for reduced acceleration followed by impact and stillness. It can miss a fall or trigger when the device is dropped. It is not a medical device.

<img src="screens/fall-alerts.png" width="148" alt="Fall alert options">

**Cancel a false alarm**

You have ten seconds to cancel using the slider. jacceOS then attempts to notify the selected recipients, respecting radio silence. The last GPS fix and its UTC timestamp may be stale or missing. **Fall detection never automatically calls 112.**

<img src="screens/fall-countdown.png" width="148" alt="Fall alert countdown">

[↑ Contents](#contents) · [Italiano](guide.it.md#13-blocco-privacy-ed-emergenze) · [Español](guide.es.md#13-bloqueo-privacidad-y-emergencias)

## From Pescara to the Apennines

[Metro Olografix](https://olografix.org/) is a hacker association founded in Pescara, Italy, in 1994. Back then, exchanging messages could mean dialling into a bulletin board run by someone in your town. Today, putting a radio node on a rooftop can connect people on opposite sides of a valley.

Through [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/), the association tests 868 MHz LoRa links between the Adriatic coast and inland Abruzzo. One of the protocols used is [Reticulum](https://reticulum.network/).

Michelangelo developed [Bothy](https://github.com/Metro-Olografix/bothy), the basis of jacce, on this Reticulum network. The technical foundations come from [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) and Mark Qvist’s reference implementations of Reticulum and [LXMF](https://github.com/markqvist/LXMF). Over LoRa you can reach another compatible node without a mobile provider whenever a radio path exists. On Wi-Fi or LTE, you can join the same network over TCP. Group conversations need a reachable RRC service such as [rrcd](https://github.com/Metro-Olografix/rrcd).

## From a bothy to a jacce

A Scottish *bothy* is a simple shelter in the hills, often a stone building once used by shepherds or estate workers. Many are now left unlocked for walkers to use free of charge. Most have no electricity or running water. Travellers get a roof over their heads and leave the place ready for the next person. That custom inspired the name Bothy.

On the high summer pastures of Abruzzo, shepherds needed somewhere to gather their flocks at night, sleep and process milk. A *stazzo* could include a sheepfold and a hut built from local stone. These places came back to life each grazing season as the flocks moved between winter and summer pastures.

**jacce** draws on the word *iaccë*, recorded in the dialect of Scanno, in the province of L’Aquila, with the meaning of *stazzo*. It survives in the place names *Iaccë dë lla Rjéië* and *Iaccë dë lla Sparvèra*. The j in the project name stands for the initial sound of the English word *yes*. A *jacce* can refer to the whole pastoral site, including the enclosure. What links it to a Scottish bothy is the idea of a stopping place in the mountains, built with local resources and sustained by the work of those who came before.

**Further reading** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, entries 78 and 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

[↑ Contents](#contents)
