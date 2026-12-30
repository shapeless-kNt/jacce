#pragma once
#include "../modem/SimServices.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "../net/NetworkConfig.h"
#include "I18n.h"
#include "Notifications.h"
#include "../motion/MotionPolicy.h"
#include "../power/EnergyPolicy.h"

namespace jacce::model {

enum class Kind : uint8_t {
    Lxmf,
    Sms,
};

enum class Via : uint8_t { LoRa, Cellular, Propagation, Lte };

enum class Delivery : uint8_t {
    Received,
    Queued,
    Sending,
    Sent,
    Delivered,
    Failed,
};

struct Message {
    uint32_t id = 0;
    bool outgoing = false;
    std::string text;
    int64_t time = 0;
    Delivery state = Delivery::Received;
    Via via = Via::LoRa;
    uint16_t audio_ms = 0;
    bool audio_played = false;
    uint64_t sms_key = 0;
    bool sms_durable = true;
    bool sms_uncertain = false;
    std::string sms_error;
    // A conversation-list snippet is not a fetched history record.
    bool lxmf_preview = false;
    bool lxmf_unread = false;
    bool lxmf_unavailable = false;
    bool lxmf_more = false;
    bool direct_read = false;
    bool sms_unavailable = false;
    uint32_t lxmf_counter = 0;
};

struct Conversation {
    uint32_t id = 0;
    Kind kind = Kind::Lxmf;
    std::string title;
    std::string address;
    uint16_t unread = 0;
    std::vector<Message> messages;
    bool sms_sender_id = false;
    bool history_loading = false;
    bool history_failed = false;
    bool history_older = false;
    bool history_newer = false;
    bool history_full = false;
    std::string draft{};
};

struct Contact {
    uint32_t id = 0;
    std::string name;
    std::string phone;
    std::string lxmf;
};

enum class CallDir : uint8_t { Incoming, Outgoing, Missed };

struct CallLogEntry {
    std::string number;
    std::string name;
    CallDir dir = CallDir::Incoming;
    int64_t time = 0;
    uint32_t duration_s = 0;
    bool seen = false;
};

enum class CallState : uint8_t { Idle, Dialing, Alerting, Incoming, Active };

struct Call {
    CallState state = CallState::Idle;
    std::string number;
    std::string name;
    int64_t started = 0;
    bool muted = false;
    bool preparing = false;
    uint8_t volume = 3;
};

enum class ModemState : uint8_t { Off, Booting, Registering, Idle, NoSim, Error };

enum class DataLink : uint8_t { Down, Starting, Up, Failed };

enum class GaugeView : uint8_t { None, Runtime, Profiles, Diagnostics };

enum class WifiState : uint8_t { Off, Connecting, Connected, NoNetwork };

enum class Uplink : uint8_t { None, Wifi, Lte };

struct WifiScanResult {
    std::string ssid;
    int8_t rssi = 0;
    bool secure = true;
};

enum class UsbMode : uint8_t { SerialPort, Storage, ChargeOnly };
enum class UsbAuth : uint8_t { None, Passcode, Password };

struct Status {
    // A nonzero session identifies one physical host attachment.
    uint32_t usb_session = 0, usb_wait_ms = 0;
    UsbMode usb_mode = UsbMode::ChargeOnly;
    bool usb_after_eject = false;
    bool usb_storage = false, usb_storage_available = true;
    std::string usb_error;
    bool storage_ok = true;

    bool lora_ok = false;

    ModemState modem = ModemState::Off;
    enum class ModemRestore : uint8_t { None, Waiting, Applying, Applied, Failed, Unavailable, Incomplete, Mismatch };
    ModemRestore modem_restore = ModemRestore::None;

