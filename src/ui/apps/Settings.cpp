#include "../I18n.h"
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

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cctype>

#include "../Shell.h"
#include "../Cellular.h"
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
    kRoot, kArchives, kArchiveText, kDevice, kProtection, kAlerts, kBluetooth,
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
    kNotifications,kNotificationEvents,kNotificationDevice,kNotificationRooms,kNotificationProfile,kComposeTone,kComposeBuzz,
    kUplink,
    kInterfaces,
    kLora,
    kLte,kSim,kSimPin,kSimUssd,kTraffic,
    kHub,
    kWifi,
    kWifiScan,
    kWifiAdd,
    kReticulum,
    kName,kUsb,kUsbTimeout,kUsbAccess,
    kAdvanced, kGravity,
    kIfac,
    kKeys,
    kPrivacy,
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
    kEnergy, kEnergyProfile, kEnergyMotion, kEnergySound, kEnergyNetwork, kEnergyAdvanced,
    kLoraAdvanced, kMobileAdvanced, kFallAlerts,kPhoneSettings,kCallSettings,kCallNotice,kCallRules,kCallFiles,
};

const char* onOff(bool b) { return b ? TR("On") : TR("Off"); }

const char* profileName(EnergyProfile profile) {
    switch (profile) {
        case EnergyProfile::Performance: return TR("Performance");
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
        case UplinkPriority::WifiFirst: return TR("Wi-Fi, then LTE");
        case UplinkPriority::LteFirst: return TR("LTE, then Wi-Fi");
        case UplinkPriority::WifiOnly: return TR("Wi-Fi only");
        case UplinkPriority::LteOnly: return TR("LTE only");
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
    return cellular::modeLabel(s.lteMode());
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
    const char* name() const override { return TR("Settings"); }
    const char* icon() const override { return LV_SYMBOL_SETTINGS; }
    char shortcut() const override { return 's'; }

    usbconfig::Phase usb_phase_=usbconfig::Phase::Idle;
    UsbMode usb_mode_=UsbMode::ChargeOnly;
    using BasebandState = Backend::BasebandState;
    BasebandState baseband_state_=BasebandState::Idle;
    void onPause()override{
        if (isOpen() && top().kind == kUsbAccess)
            for (auto* f : fields_) if (f && lv_obj_is_valid(f)) lv_textarea_set_text(f, "");
        shell::backend().usbConfigStop();usb_phase_=usbconfig::Phase::Idle;
    }
    std::vector<std::pair<unsigned,std::string>> resumeFields;
    void onStop()override{
        archive.close();
        resumeFields.clear();
        if(isOpen()&&top().kind!=kPasscode&&top().kind!=kUsbAccess){
            unsigned i=0;
            for(auto* f:fields_){
                if(f&&lv_obj_is_valid(f)&&lv_obj_check_type(f,&lv_textarea_class)&&!lv_textarea_get_password_mode(f))
                    resumeFields.emplace_back(i,lv_textarea_get_text(f));
                ++i;
            }
        }
        shell::backend().usbConfigStop();usb_phase_=usbconfig::Phase::Idle;PagedApp::onStop();
    }
    bool onBack()override{if(isOpen()&&top().kind==kUsb){shell::backend().usbConfigStop();usb_phase_=usbconfig::Phase::Idle;}return PagedApp::onBack();}
    void tick(uint32_t now)override{
        if(isOpen()&&top().kind==kCallFiles)archive.tick();
        if (isOpen() && top().kind==kModemDiagnostics) {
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

        const bool live = k == kTime || k == kNtp || k == kInterfaces || k == kLora || k == kLte || k == kSim || k == kUplink || k == kHub || k == kAbout ||
                          k == kMobileAdvanced || k == kLoraAdvanced || k == kEnergyAdvanced ||
                          k == kReticulum || k == kWifi || k == kWifiScan || k == kPropagation || k == kModemDiagnostics;
        if (c.what == Change::Settings || (k == kWifi && c.what == Change::WifiSignal) ||
            (c.what == Change::Rrc && k == kNotificationRooms) ||
            (c.what == Change::Motion && k == kFallAlerts && displayed_result_ != shell::model().motion.result) ||
            (live && (c.what == Change::Status || (c.what == Change::Mesh && k != kModemDiagnostics))))
            invalidate();
    }

protected:
    void build(lv_obj_t* root, const Page& p) override {
        for(auto& f:fields_)f=nullptr;
        on_save_ = {};composer_key_={};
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
        if (p.kind != kModemDiagnostics && p.kind != kLoraAdvanced && p.kind != kAdvanced)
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
            case kPhoneSettings: beginPage(pg,TR("Phone"));link(body_,TR("Call recording"),"",kCallSettings);break;
            case kCallSettings:case kCallRules:case kCallNotice:recordOptions(pg,p);break;
            case kCallFiles:archive.show(pg,[this]{invalidate();});break;
            case kEnergy: buildEnergy(pg); break;
            case kEnergyProfile: buildEnergyProfile(pg); break;
            case kEnergyMotion: buildEnergyMotion(pg); break;
            case kEnergySound: buildEnergySound(pg); break;
            case kEnergyNetwork: buildEnergyNetwork(pg); break;
            case kEnergyAdvanced: buildEnergyAdvanced(pg); break;
            case kLoraAdvanced: buildLoraAdvanced(pg); break;
            case kMobileAdvanced: buildMobileAdvanced(pg); break;
            case kFallAlerts: buildFallAlerts(pg); break;
            case kArchives:{
                beginPage(pg,TR("Logs"));
                unsigned id=0;
                for(auto name:{"SSH","BitchX","BT Chat","ESP-NOW",TR("Energy")}){
                    w::row(body_,name,"",LV_SYMBOL_RIGHT,[this,id]{push(kArchiveText,id);});++id;
                }
                break;
            }
            case kArchiveText:{
                beginPage(pg,TR("Logs"));
                auto text=shell::backend().logPage(p.arg%5,p.arg/5);
                if(!text.empty()){
                    w::row(body_,TR("Older messages"),"",LV_SYMBOL_UP,[this,p]{replace(kArchiveText,p.arg+5);});
                    w::label(body_,jacce::text::sanitizeUntrusted(text,4096),theme::kFontSmall);
                }else w::label(body_,TR("No messages here yet."));
                if(p.arg>=5)w::row(body_,TR("Newer messages"),"",LV_SYMBOL_DOWN,[this,p]{replace(kArchiveText,p.arg-5);});
                break;
            }
            case kDevice: buildDevice(pg); break;
            case kProtection: buildProtection(pg); break;
            case kAlerts: buildAlerts(pg); break;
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
            case kNotificationEvents: buildNotificationList(pg,false);break;
            case kNotificationDevice: buildNotificationList(pg,true);break;
            case kNotificationRooms: buildNotificationRooms(pg);break;
            case kNotificationProfile: buildNotificationProfile(pg);break;
            case kComposeTone: buildComposer(pg,false);break;
            case kComposeBuzz: buildComposer(pg,true);break;
            case kUplink: buildUplink(pg); break;
            case kInterfaces: buildInterfaces(pg); break;
            case kLora: buildLora(pg); break;
            case kLte: buildLte(pg); break;
            case kTraffic: buildTraffic(pg); break;
            case kSim: buildSim(pg); break;
            case kModemDiagnostics: buildModemDiagnostics(pg); break;
            case kManualApn: buildManualApn(pg); break;
            case kSimPin: buildSimEntry(pg,p.arg==2,false); break;
            case kSimUssd: buildSimEntry(pg,false,true); break;
            case kHub: buildHub(pg); break;
            case kWifi: buildWifi(pg); break;
            case kWifiScan: buildWifiScan(pg); break;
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
            case kPrivacy: buildPrivacy(pg); break;
            case kSecurity: buildSecurity(pg); break;
            case kPasscode: buildPasscode(pg); break;
            case kDisplay: buildDisplay(pg); break;
            case kFonts: buildFonts(pg); break;
            case kFontSizes: buildFontSizes(pg); break;
            case kFind: buildFind(pg); break;
            case kWallpapers: buildWallpapers(pg); break;
            case kAbout: buildAbout(pg); break;
            case kPropagation: buildPropagation(pg); break;
        }
    }

    bool onKey(uint32_t k) override {
        if(composer_key_&&composer_key_(k))return true;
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
        lv_obj_t* r = w::row(body, title, sub, LV_SYMBOL_RIGHT, [this, page, arg] { push(page, arg); });

        if (!sub.empty()) {
            auto* detail = lv_obj_get_child(r, -1);
            lv_label_set_long_mode(detail, LV_LABEL_LONG_WRAP);
            lv_obj_set_height(detail, LV_SIZE_CONTENT);
        }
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
        if (!on_save_) return;
        if (on_save_()) {
            for(auto& f:fields_)f=nullptr;
            if (top().kind != kSimPin && top().kind != kSimUssd) changed();
            onBack();
        }
    }

    void buildRoot(lv_obj_t* pg) {
        w::header(pg,TR("Settings"),TR("Find"),[this]{search_.clear();push(kFind);});
        body_=w::scrollBody(pg);
        lv_obj_set_style_pad_top(body_,1,0);

        auto nav=[this](const char* title,int page) {
            auto* row=w::row(body_,title,"",LV_SYMBOL_RIGHT,[this,page]{push(page);});
            lv_obj_set_style_min_height(row,24,0);
            lv_obj_set_style_pad_ver(row,2,0);
            lv_obj_set_style_pad_hor(row,6,0);
            lv_obj_set_height(row,24);
            auto* top=lv_obj_get_child(row,0);
            auto* label=lv_obj_get_child(top,0);
            const auto* f=theme::kFontEmphasis;

            if(lv_font_get_line_height(f)>21 || lv_txt_get_width(title,std::strlen(title),f,0,LV_TEXT_FLAG_NONE)>178)
                f=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,0);
            if(lv_txt_get_width(title,std::strlen(title),f,0,LV_TEXT_FLAG_NONE)>178)f=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,0);
            if(lv_txt_get_width(title,std::strlen(title),f,0,LV_TEXT_FLAG_NONE)>178)f=theme::kFontStatus;
            lv_obj_set_style_text_font(label,f,0);
            lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);
            lv_obj_set_height(label,lv_font_get_line_height(f));
        };
        nav(TR("Language"),kLanguage);
        nav(TR("Energy management"),kEnergy);
        nav(TR("Display & fonts"),kDisplay);
        nav(TR("Device & controls"),kDevice);
        nav(TR("Connections"),kInterfaces);
        nav(TR("Security & privacy"),kProtection);
        nav(TR("Phone"),kPhoneSettings);
        nav(TR("Alerts & SOS"),kAlerts);
        nav(TR("About"),kAbout);
        auto* actions=w::buttonRow(pg);
        lv_obj_set_style_pad_all(actions,3,0);
        const auto* f=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0);
        auto action=[&](const char* name,w::Fn fn){auto* b=w::button(actions,name,std::move(fn));lv_obj_set_size(b,73,32);auto* label=lv_obj_get_child(b,0);auto* fit=f;if(lv_txt_get_width(name,std::strlen(name),fit,0,LV_TEXT_FLAG_NONE)>65)fit=theme::kFontStatus;lv_obj_set_style_text_font(label,fit,0);lv_obj_set_style_pad_all(b,0,0);lv_obj_center(label);};
        action(TR("Lock"),[]{shell::lock();});
        action(TR("Power"),[]{shell::powerMenu();});
        action(cfg().mute_audio?TR("Unmute"):TR("Mute"),[]{cfg().mute_audio=!cfg().mute_audio;changed();});
    }

    void toggleOption(const char* label, bool Settings::*field) {
        option(body_, label, onOff(cfg().*field), [field] {
            cfg().*field = !(cfg().*field);
            changed();
        });
    }

    void buildEnergy(lv_obj_t* pg) {
        beginPage(pg, TR("Energy management"));
        link(body_, TR("Power profile"), profileName(cfg().energy_profile), kEnergyProfile);
        link(body_, TR("Motion sensor"), "", kEnergyMotion);
        link(body_, TR("Sound & vibration"), "", kEnergySound);
        link(body_, TR("Background activity"), "", kEnergyNetwork);
        link(body_, TR("Advanced"), TR("Power log"), kEnergyAdvanced);
        note(body_, TR("Profiles keep your chosen radios on. Change radios and lights in Quick controls."));
    }

    void buildEnergyProfile(lv_obj_t* pg) {
        beginPage(pg, TR("Power profile"));
        auto profile = [this](EnergyProfile value, const char* detail) {
            auto* row = w::row(body_, profileName(value), detail,
                               cfg().energy_profile == value ? LV_SYMBOL_OK : "", [value] {
                if (cfg().energy_profile == value) return;
                cfg().energy_profile = value;
                changed();
            });
            auto* caption = lv_obj_get_child(row, 1);
            lv_label_set_long_mode(caption, LV_LABEL_LONG_WRAP);
            lv_obj_set_height(caption, LV_SIZE_CONTENT);
        };
        profile(EnergyProfile::Performance, TR("Keep checking the network frequently when locked."));
        profile(EnergyProfile::Balanced, TR("Group background tasks and space out Wi-Fi retries when locked."));
        profile(EnergyProfile::Maximum, TR("Reduce background activity and optional checks when locked."));
        note(body_, TR("Profiles keep your chosen radios on. Change radios and lights in Quick controls."));
    }

    void buildEnergyMotion(lv_obj_t* pg) {
        beginPage(pg, TR("Motion sensor"));
        toggleOption(TR("Steps"), &Settings::step_counter);
        toggleOption(TR("Motion wake"), &Settings::motion_wake);
        fallDetectionOption();
        link(body_, TR("Fall alerts"), "", kFallAlerts);
        note(body_, TR("The motion sensor can turn off when all three functions are off. Touch still wakes the screen."));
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

    void buildEnergySound(lv_obj_t* pg) {
        beginPage(pg, TR("Sound & vibration"));
        vibrationOption();
        keyFeedbackOptions();
        microphoneOption();
        link(body_, TR("Notifications"), "", kNotifications);
        note(body_, TR("Blocks new voice-note recordings; this is not a hardware microphone disconnect. The call microphone belongs to the modem."));
    }

    void buildEnergyNetwork(lv_obj_t* pg) {
        beginPage(pg, TR("Background activity"));
        lteModeOption();
        mobileDataOption();
        timedSyncOption();
        toggleOption(TR("Automatic NTP"), &Settings::ntp_enabled);
        meshOptions::announceInterval(body_);
        meshOptions::propagation(body_);
        note(body_, cfg().lteData() == LteData::Off ? TR("Choose a mode with data to set when it connects.") :
             TR("Choose On demand for timed sync. Always on uses more battery."));
        note(body_, TR("Announces let other nodes find you. Off: only when you announce from the Mesh app."));
    }

    void buildEnergyAdvanced(lv_obj_t* pg) {
        beginPage(pg, TR("Advanced"));
        const auto& st = shell::model().status;
        const auto pct = st.battery_pct < 0 ? std::string("--") : std::to_string(st.battery_pct) + "%";
        info(body_, TR("Battery"), pct + (st.charging ? TR(" charging") : ""));
        toggleOption(TR("Power log"), &Settings::power_log);
        if (cfg().power_log && !st.storage_ok) w::label(body_, TR("no SD card"), theme::kFontSmall);
        if (st.gauge_mv > 0) {
            info(body_, TR("Current now"), std::to_string(st.battery_ma) + TR(" mA"));
            info(body_, TR("Average current"), std::to_string(st.battery_avg_ma) + TR(" mA"));
            info(body_, TR("Charge left"), std::to_string(st.remaining_mah) + TR(" mAh"));
            info(body_, TR("Voltage"), std::to_string(st.gauge_mv) + " mV");
            note(body_, TR("Negative current means the battery is discharging."));
        } else {
            info(body_, TR("Battery (BQ27220)"), st.gauge_mv == 0 ? TR("Check battery connection") : TR("Unavailable"));
        }
        link(body_, TR("Auto-lock"), autoLockText(cfg().auto_lock_s), kSecurity);
        link(body_, TR("Connections"), "", kInterfaces);
        note(body_, TR("The power log writes battery and sleep data to microSD. Turn it off after testing to reduce writes."));
    }

    void buildDevice(lv_obj_t* pg){beginPage(pg, TR("Device & controls"));
        link(body_,TR("Device name"),cfg().display_name,kName);
        link(body_,TR("Date & time"),"",kTime);link(body_,TR("Keys"),"",kKeys);
        link(body_,TR("USB Configuration"),"",kUsb);
        link(body_,TR("Logs"),"",kArchives);
        toggleOption(TR("Show shortcuts"), &Settings::show_shortcuts);
    }
    void buildProtection(lv_obj_t* pg){beginPage(pg, TR("Security & privacy"));
        link(body_,TR("Screen lock"),"",kSecurity);link(body_,TR("Privacy"),"",kPrivacy);
    }
    void buildAlerts(lv_obj_t* pg){beginPage(pg, TR("Alerts & SOS"));
        link(body_,TR("Notifications"),"",kNotifications);link(body_,TR("Emergency"),"",kEmergency);
    }
    void buildBluetooth(lv_obj_t* pg){beginPage(pg, TR("Bluetooth"));
        toggleOption(TR("Bluetooth"), &Settings::bluetooth_on);
        w::button(w::buttonRow(body_),TR("BT Chat"),[]{shell::openApp("btchat");});
        note(body_,TR("BLE only. This chip cannot connect to Bluetooth headphones or microphones."));
    }

    struct Route { const char* title; const char* terms; int page; };
    static std::vector<Route> routes() {
        const std::vector<Route> all={
            {TR("Language"),TR("language locale translation english italian spanish"),kLanguage},
            {TR("Energy management"),TR("battery energy saving power sleep profile standby"),kEnergy},
            {TR("Power profile"),TR("performance balanced maximum savings"),kEnergyProfile},
            {TR("Motion sensor"),TR("steps pedometer movement wake falls"),kEnergyMotion},
            {TR("Sound & vibration"),TR("vibration keys sound feedback microphone"),kEnergySound},
            {TR("Background activity"),TR("automatic announcements timed sync mobile data network time"),kEnergyNetwork},
            {TR("Power log"),TR("battery current energy log storage sd"),kEnergyAdvanced},
            {TR("Fall alerts"),TR("falls detection movement sos emergency"),kFallAlerts},
            {TR("Font family"),TR("font typography text typeface open sans atkinson dejavu proggy progcleanco carattere font"),kFonts},
            {TR("Text size"),TR("font size large small compact standard bigger smaller text readability dimensione grande piccolo caratteri"),kFontSizes},
            {TR("Wallpaper"),TR("picture image lock screen sd art cyberdeck antenna sfondo immagine"),kWallpapers},
            {TR("Display & fonts"),TR("brightness frontlight front light keyboard backlight ghosting refresh luce luminosita schermo"),kDisplay},
            {TR("Set date & time"),TR("clock time date hour manual calendar data ora orario"),kSetTime},
            {TR("Time zone"),TR("timezone zone utc daylight saving clock"),kTimezone},
            {TR("Show shortcuts"),TR("keyboard shortcut icons"),kDevice},
            {TR("Bluetooth"),TR("bluetooth ble pairing devices"),kBluetooth},
            {TR("Keys"),TR("keyboard buttons controls shortcut key touch remap side haptic vibration"),kKeys},
            {TR("Network time"),TR("ntp sntp automatic clock pool server time network"),kNtp},
            {TR("GNSS"),"GPS",kTime},
            {TR("Emergency"),TR("sos contact emergency 112 power off"),kEmergency},
            {"LoRa",TR("Radio"),kLora},
            {TR("Radio profile"),TR("radio antenna power transmit rx tx transmission frequency potenza antenna frequenza"),kLoraAdvanced},
            {"Wi-Fi",TR("wifi wireless internet ssid password network"),kWifi},
            {TR("Mobile network"),TR("lte 4g calls sms sim modem mobile data apn"),kLte},
            {TR("Data usage"),"LTE",kTraffic},
            {TR("Wi-Fi IP"),"WiFi DHCP DNS IPv4",kWifi},
            {TR("LTE mode"),TR("voice calls sms data only"),kLte},
            {TR("USB tethering"),TR("Mobile network"),kMobileAdvanced},
            {"Reticulum",TR("Announce every"),kReticulum},
            {"SIM", "PIN PUK USSD",kSim},
            {TR("Modem diagnostics"),TR("LTE IMS VoLTE SMSC CREG CEREG APN PDP"),kModemDiagnostics},
            {TR("Reticulum over IP"),TR("tcp hub ip transport uplink wifi lte priority reticulum"),kUplink},
            {TR("Device name"),TR("reticulum identity alias name"),kName},
            {TR("USB Configuration"),"USB",kUsb},
            {TR("Propagation node"),TR("reticulum messages sync propagation relay"),kPropagation},
            {TR("Reticulum advanced"),TR("ifac encryption ratchet stamps advanced reticulum"),kAdvanced},
            {TR("Gravity"),TR("gravity reticulum routes interfaces lora tcp wifi lte"),kGravity},
            {TR("Screen lock"),TR("pin lock security timeout inactivity auto-lock flash encryption blocco sicurezza"),kSecurity},
            {TR("Change passcode"),TR("pin passcode password unlock change security"),kPasscode},
            {TR("Privacy"),TR("radio silence airplane microphone mic privacy off"),kPrivacy},
            {TR("Notifications"),TR("alert vibration sound message preview notification home"),kNotifications},
            {TR("Calls & messages"),TR("Notifications"),kNotificationEvents},
            {TR("Device alerts"),TR("Notifications"),kNotificationDevice},
            {TR("RRC channels"),TR("Notifications"),kNotificationRooms},
            {TR("Home & lock screen"),TR("Notifications"),kNotifications},
            {TR("About"),TR("version firmware storage battery device about"),kAbout},
        };
        return all;
    }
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
            for(const auto& route:routes()) {
                std::string hay=std::string(route.title)+" "+route.terms;
                hay=i18n::searchFold(hay);
                bool found=true;for(const auto& t:tokens) if(hay.find(t)==std::string::npos){found=false;break;}
                if(found){++matches;int page=route.page;w::row(result,route.title,"",LV_SYMBOL_RIGHT,[this,page]{push(page);});}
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
        toggleOption(TR("GNSS"), &Settings::gnss_on);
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
            if (std::string(t) == TR("Del")) lv_textarea_del_char(fields_[0]);
            else if (std::string(t) == TR("Clear")) lv_textarea_set_text(fields_[0], "");
            else lv_textarea_add_text(fields_[0], std::string(t) == TR("Space") ? " " : t);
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
        link(body_, "LoRa", loraState(), kLora);
        link(body_, "Wi-Fi", wifiState(), kWifi);
        link(body_, TR("Bluetooth"), onOff(cfg().bluetooth_on), kBluetooth);
        link(body_, TR("Mobile network"), lteState(), kLte);
        link(body_, "SIM", "", kSim);
        link(body_, "Reticulum", "", kReticulum);
        if (cfg().radio_silence) w::label(body_, TR("Radio silence is active. Change it in Privacy."),theme::kFontSmall);
    }

    void buildUplink(lv_obj_t* pg) {
        beginPage(pg, TR("Reticulum over IP"));
        link(body_, TR("TCP transport node"), hubText(), kHub);
        info(body_, TR("Connection"), shell::model().status.hub_up ? TR("Connected ") + uplinkText() : uplinkText());
        option(body_, TR("Uplink priority"), priorityText(cfg().uplink_priority), [] {
            w::choose(TR("Connect over"), {{TR("Wi-Fi, then LTE"), [] { cfg().uplink_priority = UplinkPriority::WifiFirst; changed(); }},
                                       {TR("LTE, then Wi-Fi"), [] { cfg().uplink_priority = UplinkPriority::LteFirst; changed(); }},
                                       {TR("Wi-Fi only"), [] { cfg().uplink_priority = UplinkPriority::WifiOnly; changed(); }},
                                       {TR("LTE only"), [] { cfg().uplink_priority = UplinkPriority::LteOnly; changed(); }}});
        });
        note(body_, TR("TCP transport is separate from RRC chat hubs. Only one IP uplink is used at a time."));
    }

    void buildLora(lv_obj_t* pg) {
        beginPage(pg, "LoRa");
        info(body_, TR("State"), loraState());
        toggleOption(TR("Radio"), &Settings::lora_power);
        if (shell::model().features.lora_rx_only)
            option(body_, TR("Transmit"), cfg().lora_tx ? TR("On") : TR("RX only"), [] {
                cfg().lora_tx = !cfg().lora_tx;
                changed();
            });
        link(body_, TR("Advanced"), TR("Radio profile"), kLoraAdvanced);
    }

    void buildLoraAdvanced(lv_obj_t* pg) {
        beginPage(pg, TR("Advanced"));
        option(body_, TR("Transmit power"), std::to_string(cfg().lora_tx_power_dbm) + " dBm", [] {
            w::choose(TR("Transmit power"), {{TR("22 dBm (default)"), [] { cfg().lora_tx_power_dbm = 22; changed(); }},
                                         {"20 dBm", [] { cfg().lora_tx_power_dbm = 20; changed(); }},
                                         {"17 dBm", [] { cfg().lora_tx_power_dbm = 17; changed(); }},
                                         {"14 dBm", [] { cfg().lora_tx_power_dbm = 14; changed(); }},
                                         {"10 dBm", [] { cfg().lora_tx_power_dbm = 10; changed(); }}});
        });
        option(body_, TR("Antenna"), cfg().lora_external_antenna ? TR("External (SMA)") : TR("Internal"), [] {
            w::choose(TR("Antenna"), {{TR("Internal (default)"), [] { cfg().lora_external_antenna = false; changed(); }},
                                  {TR("External (SMA)"), [] { cfg().lora_external_antenna = true; changed(); }}});
        });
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

    void confirmAutoNetwork(){
        w::confirm(TR("Automatic network"),
            TR("Allow LTE and 2G? This setting persists. Service may stop briefly."),TR("Yes"),[this]{
                if (!shell::model().status.forcedRadioMode() ||
                    !shell::backend().simService(modem::SimAction::AutoNetwork))
                    shell::toast(TR("Unavailable"),TR("Check the mobile network."));
                invalidate();
            },TR("No"));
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
            staged ? TR("Restart to check the SD delta? Keep USB connected and battery at 60% or more. Check SHA-256 before holding BOOT.")
                   : TR("Restart for the SIMCom PC tool? Keep USB connected and battery at 60% or more. Check SHA-256 before holding BOOT for 3 s."),
            TR("Restart"),[this,staged]{
                if (!isOpen() || top().kind!=kModemDiagnostics) return;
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
                if (!isOpen() || top().kind!=kModemDiagnostics) return;
                if (shell::model().status.uplink!=via || !shell::backend().basebandDownload())
                    w::notice(TR("Unavailable"),TR("Check the modem and active connection. Stop USB sharing."));
                invalidate();
            },TR("Cancel"));
    }

    void basebandControls(const Status& st) {
        baseband_state_=shell::backend().basebandState();
        const char* message=nullptr;
        switch (baseband_state_) {
            case BasebandState::Tethering:
                w::label(body_,TR("Restart without USB sharing to service the modem."),theme::kFontSmall);
                return;
            case BasebandState::Downloading:
                w::label(body_,TR("Downloading and verifying the delta. Leave microSD inserted."),theme::kFontSmall);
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
            case BasebandState::Memory: message=TR("Not enough memory to download the delta."); break;
            case BasebandState::Idle: break;
        }
        if (message) w::label(body_,message,theme::kFontSmall);
        if (st.modem_model=="A7682E" && baseband_state_!=BasebandState::Ready)
            w::row(body_,TR("Download delta"),uplinkText(),LV_SYMBOL_DOWNLOAD,[this]{confirmDeltaDownload();});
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
                if (!isOpen() || top().kind != (manual ? kManualApn : kModemDiagnostics)) return;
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
        if (st.data == DataLink::Up || st.data == DataLink::Starting)
            w::label(body_, TR("Turn off mobile data before changing the APN."), theme::kFontSmall);
        if (apnAvailable(false))
            w::row(body_, TR("Recheck APN"), "", LV_SYMBOL_REFRESH, [this]{ confirmApn({}); });
        if (apnAvailable(true)) link(body_, TR("Manual APN"), "", kManualApn);
        if (apnAvailable(true) && st.pdp1 != "IPV4 / PPP")
            w::row(body_, TR("IPv4 for PPP"), "", LV_SYMBOL_RIGHT, [this]{ confirmApn({},true); });
    }

    static std::string known(const std::string& value) {
        return value.empty() || value == "?" ? TR("Unknown") : value;
    }

    void radioDiagnostics(const Status& st) {
        const char* blocked = cellular::unavailable(st);
        const bool lte = st.radio_tech == "LTE";
        const bool hasBand = lte && st.lte_band > 0;
        const auto code = [](int v) { return v < 0 ? std::string("?") : std::to_string(v); };
        sectionTitle(TR("Radio"));
        info(body_,TR("LTE band"), blocked ? blocked : hasBand ? "B" + std::to_string(st.lte_band) :
             cellular::gsmFamily(st) ? TR("Unavailable") : TR("Unknown"));
        info(body_,lte && st.rsrp != -999 ? TR("Signal (RSRP)") : TR("Signal"),cellular::signalStrength(st));
        info(body_,TR("Quality (RSRQ)"),cellular::signalQuality(st));
        info(body_,TR("GSM / CS registration"), blocked ? blocked : cellular::networkRegistration(st.creg));
        info(body_,TR("LTE registration"), blocked ? blocked : cellular::networkRegistration(st.cereg));
        info(body_,TR("CREG / CEREG"), blocked ? blocked : code(st.creg)+" / "+code(st.cereg));
        info(body_,TR("Network code (MCC/MNC)"), blocked ? blocked : known(st.plmn));
        if (!st.sim_provider.empty()) info(body_,TR("SIM provider"),st.sim_provider);
        info(body_,TR("Radio / mode / voltage"),known(st.radio_mode));
        if (st.forcedRadioMode() && !st.sim_busy && !st.ussd_busy && !st.sim_lock) {
            w::row(body_,TR("Automatic network"),"",LV_SYMBOL_RIGHT,[this]{confirmAutoNetwork();});
            if (st.data == DataLink::Starting || st.data == DataLink::Up)
                w::label(body_,TR("Turn off mobile data before changing mode."),theme::kFontSmall);
        }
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
        sectionTitle(TR("IMS and calls"));
        info(body_,TR("IMS supported"),status(st.ims_supported));
        info(body_,TR("IMS switch"),status(st.ims_switch));
        info(body_,TR("IMS voice"),status(st.ims_voice));
        info(body_,TR("SMS over IMS"),status(st.ims_sms));
        // IMSREAD supplies a catalog revision, never the active carrier.
        info(body_,TR("Active IMS profile"),blocked ? blocked : TR("Unknown"));
        info(body_,TR("IMS catalog version"),known(st.ims_profile));
        if(!st.voice_diag.empty())info(body_,TR("Voice network indicators"),st.voice_diag);
        info(body_,TR("GSM fallback"),cellular::gsmFallback(st));
        info(body_,TR("VoLTE on last call"),cellular::observed(st.call_volte));
        if (st.call_volte == 2) info(body_,TR("Last call network"),TR("LTE + IMS"));
        if (st.call_volte == 0) info(body_,TR("Last call network"),st.last_call_csfb ? TR("LTE to GSM") : TR("GSM"));
        if (st.modem_model == "A7682E" && st.ims_switch == 0 && st.ims_registered != 1 && !st.sim_busy &&
            !st.sim_lock && !st.ussd_busy && st.onNetwork() && st.gauge_mv != 0) {
            if (st.data == DataLink::Starting || st.data == DataLink::Up)
                note(body_,TR("Turn off mobile data before changing mode."));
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

    void chooseDiagnosticSection() {
        // A live update can rebuild the entire page while the picker is open.
        // Resolve its section by name at selection time, never by a stale widget.
        std::vector<std::pair<std::string, w::Fn>> choices;
        for (const char* title : {TR("IMS and calls"), TR("Radio"), TR("Mobile data"),
                                  TR("SMS"), TR("Recent events"), TR("Modem")}) {
            choices.emplace_back(title, [this, title] {
                if (!isOpen() || top().kind != kModemDiagnostics || !body_) return;
                lv_obj_update_layout(body_);
                for (uint32_t i = 0; i < lv_obj_get_child_cnt(body_); ++i) {
                    auto* section = lv_obj_get_child(body_, i);
                    if (!lv_obj_check_type(section, &lv_label_class) ||
                        std::strcmp(lv_label_get_text(section), title) != 0) continue;
                    lv_area_t viewport{}, target{};
                    lv_obj_get_content_coords(body_, &viewport);
                    lv_obj_get_coords(section, &target);
                    lv_obj_scroll_to_y(body_, lv_obj_get_scroll_y(body_) + target.y1 - viewport.y1, LV_ANIM_OFF);
                    return;
                }
            });
        }
        w::choose(TR("Go to section"), choices);
    }

    void buildModemDiagnostics(lv_obj_t* pg){
        w::header(pg,TR("Modem"),LV_SYMBOL_REFRESH,[this]{refreshSim();});
        body_=w::scrollBody(pg);
        const auto& st=shell::model().status;
        const char* blocked = cellular::unavailable(st);
        w::row(body_, TR("Go to section"), "", LV_SYMBOL_RIGHT, [this] { chooseDiagnosticSection(); });
        info(body_,"SIM",cellular::simState(st));
        info(body_,TR("Operator"),blocked ? blocked : known(st.operator_name));
        info(body_,TR("Radio technology"),blocked ? blocked : known(st.radio_tech));
        info(body_,TR("IMS registered"),blocked ? blocked : cellular::observed(st.ims_registered));
        info(body_,TR("VoLTE available"),blocked ? blocked : cellular::observed(st.volte_available));
        info(body_,TR("Data link"),blocked ? blocked : cellular::dataLink(st.data));
        info(body_,TR("Last error"),known(st.last_error));

        imsDiagnostics(st);
        radioDiagnostics(st);
        sectionTitle(TR("Mobile data"));
        info(body_,TR("Internet APN"),blocked ? blocked : known(st.internet_apn));
        apnDiagnostics(st);

        sectionTitle(TR("SMS"));
        info(body_,TR("SMS sending supported"),cellular::smsSending(st));
        info(body_,TR("SMSC present"),blocked ? blocked : cellular::observed(st.smsc));
        info(body_,TR("SIM services"),blocked ? blocked : known(st.sim_services));
        if(!st.sms_path.empty())info(body_,TR("SMS transport"),st.sms_path);
        if(!st.sms_stage.empty())info(body_,TR("SMS status"),st.sms_stage);
        if(st.sms_stage.find("CMS 332") != std::string::npos)
            note(body_,TR("Network timeout. Check delivery before sending again."));
        note(body_,TR("FDN=1 restricts outgoing numbers. MO=0 means the current SMS service cannot send. Refresh to read the modem."));

        sectionTitle(TR("Recent events"));
        info(body_,TR("Last registration error"),known(st.reg_error));
        info(body_,TR("Last call error"),known(st.call_error));
        if(!st.sms_error.empty())info(body_,TR("Last SMS error"),st.sms_error);
        if(!st.call_stage.empty())info(body_,TR("Call status"),st.call_stage);
        if(!st.eps_loss.empty())info(body_,TR("Last EPS loss during a call"),st.eps_loss);
        if(!st.last_detach.empty())info(body_,TR("Last network loss"),st.last_detach);
        if(!st.modem_event.empty())info(body_,TR("Last modem event"),st.modem_event);
        if(!st.tx_power.empty())info(body_,TR("TX battery (BQ27220)"),st.tx_power);

        sectionTitle(TR("Modem"));
        if(!st.transport.empty())info(body_,TR("Modem link"),st.transport);
        info(body_,TR("Detected modem"),known(st.modem_model));
        info(body_,TR("Baseband"),known(st.baseband));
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
        info(body_,TR("State"),modemText(st));
        if(!st.sim_busy && st.sim_lock==1)link(body_,TR("Enter SIM PIN"),"",kSimPin,1);
        if(!st.sim_busy && st.sim_lock==2)link(body_,TR("Unblock SIM (PUK)"),"",kSimPin,2);
        link(body_,TR("Modem diagnostics"),"",kModemDiagnostics);
        if(!st.ussd_text.empty())w::label(body_,st.ussd_text,theme::kFontSmall);
        if(!st.ussd_busy)link(body_,TR("USSD services"),"",kSimUssd);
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
        note(body_,TR("USSD availability depends on your carrier and modem. SIM Toolkit applets are not supported."));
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
          for(int i=0;i<3;++i)if(fields_[i])lv_textarea_set_text(fields_[i],"");return true;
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
        option(body_, TR("LTE mode"), lteState(), [] {
            if (cfg().radio_silence) {
                w::notice(TR("Radio silence"), TR("Radio silence is active. Change it in Privacy."));
                return;
            }
            auto select = [](LteMode mode) {
                return [mode] {
                    if (mode == cfg().lteMode()) return;
                    auto apply = [mode] {
                        if (shell::model().call.state != CallState::Idle || cfg().radio_silence) return;
                        cfg().setLteMode(mode);
                        changed();
                    };
                    if (mode != LteMode::Off) return apply();
                    w::confirm(TR("Turn the modem off?"),
                               shell::model().features.emergency_call
                                   ? TR("Ordinary calls, SMS and data stop. Confirmed 112 can temporarily start the modem.")
                                   : TR("Calls, SMS and data are unavailable until you turn it on again."),
                               TR("Turn off"), apply);
                };
            };
            std::vector<std::pair<std::string, w::Fn>> modes{
                {TR("LTE off"), select(LteMode::Off)}, {TR("Data only"), select(LteMode::Data)}
            };
            if (shell::model().features.cellular) {
                modes.emplace_back(TR("Voice and SMS"), select(LteMode::Voice));
                modes.emplace_back(TR("Voice, SMS and data"), select(LteMode::Both));
            }
            w::choose(TR("LTE mode"), modes);
        });
    }

    void mobileDataOption() {
        if (cfg().lteData() == LteData::Off) return;
        option(body_, TR("Mobile data"), dataModeText(cfg().lte_data), [] {
            w::choose(TR("Mobile data"), {{TR("On demand"), [] { cfg().setLteData(LteData::OnDemand); changed(); }},
                                          {TR("Always on"), [] { cfg().setLteData(LteData::Always); changed(); }}});
        });
    }

    void timedSyncOption() {
        if (cfg().lteData() == LteData::OnDemand) {
            option(body_, TR("Timed sync"), minutesText(cfg().lte_sync_min), [] {
                w::choose(TR("Timed sync every"), {{TR("Off (default)"), [] { cfg().lte_sync_min = 0; changed(); }},
                                               {"15 min", [] { cfg().lte_sync_min = 15; changed(); }},
                                               {"30 min", [] { cfg().lte_sync_min = 30; changed(); }},
                                               {"1 h", [] { cfg().lte_sync_min = 60; changed(); }},
                                               {"2 h", [] { cfg().lte_sync_min = 120; changed(); }}});
            });
        }
    }

    void buildMobileAdvanced(lv_obj_t* pg) {
        beginPage(pg, TR("Advanced"));
        link(body_, TR("Modem diagnostics"), "", kModemDiagnostics);
        link(body_, "SIM", "", kSim);
        const auto us=shell::backend().usbShareStatus();
        using Share=decltype(shell::backend().usbShareStatus());
        const char* status=us==Share::Starting?TR("Starting") : us==Share::Waiting?TR("Waiting for USB") :
            us==Share::Sharing?TR("Sharing LTE") : us==Share::Stopped?TR("Stopped") :
            us==Share::Failed?TR("Failed") : TR("Off");
        w::row(body_,TR("USB tethering"),status,LV_SYMBOL_RIGHT,[this]{
            auto request=[this](uint8_t mode){
                w::confirm(TR("USB tethering"),mode ?
                    TR("Share mobile data with this PC? Data charges may apply. This stops USB serial.") :
                    TR("Stop sharing and restart this device?"),
                    mode?TR("Start"):TR("Restart"),[this,mode]{
                        if (!shell::backend().usbShare(mode))
                            w::notice(TR("Unavailable"), TR("Connect USB and use LTE as the active data link. Finish calls and modem operations first."));
                        invalidate();
                    },TR("Cancel"));
            };
            if(shell::backend().usbShareStatus()!=Share::Off) request(0);
            else w::choose(TR("USB tethering"),{{TR("RNDIS"),[request]{request(1);}},
                                                {TR("ECM"),[request]{request(2);}}});
        });
    }

    void buildLte(lv_obj_t* pg) {
        beginPage(pg, TR("Mobile network"));
        const Model& m = shell::model();
        const Settings& s = cfg();
        lteModeOption();
        info(body_, TR("Network"), modemText(m.status));
        if (s.radio_silence) w::label(body_, TR("Radio silence is active. Change it in Privacy."),theme::kFontSmall);
        else if (s.lteMode() == LteMode::Data) w::label(body_, TR("Data only · Voice and SMS off"),theme::kFontSmall);

        sectionTitle(TR("Data"));
        mobileDataOption();
        link(body_,TR("Data usage"),"",kTraffic);
        timedSyncOption();
        link(body_, TR("Advanced"), TR("Modem diagnostics"), kMobileAdvanced);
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

        note(body_, TR("LTE can carry Reticulum over IP. Check the Internet APN in Modem diagnostics."));
    }

    void buildHub(lv_obj_t* pg) {
        beginEdit(pg, TR("Reticulum hub"));
        lv_obj_set_style_pad_all(body_, 4, 0);
        w::label(body_, TR("Host"), theme::kFontSmall);
        fields_[0] = field("rns.example.org", cfg().hub_host, 253);
        w::label(body_, TR("Port"), theme::kFontSmall);
        fields_[1] = field("4242", cfg().hub_host.empty() ? "4242" : std::to_string(cfg().hub_port), 5);
        lv_textarea_set_accepted_chars(fields_[1], "0123456789");
        note(body_, TR("The TCP server interface of your Reticulum transport node. Leave the host empty to remove it."));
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
            if (!host.empty()) cfg().hub_port = uint16_t(port);
            return true;
        };
    }

    void buildWifi(lv_obj_t* pg) {
        beginPage(pg, "Wi-Fi");
        const Model& m = shell::model();
        const Settings& s = cfg();
        option(body_, "Wi-Fi", onOff(s.wifi_on), [] {
            cfg().wifi_on = !cfg().wifi_on;
            changed();
        });
        info(body_, TR("State"), wifiState());
        if (m.status.wifi == WifiState::Connected) {
            info(body_,TR("Signal"),rssiText(m.status.wifi_rssi));
            info(body_,"IPv4",m.status.wifi_ip);
        }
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
        w::button(w::buttonRow(body_), TR(LV_SYMBOL_PLUS " Add network"), [this] {
            if (cfg().radio_silence) { shell::toast(TR("Radio silence"), TR("Disable it before scanning.")); return; }
            shell::backend().wifiScan();
            push(kWifiScan);
        }, true);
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
    void buildWifiScan(lv_obj_t* pg) {
        const Model& m = shell::model();
        w::header(pg, TR("Add network"), TR("Scan"), [this] {
            if (cfg().radio_silence) { shell::toast(TR("Radio silence"), TR("Disable it before scanning.")); return; }
            if (shell::model().wifi_scanning) return;
            shell::backend().wifiScan();
            invalidate();
        });
        body_ = w::scrollBody(pg);
        if (m.wifi_scanning) w::label(body_, TR("Scanning..."),theme::kFontSmall);
        for (size_t i = 0; i < m.wifi_scan.size(); ++i) {
            const auto& r = m.wifi_scan[i];
            w::row(body_, (r.secure ? LV_SYMBOL_EYE_CLOSE " " : "") + r.ssid, rssiText(r.rssi), LV_SYMBOL_RIGHT,
                   [this, i] { push(kWifiAdd, uint32_t(i)); });
        }
        if (!m.wifi_scanning && m.wifi_scan.empty()) w::label(body_, TR("No networks found. Scan again, or type the name."),theme::kFontSmall);
        link(body_, TR("Other network"), TR("type the name (hidden networks)"), kWifiAdd, kManual);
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
            auto& list = cfg().wifi_networks;
            for (auto it = list.begin(); it != list.end(); ++it)
                if (it->ssid == n.ssid) {
                    n.ip=it->ip;
                    list.erase(it);
                    break;
                }
            list.insert(list.begin(), n);
            if (list.size() > 8) list.resize(8);
            cfg().wifi_on = true;
            onBack();
            return true;
        };
    }

    void buildReticulum(lv_obj_t* pg) {
        beginPage(pg, "Reticulum");
        const Model& m = shell::model();
        const Settings& s = cfg();
        link(body_, TR("Reticulum over IP"), hubText(), kUplink);
        option(body_, TR("LXMF name"), s.nameFor(s.lxmf_name), [this] { push(kName,1); });
        info(body_, TR("LXMF address"), m.mesh.identity_hash.empty() ? std::string(TR("(starting)")) : m.mesh.identity_hash);
        meshOptions::announceInterval(body_);
        note(body_, TR("Announces let other nodes find you. Off: only when you announce from the Mesh app."));

        link(body_, TR("Propagation node"),
             !s.propagation ? TR("off") : m.mesh.propagation_node.empty() ? TR("auto, none heard yet") : m.mesh.propagation_node,
             kPropagation);
        link(body_, TR("Advanced"), TR("Gravity, IFAC, stamps, ratchets"), kAdvanced);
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
        beginEdit(pg, TR("USB timeout"));
        w::label(body_, TR("Choose 1 to 120 seconds or 0 to wait for your choice."));
        fields_[0] = field(TR("Seconds"), std::to_string(cfg().usb_timeout), 3);
        lv_textarea_set_accepted_chars(fields_[0], "0123456789");
        lv_group_focus_obj(fields_[0]);
        on_save_ = [this] {
            unsigned value = 0;
            if (!usbconfig::number(fieldText(0), 0, 120, value)) {
                shell::toast(TR("USB timeout"), TR("Choose 1 to 120 seconds or 0 to wait for your choice."));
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
        using P=usbconfig::Phase;beginPage(pg, TR("USB Configuration"));
        auto p=usb_phase_;
        if(p==P::Idle||p==P::Invalid||p==P::Expired||p==P::Applied){
            if(p==P::Invalid)w::label(body_,TR("Invalid configuration. No changes made."));
            if(p==P::Expired)w::label(body_,TR("Session expired. No changes made."));
            if(p==P::Applied)w::label(body_,TR("Configuration apply requested."));
            option(body_, TR("Default mode"), usbModeLabel(cfg().usb_default), [] {
                w::choose(TR("Default mode"), {
                    {TR("Charge only"), [] { setUsbDefault(UsbMode::ChargeOnly); }},
                    {TR("Serial"), [] { setUsbDefault(UsbMode::SerialPort); }},
                    {TR("Storage"), [] { setUsbDefault(UsbMode::Storage); }}
                });
            });
            option(body_, TR("USB timeout"), cfg().usb_timeout ? std::to_string(cfg().usb_timeout) + " s" :
                   TR("No timeout"), [this] { push(kUsbTimeout); });
            option(body_, TR("File access"), usbProtection(cfg().usb_auth), [this] {
                w::choose(TR("File access"), {
                    {TR("Use passcode"), [this] { usbAccess(UsbAuth::Passcode); }},
                    {TR("USB password"), [this] { usbAccess(UsbAuth::Password); }},
                    {TR("No password"), [this] { usbAccess(UsbAuth::None); }}
                });
            });
            option(body_, TR("Choose USB mode"), usbModeLabel(usb_mode_), shell::usbOptions);
            sectionTitle(TR("Configure from computer"));
            w::button(w::buttonRow(body_), TR("Start"), [this] {
                if (shell::model().status.usb_mode != UsbMode::SerialPort) {
                    w::notice(TR("USB Configuration"), TR("Set the USB mode to Serial, then tap Start."));
                    return;
                }
                w::confirm(TR("USB Configuration"), TR("Allow configuration for two minutes?"), TR("Yes"), [this] {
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
        beginPage(pg, TR("Advanced"));
        const Settings& s = cfg();
        link(body_, TR("Gravity"), TR("Route preferences"), kGravity);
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
        beginEdit(pg, TR("Gravity"));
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
        w::header(pg, TR("Keys"),"?",[this]{push(kKeyHelp);});
        body_ = w::scrollBody(pg);
        const char* modes[]={TR("Lock / PIN"),TR("Home / apps"),TR("None")};
        option(body_,TR("Side button"),modes[cfg().side_action<=2?cfg().side_action:0],[]{
            w::choose(TR("Side button"),{{TR("Lock / PIN"),[]{cfg().side_action=0;changed();}},
              {TR("Home / apps"),[]{cfg().side_action=1;changed();}},
              {TR("None"),[]{cfg().side_action=2;changed();}}});
        });
        keyFeedbackOptions();
        const char* kNames[3] = {TR("Left (heart)"), TR("Centre (circle)"), TR("Right (send)")};
        for (int i = 0; i < 3; ++i) {
            option(body_, kNames[i], keyActionText(cfg().touch_keys[i]), [i,title=std::string(kNames[i])] {
                std::vector<std::pair<std::string, w::Fn>> opts;
                for (uint8_t a = 0; a < kKeyActionCount; ++a)
                    opts.push_back({keyActionText(KeyAction(a)), [i, a] {
                                        cfg().touch_keys[i] = KeyAction(a);
                                        changed();
                                    }});
                w::choose(title, opts);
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
        w::label(body_,TR("One press: configured action when unlocked; lock face / PIN toggle when locked. Five quick presses: emergency controls, regardless of lock or mapping."),theme::kFontBody);
        sectionTitle(TR("Hardware power (QON)"));
        w::label(body_,TR("Charger power-on control. Not connected to a readable ESP32 input."),theme::kFontBody);
        sectionTitle(TR("Hardware RESET (RST)"));
        w::label(body_,TR("Resets the processor. Not programmable; holding BOOT while resetting enters download mode."),theme::kFontBody);
        sectionTitle(TR("Touch and keyboard"));
        w::label(body_,TR("Three touch shortcuts are configurable. Key feedback applies to keyboard, touch and side presses, not notification alerts."),theme::kFontBody);
    }
    void buildEmergency(lv_obj_t* pg) {
        beginPage(pg, TR("Emergency"));
        link(body_,TR("Emergency contact"),cfg().emergency_contact.empty()?TR("Not set"):cfg().emergency_contact,kEmergencyNumber);
        w::button(w::buttonRow(body_),TR("Choose contact"),[]{
            std::vector<std::pair<std::string,w::Fn>> choices;
            for(const auto& c:shell::model().contacts) {
                std::string n;
                for(char ch:c.phone)if(ch!=' '&&ch!='-'&&ch!='('&&ch!=')'&&ch!='.')n+=ch;
                if(net::validEmergencyContact(n))choices.push_back({c.name,[n]{cfg().emergency_contact=n;changed();}});
            }
            if(choices.empty())shell::toast(TR("No phone contacts"),TR("Enter an emergency number instead."));
            else w::choose(TR("Emergency contact"),choices);
        });
        link(body_, TR("Fall alerts"), onOff(cfg().fall_detection), kFallAlerts);
        note(body_,TR("Five quick presses of BOOT open three sliders. An explicit full swipe is required. The contact number is not shown on the locked screen. A confirmed call can temporarily enable the modem even in radio silence. The contact needs a registered cellular network; 112 may work with limited service. Never test a real emergency call."));
    }

    void fallDetectionOption() {
        option(body_, TR("Fall detection"), onOff(cfg().fall_detection), toggleFallDetection);
    }

    void buildFallAlerts(lv_obj_t* pg) {
        beginPage(pg, TR("Fall alerts"));
        link(body_, TR("Emergency contact"), cfg().emergency_contact.empty() ? TR("Not set") : cfg().emergency_contact, kEmergencyNumber);
        displayed_result_ = shell::model().motion.result;
        if(!displayed_result_.empty())w::label(body_,TR(displayed_result_.c_str()),theme::kFontSmall);
        fallDetectionOption();
        toggleOption(TR("Send SMS"), &Settings::fall_sms);
        toggleOption(TR("Send LXMF"), &Settings::fall_lxmf);
        link(body_,TR("LXMF recipient"),cfg().emergency_lxmf.empty()?TR("Not set"):TR("Configured"),kEmergencyLxmf);
        w::button(w::buttonRow(body_),TR("Choose LXMF contact"),[]{
            std::vector<std::pair<std::string,w::Fn>> choices;
            for(const auto& c:shell::model().contacts)if(motion::validLxmf(c.lxmf))choices.push_back({c.name,[a=c.lxmf]{cfg().emergency_lxmf=a;changed();}});
            if(choices.empty())shell::toast(TR("No LXMF contacts"),TR("Enter destination hash instead."));else w::choose(TR("LXMF recipient"),choices);
        });

    }
    void buildEmergencyLxmf(lv_obj_t* pg) {
        beginEdit(pg, TR("LXMF recipient"));
        fields_[0]=field(TR("32 hex destination"),cfg().emergency_lxmf,32);
        lv_textarea_set_accepted_chars(fields_[0],"0123456789abcdefABCDEF");
        on_save_=[this]{auto h=fieldText(0);if(!h.empty()&&!motion::validLxmf(h)){shell::toast(TR("Invalid hash"),TR("Enter 32 hexadecimal characters."));return false;}for(auto& c:h)c=char(std::tolower((unsigned char)c));cfg().emergency_lxmf=h;return true;};
    }
    void buildEmergencyNumber(lv_obj_t* pg) {
        beginEdit(pg, TR("Emergency contact"));
        fields_[0]=field(TR("Phone number"),cfg().emergency_contact,16);
        lv_textarea_set_accepted_chars(fields_[0],"+0123456789");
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

    void buildPrivacy(lv_obj_t* pg) {
        beginPage(pg, TR("Privacy"));
        sectionTitle(TR("Radios"));
        toggleOption(TR("Radio silence"), &Settings::radio_silence);
        note(body_, TR("Stops new LoRa transmissions, turns Wi-Fi off and requests modem power-off. An active LoRa burst can finish. A confirmed emergency call temporarily overrides modem silence."));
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
        beginPage(pg, TR("Notifications"));
        link(body_,TR("Calls & messages"),"",kNotificationEvents);
        link(body_,TR("RRC channels"),"",kNotificationRooms);
        link(body_,TR("Device alerts"),"",kNotificationDevice);
        option(body_,TR("Audio"),cfg().mute_audio?TR("Mute"):TR("On"),[]{cfg().mute_audio=!cfg().mute_audio;changed();});
        vibrationOption();
        toggleOption(TR("Message banners"), &Settings::banners);
        option(body_, TR("Home & lock screen"), previewText(cfg().lock_preview), [] {
            w::choose(TR("Show on both screens"), {{TR("No message icons"), [] { cfg().lock_preview = LockPreview::Hidden; changed(); }},
              {TR("Counts"), [] { cfg().lock_preview = LockPreview::Count; changed(); }},
              {TR("Counts and newest text"), [] { cfg().lock_preview = LockPreview::Full; changed(); }}});
        });
        note(body_, TR("E-paper retains the last image even after power-off. Use counts or hide previews for privacy."));
    }
    void buildNotificationList(lv_obj_t* pg,bool device){
        w::header(pg,device?TR("Device alerts"):TR("Calls & messages"));body_=w::scrollBody(pg);
        for(unsigned i=device?6:0;i<(device?notify::count:6);++i){
            auto& profile=shell::backend().notificationProfiles().events[i];
            w::row(body_,alertName(i),alertMode(profile.mode),LV_SYMBOL_RIGHT,[this,i]{openProfile(i);});
        }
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
    void buildComposer(lv_obj_t* pg,bool vib){
        beginEdit(pg, vib?TR("Vibration composer"):TR("Melody composer"));
        auto p=currentProfile();
        fields_[0]=field(vib?TR("Pulse,pause,pulse"):TR("Note/duration"),vib?(p.pattern[0]?p.pattern:notify::buzz(p.vibe)):(p.tune[0]?p.tune:notify::builtin(p.preset)),vib?96:144);
        if(vib)lv_textarea_set_accepted_chars(fields_[0],"0123456789,");
        else lv_textarea_set_accepted_chars(fields_[0],"ABCDEFG R#0123456789/");
        auto add=[this,vib](const char* a){std::string v=fieldText(0);if(!v.empty())v+=vib?",":" ";v+=a;notify::Vibration buzz;notify::Melody tune;
          if(v.size()>(vib?96u:144u)||!(vib?notify::vibration(v.c_str(),buzz):notify::melody(v.c_str(),tune))){shell::toast(TR("Invalid pattern"),TR("Up to 24 entries and 8 seconds."));return false;}
          lv_textarea_set_text(fields_[0],v.c_str());return true;};
        if(vib){
          auto ms=std::make_shared<unsigned>(250);
          auto* controls=w::buttonRow(body_);
          auto* len=w::button(controls,"250 ms",{});
          auto duration=[ms,len](int direction){const unsigned values[]={100,150,250,400,600,1000,1500};size_t i=0;while(i<6&&values[i]!=*ms)++i;i=direction>0?std::min<size_t>(6,i+1):i?i-1:0;*ms=values[i];lv_label_set_text(lv_obj_get_child(len,0),(std::to_string(*ms)+" ms").c_str());};
          w::onClick(len,[duration]{duration(1);});
          auto append=[this,ms,add](bool pulse){
              std::string v=fieldText(0);unsigned n=v.empty()?0:1+std::count(v.begin(),v.end(),',');
              if(pulse!=(n%2==0)){shell::toast(TR("Alternate pulse and pause"),TR("Start with a pulse."));return;}
              if(!add(std::to_string(*ms).c_str()))return;
              if(pulse){auto p=currentProfile();p.mode=2;std::snprintf(p.pattern,sizeof p.pattern,"%u",*ms);shell::backend().previewAlert(p,static_cast<notify::Event>(event_));}
          };
          w::button(controls,"-",[duration]{duration(-1);});w::button(controls,"+",[duration]{duration(1);});
          auto* keys=w::buttonRow(body_);w::button(keys,TR("Pulse"),[append]{append(true);});w::button(keys,TR("Pause"),[append]{append(false);});
          composer_key_=[append,duration](uint32_t k){if(k=='1'){append(true);return true;}if(k=='0'){append(false);return true;}if(k=='8'||k=='9'){duration(k=='9'?1:-1);return true;}return false;};
        }else{
          struct ComposeState{unsigned octave=4,bpm=120,divisor=8;bool sharp=false,dotted=false;};
          auto controls=std::make_shared<ComposeState>();
          auto* options=w::buttonRow(body_);auto* octave=w::button(options,"4",{});auto* duration=w::button(options,"1/8",{});auto* sharp=w::button(options,"#",{});auto* tempo=w::button(options,"120",{});auto* dot=w::button(options,".",{});
          auto labels=[=]{lv_label_set_text(lv_obj_get_child(octave,0),std::to_string(controls->octave).c_str());lv_label_set_text(lv_obj_get_child(duration,0),("1/"+std::to_string(controls->divisor)).c_str());lv_label_set_text(lv_obj_get_child(sharp,0),controls->sharp?"#+":"#");lv_label_set_text(lv_obj_get_child(tempo,0),std::to_string(controls->bpm).c_str());lv_label_set_text(lv_obj_get_child(dot,0),controls->dotted?".+":".");};
          auto oct=[=]{controls->octave=controls->octave==6?3:controls->octave+1;labels();};
          auto dur=[=](bool shorter){controls->divisor=shorter?std::min(32u,controls->divisor*2):std::max(2u,controls->divisor/2);labels();};
          auto sh=[=]{controls->sharp=!controls->sharp;labels();};
          auto dt=[=]{controls->dotted=!controls->dotted;labels();};
          w::onClick(octave,oct);w::onClick(duration,[dur,controls,labels]{if(controls->divisor==32){controls->divisor=2;labels();}else dur(true);});w::onClick(sharp,sh);w::onClick(dot,dt);
          w::onClick(tempo,[=]{unsigned old=controls->bpm,next=old>=180?80:old+20;auto v=fieldText(0);std::string edited;notify::Melody parsed;
            if(!v.empty()&&notify::melody(v.c_str(),parsed)){size_t at=0;while(at<v.size()){while(at<v.size()&&v[at]==' ')++at;if(at==v.size())break;auto end=v.find(' ',at);if(end==std::string::npos)end=v.size();auto slash=v.find('/',at);
              if (!edited.empty()) edited += ' ';
              edited += v.substr(at, slash - at + 1);
              unsigned ms = unsigned(std::atoi(v.c_str() + slash + 1));
              edited += std::to_string(std::clamp(ms * old / next, 40u, 1500u));
              at = end;
            }
              if(edited.size()>144||!notify::melody(edited.c_str(),parsed)){shell::toast(TR("Invalid pattern"),TR("Up to 24 entries and 8 seconds."));return;}lv_textarea_set_text(fields_[0],edited.c_str());}
            controls->bpm=next;labels();});
          auto playNote=[this,controls,add](char t){std::string note(1,t);if(t!='R'){if(controls->sharp&&t!='E'&&t!='B')note+="#";note+=std::to_string(controls->octave);}
            unsigned ms=240000/(controls->bpm*controls->divisor);if(controls->dotted)ms=ms*3/2;ms=std::clamp(ms,60u,1500u);note+="/"+std::to_string(ms);if(!add(note.c_str()))return;
            if(t!='R'){auto p=currentProfile();p.mode=1;p.source=notify::Source::Composer;std::snprintf(p.tune,sizeof p.tune,"%s",note.c_str());shell::backend().previewAlert(p,static_cast<notify::Event>(event_));}};
          auto* keys=w::buttonRow(body_);for(char t:std::string("CDEF"))w::button(keys,std::string(1,t),[playNote,t]{playNote(t);});
          auto* second=w::buttonRow(body_);for(char t:std::string("GABR"))w::button(second,std::string(1,t),[playNote,t]{playNote(t);});
          composer_key_=[playNote,oct,dur,sh,dt](uint32_t k){if(k>='1'&&k<='7'){playNote("CDEFGAB"[k-'1']);return true;}if(k=='0'){playNote('R');return true;}if(k=='8'||k=='9'){dur(k=='8');return true;}if(k=='*'){oct();return true;}if(k=='#'){sh();return true;}if(k=='.'){dt();return true;}return false;};

        }
        auto make=[this,vib](notify::Profile& x){auto v=fieldText(0);x=currentProfile();if(vib){notify::Vibration s;if(!notify::vibration(v.c_str(),s))return false;std::strcpy(x.pattern,v.c_str());}
          else{notify::Melody m;if(!notify::melody(v.c_str(),m))return false;std::strcpy(x.tune,v.c_str());x.source=notify::Source::Composer;}return true;};
        auto* actions=w::buttonRow(body_);w::button(actions,TR("Clear"),[this]{lv_textarea_set_text(fields_[0],"");});
        w::button(actions,TR("Undo"),[this,vib]{auto v=fieldText(0);auto pos=v.find_last_of(vib?',':' ');v=pos==std::string::npos?"":v.substr(0,pos);lv_textarea_set_text(fields_[0],v.c_str());});
        w::button(actions,TR("Test"),[this,make,vib]{notify::Profile x;if(make(x)){x.mode=vib?2:1;shell::backend().previewAlert(x,static_cast<notify::Event>(event_));}else shell::toast(TR("Invalid pattern"),TR("Check the format."));});
        on_save_=[this,make]{notify::Profile p;if(!make(p)){shell::toast(TR("Invalid pattern"),TR("Check the format."));return false;}return commitProfile(p);};
        if(!vib)note(body_,TR("1–7 notes · 0 rest · 8/9 length · * octave · # sharp · . dotted · BPM"));
        note(body_,vib?TR("Alternating pulse and pause in milliseconds, 60–1500 each. Up to 8 seconds."):TR("Notes A–G, optional #, octave 3–6, slash then milliseconds. R is a rest. Up to 8 seconds."));
    }

    void buildSecurity(lv_obj_t* pg) {
        beginPage(pg, TR("Screen lock"));
        option(body_, TR("Auto-lock"), autoLockText(cfg().auto_lock_s), [] {
            w::choose(TR("Auto-lock after"), {{"30 s", [] { cfg().auto_lock_s = 30; changed(); }},
                                          {"1 min", [] { cfg().auto_lock_s = 60; changed(); }},
                                          {"5 min", [] { cfg().auto_lock_s = 300; changed(); }}});
        });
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
        beginPage(pg, TR("Display & fonts"));
        link(body_,TR("Font family"),theme::fontPackName(cfg().font_pack),kFonts);
        link(body_,TR("Text size"),theme::fontSizeName(cfg().font_size),kFontSizes);
        link(body_,TR("Wallpaper"),cfg().custom_wallpaper?
               (shell::backend().lockWallpaper()?TR("SD image"):TR("Unavailable")):wallpaperName(cfg().builtin_wallpaper),kWallpapers);
        const char* levels[]={TR("Off"),TR("Low"),TR("Medium"),TR("High")};
        option(body_,TR("Front light"),levels[cfg().frontlight&3],[]{
            cfg().frontlight=uint8_t((cfg().frontlight+1)&3);changed();
            shell::backend().setFrontlight(cfg().frontlight);
        });
        toggleOption(TR("Keyboard light"), &Settings::kbd_backlight);
        option(body_,TR("Clean the screen"),"",[]{shell::requestFullRefresh();});

        for(uint32_t i=0;i<lv_obj_get_child_cnt(body_);++i) {
            auto* row=lv_obj_get_child(body_,i);
            lv_obj_set_style_min_height(row,34,0);
            lv_obj_set_style_pad_ver(row,3,0);
        }
        note(body_,TR("Clean the screen clears ghosting with a full refresh."));
    }
    void buildFonts(lv_obj_t* pg) {
        beginPage(pg, TR("Font family"));
        for(uint8_t i=0;i<theme::kFontPackCount;++i) {
            auto* row=w::button(body_,"",[i]{
                shell::defer([i]{cfg().font_pack=i;changed();});
            });
            lv_obj_clean(row);lv_obj_set_size(row,LV_PCT(100),59);
            lv_obj_set_style_pad_all(row,0,0);
            lv_obj_set_style_radius(row,0,0);
            lv_obj_set_style_border_side(row,LV_BORDER_SIDE_BOTTOM,0);
            auto* name=lv_label_create(row);lv_obj_remove_style_all(name);
            lv_obj_set_style_text_font(name,theme::kFontEmphasis,0);
            lv_label_set_text(name,theme::fontPackName(i));lv_obj_set_pos(name,7,3);
            auto* sample=lv_label_create(row);lv_obj_remove_style_all(sample);
            lv_obj_set_style_text_font(sample,theme::fontFor(i,theme::FontRole::Body,cfg().font_size),0);
            lv_label_set_text(sample,"Aa 01IlO  LoRa");lv_obj_set_pos(sample,7,30);
            if(cfg().font_pack==i) {
                auto* tick=lv_label_create(row);lv_obj_remove_style_all(tick);
                lv_obj_set_style_text_font(tick,theme::kFontStatus,0);
                lv_label_set_text(tick,LV_SYMBOL_OK);lv_obj_align(tick,LV_ALIGN_TOP_RIGHT,-7,4);
            }
        }
    }

    void buildFontSizes(lv_obj_t* pg) {
        beginPage(pg, TR("Text size"));
        for(uint8_t i=0;i<theme::kFontSizeCount;++i) {
            auto* row=w::button(body_,"",[i]{
                shell::defer([i]{cfg().font_size=i;changed();});
            });
            lv_obj_clean(row);lv_obj_set_size(row,LV_PCT(100),69);
            lv_obj_set_style_pad_all(row,0,0);lv_obj_set_style_radius(row,0,0);
            lv_obj_set_style_border_side(row,LV_BORDER_SIDE_BOTTOM,0);
            auto* name=lv_label_create(row);lv_obj_remove_style_all(name);
            lv_obj_set_style_text_font(name,theme::kFontEmphasis,0);
            lv_label_set_text(name,theme::fontSizeName(i));lv_obj_set_pos(name,7,4);
            auto* sample=lv_label_create(row);lv_obj_remove_style_all(sample);
            lv_obj_set_style_text_font(sample,theme::fontFor(cfg().font_pack,theme::FontRole::Body,i),0);
            lv_label_set_text(sample,"Aa  01IlO  LoRa");lv_obj_set_pos(sample,7,34);
            if(cfg().font_size==i) {
                auto* tick=lv_label_create(row);lv_obj_remove_style_all(tick);
                lv_obj_set_style_text_font(tick,theme::kFontStatus,0);
                lv_label_set_text(tick,LV_SYMBOL_OK);lv_obj_align(tick,LV_ALIGN_TOP_RIGHT,-7,5);
            }
        }
        note(body_,cfg().font_pack==3?TR("ProgCleanCo: Compact and Standard share the exact 7x13 body; Large doubles pixels. No synthetic bold."):TR("The status bar stays at standard size. Keyboard keys use the largest text that fits."));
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
    std::function<bool(uint32_t)> composer_key_;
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
