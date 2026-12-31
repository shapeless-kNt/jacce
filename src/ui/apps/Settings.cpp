#include "../I18n.h"
#include "../../power/WakeStats.h"
#include "../../power/LoRaRest.h"
#include "../../power/StandbyMeter.h"
#include "VoiceChoice.h"
#include "CallArchive.h"
#if __has_include("modem/BasebandPackage.h")
#include "modem/BasebandPackage.h"
#include "modem/PdpContext.h"
#else
#include "../../modem/BasebandPackage.h"
#include "../../modem/PdpContext.h"
#endif
#include <memory>
#include <array>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cctype>

#include "../Shell.h"
#include "../Cellular.h"
#include "../../modem/CellularTools.h"
#include "../../modem/NativeAudio.h"
#include "../WifiSignal.h"
#include "../CellDiagnostics.h"
#include "../ClockSettings.h"
#include "../PasscodePolicy.h"
#include "../Text.h"
#include "../Theme.h"
#include "../assets/assets.h"
#include "../Widgets.h"
#include "Apps.h"
#include "MeshOptions.h"

namespace jacce::ui::apps {

void toggleFallDetection();

namespace {

using namespace jacce::model;

enum PageKind {
    kRoot, kArchives, kArchiveText, kDevice, kGeneral, kBluetooth,
    kLanguage,
    kTime,
    kNtp,
    kNtpHost,
    kWifiIp,
    kWifiStatic,
    kEmergency,
    kEmergencyNumber,
    kEmergencyLxmf,
    kKeyHelp,
    kSetTime,
    kTimezone,
    kNotifications,kPreviews,kNotificationCalls,kNotificationEvents,kNotificationDevice,kNotificationRooms,kNotificationProfile,kComposeTone,kComposeBuzz,
    kInternetPriority,
    kInterfaces,
    kLora,
    kLte,kSim,kSimPin,kSimUssd,kTraffic,
    kHub,
    kWifi,
    kWifiAdd,
    kReticulum,
    kName,kUsb,kUsbTimeout,kUsbAccess,
    kAdvanced, kGravity,
    kIfac,
    kKeys,
    kVoiceNotes,
    kSecurity,
    kPasscode,
    kDisplay,
    kFonts,
    kFontSizes,
    kFind,
    kWallpapers,
    kAbout,
    kPropagation,
    kModemDiagnostics, kManualApn,
    kEnergy, kEnergyProfile, kMotion, kSounds, kPowerSaving, kBatteryLife, kEnergyLog, kEnergyAdvanced, kEnergyDetails,
    kMobileData, kFallAlerts,kPhoneSettings,kCallSettings,kCallNotice,kCallRules,kCallFiles,
    kBackup, kBackupCode,
    kTechnology, kOperators, kApn, kImsInfo, kRadioInfo, kSmsInfo, kEvents, kRegistration, kModem, kBaseband,
    kAtTerminal, kAtPresets, kAtReply,
};

// Static UI tables keep translation IDs in flash. Resolve them when the page
// or dialog opens, so a language change never leaves cached translations.
struct SettingLabel {
#ifdef ESP_PLATFORM
    // Identifiers in the search index with no catalog entry.
    static constexpr const char* plain[] = {"GPS", "WiFi DHCP DNS IPv4", "SIM", "PIN PUK USSD", "USB"};
    static_assert(i18n::count + std::size(plain) < UINT16_MAX);
    uint16_t index = UINT16_MAX;

    constexpr SettingLabel() = default;
    constexpr SettingLabel(const char* key) : index(i18n::keyIndex(key)) {
        if (index != i18n::count) return;
        for (auto literal : plain) {
            if (!__builtin_strcmp(key, literal)) return;
            ++index;
        }
        // A missing key is a compile error in every constexpr table below.
        std::abort();
    }
    const char* text() const {
        if (index == UINT16_MAX) return nullptr;
        return index < i18n::count ? i18n::trLiteral(index) : plain[index - i18n::count];
    }
#else
    const char* key = nullptr;
    constexpr SettingLabel() = default;
    constexpr SettingLabel(const char* key) : key(key) {}
    const char* text() const { return key ? TR(key) : nullptr; }
#endif
};

struct PresetMenu {
    struct Item { SettingLabel label; uint16_t value; };
    SettingLabel title;
    void (*apply)(unsigned);
    static constexpr size_t capacity = 5;
    Item items[capacity];
};

const char* onOff(bool b) { return b ? TR("On") : TR("Off"); }

const char* profileName(EnergyProfile profile) {
    switch (profile) {
        case EnergyProfile::Performance: return TR("Eco quick");
        case EnergyProfile::Maximum: return TR("Maximum savings");
        case EnergyProfile::Balanced: return TR("Balanced");
    }
    return TR("Balanced");
}

const char* alertName(unsigned i){
    switch(static_cast<notify::Event>(i)){
      case notify::Event::Sms:return TR("SMS");
      case notify::Event::Lxmf:return TR("LXMF Direct");
      case notify::Event::Rrc:return TR("RRC channels");
      case notify::Event::Bluetooth:return TR("BT Chat");
      case notify::Event::IncomingCall:return TR("Incoming call");
      case notify::Event::MissedCall:return TR("Missed call");
      case notify::Event::LowBattery:return TR("Battery low");
      case notify::Event::PublicWarning:return TR("Public warning");
      case notify::Event::Fall:return TR("Fall detected");
      case notify::Event::DeliveryFailed:return TR("Delivery failed");
      case notify::Event::Charging:return TR("Charging");
      default:return "";
    }
}
const char* alertMode(unsigned m){switch(m){case 1:return TR("Sound only");case 2:return TR("Vibration only");case 3:return TR("Sound & vibration");default:return TR("Silent");}}
const char* previewText(LockPreview p) {
    switch (p) {
        case LockPreview::Hidden: return TR("No icons");
        case LockPreview::Count: return TR("Counts");
        case LockPreview::Full: return TR("Text");
    }
    return "";
}

std::string autoLockText(uint16_t s) {
    if (s == 0) return TR("Never");
    if (s < 60) return std::to_string(s) + " s";
    return std::to_string(s / 60) + " min";
}

std::string minutesText(uint16_t m) {
    if (m == 0) return TR("Off");
    if (m % 60 == 0) return std::to_string(m / 60) + " h";
    return std::to_string(m) + " min";
}

const char* keyActionText(KeyAction a) {
    switch (a) {
        case KeyAction::Back: return TR("Back");
        case KeyAction::Home: return TR("Home / apps");
        case KeyAction::Action: return TR("Main action");
        case KeyAction::ScrollDown: return TR("Page down");
        case KeyAction::ScrollUp: return TR("Page up");
        case KeyAction::Messages: return "LXMF";
        case KeyAction::Mesh: return TR("LXMF node");
        case KeyAction::Sync: return TR("Sync now");
        case KeyAction::Lock: return TR("Lock");
        case KeyAction::VoiceNote: return TR("Voice note");
        case KeyAction::None: return TR("Nothing");
    }
    return "";
}

const char* dataModeText(LteData d) {
    switch (d) {
        case LteData::Off: return TR("Off");
        case LteData::OnDemand: return TR("On demand");
        case LteData::Always: return TR("Always on");
    }
    return "";
}

constexpr uint32_t kManual = 0xFFFFFFFFu;

const char* priorityText(UplinkPriority p) {
    switch (p) {
        case UplinkPriority::WifiFirst: return TR("Wi-Fi, then cellular");
        case UplinkPriority::LteFirst: return TR("Cellular, then Wi-Fi");
        case UplinkPriority::WifiOnly: return TR("Wi-Fi only");
        case UplinkPriority::LteOnly: return TR("Cellular only");
    }
    return "";
}

std::string rssiText(int8_t rssi) {
    if (!wifiSignal::valid(rssi)) return TR("Unknown");
    const auto bars = wifiSignal::bars(rssi);
    return std::string(size_t(bars), '|') + std::string(size_t(4 - bars), '.') + " " + std::to_string(rssi) + " dBm";
}

Settings& cfg() { return shell::model().settings; }

void changed() { shell::settingsChanged(); }

std::string loraState() {
    const Model& m = shell::model();
    if(!m.settings.lora_power)return TR("Off");
    if (!m.status.lora_ok) return TR("down");
    if (!m.loraTransmits()) return TR("RX only");
    return "RX/TX";
}

std::string lteState() {
    const Settings& s = cfg();
    if (s.radio_silence) return TR("silenced");
    return cellular::serviceLabel(s.lteMode());
}

std::string wifiState() {
    const Model& m = shell::model();
    const Settings& s = m.settings;
    if (s.uplink_priority == UplinkPriority::LteOnly) return TR("not used");
    if (!s.wifi_on) return TR("off");
    if (s.radio_silence) return TR("silenced");
    switch (m.status.wifi) {
        case WifiState::Connected: return m.status.wifi_ssid;
        case WifiState::Connecting: return TR("joining");
        case WifiState::NoNetwork: return s.wifi_networks.empty() ? TR("no networks") : TR("out of range");
        case WifiState::Off: break;
    }
    return TR("off");
}

std::string uplinkText() {
    switch (shell::model().status.uplink) {
        case Uplink::Wifi: return TR("via Wi-Fi");
        case Uplink::Lte: return TR("via LTE");
        case Uplink::None: break;
    }
    return TR("no IP link");
}

std::string hubText() {
    const Settings& s = cfg();
    if (s.hub_host.empty()) return TR("not set");
    return s.hub_host + ":" + std::to_string(s.hub_port);
}

class SettingsApp final : public PagedApp {
public:
    const char* id() const override { return "settings"; }
    GaugeView gaugeView() const override {
        if (!isOpen()) return GaugeView::None;
        switch (top().kind) {
            case kEnergy: return GaugeView::Runtime;
            case kEnergyProfile: return GaugeView::Profiles;
            case kBatteryLife: case kEnergyDetails: case kEnergyAdvanced: case kModem: case kModemDiagnostics: case kBaseband: case kImsInfo: return GaugeView::Diagnostics;
            default: return GaugeView::None;
        }
    }
    const char* name() const override { return TR("Settings"); }
    const char* icon() const override { return LV_SYMBOL_SETTINGS; }
    char shortcut() const override { return 's'; }

    usbconfig::Phase usb_phase_=usbconfig::Phase::Idle;
    UsbMode usb_mode_=UsbMode::ChargeOnly;
    using BasebandState = Backend::BasebandState;
    BasebandState baseband_state_=BasebandState::Idle;
    bool taskProtected()const override {
        return shell::backend().basebandState()==BasebandState::Downloading ||
            (isOpen() && (top().kind==kBackup || top().kind==kBackupCode || usb_phase_!=usbconfig::Phase::Idle));
    }
    BackupResult backup_status_ = BackupResult::Idle;
    using ModemRestore = Status::ModemRestore;
    ModemRestore modem_restore_ = ModemRestore::None;
    // PagedApp also calls leaving() for a repaint of the same page. Cancel
    // only on actual navigation away, loss of foreground or an explicit tap.
    void leaveBackup() {
        if (isOpen() && top().kind == kBackup) shell::backend().cancelBackupRead();
    }
    void onPause()override{
        leaveBackup();
        if (isOpen() && (top().kind == kAtTerminal || top().kind == kUsbAccess || top().kind == kBackupCode))
            for (auto* f : fields_) if (f && lv_obj_is_valid(f)) lv_textarea_set_text(f, "");
        shell::backend().usbConfigStop();usb_phase_=usbconfig::Phase::Idle;
    }
    std::vector<std::pair<unsigned,std::string>> resumeFields;
    size_t cacheSize()const override{
        size_t n=resumeFields.capacity()*sizeof(resumeFields[0]);
        for(const auto& item:resumeFields)n+=tasks::bytes(item.second);
        return n;
    }
    void endTask()override{decltype(resumeFields){}.swap(resumeFields);}
    void onStop()override{
        leaveBackup();
        archive.close();
        resumeFields.clear();
        if(isOpen()&&top().kind!=kPasscode&&top().kind!=kUsbAccess&&top().kind!=kBackupCode&&top().kind!=kAtTerminal){
            unsigned i=0;
            for(auto* f:fields_){
                if(f&&lv_obj_is_valid(f)&&lv_obj_check_type(f,&lv_textarea_class)&&!lv_textarea_get_password_mode(f))
                    resumeFields.emplace_back(i,lv_textarea_get_text(f));
                ++i;
            }
        }
        shell::backend().usbConfigStop();usb_phase_=usbconfig::Phase::Idle;PagedApp::onStop();
    }
    bool onBack()override{
        leaveBackup();
        if(isOpen()&&top().kind==kUsb){shell::backend().usbConfigStop();usb_phase_=usbconfig::Phase::Idle;}
        return PagedApp::onBack();
    }
    void tick(uint32_t now)override{
        if(isOpen()&&top().kind==kCallFiles)archive.tick();
        if (isOpen() && top().kind == kBackup &&
            (backup_status_ != shell::backend().backupResult() || modem_restore_ != shell::model().status.modem_restore))
            invalidate();
        // USB and radio changes can invalidate estimates between gauge
        // samples without a Status event. Never poll the gauge from here.
        if (isOpen() && top().kind == kEnergy && displayedEstimates(kEnergy) != lastEstimates_)
            invalidate();
        if (isOpen() && top().kind == kEnergyProfile) {
            for (unsigned i = 0; i < lastEstimates_.size(); ++i) {
                if (lastEstimates_[i] && !power::standbyMeter.freshRate(i, now)) {
                    invalidate();
                    break;
                }
            }
        }
        if (isOpen() && top().kind==kBaseband) {
            const auto state=shell::backend().basebandState();
            if (state!=baseband_state_) { baseband_state_=state; invalidate(); }
        }
        if (isOpen() && top().kind == kUsb) {
            const auto phase = shell::backend().usbConfigTick();
            const auto mode = shell::model().status.usb_mode;
            if (phase != usb_phase_ || mode != usb_mode_) {
                usb_phase_ = phase;
                usb_mode_ = mode;
                invalidate();
            }
        }
        PagedApp::tick(now);
    }
    void onChange(const Change& c) override {
        if (!isOpen()) return;
        const int k = top().kind;
        if (fields_[0] || k == kWifiAdd || k == kFind) return;

        const bool live = k==kTime || k==kNtp || k==kInterfaces || k==kLora || k==kLte ||
            k==kSim || k==kInternetPriority || k==kAbout || k==kBluetooth ||
            (k>=kTechnology && k<=kBaseband) || k==kAtReply || k==kMobileData ||
            k==kEnergyDetails || k==kBatteryLife || k==kEnergyLog ||
            k==kReticulum || k==kWifi || k==kPropagation || k==kModemDiagnostics ||
            (k==kUsb && usb_phase_==usbconfig::Phase::Idle);
        if (c.what == Change::Settings ||
            ((k==kLte || k==kRadioInfo || k==kTechnology || k==kInterfaces) && c.what==Change::CellSignal) ||
            (c.what == Change::Status &&
            (k == kEnergy || k == kEnergyProfile) && displayedEstimates(k) != lastEstimates_) || (k == kWifi && c.what == Change::WifiSignal) ||
            (c.what == Change::Rrc && k == kNotificationRooms) ||
            (c.what == Change::Motion && k == kFallAlerts && displayed_result_ != shell::model().motion.result) ||
            (live && (c.what == Change::Status || (c.what == Change::Mesh && (k==kReticulum || k==kInterfaces || k==kLora || k==kPropagation)))))
            invalidate();
    }

protected:
    void leaving(const Page& page) override {
        if (page.kind == kCallFiles) archive.close();
        if (page.kind == kBackupCode || page.kind == kAtTerminal)
            for (auto* f : fields_) if (f) lv_textarea_set_text(f, "");
    }

    void build(lv_obj_t* root, const Page& p) override {
        for(auto& f:fields_)f=nullptr;
        on_save_ = {};
        composer_.reset();
        lv_obj_t* pg = w::page(root);
        notes_.clear();
        buildPage(pg, p);
        for(auto& entry:resumeFields){
            auto* f=fields_[entry.first];
            if(f&&lv_obj_is_valid(f)&&lv_obj_check_type(f,&lv_textarea_class)&&!lv_textarea_get_password_mode(f))
                lv_textarea_set_text(f,entry.second.c_str());
        }
        resumeFields.clear();
        // Keep service warnings next to the controls that can change the hardware.
        if ((p.kind < kTechnology || p.kind > kBaseband) && p.kind != kModemDiagnostics && p.kind != kLora && p.kind != kAdvanced)
            fitWithoutScrolling(pg);
    }

    void fitWithoutScrolling(lv_obj_t* pg) {
        if (!body_ || notes_.empty()) return;
        lv_obj_update_layout(body_);
        if (lv_obj_get_scroll_bottom(body_) <= 0) return;
        lv_obj_t* header = lv_obj_get_child(pg, 0);
        std::string text;
        for (lv_obj_t* n : notes_) {
            if (!text.empty()) text += "\n\n";
            text += lv_label_get_text(n);
        }
        if (!w::headerHelp(header, text)) return;
        for (lv_obj_t* n : notes_) lv_obj_add_flag(n, LV_OBJ_FLAG_HIDDEN);
    }