    uint8_t sim_lock=0,sim_result=0;
    int16_t sim_pin_left=-1,sim_puk_left=-1;
    int8_t ussd_mode=-1;
    bool sim_busy=false,ussd_busy=false;
    // The console and scan response live only in this unlocked session.
    uint8_t tool_id=0;
    bool tool_busy=false,tool_ok=false,scan_rejoin_failed=false;
    bool radio_unresponsive=false;
    bool modem_voltage_alarm=false;
    std::string tool_text;
    bool operator_known=false,operator_manual=false;
    std::string operator_plmn;
    int8_t operator_act=-1,radio_selection=-1;
    std::string sim_provider,ussd_text;
    int16_t creg=-1,cereg=-1;
    int8_t ims_switch=-1,ims_registered=-1,smsc=-1;
    // Unknown is distinct from a measured zero, e.g. CSQ 0 or CIREG 0.
    int8_t ims_supported=-1,volte_available=-1,call_volte=-1;
    bool last_call_csfb=false;
    int16_t lte_band=-1,csq=-1,rsrp=-999,rsrq_x2=-999;
    std::string radio_tech, internet_apn, reg_error, last_error;
    std::string baseband,call_error,sms_error, modem_model;
    bool sms_indexing = false;
    bool sms_index_partial = false;
    std::string plmn, ims_profile, tx_power, sms_path;
    std::string voice_diag, eps_loss;
    std::string pdp1, radio_ims, apn_error;
    enum class ApnRequest : uint8_t { Idle, Requested, Confirmed, Failed };
    ApnRequest apn_request = ApnRequest::Idle;
    int8_t ims_voice=-1, ims_sms=-1;
    enum class ImsRequest : uint8_t { Idle, Requested, Confirmed, Unconfirmed };
    ImsRequest ims_request = ImsRequest::Idle;
    int16_t battery_ma = 0, battery_avg_ma = 0;
    uint16_t remaining_mah = 0;
    uint16_t battery_minutes = UINT16_MAX;
    uint32_t locked_minutes = 0;
    int16_t gauge_mv = -1;  // BQ27220 sample, 0 = battery absent, -1 = no reading
    std::string modem_event, sms_stage, call_stage, transport, radio_mode, sim_services;
    uint32_t incoming_calls = 0;
    int8_t registration = -1;
    std::string last_detach;
    enum class AutoNetwork : uint8_t { Idle, Requested, Accepted, Failed };
    AutoNetwork auto_network = AutoNetwork::Idle;
    std::string auto_network_error;
    bool forcedRadioMode() const {
        return radio_mode.find(" / LTE only / ") != std::string::npos ||
               radio_mode.find(" / GSM only / ") != std::string::npos;
    }
    bool onNetwork() const { return modem == ModemState::Idle && registration != 0; }
    std::string operator_name;
    std::string rat;
    int8_t signal_bars = -1;

    DataLink data = DataLink::Down;
    bool hub_up = false;

    WifiState wifi = WifiState::Off;
    std::string wifi_ssid;
    std::string wifi_ip;
    bool ntp_running=false, ntp_synced=false;
    int8_t wifi_rssi = 0;
    Uplink uplink = Uplink::None;

    int8_t battery_pct = -1;
    bool charging = false;

    int8_t gnss_sats = -1;
    bool gnss_fix = false;
};

struct Announce {
    std::string name;
    std::string hash;
    uint8_t hops = 0;
    int64_t heard = 0;
    int16_t rssi = 0;
    float snr = 0;
    bool propagation_node = false;
};

struct Mesh {
    std::string identity_hash;
    std::string lora_summary;
    std::string propagation_node;
    std::string sync_state;
    int64_t last_sync = 0;
    int64_t last_announce = 0;
    uint32_t paths = 0;
    std::vector<Announce> announces;
};

enum class RrcPhase : uint8_t { Off, Finding, Connecting, Identifying, Greeting, Online, Recovering };

enum class RrcRoomState : uint8_t { Saved, Joining, Joined, Leaving, Recovering, NeedsKey, Error, Available };

struct RrcHub {
    std::string address;
    std::string name;
    std::string route;
    uint8_t hops = 0;
    bool saved = false;
    bool heard = false;
    bool active = false;
};

struct RrcRoom {
    std::string name;
    std::string topic;
    RrcRoomState state = RrcRoomState::Saved;
    uint16_t unread = 0;
    bool muted = false;
    std::string problem;
};

struct RrcLine {
    uint32_t id = 0;
    bool outgoing = false;
    std::string nick;
    std::string text;
    int64_t time = 0;
    Delivery state = Delivery::Received;
    bool system = false, unavailable = false, truncated = false, unread = false;
    std::string peer{}; // Full RRC identity for private replies, independent of the display label.
};

struct RrcTopic {
    std::string name, topic;
};

struct StoredReplies {
    std::string owner, hub;
    std::vector<RrcLine> replies;
};

struct Rrc {
    RrcPhase phase = RrcPhase::Off;
    std::string hub;
    std::string hub_name;
    std::string nickname;
    std::string notice;
    uint16_t body_limit = 350, link_rtt_ms = 0;
    uint8_t nickname_limit = 32;
    uint32_t air_ms = 0;
    std::vector<RrcHub> hubs;
    std::vector<RrcRoom> rooms;
    std::vector<RrcTopic> directory;
    bool directory_pending = false;
    std::string open_room;
    std::vector<RrcLine> lines;
    // Replies belong to the current hub, never to the public room history.
    std::vector<RrcLine> replies;
    std::vector<StoredReplies> saved_replies;
    // Kept across page changes and explicit backups, never auto-submitted.
    std::string split = "auto";
    bool queued = false;
    std::map<std::string,std::string> drafts;
    bool command_pending = false;
    std::string command_error;
    bool history_loading = false, history_error = false;
    bool history_older = false, history_newer = false;
    bool sending = false;

