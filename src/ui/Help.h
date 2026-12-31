#pragma once

#include <string_view>

#include "I18n.h"

namespace jacce::ui::help {

// Only resolve the guide when requested. Match fixed titles within each app.
// Dynamic titles (contacts, conversations, files) use that app's default guide.
inline const char* guide(std::string_view app, std::string_view title) {
    auto page = [title](const char* key) { return title == TR(key); };
    if (page("Quick controls"))
        return TR("Tap the first tile to choose voice, SMS, data or radio technology. The bars show 2G for GSM, G for GPRS, E for EDGE and 4G for LTE. Data only blocks ordinary outgoing calls and SMS. Incoming calls and SMS stay silent. Open Tasks to manage memory.");
    if (page("Network technology"))
        return TR("The check mark shows your preference. The bars show the current network. On GSM (2G), the network negotiates GPRS (G) or EDGE (E). LTE appears as 4G.");
    if (page("Power"))
        return TR("Restart reloads the system. Power off shuts the device down. Save your work first.");
    if (app == "") {
        if (page("Applications"))
            return TR("Tap a tile or press its letter to open it. Tap the status bar for quick controls. The arrow takes you back. Tap ? on any page for help.");
        if (page("Messaging"))
            return TR("Use SMS for phone numbers. Open LoRa for LXMF and RRC. BT Chat and ESP-NOW work with nearby devices.");
        if (page("Utilities"))
            return TR("Plan events, tasks and alarms, take notes or calculate. Navigation can use GNSS. RSS needs Wi-Fi or mobile data.");
        if (page("Media"))
            return TR("Use the player and library for local files. Stream plays internet radio over Wi-Fi or mobile data.");
        if (page("Tools"))
            return TR("Manage files or steps here. Ping measures response times, Traceroute shows the network path and SSH opens a remote session.");
    }
    if (app == "phone") {
        if (page("Recent calls"))
            return TR("A missed call counts as seen when its row is visible. Tap a number to copy it to the keypad.");
        if (page("Emergency call"))
            return TR("Use 112 only in a real emergency. If a call fails, use another working phone.");
        return TR("Enter the number and tap Call. Recent shows your call history. Ordinary calls require voice service and network coverage.");
    }
    if (app == "contacts") {
        return TR("Add a contact or tap a name to see available actions. Save the phone number for calls and SMS, or the LXMF address for mesh messages.");
    }
    if (app == "sms") {
        return TR("Conversations open at the first unread SMS. Unread messages stay unread after restart. Insert the original card to see saved messages. Enable voice to send SMS.");
    }
    if (app == "lxmf") {
        return TR("Choose a contact or enter an LXMF address. Scroll through the conversation for earlier or later messages. Tap Full message to read long texts.");
    }
    if (app == "lora") {
        if (page("LXMF name"))
            return TR("Set the name shown on LXMF. Leave it empty to use the device name.");
        return TR("The numbers show unread messages. Open LXMF Direct for private messages or RRC Chat for rooms. LXMF node shows your network connections.");
    }
    if (app == "bitchr") return TR("Independent port of the original BitchR by NeURo. Choose an RRC hub and room. /window N changes rooms, /query nick starts private replies, /close closes the query or leaves the room. /queue shows pending messages. /help lists commands. /window 1 = hub. /logo list, /logo save, /split auto|always|off. Alt+Sym+N/P/I/O/L/1-9, Alt+Sym+Space (Tab).");
    if (app == "bitchx") return TR("Independent port of the original BitchX. /server host 6667 nick #room (TCP), /server +host 6697 nick (TLS). /sasl user, /pass, /ircv3 on, /tls on. /join #room, /query nick, /window N, /msg, /me, /topic, /names, /whois, /mode, /op, /kick, /ban, /part, /away, /help dcc, /help script, /help scan, /help set, /help rel, /help on, /help mode, /help sasl, /disconnect, /alias, /assign, /timer 5 /who, /queue q {names}, /queue -do q, /ignore, /reply, /history, /chathistory, /notify, /lastlog, /next, /prev, /cycle, /partall, /reconnect, /raw, /quit. Alt+Sym+N/P/I/O/L/1-9, Alt+Sym+Space (Tab).");
    if (app == "rrc") {
        if (page("Hub replies"))
            return TR("Scroll to read the entire reply. Known members is a partial local list. Only the hub can confirm membership. A timeout does not mean the command failed. Check before repeating it.");
        if (page("Commands"))
            return TR("Tap a query to send it. Type other commands in the message field. Use /msg with a known nickname or the full identity for a private message. The hub may require operator privileges.");
        if (page("Hub") || page("Available hubs") || page("RRC hub address"))
            return TR("Choose an available hub or enter its address. Disconnect from the current hub before switching.");
        if (page("All rooms") || page("Join a room"))
            return TR("Refresh the list or enter the room name. If the room is private, ask its host for the key.");
        return TR("Tap a room to read its saved messages even while reconnecting. Scroll for other pages. Enter /who for members or /help for commands. Open More to review hub replies.");
    }
    if (app == "mesh") {
        if (page("Advanced"))
            return TR("Announcements let other nodes find you. A propagation node can hold messages until you sync. Fewer automatic announcements reduce radio activity.");
        if (page("Heard nodes"))
            return TR("Select a node to see its address and available actions. A past announcement does not guarantee a current route.");
        return TR("Announce your node so others can find it. Check the interfaces for radio and hub status. Use Advanced to inspect routes or change automatic announcements.");
    }
    if (app == "btchat") {
        if (page("Send file"))
            return TR("On microSD, put a file up to 4 KB in /jacce/bt-outbox. Select it to send it to the paired device.");
        if (page("Name"))
            return TR("The device name is the default for communication apps. Leave an app's name blank to reuse the default.");
        if (page("Advanced"))
            return TR("Review paired devices. Remove a pairing if you no longer want to use that device.");
        return TR("Compare the pairing codes before connecting. Tap the unread count to see new messages. Disconnecting clears the chat.");
    }
    if (app == "espnow") {
        if (page("Name"))
            return TR("The device name is the default for communication apps. Leave an app's name blank to reuse the default.");
        return TR("Use Wi-Fi and the same room key on both devices. Tap the unread count to see new messages. Leaving the room or locking this device clears the session.");
    }
    if (app == "steps") {
        if (page("Advanced"))
            return TR("Turn off motion wake and fall detection here. If counting is also off, the sensor can switch off. Reset deletes the saved count.");
        if (page("Step goal"))
            return TR("Choose a step target for the progress bar. Changing the goal keeps your current count.");
        return TR("Turn counting off to keep your total without adding steps. To switch the sensor off, also disable motion wake and fall detection. Reset clears the count.");
    }
    if (app == "games") {
        if (page("Trail"))
            return TR("Steer with W A S D. Collect the targets without hitting a wall or your trail. Space pauses or resumes.");
        if (page("Rebound"))
            return TR("Launch with W or Enter. Move with A and D to return the ball and clear the targets. Space pauses or resumes.");
        if (page("Stack"))
            return TR("Move with A and D, rotate with P and L. S lowers the piece, W drops it and O holds it. Space pauses or resumes.");
        return TR("Choose a game to see scores. Start a round with New. B switches music on or off and M controls effects.");
    }
    if (app == "calc") {
        return TR("Enter an expression and press = or Enter. SCI opens scientific functions. DEG and RAD change the angle unit. AC clears the display.");
    }
    if (app == "calendar") {
        return TR("Choose a day to see or add events. Save the event before leaving. Today returns to the current date.");
    }
    if (app == "tasks") {
        return TR("Add a task, enter the text and save. Tap the box to mark it complete, or edit the task to delete it.");
    }
    if (app == "notes") {
        if (page("Voice notes"))
            return TR("Record a clip, then tap Stop. Select a saved WAV file to play it. Recording needs a microphone and microSD.");
        return TR("Create or edit a note and save before leaving. For voice notes, enable the microphone and use the recording controls.");
    }
    if (app == "alarm") {
        if (page("Ringtone"))
            return TR("Choose an internal tone or audio on microSD. Set a fallback tone in case the file is unavailable.");
        return TR("Set the time, choose once or daily, enable the alarm and save. Alarms also ring while locked, asleep or muted.");
    }
    if (app == "library") {
        return TR("Open a folder and select a document. Use the arrows to change pages. Go back to return to the file list.");
    }
    if (app == "files") {
        return TR("Tap a drive or folder to expand it. Tap to open a file. Hold a file or folder for details. Use Select for multiple files, then Copy or Cut. Open the destination and tap Paste. Only empty folders can be deleted.\n\nModem requires your PIN. Copies in /Modem/ on microSD are not encrypted. Deletion is permanent.");
    }
    if (app == "navigation") {
        return TR("Select a monochrome PBM map. Enable GNSS for a fix. To show your position, the map needs a matching .bounds file.");
    }
    if (app == "player") {
        return TR("Open an audio file and tap Play. Stop ends playback. Adjust the volume from the status bar.");
    }
    if (app == "stream") {
        return TR("Add the direct URL of an MP3 radio stream, then tap the favorite to listen. Playback uses Wi-Fi or mobile data.");
    }
    if (app == "rss") {
        return TR("Add the URL of an RSS or Atom feed. Tap a favorite to fetch entries, then choose an article to read the summary.");
    }
    if (app == "ping") {
        return TR("Enter a host and tap Start to measure response times. A timeout can mean the host ignores these requests.");
    }
    if (app == "traceroute") {
        return TR("Start a trace to see the hops to your destination. Some routers do not reply. Stop ends the trace.");
    }
    if (app == "ssh") {
        if (page("Advanced"))
            return TR("Set the port specified by your server administrator. The usual SSH port is 22.");
        return TR("Enter your server and account details. Check the host fingerprint independently before connecting. Close ends the session.");
    }
    if (app == "settings") {
        if (page("Energy") || page("Battery life") || page("Energy log"))
            return TR("Choose a profile for standby, then review sensors, sounds and background work. Tap the status bar to control radios and lights separately.");
        if (page("Power saving") || page("Power profile") || page("Modem check interval"))
            return TR("All profiles allow CPU and LTE sleep when safe. Calls and SMS wake the phone via RI. Maximum savings batches motion samples. Set a 3 s backup in Power saving if RI is unreliable.");
        if (page("Motion"))
            return TR("Counting, wake gestures and fall detection share a sensor. Switch off all three to power it down. Touch still wakes the screen.");
        if (page("Sounds & haptics"))
            return TR("Adjust key sounds, vibration and voice recording independently. Switching off vibration also affects alarms and calls.");
        if (page("Timed sync every"))
            return TR("On demand and fewer syncs save battery. Choose Voice and SMS to keep calls and turn off data.");
        if (page("Language"))
            return TR("Choose the language for all menus, buttons and guides.");
        if (page("Find a setting"))
            return TR("Enter part of a setting name or a related word. Tap a result to open the corresponding page.");
        if (page("Display & text") || page("Font family") || page("Text size") || page("Wallpaper"))
            return TR("Adjust the typeface, text size or wallpaper. For screen lighting, tap the status bar.");
        if (page("Device") || page("General") || page("Keyboard & buttons") || page("Key help") || page("Side button"))
            return TR("Set the device name, clock and key actions. Shortcuts show the letter you can press to open each app.");
        if (page("Date & time") || page("Time zone") || page("Set clock") || page("Network time") || page("NTP server"))
            return TR("Select the time zone first. Use network time with an internet connection or set the local date and time manually.");
        if (page("Connections"))
            return TR("Choose a radio to adjust its settings. Reticulum over IP uses a hub over Wi-Fi or mobile data.");
        if (page("Bluetooth"))
            return TR("Turn Bluetooth on, then open BT Chat in Messaging to connect to a nearby device.");
        if (page("IP transport") || page("Internet priority") || page("Reticulum hub"))
            return TR("Set the hub address and port, then choose which connection to try first. Both Wi-Fi and LTE must be enabled separately to use both.");
        if (page("LoRa") || page("Transmit power") || page("Antenna"))
            return TR("Choose the antenna in use. Lower transmit power can save energy when nearby nodes are still reachable.");
        if (page("Access point") || page("Manual APN") || page("Internet APN"))
            return TR("Use the internet APN supplied by your mobile operator. Check the spelling before saving.");
        if (page("Modem") || page("Network & signal") || page("Firmware") || page("Voice & IMS") || page("Registration") || page("Recent events") || page("Baseband"))
            return TR("Refresh to check registration and signal. Use the sections to inspect voice service, messages and data. A signal alone does not confirm IMS registration.");
        if (page("SIM") || page("Enter SIM PIN") || page("Unblock SIM (PUK)") || page("USSD services"))
            return TR("Use only the PIN, PUK or service codes provided for this SIM. Check remaining attempts before sending a code.");
        if (page("USB tethering"))
            return TR("Choose RNDIS or ECM to match your computer’s USB network driver. If no adapter appears, restart this device and try the other mode. Data charges may apply.");
        if (page("Network selection"))
            return TR("Automatic lets your SIM choose. Scan to select a network manually. Unavailable networks cannot be selected.");
        if (page("AT console") || page("Command list") || page("Response"))
            return TR("Choose a command or type one. Check the command before sending. The response may contain private data.");
        if (page("Cellular") || page("Cellular services") || page("Mobile data"))
            return TR("Voice includes SMS. Choose the radio and operator separately. Data only blocks normal outgoing calls and SMS. The phone stays silent without rejecting incoming calls, so you may miss them. Received SMS are saved without alerts. You can still try SOS and 112. Data modes remember On demand or Always on. Charges may apply.");
        if (page("Data usage"))
            return TR("Check the SIM and network before enabling data. Tethering shares mobile data over USB. Your operator may charge for traffic.");
        if (page("Wi-Fi") || page("Add network") || page("Other network"))
            return TR("Scan for a network or enter its name manually. Save the details and check that the device connects.");
        if (page("Static IPv4") || page("Wi-Fi IP"))
            return TR("Use automatic addressing unless your network requires a fixed address. For a static address check the gateway, subnet and DNS.");
        if (page("Reticulum") || page("Propagation node") || page("Announce every"))
            return TR("Announcements let other nodes find you. A propagation node can hold messages until you sync. Fewer automatic announcements reduce radio activity.");
        if (page("Routing"))
            return TR("For equivalent announcements, Reticulum prefers the interface with the higher value. Zero is the default. Negative values lower preference. TCP uses the value for the active connection. Uplink priority still chooses Wi-Fi or LTE. Tap Save to apply all three values.");
        if (page("Device name") || page("LXMF name"))
            return TR("The device name is the default for communication apps. Leave an app's name blank to reuse the default.");
        if (page("USB") || page("Default mode") || page("Selection timeout"))
            return TR("Charge only disables USB data. The timer selects the default mode. Set it to 0 to choose manually. Unlock this device to use Serial or Storage, even after the timer expires. For setup, choose Serial and tap Start. You have two minutes.\n\nStorage restarts this device and pauses calls. Internal holds personal files and may be empty. Private settings and databases stay hidden.\n\nSafely eject all drives on the computer. This device restarts automatically. Leave the cable connected unless Storage stays open after safe ejection.");
        if (page("File access"))
            return TR("Protect USB storage with the device passcode or a separate password. Use 6 to 64 printable characters without accents or spaces at the ends. Avoid a single repeated character. To change protection, enter your device passcode. This does not encrypt files.");
        if (page("Backup & restore") || page("Create backup") || page("Restore backup"))
            return TR("The backup includes settings, messages, credentials, identities, internal files and /jacce, /Voice and /.jacce051 on microSD. Your device passcode encrypts the text file /jacce.txt. Choose a long code and keep it for restore. Only if /jacce.txt is missing will the device read /jacce.jbk. Calls pause during restart.");
        if (page("LoRa access code") || page("Hub access code"))
            return TR("Use the same network name and passphrase as the other participants. Mismatched settings can stop communication.");
        if (page("Emergency & SOS") || page("Emergency") || page("Emergency contact") || page("Fall detection") || page("LXMF recipient"))
            return TR("Check the recipient and delivery method before enabling fall alerts. Disabling detection stops automatic fall alerts.");
        if (page("Microphone & voice notes"))
            return TR("Blocks new voice-note recordings; this is not a hardware microphone disconnect. The call microphone belongs to the modem.");
        if (page("Notifications") || page("Calls") || page("Banners & previews") || page("System alerts") || page("Messages") || page("RRC channels") || page("Alert mode") || page("Select WAV from SD") || page("Ringtone") || page("Vibration pattern") || page("Alert sounds"))
            return TR("Choose the event or channel, select an alert mode and test the result. Check the global vibration setting if you feel no vibration.");
        if (page("Vibration composer") || page("Melody composer"))
            return TR("Build a pattern in order, preview it and save the result. Keep the sequence within the displayed limits.");
        if (page("Security & privacy") || page("Auto-lock after") || page("Change passcode"))
            return TR("Choose the inactivity delay before locking. To change the passcode, enter the current one and confirm the new one.");
        if (page("About"))
            return TR("Check the installed version and device information here before reporting a problem.");
        if (page("Advanced"))
            return TR("These options apply to the section you just opened. Check the current values before changing them.");
        return TR("Choose a section or use Find to locate a setting. Tap a switch to change it. For editable fields, use Save before going back.");
    }
    return TR("Tap a tile or press its letter to open it. Tap the status bar for quick controls. The arrow takes you back. Tap ? on any page for help.");
}

} // namespace jacce::ui::help