    void buildPage(lv_obj_t* pg, const Page& p) {
        switch (p.kind) {
            case kRoot: buildRoot(pg); break;
            case kPhoneSettings:
                beginPage(pg, TR("Phone"));
                link(body_,TR("Voice & IMS"),"VoLTE",kImsInfo);
                link(body_,TR("Call recording"),"",kCallSettings);
                link(body_,TR("Recordings"),"PIN",kCallFiles);
                break;
            case kCallSettings:case kCallRules:case kCallNotice:recordOptions(pg,p);break;
            case kCallFiles:archive.show(pg,[this]{invalidate();});break;
            case kEnergy: buildEnergy(pg); break;
            case kEnergyProfile: buildEnergyProfile(pg); break;
            case kMotion: buildMotion(pg); break;
            case kSounds: buildSounds(pg); break;
            case kPowerSaving: buildPowerSaving(pg); break;
            case kBatteryLife: buildBatteryLife(pg); break;
            case kEnergyLog: buildEnergyLog(pg); break;
            case kEnergyAdvanced: buildEnergyAdvanced(pg); break;
            case kEnergyDetails: buildEnergyDetails(pg,p.arg); break;
            case kMobileData: buildMobileData(pg); break;
            case kFallAlerts: buildFallAlerts(pg); break;
            case kArchives:{
                beginPage(pg,TR("Logs"));
                unsigned id=0;
                for(auto name:{"SSH","BitchX","BT Chat","ESP-NOW"}){
                    w::row(body_,name,"",LV_SYMBOL_RIGHT,[this,id]{push(kArchiveText,id);});++id;
                }
                break;
            }
            case kArchiveText:{
                beginPage(pg,p.arg%5==4 ? TR("Energy log") : TR("Logs"));
                bool drafts=false;
                if(p.arg>=1 && p.arg<=3 && shell::ownerUnlocked()){
                    for(const auto& entry:shell::model().session_drafts){
                        const auto& key=entry.first;
                        if(key.size()<3 || key[0]!=char('0'+p.arg)) continue;
                        drafts=true;
                        w::section(body_,TR("Not sent"));
                        w::label(body_,jacce::text::sanitizeUntrusted(key.substr(2),320),theme::kFontSmall);
                        w::label(body_,jacce::text::sanitizeUntrusted(entry.second),theme::kFontSmall);
                        w::button(w::buttonRow(body_),TR("Discard"),[this,key]{
                            shell::model().session_drafts.erase(key);invalidate();
                        });
                    }
                }
                auto text=shell::backend().logPage(p.arg%5,p.arg/5);
                if(!text.empty()){
                    w::row(body_,TR("Older messages"),"",LV_SYMBOL_UP,[this,arg=p.arg]{replace(kArchiveText,arg+5);});
                    w::label(body_,jacce::text::sanitizeUntrusted(text,4096),theme::kFontSmall);
                }else if(!drafts) w::label(body_,TR("No messages here yet."));
                if(p.arg>=5)w::row(body_,TR("Newer messages"),"",LV_SYMBOL_DOWN,[this,arg=p.arg]{replace(kArchiveText,arg-5);});
                break;
            }
            case kDevice: buildDevice(pg); break;
            case kGeneral: buildGeneral(pg); break;
            case kBluetooth: buildBluetooth(pg); break;
            case kLanguage: buildLanguage(pg); break;
            case kTime: buildTime(pg); break;
            case kNtp: buildNtp(pg); break;
            case kNtpHost: buildNtpHost(pg); break;
            case kWifiIp: buildWifiIp(pg,p.arg); break;
            case kWifiStatic: buildWifiStatic(pg,p.arg); break;
            case kEmergency: buildEmergency(pg); break;
            case kEmergencyNumber: buildEmergencyNumber(pg); break;
            case kEmergencyLxmf: buildEmergencyLxmf(pg); break;
            case kKeyHelp: buildKeyHelp(pg); break;
            case kSetTime: buildSetTime(pg); break;
            case kTimezone: buildTimezone(pg); break;
            case kNotifications: buildNotifications(pg); break;
            case kPreviews: buildPreviews(pg); break;
            case kNotificationCalls: case kNotificationEvents: case kNotificationDevice:
                buildNotificationList(pg,p.kind);break;
            case kNotificationRooms: buildNotificationRooms(pg);break;
            case kNotificationProfile: buildNotificationProfile(pg);break;
            case kComposeTone: buildComposer(pg,false);break;
            case kComposeBuzz: buildComposer(pg,true);break;
            case kInternetPriority: buildInternetPriority(pg); break;
            case kInterfaces: buildInterfaces(pg); break;
            case kLora: buildLora(pg); break;
            case kLte: buildLte(pg); break;
            case kTraffic: buildTraffic(pg); break;
            case kSim: buildSim(pg); break;
            case kTechnology: buildTechnology(pg); break;
            case kOperators: buildOperators(pg); break;
            case kAtTerminal: buildAtTerminal(pg,p.arg); break;
            case kAtPresets: buildAtPresets(pg,p.arg); break;
            case kAtReply: buildAtReply(pg); break;
            case kModem: case kRegistration: case kModemDiagnostics: case kApn: case kImsInfo: case kRadioInfo:
            case kSmsInfo: case kEvents: case kBaseband: buildModemPage(pg,p.kind); break;
            case kManualApn: buildManualApn(pg); break;
            case kSimPin: buildSimEntry(pg,p.arg==2,false); break;
            case kSimUssd: buildSimEntry(pg,false,true); break;
            case kHub: buildHub(pg); break;
            case kWifi: buildWifi(pg); break;
            case kWifiAdd: buildWifiAdd(pg, p.arg); break;
            case kReticulum: buildReticulum(pg); break;
            case kName: buildName(pg,p.arg); break;
            case kUsb: buildUsb(pg);break;
            case kUsbTimeout: buildUsbTimeout(pg); break;
            case kUsbAccess: buildUsbAccess(pg, UsbAuth(p.arg)); break;
            case kAdvanced: buildAdvanced(pg); break;
            case kGravity: buildGravity(pg); break;
            case kIfac: buildIfac(pg, p.arg); break;
            case kKeys: buildKeys(pg); break;
            case kVoiceNotes: buildVoiceNotes(pg); break;
            case kSecurity: buildSecurity(pg); break;
            case kPasscode: buildPasscode(pg); break;
            case kBackup: buildBackup(pg); break;
            case kBackupCode: buildBackupCode(pg, p.arg != 0); break;
            case kDisplay: buildDisplay(pg); break;
            case kFonts: case kFontSizes: buildFontPicker(pg, p.kind == kFontSizes); break;
            case kFind: buildFind(pg); break;
            case kWallpapers: buildWallpapers(pg); break;
            case kAbout: buildAbout(pg); break;
            case kPropagation: buildPropagation(pg); break;
        }
    }

    bool onKey(uint32_t k) override {
        if (composer_ && composerKey(k)) return true;
        if (!fields_[0] || k != LV_KEY_ENTER) return false;
        for(size_t i=0;i+1<5;++i)if(fields_[i+1] && w::focused()==fields_[i]){
            lv_group_focus_obj(fields_[i+1]);lv_obj_scroll_to_view(fields_[i+1],LV_ANIM_OFF);return true;
        }
        save_();
        return true;
    }

private:
    // Share construction of labels, navigation rows and form callbacks.
    [[gnu::noinline]] void beginPage(lv_obj_t* pg, const char* title) {
        w::header(pg, title);
        body_ = w::scrollBody(pg);
    }
    [[gnu::noinline]] void beginEdit(lv_obj_t* pg, const char* title) {
        w::header(pg, title, TR("Save"), [this] { save_(); });
        body_ = w::scrollBody(pg);
    }
    void beginEdit(lv_obj_t* pg, const std::string& title) {
        w::header(pg, title, TR("Save"), [this] { save_(); });
        body_ = w::scrollBody(pg);
    }
    [[gnu::noinline]] void sectionTitle(const char* title) {
        w::section(body_, title);
    }
    [[gnu::noinline]] void info(lv_obj_t* body, const char* label, const char* value) {
        w::valueRow(body, label, value, {});
    }
    [[gnu::noinline]] void info(lv_obj_t* body, const char* label, const std::string& value) {
        w::valueRow(body, label, value, {});
    }
    [[gnu::noinline]] void note(lv_obj_t* body, const char* t) {
        notes_.push_back(w::label(body, t, theme::kFontSmall));
    }
    [[gnu::noinline]] void link(lv_obj_t* body, const char* title, const char* sub, int page, uint32_t arg = 0) {
        linkText(body, title, sub, page, arg);
    }
    [[gnu::noinline]] void link(lv_obj_t* body, const char* title, const std::string& sub, int page, uint32_t arg = 0) {
        linkText(body, title, sub, page, arg);
    }
    [[gnu::noinline]] void linkText(lv_obj_t* body, std::string_view title, std::string_view sub, int page, uint32_t arg) {
        auto* r = w::row(body, title, sub, LV_SYMBOL_RIGHT, [this, page, arg] { push(page, arg); });
        if (!sub.empty()) {
            auto* detail = lv_obj_get_child(r, -1);
            lv_label_set_long_mode(detail, LV_LABEL_LONG_WRAP);
            lv_obj_set_height(detail, LV_SIZE_CONTENT);
        }
    }
    [[gnu::noinline]] void option(lv_obj_t* body, const char* title, const std::string& value, w::Fn fn) {
        w::valueRow(body, title, value, std::move(fn));
    }
    [[gnu::noinline]] void option(lv_obj_t* body, const char* title, const char* value, w::Fn fn) {
        w::valueRow(body, title, value, std::move(fn));
    }
    void option(lv_obj_t* body, const std::string& label, const std::string& value, w::Fn fn) {
        w::valueRow(body, label, value, std::move(fn));
    }
    void info(lv_obj_t* body, const std::string& label, const std::string& value) {
        w::valueRow(body, label, value, {});
    }
    void note(lv_obj_t* body, const std::string& t) { notes_.push_back(w::label(body, t, theme::kFontSmall)); }
    void link(lv_obj_t* body, const std::string& title, const std::string& sub, int page, uint32_t arg = 0) {
        linkText(body, title, sub, page, arg);
    }
    lv_obj_t* field(const char* hint, const std::string& value, uint32_t max_len, bool password = false) {
        lv_obj_t* f = w::textarea(body_, hint, true);
        lv_textarea_set_max_length(f, max_len);
        if (password) {
            lv_textarea_set_password_mode(f, true);
            lv_textarea_set_password_show_time(f, 0);
        }
        lv_textarea_set_text(f, value.c_str());
        return f;
    }
    std::vector<lv_obj_t*> notes_;
    std::string search_, displayed_result_;
    std::string fieldText(int i) const { return fields_[i] ? lv_textarea_get_text(fields_[i]) : ""; }
    void save_() {
        if (isOpen() && top().kind == kBackupCode) {
            reviewBackup(top().arg != 0);
            return; // Never run the settings-save path during a restore.
        }
        if (!on_save_) return;
        if (on_save_()) {
            for(auto& f:fields_)f=nullptr;
            if (top().kind != kSimPin && top().kind != kSimUssd) changed();
            onBack();
        }
    }

    void buildRoot(lv_obj_t* pg) {
        w::header(pg,TR("Settings"),TR("Find"),[this]{search_.clear();push(kFind);});
        body_ = w::page(pg);
        lv_obj_set_flex_grow(body_,1);
        static constexpr struct { SettingLabel title, summary; PageKind target; } sections[] = {
            {"Device", "Screen, PIN, backup", kDevice},
            {"Connections", "Phone, Wi-Fi, USB", kInterfaces},
            {"Notifications", "Sounds, alerts, SOS", kNotifications},
            {"Energy", "Battery and usage", kEnergy}
        };
        // Each row owns an equal share of the space below the header.
        for (const auto& entry : sections) {
            auto* row = w::row(body_,entry.title.text(),entry.summary.text(),LV_SYMBOL_RIGHT,
                [this,page=entry.target]{push(page);});
            lv_obj_set_height(row,0);
            lv_obj_set_flex_grow(row,1);
        }
    }

    // Only simple choices with one synchronous settings write use this path.
    // The menu is static. Each deferred click stores its own setter and value.
    [[gnu::noinline]] void preset(const char* label, w::RowText value, const PresetMenu& menu) {
        w::valueRow(body_, label, value, [&menu] {
            w::Choice choices[PresetMenu::capacity];
            size_t n = 0;
            for (const auto& item : menu.items) {
                const auto* name = item.label.text();
                if (!name) break;
                choices[n++] = {name, [apply = menu.apply, v = item.value] {
                    apply(v);
                    changed();
                }};
            }
            w::choose(menu.title.text(), choices, n);
        });
    }

    void toggleOption(const char* label, bool Settings::*field) {
        option(body_, label, onOff(cfg().*field), [field] {
            cfg().*field = !(cfg().*field);
            changed();
        });
    }

    // A status notification also covers network events. Rebuilding the
    // whole page is needed only when a displayed duration changes.
    using Estimates = std::array<uint32_t, 3>;
    Estimates lastEstimates_{};
    static uint32_t visibleMinutes(uint32_t minutes) {
        return minutes < 60 ? uint32_t(minutes != 0) : minutes - minutes % 60;
    }
    static Estimates displayedEstimates(int page) {
        const auto& st = shell::model().status;
        if (page == kEnergy)
            return {visibleMinutes(st.battery_minutes == UINT16_MAX ? 0 : st.battery_minutes),
                    visibleMinutes(st.locked_minutes), 0};
        Estimates values{};
        if (st.gauge_mv > 0 && st.battery_ma < 0 && !st.charging) {
            const auto now = shell::uptimeMs();
            for (unsigned i = 0; i < values.size(); ++i)
                values[i] = visibleMinutes(power::standbyMeter.profileMinutes(i, now, st.remaining_mah));
        }
        return values;
    }

    static std::string duration(uint32_t minutes) {
        if (!minutes) return "--";
        if (minutes < 60) return TR("< 1 h");
        return "~" + std::to_string(minutes / 60) + " h";
    }

    void buildEnergy(lv_obj_t* pg) {
        beginPage(pg, TR("Energy"));
        const auto& st = shell::model().status;
        const auto pct = st.battery_pct < 0 ? std::string("--") : std::to_string(st.battery_pct) + "%";
        info(body_, TR("Battery"), pct + (st.charging ? TR(" charging") : ""));
        lastEstimates_ = displayedEstimates(kEnergy);
        info(body_, TR("At current load"), duration(lastEstimates_[0]));
        info(body_, TR("If locked"), duration(lastEstimates_[1]));
        link(body_, TR("Power profile"), profileName(cfg().energy_profile), kEnergyProfile);
        link(body_, TR("Battery life"), "", kBatteryLife);
        link(body_, TR("Power saving"), "", kPowerSaving);
        link(body_, TR("Energy log"), onOff(cfg().power_log), kEnergyLog);
        link(body_, TR("Diagnostics"), "", kEnergyAdvanced);
        note(body_, TR("Estimates on battery. Lock for 10 min with the same radios for a standby estimate."));
        note(body_, TR("Profiles keep your chosen radios on. Change radios and lights in Quick controls."));
    }

    void buildEnergyProfile(lv_obj_t* pg) {
        beginPage(pg, TR("Power profile"));
        lastEstimates_ = displayedEstimates(kEnergyProfile);
        auto profile = [this](EnergyProfile value) {
            const auto limit = power::EnergyPolicy{value, true}.lteCheckMs(cfg().lte_watchdog);
            const auto check = limit == 300000 ? TR("5 min") : limit == 90000 ? TR("90 s") :
                               limit == 60000 ? TR("1 min") : limit == 30000 ? TR("30 s") : TR("3 s");
            std::string text = TR("LTE check limit");
            text += "  ";
            text += check;
            text += "\n";
            text += TR("Front light");
            text += "  ";
            text += std::to_string(power::idleLightMs(value) / 1000);
            text += " s";
            const auto minutes = lastEstimates_[unsigned(value)];
            if (minutes) {
                text += "\n";
                text += TR("If locked");
                text += "  ";
                text += duration(minutes);
            }
            auto* row = w::row(body_, profileName(value), text,
                               cfg().energy_profile == value ? LV_SYMBOL_OK : "", [value] {
                if (cfg().energy_profile == value) return;
                cfg().energy_profile = value;
                changed();
            });
            auto* caption = lv_obj_get_child(row, 1);
            lv_label_set_long_mode(caption, LV_LABEL_LONG_WRAP);
            lv_obj_set_height(caption, LV_SIZE_CONTENT);
        };
        profile(EnergyProfile::Performance);
        profile(EnergyProfile::Balanced);
        profile(EnergyProfile::Maximum);
        note(body_, TR("Profiles keep your chosen radios on. Change radios and lights in Quick controls."));
    }

    void buildMotion(lv_obj_t* pg) {
        beginPage(pg, TR("Motion"));
        toggleOption(TR("Steps"), &Settings::step_counter);
        toggleOption(TR("Motion wake"), &Settings::motion_wake);
        info(body_, TR("Motion sensor"), onOff(cfg().step_counter || cfg().motion_wake || cfg().fall_detection));
        if (cfg().fall_detection) note(body_,TR("Fall detection also uses this sensor. See Notifications > Emergency & SOS."));
    }

    void vibrationOption() {
        option(body_, TR("Vibration"), onOff(cfg().vibration_on), [] {
            if (cfg().vibration_on) {
                w::confirm(TR("Turn off vibration?"),
                           TR("Keys, calls, notifications and alarms will no longer vibrate."),
                           TR("Turn off"), [] { cfg().vibration_on = false; changed(); }, TR("Cancel"));
            } else {
                cfg().vibration_on = true;
                changed();
            }
        });
    }

    void keyFeedbackOptions() {
        toggleOption(TR("Key feedback"), &Settings::touch_feedback);
        toggleOption(TR("Key sound"), &Settings::key_sound);
        if (!cfg().vibration_on)
            note(body_, TR("Vibration is off. Your feedback and alert patterns are saved."));
    }

    void buildSounds(lv_obj_t* pg) {
        beginPage(pg, TR("Sounds & haptics"));
        option(body_, TR("Sound"), onOff(!cfg().mute_audio), [] {
            cfg().mute_audio = !cfg().mute_audio;
            changed();
        });
        vibrationOption();
        keyFeedbackOptions();
    }

    void buildPowerSaving(lv_obj_t* pg) {
        beginPage(pg, TR("Power saving"));
        static constexpr PresetMenu check{
            "Modem check interval", [](unsigned v){cfg().lte_watchdog = v;},
            {{"3 s",0},{"90 s",1},{"5 min",2}}};
        preset(TR("Modem check interval"),check.items[cfg().lte_watchdog<=2?cfg().lte_watchdog:0].label.text(),check);
        note(body_,TR("If RI fails, longer checks may miss short calls."));
        sectionTitle(TR("Effective settings"));
        const auto profile=cfg().energy_profile;
        info(body_,TR("Power profile"),profileName(profile));
        info(body_,TR("LTE check limit"),std::to_string(power::EnergyPolicy{profile,true}.lteCheckMs(cfg().lte_watchdog)/1000)+" s");
        info(body_,TR("Light timeout"),std::to_string(power::idleLightMs(profile)/1000)+" s");
    }

    void buildEnergyLog(lv_obj_t* pg) {
        beginPage(pg,TR("Energy log"));
        const auto& st=shell::model().status;
        toggleOption(TR("Power log"), &Settings::power_log);
        info(body_, "microSD", st.storage_ok ? TR("Ready") : TR("no SD card"));
        link(body_,TR("View energy log"),"",kArchiveText,4);
        note(body_, TR("The power log writes battery and sleep data to microSD. Turn it off after testing to reduce writes."));
    }

    void buildBatteryLife(lv_obj_t* pg) {
        beginPage(pg,TR("Battery life"));
        const auto& st=shell::model().status;
        if (st.gauge_mv > 0) {
            info(body_, TR("Current now"), std::to_string(st.battery_ma) + TR(" mA"));
            info(body_, TR("Average current"), std::to_string(st.battery_avg_ma) + TR(" mA"));
            info(body_, TR("Charge left"), std::to_string(st.remaining_mah) + TR(" mAh"));
            info(body_, TR("Voltage"), std::to_string(st.gauge_mv) + " mV");
            note(body_, TR("Negative current means the battery is discharging."));
        } else {
            info(body_, TR("Battery (BQ27220)"), st.gauge_mv == 0 ? TR("Check battery connection") : TR("Unavailable"));
        }
        sectionTitle(TR("Last standby"));
        const auto& report = power::standbyMeter.last;
        if (report.seconds) {
            info(body_, TR("Screen lock"), std::to_string(report.seconds / 60) +
                 (report.modemOn ? TR(" min  LTE ON") : TR(" min  LTE OFF")));
            if (report.profile < 3)
                info(body_, TR("Power profile"), profileName(EnergyProfile(report.profile)));
            char measured[24];
            const unsigned draw = unsigned(-report.meanTenthsMa);
            std::snprintf(measured, sizeof measured, "%s%u.%u", draw ? "-" : "", draw / 10, draw % 10);
            info(body_, TR("Average current"), std::string(measured) + TR(" mA"));
            if (report.modemOn) info(body_, "LTE / AT (RAM)", power::pathName(report.path));
            info(body_, TR("Q (start - end)"), std::to_string(report.usedMah) + TR(" mAh"));
            const unsigned asleep = report.sleepPermille;
            std::snprintf(measured, sizeof measured, "%u.%u%%", asleep / 10, asleep % 10);
            info(body_, TR("CPU light sleep"), measured);
        } else info(body_,TR("Duration"),"--");
    }