    // Boot may discover a different hub before the saved one. Keep private
    // replies out of the visible list until both identifiers match.
    bool restoreReplies(const std::string& owner,uint32_t& nextId) {
        if (owner.size()!=32 || hub.size()!=32) return false;
        for (auto it=saved_replies.begin();it!=saved_replies.end();++it) {
            if (owner!=it->owner || hub!=it->hub) continue;
            auto restored=std::move(it->replies);
            saved_replies.erase(it);
            for (auto& line:replies) restored.push_back(std::move(line));
            if (restored.size()>24) restored.erase(restored.begin(),restored.end()-24);
            for (auto& line:restored) line.id=++nextId;
            replies=std::move(restored);
            return true;
        }
        return false;
    }

    bool online() const { return phase == RrcPhase::Online; }
    const RrcRoom* room(const std::string& name) const {
        for (const auto& r : rooms)
            if (r.name == name) return &r;
        return nullptr;
    }
    uint32_t unreadTotal() const {
        uint32_t n = 0;
        for (const auto& r : rooms)
            if (!r.muted) n += r.unread;
        return n;
    }
};

constexpr uint16_t kMemoLimitMs = 15000;

struct MemoState {
    enum class Phase : uint8_t { Idle, Recording, Recorded, Playing };
    Phase phase = Phase::Idle;
    uint32_t conv = 0;
    uint32_t msg = 0;
    uint16_t length_ms = 0;
};

struct PublicWarning {
    uint32_t id = 0;
    uint16_t message_id = 0;
    std::string text;
    int64_t time = 0;
    bool acknowledged = false;
};

enum class LockPreview : uint8_t { Hidden, Count, Full };

enum class KeyAction : uint8_t { Back, Home, Action, ScrollDown, ScrollUp, Messages, Mesh, Sync, Lock, VoiceNote, None };
constexpr uint8_t kKeyActionCount = 11;

enum class UplinkPriority : uint8_t { WifiFirst, LteFirst, WifiOnly, LteOnly };

struct WifiNetwork {
    std::string ssid;
    std::string password;
    net::IPv4Config ip;
};

enum class LteData : uint8_t { Off, OnDemand, Always };
enum class LteMode : uint8_t { Off, Data, Voice, Both };

struct Ifac {
    std::string network;
    std::string passphrase;
    bool on() const { return !network.empty() || !passphrase.empty(); }
    bool operator==(const Ifac& o) const { return network == o.network && passphrase == o.passphrase; }
    bool operator!=(const Ifac& o) const { return !(*this == o); }
};

struct Settings {
    UsbMode usb_default = UsbMode::ChargeOnly;
    UsbAuth usb_auth = UsbAuth::None;
    uint8_t usb_timeout = 10; // seconds, 0 waits for an explicit choice
    i18n::Language language = i18n::Language::English;

    std::string display_name = "jacceOS";

    std::string lxmf_name,rrc_name,bt_name,espnow_name;
    const std::string& nameFor(const std::string& overrideName)const{return overrideName.empty()?display_name:overrideName;}
    bool lora_power=true,gnss_on=true;
    bool lora_tx = true;

    int8_t lora_tx_power_dbm = 22;

    bool lora_external_antenna = false;

    uint16_t announce_min = 30;
    bool propagation = true;

    bool modem_power = false;
    bool lte_voice = true;
    LteData lte_data = LteData::Off;
    LteData lte_data_preference = LteData::OnDemand;
    uint16_t lte_sync_min = 0;
    std::string rrc_hub; // USB service destination, independent of TCP transport
    std::string hub_host;
    uint16_t hub_port = 4242;

    bool wifi_on = false;
    std::vector<WifiNetwork> wifi_networks;
    UplinkPriority uplink_priority = UplinkPriority::WifiFirst;

    // The mesh uses a single TCP interface. Its gravity follows the active uplink.
    int32_t gravity_lora = 0, gravity_wifi = 0, gravity_lte = 0;
    Ifac lora_ifac, hub_ifac;
    bool stamps_enforced = false;
    bool ratchets_enforced = true;

    bool radio_silence = false;
    bool mic = true;
    uint8_t voice_destination = 0; // 0 auto, 1 internal only, 2 SD only
    LockPreview lock_preview = LockPreview::Hidden;
    bool mute_audio=false;
    uint8_t audio_volume=100;
    bool banners = false;

    uint16_t auto_lock_s = 60;

    bool ntp_enabled = true;
    std::string ntp_server = "pool.ntp.org";
    bool step_counter=true, motion_wake=true, fall_detection=false;
    EnergyProfile energy_profile = EnergyProfile::Balanced;
    uint8_t lte_watchdog = 1; // 0: 3 s, 1: 90 s, 2: 5 min
    bool power_log = false;
    bool vibration_on = true;
    std::string emergency_lxmf;
    bool fall_sms=true, fall_lxmf=true;
    std::string emergency_contact;
    uint8_t side_action=0;
    uint8_t timezone_idx = 10;
    bool custom_wallpaper = false;
    uint8_t builtin_wallpaper = 0;
    uint8_t font_size = 1;
    uint8_t font_pack = 0;
    bool show_shortcuts = true;
    bool bluetooth_on = false;
    bool key_sound=true;
    bool touch_feedback = true;
    uint8_t frontlight = 0;
    bool kbd_backlight = false;
    bool display_inverted = false;

    KeyAction touch_keys[3] = {KeyAction::Back, KeyAction::Home, KeyAction::Action};

    bool loraTransmits() const { return lora_power && lora_tx && !radio_silence; }
    bool modemOn() const { return modem_power && !radio_silence; }
    LteData lteData() const { return modemOn() ? lte_data : LteData::Off; }
    bool voiceOn() const { return modemOn() && lte_voice; }
    // Radio silence overrides both services without changing the saved mode.
    LteMode lteMode() const {
        if (!modem_power) return LteMode::Off;
        if (lte_data == LteData::Off) return lte_voice ? LteMode::Voice : LteMode::Off;
        return lte_voice ? LteMode::Both : LteMode::Data;
    }
    void normalizeLte() {
        if (lte_data != LteData::Off) lte_data_preference = lte_data;
        if (lte_data_preference != LteData::Always) lte_data_preference = LteData::OnDemand;
        if (!lte_voice && lte_data == LteData::Off) modem_power = false;
    }
    void setLteData(LteData data) {
        lte_data = data;
        normalizeLte();
    }
    void setLteMode(LteMode mode) {
        normalizeLte();
        modem_power = mode != LteMode::Off;
        if (!modem_power) return;
        lte_voice = mode != LteMode::Data;
        lte_data = mode == LteMode::Voice ? LteData::Off : lte_data_preference;
    }
    void cycleLteMode() {
        if (radio_silence) return;
        switch (lteMode()) {
            case LteMode::Off:   setLteMode(LteMode::Data); break;
            case LteMode::Data:  setLteMode(LteMode::Voice); break;
            case LteMode::Voice: setLteMode(LteMode::Both); break;
            case LteMode::Both:  setLteMode(LteMode::Off); break;
        }
    }
    bool wifiOn() const { return wifi_on && !radio_silence; }
};

struct Features {
    bool cellular = false;
    bool emergency_call = false;
    bool phone() const { return cellular || emergency_call; }
    bool lora_rx_only = true;
};

struct MotionStatus {
    bool available=false, counting=false, waking=false, fall_ready=false, stationary=false;
    uint32_t steps=0, wake_event=0, fall_event=0;
    std::string result;
};
struct Model {
    MotionStatus motion;
    Features features;
    Status status;
    Settings settings;
    Mesh mesh;
    Call call;
    std::vector<Conversation> conversations;
    // Inactive chat drafts are private, read-only snapshots. Display names
    // are not stable peer IDs and must never be used to address a recipient.
    std::map<std::string,std::string> session_drafts;
    std::vector<Contact> contacts;
    std::vector<CallLogEntry> call_log;
    std::vector<PublicWarning> warnings;
    MemoState memo;
    Rrc rrc;
    std::vector<WifiScanResult> wifi_scan;
    bool wifi_scanning = false;

    Conversation* conversation(uint32_t id) {
        for (auto& c : conversations)
            if (c.id == id) return &c;
        return nullptr;
    }
    Contact* contact(uint32_t id) {
        for (auto& c : contacts)
            if (c.id == id) return &c;
        return nullptr;
    }

    bool loraTransmits() const { return !features.lora_rx_only || settings.loraTransmits(); }
    uint32_t unreadTotal() const {
        uint32_t n = 0;
        for (const auto& c : conversations) n += c.unread;
        return n;
    }

    uint32_t unread(Kind kind) const {
        uint32_t n = 0;
        for (const auto& c : conversations) if (c.kind == kind) n += c.unread;
        return n;
    }

    uint32_t missedCalls() const {
        if (!features.cellular) return 0;
        uint32_t n = 0;
        for (const auto& e : call_log)
            if (e.dir == CallDir::Missed && !e.seen) ++n;
        return n;
    }
};

}