    static constexpr SettingLabel diagnosticGroups[]={
        "Battery controller","CPU & memory","Cellular","LoRa","Power management locks","Wake sources","Timers & activity"
    };
    void buildEnergyAdvanced(lv_obj_t* pg) {
        beginPage(pg,TR("Diagnostics"));
        for(unsigned i=0;i<std::size(diagnosticGroups);++i)
            link(body_,diagnosticGroups[i].text(),"",kEnergyDetails,i);
    }
    void buildEnergyDetails(lv_obj_t* pg, unsigned group) {
        if (group>=std::size(diagnosticGroups)) return;
        beginPage(pg,diagnosticGroups[group].text());
        if (group==3) {
        const auto sx = power::loraRest.load();
        if (sx != power::LoRaRest::Active)
            info(body_, "SX1262 BUSY", sx == power::LoRaRest::High ? "HIGH" :
                 sx == power::LoRaRest::Low ? "LOW" : "--");
            else info(body_,"SX1262 BUSY",TR("Active"));
            return;
        }
        if (group==2 && power::standbyMeter.modem)
            info(body_,"LTE / AT",power::pathName(power::standbyMeter.path));
        const auto& w=power::wakeWindow;
        if(!w.seconds || !w.peakMs) {
            info(body_,TR("Status"),TR("Unavailable"));
            return;
        }
        char value[64];
        if(group==0) {
            if(!w.bqSamples) info(body_,"BQ SLEEP","--");
            if (w.bqSamples) {
                std::snprintf(value, sizeof value, "%lu / %lu", (unsigned long)w.bqSleep,
                              (unsigned long)w.bqSamples);
                info(body_, "BQ SLEEP", value);
            }
        } else if(group==1) {
            std::snprintf(value, sizeof value, "%lus / %lums", (unsigned long)w.seconds, (unsigned long)w.peakMs);
            info(body_, "RAM / MAX", value);
            std::snprintf(value, sizeof value, "%lums / %ldmA", (unsigned long)w.peakAwake, (long)w.peakMa);
            info(body_, "MAX CPU / BQ", value);
            std::snprintf(value, sizeof value, "%lums / %lums", (unsigned long)w.awakeMs,
                          (unsigned long)w.peakAwake);
            info(body_, "CPU ms", value);
            if (w.context.profile < 3)
                info(body_, "RAM", profileName(EnergyProfile(w.context.profile)));
        } else if(group==2) {
            info(body_, "RAM LTE", w.context.modem ? power::pathName(w.context.path) : TR("Off"));
            if (w.context.modem) {
                std::snprintf(value, sizeof value, "%lu / %lu", (unsigned long)w.last.dtr.high,
                              (unsigned long)w.worst.dtr.high);
                info(body_, "DTR + RI ms", value);
                std::snprintf(value, sizeof value, "%lu / %lu", (unsigned long)w.last.dtr.after20,
                              (unsigned long)w.worst.dtr.after20);
                info(body_, "DTR >20s ms", value);
            }
        } else if(group==4) {
            for (unsigned i = power::holdCount + 1; i-- > 0;) {
                const auto ms = w.last.holds.ms[i];
                if (!ms && i != power::holdCount) continue;
                char label[32];
                std::snprintf(label, sizeof label, "PM %s ms", i == power::holdCount ? "TOTAL" : power::holdNames[i]);
                std::snprintf(value, sizeof value, "%lu / %lu", (unsigned long)ms,
                              (unsigned long)w.worst.holds.ms[i]);
                info(body_, label, value);
            }
        } else {
            static constexpr const char* labels[] = {
                "RTC timer", "RTC GPIO", "RTC +", "RTC ?", "RTC skip", "RTC mix",
                "GPIO21 IMU", "GPIO15 KB", "GPIO12 TP", "GPIO7 RI", "GPIO5 LoRa", "GPIO0", "GPIO ?",
                "T UI", "T Mesh", "T KB", "T LTE", "KB poll", "IMU FIFO",
                "EPD", "EPD ms", "UI 5ms", "UI idle", "Mesh",
                "RTC UI", "RTC Mesh", "RTC KB", "RTC LTE", "RTC RTOS ?", "RTC RTOS +", "RTC sub-ms",
                "RTC UI x1", "RTC Mesh x1", "RTC KB x1", "RTC LTE x1"
            };
            static_assert(sizeof labels / sizeof *labels == power::Count);
            for (unsigned i = 0; i < power::Count; ++i) {
                if ((i<13) != (group==5)) continue;
                if (!w.last.v[i]) continue;
                std::snprintf(value, sizeof value, "%lu / %lu", (unsigned long)w.last.v[i], (unsigned long)w.worst.v[i]);
                info(body_, labels[i], value);
            }
        }
    }

    void buildDevice(lv_obj_t* pg) {
        beginPage(pg,TR("Device"));
        link(body_,TR("General"),i18n::name(cfg().language),kGeneral);
        sectionTitle(TR("Appearance"));
        link(body_,TR("Display & text"),theme::fontSizeName(cfg().font_size),kDisplay);
        sectionTitle(TR("Hardware"));
        link(body_,TR("Keyboard & buttons"),"",kKeys);
        link(body_,TR("Motion"),"",kMotion);
        link(body_,TR("Microphone & voice notes"),"",kVoiceNotes);
        sectionTitle(TR("Security & data"));
        link(body_,TR("Security & privacy"),autoLockText(cfg().auto_lock_s),kSecurity);
        link(body_,TR("Backup & restore"),"microSD",kBackup);
        sectionTitle(TR("System"));
        option(body_,TR("Restart & power off"),LV_SYMBOL_RIGHT,[]{shell::powerMenu();});
    }

    void buildGeneral(lv_obj_t* pg) {
        beginPage(pg,TR("General"));
        link(body_,TR("About"),shell::version(),kAbout);
        link(body_,TR("Language"),i18n::name(cfg().language),kLanguage);
        link(body_,TR("Date & time"),"",kTime);
        link(body_,TR("Logs"),"",kArchives);
    }

    void buildBluetooth(lv_obj_t* pg) {
        beginPage(pg, TR("Bluetooth"));
        toggleOption(TR("Bluetooth"), &Settings::bluetooth_on);
        const auto phase = shell::backend().btPhase();
        const char* state = cfg().radio_silence ? TR("silenced") : !cfg().bluetooth_on ? TR("Off") :
            phase == bt::Phase::Connected ? TR("Connected") :
            phase == bt::Phase::Error ? TR("Bluetooth unavailable") :
            phase == bt::Phase::Starting ? TR("Starting") :
            phase == bt::Phase::Discovering ? TR("Scanning...") :
            phase == bt::Phase::Off ? TR("Ready") : TR("Connecting securely…");
        info(body_, TR("Status"), state);
        w::button(w::buttonRow(body_),TR("BT Chat"),[]{shell::openApp("btchat");});
        note(body_,TR("BLE only. This chip cannot connect to Bluetooth headphones or microphones."));
    }

    struct Route { SettingLabel title, terms; uint8_t page; };
    static constexpr Route routes[] = {
        {"Device", "General", kDevice},
        {"General", "Language", kGeneral},
        {"Date & time", "Network time", kTime},
        {"Logs", "SSH BT Chat ESP-NOW", kArchives},
        {"Front light", "Display & text", kDisplay},
        {"Keyboard light", "Keyboard & buttons", kKeys},
        {"Microphone & voice notes", "Microphone", kVoiceNotes},
        {"Restart & power off", "Device", kDevice},
        {"Battery life", "Average current", kBatteryLife},
        {"Energy diagnostics", "Wake sources", kEnergyAdvanced},
        {"Connections", "Radio silence", kInterfaces},
        {"Internet priority", "Wi-Fi, then cellular", kInternetPriority},
        {"Phone", "Voice & IMS", kPhoneSettings},
        {"Call recording", "Audio quality", kCallSettings},
        {"Recordings", "Call recording", kCallFiles},
        {"Modem", "Supported features", kModem},
        {"Network & signal", "Cellular", kRadioInfo},
        {"Registration", "Cellular", kRegistration},
        {"Calls", "Notifications", kNotificationCalls},
        {"Emergency contact", "LXMF recipient", kEmergency},
        {"Language", "language locale translation english italian spanish", kLanguage},
        {"Energy", "battery energy saving power sleep profile standby", kEnergy},
        {"Power profile", "performance balanced maximum savings", kEnergyProfile},
        {"Motion", "steps pedometer movement wake falls", kMotion},
        {"Sounds & haptics", "vibration keys sound feedback microphone", kSounds},
        {"Power saving", "Modem check interval", kPowerSaving},
        {"Energy log", "battery current energy log storage sd", kEnergyLog},
        {"Fall detection", "falls detection movement sos emergency", kFallAlerts},
        {"Font family", "font typography text typeface open sans atkinson dejavu proggy progcleanco carattere font", kFonts},
        {"Text size", "font size large small compact standard bigger smaller text readability dimensione grande piccolo caratteri", kFontSizes},
        {"Wallpaper", "picture image lock screen sd art cyberdeck antenna sfondo immagine", kWallpapers},
        {"Display & text", "brightness frontlight front light keyboard backlight ghosting refresh luce luminosita schermo", kDisplay},
        {"Set date & time", "clock time date hour manual calendar data ora orario", kSetTime},
        {"Time zone", "timezone zone utc daylight saving clock", kTimezone},
        {"Show shortcuts", "keyboard shortcut icons", kKeys},
        {"Bluetooth", "bluetooth ble pairing devices", kBluetooth},
        {"Keyboard & buttons", "keyboard buttons controls shortcut key touch remap side haptic vibration", kKeys},
        {"Network time", "ntp sntp automatic clock pool server time network", kNtp},
        {"GNSS", "GPS", kInterfaces},
        {"Emergency & SOS", "sos contact emergency 112 power off", kEmergency},
        {"LoRa", "Radio", kLora},
        {"Radio profile", "radio antenna power transmit rx tx transmission frequency potenza antenna frequenza", kLora},
        {"Wi-Fi", "wifi wireless internet ssid password network", kWifi},
        {"Cellular", "lte 4g calls sms sim modem mobile data apn", kLte},
        {"Data usage", "LTE", kTraffic},
        {"Wi-Fi IP", "WiFi DHCP DNS IPv4", kWifi},
        {"Cellular services", "voice calls sms data only", kLte},
        {"Network technology", "LTE GSM GPRS EDGE 4G 2G", kTechnology},
        {"Network selection", "Scan networks", kOperators},
        {"AT console", "Command list", kAtTerminal},
        {"Mobile data", "Timed sync", kMobileData},
        {"Access point", "Internet APN", kApn},
        {"Voice & IMS", "VoLTE available", kImsInfo},
        {"Firmware", "Baseband", kBaseband},
        {"Recent events", "Last modem event", kEvents},
        {"SMS", "SMS transport", kSmsInfo},
        {"USB tethering", "Cellular", kUsb},
        {"Reticulum", "Announce every", kReticulum},
        {"SIM", "PIN PUK USSD", kSim},
        {"Cellular diagnostics", "LTE IMS VoLTE SMSC CREG CEREG APN PDP", kModemDiagnostics},
        {"IP transport", "tcp hub ip transport uplink wifi lte priority reticulum", kHub},
        {"Device name", "reticulum identity alias name", kName},
        {"USB", "File access", kUsb},
        {"Propagation node", "reticulum messages sync propagation relay", kPropagation},
        {"Security", "ifac encryption ratchet stamps advanced reticulum", kAdvanced},
        {"Routing", "gravity reticulum routes interfaces lora tcp wifi lte", kGravity},
        {"Security & privacy", "pin lock security timeout inactivity auto-lock flash encryption blocco sicurezza", kSecurity},
        {"Change passcode", "pin passcode password unlock change security", kPasscode},
        {"Backup & restore", "backup restore settings messages encrypted sd", kBackup},
        {"Radio silence", "Airplane mode", kInterfaces},
        {"Notifications", "alert vibration sound message preview notification home", kNotifications},
        {"Messages", "Notifications", kNotificationEvents},
        {"System alerts", "Notifications", kNotificationDevice},
        {"RRC channels", "Notifications", kNotificationRooms},
        {"Banners & previews", "Notifications", kPreviews},
        {"About", "version firmware storage battery device about", kAbout},
    };

    void buildLanguage(lv_obj_t* pg) {
        beginPage(pg, TR("Language"));
        for(uint8_t n=0;n<3;++n) {
            const auto l=i18n::valid(n);
            w::row(body_,i18n::name(l),"",cfg().language==l?LV_SYMBOL_OK:"",[l]{
                cfg().language=l;changed();
            });
        }
        note(body_,TR("The interface updates immediately. Your choice is saved."));
    }
    void buildFind(lv_obj_t* pg) {
        beginPage(pg, TR("Find a setting"));
        auto* query=w::textarea(body_,TR("Search settings"),true);
        lv_textarea_set_max_length(query,64);
        lv_textarea_set_text(query,search_.c_str());
        auto* result=lv_obj_create(body_);lv_obj_remove_style_all(result);
        lv_obj_set_size(result,LV_PCT(100),LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(result,LV_FLEX_FLOW_COLUMN);
        lv_obj_clear_flag(result,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
        auto update=[this,query,result]{
            lv_obj_clean(result);
            search_=lv_textarea_get_text(query);
            const auto q=i18n::searchFold(search_);
            // Match the standard C whitespace set without pulling stream locales into flash.
            constexpr char space[]=" \t\n\r\f\v";
            std::vector<std::string> tokens;
            for(auto pos=q.find_first_not_of(space);pos!=q.npos;) {
                auto end=q.find_first_of(space,pos);
                tokens.emplace_back(q,pos,end-pos);
                if(end==q.npos) break;
                pos=q.find_first_not_of(space,end);
            }
            if(tokens.empty()){w::label(result,TR("Try font, clock, LoRa or PIN."),theme::kFontSmall);return;}
            unsigned matches=0;
            for (const auto& route : routes) {
                const char* title = route.title.text();
                std::string hay = std::string(title) + " " + route.terms.text();
                hay=i18n::searchFold(hay);
                bool found=true;for(const auto& t:tokens) if(hay.find(t)==std::string::npos){found=false;break;}
                if(found){++matches;int page=route.page;w::row(result,title,"",LV_SYMBOL_RIGHT,[this,page]{push(page);});}
            }
            if(!matches)w::label(result,TR("No matching settings."),theme::kFontSmall);
        };
        w::on(query,LV_EVENT_VALUE_CHANGED,update);
        update();
        lv_group_focus_obj(query);
    }

    void buildTime(lv_obj_t* pg) {
        beginPage(pg, TR("Date & time"));
        auto date = jacce::clock::formatLocal(shell::now());
        w::row(body_, date.empty() ? TR("Clock unset") : date, TR("Current local time"), "", {});
        const auto* z = jacce::clock::zone(cfg().timezone_idx);
        link(body_, TR("Time zone"), z ? TR(z->name) : TR("Saved time zone"), kTimezone);
        link(body_, TR("Set date & time"), TR("Enter the local date and time"), kSetTime);
        link(body_, TR("Network time (NTP)"),cfg().ntp_enabled?(shell::model().status.ntp_synced?TR("Synchronized"):TR("Automatic")):TR("Off"),kNtp);
        note(body_, TR("GNSS and network time may correct the clock. After total power loss, set it again if no time source is available."));
    }

    void buildNtp(lv_obj_t* pg) {
        beginPage(pg, TR("Network time"));
        toggleOption(TR("Automatic NTP"), &Settings::ntp_enabled);
        link(body_,TR("NTP server"),cfg().ntp_server,kNtpHost);
        const auto& st=shell::model().status;
        info(body_,TR("Status"),!cfg().ntp_enabled?TR("Off"):st.ntp_synced?TR("Synchronized"):st.ntp_running?TR("Waiting for server"):TR("Waiting for network"));
        note(body_,TR("Syncs on the active IP link. Wi-Fi is preferred by default. Never opens LTE data just for time. NTP is not authenticated; GNSS and manual time remain available."));
    }
    void buildNtpHost(lv_obj_t* pg) {
        beginEdit(pg, TR("NTP server"));
        fields_[0]=field("pool.ntp.org",cfg().ntp_server,253);
        lv_textarea_set_accepted_chars(fields_[0],"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-");
        w::button(w::buttonRow(body_),TR("Use default"),[this]{lv_textarea_set_text(fields_[0],"pool.ntp.org");});
        note(body_,TR("Hostname or IPv4 address. A changed server starts a new synchronization."));
        on_save_=[this]{auto v=fieldText(0);if(!net::validNtpServer(v)){shell::toast(TR("Invalid server"),TR("Enter a hostname or IPv4 address."));return false;}cfg().ntp_server=v;return true;};
    }
    void buildTimezone(lv_obj_t* pg) {
        beginPage(pg, TR("Time zone"));
        for (const auto& z : jacce::clock::zones) {
            const uint8_t idx = z.index;
            w::row(body_, TR(z.name), "", cfg().timezone_idx == idx ? LV_SYMBOL_OK : "", [this, idx] {
                cfg().timezone_idx = idx;
                changed();
                onBack();
            });
        }
    }

    void buildSetTime(lv_obj_t* pg) {
        beginEdit(pg, TR("Set clock"));
        lv_obj_set_style_pad_all(body_, 6, 0);
        auto date = jacce::clock::formatLocal(shell::now());
        fields_[0] = field(TR("YYYY-MM-DD HH:MM"), date, 16);
        lv_textarea_set_accepted_chars(fields_[0], "0123456789- :");
        w::keyboardDedicated(fields_[0]);
        note(body_, TR("YYYY-MM-DD HH:MM · 24-hour local time"));
        const lv_font_t* dateFont=theme::kFontTitle;
        const char* shape="0000-00-00 00:00";
        if(lv_txt_get_width(shape,16,dateFont,0,LV_TEXT_FLAG_NONE)>210)dateFont=theme::kFontBody;
        if(lv_txt_get_width(shape,16,dateFont,0,LV_TEXT_FLAG_NONE)>210)dateFont=theme::fontFor(cfg().font_pack,theme::FontRole::Body,1);
        lv_obj_set_style_text_font(fields_[0],dateFont,0);
        static const char* kDatePad[] = {"1","2","3","\n","4","5","6","\n","7","8","9","\n","-","0",":","\n",TR("Space"),TR("Del"),TR("Clear"),""};
        kDatePad[16]=TR("Space");kDatePad[17]=TR("Del");kDatePad[18]=TR("Clear");
        auto* pad = lv_btnmatrix_create(body_);
        lv_btnmatrix_set_map(pad, kDatePad);
        w::keypadStyle(pad);
        lv_obj_set_size(pad, LV_PCT(100), 170);
        lv_obj_set_style_text_font(pad, theme::kFontEmphasis, LV_PART_ITEMS);
        lv_group_remove_obj(pad);
        w::on(pad, LV_EVENT_VALUE_CHANGED, [this, pad] {
            const char* t = lv_btnmatrix_get_btn_text(pad, lv_btnmatrix_get_selected_btn(pad));
            if (!t || !fields_[0]) return;
            if (std::strcmp(t, TR("Del")) == 0) lv_textarea_del_char(fields_[0]);
            else if (std::strcmp(t, TR("Clear")) == 0) lv_textarea_set_text(fields_[0], "");
            else lv_textarea_add_text(fields_[0], std::strcmp(t, TR("Space")) == 0 ? " " : t);
        });
        lv_group_focus_obj(fields_[0]);
        on_save_ = [this] {
            int64_t epoch = 0;
            if (!jacce::clock::parseLocal(fieldText(0), epoch)) {
                shell::toast(TR("Invalid date or time"), TR("Check format, calendar date and daylight-saving transition."));
                return false;
            }
            if (!shell::backend().setClock(epoch)) {
                shell::toast(TR("Clock not set"), TR("The clock service refused this value."));
                return false;
            }
            return true;
        };
    }

    void buildInterfaces(lv_obj_t* pg) {
        beginPage(pg, TR("Connections"));
        const auto& st = shell::model().status;
        const auto& s = cfg();
        toggleOption(TR("Radio silence"), &Settings::radio_silence);
        sectionTitle(TR("Networks"));
        link(body_, TR("Cellular"), !s.modemOn() ? lteState() :
             cellular::serving(st) ? st.radio_tech : modemText(st), kLte);
        link(body_, "Wi-Fi", wifiState(), kWifi);
        link(body_, TR("Internet priority"), priorityText(s.uplink_priority), kInternetPriority);
        sectionTitle(TR("Wireless & mesh"));
        link(body_, TR("Bluetooth"), s.radio_silence ? TR("silenced") : onOff(s.bluetooth_on), kBluetooth);
        link(body_, "LoRa", loraState(), kLora);
        link(body_, "Reticulum", hubText(), kReticulum);
        toggleOption(TR("GNSS"), &Settings::gnss_on);
        sectionTitle(TR("Wired"));
        link(body_, "USB", usbCurrentMode(), kUsb);
    }

    void buildInternetPriority(lv_obj_t* pg) {
        beginPage(pg, TR("Internet priority"));
        for (auto choice : {UplinkPriority::WifiFirst, UplinkPriority::LteFirst,
                           UplinkPriority::WifiOnly, UplinkPriority::LteOnly}) {
            w::row(body_, priorityText(choice), "", choice == cfg().uplink_priority ? LV_SYMBOL_OK : "",
                   [choice] {
                       if (choice == cfg().uplink_priority) return;
                       cfg().uplink_priority = choice;
                       changed();
                   });
        }
        const auto active = shell::model().status.uplink;
        info(body_, TR("Current internet connection"), active == Uplink::Wifi ? "Wi-Fi" :
             active == Uplink::Lte ? TR("Cellular") : TR("No connection"));
        note(body_, TR("This priority applies to all apps. Enable each connection separately."));
    }

    void buildLora(lv_obj_t* pg) {
        beginPage(pg, "LoRa");
        toggleOption(TR("Radio"), &Settings::lora_power);
        info(body_, TR("State"), loraState());
        if (shell::model().features.lora_rx_only)
            option(body_, TR("Transmit"), cfg().lora_tx ? TR("On") : TR("RX only"), [] {
                cfg().lora_tx = !cfg().lora_tx;
                changed();
            });
        static constexpr PresetMenu power{
            "Transmit power", [](unsigned v) { cfg().lora_tx_power_dbm = v; },
            {{"22 dBm (default)", 22}, {"20 dBm", 20}, {"17 dBm", 17}, {"14 dBm", 14}, {"10 dBm", 10}}};
        static constexpr PresetMenu antenna{
            "Antenna", [](unsigned v) { cfg().lora_external_antenna = v; },
            {{"Internal (default)", false}, {"External (SMA)", true}}};
        preset(TR("Transmit power"), std::to_string(cfg().lora_tx_power_dbm) + " dBm", power);
        preset(TR("Antenna"), cfg().lora_external_antenna ? TR("External (SMA)") : TR("Internal"), antenna);
        note(body_,
             TR("External uses the SMA connector: screw an 868 MHz antenna on before choosing it, transmitting without "
             "one can damage the radio."));
        note(body_,
             TR("EU rules: 868.0-868.6 MHz allows 25 mW ERP (about 14 dBm) at 1% duty cycle, and the network's 868 MHz "
             "channel also extends below that band. 22 dBm is above the limit; lower it if you need to comply."));
        sectionTitle(TR("Radio profile"));
        info(body_, TR("Region"), "EU868");
        note(body_, shell::model().mesh.lora_summary);
        note(body_,
             TR("Frequency, bandwidth, spreading factor and coding rate come from the network and must match every node "
             "on the mesh. They are not changed from here. Access code: Reticulum > Advanced."));
    }

    void refreshSim(){
        if (!shell::backend().simService(modem::SimAction::Info))
            shell::toast(TR("Unavailable"),TR("Check the mobile network."));
        invalidate();
    }

    void confirmIms(){
        w::confirm(TR("Enable IMS"),TR("Try to enable IMS on this modem? It may persist and affect USSD. Registration depends on the network."),TR("Yes"),[this]{
            if (!shell::backend().simService(modem::SimAction::EnableIms))
                shell::toast(TR("Unavailable"),TR("Check the mobile network."));
            invalidate();
        },TR("No"));
    }

    void confirmBaseband(bool staged=false){
        w::confirm(staged ? TR("Install delta") : TR("Baseband USB"),
            staged ? TR("Check the SD delta? Calls will pause. Keep USB connected and battery at 60% or more. Verify SHA-256 before holding BOOT.")
                   : TR("Select Serial first. Calls will pause. Keep USB connected and battery at 60% or more. Check SHA-256 with SIMCom before holding BOOT for 3 s."),
            TR("Start"),[this,staged]{
                if (!isOpen() || top().kind!=kBaseband) return;
                if (!shell::backend().basebandService(staged))
                    w::notice(TR("Unavailable"),TR("Turn off mobile data and USB sharing. Check power, battery and modem."));
            },TR("Cancel"));
    }

    void confirmDeltaDownload() {
        const auto via=shell::model().status.uplink;
        if (via==Uplink::None) {
            w::notice(TR("Unavailable"),TR("Connect to Wi-Fi or mobile data first."));
            return;
        }
        w::confirm(TR("Download delta"),uplinkText()+"\n"+
            TR("Use /jacce/lfota.txt on microSD? Data charges may apply. Installation requires a separate confirmation."),
            TR("Download"),[this,via]{
                if (!isOpen() || top().kind!=kBaseband) return;
                if (shell::model().status.uplink!=via || !shell::backend().basebandDownload())
                    w::notice(TR("Unavailable"),TR("Check the modem and active connection. Stop USB sharing."));
                invalidate();
            },TR("Cancel"));
    }

    void modemFeatures() {
        w::row(body_,TR("Supported features"),"",LV_SYMBOL_RIGHT,[]{
            using N=jacce::modem::NativeAudio;
            const auto flags=shell::backend().modemAbilities(false);
            const auto known=shell::backend().modemAbilities(true);
            std::string text=TR("+ available   - unavailable   ? untested");
            auto feature=[&](uint32_t flag,const char* label){
                text+=flags&flag?"\n+ ":known&flag?"\n- ":"\n? ";
                text+=label;
            };
            feature(N::Sim,"SIM");feature(N::Gsm,"GSM");feature(N::Lte,"LTE");
            feature(N::Mux,"CMUX");feature(N::Ims,"IMS");feature(N::Sms,"SMS");feature(N::Apn,"APN");
            feature(N::Volume,TR("Volume"));feature(N::Record,TR("Call recording"));
            feature(N::Note,"U22");feature(N::Beep,TR("Tone"));feature(N::Drive,TR("Files"));
            feature(N::Copy,TR("Copy"));feature(N::Erase,TR("Delete"));
            w::notice(TR("Supported features"),text);
        });
    }

    void basebandControls(const Status& st) {
        baseband_state_=shell::backend().basebandState();
        const char* message=nullptr;
        switch (baseband_state_) {
            case BasebandState::Tethering:
                w::label(body_,TR("Restart without USB sharing to service the modem."),theme::kFontSmall);
                return;
            case BasebandState::Downloading:
                w::label(body_,TR("Checking the delta. Leave microSD inserted."),theme::kFontSmall);
                return;
            case BasebandState::Ready:
                info(body_,TR("Verified target"),shell::backend().basebandTarget());
                if (st.data==DataLink::Up || st.data==DataLink::Starting)
                    w::label(body_,TR("Turn off mobile data before installation."),theme::kFontSmall);
                else w::row(body_,TR("Install delta"),"",LV_SYMBOL_RIGHT,[this]{confirmBaseband(true);});
                break;
            case BasebandState::Manifest: message=TR("Check /jacce/lfota.txt and the exact modem revision."); break;
            case BasebandState::Clock: message=TR("Check date and time before HTTPS."); break;
            case BasebandState::Network: message=TR("HTTPS failed. Check the connection, URL and certificate."); break;
            case BasebandState::Storage: message=TR("Check the microSD card and free space."); break;
            case BasebandState::Digest: message=TR("Delta rejected. Check its format and SHA-256 with SIMCom."); break;
            case BasebandState::Memory: shell::memoryPressure();message=TR("Close a task and retry."); break;
            case BasebandState::Idle: break;
        }
        if (message) w::label(body_,message,theme::kFontSmall);
        if (st.modem_model=="A7682E" && baseband_state_!=BasebandState::Ready) {
            w::row(body_,TR("Check microSD delta"),"",LV_SYMBOL_SD_CARD,[this]{
                if (!isOpen() || top().kind!=kBaseband) return;
                if(!shell::backend().basebandDownload(true))
                    w::notice(TR("Unavailable"),TR("Check the microSD card and modem. Stop USB sharing."));
                invalidate();
            });
            w::row(body_,TR("Download delta"),uplinkText(),LV_SYMBOL_DOWNLOAD,[this]{confirmDeltaDownload();});
        }
        w::row(body_,TR("Baseband USB"),"",LV_SYMBOL_RIGHT,[this]{confirmBaseband();});
    }

    static bool apnAvailable(bool manual) {
        const auto& m = shell::model();
        const auto& st = m.status;
        return shell::ownerUnlocked() && m.settings.modemOn() && st.modem_model == "A7682E" && st.gauge_mv != 0 &&
            (st.modem == ModemState::Idle || st.modem == ModemState::Registering) &&
            !st.sim_busy && !st.sim_lock && !st.ussd_busy && st.ussd_mode != 1 &&
            m.call.state == CallState::Idle && !m.call.preparing &&
            st.data != DataLink::Starting && st.data != DataLink::Up &&
            st.apn_request != Status::ApnRequest::Requested && st.pdp1 != "CHECKING" &&
            st.radio_ims != "RESTART" && (!manual || st.pdp1 != "PROTECTED");
    }

    void confirmApn(const std::string& value, bool ipv4 = false) {
        const bool manual = !value.empty();
        const bool dual = !ipv4 && !manual && shell::model().status.pdp1 == "IPV4 / PPP";
        w::confirm(ipv4 ? TR("IPv4 for PPP") : manual ? TR("Manual APN") : TR("Recheck APN"),
            ipv4 ? TR("Use IPv4 on the saved APN? The radio restarts. IPv6 and VoLTE may stop. Recheck APN restores dual stack.")
                 : dual ? TR("Restore IPv4 and IPv6 on the saved APN? The radio restarts.")
                 : manual ? TR("Save this Internet APN in PDP 1? The radio may restart.")
                   : TR("Check the Internet APN automatically? The radio may restart."),
            TR("Yes"), [this,manual,value,ipv4] {
                if (!isOpen() || top().kind != (manual ? kManualApn : kApn)) return;
                auto action = ipv4 ? modem::SimAction::PppIpv4 :
                              manual ? modem::SimAction::SetApn : modem::SimAction::AutoApn;
                if (!apnAvailable(manual || ipv4) || !shell::backend().simService(action, value)) {
                    w::notice(TR("Unavailable"), TR("Check SIM, calls and mobile data. Then retry."));
                    return;
                }
                if (manual) {
                    if (fields_[0]) lv_textarea_set_text(fields_[0], "");
                    fields_[0] = nullptr;
                    onBack();
                } else invalidate();
            }, TR("No"));
    }

    void buildManualApn(lv_obj_t* pg) {
        beginEdit(pg, TR("Manual APN"));
        // Keep one extra character, so a long paste cannot silently save a truncated APN.
        fields_[0] = field(TR("Internet APN"), "", 63);
        w::label(body_, TR("Use your carrier's Internet APN. Do not enter IMS, MMS or a password."), theme::kFontSmall);
        w::label(body_, TR("Up to 62 letters, digits, dots or hyphens."), theme::kFontSmall);
        on_save_ = [this] {
            const auto value = fieldText(0);
            if (!modem::apn::internet(value)) {
                w::notice(TR("Invalid APN"), TR("Check the Internet APN with your carrier."));
                return false;
            }
            confirmApn(value);
            return false; // Keep the field intact until the user confirms and the modem accepts the request.
        };
    }

    void apnDiagnostics(const Status& st) {
        if (st.modem_model != "A7682E" && st.pdp1.empty() && st.radio_ims.empty()) return;
        info(body_, TR("PDP 1"), st.pdp1.empty() ? TR("Unknown") : TR(st.pdp1.c_str()));
        info(body_, TR("Radio / IMS"), st.radio_ims.empty() || st.radio_ims == "IMS ?" ?
             TR("Unknown") : TR(st.radio_ims.c_str()));
        if (st.apn_request == Status::ApnRequest::Failed) {
            w::label(body_, TR("APN change not confirmed."), theme::kFontSmall);
            if (!st.apn_error.empty() && st.apn_error != st.pdp1)
                w::label(body_, TR(st.apn_error.c_str()), theme::kFontSmall);
        } else if (st.apn_request == Status::ApnRequest::Confirmed) {
            w::label(body_, TR("APN checked. Verify IMS registration separately."), theme::kFontSmall);
        }
        if (st.data == DataLink::Up || st.data == DataLink::Starting) {
            w::label(body_, TR("Turn off mobile data before changing the APN."), theme::kFontSmall);
            lteModeOption();
        }
        if (apnAvailable(false))
            w::row(body_, TR("Recheck APN"), "", LV_SYMBOL_REFRESH, [this]{ confirmApn({}); });
        if (apnAvailable(true)) link(body_, TR("Manual APN"), "", kManualApn);
        if (apnAvailable(true) && st.pdp1 != "IPV4 / PPP")
            w::row(body_, TR("IPv4 for PPP"), "", LV_SYMBOL_RIGHT, [this]{ confirmApn({},true); });
    }

    // The row consumes the string synchronously. Keep the original value and
    // length, including for a modem string that contains an embedded NUL.
    [[gnu::noinline]] void diagnostic(const char* label, const std::string& value,
                                      const char* unavailable = nullptr) {
        if (unavailable) info(body_, label, unavailable);
        else if (value.empty() || value == "?") info(body_, label, TR("Unknown"));
        else info(body_, label, value);
    }

    void radioDiagnostics(const Status& st) {
        const char* blocked = cellular::unavailable(st);
        const bool lte = st.radio_tech == "LTE";
        const bool hasBand = lte && st.lte_band > 0;
        diagnostic(TR("Operator"),st.operator_name,blocked);
        diagnostic(TR("Network technology"),st.radio_tech,
                   blocked ? blocked : cellular::serving(st) ? nullptr : TR("Unknown"));
        diagnostic(TR("Network code (MCC/MNC)"), st.plmn, blocked);
        info(body_,TR("LTE band"), blocked ? blocked : hasBand ? "B" + std::to_string(st.lte_band) :
             cellular::gsmFamily(st) ? TR("Unavailable") : TR("Unknown"));
        info(body_,lte && st.rsrp != -999 ? TR("Signal (RSRP)") : TR("Signal"),cellular::signalStrength(st));
        info(body_,TR("Quality (RSRQ)"),cellular::signalQuality(st));
        diagnostic(TR("Radio / mode / voltage"), st.radio_mode);
    }

    void registrationDiagnostics(const Status& st, const char* blocked) {
        const auto code = [](int v) { return v < 0 ? std::string("?") : std::to_string(v); };
        info(body_,TR("GSM / CS registration"), blocked ? blocked : cellular::networkRegistration(st.creg));
        info(body_,TR("LTE registration"), blocked ? blocked : cellular::networkRegistration(st.cereg));
        info(body_,TR("CREG / CEREG"), blocked ? blocked : code(st.creg)+" / "+code(st.cereg));
        if (!st.sim_provider.empty()) info(body_,TR("SIM provider"),st.sim_provider);
        info(body_,TR("IMS registered"),blocked ? blocked : cellular::observed(st.ims_registered));
        if(st.sim_busy)w::label(body_,TR("Waiting for modem"),theme::kFontSmall);
        if (st.auto_network == Status::AutoNetwork::Failed) {
            w::label(body_,TR("Network change not confirmed. Refresh to check."),theme::kFontSmall);
            if(!st.auto_network_error.empty())w::label(body_,st.auto_network_error,theme::kFontSmall);
        }
        else if (st.auto_network == Status::AutoNetwork::Accepted && st.radio_mode.empty())
            w::label(body_,TR("Request accepted. Refresh to verify the mode."),theme::kFontSmall);
        note(body_,TR("CS registration on LTE does not confirm GSM coverage."));
    }

    void imsDiagnostics(const Status& st) {
        const char* blocked = cellular::unavailable(st);
        const auto status = [blocked](int value) { return blocked ? blocked : cellular::observed(value); };
        info(body_,TR("IMS registered"),status(st.ims_registered));
        info(body_,TR("VoLTE available"),status(st.volte_available));
        info(body_,TR("IMS supported"),status(st.ims_supported));
        info(body_,TR("IMS switch"),status(st.ims_switch));
        info(body_,TR("IMS voice"),status(st.ims_voice));
        info(body_,TR("SMS over IMS"),status(st.ims_sms));
        // IMSREAD supplies a catalog revision, never the active carrier.
        info(body_,TR("Active IMS profile"),blocked ? blocked : TR("Unknown"));
        diagnostic(TR("IMS catalog version"), st.ims_profile);
        if(!st.voice_diag.empty())info(body_,TR("Voice network indicators"),st.voice_diag);
        info(body_,TR("GSM fallback"),cellular::gsmFallback(st));
        info(body_,TR("VoLTE on last call"),cellular::observed(st.call_volte));
        if (st.call_volte == 2) info(body_,TR("Last call network"),TR("LTE + IMS"));
        if (st.call_volte == 0) info(body_,TR("Last call network"),st.last_call_csfb ? TR("LTE to GSM") : TR("GSM"));
        if (st.modem_model == "A7682E" && st.ims_switch == 0 && st.ims_registered != 1 && !st.sim_busy &&
            !st.sim_lock && !st.ussd_busy && st.onNetwork() && st.gauge_mv != 0) {
            if (st.data == DataLink::Starting || st.data == DataLink::Up) {
                note(body_,TR("Turn off mobile data before changing mode."));
                lteModeOption();
            }
            else w::row(body_,TR("Enable IMS"),"",LV_SYMBOL_RIGHT,[this]{confirmIms();});
        }
        if (st.ims_request == Status::ImsRequest::Unconfirmed)
            note(body_,TR("IMS change unconfirmed. Refresh to check."));
        if (!blocked && st.ims_registered == 0)
            note(body_,TR("IMS is not registered. VoLTE unavailable. GSM voice may still work."));
        info(body_,TR("Incoming since boot"),std::to_string(st.incoming_calls));
        const auto mode = shell::backend().notificationProfiles().get(notify::Event::IncomingCall).mode;
        const unsigned allowed = (cfg().mute_audio || !cfg().audio_volume ? 0u : 1u) |
                                 (cfg().vibration_on ? 2u : 0u);
        info(body_, TR("Call alerts"), alertMode(cfg().voiceOn() ? mode & allowed : 0u));
    }

    void buildModemPage(lv_obj_t* pg,int page) {
        const auto title=page==kApn ? TR("Access point") : page==kImsInfo ? TR("Voice & IMS") :
            page==kRadioInfo ? TR("Network & signal") : page==kRegistration ? TR("Registration") :
            page==kSmsInfo ? TR("SMS") : page==kEvents ? TR("Recent events") :
            page==kBaseband ? TR("Firmware") : page==kModem ? TR("Modem") : TR("Diagnostics");
        w::header(pg,title,LV_SYMBOL_REFRESH,[this]{refreshSim();});
        body_=w::scrollBody(pg);
        const auto& st=shell::model().status;
        const char* blocked=cellular::unavailable(st);
        if (page==kImsInfo) return imsDiagnostics(st);
        if (page==kRadioInfo) return radioDiagnostics(st);
        if (page==kRegistration) return registrationDiagnostics(st,blocked);
        if (page==kApn) {
            diagnostic(TR("Internet APN"), st.internet_apn, blocked);
            info(body_,TR("Data link"),blocked ? blocked : cellular::dataLink(st.data));
            return apnDiagnostics(st);
        }
        if (page==kSmsInfo) return smsDiagnostics(st,blocked);
        if (page==kEvents) return modemEvents(st);
        if (page==kBaseband) return modemSoftware(st);
        if (page==kModem) return modemControls(st);
        info(body_,"SIM",cellular::simState(st));
        diagnostic(TR("Operator"), st.operator_name, blocked);
        diagnostic(TR("Network technology"), st.radio_tech,
                   blocked ? blocked : cellular::serving(st) ? nullptr : TR("Unknown"));
        info(body_,TR("IMS registered"),blocked ? blocked : cellular::observed(st.ims_registered));
        info(body_,TR("VoLTE available"),blocked ? blocked : cellular::observed(st.volte_available));
        info(body_,TR("Data link"),blocked ? blocked : cellular::dataLink(st.data));
        diagnostic(TR("Last error"), st.last_error);

        diagnostic(TR("Internet APN"), st.internet_apn, blocked);
        sectionTitle(TR("Details"));
        link(body_,TR("Network & signal"),"",kRadioInfo);
        link(body_,TR("Registration"),"",kRegistration);
        link(body_,TR("SMS"),"",kSmsInfo);
        link(body_,TR("Recent events"),"",kEvents);
    }

    void smsDiagnostics(const Status& st,const char* blocked) {
        info(body_,TR("SMS sending supported"),cellular::smsSending(st));
        info(body_,TR("SMSC present"),blocked ? blocked : cellular::observed(st.smsc));
        diagnostic(TR("SIM services"), st.sim_services, blocked);
        if(!st.sms_path.empty())info(body_,TR("SMS transport"),st.sms_path);
        if(!st.sms_stage.empty())info(body_,TR("SMS status"),st.sms_stage);
        if(st.sms_stage.find("CMS 332") != std::string::npos)
            note(body_,TR("Network timeout. Check delivery before sending again."));
        note(body_,TR("FDN=1 restricts outgoing numbers. MO=0 means the current SMS service cannot send. Refresh to read the modem."));

    }

    void modemEvents(const Status& st) {
        diagnostic(TR("Last registration error"), st.reg_error);
        diagnostic(TR("Last call error"), st.call_error);
        static constexpr struct { SettingLabel label; std::string Status::*field; } events[] = {
            {"Last SMS error", &Status::sms_error}, {"Call status", &Status::call_stage},
            {"Last EPS loss during a call", &Status::eps_loss}, {"Last network loss", &Status::last_detach},
            {"Last modem event", &Status::modem_event}, {"TX battery (BQ27220)", &Status::tx_power}
        };
        for (const auto& event : events) {
            const auto& value = st.*event.field;
            if (!value.empty()) info(body_, event.label.text(), value);
        }

    }

    void modemControls(const Status& st) {
        diagnostic(TR("Model"), st.modem_model);
        diagnostic(TR("Baseband"), st.baseband);
        diagnostic(TR("Transport"),st.transport);
        info(body_,TR("Power"),st.modem==ModemState::Off ? TR("Off") : TR("On"));
        info(body_,TR("Battery (BQ27220)"),st.gauge_mv < 0 ? std::string("?") :
            st.gauge_mv == 0 ? std::string(TR("Check battery connection")) : std::to_string(st.gauge_mv) + " mV");
        modemFeatures();
        link(body_,TR("Firmware"),"",kBaseband);
        link(body_,TR("AT console"),"",kAtTerminal);
        if (!cfg().modemOn()) lteModeOption();
        else if (!offerModemRetry(st) && cellular::offerRecovery(st) && !st.tool_busy)
            link(body_,TR("Network recovery"),TR("Network technology"),kTechnology);
    }

    void modemSoftware(const Status& st) {
        diagnostic(TR("Baseband"), st.baseband);
        if (st.modem_model == "A7682E" && jacce::modem::package::madlCandidate(st.baseband.c_str()))
            note(body_,TR("B18 requires MADL via the modem USB port. Never use LFOTA for this image."));
        else
            note(body_,TR("Ask SIMCom for a delta that matches the exact baseband revision."));
        basebandControls(st);
        info(body_,TR("Battery (BQ27220)"),st.gauge_mv < 0 ? std::string("?") :
            st.gauge_mv == 0 ? std::string(TR("Check battery connection")) : std::to_string(st.gauge_mv) + " mV");
    }

    void buildSim(lv_obj_t* pg){
        beginPage(pg, "SIM");const auto& st=shell::model().status;
        info(body_,TR("State"),cellular::simState(st));
        if (!cfg().modemOn()) return lteModeOption();
        if (st.modem==ModemState::Off || st.modem==ModemState::NoSim || st.modem==ModemState::Booting) {
            if (st.modem==ModemState::Off) link(body_,TR("Modem"),modemText(st),kModem);
            else if (st.modem==ModemState::Booting) w::label(body_,TR("Waiting for modem"),theme::kFontSmall);
            return;
        }
        if(!st.sim_busy && st.sim_lock==1)link(body_,TR("Enter SIM PIN"),"",kSimPin,1);
        if(!st.sim_busy && st.sim_lock==2)link(body_,TR("Unblock SIM (PUK)"),"",kSimPin,2);
        if(!st.ussd_text.empty())w::label(body_,st.ussd_text,theme::kFontSmall);
        if(!st.sim_busy && !st.sim_lock && !st.ussd_busy && st.modem==ModemState::Idle)
            link(body_,TR("USSD services"),"",kSimUssd);
        if(st.ussd_busy||st.ussd_mode==1)w::row(body_,TR("Cancel USSD"),"",LV_SYMBOL_CLOSE,[this]{
            if (!shell::backend().simService(modem::SimAction::Cancel))
                shell::toast(TR("Unavailable"),TR("Check the mobile network."));
            invalidate();
        });
        if(st.ussd_busy)w::label(body_,TR("Waiting for network"),theme::kFontSmall);
        if(st.ussd_mode>=2)w::label(body_,TR("USSD ended or unavailable"),theme::kFontSmall);
        if(st.sim_busy)w::label(body_,TR("Waiting for modem"),theme::kFontSmall);
        else w::row(body_,TR("Refresh SIM information"),"",LV_SYMBOL_REFRESH,[this]{refreshSim();});
        if(st.sim_result==2)w::label(body_,TR("SIM request failed. Check remaining attempts."),theme::kFontSmall);
        if(st.sim_result==3)w::label(body_,TR("SIM retry counters unavailable."),theme::kFontSmall);
        if(st.sim_result==1)w::label(body_,TR("SIM request completed"),theme::kFontSmall);
        if(!st.sim_provider.empty())info(body_,TR("SIM provider"),st.sim_provider);
        if(st.sim_pin_left>=0)info(body_,TR("PIN attempts left"),std::to_string(st.sim_pin_left));
        if(st.sim_puk_left>=0)info(body_,TR("PUK attempts left"),std::to_string(st.sim_puk_left));
        note(body_,TR("USSD availability depends on your carrier and modem. SIM Toolkit applications are not supported."));
    }
    void buildSimEntry(lv_obj_t* pg,bool puk,bool ussd){
        w::header(pg,ussd?TR("USSD services"):puk?TR("Unblock SIM (PUK)"):TR("Enter SIM PIN"),TR("Send"),[this]{save_();});body_=w::scrollBody(pg);
        fields_[0]=field(ussd?TR("USSD code"):puk?"PUK":"PIN","",ussd?80:8,!ussd);
        lv_textarea_set_accepted_chars(fields_[0],ussd?"0123456789*#":"0123456789");
        if(puk){fields_[1]=field(TR("New SIM PIN"),"",8,true);fields_[2]=field(TR("Repeat new SIM PIN"),"",8,true);
          for(int i=1;i<3;++i)lv_textarea_set_accepted_chars(fields_[i],"0123456789");}
        if(!ussd)w::label(body_,TR("Check the code carefully. Incorrect attempts can block the SIM permanently."),theme::kFontSmall);
        on_save_=[this,puk,ussd]{
          auto code=fieldText(0),next=puk?fieldText(1):std::string{};
          const bool valid=ussd?modem::validUssd(code):puk?modem::simDigits(code,8,8)&&modem::simDigits(next,4,8)&&next==fieldText(2):modem::simDigits(code,4,8);
          if(!valid){shell::toast(TR("Invalid code"),TR("Check the format."));return false;}
          if(!shell::backend().simService(ussd?modem::SimAction::Ussd:puk?modem::SimAction::Puk:modem::SimAction::Pin,code,next)){shell::toast(TR("Unavailable"),TR("Check the mobile network."));return false;}
          for (auto* f:fields_) if(f) lv_textarea_set_text(f,"");
          return true;
        };
    }
    void buildTraffic(lv_obj_t* pg){
        w::header(pg,TR("Data usage"),TR("Refresh"),[this]{invalidate();});body_=w::scrollBody(pg);
        auto u=shell::backend().mobileTraffic();
        auto show=[&](const std::string& title,const utility::Bytes& b){
            w::row(body_,title,std::string("RX ")+utility::byteCount(b.rx)+"  /  TX "+utility::byteCount(b.tx),utility::byteCount(b.total()),{});
        };
        show(TR("Lifetime"),u.lifetime);
        show(TR("Current month"),u.monthKey?u.month:u.unassigned);
        if(u.monthKey)w::label(body_,std::to_string(u.monthKey/100)+"-"+(u.monthKey%100<10?"0":"")+std::to_string(u.monthKey%100),theme::kFontSmall);
        else w::label(body_,TR("Waiting for valid date"),theme::kFontSmall);
        if(u.monthKey&&u.unassigned.total())w::label(body_,std::string(TR("Date pending"))+": "+utility::byteCount(u.unassigned.total()),theme::kFontSmall);
        show(TR("Since reset"),u.trip);
        w::button(w::buttonRow(body_),TR("Reset counter"),[this]{w::confirm(TR("Reset counter"),TR("Reset only the counter since last reset?"),TR("Reset"),[this]{if(!shell::backend().resetMobileTrafficTrip())w::notice(TR("Unavailable"),TR("Could not save data usage."));invalidate();});});
        note(body_,TR("PPP bytes, not operator billing. Counts from this firmware version."));
    }
    void lteModeOption() {
        option(body_,TR("Cellular services"),lteState(),[]{shell::mobileMenu(false);});
    }

    #include "CellularSettings.inc"

    void mobileDataOption() {
        if (cfg().lteData() == LteData::Off) return;
        static constexpr PresetMenu data{
            "Mobile data", [](unsigned v) { cfg().setLteData(LteData(v)); },
            {{"On demand", unsigned(LteData::OnDemand)}, {"Always on", unsigned(LteData::Always)}}};
        preset(TR("Connection"), dataModeText(cfg().lte_data), data);
    }

    void timedSyncOption() {
        if (cfg().lteData() != LteData::OnDemand) return;
        static constexpr PresetMenu sync{
            "Timed sync every", [](unsigned v) { cfg().lte_sync_min = v; },
            {{"Off (default)", 0}, {"15 min", 15}, {"30 min", 30}, {"1 h", 60}, {"2 h", 120}}};
        preset(TR("Periodic sync"), minutesText(cfg().lte_sync_min), sync);
    }

    void buildMobileData(lv_obj_t* pg) {
        beginPage(pg,TR("Mobile data"));
        const auto& m=shell::model();
        const auto& s=cfg();
        if (s.lteData()==LteData::Off) lteModeOption();
        mobileDataOption();
        timedSyncOption();
        link(body_,TR("Access point"),m.status.internet_apn,kApn);
        link(body_,TR("Data usage"),"",kTraffic);
        const char* kLink[] = {TR("down"), TR("connecting"), TR("up"), TR("failed")};
        info(body_, TR("Data link"), s.lteData() == LteData::Off ? TR("off") : kLink[uint8_t(m.status.data) & 3]);
        switch (s.lteData()) {
            case LteData::OnDemand:
                note(body_, TR("Apps, syncs and messages still queued after 15 seconds can start a mobile data session. The data link closes after use. This leaves your modem setting unchanged."));
                break;
            case LteData::Always:
                note(body_, TR("Always on keeps the data connection open when possible and uses more battery. Choose On demand to connect only when needed."));
                break;
            case LteData::Off:
                note(body_, TR("Choose a mode with data to set when it connects."));
                break;
        }


    }

    void buildHub(lv_obj_t* pg) {
        beginEdit(pg, TR("IP transport"));
        lv_obj_set_style_pad_all(body_, 4, 0);
        info(body_, TR("Connection"), shell::model().status.hub_up ? TR("Connected ") + uplinkText() : TR("No connection"));
        w::label(body_, TR("Host"), theme::kFontSmall);
        fields_[0] = field("rns.example.org", cfg().hub_host, 253);
        w::label(body_, TR("Port"), theme::kFontSmall);
        fields_[1] = field("4242", cfg().hub_port ? std::to_string(cfg().hub_port) : "4242", 5);
        lv_textarea_set_accepted_chars(fields_[1], "0123456789");
        note(body_, TR("The TCP server interface of your Reticulum transport node. Leave the host empty to remove it."));
        note(body_, TR("TCP transport is separate from RRC chat hubs. Only one IP uplink is used at a time."));
        lv_group_focus_obj(fields_[0]);
        on_save_ = [this] {
            std::string host;
            for (char c : fieldText(0))
                if (c != ' ') host += c;
            const long port = std::strtol(fieldText(1).c_str(), nullptr, 10);
            if (!host.empty() && (port < 1 || port > 65535)) {
                shell::toast(TR("Hub not saved"), TR("The port must be 1-65535"));
                return false;
            }
            cfg().hub_host = host;
            if (port>=1 && port<=65535) cfg().hub_port = uint16_t(port);
            return true;
        };
    }

    bool wifiScanRequested_=false;

    void buildWifi(lv_obj_t* pg) {
        beginPage(pg, "Wi-Fi");
        const Model& m = shell::model();
        const Settings& s = cfg();
        toggleOption("Wi-Fi", &Settings::wifi_on);
        info(body_, TR("Current network"), wifiState());
        if (s.wifiOn() && s.uplink_priority!=UplinkPriority::LteOnly && m.status.wifi == WifiState::Connected) {
            info(body_,TR("Signal"),rssiText(m.status.wifi_rssi));
            info(body_,"IPv4",m.status.wifi_ip);
        }
        availableNetworks(m);
        sectionTitle(TR("Saved networks"));
        for (size_t i = 0; i < s.wifi_networks.size(); ++i) {
            const std::string ssid = s.wifi_networks[i].ssid;
            const bool here = m.status.wifi == WifiState::Connected && m.status.wifi_ssid == ssid;
            w::row(body_, ssid, std::string(s.wifi_networks[i].ip.manual?TR("Static IP"):"DHCP")+(s.wifi_networks[i].password.empty()?TR(" / open"):""), here ? TR("connected") : "",
                   [this,i, ssid] {
                       std::vector<std::pair<std::string, w::Fn>> opts;
                       opts.push_back({TR("IP settings"),[this,i]{push(kWifiIp,uint32_t(i));}});
                       if (i > 0)
                           opts.push_back({TR("Try it first"), [i] {
                                               auto& n = cfg().wifi_networks;
                                               if (i < n.size()) std::rotate(n.begin(), n.begin() + long(i), n.begin() + long(i) + 1);
                                               changed();
                                           }});
                       opts.push_back({TR("Forget"), [ssid] {
                           w::confirm(TR("Forget network?"), ssid, TR("Forget"), [ssid] {
                               auto& n = cfg().wifi_networks;
                               const auto match = std::find_if(n.begin(), n.end(), [&ssid](const auto& network) {
                                   return network.ssid == ssid;
                               });
                               if (match == n.end()) return;
                               n.erase(match);
                               changed();
                           });
                       }});
                       w::choose(ssid, opts);
                   });
        }
        if (s.wifi_networks.empty()) w::label(body_, TR("No saved networks yet."),theme::kFontSmall);
        note(body_, TR("The Wi-Fi icon is crossed out when off, gray without a usable signal and blinking while connecting. A stronger signal fills more of the icon."));
        note(body_, TR("The device tries saved networks in this order and stores passwords without encryption. Turn off Wi-Fi in Quick controls to stop connection attempts."));
    }

    void buildWifiIp(lv_obj_t* pg,uint32_t i) {
        beginPage(pg, TR("Wi-Fi IP"));
        if(i>=cfg().wifi_networks.size())return;
        const auto& n=cfg().wifi_networks[i];
        w::label(body_,n.ssid,theme::kFontSmall);
        w::row(body_,"DHCP",TR("Automatic IPv4 and DNS"),n.ip.manual?"":LV_SYMBOL_OK,[i]{if(i<cfg().wifi_networks.size()){cfg().wifi_networks[i].ip.manual=false;changed();}});
        w::row(body_,TR("Static IPv4"),TR("Set address, mask, gateway, DNS"),n.ip.manual?LV_SYMBOL_OK:"",[this,i]{push(kWifiStatic,i);});
        if(n.ip.manual)info(body_,TR("Address"),n.ip.address);
        note(body_,TR("Changes apply to this saved network only. The device reconnects."));
    }
    void buildWifiStatic(lv_obj_t* pg,uint32_t i) {
        beginEdit(pg, TR("Static IPv4"));
        if(i>=cfg().wifi_networks.size())return;
        const auto ip=cfg().wifi_networks[i].ip;
        const char* names[]={TR("IP address"),TR("Subnet mask"),TR("Gateway"),"DNS 1",TR("DNS 2 (optional)")};
        const std::string values[]={ip.address,ip.mask,ip.gateway,ip.dns,ip.dns2};
        for(size_t n=0;n<5;++n){
            w::label(body_,names[n],theme::kFontSmall);
            fields_[n]=field(names[n],values[n],15);
            lv_textarea_set_accepted_chars(fields_[n],"0123456789.");
        }
        note(body_,TR("Use an unused address in the router's subnet, with its gateway and DNS. Invalid settings are not applied."));
        on_save_=[this,i]{
            if(i>=cfg().wifi_networks.size())return false;
            net::IPv4Config v{true,fieldText(0),fieldText(1),fieldText(2),fieldText(3),fieldText(4)};
            if(!v.valid()){shell::toast(TR("Invalid IPv4"),TR("Check address, mask, gateway and DNS."));return false;}
            cfg().wifi_networks[i].ip=v;return true;
        };
    }
    void availableNetworks(const Model& m) {
        sectionTitle(TR("Available networks"));
        if (m.wifi_scanning) w::label(body_, TR("Scanning..."),theme::kFontSmall);
        else w::row(body_, TR("Scan"), "", LV_SYMBOL_REFRESH, [this] {
            if (cfg().radio_silence) { shell::toast(TR("Radio silence"), TR("Disable it before scanning.")); return; }
            if (shell::model().wifi_scanning) return;
            wifiScanRequested_=true;
            shell::backend().wifiScan();
            invalidate();
        });
        for (size_t i = 0; !m.settings.radio_silence && i < m.wifi_scan.size(); ++i) {
            const auto& r = m.wifi_scan[i];
            w::row(body_, (r.secure ? LV_SYMBOL_EYE_CLOSE " " : "") + r.ssid, rssiText(r.rssi), LV_SYMBOL_RIGHT,
                   [this, i] { push(kWifiAdd, uint32_t(i)); });
        }
        if (wifiScanRequested_ && !m.settings.radio_silence && !m.wifi_scanning && m.wifi_scan.empty())
            w::label(body_, TR("No networks found. Scan again, or type the name."),theme::kFontSmall);
        link(body_, TR("Other network"), TR("type the name (hidden networks)"), kWifiAdd, kManual);
    }

    static void saveNetwork(WifiNetwork network) {
        auto& list=cfg().wifi_networks;
        for (auto it=list.begin(); it!=list.end(); ++it) {
            if (it->ssid!=network.ssid) continue;
            network.ip=it->ip;
            list.erase(it);
            break;
        }
        if (list.size()==8) list.pop_back();
        list.insert(list.begin(),std::move(network));
        cfg().wifi_on=true;
    }
    void buildWifiAdd(lv_obj_t* pg, uint32_t idx) {
        const Model& m = shell::model();
        const bool manual = idx == kManual || idx >= m.wifi_scan.size();
        const std::string ssid = manual ? std::string() : m.wifi_scan[idx].ssid;
        const bool secure = manual || m.wifi_scan[idx].secure;
        beginEdit(pg, manual ? TR("Other network") : ssid);
        lv_obj_set_style_pad_all(body_, 4, 0);
        int f = 0;
        if (manual) {
            w::label(body_, TR("Network name (SSID)"), theme::kFontSmall);
            fields_[f++] = field(TR("network name"), "", 32);
        }
        if (secure) {
            w::label(body_, TR("Password"), theme::kFontSmall);
            fields_[f++] = field(TR("password"), "", 63, true);
        }
        if (!secure) note(body_, TR("Open network: anyone nearby can see the traffic. Reticulum's own encryption still protects messages."));
        if (fields_[0]) lv_group_focus_obj(fields_[0]);
        on_save_ = [this, manual, ssid, secure] {
            WifiNetwork n;
            n.ssid = manual ? fieldText(0) : ssid;
            if (secure) n.password = fieldText(manual ? 1 : 0);
            if (n.ssid.empty() || n.ssid.size() > 32) {
                shell::toast(TR("Not saved"), TR("The network name has 1-32 characters"));
                return false;
            }
            if (secure && ((!manual && n.password.empty()) || (!n.password.empty() && n.password.size() < 8))) {
                shell::toast(TR("Not saved"), TR("A WPA password has at least 8 characters"));
                return false;
            }
            const auto& list = cfg().wifi_networks;
            if (list.size()>=8 && std::none_of(list.begin(),list.end(),
                    [&](const WifiNetwork& saved){return saved.ssid==n.ssid;})) {
                const auto last=list.back().ssid;
                w::confirm(TR("Replace saved network?"),last+"  >  "+n.ssid,TR("Replace"),[this,n,last]{
                    const auto& current=cfg().wifi_networks;
                    if (!isOpen() || top().kind!=kWifiAdd || !shell::ownerUnlocked() ||
                        current.size()!=8 || current.back().ssid!=last) return;
                    saveNetwork(n);
                    changed();
                    onBack();
                });
                return false;
            }
            saveNetwork(n);
            return true;
        };
    }

    void buildReticulum(lv_obj_t* pg) {
        beginPage(pg, "Reticulum");
        const Model& m = shell::model();
        const Settings& s = cfg();
        sectionTitle(TR("Identity"));
        option(body_, TR("LXMF name"), s.nameFor(s.lxmf_name), [this] { push(kName,1); });
        info(body_, TR("LXMF address"), m.mesh.identity_hash.empty() ? std::string(TR("(starting)")) : m.mesh.identity_hash);
        sectionTitle(TR("Network"));
        link(body_, TR("IP transport"), m.status.hub_up ? TR("Connected ") + uplinkText() : hubText(), kHub);
        meshOptions::announceInterval(body_, TR("Announcements"));
        note(body_, TR("Announces let other nodes find you. Off: only when you announce from the Mesh app."));

        link(body_, TR("Propagation node"),
             !s.propagation ? TR("off") : m.mesh.propagation_node.empty() ? TR("auto, none heard yet") : m.mesh.propagation_node,
             kPropagation);
        link(body_, TR("Security"), TR("Access codes (IFAC)"), kAdvanced);
        link(body_, TR("Routing"), TR("Gravity"), kGravity);
    }

    void buildPropagation(lv_obj_t* pg) {
        beginPage(pg, TR("Propagation node"));
        const Model& m = shell::model();
        const Settings& s = cfg();
        meshOptions::propagation(body_);
        if (s.propagation) {
            info(body_, TR("Node"), m.mesh.propagation_node.empty() ? TR("none heard yet") : m.mesh.propagation_node);
            if (!m.mesh.sync_state.empty()) info(body_, TR("Last sync"), TR(m.mesh.sync_state.c_str()));
            option(body_, TR("Sync now"), "", [] { shell::sync(); });
        }
        note(body_, TR("It keeps messages for you while you are unreachable; Sync now and the timed sync fetch them."));
    }

    void buildName(lv_obj_t* pg,uint32_t kind) {
        beginEdit(pg, kind?TR("LXMF name"):TR("Device name"));
        lv_obj_set_style_pad_all(body_, 4, 0);
        fields_[0] = field(kind?TR("Name override"):TR("Device name"), kind?cfg().lxmf_name:cfg().display_name, 16);
        note(body_, kind?TR("Leave blank to use the device name."):TR("Default name for communication apps."));
        lv_group_focus_obj(fields_[0]);
        on_save_ = [this,kind] {
            const std::string v = fieldText(0);
            if(!usbconfig::name(v)){shell::toast(TR("Invalid name"),TR("Use up to 16 characters."));return false;}
            if(kind)cfg().lxmf_name=v;else cfg().display_name = v.empty() ? "jacceOS" : v;
            return true;
        };
    }

    static const char* usbModeLabel(UsbMode mode) {
        return mode == UsbMode::Storage ? TR("Storage") :
               mode == UsbMode::SerialPort ? TR("Serial") : TR("Charge only");
    }

    using Share = decltype(shell::backend().usbShareStatus());

    static const char* usbCurrentMode() {
        return shell::backend().usbShareStatus()==Share::Off ?
            usbModeLabel(shell::model().status.usb_mode) : TR("USB tethering");
    }

    void tetheringOption() {
        const auto us=shell::backend().usbShareStatus();
        const char* status=us==Share::Starting?TR("Starting") : us==Share::Waiting?TR("Waiting for USB") :
            us==Share::Sharing?TR("Sharing mobile data") : us==Share::Stopped?TR("Stopped") :
            us==Share::Failed?TR("Failed") : TR("Off");
        w::row(body_,TR("USB tethering"),status,LV_SYMBOL_RIGHT,[this]{
            auto request=[this](uint8_t mode){
                w::confirm(TR("USB tethering"),mode ?
                    TR("Share mobile data with this PC? Data charges may apply. This stops USB serial.") :
                    TR("Stop sharing and restart this device?"),
                    mode?TR("Start"):TR("Restart"),[this,mode]{
                        if (!isOpen() || top().kind!=kUsb || !shell::ownerUnlocked()) return;
                        if ((shell::backend().usbShareStatus()==Share::Off)!=(mode!=0) ||
                            !shell::backend().usbShare(mode))
                            w::notice(TR("Unavailable"), TR("Connect USB and use mobile data as the active connection. Finish calls and modem operations first."));
                        invalidate();
                    },TR("Cancel"));
            };
            if(shell::backend().usbShareStatus()!=Share::Off) request(0);
            else w::choose(TR("USB tethering"),{{TR("RNDIS"),[request]{request(1);}},
                                                {TR("ECM"),[request]{request(2);}}});
        });
    }

    static void confirmUsbData(UsbMode mode, w::Fn save) {
        w::confirm(usbModeLabel(mode), mode == UsbMode::Storage ?
            TR("An untrusted computer could change files. When this device is unlocked, the timer can start Storage and pause calls. Continue?") :
            TR("An untrusted computer could read serial data. When this device is unlocked, the timer can start Serial. Continue?"),
            TR("Enable"), std::move(save), TR("Cancel"));
    }

    static void setUsbDefault(UsbMode mode) {
        auto apply = [mode] {
            if (!shell::ownerUnlocked()) return;
            cfg().usb_default = mode;
            changed();
        };
        if (mode == UsbMode::ChargeOnly) apply();
        else confirmUsbData(mode, apply);
    }

    void buildUsbTimeout(lv_obj_t* pg) {
        beginEdit(pg, TR("Selection timeout"));
        w::label(body_, TR("Choose 1 to 120 seconds or 0 to wait for your choice."));
        fields_[0] = field(TR("Seconds"), std::to_string(cfg().usb_timeout), 3);
        lv_textarea_set_accepted_chars(fields_[0], "0123456789");
        lv_group_focus_obj(fields_[0]);
        on_save_ = [this] {
            unsigned value = 0;
            if (!usbconfig::number(fieldText(0), 0, 120, value)) {
                shell::toast(TR("Selection timeout"), TR("Choose 1 to 120 seconds or 0 to wait for your choice."));
                return false;
            }
            if (value && !cfg().usb_timeout && cfg().usb_default != UsbMode::ChargeOnly) {
                confirmUsbData(cfg().usb_default, [this, value] {
                    if (!shell::ownerUnlocked() || !isOpen() || top().kind != kUsbTimeout) return;
                    cfg().usb_timeout = uint8_t(value);
                    changed();
                    onBack();
                });
                return false;
            }
            cfg().usb_timeout = uint8_t(value);
            return true;
        };
    }

    static const char* usbProtection(UsbAuth auth) {
        return auth == UsbAuth::Password ? TR("USB password") :
               auth == UsbAuth::Passcode ? TR("Use passcode") : TR("No password");
    }

    void buildUsbAccess(lv_obj_t* pg, UsbAuth auth) {
        beginEdit(pg, TR("File access"));
        w::label(body_, usbProtection(auth), theme::kFontEmphasis);
        const bool current = cfg().usb_auth != UsbAuth::None;
        unsigned n = 0;
        if (current) fields_[n++] = field(TR("Device passcode"), "", security::kLimitLength, true);
        if (auth == UsbAuth::Password) {
            fields_[n++] = field(TR("New password (6+)"), "", security::kLimitLength, true);
            fields_[n++] = field(TR("Repeat password"), "", security::kLimitLength, true);
        } else if (auth == UsbAuth::None) {
            w::label(body_, TR("Any connected computer can change files when storage starts."), theme::kFontSmall);
        } else {
            w::label(body_, TR("Enter your device passcode each time you share files."), theme::kFontSmall);
        }
        for (auto* f : fields_) if (f) lv_obj_add_flag(f, LV_OBJ_FLAG_USER_2);
        if (fields_[0]) lv_group_focus_obj(fields_[0]);
        on_save_ = [this,current,auth] {
            if (!shell::ownerUnlocked() || !isOpen() || top().kind != kUsbAccess) return false;
            auto pin = current ? fieldText(0) : std::string{};
            auto proposed = fieldText(current ? 1 : 0), repeat = fieldText(current ? 2 : 1);
            for (auto* f : fields_) if (f) lv_textarea_set_text(f, "");
            auto& be = shell::backend();
            const bool valid = auth != UsbAuth::Password ||
                               (proposed == repeat && security::validPasscode(proposed));
            const bool allowed = valid && (current ? be.unlock(pin) : cfg().usb_auth == UsbAuth::None);
            const bool ok = allowed && be.usbSetAccess(auth,proposed);
            for (auto* value : {&pin, &proposed, &repeat}) {
                volatile char* bytes = value->empty() ? nullptr : &(*value)[0];
                for (size_t i = 0; i < value->size(); ++i) bytes[i] = 0;
            }
            if (!ok) {
                shell::toast(TR("Not saved"), !valid ? TR("Repeat the same password of 6 to 64 characters.") :
                             !allowed ? TR("Code not accepted.") : TR("Try again"));
                if (fields_[0]) lv_group_focus_obj(fields_[0]);
                return false;
            }
            cfg().usb_auth = auth;
            return true;
        };
    }

    void usbAccess(UsbAuth auth) {
        if (cfg().usb_auth == auth && auth != UsbAuth::Password) return;
        if (auth == UsbAuth::Passcode && shell::backend().passcodeState() != PasscodeState::Enrolled) {
            w::notice(TR("File access"), TR("Set passcode"));
            return;
        }
        push(kUsbAccess, uint32_t(auth));
    }

    void buildUsb(lv_obj_t* pg){
        using P=usbconfig::Phase;beginPage(pg, "USB");
        auto p=usb_phase_;
        if(p==P::Idle||p==P::Invalid||p==P::Expired||p==P::Applied){
            if(p==P::Invalid)w::label(body_,TR("Invalid configuration. No changes made."));
            if(p==P::Expired)w::label(body_,TR("Session expired. No changes made."));
            if(p==P::Applied)w::label(body_,TR("Configuration apply requested."));
            if (shell::backend().usbShareStatus()!=Share::Off)
                info(body_, TR("Current mode"), usbCurrentMode());
            else option(body_, TR("Current mode"), usbCurrentMode(), shell::usbOptions);
            option(body_, TR("Default mode"), usbModeLabel(cfg().usb_default), [] {
                w::choose(TR("Default mode"), {
                    {TR("Charge only"), [] { setUsbDefault(UsbMode::ChargeOnly); }},
                    {TR("Serial"), [] { setUsbDefault(UsbMode::SerialPort); }},
                    {TR("Storage"), [] { setUsbDefault(UsbMode::Storage); }}
                });
            });
            option(body_, TR("Selection timeout"), cfg().usb_timeout ? std::to_string(cfg().usb_timeout) + " s" :
                   TR("No timeout"), [this] { push(kUsbTimeout); });
            option(body_, TR("File access"), usbProtection(cfg().usb_auth), [this] {
                w::choose(TR("File access"), {
                    {TR("Use passcode"), [this] { usbAccess(UsbAuth::Passcode); }},
                    {TR("USB password"), [this] { usbAccess(UsbAuth::Password); }},
                    {TR("No password"), [this] { usbAccess(UsbAuth::None); }}
                });
            });
            tetheringOption();
            if (shell::backend().usbShareStatus()!=Share::Off) {
                note(body_, TR("Stop sharing and restart to change USB mode."));
                return;
            }
            sectionTitle(TR("Configure from computer"));
            w::button(w::buttonRow(body_), TR("Start"), [this] {
                if (shell::model().status.usb_mode != UsbMode::SerialPort) {
                    w::notice(TR("Configure from computer"), TR("Set the USB mode to Serial, then tap Start."));
                    return;
                }
                w::confirm(TR("Configure from computer"), TR("Allow configuration for two minutes?"), TR("Yes"), [this] {
                    if (!shell::ownerUnlocked() || !isOpen() || top().kind != kUsb) return;
                    if (shell::model().status.usb_mode == UsbMode::SerialPort && shell::backend().usbConfigStart()) {
                        usb_phase_ = P::Listening;
                        invalidate();
                    } else shell::toast(TR("USB unavailable"), TR("Try again"));
                }, TR("No"));
            });
            return;
        }
        if(p==P::Listening)w::label(body_,TR("Waiting for configuration over USB…"));
        else if(p==P::Review){
            sectionTitle(TR("Review received configuration"));
            if(auto* data=shell::backend().usbConfigData())for(const auto& f:data->fields){
                w::label(body_,usbconfig::Session::label(f.first),theme::kFontEmphasis);
                w::label(body_,usbconfig::Session::preview(f.first,f.second),theme::kFontBody);
            }
            w::button(w::buttonRow(body_),TR("Apply"),[this]{if(shell::backend().usbConfigApply())usb_phase_=P::Applied;else usb_phase_=shell::backend().usbConfigTick();invalidate();},true);
        }
        w::button(w::buttonRow(body_),TR("Cancel"),[this]{shell::backend().usbConfigStop();usb_phase_=P::Idle;invalidate();});
    }
    void buildAdvanced(lv_obj_t* pg) {
        beginPage(pg, TR("Security"));
        const Settings& s = cfg();
        sectionTitle(TR("Access codes (IFAC)"));
        note(body_,
             TR("These must match your Reticulum network. A wrong value silently cuts jacceOS off from it: change them "
             "only with the network's settings at hand."));
        option(body_, "LoRa", s.lora_ifac.on() ? TR("On") : TR("Off"), [this] { push(kIfac, 0); });
        option(body_, TR("TCP transport"), s.hub_ifac.on() ? TR("On") : TR("Off"), [this] { push(kIfac, 1); });
        sectionTitle(TR("Stamps and ratchets"));
        toggleOption(TR("Require stamps"), &Settings::stamps_enforced);
        note(body_, TR("On: announces and path requests without a valid RNS 1.6 stamp are dropped. jacceOS's own are "
                    "always stamped."));
        toggleOption(TR("Require ratchets"), &Settings::ratchets_enforced);
        note(body_, TR("On: messages to you that were not encrypted to a ratchet key are refused (forward secrecy). "
                    "Messages over a link are not affected."));
    }

    void buildGravity(lv_obj_t* pg) {
        beginEdit(pg, TR("Routing"));
        sectionTitle(TR("Gravity"));
        lv_obj_set_style_pad_all(body_, 4, 0);
        lv_obj_set_style_pad_row(body_, 3, 0);
        const char* labels[] = {"LoRa", TR("TCP via Wi-Fi"), TR("TCP via LTE")};
        const int32_t values[] = {cfg().gravity_lora, cfg().gravity_wifi, cfg().gravity_lte};
        for (int i = 0; i < 3; ++i) {
            w::label(body_, labels[i], theme::kFontSmall);
            // Leave room for one excess digit so overflow is rejected instead of truncated.
            fields_[i] = field(labels[i], std::to_string(values[i]), 12);
            lv_textarea_set_accepted_chars(fields_[i], "+-0123456789");
        }
        w::button(w::buttonRow(body_), TR("Reset all to 0"), [this] {
            for (int i = 0; i < 3; ++i) lv_textarea_set_text(fields_[i], "0");
        });
        lv_group_focus_obj(fields_[0]);
        on_save_ = [this] {
            int32_t values[3];
            for (int i = 0; i < 3; ++i) {
                const auto input = fieldText(i);
                char* end = nullptr;
                const auto n = std::strtoll(input.c_str(), &end, 10);
                if (input.size() > 11 || end == input.c_str() || *end || n < INT32_MIN || n > INT32_MAX) {
                    lv_group_focus_obj(fields_[i]);
                    lv_obj_scroll_to_view(fields_[i], LV_ANIM_OFF);
                    w::notice(TR("Invalid gravity"), TR("Enter a whole number from -2147483648 to 2147483647."));
                    return false;
                }
                values[i] = int32_t(n);
            }
            auto& s = cfg();
            s.gravity_lora = values[0];
            s.gravity_wifi = values[1];
            s.gravity_lte = values[2];
            return true;
        };
    }

    void buildIfac(lv_obj_t* pg, uint32_t which) {
        Ifac& ifac = which == 0 ? cfg().lora_ifac : cfg().hub_ifac;
        beginEdit(pg, which == 0 ? TR("LoRa access code") : TR("Hub access code"));
        lv_obj_set_style_pad_all(body_, 4, 0);
        w::label(body_, TR("Network name"), theme::kFontSmall);
        fields_[0] = field("network_name", ifac.network, 64);
        w::label(body_, TR("Passphrase"), theme::kFontSmall);
        fields_[1] = field(TR("passphrase"), ifac.passphrase, 64, true);
        note(body_,
             TR("As network_name and passphrase in the interface's Reticulum config. Both empty: no access code. Every "
             "node on this interface must use the same values."));
        if (ifac.on())
            w::button(w::buttonRow(body_), TR("Remove access code"), [this, which] {
                (which == 0 ? cfg().lora_ifac : cfg().hub_ifac) = Ifac{};
                fields_[0] = fields_[1] = fields_[2] = nullptr;
                changed();
                onBack();
            });
        lv_group_focus_obj(fields_[0]);
        on_save_ = [this, which] {
            Ifac& f = which == 0 ? cfg().lora_ifac : cfg().hub_ifac;
            f.network = fieldText(0);
            f.passphrase = fieldText(1);
            return true;
        };
    }

    void buildKeys(lv_obj_t* pg) {
        w::header(pg, TR("Keyboard & buttons"),"?",[this]{push(kKeyHelp);});
        body_ = w::scrollBody(pg);
        toggleOption(TR("Keyboard light"), &Settings::kbd_backlight);
        toggleOption(TR("Show shortcuts"), &Settings::show_shortcuts);
        static constexpr PresetMenu side{
            "Side button", [](unsigned v) { cfg().side_action = v; },
            {{"Lock / PIN", 0}, {"Home / apps", 1}, {"None", 2}}};
        preset(TR("Side button"), side.items[cfg().side_action <= 2 ? cfg().side_action : 0].label.text(), side);
        const char* kNames[3] = {TR("Left (heart)"), TR("Centre (circle)"), TR("Right (send)")};
        for (int i = 0; i < 3; ++i) {
            // kNames points into static translation storage. The picker copies
            // each action when building its rows.
            option(body_, kNames[i], keyActionText(cfg().touch_keys[i]), [i, title = kNames[i]] {
                w::Choice choices[kKeyActionCount];
                for (uint8_t a = 0; a < kKeyActionCount; ++a) {
                    choices[a] = {keyActionText(KeyAction(a)), [i, a] {
                        cfg().touch_keys[i] = KeyAction(a);
                        changed();
                    }};
                }
                w::choose(title, choices, kKeyActionCount);
            });
        }
        option(body_, TR("Restore defaults"), "", [] {
            cfg().side_action=0;cfg().touch_feedback=true;
            cfg().touch_keys[0] = KeyAction::Back;
            cfg().touch_keys[1] = KeyAction::Home;
            cfg().touch_keys[2] = KeyAction::Action;
            changed();
        });
    }

    void buildKeyHelp(lv_obj_t* pg) {
        beginPage(pg, TR("Key help"));
        sectionTitle(TR("Programmable BOOT"));
        w::label(body_,TR("BOOT uses your chosen action when unlocked. On the lock screen it toggles sleep. It closes the PIN pad if open. Press five times quickly for SOS."),theme::kFontBody);
        sectionTitle(TR("Hardware power (QON)"));
        w::label(body_,TR("Charger power-on control. Not connected to a readable ESP32 input."),theme::kFontBody);
        sectionTitle(TR("Hardware RESET (RST)"));
        w::label(body_,TR("Resets the processor. Not programmable; holding BOOT while resetting enters download mode."),theme::kFontBody);
        sectionTitle(TR("Touch and keyboard"));
        w::label(body_,TR("Three touch shortcuts are configurable. Key feedback applies to keyboard, touch and side presses, not notification alerts."),theme::kFontBody);
    }
    void buildEmergency(lv_obj_t* pg) {
        beginPage(pg, TR("Emergency & SOS"));
        link(body_,TR("Emergency contact"),cfg().emergency_contact.empty()?TR("Not set"):cfg().emergency_contact,kEmergencyNumber);
        link(body_,TR("LXMF recipient"),cfg().emergency_lxmf.empty()?TR("Not set"):TR("Configured"),kEmergencyLxmf);
        link(body_, TR("Fall detection"), onOff(cfg().fall_detection), kFallAlerts);
        note(body_,TR("Five quick presses of BOOT open three sliders. An explicit full swipe is required. The contact number is not shown on the locked screen. A confirmed call can temporarily enable the modem even in radio silence. The contact needs a registered cellular network; 112 may work with limited service. Never test a real emergency call."));
    }

    void fallDetectionOption() {
        option(body_, TR("Fall detection"), onOff(cfg().fall_detection), toggleFallDetection);
    }

    void buildFallAlerts(lv_obj_t* pg) {
        beginPage(pg,TR("Fall detection"));
        displayed_result_ = shell::model().motion.result;
        if(!displayed_result_.empty())w::label(body_,TR(displayed_result_.c_str()),theme::kFontSmall);
        fallDetectionOption();
        toggleOption(TR("Send SMS"), &Settings::fall_sms);
        toggleOption(TR("Send LXMF"), &Settings::fall_lxmf);
    }
    void buildEmergencyLxmf(lv_obj_t* pg) {
        beginEdit(pg, TR("LXMF recipient"));
        fields_[0]=field(TR("32 hex destination"),cfg().emergency_lxmf,32);
        lv_textarea_set_accepted_chars(fields_[0],"0123456789abcdefABCDEF");
        w::button(w::buttonRow(body_),TR("Choose LXMF contact"),[this]{
            std::vector<std::pair<std::string,w::Fn>> choices;
            for(const auto& c:shell::model().contacts)if(motion::validLxmf(c.lxmf))choices.push_back({c.name,[this,a=c.lxmf]{lv_textarea_set_text(fields_[0],a.c_str());}});
            if(choices.empty())shell::toast(TR("No LXMF contacts"),TR("Enter destination hash instead."));else w::choose(TR("LXMF recipient"),choices);
        });
        on_save_=[this]{auto h=fieldText(0);if(!h.empty()&&!motion::validLxmf(h)){shell::toast(TR("Invalid hash"),TR("Enter 32 hexadecimal characters."));return false;}for(auto& c:h)c=char(std::tolower((unsigned char)c));cfg().emergency_lxmf=h;return true;};
    }
    void buildEmergencyNumber(lv_obj_t* pg) {
        beginEdit(pg, TR("Emergency contact"));
        fields_[0]=field(TR("Phone number"),cfg().emergency_contact,16);
        lv_textarea_set_accepted_chars(fields_[0],"+0123456789");
        w::button(w::buttonRow(body_),TR("Choose contact"),[this]{
            std::vector<std::pair<std::string,w::Fn>> choices;
            for(const auto& c:shell::model().contacts) {
                std::string n;
                for(char ch:c.phone)if(ch!=' '&&ch!='-'&&ch!='('&&ch!=')'&&ch!='.')n+=ch;
                if(net::validEmergencyContact(n))choices.push_back({c.name,[this,n]{lv_textarea_set_text(fields_[0],n.c_str());}});
            }
            if(choices.empty())shell::toast(TR("No phone contacts"),TR("Enter an emergency number instead."));
            else w::choose(TR("Emergency contact"),choices);
        });
        w::button(w::buttonRow(body_),TR("Clear number"),[this]{lv_textarea_set_text(fields_[0],"");});
        on_save_=[this]{auto n=fieldText(0);if(!n.empty()&&!net::validEmergencyContact(n)){shell::toast(TR("Invalid number"),TR("Use 6-15 digits, optional leading +."));return false;}cfg().emergency_contact=n;return true;};
    }

    #include "CallOptions.inc"
    void microphoneOption() {
        voicechoice::input(body_,[this]{invalidate();});
        w::valueRow(body_,voicechoice::label(4),voicechoice::label(cfg().voice_destination),[this]{
            voicechoice::select(true,[this](unsigned i){cfg().voice_destination=i;changed();invalidate();});
        });
        option(body_, TR("Voice-note microphone"), onOff(cfg().mic), [] {
            cfg().mic = !cfg().mic;
            if (!cfg().mic) shell::backend().stopMemo(false);
            changed();
        });
    }

    void buildVoiceNotes(lv_obj_t* pg) {
        beginPage(pg,TR("Microphone & voice notes"));
        microphoneOption();
        note(body_, TR("Blocks new voice-note recordings; this is not a hardware microphone disconnect. The call microphone belongs to the modem."));
    }

    unsigned event_=0;
    std::string alert_hub_,alert_room_;
    const notify::Profile& currentProfile(){return shell::backend().notificationProfiles().get(static_cast<notify::Event>(event_),alert_hub_,alert_room_);}
    bool commitProfile(const notify::Profile& profile){
        if(!profile.valid())return false;
        auto& all=shell::backend().notificationProfiles();
        if(alert_room_.empty()){
            auto old=all.events[event_];all.events[event_]=profile;
            if(shell::backend().saveNotifications(all)){invalidate();return true;}all.events[event_]=old;
        }else{

            int slot=-1;
            for(unsigned i=0;i<all.rooms.size();++i){auto& r=all.rooms[i];if(alert_hub_==r.hub&&alert_room_==r.name){slot=int(i);break;}if(!r.hub[0]&&slot<0)slot=int(i);}
            if(slot>=0){auto old=all.rooms[slot];if(all.setRoom(alert_hub_,alert_room_,profile)){
                if(shell::backend().saveNotifications(all)){invalidate();return true;}all.rooms[slot]=old;
            }}
        }
        shell::toast(TR("Cannot save notification"),TR("Storage full or unavailable."));return false;
    }
    void openProfile(unsigned e,const std::string& hub={},const std::string& room={}){
        event_=e;alert_hub_=hub;alert_room_=room;push(kNotificationProfile);
    }
    void buildNotifications(lv_obj_t* pg) {
        beginPage(pg,TR("Notifications"));
        link(body_,TR("Sounds & haptics"),alertMode((cfg().mute_audio?0:1)|(cfg().vibration_on?2:0)),kSounds);
        link(body_,TR("Banners & previews"),previewText(cfg().lock_preview),kPreviews);
        sectionTitle(TR("Notification sources"));
        link(body_,TR("Calls"),"",kNotificationCalls);
        link(body_,TR("Messages"),"",kNotificationEvents);
        link(body_,TR("RRC channels"),"",kNotificationRooms);
        link(body_,TR("System alerts"),"",kNotificationDevice);
        sectionTitle(TR("Safety"));
        link(body_,TR("Emergency & SOS"),"",kEmergency);
    }
    void buildPreviews(lv_obj_t* pg) {
        beginPage(pg,TR("Banners & previews"));
        toggleOption(TR("Message banners"), &Settings::banners);
        static constexpr PresetMenu preview{
            "Show on both screens", [](unsigned v) { cfg().lock_preview = LockPreview(v); },
            {{"No message icons", unsigned(LockPreview::Hidden)}, {"Counts", unsigned(LockPreview::Count)},
             {"Counts and newest text", unsigned(LockPreview::Full)}}};
        preset(TR("Home & lock screen"), previewText(cfg().lock_preview), preview);
        note(body_, TR("E-paper retains the last image even after power-off. Use counts or hide previews for privacy."));
    }
    void buildNotificationList(lv_obj_t* pg,int page) {
        using E=notify::Event;
        beginPage(pg,page==kNotificationCalls?TR("Calls"):page==kNotificationEvents?TR("Messages"):TR("System alerts"));
        auto add=[this](E event) {
            const unsigned i=unsigned(event);
            const auto& profile=shell::backend().notificationProfiles().events[i];
            w::row(body_,alertName(i),alertMode(profile.mode),LV_SYMBOL_RIGHT,[this,i]{openProfile(i);});
        };
        if(page==kNotificationCalls) {add(E::IncomingCall);add(E::MissedCall);}
        else if(page==kNotificationEvents) {add(E::Sms);add(E::Lxmf);add(E::Bluetooth);add(E::DeliveryFailed);}
        else {add(E::LowBattery);add(E::Charging);add(E::PublicWarning);add(E::Fall);}
    }
    void buildNotificationRooms(lv_obj_t* pg){
        beginPage(pg, TR("RRC channels"));
        w::row(body_,TR("Default"),alertMode(shell::backend().notificationProfiles().get(notify::Event::Rrc).mode),
               LV_SYMBOL_RIGHT,[this]{openProfile(unsigned(notify::Event::Rrc));});
        const auto& r=shell::model().rrc;
        for(auto& room:r.rooms)if(notify::validRoomKey(r.hub.c_str(),room.name.c_str()))
            w::row(body_,room.name,room.muted?TR("Muted in RRC Chat"):alertMode(shell::backend().notificationProfiles().get(notify::Event::Rrc,r.hub,room.name).mode),LV_SYMBOL_RIGHT,[this,h=r.hub,n=room.name]{openProfile(unsigned(notify::Event::Rrc),h,n);});
        for(auto& room:shell::backend().notificationProfiles().rooms)if(room.hub[0]&&(r.hub!=room.hub||!r.room(room.name)))
            w::row(body_,room.name,std::string(room.hub).substr(0,8),LV_SYMBOL_RIGHT,[this,h=std::string(room.hub),n=std::string(room.name)]{openProfile(unsigned(notify::Event::Rrc),h,n);});
        note(body_,TR("Join a channel to personalize it. Existing overrides stay saved."));
    }
    void choosePreset(bool vib){
        std::vector<std::pair<std::string,w::Fn>> choices;
        for(unsigned i=0;i<notify::count;++i)choices.emplace_back(alertName(i),[this,vib,i]{auto p=currentProfile();if(vib){p.vibe=i;p.pattern[0]=0;}else{p.source=notify::Source::Builtin;p.preset=i;}commitProfile(p);});
        w::choose(vib?TR("Vibration pattern"):TR("Ringtone"),choices);
    }
    void buildNotificationProfile(lv_obj_t* pg){
        w::header(pg,alert_room_.empty()?alertName(event_):alert_room_.c_str(),TR("Test"),[this]{shell::backend().previewAlert(currentProfile(),static_cast<notify::Event>(event_));});
        body_=w::scrollBody(pg);auto p=currentProfile();
        const auto& rrc = shell::model().rrc;
        const auto* room = alert_hub_ == rrc.hub ? rrc.room(alert_room_) : nullptr;
        if (room && room->muted) w::label(body_,TR("Muted in RRC Chat"),theme::kFontSmall);
        option(body_,TR("Alert mode"),alertMode(p.mode),[this]{
            std::vector<std::pair<std::string,w::Fn>> choices;
            for(unsigned i=0;i<4;i++)choices.emplace_back(alertMode(i),[this,i]{auto p=currentProfile();p.mode=i;commitProfile(p);});
            w::choose(TR("Alert mode"),choices);
        });
        link(body_,TR("Melody composer"),p.source==notify::Source::Composer?TR("Custom melody"):p.source==notify::Source::Wav?p.file:alertName(p.preset),kComposeTone);
        w::row(body_,TR("Select ringtone"),"",LV_SYMBOL_RIGHT,[this]{choosePreset(false);});
        w::row(body_,TR("Select WAV from SD"),"",LV_SYMBOL_RIGHT,[this]{
            auto files=shell::backend().ringtoneFiles();if(files.empty()){shell::toast(TR("No WAV files"),TR("Put PCM WAV files in /jacce/ringtones."));return;}
            std::vector<std::pair<std::string,w::Fn>> choices;
            for(auto& f:files)choices.emplace_back(f,[this,f]{auto p=currentProfile();std::strcpy(p.file,f.c_str());p.source=notify::Source::Wav;commitProfile(p);});
            w::choose(TR("Select WAV from SD"),choices);
        });
        link(body_,TR("Vibration composer"),p.pattern[0]?TR("Custom pattern"):alertName(p.vibe),kComposeBuzz);
        w::row(body_,TR("Select vibration"),"",LV_SYMBOL_RIGHT,[this]{choosePreset(true);});
        if(!alert_room_.empty())w::row(body_,TR("Use channel default"),"",LV_SYMBOL_RIGHT,[this]{
            auto& all=shell::backend().notificationProfiles();
            for(auto& r:all.rooms)if(alert_hub_==r.hub&&alert_room_==r.name){auto old=r;r={};if(!shell::backend().saveNotifications(all)){r=old;shell::toast(TR("Cannot save notification"),TR("Storage full or unavailable."));}invalidate();break;}
        });
    }
    // PagedApp destroys the old page and its widget callbacks before build().
    // Keep a single owner of the editor controls for that same lifetime. Touch
    // and keyboard events share all transformations, limits and previews.
    struct Composer {
        bool vibration = false;
        unsigned pulse = 2;
        unsigned octave = 4, bpm = 120, divisor = 8;
        bool sharp = false, dotted = false;
        lv_obj_t *octaveButton{}, *durationButton{}, *sharpButton{}, *tempoButton{}, *dotButton{};
        static constexpr unsigned pulses[] = {100, 150, 250, 400, 600, 1000, 1500};

        void labels() const {
            auto set = [](lv_obj_t* button, const char* text) {
                lv_label_set_text(lv_obj_get_child(button, 0), text);
            };
            if (vibration) {
                set(durationButton, (std::to_string(pulses[pulse]) + " ms").c_str());
                return;
            }
            set(octaveButton, std::to_string(octave).c_str());
            set(durationButton, ("1/" + std::to_string(divisor)).c_str());
            set(sharpButton, sharp ? "#+" : "#");
            set(tempoButton, std::to_string(bpm).c_str());
            set(dotButton, dotted ? ".+" : ".");
        }
    };
    std::unique_ptr<Composer> composer_;

    static void patternLimit() {
        shell::toast(TR("Invalid pattern"), TR("Up to 24 entries and 8 seconds."));
    }

    // Only rescale a complete, valid tune. A partially typed one is preserved.
    void advanceTempo() {
        auto& c = *composer_;
        const unsigned next = c.bpm >= 180 ? 80 : c.bpm + 20;
        auto v = fieldText(0);
        notify::Melody parsed;
        if (notify::melody(v.c_str(), parsed)) {
            std::string edited;
            size_t at = 0;
            for (unsigned i = 0; i < parsed.size; ++i) {
                while (v[at] == ' ') ++at;
                const auto slash = v.find('/', at);
                if (i) edited += ' ';
                edited.append(v, at, slash - at + 1);
                const unsigned ms = parsed.notes[i].ms;
                edited += std::to_string(std::clamp(ms * c.bpm / next, 40u, 1500u));
                at = v.find(' ', slash);
            }
            if (edited.size() > 144 || !notify::melody(edited.c_str(), parsed)) {
                patternLimit();
                return;
            }
            lv_textarea_set_text(fields_[0], edited.c_str());
        }
        c.bpm = next;
        c.labels();
    }

    bool appendPattern(std::string& value, const std::string& item) {
        const bool vib = composer_->vibration;
        if (!value.empty()) value += vib ? ',' : ' ';
        value += item;
        notify::Vibration buzz;
        notify::Melody tune;
        if (value.size() > (vib ? 96u : 144u) ||
            !(vib ? notify::vibration(value.c_str(), buzz) : notify::melody(value.c_str(), tune))) {
            patternLimit();
            return false;
        }
        lv_textarea_set_text(fields_[0], value.c_str());
        return true;
    }

    void addPulse(bool pulse) {
        auto v = fieldText(0);
        const auto n = v.empty() ? 0 : 1 + std::count(v.begin(), v.end(), ',');
        if (pulse != (n % 2 == 0)) {
            shell::toast(TR("Alternate pulse and pause"), TR("Start with a pulse."));
            return;
        }
        const auto ms = std::to_string(Composer::pulses[composer_->pulse]);
        if (!appendPattern(v, ms) || !pulse) return;
        auto p = currentProfile();
        p.mode = 2;
        std::snprintf(p.pattern, sizeof p.pattern, "%s", ms.c_str());
        shell::backend().previewAlert(p, static_cast<notify::Event>(event_));
    }

    void addNote(char pitch) {
        const auto& c = *composer_;
        std::string note(1, pitch);
        if (pitch != 'R') {
            if (c.sharp && pitch != 'E' && pitch != 'B') note += '#';
            note += std::to_string(c.octave);
        }
        unsigned ms = 240000 / (c.bpm * c.divisor);
        if (c.dotted) ms = ms * 3 / 2;
        note += '/';
        note += std::to_string(std::clamp(ms, 60u, 1500u));
        auto v = fieldText(0);
        if (!appendPattern(v, note) || pitch == 'R') return;
        auto p = currentProfile();
        p.mode = 1;
        p.source = notify::Source::Composer;
        std::snprintf(p.tune, sizeof p.tune, "%s", note.c_str());
        shell::backend().previewAlert(p, static_cast<notify::Event>(event_));
    }

    bool composerKey(uint32_t key) {
        auto& c = *composer_;
        if (c.vibration) {
            if (key == '0' || key == '1') {
                addPulse(key == '1');
                return true;
            }
            if (key == '8') {
                if (c.pulse) --c.pulse;
            } else if (key == '9') {
                if (c.pulse + 1 < std::size(Composer::pulses)) ++c.pulse;
            } else return false;
        } else if (key >= '0' && key <= '7') {
            addNote(key == '0' ? 'R' : "CDEFGAB"[key - '1']);
            return true;
        } else if (key == '8') c.divisor = std::min(32u, c.divisor * 2);
        else if (key == '9') c.divisor = std::max(2u, c.divisor / 2);
        else if (key == '*') c.octave = c.octave == 6 ? 3 : c.octave + 1;
        else if (key == '#') c.sharp = !c.sharp;
        else if (key == '.') c.dotted = !c.dotted;
        else return false;
        c.labels();
        return true;
    }

    bool composerProfile(notify::Profile& p) {
        const auto value = fieldText(0);
        p = currentProfile();
        if (composer_->vibration) {
            notify::Vibration buzz;
            if (value.size() >= sizeof p.pattern || !notify::vibration(value.c_str(), buzz)) return false;
            std::strcpy(p.pattern, value.c_str());
        } else {
            notify::Melody tune;
            if (value.size() >= sizeof p.tune || !notify::melody(value.c_str(), tune)) return false;
            std::strcpy(p.tune, value.c_str());
            p.source = notify::Source::Composer;
        }
        return true;
    }

    void buildComposer(lv_obj_t* pg, bool vib) {
        beginEdit(pg, vib ? TR("Vibration composer") : TR("Melody composer"));
        auto p = currentProfile();
        fields_[0] = field(vib ? TR("Pulse,pause,pulse") : TR("Note/duration"),
                           vib ? (p.pattern[0] ? p.pattern : notify::buzz(p.vibe))
                               : (p.tune[0] ? p.tune : notify::builtin(p.preset)), vib ? 96 : 144);
        lv_textarea_set_accepted_chars(fields_[0], vib ? "0123456789," : "ABCDEFG R#0123456789/");
        composer_ = std::make_unique<Composer>();
        auto& c = *composer_;
        c.vibration = vib;
        auto key = [this](lv_obj_t* row, const char* label, char k) {
            return w::button(row, label, [this, k] { composerKey(k); });
        };
        auto* options = w::buttonRow(body_);
        if (vib) {
            c.durationButton = key(options, "250 ms", '9');
            key(options, "-", '8');
            key(options, "+", '9');
            auto* keys = w::buttonRow(body_);
            key(keys, TR("Pulse"), '1');
            key(keys, TR("Pause"), '0');
        } else {
            c.octaveButton = key(options, "4", '*');
            c.durationButton = w::button(options, "1/8", [this] {
                auto& c = *composer_;
                // The touch button cycles. Keyboard changes stop at each end.
                c.divisor = c.divisor == 32 ? 2 : c.divisor * 2;
                c.labels();
            });
            c.sharpButton = key(options, "#", '#');
            c.tempoButton = w::button(options, "120", [this] { advanceTempo(); });
            c.dotButton = key(options, ".", '.');
            auto* first = w::buttonRow(body_);
            auto* second = w::buttonRow(body_);
            for (unsigned i = 0; i < 8; ++i) {
                const char pitch[] = {i == 7 ? 'R' : "CDEFGAB"[i], 0};
                key(i < 4 ? first : second, pitch, i == 7 ? '0' : char('1' + i));
            }
        }
        auto* actions = w::buttonRow(body_);
        w::button(actions, TR("Clear"), [this] { lv_textarea_set_text(fields_[0], ""); });
        w::button(actions, TR("Undo"), [this] {
            auto v = fieldText(0);
            const auto pos = v.find_last_of(composer_->vibration ? ',' : ' ');
            v.resize(pos == std::string::npos ? 0 : pos);
            lv_textarea_set_text(fields_[0], v.c_str());
        });
        w::button(actions, TR("Test"), [this] {
            notify::Profile p;
            if (composerProfile(p)) {
                p.mode = composer_->vibration ? 2 : 1;
                shell::backend().previewAlert(p, static_cast<notify::Event>(event_));
            } else shell::toast(TR("Invalid pattern"), TR("Check the format."));
        });
        on_save_ = [this] {
            notify::Profile p;
            if (!composerProfile(p)) {
                shell::toast(TR("Invalid pattern"), TR("Check the format."));
                return false;
            }
            return commitProfile(p);
        };
        if (!vib) note(body_, TR("1–7 notes · 0 rest · 8/9 length · * octave · # sharp · . dotted · BPM"));
        note(body_, vib ? TR("Alternating pulse and pause in milliseconds, 60–1500 each. Up to 8 seconds.")
                        : TR("Notes A–G, optional #, octave 3–6, slash then milliseconds. R is a rest. Up to 8 seconds."));
    }

    void buildBackup(lv_obj_t* pg) {
        beginPage(pg, TR("Backup & restore"));
        auto& be = shell::backend();
        backup_status_ = be.backupResult();
        modem_restore_ = shell::model().status.modem_restore;
        if (!shell::ownerUnlocked() || be.passcodeState() != PasscodeState::Enrolled) {
            w::label(body_, TR("Set a device PIN first."));
            return;
        }
        if (backup_status_ == BackupResult::ReadingModem) {
            w::label(body_, backupMessage(backup_status_), theme::kFontSmall);
            w::button(w::buttonRow(body_), TR("Cancel"), [] { shell::backend().cancelBackupRead(); });
            return;
        }
        if (backup_status_ != BackupResult::Idle)
            w::label(body_, backupMessage(backup_status_), theme::kFontEmphasis);
        if (backup_status_ == BackupResult::Pending) return;
        // The archive can be restored before the modem or original SIM is
        // available. Show only the outcome, never a SIM identifier or APN.
        switch (modem_restore_) {
            case ModemRestore::None: break;
            case ModemRestore::Waiting:
                link(body_, "SIM", TR("Waiting for the modem and the original SIM."), kSim);
                break;
            case ModemRestore::Applying:
                w::label(body_, TR("Applying modem profile…"), theme::kFontSmall);
                return;
            case ModemRestore::Applied:
                link(body_, TR("Diagnostics"), TR("Modem profile restored and verified."), kModemDiagnostics);
                break;
            case ModemRestore::Failed:
                link(body_, TR("Cellular"), TR("Modem profile not applied. Restart the modem with the original SIM to retry."), kLte);
                break;
            case ModemRestore::Unavailable:
                link(body_, TR("Diagnostics"), TR("This older backup has no modem profile."), kModemDiagnostics);
                break;
            case ModemRestore::Incomplete:
                link(body_, TR("Cellular"), TR("Insert the original SIM to read the modem profile before backup."), kLte);
                break;
            case ModemRestore::Mismatch:
                link(body_, TR("Diagnostics"), TR("Check IMS and network mode on the new modem."), kModemDiagnostics);
                break;
        }
        link(body_, TR("Create backup"), TR("Encrypted text file /jacce.txt"), kBackupCode);
        link(body_, TR("Restore backup"), TR("Replace data and the device passcode."), kBackupCode, 1);
    }

    void buildBackupCode(lv_obj_t* pg, bool restore) {
        w::header(pg, restore ? TR("Restore backup") : TR("Create backup"), TR("Next"), [this] { save_(); });
        body_ = w::scrollBody(pg);
        fields_[0] = field(TR("Current code"), "", security::kLimitLength, true);
        if (restore) fields_[1] = field(TR("Backup code"), "", security::kLimitLength, true);
        // The large monospaced font can crop a one-line translated prompt.
        // Fit both prompts together, leaving the masked input at full size.
        lv_obj_update_layout(body_);
        const auto* prompts = theme::kFontBody;
        for (auto* f : fields_) if (f) {
            lv_obj_add_flag(f, LV_OBJ_FLAG_USER_2);
            const char* text = lv_textarea_get_placeholder_text(f);
            if (lv_txt_get_width(text, std::strlen(text), prompts, 0, LV_TEXT_FLAG_NONE) > lv_obj_get_content_width(f))
                prompts = theme::fontFor(theme::selectedFontPack(), theme::FontRole::Body, 1);
        }
        for (auto* f : fields_) if (f)
            lv_obj_set_style_text_font(f, prompts, LV_PART_TEXTAREA_PLACEHOLDER);
        lv_group_focus_obj(fields_[0]);
        w::label(body_, restore ? TR("Enter both codes, even if they match.")
                                : TR("Keep this code. Changing it later will not update the backup."),
                 theme::kFontSmall);
    }

    // Widget callbacks may be copied, cancelled or discarded on lock. Share
    // one short-lived copy, never the PIN itself, between those callbacks.
    struct BackupCodes {
        std::string current, archive;
        ~BackupCodes() {
            for (auto* code : {&current, &archive}) {
                volatile char* bytes = code->data();
                for (size_t i = 0; i < code->size(); ++i) bytes[i] = 0;
            }
        }
    };

    void reviewBackup(bool restore) {
        if (!fields_[0] || !shell::ownerUnlocked() || w::modalOpen()) return;
        auto& be = shell::backend();
        auto codes = std::make_shared<BackupCodes>();
        codes->current = lv_textarea_get_text(fields_[0]);
        if (restore && fields_[1]) codes->archive = lv_textarea_get_text(fields_[1]);
        for (auto* f : fields_) if (f) lv_textarea_set_text(f, "");
        lv_group_focus_obj(fields_[0]);
        if (const auto wait = be.passcodeWaitMs()) {
            w::notice(TR("Backup & restore"), TR("Retry in ") + std::to_string((wait + 999)/1000) + " s.");
            return;
        }
        if (!security::validPasscode(codes->current) || (restore && !security::validPasscode(codes->archive))) {
            w::notice(TR("Backup & restore"), TR("Code not accepted."));
            return;
        }
        std::string warning = restore
            ? TR("Replace PIN, data,\n/.jacce051, /jacce, /Voice? Keep SD in.\nRestore automatic call recording rules. Same SIM for APN, IPv4/IPv6, IMS and network. Radio may restart.")
            : TR("Restart and replace /jacce.txt? Leave the SD inserted.");
        if (!restore && (!cfg().modemOn() || shell::model().status.modem == ModemState::Off)) {
            warning += '\n';
            warning += cfg().radio_silence
                ? TR("Radio silence keeps the modem off. Only verified settings can be saved.")
                : TR("The modem may turn on briefly and connect to the network. No calls will be made.");
        }
        w::confirm(restore ? TR("Restore backup") : TR("Create backup"), warning,
            TR("Restart"), [this, restore, codes] {
                if (!shell::ownerUnlocked() || std::strcmp(shell::currentAppId(), id()) ||
                    !isOpen() || top().kind != kBackupCode ||
                    (top().arg != 0) != restore) return;
                auto& backend = shell::backend();
                if (backend.passcodeState() != PasscodeState::Enrolled) return;
                const auto result = backend.requestBackup(restore, codes->current,
                                                           restore ? codes->archive : codes->current);
                if (result == BackupResult::Pending || result == BackupResult::ReadingModem || result == BackupResult::Saved ||
                    result == BackupResult::Restored) {
                    onBack();
                } else {
                    w::notice(TR("Backup & restore"), backupMessage(result));
                }
            }, TR("Cancel"));
    }

    void buildSecurity(lv_obj_t* pg) {
        beginPage(pg, TR("Security & privacy"));
        static constexpr PresetMenu lock{
            "Auto-lock after", [](unsigned v) { cfg().auto_lock_s = v; },
            {{"30 s", 30}, {"1 min", 60}, {"5 min", 300}}};
        preset(TR("Auto-lock"), autoLockText(cfg().auto_lock_s), lock);
        link(body_, TR("Change passcode"), TR("Current code required"), kPasscode);
        info(body_, TR("Phone journal encryption"), "AES-GCM");
        info(body_, TR("Flash encryption"), TR("Not active"));
        note(body_, TR("The passcode protects local UI access. New phone records on SD are encrypted; flash and other files are not. USB/JTAG and physical extraction are not blocked."));
        w::button(w::buttonRow(body_), TR(LV_SYMBOL_EYE_CLOSE " Lock now"), [] { shell::lock(); }, true);
    }
    void buildPasscode(lv_obj_t* pg) {
        beginEdit(pg, TR("Change passcode"));
        fields_[0] = field(TR("Current code"), "", security::kLimitLength, true);
        fields_[1] = field(TR("New code (6+)"), "", security::kLimitLength, true);
        fields_[2] = field(TR("Repeat new code"), "", security::kLimitLength, true);
        for (auto* f : {fields_[0],fields_[1],fields_[2]}) lv_obj_add_flag(f,LV_OBJ_FLAG_USER_2);
        on_save_ = [this] {
            std::string current = fieldText(0), proposed = fieldText(1), repeat = fieldText(2);
            for (auto* f : fields_) if (f) lv_textarea_set_text(f, "");
            bool matches = proposed == repeat && security::validPasscode(proposed);
            bool ok = matches && shell::requestPasscodeChange(current, proposed);
            for (auto* value : {&current, &proposed, &repeat}) {
                volatile char* bytes = value->empty() ? nullptr : &(*value)[0];
                for (size_t i = 0; i < value->size(); ++i) bytes[i] = 0;
            }
            if (!ok) {
                uint32_t wait = shell::backend().passcodeWaitMs();
                shell::toast(TR("Passcode unchanged"), wait ? TR("Retry in ") + std::to_string((wait + 999)/1000) + " s." : TR("Check current code and repeat the new one."));
            }
            return ok;
        };
        lv_group_focus_obj(fields_[0]);
    }

    static const char* wallpaperName(uint8_t n) {
        const char* names[]={TR("jacceOS"),TR("Radio dish"),TR("Cyberdeck")};
        return names[n<3?n:0];
    }
    void buildDisplay(lv_obj_t* pg) {
        beginPage(pg, TR("Display & text"));
        link(body_,TR("Font family"),theme::fontPackName(cfg().font_pack),kFonts);
        link(body_,TR("Text size"),theme::fontSizeName(cfg().font_size),kFontSizes);
        link(body_,TR("Wallpaper"),cfg().custom_wallpaper?
               (shell::backend().lockWallpaper()?TR("SD image"):TR("Unavailable")):wallpaperName(cfg().builtin_wallpaper),kWallpapers);
        static constexpr PresetMenu light{
            "Front light", [](unsigned v) { cfg().frontlight=uint8_t(v);shell::backend().setFrontlight(v); },
            {{"Off",0},{"Low",1},{"Medium",2},{"High",3}}};
        preset(TR("Front light"),light.items[cfg().frontlight&3].label.text(),light);
        option(body_,TR("Clean the screen"),"",[]{shell::requestFullRefresh();});

        for(uint32_t i=0;i<lv_obj_get_child_cnt(body_);++i) {
            auto* row=lv_obj_get_child(body_,i);
            lv_obj_set_style_min_height(row,34,0);
            lv_obj_set_style_pad_ver(row,3,0);
        }
        note(body_,TR("Clean the screen clears ghosting with a full refresh."));
    }
    void buildFontPicker(lv_obj_t* pg, bool sizes) {
        beginPage(pg, sizes ? TR("Text size") : TR("Font family"));
        const auto count = sizes ? theme::kFontSizeCount : theme::kFontPackCount;
        for (uint8_t i = 0; i < count; ++i) {
            auto* row = w::button(body_, "", [i, sizes] {
                shell::defer([i, sizes] {
                    if (sizes) cfg().font_size = i;
                    else cfg().font_pack = i;
                    changed();
                });
            });
            lv_obj_clean(row);
            lv_obj_set_size(row, LV_PCT(100), sizes ? 69 : 59);
            lv_obj_set_style_pad_all(row, 0, 0);
            lv_obj_set_style_radius(row, 0, 0);
            lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);

            auto* name = lv_label_create(row);
            lv_obj_remove_style_all(name);
            lv_obj_set_style_text_font(name, theme::kFontEmphasis, 0);
            lv_label_set_text(name, sizes ? theme::fontSizeName(i) : theme::fontPackName(i));
            lv_obj_set_pos(name, 7, sizes ? 4 : 3);

            auto* sample = lv_label_create(row);
            lv_obj_remove_style_all(sample);
            const auto* font = theme::fontFor(sizes ? cfg().font_pack : i, theme::FontRole::Body,
                                              sizes ? i : cfg().font_size);
            lv_obj_set_style_text_font(sample, font, 0);
            lv_label_set_text(sample, sizes ? "Aa  01IlO  LoRa" : "Aa 01IlO  LoRa");
            lv_obj_set_pos(sample, 7, sizes ? 34 : 30);
            if ((sizes ? cfg().font_size : cfg().font_pack) == i) {
                auto* tick = lv_label_create(row);
                lv_obj_remove_style_all(tick);
                lv_obj_set_style_text_font(tick, theme::kFontStatus, 0);
                lv_label_set_text(tick, LV_SYMBOL_OK);
                lv_obj_align(tick, LV_ALIGN_TOP_RIGHT, -7, sizes ? 5 : 4);
            }
        }
        if (sizes)
            note(body_, cfg().font_pack == 3 ?
                 TR("ProgCleanCo: Compact and Standard share the exact 7x13 body; Large doubles pixels. No synthetic bold.") :
                 TR("The status bar stays at standard size. Keyboard keys use the largest text that fits."));
    }
    void buildWallpapers(lv_obj_t* pg) {
        beginPage(pg, TR("Wallpaper"));
        const lv_img_dsc_t* thumbs[]={&img_jacce_house_thumb,
            &img_jacce_radio_dish_thumb,&img_jacce_cyberdeck_thumb};
        const char* labels[]={TR("jacceOS"),TR("Radio dish"),TR("Cyberdeck")};
        for(uint8_t i=0;i<3;++i) {
            auto* row=w::button(body_,"",[i]{
                shell::backend().clearLockWallpaper();cfg().custom_wallpaper=false;
                cfg().builtin_wallpaper=i;changed();
            });
            lv_obj_clean(row);lv_obj_set_size(row,LV_PCT(100),67);
            lv_obj_set_style_pad_all(row,0,0);
            lv_obj_set_style_radius(row,0,0);
            lv_obj_set_style_border_side(row,LV_BORDER_SIDE_BOTTOM,0);
            auto* image=lv_img_create(row);
            lv_img_set_src(image,thumbs[i]);lv_obj_set_pos(image,4,4);
            lv_obj_clear_flag(image,LV_OBJ_FLAG_CLICKABLE);
            auto* label=lv_label_create(row);lv_obj_remove_style_all(label);
            lv_obj_set_width(label,107);lv_label_set_long_mode(label,LV_LABEL_LONG_WRAP);
            lv_obj_set_style_text_font(label,theme::kFontBody,0);
            lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_LEFT,0);
            lv_label_set_text(label,labels[i]);lv_obj_set_pos(label,100,6);
            if(!cfg().custom_wallpaper && cfg().builtin_wallpaper==i) {
                auto* tick=lv_label_create(row);lv_obj_remove_style_all(tick);
                lv_obj_set_style_text_font(tick,theme::kFontSmall,0);
                lv_label_set_text(tick,LV_SYMBOL_OK);
                lv_obj_align(tick,LV_ALIGN_TOP_RIGHT,-4,4);
            }
        }
        auto* import=w::button(body_,TR("Import from SD"),[]{
            w::confirm(TR("Use SD wallpaper"),TR("The image at /jacce/lockscreen.bmp will be visible without your PIN. Use only a picture that may be public."),TR("Import"),[]{
                if(shell::backend().importLockWallpaper()) {
                    cfg().custom_wallpaper=true;changed();
                    shell::toast(TR("Wallpaper set"),TR("Lock the device to see it."));
                } else shell::toast(TR("Image not loaded"),TR("Use a 240 × 320, 1-bit BMP at /jacce/lockscreen.bmp."));
            });
        },cfg().custom_wallpaper);
        lv_obj_set_size(import,LV_PCT(100),39);
    }

    void buildAbout(lv_obj_t* pg) {
        beginPage(pg, TR("About"));
        link(body_,TR("Device name"),cfg().display_name,kName);
        const Model& m = shell::model();
        lv_obj_set_flex_align(body_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        auto line = [this](const std::string& text, const lv_font_t* font = theme::kFontSmall) {
            auto* label = w::label(body_, text, font);
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_pad_ver(label, 1, 0);
            return label;
        };
        auto* logo = lv_img_create(body_);
        lv_img_set_src(logo, &img_jacce_wordmark);
        line("Lilygo T-Deck MAX", theme::kFontEmphasis);
        line(std::string(shell::version()) + "\n" + TR("Modem") + " A7682E");
        line("Metro Olografix\nAbruzzo Off-Grid");
        auto* credit = line(std::string(TR("Based on")) + " Bothy", theme::kFontEmphasis);
        lv_obj_set_style_pad_top(credit, 3, 0);
        std::string upstream = "https://github.com/Metro-Olografix/bothy";
        const auto path = upstream.find('/', 8);
        if (path != std::string::npos) upstream.insert(path + 1, "\n");
        line(upstream);
        line(TR("Thanks to Michelangelo\n@michelangelomo"));
        line(TR("Thanks to the authors of BitchX"));
        line("Colten Edwards (panasync)\nKevin Easton (caf)");
        line(TR("Thanks to NeURo for BitchR"));
        auto* license = line("Reticulum License");
        lv_obj_set_style_pad_bottom(license, 3, 0);
        const std::string power = m.status.battery_pct < 0 ? "--" : std::to_string(m.status.battery_pct) + "%" +
                                  (m.status.charging ? TR(" charging") : "");
        line(std::string(TR("Battery")) + " " + power + "  /  " + (m.status.storage_ok ? TR("SD card") : TR("no SD card")));
    }

    lv_obj_t* fields_[5] = {};
    std::function<bool()> on_save_;
};

}

void toggleFallDetection() {
    if (cfg().fall_detection) {
        cfg().fall_detection = false;
        changed();
        return;
    }
    const bool sms = cfg().fall_sms && net::validEmergencyContact(cfg().emergency_contact);
    const bool lxmf = cfg().fall_lxmf && motion::validLxmf(cfg().emergency_lxmf);
    if (!sms && !lxmf) {
        shell::toast(TR("Set recipient"), TR("Configure SMS or LXMF first."));
        return;
    }
    w::confirm(TR("Enable fall alerts?"),
               TR("Possible false alarms. GPS sampled locally; after 10 seconds, alert goes to configured contacts. SMS may start LTE. Radio silence is respected. Not a medical alarm."),
               TR("Enable"), [] { cfg().fall_detection = true; changed(); });
}

App* makeSettings() { return new SettingsApp(); }

}
