#include "I18n.h"
#include "Shell.h"
#include "LockNotice.h"
#include "Cellular.h"
#include "WifiSignal.h"
#include "../power/SdActivity.h"
#include "CellDiagnostics.h"
#include "DisplayPolarity.h"
#include "MasterVolume.h"
#include <cstring>
#include "PasscodePolicy.h"
#include "EmergencyGesture.h"
#include "UnlockSlide.h"
#include "../modem/EmergencyNumbers.h"
#include "../modem/NativeAudio.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <memory>
#include <vector>

#include "App.h"
#include "Text.h"
#include "Theme.h"
#include "Widgets.h"
#include "assets/assets.h"

namespace jacce::ui::shell {

namespace {

using namespace jacce::model;

enum class Screen : uint8_t { None, Face, Pin, Menu, App, Call, Warning, Emergency, EmergencyDial, Sleep, Fall, Alarm };

struct UsbPrompt {
    enum Step : uint8_t { Idle, Pending, Choice, Unlock, Authorized, Secret } step = Idle;
    uint32_t session = 0, start = 0, timeout = 0;
    unsigned seconds = 0;
    w::UsbChoice selected = w::UsbChoice::ChargeOnly;
};

struct State {
    UsbPrompt usb;
    bool running = false;
    bool quickTechnologyPending = false;
    bool pressure=false;
    unsigned taskOffset=0;
    uint32_t pressureAt=0,failures=0;
    bool off = false;
    lv_obj_t* off_scr = nullptr;
    Backend* be = nullptr;
    Model m;
    Hooks hooks;
    Options opt;
    lv_indev_t* kp = nullptr;

    std::vector<std::unique_ptr<App>> apps;
    App* app = nullptr;

    lv_obj_t* face_scr = nullptr;
    lv_img_dsc_t wallpaper_desc{};
    lv_obj_t* menu_scr = nullptr;
    lv_obj_t* app_scr = nullptr;
    lv_obj_t* pin_scr = nullptr;
    lv_obj_t* emergency_scr = nullptr;
    lv_obj_t* emergency_display = nullptr;
    bool emergency_open=false, emergency_invalid=false;
    std::string emergency_digits;
    lv_obj_t* call_scr = nullptr;
    lv_obj_t* warn_scr = nullptr;
    lv_obj_t* sos_scr=nullptr;
    bool sos_open=false;
    lv_obj_t* sos_tracks[3]{};
    int sos_row=-1,sos_start=0;
    bool sos_armed=false,sos_reached=false;
    lv_obj_t* sleep_scr=nullptr;
    lv_obj_t* fall_scr=nullptr;
    lv_obj_t* alarm_scr=nullptr;
    int alarm_timezone=-1;
    lv_obj_t* fall_seconds=nullptr;
    jacce::motion::Countdown fall_countdown;
    bool sleeping=false;
    uint32_t sleep_since=0,last_motion_wake=0,last_fall_event=0;
    unsigned fall_remaining=0;
    EmergencyPresses side_sequence;
    Screen shown = Screen::None;
    bool callNote=false,callSaving=false,callPaused=false,callError=false;
    uint32_t callToken=0,callSeen=0,callElapsed=0,callRefresh=0;
    calls::Phase callPhase=calls::Phase::Idle;
    lv_obj_t* recTime=nullptr;
    bool face_dirty = false, menu_dirty = false, pin_dirty = false, call_dirty = false, warn_dirty = false;
    int8_t displayed_call_volte = -1;

    bool locked = false;
    bool lighting_valid = false, lighting_awake = false;
    bool pin_visible = false;
    bool awaiting_first_char = false;
    uint32_t pin_opened_at = 0;
    bool ignored_contact=false;
    UnlockSlide unlock;
    lv_obj_t* unlock_track=nullptr;
    lv_area_t unlock_area{};
    locknotice::Target awaiting_history;
    uint32_t history_requested_at = 0;
    bool menu_open = false, menu_bt_connected = false;
    unsigned menu_group=0;
    uint32_t now_ms = 0;
    uint32_t last_activity = 0;
    int64_t last_minute = -1;
    uint32_t last_page_check = 0;

    std::vector<std::function<void()>> deferred;
    std::vector<Change> changes;

    lv_obj_t* bar = nullptr;
    lv_obj_t* bar_time = nullptr;
    lv_obj_t* bar_right = nullptr;
    lv_obj_t* face_radios = nullptr;
    lv_obj_t* face_date = nullptr;
    lv_obj_t* face_clock = nullptr;
    lv_obj_t* face_batt = nullptr;
    lv_obj_t* face_notice = nullptr;
    bool notice_dirty = false, custom_face = false;
    uint32_t search_edge = 0;
    bool searching = false, blink_off = false;
    power::sd::Indicator sdIndicator;
    lv_obj_t* bar_batt = nullptr;

    lv_obj_t* toast = nullptr;
    uint32_t toast_until = 0;

    lv_obj_t* pin_ta = nullptr;
    std::string pin_msg;
    std::string first_passcode;
    bool auth_active=false, auth_discard=false;
    PasscodeAction auth_action=PasscodeAction::Unlock;

    bool dtmf_pad = false;
    lv_obj_t* tone_display = nullptr;
    std::string dtmf;
    CallState prev_call = CallState::Idle;

    int64_t last_missed_seen = 0;
    bool low_batt_warned = false;
} s;

constexpr uint32_t kToastMs = 5000;
constexpr uint32_t kPinStartMs = 5000;
constexpr uint32_t kPinIdleMs = 20000;

lv_obj_t* content(lv_obj_t* scr, bool below_bar = true) {
    lv_obj_t* c = lv_obj_create(scr);
    lv_obj_remove_style_all(c);
    const lv_coord_t top = below_bar ? w::kBarH : 0;
    lv_obj_set_pos(c, 0, top);
    lv_obj_set_size(c, w::kScreenW, w::kScreenH - top);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_text_color(c, theme::ink(), 0);
    return c;
}

App* findApp(const char* id) {
    for (auto& a : s.apps)
        if (std::string(a->id()) == id) return a.get();
    return nullptr;
}

struct Tile {const char* id;const char* name;unsigned glyph;char key;unsigned group=0;};
static constexpr Tile tiles[]={
 {"phone",nullptr,2,'p'},{"contacts",nullptr,3,'c'},{nullptr,"Messaging",6,'m',1},{nullptr,"Utilities",7,'u',2},
 {nullptr,"Media",8,'e',3},{"games",nullptr,14,'g'},{nullptr,"Tools",9,'t',4},{"settings",nullptr,5,'s'},
 {"sms",nullptr,0,'x'},{"lora",nullptr,4,'r'},{"btchat",nullptr,1,'b'},{"espnow",nullptr,23,'e'},
 {"calc",nullptr,11,'c'},{"calendar",nullptr,12,'a'},{"tasks",nullptr,13,'t'},{"notes",nullptr,18,'n'},
 {"navigation",nullptr,20,'v'},{"alarm",nullptr,30,'w'},{"files",nullptr,19,'f'},{"steps",nullptr,15,'z'},
 {"player",nullptr,16,'p'},{"stream",nullptr,17,'s'},{"library",nullptr,10,'l'},{"rss",nullptr,22,'r'},
 {"ssh",nullptr,21,'h'},{"ping",nullptr,31,'p'},{"traceroute",nullptr,32,'t'},
 {"bitchr",nullptr,34,'r'},{"bitchx",nullptr,33,'x'}
};
static constexpr unsigned starts[]={0,8,12,20,24,29};
static const char* groupNames[]={"","Messaging","Utilities","Media","Tools"};
void selectGroup(unsigned group){
    s.menu_group=group;s.menu_open=true;s.menu_dirty=true;
}
void activateTile(const Tile& t){if(t.group){selectGroup(t.group);}else if(t.id)openApp(t.id);}
bool menuKey(uint32_t k,unsigned g){
    if(k>=128)return false;
    for(unsigned i=starts[g];i<starts[g+1];i++)if(tiles[i].key==std::tolower(int(k))){
        if(!tiles[i].id||(findApp(tiles[i].id)&&findApp(tiles[i].id)->available())){activateTile(tiles[i]);return true;}
    }
    return false;
}
unsigned groupFor(const std::string& id){
    if(id=="lxmf"||id=="rrc"||id=="mesh")return 1;
    for(unsigned g=1;g<=4;g++)for(unsigned i=starts[g];i<starts[g+1];i++)if(tiles[i].id&&id==tiles[i].id)return g;
    return 0;
}
std::string timeText(const char* fmt) {
    const int64_t t = s.be->now();
    if (t <= 0) return "";
    const std::time_t tt = static_cast<std::time_t>(t);
    std::tm tm{};
    localtime_r(&tt, &tm);
    char buf[40];
    if(std::strcmp(fmt,"%A %d %b")==0)return i18n::date(tm,true);
    std::strftime(buf, sizeof buf, fmt, &tm);
    return buf;
}
std::string clockText() {
    const std::string t = timeText("%H:%M");
    return t.empty() ? "--:--" : t;
}

std::string statusGlyph(unsigned code){
    char b[]={char(0xe0|(code>>12)),char(0x80|((code>>6)&63)),char(0x80|(code&63)),0};
    return b;
}
std::string radioGlyphs(){
    const auto& m=s.m;const auto& st=m.status;
    std::string r=statusGlyph(cellular::signalIcon(st,s.blink_off));
    r+=statusGlyph(wifiSignal::icon(st,s.blink_off));
    r+=statusGlyph(m.settings.lora_power&&st.lora_ok?0xe124:0xe125);
    r+=statusGlyph(m.settings.gnss_on&&st.gnss_fix?0xe126:0xe127);
    const auto bp=s.be->btPhase();
    r+=statusGlyph(bp==bt::Phase::Discovering||bp==bt::Phase::Connected||bp==bt::Phase::Pairing||bp==bt::Phase::Connecting?0xe128:0xe129);
    r+=statusGlyph(s.sdIndicator.glyph(st.storage_ok));
    r+=statusGlyph(m.settings.mute_audio?0xe12d:0xe12c);
    return r;
}
void updateRadioIndicators() {
    // Both rows reserve the same 17 px advance. Avoid a page rebuild, a new
    // timer or any forced e-paper refresh. The panel compares changed pixels.
    lv_obj_t* row = s.shown == Screen::Face ? s.face_radios :
                    s.shown == Screen::Menu || s.shown == Screen::App || s.shown == Screen::Call
                    ? s.bar_right : nullptr;
    const bool sdChanged = s.sdIndicator.update(s.now_ms,
        row && !s.sleeping && !s.off && s.m.status.storage_ok);
    if (!row || s.sleeping || s.off) {
        s.searching = s.blink_off = false;
        return;
    }
    // Keep signal and registration live on an idle lock screen. On battery,
    // stop generating ink updates solely to blink a prolonged search.
    const bool animate = !s.locked || s.m.status.charging ||
        s.now_ms - s.last_activity < power::idleLightMs(s.m.settings.energy_profile);
    const bool searching = animate && (cellular::searching(s.m.status) || s.m.status.wifi == WifiState::Connecting);
    if (s.searching != searching) {
        s.searching = searching;
        s.search_edge = s.now_ms;
        s.blink_off = false;
    } else if (searching && uint32_t(s.now_ms - s.search_edge) >= 1100u) {
        s.search_edge = s.now_ms;
        s.blink_off = !s.blink_off;
    }
    const char* text = lv_label_get_text(row);
    uint32_t pos = 0;
    if (!sdChanged && text && _lv_txt_encoded_next(text,&pos) == cellular::signalIcon(s.m.status,s.blink_off) &&
        _lv_txt_encoded_next(text,&pos) == wifiSignal::icon(s.m.status,s.blink_off)) return;
    lv_label_set_text(row,radioGlyphs().c_str());
}
std::string batteryText(){
    const auto& st=s.m.status;int p=st.battery_pct;
    const char* sym=p<0?LV_SYMBOL_BATTERY_EMPTY:p>80?LV_SYMBOL_BATTERY_FULL:p>60?LV_SYMBOL_BATTERY_3:p>35?LV_SYMBOL_BATTERY_2:p>10?LV_SYMBOL_BATTERY_1:LV_SYMBOL_BATTERY_EMPTY;
    return std::string(st.charging?LV_SYMBOL_CHARGE:"")+sym+(p<0?std::string("--"):std::to_string(p)+"%");
}
static const char* serviceTile(LteMode mode,const Status& st){
    if(mode==LteMode::Off)return TR("Modem off");
    // A selected preference does not identify the network serving the SIM.
    if(cellular::serving(st)){
        if(cellular::gsmFamily(st))
            return mode==LteMode::Voice ? TR("GSM voice") : mode==LteMode::Both ? TR("GSM v+d") : TR("GSM data");
        if(st.radio_tech=="LTE")
            return mode==LteMode::Voice ? TR("LTE voice") : mode==LteMode::Both ? TR("LTE v+d") : TR("LTE data");
    }
    return mode==LteMode::Voice ? TR("Voice") : mode==LteMode::Both ? TR("Talk+data") : TR("Data");
}
void quickRadios(){
    if(!s.running||s.off||s.locked||s.m.call.state!=CallState::Idle||s.sos_open||s.fall_countdown.active)return;
    auto& m=s.m;auto& c=m.settings;auto& st=m.status;
    using Tile=w::QuickTile;
    std::vector<Tile> tiles;
    auto add=[&](unsigned icon,const char* name,w::Fn fn){tiles.push_back({statusGlyph(icon),name,std::move(fn)});};
    auto toggle=[](bool Settings::* field){return [field]{s.m.settings.*field=!(s.m.settings.*field);settingsChanged();quickRadios();};};
    const bool cellUnavailable = !m.features.phone() || c.radio_silence;
    const auto mode = cellUnavailable ? LteMode::Off : c.lteMode();
    const auto cellIcon = cellUnavailable || st.modem == ModemState::NoSim ? 0xe140 :
                          mode == LteMode::Off ? 0xe121 : 0xe120;
    add(cellIcon,serviceTile(mode,st),cellUnavailable ? w::Fn{} : w::Fn([] { mobileMenu(true); }));
    add(c.wifiOn()?0xe122:0xe123,"Wi-Fi",c.radio_silence?w::Fn{}:toggle(&Settings::wifi_on));
    add(c.lora_power?0xe124:0xe125,"LoRa",toggle(&Settings::lora_power));
    add(c.gnss_on?0xe126:0xe127,"GNSS",toggle(&Settings::gnss_on));
    add(c.bluetooth_on&&!c.radio_silence?0xe128:0xe129,"BT",c.radio_silence?w::Fn{}:w::Fn([]{
        s.m.settings.bluetooth_on=!s.m.settings.bluetooth_on;settingsChanged();
        s.be->btSession(s.m.settings.bluetooth_on);quickRadios();
    }));
    tiles.push_back({LV_SYMBOL_LIST,TR("Tasks"),[]{taskManager();}});
    add(c.mute_audio?0xe12d:0xe12c,c.mute_audio?TR("Unmute"):TR("Mute"),toggle(&Settings::mute_audio));
    add(0xe145,TR("Keyboard"),toggle(&Settings::kbd_backlight));
    tiles.back().selected=c.kbd_backlight;
    add(0xe146,TR("Invert"),toggle(&Settings::display_inverted));
    tiles.back().selected=c.display_inverted;
    auto changeVolume=[](bool up){return [up]{
        s.be->setMasterVolume(jacce::audio::volumeChange(s.m.settings.audio_volume,up));
        quickRadios();
    };};
    w::quickPanel(TR("Quick controls"),tiles,c.audio_volume,
        c.audio_volume ? changeVolume(false):w::Fn{},
        c.audio_volume < 100 ? changeVolume(true):w::Fn{},c.frontlight,
        c.frontlight? w::Fn([]{--s.m.settings.frontlight;settingsChanged();quickRadios();}):w::Fn{},
        c.frontlight<3? w::Fn([]{++s.m.settings.frontlight;settingsChanged();quickRadios();}):w::Fn{});
}
void buildBar() {
    s.bar=lv_obj_create(lv_layer_top());lv_obj_remove_style_all(s.bar);
    lv_obj_set_size(s.bar,w::kScreenW,w::kBarH);
    lv_obj_set_style_bg_color(s.bar,theme::paper(),0);lv_obj_set_style_bg_opa(s.bar,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(s.bar,1,0);lv_obj_set_style_border_side(s.bar,LV_BORDER_SIDE_BOTTOM,0);
    lv_obj_set_style_border_color(s.bar,theme::ink(),0);
    lv_obj_clear_flag(s.bar,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(s.bar,LV_OBJ_FLAG_CLICKABLE);
    w::onClick(s.bar,[]{defer(quickRadios);});
    auto lbl=[](lv_obj_t* p,const lv_font_t* f){auto* l=lv_label_create(p);lv_obj_remove_style_all(l);lv_obj_set_style_text_font(l,f,0);lv_obj_clear_flag(l,LV_OBJ_FLAG_CLICKABLE);return l;};
    s.bar_time=lbl(s.bar,theme::fontFor(0,theme::FontRole::Small,0));lv_obj_align(s.bar_time,LV_ALIGN_LEFT_MID,4,0);
    s.bar_right=lbl(s.bar,theme::kFontStatusIcons);lv_obj_align(s.bar_right,LV_ALIGN_CENTER,-3,0);
    s.bar_batt=lbl(s.bar,theme::fontFor(0,theme::FontRole::Small,0));lv_obj_align(s.bar_batt,LV_ALIGN_RIGHT_MID,-1,0);
}
void updateBar() {
    if(!s.bar)return;
    const bool visible=s.shown==Screen::Menu||s.shown==Screen::App||s.shown==Screen::Call;
    const bool hidden = lv_obj_has_flag(s.bar, LV_OBJ_FLAG_HIDDEN);
    if (!visible) {
        if (!hidden) lv_obj_add_flag(s.bar, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const auto time = s.be->recording() ? "REC" : clockText();
    const auto glyphs = radioGlyphs();
    const auto battery = batteryText();
    // buildBar uses fixed fonts and dimensions, independent of the selected
    // app font pack. Compare the live labels because radio activity and
    // blinking can update the middle label between status notifications.
    if (hidden) lv_obj_clear_flag(s.bar, LV_OBJ_FLAG_HIDDEN);
    // Radio glyphs have fixed advance. A change of technology or signal
    // alone does not move the clock, the icon strip or the charge indicator.
    if (glyphs != lv_label_get_text(s.bar_right)) lv_label_set_text(s.bar_right,glyphs.c_str());
    const bool clockChanged = time != lv_label_get_text(s.bar_time);
    const bool chargeChanged = battery != lv_label_get_text(s.bar_batt);
    if (!clockChanged && !chargeChanged) return;
    if (clockChanged) lv_label_set_text(s.bar_time,time.c_str());
    if (chargeChanged) lv_label_set_text(s.bar_batt,battery.c_str());

    lv_obj_update_layout(s.bar);
    const int left=lv_obj_get_x(s.bar_time)+lv_obj_get_width(s.bar_time)+3;
    const int right=lv_obj_get_x(s.bar_batt)-3;
    const int nativeWidth=lv_txt_get_width(glyphs.c_str(),glyphs.size(),theme::kFontStatusIcons,0,LV_TEXT_FLAG_NONE);
    const int spacing=std::clamp((right-left-nativeWidth)/6,0,6);
    lv_obj_set_style_text_letter_space(s.bar_right,spacing,0);
    lv_obj_update_layout(s.bar);
    const int width=lv_obj_get_width(s.bar_right);
    lv_obj_set_align(s.bar_right,LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(s.bar_right,left+std::max(0,(right-left-width)/2));
    lv_obj_set_y(s.bar_right,(w::kBarH-lv_obj_get_height(s.bar_right))/2);
}

void hideToast() {
    if (s.toast) lv_obj_del(s.toast);
    s.toast = nullptr;
}

void followNotice(const locknotice::Target& target, bool fromBanner = false);
bool bannersAllowed();
void showToast(std::string_view title, std::string_view body, uint32_t conv,
               locknotice::Target room = {}) {
    hideToast();
    s.toast = lv_btn_create(lv_layer_top());
    lv_obj_remove_style_all(s.toast);
    lv_obj_set_style_bg_color(s.toast, theme::paper(), 0);
    lv_obj_set_style_bg_opa(s.toast, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s.toast, theme::ink(), 0);
    lv_obj_set_style_border_width(s.toast, 2, 0);
    lv_obj_set_style_radius(s.toast, 4, 0);
    lv_obj_set_style_pad_all(s.toast, 4, 0);
    lv_obj_set_style_text_color(s.toast, theme::ink(), 0);
    lv_obj_set_size(s.toast, w::kScreenW - 8, LV_SIZE_CONTENT);
    lv_obj_set_pos(s.toast, 4, w::kBarH + 2);
    lv_obj_set_flex_flow(s.toast, LV_FLEX_FLOW_COLUMN);
    lv_group_remove_obj(s.toast);

    const bool opensConversation = conv || room.type == locknotice::Type::Room;
    bool truncated = false;
    auto line = [&](std::string_view value, const lv_font_t* font, unsigned rows) {
        const auto textValue = text::foldForFont(value);
        auto* label = lv_label_create(s.toast);
        lv_obj_remove_style_all(label);
        lv_obj_set_style_text_font(label, font, 0);
        lv_obj_set_width(label, LV_PCT(100));
        lv_point_t bounds{};
        lv_txt_get_size(&bounds, textValue.c_str(), font, 0, 0, w::kScreenW - 20, LV_TEXT_FLAG_NONE);
        const auto maxHeight = lv_coord_t(lv_font_get_line_height(font) * rows);
        const bool clipped = bounds.y > maxHeight;
        truncated |= clipped;
        lv_label_set_long_mode(label, clipped ? LV_LABEL_LONG_DOT : LV_LABEL_LONG_WRAP);
        if (clipped) lv_obj_set_height(label, maxHeight);
        lv_label_set_text(label, textValue.c_str());
    };
    line(title, theme::kFontBody, opensConversation ? 1 : 2);
    if (!body.empty()) line(body, theme::kFontSmall, opensConversation ? 1 : 3);
    if (truncated && !opensConversation) {
        line(TR("Tap for details"), theme::kFontStatus, 1);
        // Only the deferred details view needs the original, unfolded text.
        w::onClick(s.toast, [title = std::string(title), body = std::string(body)] {
            defer([title, body] {
                hideToast();
                if (s.locked || s.off || w::modalOpen()) return;
                // Keep the entire alert scrollable even if its title is very long.
                w::notice(TR("Details"), body.empty() ? title : title + "\n\n" + body);
            });
        });
    } else {
        w::onClick(s.toast, [conv, room] {
            defer([conv, room] {
                hideToast();
                if (conv) openConversation(conv);
                else if (room.type == locknotice::Type::Room) followNotice(room, true);
            });
        });
    }
    s.toast_until = s.now_ms + kToastMs;
}

void syncRequest() {
    const Settings& set = s.m.settings;
    const bool wifi = set.wifiOn() && set.uplink_priority != UplinkPriority::LteOnly &&
                      s.m.status.wifi == WifiState::Connected;
    const bool lte = !wifi && set.lteData() != LteData::Off && set.uplink_priority != UplinkPriority::WifiOnly &&
                     s.m.status.modem != ModemState::Off;
    const bool ip = !set.hub_host.empty() && (wifi || lte);
    if (!set.propagation) {
        showToast(TR(LV_SYMBOL_REFRESH " Cannot sync"), TR("No propagation node: Settings > Reticulum"), 0);
        return;
    }
    if (!s.m.status.lora_ok && !ip) {
        showToast(TR(LV_SYMBOL_REFRESH " Cannot sync"), TR("Neither LoRa nor the hub is available"), 0);
        return;
    }
    s.be->syncPropagation();
    showToast(TR(LV_SYMBOL_REFRESH " Syncing"),
              !ip ? TR("Propagation node over LoRa") : wifi ? TR("Propagation node, LoRa and Wi-Fi") : TR("Propagation node, LoRa and LTE"),
              0);
}

void faceAction() {
    activity();
    if (s.locked) {
        s.pin_visible = true;
        s.pin_msg.clear();
    } else {
        s.menu_open = true;
    }
}


void buildStatusRow(lv_obj_t* parent, bool inverse=false) {
    if(!s.locked){lv_obj_add_flag(parent,LV_OBJ_FLAG_CLICKABLE);w::onClick(parent,[]{defer(quickRadios);});}
    auto* radios=lv_label_create(parent);lv_obj_remove_style_all(radios);
    s.face_radios=radios;
    lv_obj_add_event_cb(radios, [](lv_event_t* e) {
        if (s.face_radios == lv_event_get_target(e))
            s.face_radios = s.face_date = s.face_clock = s.face_batt = s.face_notice = nullptr;
    }, LV_EVENT_DELETE, nullptr);
    lv_obj_set_style_text_font(radios,theme::kFontStatusIcons,0);
    lv_label_set_text(radios,radioGlyphs().c_str());lv_obj_align(radios,LV_ALIGN_LEFT_MID,6,0);
    auto* batt=lv_label_create(parent);lv_obj_remove_style_all(batt);
    s.face_batt = batt;
    lv_obj_set_style_text_font(batt,theme::kFontStatus,0);
    lv_label_set_text(batt,batteryText().c_str());lv_obj_align(batt,LV_ALIGN_RIGHT_MID,-6,0);
}

PublicWarning* pendingWarning();
void showApp(App* target);

bool noticeAllowed() {
    return s.running && !s.off && !s.sos_open && !s.sleeping && !s.fall_countdown.active &&
           s.m.call.state == CallState::Idle && !s.be->alarmBook.ring() && !pendingWarning() &&
           locknotice::enabled(s.m);
}

void followNotice(const locknotice::Target& target, bool fromBanner) {
    using locknotice::Type;
    if (s.locked || s.auth_active || (fromBanner ? !bannersAllowed() : !noticeAllowed())) return;
    if (target.type == Type::Sms || target.type == Type::Lxmf) {
        const auto* cv = s.m.conversation(target.conv);
        if (!cv || !cv->unread) return;
        auto* app = findApp(target.type == Type::Sms ? "sms" : "lxmf");
        if (!app || !app->available()) return;
        if (!target.msg) {
            if ((cv->kind == Kind::Sms) != (target.type == Type::Sms)) return;
            app->openItem(target.conv);
            showApp(app);
            return;
        }
        // A second LXMF arrival can replace the one-row summary. Do not
        // open the thread (which would mark it read) from a snippet.
        if (target.type == Type::Lxmf && target.lxmf_preview) {
            if (cv->kind != Kind::Lxmf ||
                s.be->openConversation(Kind::Lxmf, cv->address, cv->title) != target.conv) return;
            selectGroup(0);
            s.awaiting_history = target;
            s.history_requested_at = s.now_ms;
            return;
        }
        const auto* msg = locknotice::unread(*cv, target);
        // An arrival can move a lock-screen target out of the resident SMS page.
        if (!msg && target.type == Type::Sms && cv->kind == Kind::Sms &&
            s.be->smsUnreadTarget(target.conv, target.msg, target.time)) {
            app->openMessage(target.conv, target.msg);
            showApp(app);
            return;
        }
        if (!msg || msg->lxmf_preview) return;
        app->openMessage(target.conv, target.msg);
        showApp(app);
    } else if (target.type == Type::Room && s.m.rrc.hub == target.hub) {
        auto* app = findApp("rrc");
        if (!app || !app->available()) return;
        const auto& rooms = s.m.rrc.rooms;
        for (size_t i = 0; i < rooms.size(); ++i) {
            if (rooms[i].name != target.room || !rooms[i].unread || rooms[i].muted) continue;
            app->openItem(uint32_t(i));
            showApp(app);
            return;
        }
    } else if (target.type == Type::Missed && s.m.missedCalls()) {
        auto* app = findApp("phone");
        if (!app || !app->available()) return;
        app->openItem(0);
        showApp(app);
    }
}

void checkNoticeHistory() {
    if (s.awaiting_history.type == locknotice::Type::None) return;
    const auto* cv = s.m.conversation(s.awaiting_history.conv);
    if (!cv || !cv->unread || cv->kind != Kind::Lxmf || s.locked || s.app || !s.menu_open || s.menu_group ||
        !noticeAllowed()) {
        s.awaiting_history = {};
        return;
    }
    if (cv->history_failed || s.now_ms - s.history_requested_at >= 5000) {
        showToast(TR("History unavailable"), TR("Try again"), cv->id);
        s.awaiting_history = {};
        return;
    }
    const auto* msg = locknotice::unread(*cv, s.awaiting_history);
    if (!msg || msg->lxmf_preview) return;
    auto target = std::move(s.awaiting_history);
    s.awaiting_history = {};
    target.lxmf_preview = false;
    followNotice(target);
}

std::string previewLine(const std::string& value, const char* fallback) {
    auto line = text::foldForFont(text::sanitizeUntrusted(value, 128));
    std::replace(line.begin(), line.end(), '\n', ' ');
    const auto first = line.find_first_not_of(' ');
    return first == line.npos ? std::string(fallback) : line.substr(first);
}

void buildNotice(lv_obj_t* parent, bool custom) {
    s.notice_dirty = false;
    if (s.face_notice) {
        lv_obj_del(s.face_notice);
        s.face_notice = nullptr;
    }
    const auto notice = locknotice::current(s.m);
    if (!notice.count) return;
    const auto& target = notice.target;
    const bool missed = target.type == locknotice::Type::Missed;
    const bool room = target.type == locknotice::Type::Room;
    const bool full = s.m.settings.lock_preview == LockPreview::Full;
    const char* generic = notice.count > 1 ? TR("Messages") : TR("Message");
    std::string title = missed ? TR("Missed call") : room ? TR("RRC Chat") : generic;
    std::string detail = s.locked ? (missed ? TR("Unlock to view") : TR("Unlock to read")) :
                         missed ? TR("Phone") : room ? TR("RRC Chat") : TR("Messaging");
    if (full && notice.message) {
        title = previewLine(notice.conversation->title, target.type == locknotice::Type::Sms ? "SMS" : "LXMF");
        detail = notice.message->audio_ms ? TR("Voice note") : previewLine(notice.message->text, generic);
    } else if (full && room) detail = "#" + previewLine(target.room, TR("RRC Chat"));

    // A compact two-line card inside the artwork, clear of the clock and
    // bottom actions on both the built-in and the user wallpaper layouts.
    auto* card = lv_btn_create(parent);
    s.face_notice = card;
    lv_obj_remove_style_all(card);
    lv_group_remove_obj(card);
    lv_obj_set_size(card, 224, 64);
    lv_obj_set_pos(card, 8, custom ? 186 : 122);
    lv_obj_set_style_bg_color(card, theme::paper(), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 17, 0);
    lv_obj_set_style_border_width(card, 2, 0);
    lv_obj_set_style_border_color(card, theme::ink(), 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    auto label = [card](const std::string& text, const lv_font_t* font, int x, int y, int width) {
        auto* l = lv_label_create(card);
        lv_obj_remove_style_all(l);
        lv_obj_set_style_text_font(l, font, 0);
        lv_obj_set_style_text_color(l, theme::ink(), 0);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_size(l, width, font->line_height);
        lv_label_set_text(l, text.c_str());
        lv_obj_set_pos(l, x, y - font->line_height / 2);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
        return l;
    };
    auto* icon = label(missed ? LV_SYMBOL_CALL : room ? LV_SYMBOL_COPY : LV_SYMBOL_ENVELOPE,
                       theme::kFontStatus, 9, 30, 34);
    lv_obj_set_style_bg_color(icon, theme::ink(), 0);
    lv_obj_set_style_bg_opa(icon, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(icon, theme::paper(), 0);
    lv_obj_set_style_text_align(icon, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_radius(icon, 10, 0);
    lv_obj_set_style_pad_top(icon, (34 - theme::kFontStatus->line_height) / 2, 0);
    lv_obj_set_height(icon, 34);
    lv_obj_set_y(icon, 13);

    auto fit = [](const std::string& line, const lv_font_t* preferred, int width) {
        if (lv_txt_get_width(line.c_str(), line.size(), preferred, 0, LV_TEXT_FLAG_NONE) <= width)
            return preferred;
        return theme::fontFor(theme::selectedFontPack(), theme::FontRole::Small, 0);
    };
    const auto* font = theme::fontFor(theme::selectedFontPack(), theme::FontRole::Emphasis, 0);
    label(title, fit(title, font, 123), 51, 18, 123);
    label(detail, fit(detail, theme::kFontStatus, 158), 51, 41, 158);
    auto* number = label(notice.count > 99 ? "99+" : std::to_string(notice.count),
                         theme::kFontStatus, 177, 18, 34);
    lv_obj_set_style_text_align(number, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(number, theme::ink(), 0);
    lv_obj_set_style_bg_opa(number, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(number, theme::paper(), 0);
    lv_obj_set_style_radius(number, LV_RADIUS_CIRCLE, 0);

    if (s.locked) {
        lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);
        return;
    }
    w::onClick(card, [target] {
        defer([target] {
            if (s.locked || s.shown != Screen::Face || s.pin_visible || s.auth_active || !noticeAllowed()) return;
            activity();
            followNotice(target);
        });
    });
}

enum class SlideAction : uint8_t { Contact, Emergency, Power, CancelFall, Unlock };
lv_obj_t* slideTrack(lv_obj_t* parent, SlideAction action, const char* text,
                     const char* symbol, bool enabled=true);
void enterSleep();
void wakeSleep();

bool wallpaperImage(lv_obj_t* c,int y){
    const auto* custom=s.m.settings.custom_wallpaper?s.be->lockWallpaper():nullptr;
    const lv_img_dsc_t* builtin=&img_jacce_house;
    if(s.m.settings.builtin_wallpaper==1)builtin=&img_jacce_radio_dish;
    if(s.m.settings.builtin_wallpaper==2)builtin=&img_jacce_cyberdeck;
    auto* art=lv_img_create(c);
    if(custom){
        lv_img_cache_invalidate_src(&s.wallpaper_desc);
        s.wallpaper_desc.header.cf=LV_IMG_CF_INDEXED_1BIT;
        s.wallpaper_desc.header.w=wallpaper::width;s.wallpaper_desc.header.h=wallpaper::height;
        s.wallpaper_desc.data_size=wallpaper::dataSize;s.wallpaper_desc.data=custom->data();
        lv_img_set_src(art,&s.wallpaper_desc);lv_obj_set_pos(art,0,0);
    }else{
        lv_img_set_src(art,builtin);lv_obj_align(art,LV_ALIGN_TOP_MID,0,y);
    }
    lv_obj_clear_flag(art,LV_OBJ_FLAG_CLICKABLE);
    return custom!=nullptr;
}
void quietArtwork(lv_obj_t* c,bool off){
    wallpaperImage(c,72);
    auto* band=lv_obj_create(c);lv_obj_remove_style_all(band);
    lv_obj_set_size(band,240,70);lv_obj_set_pos(band,0,0);
    lv_obj_set_style_bg_color(band,theme::paper(),0);lv_obj_set_style_bg_opa(band,LV_OPA_COVER,0);
    lv_obj_clear_flag(band,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
    auto name=s.m.settings.display_name.empty()?std::string("jacceOS"):s.m.settings.display_name;
    const std::string full=name+(off?TR(" is off"):TR(" is asleep"));
    auto* tf=theme::kFontEmphasis;if(lv_txt_get_width(full.c_str(),full.size(),tf,0,LV_TEXT_FLAG_NONE)>200)tf=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,0);
    if(lv_txt_get_width(full.c_str(),full.size(),tf,0,LV_TEXT_FLAG_NONE)>200)tf=theme::kFontStatus;
    auto* title=w::label(band,full,tf,true);
    lv_obj_set_width(title,212);lv_label_set_long_mode(title,LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);lv_obj_align(title,LV_ALIGN_TOP_LEFT,10,5);
    auto* note=w::label(band,off?TR("Hold the power button\nto turn it on."):s.m.settings.motion_wake&&s.m.motion.waking?TR("Touch or move to wake."):TR("Touch to wake."),theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,0),true);
    lv_obj_set_width(note,212);lv_obj_set_style_text_align(note,LV_TEXT_ALIGN_CENTER,0);lv_obj_align(note,LV_ALIGN_BOTTOM_LEFT,10,-4);
    if(off){auto* arrow=w::label(band,LV_SYMBOL_RIGHT,theme::kFontStatus,false);lv_obj_set_width(arrow,12);lv_obj_set_style_pad_all(arrow,0,0);lv_obj_set_style_text_align(arrow,LV_TEXT_ALIGN_CENTER,0);lv_obj_set_pos(arrow,226,45);}
}
void buildFace() {
    s.unlock_track=nullptr;
    lv_obj_clean(s.face_scr);
    w::newPageGroup();
    lv_obj_t* c=content(s.face_scr,false);

    if(!s.locked){lv_obj_add_flag(c,LV_OBJ_FLAG_CLICKABLE);w::onClick(c,[]{defer(faceAction);});}
    const bool custom=wallpaperImage(c,26);
    auto panel=[c](int y,int h,bool inverse=false) {
        auto* p=lv_obj_create(c);lv_obj_remove_style_all(p);
        lv_obj_set_size(p,w::kScreenW,h);lv_obj_set_pos(p,0,y);
        lv_obj_set_style_bg_opa(p,LV_OPA_COVER,0);
        lv_obj_set_style_bg_color(p,inverse?theme::ink():theme::paper(),0);
        lv_obj_set_style_text_color(p,inverse?theme::paper():theme::ink(),0);
        lv_obj_clear_flag(p,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
        return p;
    };
    auto* status=panel(0,24);
    buildStatusRow(status,false);

    auto* time=custom?panel(24,93):panel(193,72);
    auto* date=lv_label_create(time);lv_obj_remove_style_all(date);
    s.face_date = date;
    lv_obj_set_style_text_font(date,theme::kFontSmall,0);
    lv_label_set_text(date,timeText("%A %d %b").c_str());
    lv_obj_align(date,LV_ALIGN_TOP_MID,0,custom?4:49);
    auto* clock=lv_label_create(time);lv_obj_remove_style_all(clock);
    s.face_clock = clock;
    lv_obj_set_style_text_font(clock,theme::kFontHuge,0);
    lv_label_set_text(clock,clockText().c_str());
    lv_obj_align(clock,LV_ALIGN_TOP_MID,0,custom?30:0);
    auto* bottom=panel(custom?258:265,custom?62:55);
    if(s.locked){
        auto* track=slideTrack(bottom,SlideAction::Unlock,TR("Slide to unlock"),LV_SYMBOL_RIGHT);
        lv_obj_center(track);
        s.unlock_track=track;
    }else{
        auto* open=w::button(bottom,TR("Open apps"),[]{defer(faceAction);},true);
        lv_obj_set_size(open,164,37);lv_obj_align(open,LV_ALIGN_CENTER,0,0);
    }
    s.custom_face = custom;
    buildNotice(c, custom);
    s.face_dirty=false;
}

// These fields have independent, fixed positions on both wallpaper layouts.
void updateFaceLabels(bool minute) {
    if (s.shown != Screen::Face || s.face_dirty || !s.face_radios) return;
    auto update = [](lv_obj_t* label, const std::string& value) {
        if (value != lv_label_get_text(label)) lv_label_set_text(label, value.c_str());
    };
    update(s.face_radios, radioGlyphs());
    update(s.face_batt, batteryText());
    if (minute) {
        update(s.face_date, timeText("%A %d %b"));
        update(s.face_clock, clockText());
    }
}

void clearSecret(std::string& value) {

    volatile char* p = value.empty() ? nullptr : &value[0];
    for (size_t i = 0; i < value.size(); ++i) p[i] = 0;
    value.clear();
}

void clearEnrollment() { clearSecret(s.first_passcode); }

void tryUnlock() {
    if (!s.pin_ta || !s.be || s.auth_active) return;
    std::string pin = lv_textarea_get_text(s.pin_ta);
    lv_textarea_set_text(s.pin_ta, "");
    if (pin.empty()) return;
    const auto status = s.be->passcodeState();
    if (status == PasscodeState::Missing) {
        if (!security::validPasscode(pin)) {
            s.pin_msg = TR("Use 6–64 characters.");
            clearEnrollment();
        } else if (s.first_passcode.empty()) {
            s.first_passcode = pin;
            s.pin_msg = TR("Repeat your new code.");
        } else if (s.first_passcode != pin) {
            clearEnrollment();
            s.pin_msg = TR("Codes differ. Start again.");
        } else {
            s.auth_action=PasscodeAction::Enroll;
            s.auth_active=s.be->requestPasscode(s.auth_action,pin);
            clearEnrollment();
            s.pin_msg=s.auth_active?TR("Saving code… This first check may take a few seconds."):TR("Cannot save code. Try again.");
        }
    } else if (status == PasscodeState::Enrolled) {
        const uint32_t wait=s.be->passcodeWaitMs();
        if (wait) s.pin_msg=TR("Try again in ")+std::to_string((wait+999)/1000)+" s.";
        else {
            s.auth_action=PasscodeAction::Unlock;
            s.auth_active=s.be->requestPasscode(s.auth_action,pin);
            s.pin_msg=s.auth_active?(s.be->firstUnlockSlow()?TR("Checking code… The first unlock after restart may take a few seconds."):TR("Checking code...")):TR("Code not accepted.");
        }
    } else s.pin_msg = TR("Lock storage unavailable.");
    clearSecret(pin);
    s.auth_discard=false;
    s.pin_dirty=true;
}

void finishAuth() {
    if (!s.auth_active) return;
    const auto result=s.be->takePasscodeResult();
    if (result==PasscodeResult::Pending || result==PasscodeResult::Idle) return;
    const bool success=result==PasscodeResult::Accepted;
    s.auth_active=false;
    if (s.auth_action==PasscodeAction::Change) {
        if (!s.locked) {
            s.last_activity=s.now_ms;
            showToast(success?TR("Passcode changed"):TR("Passcode unchanged"),
                     success?TR("Use your new code."):TR("Check the current and new codes."),0);
        } else { s.pin_msg.clear(); s.pin_dirty=true; }
        return;
    }
    const bool discarded=s.auth_discard || s.m.call.state!=CallState::Idle ||
                         s.shown != Screen::Pin || !s.pin_visible;
    s.auth_discard=false;
    if (success && !discarded) {
        if (s.usb.step == UsbPrompt::Unlock && s.auth_action == PasscodeAction::Unlock &&
            s.usb.session == s.m.status.usb_session)
            s.usb.step = UsbPrompt::Authorized;
        s.locked=false; s.pin_visible=false; clearEnrollment(); s.pin_msg.clear();

        s.last_activity=s.now_ms; s.menu_open=true;
        std::printf("[ui] unlocked\n");
    } else {
        const uint32_t wait=s.be->passcodeWaitMs();
        s.pin_msg=success?TR("Unlock again."):wait?TR("Try again in ")+std::to_string((wait+999)/1000)+" s.":
            s.auth_action==PasscodeAction::Enroll?TR("Cannot save code. Try again."):TR("Code not accepted.");
        s.last_activity=s.now_ms; s.pin_dirty=true;
    }
}

void showOff();
void present();
void closeApp();

void dismissSos() {
    s.sos_open=false;s.pin_visible=false;s.side_sequence.reset();
    present();
}
void showSos() {
    if(s.off || s.m.call.state!=CallState::Idle)return;
    s.sleeping=false;
    w::keyboardClose();w::closeModal();hideToast();

    if(s.auth_active && s.auth_action!=PasscodeAction::Change)s.auth_discard=true;
    clearEnrollment();if(s.pin_ta)lv_textarea_set_text(s.pin_ta,"");
    if(!s.locked){s.locked=true;s.be->locked();refreshOpportunity();}
    s.pin_visible=false;s.menu_open=false;s.sos_open=true;
    if(s.app)closeApp();
    present();
}

struct SlideTrack {
    EmergencySlide gesture;
    lv_obj_t* knob=nullptr;
    int position=2;
};
void slideTrackEvent(lv_event_t* e) {
    auto* data=static_cast<SlideTrack*>(lv_event_get_user_data(e));
    const auto code=lv_event_get_code(e);
    if(code==LV_EVENT_DELETE){delete data;return;}
    auto* track=lv_event_get_target(e);
    const auto position=[&](int left) {
        const int before=data->position;
        if(before==left) return;
        data->position=left;
        lv_obj_set_x(data->knob,left);
    };
    if(code==LV_EVENT_PRESS_LOST){data->gesture.cancel();position(2);return;}
    if(code!=LV_EVENT_PRESSED && code!=LV_EVENT_PRESSING && code!=LV_EVENT_RELEASED)return;
    auto* indev=lv_indev_get_act();
    if(!indev || lv_indev_get_type(indev)!=LV_INDEV_TYPE_POINTER){
        data->gesture.cancel();
        position(2);
        return;
    }
    lv_point_t pt;lv_indev_get_point(indev,&pt);lv_area_t a;lv_obj_get_coords(track,&a);
    const int x=pt.x-a.x1,y=pt.y-a.y1,width=lv_obj_get_width(track),height=lv_obj_get_height(track);
    if(code==LV_EVENT_PRESSED) data->gesture.start(x,y,width,height);
    if(code==LV_EVENT_PRESSING && data->gesture.move(x,y,width,height))
        position(std::max(2,std::min(width-height+2,x-height/2+2)));
    if(code==LV_EVENT_RELEASED){
        const bool ok=data->gesture.release(x,y,width,height);
        position(2);
        if(ok) defer([]{
            if(s.fall_countdown.active){s.fall_countdown.cancel();s.m.motion.result="SOS cancelled";s.fall_seconds=nullptr;present();}
        });
    }
}
// The fall countdown uses the widget gesture. Unlock and SOS
// consume controller reports directly, even between two display updates.
lv_obj_t* slideTrack(lv_obj_t* parent,SlideAction action,const char* text,const char* symbol,bool enabled) {
    const bool unlock=action==SlideAction::Unlock;
    const int height=action==SlideAction::CancelFall ? 58 : unlock ? 46 : 54;
    auto* track=lv_obj_create(parent);
    lv_obj_remove_style_all(track);
    lv_obj_set_size(track,216,height);
    lv_obj_set_style_bg_color(track,theme::paper(),0);
    lv_obj_set_style_bg_opa(track,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(track,1,0);
    lv_obj_set_style_border_color(track,theme::ink(),0);
    lv_obj_set_style_radius(track,height/2,0);
    lv_obj_clear_flag(track,LV_OBJ_FLAG_SCROLLABLE);
    auto* label=lv_label_create(track);
    lv_obj_remove_style_all(label);
    auto* font=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0);
    if(unlock && lv_txt_get_width(text,std::strlen(text),font,0,LV_TEXT_FLAG_NONE)>156)
        font=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,0);
    lv_obj_set_style_text_font(label,font,0);
    lv_obj_set_width(label,unlock ? 157 : 151);
    lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);
    lv_label_set_long_mode(label,LV_LABEL_LONG_WRAP);
    lv_label_set_text(label,text);
    lv_obj_align(label,LV_ALIGN_RIGHT_MID,-7,0);
    auto* knob=lv_obj_create(track);
    lv_obj_remove_style_all(knob);
    const int diameter=height-2*UnlockSlide::inset;
    lv_obj_set_size(knob,diameter,diameter);
    lv_obj_set_style_radius(knob,LV_RADIUS_CIRCLE,0);
    lv_obj_set_style_border_width(knob,2,0);
    lv_obj_set_style_bg_color(knob,unlock ? theme::ink() : theme::paper(),0);
    lv_obj_set_style_bg_opa(knob,LV_OPA_COVER,0);
    lv_obj_set_style_border_color(knob,theme::ink(),0);
    lv_obj_set_pos(knob,UnlockSlide::inset-1,UnlockSlide::inset-1);
    lv_obj_clear_flag(knob,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    auto* glyph=lv_label_create(knob);
    lv_obj_set_style_text_font(glyph,theme::kFontStatus,0);
    lv_obj_set_style_text_color(glyph,unlock ? theme::paper() : theme::ink(),0);
    lv_label_set_text(glyph,enabled?symbol:LV_SYMBOL_CLOSE);
    lv_obj_center(glyph);
    if(enabled && action==SlideAction::CancelFall) {
        auto* data=new SlideTrack{};
        data->knob=knob;
        lv_obj_add_flag(track,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_PRESS_LOCK);
        lv_obj_add_event_cb(track,slideTrackEvent,LV_EVENT_ALL,data);
    } else lv_obj_clear_flag(track,LV_OBJ_FLAG_CLICKABLE);
    return track;
}

void buildSos() {
    s.sos_row=-1;
    lv_obj_clean(s.sos_scr);w::newPageGroup();
    auto* c=content(s.sos_scr,false);
    lv_obj_set_flex_flow(c,LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c,LV_FLEX_ALIGN_START,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_top(c,8,0);lv_obj_set_style_pad_row(c,6,0);
    const auto* font=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0);
    auto* title=w::label(c,TR("Emergency"),theme::kFontTitle,false);lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);
    auto* instruction=w::label(c,TR("Slide right to act.\nCalls may enable LTE."),font,true);
    lv_obj_set_style_text_align(instruction,LV_TEXT_ALIGN_CENTER,0);
    const char* labels[]={TR("Call emergency contact"),TR("Call 112"),TR("Power off")};
    const char* symbols[]={LV_SYMBOL_CALL,LV_SYMBOL_WARNING,LV_SYMBOL_POWER};
    const bool enabled[]={s.m.features.cellular&&net::validEmergencyContact(s.m.settings.emergency_contact),
                         s.m.features.emergency_call,true};
    for(unsigned i=0;i<3;++i){
        const auto action=i==0 ? SlideAction::Contact : i==1 ? SlideAction::Emergency : SlideAction::Power;
        const auto* label=enabled[i]?labels[i]:i==0?TR("No emergency contact"):TR("112 unavailable");
        auto* track=slideTrack(c,action,label,symbols[i],enabled[i]);
        s.sos_tracks[i]=enabled[i] ? track : nullptr;
    }
    auto* cancel=w::button(c,TR("Cancel"),[]{defer(dismissSos);});lv_obj_set_size(cancel,110,34);lv_obj_set_style_text_font(cancel,font,0);
}
void enterSleep(){
    if(!s.running||s.off||!s.locked||s.fall_countdown.active||s.m.call.state!=CallState::Idle)return;
    s.pin_visible=false;s.sleeping=true;s.sleep_since=s.now_ms;s.last_motion_wake=s.m.motion.wake_event;
    refreshOpportunity();present();
}
void wakeSleep(){
    if(!s.sleeping)return;
    s.sleeping=false;s.pin_visible=false;s.face_dirty=true;activity();present();
}
void buildSleep(){
    lv_obj_clean(s.sleep_scr);w::newPageGroup();
    auto* c=content(s.sleep_scr,false);
    lv_obj_set_style_bg_color(c,theme::paper(),0);lv_obj_set_style_bg_opa(c,LV_OPA_COVER,0);
    quietArtwork(c,false);
    lv_obj_add_flag(c,LV_OBJ_FLAG_CLICKABLE);
    w::onClick(c,[]{defer(wakeSleep);});
}
void showFall(){
    if(s.off||s.fall_countdown.active||!s.m.settings.fall_detection)return;
    s.sleeping=false;s.sos_open=false;s.pin_visible=false;
    if(s.auth_active&&s.auth_action!=PasscodeAction::Change)s.auth_discard=true;
    clearEnrollment();w::keyboardClose();w::closeModal();hideToast();
    if(!s.locked){s.locked=true;s.be->locked();}
    s.fall_countdown.start(s.now_ms);s.fall_remaining=10;s.m.motion.result="Possible fall detected";
    if(s.app)closeApp();
    s.be->alert(Alert::Fall);present();
}
void buildFall(){
    lv_obj_clean(s.fall_scr);w::newPageGroup();auto* c=content(s.fall_scr,false);
    lv_obj_set_flex_flow(c,LV_FLEX_FLOW_COLUMN);lv_obj_set_flex_align(c,LV_FLEX_ALIGN_START,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_top(c,12,0);lv_obj_set_style_pad_row(c,10,0);
    auto* font=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0);
    auto* heading=w::label(c,TR("Possible fall"),theme::kFontTitle,false);lv_obj_set_width(heading,216);lv_obj_set_style_text_align(heading,LV_TEXT_ALIGN_CENTER,0);
    s.fall_seconds=w::label(c,std::to_string(s.fall_countdown.remaining(s.now_ms)),theme::kFontHuge,false);
    lv_obj_set_width(s.fall_seconds,216);lv_obj_set_style_text_align(s.fall_seconds,LV_TEXT_ALIGN_CENTER,0);
    auto* msg=w::label(c,TR("SOS to saved contacts.\nSlide right to cancel."),font,true);lv_obj_set_width(msg,216);lv_obj_set_style_text_align(msg,LV_TEXT_ALIGN_CENTER,0);
    slideTrack(c,SlideAction::CancelFall,TR("Cancel SOS"),LV_SYMBOL_RIGHT);
}
// The unlocked Phone application has its own confirmation.
void emergencyPrompt(const std::string& number) {
    if (s.locked || !s.m.features.emergency_call || s.m.call.state!=CallState::Idle) return;
    const auto send=[number]{
        if(!s.locked && !s.off && s.m.features.emergency_call && s.m.call.state==CallState::Idle)
            s.be->emergencyCall(number);
    };
    if(number=="112")
        w::confirm(TR("Emergency call"),TR("Call 112 only in a real emergency. This temporarily enables the cellular modem, even in radio silence. Use another working phone if this device fails."),TR("Call 112"),send,TR("Cancel"));
    else
        w::confirm(TR("Emergency call"),number,TR(LV_SYMBOL_CALL " Call"),send,TR("Cancel"));
}

// This page has no editable text area and never reads the ordinary dialler,
// history or contacts. The only path out to the modem is the call button.
constexpr const char* kEmergencyButton="Emergency";

void openEmergencyDial(){
    if(!s.running || !s.locked || s.off || s.shown!=Screen::Pin || !s.pin_visible ||
       !s.m.features.emergency_call || s.m.call.state!=CallState::Idle || w::modalOpen()) return;
    if(s.auth_active && s.auth_action!=PasscodeAction::Change) s.auth_discard=true;
    if(s.pin_ta) lv_textarea_set_text(s.pin_ta,"");
    clearEnrollment();
    s.pin_msg.clear();
    s.pin_visible=false;
    s.emergency_open=true;
    activity();
    present();
}

void cancelEmergencyDial(){
    if(!s.emergency_open || s.shown!=Screen::EmergencyDial) return;
    s.emergency_open=false;
    s.pin_visible=true;
    s.pin_msg.clear();
    activity();
}

void updateEmergencyDisplay(bool refused=false){
    if(!s.emergency_display) return;
    auto* label=s.emergency_display;
    const bool hint=refused || s.emergency_invalid || s.emergency_digits.empty();
    lv_obj_set_style_text_font(label,theme::fontFor(0,hint?theme::FontRole::Small:theme::FontRole::Title,0),0);
    lv_label_set_text(label,refused || s.emergency_invalid ? TR("Number not allowed") :
                      hint ? TR("Emergency numbers only") : s.emergency_digits.c_str());
}

void emergencyKey(uint32_t key){
    if(!s.emergency_open || s.shown!=Screen::EmergencyDial || !s.locked) return;
    activity();
    if(key==LV_KEY_ESC){cancelEmergencyDial();return;}
    if(key==LV_KEY_BACKSPACE){
        if(s.emergency_invalid) s.emergency_digits.clear();
        else if(!s.emergency_digits.empty()) s.emergency_digits.pop_back();
        s.emergency_invalid=false;
    }else if(!s.emergency_invalid){
        // Never truncate an input into a valid short number. Reject the
        // entire sequence until an explicit edit, including on overflow.
        // Keep dial symbols visible for editing. Exact matching in
        // placeEmergencyCall rejects a number containing any of them.
        if(((key>='0' && key<='9') || key=='*' || key=='#' || key=='+') && s.emergency_digits.size()<10)
            s.emergency_digits.push_back(char(key));
        else s.emergency_invalid=true;
    }
    updateEmergencyDisplay();
}

void placeEmergencyCall(){
    if(!s.running || !s.locked || s.off || s.shown!=Screen::EmergencyDial || !s.emergency_open ||
       s.m.call.state!=CallState::Idle || w::modalOpen() || !s.m.features.emergency_call ||
       s.sos_open || s.fall_countdown.active || s.be->alarmBook.ring() || pendingWarning()) return;
    const auto& st=s.m.status;
    if(s.emergency_invalid || !modem::emergency::allowed(s.emergency_digits,st.modem==ModemState::NoSim,
                                                        st.onNetwork()?st.plmn:std::string{})){
        updateEmergencyDisplay(true);
        return;
    }
    const auto number=s.emergency_digits;
    s.emergency_open=false;
    s.be->emergencyCall(number);
}

void buildEmergencyDial(){
    lv_obj_clean(s.emergency_scr);
    w::newPageGroup();
    auto* c=content(s.emergency_scr,false);
    auto* title=w::label(c,TR("Emergency call"),theme::fontFor(0,theme::FontRole::Emphasis,0),false);
    lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_align(title,LV_ALIGN_TOP_MID,0,22);
    s.emergency_display=w::label(c,"",theme::kFontBody,false);
    lv_obj_set_size(s.emergency_display,172,32);
    lv_obj_set_style_pad_hor(s.emergency_display,0,0);
    lv_obj_set_style_text_align(s.emergency_display,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_align(s.emergency_display,LV_ALIGN_TOP_LEFT,6,70);
    updateEmergencyDisplay();
    auto* erase=w::phoneErase(c,[]{ emergencyKey(LV_KEY_BACKSPACE); },[]{
        activity();
        s.emergency_invalid=false;
        s.emergency_digits.clear();
        updateEmergencyDisplay();
    });
    lv_obj_align(erase,LV_ALIGN_TOP_RIGHT,-10,63);
    auto* pad=w::phoneKeypad(c,[]{ emergencyKey('+'); });
    lv_obj_align(pad,LV_ALIGN_TOP_MID,0,w::kPhonePadTop);
    w::on(pad,LV_EVENT_VALUE_CHANGED,[pad]{
        const char* key=lv_btnmatrix_get_btn_text(pad,lv_btnmatrix_get_selected_btn(pad));
        if(key) emergencyKey(*key);
    });
    auto* cancel=w::button(c,TR("Cancel"),[]{defer(cancelEmergencyDial);});
    auto* call=w::button(c,TR(LV_SYMBOL_CALL " Call"),[]{
        // A later edit must not change the destination of a queued tap.
        defer([digits=s.emergency_digits,invalid=s.emergency_invalid]{
            if(digits==s.emergency_digits && invalid==s.emergency_invalid) placeEmergencyCall();
        });
    },true);
    for(auto* b:{cancel,call}){
        lv_obj_set_size(b,102,42);
        lv_obj_set_style_text_font(b,theme::fontFor(0,theme::FontRole::Body,0),0);
    }
    lv_obj_align(cancel,LV_ALIGN_BOTTOM_LEFT,14,-11);
    lv_obj_align(call,LV_ALIGN_BOTTOM_RIGHT,-14,-11);
}

void buildPin() {

    if (s.pin_ta) lv_textarea_set_text(s.pin_ta, "");
    lv_obj_clean(s.pin_scr);
    w::newPageGroup();
    lv_obj_t* c = content(s.pin_scr, false);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 6, 0);

    lv_obj_t* t = w::label(c, s.be->passcodeState() == PasscodeState::Missing ? TR("Set passcode") : TR("Unlock"), theme::kFontTitle, false);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);

    if (s.auth_active) {
        s.pin_ta=nullptr;
        auto* msg=w::label(c,s.pin_msg.empty()?TR("Checking code..."):s.pin_msg,theme::kFontBody,true);
        lv_obj_set_width(msg,216);
        lv_obj_set_style_text_align(msg,LV_TEXT_ALIGN_CENTER,0);
        // Keep both actions in view while the code is being checked.
        const auto pack=theme::selectedFontPack();
        for (auto* font : {theme::kFontBody, theme::kFontSmall,
                           theme::fontFor(pack,theme::FontRole::Small,1),
                           theme::fontFor(pack,theme::FontRole::Small,0)}) {
            lv_obj_set_style_text_font(msg,font,0);
            lv_point_t bounds{};
            lv_txt_get_size(&bounds,lv_label_get_text(msg),font,
                lv_obj_get_style_text_letter_space(msg,0),lv_obj_get_style_text_line_space(msg,0),
                216-lv_obj_get_style_pad_left(msg,0)-lv_obj_get_style_pad_right(msg,0),LV_TEXT_FLAG_NONE);
            if (bounds.y<=160) break;
        }
        auto* cancel=w::button(c,TR("Cancel"),[] { s.auth_discard=true; s.pin_visible=false; });
        lv_obj_set_width(cancel,176);
        if (s.m.features.emergency_call) {
            auto* emergency=w::button(c,kEmergencyButton,[]{defer(openEmergencyDial);});
            lv_obj_set_width(emergency,176);
        }
        s.pin_dirty=false;
        return;
    }
    s.pin_ta = w::textarea(c, s.first_passcode.empty() ? TR("Passcode") : TR("Repeat passcode"), true);
    lv_obj_set_width(s.pin_ta, 208);
    lv_textarea_set_password_mode(s.pin_ta, true);
    lv_obj_add_flag(s.pin_ta,LV_OBJ_FLAG_USER_2);
    lv_textarea_set_password_show_time(s.pin_ta, 0);
    lv_textarea_set_max_length(s.pin_ta, security::kLimitLength);
    // All three input paths write to this field. A focus change, an empty
    // backspace or a keyboard switch must not extend the initial deadline.
    w::on(s.pin_ta, LV_EVENT_VALUE_CHANGED, [] {
        if(s.awaiting_first_char && s.pin_ta && *lv_textarea_get_text(s.pin_ta))
            s.awaiting_first_char=false;
    });
    lv_obj_set_style_text_align(s.pin_ta, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t* msg = w::label(c, s.pin_msg.empty() ? (s.be->passcodeState() == PasscodeState::Missing ? TR("6 digits or longer passphrase") : TR("Use the keyboard or keypad")) : s.pin_msg, theme::kFontSmall, false);
    lv_obj_set_style_text_align(msg, LV_TEXT_ALIGN_CENTER, 0);

    static const char* kPad[] = {"1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n",
                                 LV_SYMBOL_BACKSPACE, "0", LV_SYMBOL_OK, ""};
    lv_obj_t* pad = lv_btnmatrix_create(c);
    lv_btnmatrix_set_map(pad, kPad);
    w::keypadStyle(pad);
    lv_obj_set_size(pad, 204, 148);
    lv_obj_set_style_pad_all(pad, 2, 0);
    lv_obj_set_style_pad_gap(pad, 4, 0);
    lv_obj_set_style_text_font(pad, theme::kFontTitle, 0);
    w::keyboardAlternative(s.pin_ta,pad);
    lv_group_remove_obj(pad);
    w::on(pad, LV_EVENT_VALUE_CHANGED, [pad] {
        const char* txt = lv_btnmatrix_get_btn_text(pad, lv_btnmatrix_get_selected_btn(pad));
        if (!txt || !s.pin_ta) return;
        s.last_activity = s.now_ms;
        if (std::string(txt) == LV_SYMBOL_BACKSPACE) {
            if (*lv_textarea_get_text(s.pin_ta)) lv_textarea_del_char(s.pin_ta);
            else if (s.be->passcodeState()==PasscodeState::Enrolled && !s.auth_active) {
                // Leave the active matrix alive until LVGL finishes this event.
                s.pin_visible=false;
                s.pin_msg.clear();
                refreshOpportunity();
            }
        }
        else if (std::string(txt) == LV_SYMBOL_OK) defer(tryUnlock);
        else lv_textarea_add_text(s.pin_ta, txt);
    });
    if (s.m.features.emergency_call) {
        auto* emergency = w::button(c, kEmergencyButton, [] { defer(openEmergencyDial); });
        lv_obj_set_width(emergency, 176);
    }
    lv_group_focus_obj(s.pin_ta);
    s.pin_dirty = false;
}

void buildMenu() {
    s.menu_bt_connected = s.be->btPhase() == bt::Phase::Connected;
    const int focus=w::focusedIndex();
    lv_obj_clean(s.menu_scr);
    w::newPageGroup();
    auto* pg=w::page(content(s.menu_scr));
    w::header(pg,s.menu_group ? TR(groupNames[s.menu_group]) : TR("Applications"));
    auto* body=w::scrollBody(pg);
    lv_obj_set_style_pad_all(body,0,0);
    lv_obj_set_style_pad_row(body,0,0);
    auto* grid=lv_obj_create(body);lv_obj_remove_style_all(grid);
    lv_obj_set_size(grid,240,LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(grid,6,0);
    lv_obj_set_style_pad_column(grid,4,0);lv_obj_set_style_pad_row(grid,0,0);
    lv_obj_set_flex_flow(grid,LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_clear_flag(grid,LV_OBJ_FLAG_SCROLLABLE);
    const unsigned begin=starts[s.menu_group],end=starts[s.menu_group+1];
    constexpr int tileWidth=112;
    auto fits=[&](const lv_font_t* f) {
        for(unsigned i=begin;i<end;++i) {
            const auto& t=tiles[i];App* a=t.id?findApp(t.id):nullptr;const char* n=t.group?TR(t.name):a?a->name():"";
            if(lv_txt_get_width(n,std::strlen(n),f,0,LV_TEXT_FLAG_NONE)>tileWidth)
                return false;
        }
        return true;
    };
    const lv_font_t* labelFont=theme::kFontEmphasis;
    if(!fits(labelFont)) labelFont=theme::kFontBody;
    if(!fits(labelFont)) labelFont=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0);

    const bool fourRows = end - begin > 6;
    if(fourRows) labelFont=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,0);
    const int tileHeight = fourRows ? 63 :
        std::max(73, int(lv_font_get_line_height(theme::kFontIcons)) + int(lv_font_get_line_height(labelFont)) + 5);
    auto tile=[grid,labelFont,tileHeight](const Tile& t,App* app) {
        auto* button=w::button(grid,"",[t]{activateTile(t);});
        lv_obj_clean(button);lv_obj_set_size(button,tileWidth,tileHeight);
        lv_obj_set_style_border_width(button,0,0);
        lv_obj_set_style_border_width(button,0,LV_STATE_FOCUS_KEY);
        lv_obj_set_style_outline_width(button,0,LV_STATE_FOCUS_KEY);
        lv_obj_set_style_border_side(button,LV_BORDER_SIDE_BOTTOM,LV_STATE_FOCUS_KEY);
        lv_obj_set_style_radius(button,6,0);
        lv_obj_set_style_pad_all(button,0,0);
        auto* glyph=lv_label_create(button);lv_obj_remove_style_all(glyph);
        lv_obj_set_style_text_font(glyph,theme::kFontIcons,0);
        lv_label_set_text(glyph,statusGlyph(0xe100+t.glyph).c_str());lv_obj_align(glyph,LV_ALIGN_TOP_MID,0,0);
        auto* label=lv_label_create(button);lv_obj_remove_style_all(label);
        lv_obj_set_style_text_font(label,labelFont,0);
        lv_obj_set_width(label,tileWidth);lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);
        lv_label_set_long_mode(label,LV_LABEL_LONG_WRAP);
        lv_label_set_text(label,t.group?TR(t.name):app->name());lv_obj_align(label,LV_ALIGN_BOTTOM_MID,0,tileHeight==63?0:-5);
        if(s.m.settings.show_shortcuts&&t.key){
            auto* key=lv_label_create(button);lv_obj_remove_style_all(key);
            lv_obj_set_style_text_font(key,theme::kFontStatus,0);
            char ch[2]={char(std::toupper(static_cast<unsigned char>(t.key))),0};lv_label_set_text(key,ch);
            lv_obj_set_style_border_width(key,1,0);lv_obj_set_style_radius(key,3,0);
            lv_obj_set_style_pad_hor(key,3,0);lv_obj_align(key,LV_ALIGN_TOP_LEFT,2,4);
        }

        uint32_t count=app?app->badge():0;
        if(t.group)for(unsigned j=starts[t.group];j<starts[t.group+1];j++)if(auto* a=findApp(tiles[j].id))count+=a->badge();
        if(count) {
            auto* cap=lv_label_create(button);lv_obj_remove_style_all(cap);
            lv_obj_set_style_text_font(cap,theme::kFontStatus,0);
            lv_obj_set_style_border_color(cap,theme::ink(),0);
            lv_obj_set_style_border_width(cap,1,0);lv_obj_set_style_radius(cap,7,0);
            lv_obj_set_style_pad_hor(cap,4,0);lv_label_set_text(cap,count>99?"99+":std::to_string(count).c_str());
            lv_obj_align(cap,LV_ALIGN_TOP_RIGHT,-2,3);
        }
    };
    for(unsigned i=begin;i<end;i++){
        const auto& t=tiles[i];App* a=t.id?findApp(t.id):nullptr;
        if(t.group||(a&&a->available()))tile(t,a);
    }
    w::focusIndex(focus);s.menu_dirty=false;
}

void stopCallNote(bool pause){
 if(s.callNote&&!s.callSaving){
  s.be->utilityStop(2);s.callSaving=true;s.call_dirty=true;
 }
 s.callPaused=pause;
 if(!pause)s.callElapsed=0;
}
void requestCallNote(bool automatic){
 auto st=s.be->callStatus();auto& c=s.m.call;
 if(s.locked||s.callNote||c.state!=CallState::Active||c.muted||!s.m.settings.mic||!st.leg||!st.supported)return;
 calls::Policy p;if(!s.be->callPolicy(p,false))return;
 auto decision=calls::decide(p,automatic,st.incoming,s.m.contacts,c.number);
 if(decision==calls::Decision::Block)return;
 if(!s.m.status.storage_ok){s.callError=true;s.call_dirty=true;return;}
 const auto start=[token=st.leg,number=c.number,automatic,decision]{
  auto now=s.be->callStatus();calls::Policy cfg;
  if(s.callNote||s.locked||s.m.call.state!=CallState::Active||s.m.call.muted||now.leg!=token||
     s.m.call.number!=number||!s.be->callPolicy(cfg,false)||
     calls::decide(cfg,automatic,now.incoming,s.m.contacts,number)==calls::Decision::Block)return;
  s.callNote=s.be->recordCall(token,decision==calls::Decision::Ask);s.callToken=token;s.callError=!s.callNote;
  s.callPaused=false;s.callSaving=false;s.call_dirty=true;
 };
 if(decision==calls::Decision::Ask){
  if(!w::modalOpen())w::confirm(TR("Call recording"),TR("I confirm I have obtained all necessary permissions for this call."),TR("Confirm"),start);
 }else start();
}
void updateCallNote(){
 if(!s.callNote&&s.m.call.state!=CallState::Active){
  s.callToken=s.callSeen=s.callElapsed=0;s.callPaused=s.callError=false;return;
 }
 auto st=s.be->callStatus();auto& c=s.m.call;
 if(s.callNote){
  if(!s.callSaving&&(c.state!=CallState::Active||c.muted||!s.m.settings.mic||s.callToken!=st.leg))stopCallNote(false);
  if(st.phase!=s.callPhase){s.callPhase=st.phase;s.call_dirty=true;}
  if(s.be->utilityStatus(2)!=1){
   if(s.callPaused)s.callElapsed+=st.seconds;
   s.callNote=s.callSaving=false;s.call_dirty=true;
   s.callError=st.phase!=calls::Phase::Saved;
   if(s.callError){s.callPaused=false;toast(TR("Call recording"),st.phase==calls::Phase::Residual?TR("Check modem storage"):st.phase==calls::Phase::MixedUnavailable?TR("Modem did not confirm mode 3"):TR("Recording failed"));}
  }
 }
 if(c.state!=CallState::Active){if(!s.callNote)s.callToken=0;s.callSeen=0;s.callElapsed=0;s.callPaused=s.callError=false;return;}
 if(!st.leg||c.muted){s.callPaused=false;return;}
 if(st.leg!=s.callSeen){
  s.callSeen=st.leg;s.call_dirty=true;
  if(!s.callNote&&!s.callToken)requestCallNote(true);
 }
 if(s.shown==Screen::Call&&s.recTime&&s.callNote&&!s.callSaving&&st.phase==calls::Phase::Recording&&
    s.now_ms-s.callRefresh>=1000&&lv_obj_is_valid(s.recTime)){
  s.callRefresh=s.now_ms;
  unsigned t=s.callElapsed+st.seconds;char b[32];std::snprintf(b,sizeof b,"REC  %02u:%02u",t/60,t%60);
  if(std::string(lv_label_get_text(s.recTime))!=b)lv_label_set_text(s.recTime,b);
 }
}
void refreshTones() {
    if (!s.tone_display) return;
    const auto digits=s.dtmf.size()>10 ? "..." + s.dtmf.substr(1) : s.dtmf;
    lv_label_set_text(s.tone_display,digits.empty() ? TR("Tones: -") : (TR("Tones: ") + digits).c_str());
}

// A tone changes only the readout. Keep the matrix alive for the next
// touch, and bound the readout even during a very long call.
void sendTone(char key) {
    if (s.shown!=Screen::Call || s.m.call.state!=CallState::Active ||
        !((key>='0' && key<='9') || key=='*' || key=='#')) return;
    s.be->dtmf(key);
    if (s.dtmf.size()==11) s.dtmf.erase(0,1);
    s.dtmf+=key;
    if (!s.dtmf_pad) s.dtmf_pad=s.call_dirty=true;
    else refreshTones();
}

void hideTones() {
    if (s.dtmf_pad) {
        s.dtmf_pad=false;
        s.call_dirty=true;
    }
}

void endCall() {
    if(s.callNote){s.be->utilityStop(2);s.callSaving=true;s.call_dirty=true;}
    s.be->hangUp();
}

void buildCall() {
    s.recTime=nullptr;
    s.tone_display=nullptr;
    lv_obj_clean(s.call_scr);
    w::newPageGroup();
    const Call& call = s.m.call;
    s.displayed_call_volte = s.m.status.call_volte;
    const bool showTones = s.dtmf_pad && call.state == CallState::Active;
    lv_obj_t* c = content(s.call_scr);
    if (!showTones) {
        lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_all(c, 6, 0);
        lv_obj_set_style_pad_row(c, 4, 0);
    }

    auto fit = [](const std::string& txt, const lv_font_t* wanted, int width) {
        const auto pack = theme::selectedFontPack();
        const lv_font_t* choices[] = {wanted, theme::fontFor(pack,theme::FontRole::Body,1),
            theme::fontFor(pack,theme::FontRole::Small,1), theme::fontFor(pack,theme::FontRole::Small,0)};
        for (auto* f:choices)
            if (lv_txt_get_width(txt.c_str(),txt.size(),f,0,LV_TEXT_FLAG_NONE)<=width) return f;
        return choices[3];
    };
    auto center = [fit](lv_obj_t* parent, const std::string& txt, const lv_font_t* f) {
        f = fit(txt, f, 214);
        lv_obj_t* l = w::label(parent, txt, f, false);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        return l;
    };

    std::string state;
    switch (call.state) {
        case CallState::Incoming: state = TR("Incoming call"); break;
        case CallState::Dialing: state = call.preparing ? TR("Starting modem...") : TR("Calling..."); break;
        case CallState::Alerting: state = TR("Ringing..."); break;
        case CallState::Active: {

            const int64_t now = s.be->now();
            const int mins = (call.started > 0 && now > call.started) ? int((now - call.started) / 60) : 0;
            state = TR("On call · ") + std::to_string(mins) + " min";
            break;
        }
        case CallState::Idle: break;
    }
    if(s.callNote){
      const unsigned elapsed=s.callElapsed+s.be->callStatus().seconds;
      char b[32];std::snprintf(b,sizeof b,"REC  %02u:%02u",elapsed/60,elapsed%60);
      state=s.callPhase==calls::Phase::Saving?TR("Saving..."):s.callPhase==calls::Phase::Preparing?TR("Starting..."):b;
    } else if (s.callPaused) state=TR("Paused");
    else if (s.callError) state=!s.m.status.storage_ok ? TR("No microSD card") :
        s.callPhase==calls::Phase::MixedUnavailable ? TR("Modem did not confirm mode 3") : TR("Recording failed");
    const bool emergency=modem::emergency::known(call.number);
    auto* status=center(c,showTones && emergency ? TR("Emergency • cellular") : state,theme::kFontBody);
    if (s.callNote) s.recTime=status;
    if (call.state == CallState::Active && !showTones && !emergency)
        center(c, std::string(TR("VoLTE")) + " · " + cellular::observed(s.displayed_call_volte), theme::kFontSmall);
    const bool privateCaller = s.locked && call.state!=CallState::Incoming && !emergency;
    auto* caller=center(c, privateCaller ? TR("Private") : (call.name.empty() || (s.locked && emergency)) ? (call.number.empty()?TR("Unknown caller"):call.number) : call.name, theme::kFontTitle);
    if (showTones) {
        // Replace the audio controls for the duration of this view only.
        // Align the keys to the same physical coordinates as both diallers.
        lv_obj_align(status,LV_ALIGN_TOP_MID,0,1);
        lv_obj_align(caller,LV_ALIGN_TOP_MID,0,28);
        s.tone_display=center(c,"",theme::fontFor(0,theme::FontRole::Emphasis,0));
        lv_obj_align(s.tone_display,LV_ALIGN_TOP_MID,0,62);
        refreshTones();
        auto* pad=w::phoneKeypad(c,{});
        lv_obj_align(pad,LV_ALIGN_TOP_MID,0,w::kPhonePadTop-w::kBarH);
        w::on(pad,LV_EVENT_VALUE_CHANGED,[pad] {
            const char* t=lv_btnmatrix_get_btn_text(pad,lv_btnmatrix_get_selected_btn(pad));
            if(t) sendTone(*t);
        });
        auto* hide=w::button(c,TR("Hide keys"),hideTones);
        auto* end=w::button(c,TR(LV_SYMBOL_CLOSE " Hang up"),endCall,true);
        for (auto* b:{hide,end}) {
            lv_obj_set_size(b,112,44);
            lv_obj_set_style_pad_all(b,0,0);
            auto* l=lv_obj_get_child(b,0);
            lv_obj_set_style_text_font(l,fit(lv_label_get_text(l),theme::kFontBody,104),0);
        }
        lv_obj_align(hide,LV_ALIGN_BOTTOM_LEFT,4,-9);
        lv_obj_align(end,LV_ALIGN_BOTTOM_RIGHT,-4,-9);
        s.call_dirty=false;
        return;
    }
    if (!privateCaller && !emergency && !call.name.empty()) center(c, call.number, theme::kFontBody);
    if (emergency) center(c, TR("Emergency • cellular"), theme::kFontSmall);
    else if(s.locked && !s.m.settings.emergency_contact.empty() && call.number==s.m.settings.emergency_contact)center(c,TR("Emergency contact"),theme::kFontSmall);
    if (call.preparing) {
        auto* waiting = w::label(c, TR("Waiting for modem. No call connected yet."), theme::kFontBody);
        lv_obj_set_style_text_align(waiting, LV_TEXT_ALIGN_CENTER, 0);
        auto* cancel = w::button(c, TR("Cancel request"), [] { s.be->hangUp(); }, true);
        lv_obj_set_width(cancel, 176);
        s.call_dirty = false;
        return;
    }

    std::string audio = TR(LV_SYMBOL_VOLUME_MAX " Speakerphone · vol ") + std::to_string(call.volume);
    if (call.muted) audio += TR(" · muted");
    center(c, audio, theme::kFontSmall);

    if (call.state == CallState::Incoming) {
        lv_obj_t* r = w::buttonRow(c);
        lv_obj_t* no = w::button(r, TR(LV_SYMBOL_CLOSE " Decline"), [] { s.be->hangUp(); });
        lv_obj_t* yes = w::button(r, TR(LV_SYMBOL_CALL " Answer"), [] { s.be->answer(); }, true);
        for (auto* b:{no,yes}) {
            lv_obj_set_size(b,104,42);
            auto* label = lv_obj_get_child(b,0);
            lv_obj_set_style_text_font(label,fit(lv_label_get_text(label),theme::kFontEmphasis,96),0);
        }
        auto* voicemail=w::button(c,TR("Voicemail"),[]{
          w::confirm(TR("Voicemail"),TR("Declines this call. Voicemail requires carrier call forwarding on busy."),TR("Continue"),[]{s.be->hangUp();});
        });
        lv_obj_set_width(voicemail,214);
        lv_group_focus_obj(yes);
    } else {
        lv_obj_t* r = w::buttonRow(c);
        if (call.state == CallState::Active)
            w::button(r, call.muted ? TR("Unmute") : TR("Mute"), [] { s.be->setMute(!s.m.call.muted); });
        w::button(r, "Vol -", [] {
            if (s.m.call.volume > 0) s.be->setVolume(uint8_t(s.m.call.volume - 1));
        });
        w::button(r, "Vol +", [] {
            if (s.m.call.volume < 5) s.be->setVolume(uint8_t(s.m.call.volume + 1));
        });
        if (call.state == CallState::Active) {
            if(s.callNote&&!s.callSaving&&!s.locked)w::button(r,TR("Pause"),[]{stopCallNote(true);});
            w::button(r, TR("Keys"), [] { s.dtmf_pad=s.call_dirty=true; });
        }
        calls::Policy options;
        auto native=s.be->callStatus();
        const bool canRecord=call.state==CallState::Active&&
            (s.callNote||(!s.locked&&s.m.settings.mic&&!call.muted&&native.leg&&native.supported&&
             s.be->callPolicy(options,false)&&calls::decide(options,false,native.incoming,s.m.contacts,call.number)!=calls::Decision::Block));
        auto* actions=canRecord?w::buttonRow(c):c;
        if(canRecord){
            auto* rec=w::button(actions,s.callNote?TR("Stop"):s.callPaused?TR("Resume"):TR("Record"),[]{
                if(s.callNote)stopCallNote(false);else requestCallNote(false);
            });
            lv_obj_set_width(rec,88);
            if(s.callSaving)lv_obj_add_state(rec,LV_STATE_DISABLED);
            auto* l=lv_obj_get_child(rec,0);
            lv_obj_set_style_text_font(l,fit(lv_label_get_text(l),theme::kFontSmall,78),0);
        }
        lv_obj_t* end = w::button(actions, TR(LV_SYMBOL_CLOSE " Hang up"), endCall, true);
        lv_obj_set_width(end, canRecord?124:160);
        if(canRecord){
            auto* l=lv_obj_get_child(end,0);
            lv_obj_set_style_text_font(l,fit(lv_label_get_text(l),theme::kFontBody,110),0);
        }
    }
    s.call_dirty = false;
}

PublicWarning* pendingWarning() {
    for (auto& w : s.m.warnings)
        if (!w.acknowledged) return &w;
    return nullptr;
}

void acknowledgeWarning() {
    if (PublicWarning* pw = pendingWarning()) {
        pw->acknowledged = true;
        s.be->acknowledgeWarning(pw->id);
    }
}

void buildWarning() {
    lv_obj_clean(s.warn_scr);
    w::newPageGroup();
    const PublicWarning* pw = pendingWarning();
    if (!pw) return;
    lv_obj_t* c = content(s.warn_scr);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(c, 6, 0);
    lv_obj_set_style_pad_row(c, 4, 0);
    w::label(c, TR(LV_SYMBOL_WARNING " Public warning"), theme::kFontTitle, true);
    char meta[64];
    std::snprintf(meta, sizeof meta, TR("Cell broadcast, id %u"), unsigned(pw->message_id));
    std::string when = pw->time ? text::shortTime(pw->time, s.be->now()) + " - " + meta : std::string(meta);
    w::label(c, when, theme::kFontSmall, true);
    lv_obj_t* body = w::scrollBody(c);
    lv_obj_set_flex_grow(body, 1);
    w::label(body, pw->text, theme::kFontBody, true);
    lv_obj_t* ok = w::button(c, TR(LV_SYMBOL_OK " Read"), [] { defer(acknowledgeWarning); }, true);
    lv_obj_set_width(ok, 160);
    lv_group_focus_obj(ok);
    s.warn_dirty = false;
}

lv_obj_t*& screenObj(Screen sc) {
    static lv_obj_t* none = nullptr;
    switch (sc) {
        case Screen::Face: return s.face_scr;
        case Screen::Pin: return s.pin_scr;
        case Screen::EmergencyDial: return s.emergency_scr;
        case Screen::Menu: return s.menu_scr;
        case Screen::App: return s.app_scr;
        case Screen::Call: return s.call_scr;
        case Screen::Warning: return s.warn_scr;
        case Screen::Emergency: return s.sos_scr;
        case Screen::Sleep: return s.sleep_scr;
        case Screen::Fall: return s.fall_scr;
        case Screen::Alarm: return s.alarm_scr;
        default: return none;
    }
}

void buildAlarm(){
    lv_obj_clean(s.alarm_scr);w::newPageGroup();
    auto* c=content(s.alarm_scr,false);lv_obj_set_flex_flow(c,LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c,LV_FLEX_ALIGN_START,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_top(c,12,0);lv_obj_set_style_pad_row(c,10,0);
    auto* art=lv_label_create(c);lv_obj_remove_style_all(art);lv_obj_set_style_text_font(art,theme::kFontIcons,0);lv_label_set_text(art,statusGlyph(0xe11e).c_str());
    auto* title=w::label(c,TR("Alarm"),theme::kFontTitle,false);lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);
    auto* time=w::label(c,s.be->alarmBook.entries[s.be->alarmBook.active].clock(),theme::kFontHuge,false);lv_obj_set_style_text_align(time,LV_TEXT_ALIGN_CENTER,0);
    auto done=[](bool snooze){defer([snooze]{if(!s.be->dismissAlarm(snooze)){w::notice(TR("Unavailable"),TR("Could not save alarm. Try again."));return;}s.sleeping=false;s.pin_visible=false;s.face_dirty=true;activity();refreshOpportunity();present();if(s.be->alarmSavePending())w::notice(TR("Alarm changes not saved"),TR("Could not save alarm. Try again."));});};
    auto* snooze=w::button(c,TR("Snooze · 9 min"),[done]{done(true);});lv_obj_set_size(snooze,214,44);
    auto* stop=w::button(c,TR("Stop"),[done]{done(false);},true);lv_obj_set_size(stop,214,44);
}
void present() {
    if (!s.running || s.off) return;
    Screen want = s.fall_countdown.active             ? Screen::Fall
                : s.m.call.state != CallState::Idle ? Screen::Call
                : s.sos_open                        ? Screen::Emergency
                : s.be->alarmBook.ring()             ? Screen::Alarm
                : pendingWarning()                  ? Screen::Warning
                : s.sleeping                        ? Screen::Sleep
                : s.locked && s.emergency_open      ? Screen::EmergencyDial
                : s.locked                          ? (s.pin_visible ? Screen::Pin : Screen::Face)
                : s.app                             ? Screen::App
                : s.menu_open                       ? Screen::Menu
                                                    : Screen::Face;

    const bool light = (!s.locked && !idlePage()) || want == Screen::Pin || want==Screen::EmergencyDial || want==Screen::Emergency || want==Screen::Fall || want==Screen::Alarm || want==Screen::Call;
    if (!s.lighting_valid || s.lighting_awake != light) {
        s.lighting_valid=true; s.lighting_awake=light;
        s.be->setLightingAwake(light);
    }
    const Screen was = s.shown;
    if (want != was) {
        w::keyboardClose();
        // The short deadline also applies when cancelling back to a blank PIN.
        // Leave enrollment, USB authorization and pending checks alone.
        if(was==Screen::EmergencyDial) {
            s.emergency_open=s.emergency_invalid=false;
            clearSecret(s.emergency_digits);
            s.emergency_display=nullptr;
        }
        s.awaiting_first_char=(was==Screen::Face || was==Screen::EmergencyDial) && want==Screen::Pin &&
            s.usb.step!=UsbPrompt::Unlock && !s.auth_active &&
            s.be->passcodeState()==PasscodeState::Enrolled;
        if(s.awaiting_first_char) s.pin_opened_at=s.now_ms;
        if(was==Screen::Face) {
            s.unlock_track=nullptr;
            s.unlock.armed=s.unlock.preview=false;
        }

        lv_obj_t*& scr = screenObj(want);
        if (!scr) scr = theme::createScreen();
        w::closeModal();
        if (want != Screen::App) hideToast();
        if (was == Screen::App && s.app) s.app->onPause();
        lv_scr_load(scr);
        if(want==Screen::App || want==Screen::Menu || want==Screen::Face || want==Screen::Sleep)
            refreshOpportunity();
        s.shown = want;
        switch (want) {
            case Screen::Face: s.face_dirty = true; break;
            case Screen::Pin: s.pin_dirty = true; break;
            case Screen::EmergencyDial: buildEmergencyDial(); break;
            case Screen::Menu: s.menu_dirty = true; break;
            case Screen::Call: s.call_dirty = true; break;
            case Screen::Warning: s.warn_dirty = true; break;
            case Screen::Emergency: buildSos(); break;
            case Screen::Sleep: buildSleep(); break;
            case Screen::Fall: buildFall(); break;
            case Screen::Alarm: buildAlarm(); break;
            case Screen::App:
                w::newPageGroup();
                if (s.app) s.app->onResume();
                break;
            default: break;
        }
        for (Screen other : {Screen::Face, Screen::Pin, Screen::EmergencyDial, Screen::Menu, Screen::Call, Screen::Warning, Screen::Emergency, Screen::Sleep, Screen::Fall,Screen::Alarm}) {
            lv_obj_t*& o = screenObj(other);
            if (other != want && o) {
                if (other==Screen::Face||other==Screen::Sleep) lv_img_cache_invalidate_src(&s.wallpaper_desc);
                if(other==Screen::Fall)s.fall_seconds=nullptr;
                lv_obj_del(o);
                o = nullptr;
            }
        }
        if (want != Screen::Pin) { if (s.auth_active && s.auth_action!=PasscodeAction::Change) s.auth_discard=true; clearEnrollment(); s.pin_ta = nullptr; }
        if (want != Screen::Call) {
            s.tone_display = nullptr;
            s.dtmf_pad = false;
            clearSecret(s.dtmf);
        }
        updateBar();
    }
    if(s.shown==Screen::Face && s.unlock_track && s.unlock.showPreview(s.now_ms)){
        auto* track=s.unlock_track;
        lv_obj_set_style_text_opa(lv_obj_get_child(track,0),LV_OPA_TRANSP,0);
        lv_obj_set_x(lv_obj_get_child(track,1),s.unlock.x-lv_obj_get_height(track)/2+2);
    }
    if (s.shown == Screen::Face && !s.unlock.armed) {
        if (s.face_dirty) buildFace();
        else if (s.notice_dirty) buildNotice(lv_obj_get_child(s.face_scr, 0), s.custom_face);
    }
    if (s.shown == Screen::Pin && s.pin_dirty) buildPin();
    if (s.shown == Screen::Menu && s.menu_dirty) buildMenu();
    updateCallNote();
    if (s.shown == Screen::Call && s.call_dirty) buildCall();
    if (s.shown == Screen::Warning && s.warn_dirty) buildWarning();
    if(want==Screen::Call)s.sos_open=false;
    w::keyboardSync();
}

void closeApp() {
    if (!s.app) return;
    s.app->onStop();
    s.app = nullptr;
    lv_obj_t* old = s.app_scr;
    s.app_scr = nullptr;
    if (s.shown == Screen::App) s.shown = Screen::None;
    present();
    if (old) lv_obj_del(old);
}

void toFace() {
    s.menu_group=0;s.menu_dirty=true;
    s.menu_open = false;
    s.pin_visible = false;
    if (s.app) closeApp();
    present();
}

bool bannersAllowed() {
    return s.m.settings.banners && !s.locked && (s.shown == Screen::Menu || s.shown == Screen::App);
}

void notifyMessage(const Change& c) {
    Conversation* cv = s.m.conversation(c.conv);
    if (!cv) {s.be->alert(Alert::Lxmf);return;}
    if (cv->kind == Kind::Sms && s.m.settings.lteMode() == LteMode::Data) return;
    const Message* msg = nullptr;
    for (const auto& mm : cv->messages)
        if (mm.id == c.msg) msg = &mm;
    s.be->alert(cv->kind==Kind::Sms?Alert::Sms:Alert::Lxmf);
    if (cv->unread&&bannersAllowed()) showToast(cv->title,msg?msg->text:TR("New messages"),cv->id);
}

void handle(const Change& c) {
    switch (c.what) {
        case Change::Motion:
            if(s.last_motion_wake!=s.m.motion.wake_event){s.last_motion_wake=s.m.motion.wake_event;if(s.sleeping&&s.m.settings.motion_wake&&s.now_ms-s.sleep_since>=350)wakeSleep();}
            if(s.last_fall_event!=s.m.motion.fall_event){s.last_fall_event=s.m.motion.fall_event;if(s.m.settings.fall_detection&&s.m.motion.fall_ready)showFall();}
            break;
        case Change::WifiSignal:
            if (s.app) s.app->onChange(c);
            return;
        case Change::CellSignal:
            // The row is updated once after all events in this frame. Keep
            // the live diagnostics page informed without rebuilding the menu.
            if (s.app) s.app->onChange({Change::Status});
            return;
        case Change::Status:
        case Change::Settings:
            if (c.what == Change::Settings) s.menu_dirty = s.face_dirty = true;
            if (s.m.status.battery_pct >= 0 && s.m.status.battery_pct <= 10 && !s.low_batt_warned &&
                !s.m.status.charging) {

                s.low_batt_warned = true;
                s.be->alert(Alert::LowBattery);
                if (!s.locked && s.shown != Screen::Face) showToast(TR(LV_SYMBOL_BATTERY_EMPTY " Battery low"), TR("Charge soon"), 0);
            }
            if (s.m.status.battery_pct > 15) s.low_batt_warned = false;
            if (s.shown == Screen::Call && (c.what == Change::Settings ||
                (s.m.call.state == CallState::Active && s.displayed_call_volte != s.m.status.call_volte)))
                s.call_dirty = true;
            break;
        case Change::Conversations:
        case Change::Message:
            s.menu_dirty = true;
            s.notice_dirty = true;
            break;
        case Change::Mesh:
            break;
        case Change::Call:
            if (s.m.call.state != s.prev_call) {
                if(s.locked && s.m.call.state!=CallState::Idle) s.pin_visible=false;
                if(s.m.call.state==CallState::Incoming){s.sleeping=false;s.pin_visible=false;s.face_dirty=true;s.be->alert(Alert::IncomingCall);}
                else if(s.prev_call==CallState::Incoming)s.be->silenceAlert();
                if (s.prev_call == CallState::Idle) s.last_activity = s.now_ms;
                s.prev_call = s.m.call.state;
            }
            s.call_dirty = true;
            break;
        case Change::Memo:
            break;
        case Change::Rrc:
        case Change::RrcLines:
            s.notice_dirty = true;
            s.menu_dirty = true;
            if (c.incoming) {
                const auto room=c.room.empty()?s.m.rrc.open_room:c.room;
                const auto* r=s.m.rrc.room(room);
                if (r && r->muted) break;
                s.be->alertRoom(s.m.rrc.hub, room);
                if (r && c.what == Change::Rrc && bannersAllowed() && room != s.m.rrc.open_room) {
                    locknotice::Target target;
                    target.type = locknotice::Type::Room;
                    target.room = room;
                    target.hub = s.m.rrc.hub;
                    showToast(TR("RRC Chat"), "#" + room, 0, target);
                }
            }
            break;
        case Change::Warning:

            s.be->alert(Alert::PublicWarning);
            s.warn_dirty = true;
            break;
        case Change::CallLog:
            s.menu_dirty = true;
            s.notice_dirty = true;
            if (s.m.features.cellular && !s.m.call_log.empty() && s.m.call_log.front().dir == CallDir::Missed &&
                s.m.call_log.front().time != s.last_missed_seen) {
                const auto& e = s.m.call_log.front();
                s.last_missed_seen = e.time;
                if (s.m.settings.lteMode() == LteMode::Data) break;
                s.be->alert(Alert::MissedCall);
                if (bannersAllowed()) showToast(TR(LV_SYMBOL_CALL " Missed call"), e.name.empty() ? e.number : e.name, 0);
            }
            break;
    }
    if (s.app) s.app->onChange(c);
    if (c.what == Change::Message && c.incoming) notifyMessage(c);
    else if(c.what==Change::Message) {
        auto* cv=s.m.conversation(c.conv);
        if (cv) for (const auto& msg:cv->messages) {
            if (msg.id!=c.msg || !msg.outgoing || msg.state!=Delivery::Failed) continue;
            if (cv->kind == Kind::Sms && s.m.settings.lteMode() == LteMode::Data) break;
            s.be->alert(Alert::DeliveryFailed);
            if (cv->kind==Kind::Sms && !s.locked && s.shown==Screen::App && s.app && std::string(s.app->id())=="sms")
                showToast(msg.sms_uncertain?TR("SMS unconfirmed"):TR("SMS not sent"),
                          msg.sms_uncertain ? TR("Check before resending.") : msg.sms_error, 0);
            break;
        }
    }
}

}

void start(Backend& be, lv_indev_t* keypad, const Hooks& hooks, const Options& opt) {
    if (s.running) stop();
    s.be = &be;
    s.hooks = hooks;
    s.opt = opt;
    s.kp = keypad;
    s.running = true;
    w::init();
    w::setKeypad(keypad);
    s.m = Model{};
    be.load(s.m);
    be.loadAlarms();s.alarm_timezone=s.m.settings.timezone_idx;
    displayInverted=s.m.settings.display_inverted;
    const bool localeChanged = i18n::current() != s.m.settings.language;
    i18n::select(s.m.settings.language);
    if (localeChanged) s.pin_dirty = s.call_dirty = s.warn_dirty = true;
    theme::selectFontPack(s.m.settings.font_pack,s.m.settings.font_size);
    for (App* a : apps::createAll()) {
        s.apps.emplace_back(a);
        a->memoryId=unsigned(s.apps.size());
    }

    buildBar();
    s.locked = opt.start_locked;
    if (s.locked && be.passcodeState() != PasscodeState::Enrolled) s.pin_visible = true;
    if (s.locked) s.be->locked();
    s.prev_call = s.m.call.state;
    present();
}

void stop() {
    if (!s.running) return;
    w::keyboardClose();
    w::closeModal();
    s.be->setLightingAwake(false);
    if (s.app) s.app->onStop();
    lv_obj_t* act = lv_scr_act();

    for (lv_obj_t* scr : {s.face_scr, s.pin_scr, s.emergency_scr, s.menu_scr, s.app_scr, s.call_scr, s.warn_scr,s.sos_scr,s.sleep_scr,s.fall_scr,s.alarm_scr,s.off_scr})
        if (scr) {
            // The active screen cannot be deleted while loaded. Release its
            // controls and callbacks before destroying their owning app.
            if (scr == act) lv_obj_clean(scr);
            else lv_obj_del(scr);
        }
    lv_obj_clean(lv_layer_top());
    lv_img_cache_invalidate_src(&s.wallpaper_desc);
    s = State{};
}

bool running() { return s.running; }
bool ownerUnlocked() { return s.running && !s.locked && !s.off; }
model::GaugeView gaugeView() {
    return ownerUnlocked() && s.shown == Screen::App && s.app ? s.app->gaugeView() : model::GaugeView::None;
}
const char* currentAppId() { return s.shown == Screen::App && s.app ? s.app->id() : ""; }
bool idlePage() {
    return s.running && !s.off && !s.locked && !s.auth_active &&
           power::idlePage(s.m.settings.energy_profile, s.now_ms - s.last_activity,
                           s.shown == Screen::App || s.shown == Screen::Menu || s.shown == Screen::Face);
}
// The caller also checks quietMode, wake pins, radio rails and PM holds.
bool sleepTickOptional() {
    if (s.shown == Screen::Face && s.locked && !s.sleeping) {
        // Keep the normal refresh cadence around a visible minute rollover.
        const auto now = s.be->now();
        if (now > 0 && now % 60 >= 58) return false;
    } else if (!s.sleeping || s.shown != Screen::Sleep) return false;
    if (s.usb.step != UsbPrompt::Idle ||
        s.m.status.charging || s.m.status.battery_pct <= 15 || s.be->alarmSavePending())
        return false;
    for (const auto& alarm : s.be->alarmBook.entries)
        if (alarm.enabled || alarm.snooze) return false;
    return true;
}

bool quietMode() {
    if (!s.running || s.off || s.be->alarmBook.ring() || s.fall_countdown.active || s.sos_open)
        return false;
    // The IMU stationary event is optional. A locked face also has to
    // idle with the step counter disabled or the entire IMU powered off.
    if (s.sleeping) return true;
    if (s.locked) return s.shown == Screen::Face && !s.unlock.armed && !s.pin_visible && !s.auth_active && !s.toast;
    return s.m.motion.stationary && (s.shown == Screen::Face || s.shown == Screen::Menu);
}

namespace {
void beginUsbPrompt(bool attached) {
    using Choice = w::UsbChoice;
    auto& u = s.usb;
    u = {};
    u.session = s.m.status.usb_session;
    // The host may keep supplying power after eject. Do not start a
    // second storage session until reconnect or a manual settings choice.
    if (attached && (s.m.status.usb_after_eject || s.m.status.usb_mode==UsbMode::SerialPort)) return;
    if (!u.session || s.m.status.usb_storage) return;
    const auto& cfg = s.m.settings;
    const auto mode = attached ? cfg.usb_default : s.m.status.usb_mode;
    if (mode == UsbMode::Storage) u.selected = Choice::Storage;
    if (mode == UsbMode::SerialPort) u.selected = Choice::SerialPort;
    // A manually opened picker always waits for an explicit choice.
    if (attached && cfg.usb_timeout <= 120) u.timeout = cfg.usb_timeout * 1000u;
    u.step = UsbPrompt::Pending;
}

void usbTick() {
    using Choice = w::UsbChoice;
    auto& u = s.usb;
    auto& st = s.m.status;
    if (st.usb_session != u.session) {
        if (w::usbChoice() != Choice::Closed) w::closeModal();
        beginUsbPrompt(true);
    }
    if (u.step == UsbPrompt::Idle) return;
    auto done = [](bool chargeOnly) {
        if (w::usbChoice() != Choice::Closed) w::closeModal();
        s.usb.step = UsbPrompt::Idle;
        if (chargeOnly) s.be->usbChoose(UsbMode::ChargeOnly);
    };
    if (s.m.call.state != CallState::Idle || s.m.call.preparing || s.shown == Screen::Alarm ||
        s.shown == Screen::Emergency || s.shown == Screen::EmergencyDial || s.shown == Screen::Warning || s.shown == Screen::Fall)
        return done(true);
    if (u.step == UsbPrompt::Unlock) {
        if (s.locked && s.shown == Screen::Pin && s.pin_visible) return;
        s.pin_msg.clear();
        return done(true);
    }
    if (u.step == UsbPrompt::Pending) {
        const auto* web = s.be->usbConfigData();
        if (web && (web->phase == usbconfig::Phase::Listening || web->phase == usbconfig::Phase::Review))
            return done(false);
        if (s.sleeping) wakeSleep();
        // Begin the countdown only when the user can see the choices.
        if (s.shown == Screen::Pin || s.auth_active || w::modalOpen()) return;
        hideToast();
        w::usbPrompt(TR("USB connection"), nullptr, u.selected);
        u.start = s.now_ms;
        u.step = UsbPrompt::Choice;
        if (!u.timeout) w::usbCountdown(TR("No timeout"));
    }
    const auto choice = w::usbChoice();
    const bool justUnlocked = u.step == UsbPrompt::Authorized;
    if (!justUnlocked && (choice == Choice::Closed || choice == Choice::ChargeOnly)) return done(true);
    if (u.step == UsbPrompt::Choice) {
        if (choice == Choice::Waiting) {
            if (!u.timeout) return;
            const auto elapsed = s.now_ms - u.start;
            if (elapsed < u.timeout) {
                unsigned seconds = (u.timeout - elapsed + 999) / 1000;
                if (seconds != u.seconds) {
                    u.seconds = seconds;
                    const char* label = u.selected == Choice::Storage ? TR("Storage") :
                                        u.selected == Choice::SerialPort ? TR("Serial") : TR("Charge only");
                    w::usbCountdown(std::string(label) + " · " + std::to_string(seconds) + " s");
                }
                return;
            }
        } else u.selected = choice;
        if (u.selected == Choice::ChargeOnly) return done(true);
        if (s.locked) {
            w::closeModal();
            u.step = UsbPrompt::Unlock;
            s.pin_msg = u.selected == Choice::Storage ? TR("USB storage") : TR("USB serial");
            s.pin_visible = true;
            s.last_activity = s.now_ms;
            present();
            return;
        }
    }
    if (!ownerUnlocked()) return done(true);
    const bool storage = u.selected == Choice::Storage;
    if (storage && !st.usb_storage_available) {
        const std::string why = st.usb_error.empty() ?
            TR("Storage is busy. End calls and transfers first.") : TR(st.usb_error.c_str());
        done(true);
        w::notice(TR("USB unavailable"), why);
        return;
    }
    const auto auth = storage ? s.m.settings.usb_auth : UsbAuth::None;
    const bool useUnlock = justUnlocked && auth == UsbAuth::Passcode;
    auto secret = [auth] {
        w::usbPrompt(TR("USB storage"), auth == UsbAuth::Passcode ? TR("Passcode") : TR("USB password"),
                     Choice::Storage);
    };
    std::string password;
    if (u.step == UsbPrompt::Secret) {
        if (!w::usbInput() || auth == UsbAuth::None || s.now_ms - s.last_activity >= 60000) return done(true);
        if (choice != Choice::Storage) return;
        password = lv_textarea_get_text(w::usbInput());
    } else if (auth != UsbAuth::None && !useUnlock) {
        u.step = UsbPrompt::Secret;
        s.last_activity = s.now_ms;
        secret();
        return;
    }
    const auto mode = storage ? UsbMode::Storage : UsbMode::SerialPort;
    const bool ok = s.be->usbChoose(mode, password, useUnlock);
    clearSecret(password);
    if (ok) {
        done(false);
        if (storage) w::notice(TR("Preparing drives..."), TR("Eject all drives on the computer. This device will restart automatically."));
    } else if (u.step == UsbPrompt::Secret) {
        secret();
        const uint32_t wait = auth==UsbAuth::Password ? st.usb_wait_ms : s.be->passcodeWaitMs();
        showToast(TR("USB unavailable"), wait ? TR("Retry in ") + std::to_string((wait + 999)/1000) + " s." :
                  st.usb_error.empty() ? TR("Code not accepted.") : TR(st.usb_error.c_str()), 0);
    } else {
        const std::string why = st.usb_error.empty() ? TR("USB access unavailable. Reconnect and try again.") :
                                TR(st.usb_error.c_str());
        done(true);
        w::notice(TR("USB unavailable"), why);
    }
}
}

void usbOptions() {
    if (!ownerUnlocked() || w::modalOpen()) return;
    if (!s.m.status.usb_session) {
        w::notice(TR("USB unavailable"), TR("USB access unavailable. Reconnect and try again."));
        return;
    }
    beginUsbPrompt(false);
}

void tick(uint32_t now_ms) {
    if (!s.running) return;
    s.now_ms = now_ms;
    const uint32_t failures=tasks::allocationFailures();
    if(failures!=s.failures){
        s.failures=failures;
        if(s.app && !s.locked && !s.off)memoryPressure();
    }
    if (s.off) {
        s.changes.clear();
        s.be->poll(s.m, now_ms, s.changes);
        return;
    }

    auto pending = std::move(s.deferred);
    s.deferred.clear();
    for (auto& fn : pending) fn();

    s.changes.clear();
    s.be->poll(s.m, now_ms, s.changes);
    if (s.quickTechnologyPending && !s.m.status.tool_busy) {
        s.quickTechnologyPending=false;
        if (ownerUnlocked() && bannersAllowed() && s.m.status.tool_id==11)
            toast(TR("Network technology"),s.m.status.tool_ok ?
                  cellular::technologyLabel(cellular::technology(s.m.status)) :
                  TR("Network change not confirmed. Refresh to check."));
    }
    s.be->alarmTick(now_ms);
    bool statusChanged = false;
    for (const auto& c : s.changes) {
        if (c.what == Change::Status || c.what == Change::Settings) statusChanged = true;
        handle(c);
    }
    if (s.usb.step == UsbPrompt::Unlock &&
        (s.usb.session != s.m.status.usb_session || s.m.call.preparing)) {
        if (s.auth_active) s.auth_discard = true;
        s.pin_visible = false;
        s.pin_msg.clear();
    }
    finishAuth();
    checkNoticeHistory();
    if(s.fall_countdown.active){
        if(!s.m.settings.fall_detection){s.fall_countdown.cancel();}
        else if(s.fall_countdown.expired(now_ms)){
            s.fall_countdown.cancel();s.be->sendFallAlert();s.fall_seconds=nullptr;
            s.be->alert(Alert::Fall);present();
        }else{
            unsigned n=s.fall_countdown.remaining(now_ms);
            if(n!=s.fall_remaining){s.fall_remaining=n;if(s.fall_seconds)lv_label_set_text(s.fall_seconds,std::to_string(n).c_str());}
        }
    }

    const int64_t t = s.be->now();
    const int64_t minute = t > 0 ? t / 60 : -1;
    const bool minuteChanged = minute != s.last_minute;
    if (minuteChanged || statusChanged) {
        if(!s.sleeping)updateBar();
        updateFaceLabels(minuteChanged);
        // The BT unread badge is scoped to the current connection. A
        // disconnect can clear it without a new conversation event.
        if (s.shown == Screen::Menu && s.menu_bt_connected != (s.be->btPhase() == bt::Phase::Connected))
            s.menu_dirty = true;
        if (minuteChanged && s.m.call.state == CallState::Active) s.call_dirty = true;
        s.last_minute = minute;
    }

    if (s.toast && int32_t(now_ms - s.toast_until) >= 0) hideToast();

    if(s.sos_open && now_ms-s.last_activity>=30000){s.sos_open=false;s.pin_visible=false;}
    if(s.emergency_open && now_ms-s.last_activity>=30000){
        s.emergency_open=false;
        s.pin_visible=s.be->passcodeState()==PasscodeState::Missing;
    }
    const bool noEntry=s.awaiting_first_char && now_ms-s.pin_opened_at>=kPinStartMs && !w::modalOpen();
    if (s.shown==Screen::Pin && !s.auth_active && s.be->passcodeState()!=PasscodeState::Missing &&
        (noEntry || now_ms-s.last_activity>=kPinIdleMs)) {
        s.pin_visible = false;
        clearEnrollment();
        s.pin_msg.clear();
    }
    const bool locking = s.opt.auto_lock && !s.locked && s.m.settings.auto_lock_s > 0 &&
                         s.m.call.state == CallState::Idle &&
                         now_ms - s.last_activity >= uint32_t(s.m.settings.auto_lock_s) * 1000u;
    if (locking) lock();

    present();
    updateRadioIndicators();
    if(s.bar_time&&(s.shown==Screen::App||s.shown==Screen::Menu)&&
       (std::strcmp(lv_label_get_text(s.bar_time),"REC")==0)!=s.be->recording())updateBar();
    // Page stacks age after a day. Active jobs still get every service pass.
    const bool agePages = now_ms - s.last_page_check >= 1000;
    if (agePages) s.last_page_check = now_ms;
    for (auto& app : s.apps) {
        if(agePages && app.get()!=s.app)app->ageState(now_ms);
        app->background(now_ms, app.get()==s.app && s.shown==Screen::App);
    }
    if (s.app && s.shown == Screen::App) {
        tasks::Scope display(s.app->memoryId);
        s.app->tick(now_ms);
    }
    // A scheduled lock takes precedence over an expiring USB countdown.
    if (!locking) usbTick();
    if(!locking && s.pressure && !w::modalOpen() && !s.locked){
        s.pressure=false;
        taskManager();
    }
    if (!keysPaused() || w::modalOpen()) w::keyboardSync();
}

bool keysPaused() {
    return s.off || (s.locked && (s.shown==Screen::Sleep ||
           (s.shown==Screen::Face && !w::modalOpen())));
}

bool key(uint32_t k) {
    if (!s.running) return false;
    if (keysPaused()) return true;
    if(s.shown==Screen::Alarm)return true;
    if(k & kTerminalChord) {
        userInput();
        if(s.shown==Screen::App && s.app && !w::modalOpen() && !w::helpOpen() &&
           w::usbChoice()==w::UsbChoice::Closed) s.app->onKey(k);
        return true;
    }
    const bool silenced=s.be->silenceAlert();
    userInput();
    if(silenced&&s.m.call.state==CallState::Incoming)return true;

    if (w::helpOpen()) {
        if (k == LV_KEY_ESC || k == LV_KEY_ENTER) w::closeHelp();
        else if (k == LV_KEY_UP || k == LV_KEY_DOWN) scrollPage(k == LV_KEY_UP ? -1 : 1);
        return true;
    }

    if (auto* field = w::usbInput()) {
        if (k == LV_KEY_ESC) w::closeModal();
        else if (k == LV_KEY_ENTER) w::usbSubmit();
        else if (k == LV_KEY_BACKSPACE) lv_textarea_del_char(field);
        else if (k >= 32 && k <= 126) lv_textarea_add_char(field, k);
        else return false;
        return true;
    }
    if (s.hooks.typing) {
        lv_obj_t* f = w::focused();
        const bool text = (k >= 0x20 && k < 0x7F) || k == LV_KEY_BACKSPACE || k == LV_KEY_ENTER;
        if (f && text && lv_obj_check_type(f, &lv_textarea_class)) s.hooks.typing();
    }
    if (w::modalOpen()) {
        if ((k == LV_KEY_UP || k == LV_KEY_DOWN) && w::noticeOpen()) {
            scrollPage(k == LV_KEY_UP ? -1 : 1);
            return true;
        }
        if (k == LV_KEY_ESC) {
            w::closeModal();
            return true;
        }
        return false;
    }
    switch (s.shown) {
        case Screen::Alarm:return true;
        case Screen::Sleep: defer(wakeSleep);return true;
        case Screen::Fall:return true;
        case Screen::Emergency: if(k==LV_KEY_ESC)defer(dismissSos);return true;
        case Screen::EmergencyDial:
            if(k!=LV_KEY_ENTER) emergencyKey(k);
            return true;
        case Screen::Warning:
            if (k == LV_KEY_ENTER) defer(acknowledgeWarning);
            return true;
        case Screen::Call: {
            const CallState st = s.m.call.state;
            if(st==CallState::Active&&(k=='r'||k=='R')){
                if(s.callNote)stopCallNote(false);else requestCallNote(false);
            }else if(st==CallState::Active&&(k=='p'||k=='P')&&s.callNote)stopCallNote(true);
            else if (st == CallState::Incoming && k == LV_KEY_ENTER) s.be->answer();
            else if (k==LV_KEY_ESC) hideTones();
            else if (st==CallState::Active && k<=127) sendTone(char(k));
            return true;
        }
        case Screen::Face:
            if (s.locked) return true;
            if (menuKey(k,0)) {}
            else if (k == 'l' || k == 'L') lock();
            else if (k == LV_KEY_ENTER || k == ' ') {
                s.menu_open = true;
                present();
            }
            return true;
        case Screen::Pin:
            if (!s.pin_ta) {
                if (k==LV_KEY_ESC && s.auth_active) { s.auth_discard=true; s.pin_visible=false; }
                else if (k==LV_KEY_DOWN && s.m.features.emergency_call) defer(openEmergencyDial);
                return true;
            }
            if (k == LV_KEY_DOWN && s.m.features.emergency_call) { defer(openEmergencyDial); }
            else if (k >= 32 && k <= 126) lv_textarea_add_char(s.pin_ta, k);
            else if (k == LV_KEY_BACKSPACE) lv_textarea_del_char(s.pin_ta);
            else if (k == LV_KEY_ENTER) tryUnlock();
            else if (k == LV_KEY_ESC) { if (s.auth_active) s.auth_discard=true; clearEnrollment(); s.pin_visible = false; }
            return true;
        case Screen::Menu:
            if (menuKey(k,s.menu_group)) return true;
            if (k == 'l' || k == 'L') {
                lock();
                return true;
            }
            if (k == 'y' || k == 'Y') {
                syncRequest();
                return true;
            }
            if (k == LV_KEY_ESC) {
                if(s.menu_group)selectGroup(0);else toFace();
                return true;
            }
            return false;
        case Screen::App:
            if (s.app && s.app->onKey(k)) return true;
            if (k == LV_KEY_ESC) {
                back();
                return true;
            }
            return false;
        default:
            return false;
    }
}

void touchKey(TouchKey k) {
    if (!s.running || keysPaused() || s.shown==Screen::Alarm) return;
    userInput();
    if (w::helpOpen()) {
        const auto action = s.m.settings.touch_keys[uint8_t(k) % 3];
        if (action == KeyAction::ScrollUp || action == KeyAction::ScrollDown)
            scrollPage(action == KeyAction::ScrollUp ? -1 : 1);
        else w::closeHelp();
        return;
    }
    if (w::usbChoice() != w::UsbChoice::Closed) { w::closeModal(); return; }
    if(s.shown==Screen::App && s.app && s.app->onTouchKey(unsigned(k)))return;
    const KeyAction act = s.m.settings.touch_keys[uint8_t(k) % 3];
    if (w::modalOpen()) {
        w::closeModal();
        if (act != KeyAction::Home) return;
    }

    const bool role = act == KeyAction::Back || act == KeyAction::Home || act == KeyAction::Action;
    if (!role) {
        const bool free = !s.locked && (s.shown == Screen::Face || s.shown == Screen::Menu || s.shown == Screen::App);
        if (!free) return;
        switch (act) {
            case KeyAction::ScrollDown: scrollPage(+1); break;
            case KeyAction::ScrollUp: scrollPage(-1); break;
            case KeyAction::Messages: openApp("lxmf"); break;
            case KeyAction::Mesh: openApp("mesh"); break;
            case KeyAction::Sync: syncRequest(); break;
            case KeyAction::Lock: lock(); break;
            case KeyAction::VoiceNote: key(kKeyMic); break;
            default: break;
        }
        return;
    }
    switch (s.shown) {
        case Screen::Alarm:break;
        case Screen::Sleep:defer(wakeSleep);break;
        case Screen::Fall:break;
        case Screen::Emergency: if(act==KeyAction::Back || act==KeyAction::Home)defer(dismissSos);break;
        case Screen::EmergencyDial:
            if(act==KeyAction::Back || act==KeyAction::Home) defer(cancelEmergencyDial);
            break;
        case Screen::Warning:
            if (act == KeyAction::Action) defer(acknowledgeWarning);
            break;
        case Screen::Call:
            if (act == KeyAction::Back) hideTones();
            if (act == KeyAction::Action && s.m.call.state == CallState::Incoming) s.be->answer();
            break;
        case Screen::Face:
            if (!s.locked && act != KeyAction::Back) defer(faceAction);
            break;
        case Screen::Pin:
            if (act == KeyAction::Action) tryUnlock();
            else { if (s.auth_active) s.auth_discard=true; clearEnrollment(); s.pin_visible = false; }
            break;
        case Screen::Menu:
            if (act != KeyAction::Action) defer([]{if(s.menu_group)selectGroup(0);else toFace();});
            break;
        case Screen::App:
            if (act == KeyAction::Back) back();
            else if (act == KeyAction::Home) {

                defer([] {
                    s.menu_open = true;
                    closeApp();
                });
            } else if (s.app) {
                s.app->onAction();
            }
            break;
        default:
            break;
    }
}

bool requestPasscodeChange(const std::string& current,const std::string& next) {
    if (s.locked || s.auth_active || !s.be->requestPasscode(PasscodeAction::Change,current,next)) return false;
    s.auth_action=PasscodeAction::Change; s.auth_active=true; s.auth_discard=false;
    toast(TR("Changing passcode"),TR("Please wait..."));
    return true;
}
void activity() {
    s.last_activity = s.now_ms;
    // User navigation supersedes a pending asynchronous LXMF jump.
    s.awaiting_history = {};
}
void userInput() { s.side_sequence.reset();activity(); if(s.running && s.hooks.interaction) s.hooks.interaction(); }
void keyboardTyping() { userInput(); if (s.hooks.typing) s.hooks.typing(); }

model::Model& model() { return s.m; }
Backend& backend() { return *s.be; }
int64_t now() { return s.be ? s.be->now() : 0; }
uint32_t uptimeMs() { return s.now_ms; }

void defer(std::function<void()> fn) { s.deferred.push_back(std::move(fn)); }

namespace {
void showApp(App* target) {
    if (!target || !target->available() || s.locked || s.off) return;
    if (s.app == target) {
        present();
        return;
    }

    hideToast();
    if (s.app) {
        s.app->onStop();
        s.app = nullptr;
    }
    lv_obj_t* old = s.app_scr;
    s.app_scr = theme::createScreen();
    lv_obj_t* root = content(s.app_scr);
    s.app = target;
    s.menu_group=groupFor(target->id());s.menu_dirty=true;
    if (s.shown == Screen::App) s.shown = Screen::None;
    present();
    if (old) lv_obj_del(old);
    w::newPageGroup();
    tasks::Scope display(target->memoryId);
    target->onStart(root);
    std::printf("[ui] app %s\n", target->id());
}
}

namespace {
bool taskAccess(){
    return ownerUnlocked() && !s.sleeping && !s.sos_open && !s.fall_countdown.active &&
        !s.be->alarmBook.ring() && s.m.call.state==CallState::Idle && !s.m.call.preparing &&
        (s.shown==Screen::App || s.shown==Screen::Menu || s.shown==Screen::Face) &&
        s.usb.step==UsbPrompt::Idle;
}
void drawTasks();
void finishTask(App* app) {
    if(!taskAccess()||app->taskProtected())return;
    if(app==s.app){s.menu_open=true;closeApp();}
    app->endTask();
    app->freePages();
    drawTasks();
}
void askStop(App* app) {
    if(!taskAccess()||app->taskProtected())return;
    w::confirm(app->name(),TR("Close this task? Unsaved changes and active connections may be lost."),
               TR("Close"),[app]{finishTask(app);},TR("Cancel"));
}
void drawTasks(){
    if(!taskAccess())return;
    hideToast();
    struct Item{App* app;size_t bytes;bool running;};
    Item list[48];
    tasks::Page page{s.taskOffset};
    for(auto& ptr:s.apps){
        App* a=ptr.get();
        if(!a->available() || page.total==48) continue;
        const auto work=s.be->taskWork(a->id(),a->jobId());
        const bool active=a==s.app || work.running || a->taskRunning();
        const size_t bytes=a->pageBytes()+a->cacheSize()+tasks::displayBytes(a->memoryId)+
            (!std::strcmp(a->id(),"ssh")&&!active?work.bytes:0);
        if(!active&&!bytes)continue;
        const Item item{a,bytes+(active?work.bytes:0),active};
        unsigned i=page.total++;
        while(i && (item.running>list[i-1].running ||
            (item.running==list[i-1].running && item.bytes>list[i-1].bytes))){
            list[i]=list[i-1];--i;
        }
        list[i]=item;
    }
    page.clamp();s.taskOffset=page.first;
    auto m=tasks::snapshot();
    char stats[152],position[36];
    std::snprintf(stats,sizeof stats,"%s\nRAM  %u/%u     UI  %u/%u\nPSRAM  %u/%u KiB",TR("Free / largest block"),
        unsigned(m.internal.free/1024),unsigned(m.internal.largest/1024),
        unsigned(m.display.free/1024),unsigned(m.display.largest/1024),
        unsigned(m.external.free/1024),unsigned(m.external.largest/1024));
    std::snprintf(position,sizeof position,"%s  %u/%u",LV_SYMBOL_REFRESH,page.first/page.count+1,
                  page.total?(page.total+page.count-1)/page.count:1);
    auto* box=w::taskPanel(TR("Task manager"),stats,position,
        page.first?w::Fn([]{s.taskOffset-=tasks::Page::count;drawTasks();}):w::Fn{},
        page.next()?w::Fn([]{s.taskOffset+=tasks::Page::count;drawTasks();}):w::Fn{},drawTasks);
    if(!page.total)w::taskRow(box,0,TR("No active tasks"),TR("Open an app to see it here."),[]{}, {});
    for(unsigned i=page.first;i<page.total && i<page.first+page.count;++i){
        auto* a=list[i].app;
        const bool safe=!a->taskProtected();
        const auto bytes=list[i].bytes;
        const char* state=!safe?TR("Busy"):a==s.app?TR("On screen"):list[i].running?TR("Running"):TR("Cached");
        char info[58];
        std::snprintf(info,sizeof info,"%s   %u %s",state,unsigned(bytes<1024?bytes:(bytes+512)/1024),bytes<1024?"B":"KiB");
        w::taskRow(box,i-page.first,a->name(),info,
            [a]{if(taskAccess())showApp(a);},safe?w::Fn([a]{askStop(a);}):w::Fn{});
    }
    w::finishTasks();
}
}
void taskManager(){s.taskOffset=0;drawTasks();}
void memoryPressure(){
    if(!ownerUnlocked() || (s.pressureAt && uint32_t(s.now_ms-s.pressureAt)<3000u))return;
    s.pressureAt=s.now_ms;s.pressure=true;
}
void openApp(const char* id) {
    std::string sid = std::string(id)=="messages"?"lxmf":id;
    defer([sid] { showApp(findApp(sid.c_str())); });
}

void home() { defer(toFace); }

void back() {
    defer([] {
        if(s.shown==Screen::Call){hideTones();return;}
        if(s.shown==Screen::Menu){if(s.menu_group)selectGroup(0);else toFace();return;}
        if (s.shown != Screen::App || !s.app) return;
        if (!s.app->onBack()) {
            if(std::string(s.app->id())=="mesh"||std::string(s.app->id())=="lxmf"||std::string(s.app->id())=="rrc"){openApp("lora");return;}
            s.menu_open = true;
            closeApp();
        }
    });
}

void sideButton() {sideButton(s.now_ms);}
void sideButton(uint32_t now) {
    if (!s.running || s.off) return;
    s.be->silenceAlert();
    activity();if(s.hooks.interaction)s.hooks.interaction();
    if(s.sos_open || s.fall_countdown.active || s.m.call.state!=CallState::Idle)return;
    if(s.side_sequence.press(now)){
        defer(showSos);return;
    }
    if(s.shown==Screen::Alarm)return;
    if(s.shown==Screen::EmergencyDial){defer(cancelEmergencyDial);return;}
    if(s.sleeping){defer(wakeSleep);return;}

    if(!s.locked){
        if(s.m.settings.side_action==0)lock();
        else if(s.m.settings.side_action==1)defer([]{s.menu_open=true;if(s.app)closeApp();present();});
        return;
    }
    defer([]{
        if(!s.running||s.off||!s.locked||s.sos_open)return;
        if(s.pin_visible){
            if(s.auth_active && s.auth_action!=PasscodeAction::Change)s.auth_discard=true;
            clearEnrollment();if(s.pin_ta)lv_textarea_set_text(s.pin_ta,"");
            s.pin_msg.clear();s.pin_visible=false;s.face_dirty=true;
            refreshOpportunity();
        }else if(s.shown==Screen::Face && !w::modalOpen()){
            // A single BOOT press sleeps the locked face. Keep counting
            // subsequent presses for the five-press emergency shortcut.
            enterSleep();
            return;
        }
        present();
    });
}

void lock() { defer(lockNow); }

void lockNow() {
    if (s.locked || !s.running) return;
    w::keyboardClose();
    w::closeModal();
    hideToast();
    s.locked = true;
    s.pressure=false;
    s.usb.step = UsbPrompt::Idle;
    s.face_dirty = true;
    s.pin_visible = false;
    s.menu_open = false;
    s.pin_msg.clear();
    refreshOpportunity();
    s.be->locked();
    if (s.app) closeApp();
    std::printf("[ui] locked\n");
    present();
}

void openConversation(uint32_t conv) {
    auto* c=s.m.conversation(conv);if(!c)return;
    const char* id=c->kind==Kind::Sms?"sms":"lxmf";
    if (App* a = findApp(id)) {
        a->openItem(conv);
        openApp(id);
    }
}

namespace {

lv_coord_t scrollRoom(lv_obj_t* o) { return lv_obj_get_scroll_top(o) + lv_obj_get_scroll_bottom(o); }
lv_obj_t* findScroller(lv_obj_t* o, lv_obj_t* best = nullptr) {
    if (!o || lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return best;
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) && scrollRoom(o) > 0 && (!best || scrollRoom(o) > scrollRoom(best)))
        best = o;
    const uint32_t n = lv_obj_get_child_cnt(o);
    for (uint32_t i = 0; i < n; ++i) best = findScroller(lv_obj_get_child(o, i), best);
    return best;
}
}

void scrollPage(int dir) {
    if (!s.running || s.off || dir == 0) return;
    activity();

    lv_obj_t* sc = w::helpOpen() ? w::helpBody() : findScroller(w::modalOpen() ? lv_layer_top() : lv_scr_act());
    if (!sc) return;
    const lv_coord_t step = lv_obj_get_height(sc) * 4 / 5;

    const lv_coord_t room = dir > 0 ? lv_obj_get_scroll_bottom(sc) : lv_obj_get_scroll_top(sc);
    const lv_coord_t d = std::min<lv_coord_t>(step, room);
    if (d > 0) lv_obj_scroll_by(sc, 0, dir > 0 ? -d : d, LV_ANIM_OFF);
}

void newContact(const model::Contact& draft) {
    if (App* a = findApp("contacts")) {
        a->newContact(draft);
        openApp("contacts");
    }
}

void openContact(uint32_t contact) {
    if (App* a = findApp("contacts")) {
        a->openItem(contact);
        openApp("contacts");
    }
}

void compose(model::Kind kind, const std::string& address, const std::string& title) {
    const auto target = kind == Kind::Sms ? text::mobileNumber(address,true) : address;
    if (kind == Kind::Sms && target.empty()) {
        showToast(TR("Invalid number"), TR("Check the phone number."), 0);
        return;
    }
    const uint32_t id = s.be->openConversation(kind, target, title==address?target:title);
    openConversation(id);
}

void dial(const std::string& number) {
    if (s.locked || number.empty()) return;
    const auto digits = text::mobileNumber(number, false);
    if (modem::emergency::known(digits)) {
        if (s.m.features.emergency_call) emergencyPrompt(digits);
        else showToast(TR("Emergency calling unavailable"), TR("Use a separate working phone."), 0);
        return;
    }
    if (!s.m.features.cellular) return;
    if (digits.empty()) {
        showToast(TR("Invalid number"), number.find_first_of("*#") != std::string::npos
            ? TR("Use SIM > USSD services.") : TR("Check the phone number."), 0);
        return;
    }
    if (s.m.settings.radio_silence) { showToast(TR("Modem disabled"),TR("Radio silence is active."),0); return; }
    if (!s.m.settings.voiceOn()) { showToast(TR("Voice and SMS off"), TR("Enable voice in Quick controls."), 0); return; }
    if (!s.m.status.onNetwork()) {
        s.m.status.call_error = s.m.status.sim_lock ?
            (s.m.status.sim_lock==1 ? TR("Enter SIM PIN") : s.m.status.sim_lock==2 ? TR("Unblock SIM (PUK)") : TR("SIM error")) :
            TR("The modem is not registered");
        showToast(TR(LV_SYMBOL_CALL " Cannot call"), s.m.status.call_error, 0);
        return;
    }
    s.be->dial(digits);
}

bool canReadMessages() {
    return s.app && s.shown == Screen::App && !s.locked && !s.off && !s.toast &&
           !w::modalOpen() && !w::helpOpen();
}

void toast(std::string_view title, std::string_view text) { showToast(title, text, 0); }
[[gnu::noinline]] void toast(const char* title, const char* text) { showToast(title, text, 0); }

void sync() { syncRequest(); }

const char* version() { return s.opt.version ? s.opt.version : ""; }

bool menuAudioAllowed(){return s.running&&!s.locked&&!s.off&&s.shown!=Screen::Alarm&&s.shown!=Screen::Emergency&&s.m.call.state==CallState::Idle&&(!s.app||std::string(s.app->id())!="games");}
static bool sosAvailable(){
    return s.running && s.shown==Screen::Emergency && s.sos_open && !s.off &&
           s.m.call.state==CallState::Idle && !s.be->alarmBook.ring() && !w::modalOpen();
}

// Capture exactly one row. The vertical margins can overlap in the gap,
// so an ambiguous initial press must never select a neighbouring action.
static bool sosSample(int x,int y,bool down,bool first){
    if(first){
        s.sos_row=-1;
        if(!sosAvailable()) return false;
        for(int i=0;i<3;++i){
            if(!s.sos_tracks[i]) continue;
            lv_area_t a;lv_obj_get_coords(s.sos_tracks[i],&a);
            if(!SlideBounds::starts(x-a.x1,y-a.y1,a.x2-a.x1+1,a.y2-a.y1+1)) continue;
            if(s.sos_row>=0){s.sos_row=-1;return false;}
            s.sos_row=i;
            s.sos_start=x-a.x1;
            s.sos_armed=true;
            s.sos_reached=false;
        }
    }
    const int row=s.sos_row;
    if(row<0) return false;
    if(!sosAvailable()) s.sos_armed=false;
    // A controller can report a final position or a blank lift at (0,0).
    // Remember the latest position, never the furthest point reached.
    if(s.sos_armed && (down || x || y)){
        lv_area_t a;lv_obj_get_coords(s.sos_tracks[row],&a);
        const int width=a.x2-a.x1+1;
        s.sos_armed=x>=0 && x<w::kScreenW && y>=0 && y<w::kScreenH &&
            SlideBounds::contains(x-a.x1,y-a.y1,width,a.y2-a.y1+1);
        s.sos_reached=SlideBounds::reached(x-a.x1,s.sos_start,width);
    }
    if(!down){
        s.sos_row=-1;
        if(s.sos_armed && s.sos_reached) defer([row]{
            if(!sosAvailable() || !s.sos_tracks[row]) return;
            s.sos_open=false;s.pin_visible=false;s.side_sequence.reset();
            if(row==0) s.be->emergencyContactCall();
            else if(row==1) s.be->emergencyCall();
            else {showOff();s.be->powerOff();return;}
            present();
        });
    }
    return true;
}

static bool unlockAvailable(){
    return s.running && s.locked && !s.off && s.shown==Screen::Face && s.unlock_track &&
           !s.pin_visible && !s.auth_active && !s.sleeping && !s.sos_open &&
           !s.fall_countdown.active && s.m.call.state==CallState::Idle &&
           !s.be->alarmBook.ring() && !pendingWarning() && !w::modalOpen();
}

bool pointerSample(int x,int y,bool down,bool* ignored){
    if (ignored) *ignored=false;
    const bool available=unlockAvailable();
    const bool first=down && !s.unlock.down;
    if(available && first)
        lv_obj_get_coords(s.unlock_track,&s.unlock_area);
    const auto& a=s.unlock_area;
    const auto result=s.unlock.sample(x-a.x1,y-a.y1,down,a.x2-a.x1+1,a.y2-a.y1+1,s.now_ms,
                                      available && x>=0 && x<w::kScreenW && y>=0 && y<w::kScreenH);
    // The first sample owns the entire contact, even across a screen
    // transition. Moving onto the knob cannot promote a rejected press.
    if (s.ignored_contact || (result==UnlockSlide::Result::Pass && keysPaused() && s.shown!=Screen::Sleep)) {
        s.ignored_contact=down;
        if (ignored) *ignored=true;
        return true;
    }
    if(result!=UnlockSlide::Result::Pass){
        if(result==UnlockSlide::Result::OpenPin){
            defer([]{
                if(!unlockAvailable()) return;
                faceAction();
                if(s.hooks.interaction) s.hooks.interaction();
                if(s.hooks.slideAccepted) s.hooks.slideAccepted();
            });
        }
        if(!s.unlock.armed && s.unlock.preview){
            s.unlock.preview=false;
            s.face_dirty=true;
        }
        return true;
    }
    return sosSample(x,y,down,first);
}

void arcadeMode(bool on){if(s.hooks.arcade)s.hooks.arcade(on);}
void refreshOpportunity(bool game) {
    if(s.hooks.transition) s.hooks.transition(game);
}
void requestFullRefresh() {
    if (s.hooks.request_full_refresh) s.hooks.request_full_refresh();
}

namespace {

void showOff() {
    w::keyboardClose();
    s.be->setLightingAwake(false);
    s.lighting_valid=false;
    w::closeModal();
    hideToast();
    if (s.bar) lv_obj_add_flag(s.bar, LV_OBJ_FLAG_HIDDEN);
    s.off_scr = theme::createScreen();
    auto* c=content(s.off_scr,false);
    quietArtwork(c,true);
    lv_scr_load(s.off_scr);
    s.off = true;
    refreshOpportunity();
}
}

// A registration technology and a service policy are independent.
// Revalidate after every deferred tap, including the confirmation dialog.
static bool canChangeMobile() {
    return ownerUnlocked() && !s.off && !s.sos_open && !s.fall_countdown.active &&
        s.m.call.state==CallState::Idle && !s.m.call.preparing && !s.m.status.tool_busy;
}

bool canSelectTechnology(int code) {
    if (code==2) return true;
    if (code!=13 && code!=38) return false;
    if (code==13 && cellular::offerRecovery(s.m.status)) return false;
    // Keep the normal choices during discovery. An explicit negative
    // CNMP test result takes precedence over the baseline modem profile.
    using N=modem::NativeAudio;
    const uint32_t bit=code==13 ? N::Gsm : N::Lte;
    return !(s.be->modemAbilities(true)&bit) || (s.be->modemAbilities(false)&bit);
}

void selectTechnology(int code,bool quick) {
    if (!canChangeMobile()) return;
    if (!s.m.settings.modemOn()) return w::notice(TR("Cellular"),TR("Turn the modem on first."));
    const bool recover=cellular::offerRecovery(s.m.status);
    if (!canSelectTechnology(code)) return w::notice(TR("Unavailable"),TR("Not supported"));
    if (!recover && code==cellular::technology(s.m.status)) return;
    w::confirm(cellular::technologyLabel(code),code==13 ?
        cellular::gsmWarning() : code==2 ?
        TR("Allow LTE and 2G? This setting persists. Service may stop briefly.") :
        TR("Use only this technology? Calls, SMS and data may stop where it is unavailable."),
        TR("Apply"),[code,quick,recover] {
            if (!canChangeMobile() || !s.m.settings.modemOn() || !canSelectTechnology(code) ||
                recover!=cellular::offerRecovery(s.m.status) ||
                !s.be->simService(recover ? modem::SimAction::RecoverNetwork : modem::SimAction::RadioMode,std::to_string(code)))
                w::notice(TR("Unavailable"),TR("Check the mobile network."));
            else if (quick) s.quickTechnologyPending=true;
        },TR("Cancel"));
}

void mobileMenu(bool quick) {
    if (!canChangeMobile()) {
        if (ownerUnlocked()) w::notice(TR("Unavailable"),TR("Finish calls and modem operations, then retry."));
        return;
    }
    if (s.m.settings.radio_silence)
        return w::notice(TR("Radio silence"),TR("Radio silence is active. Change it in Connections."));
    std::vector<std::pair<std::string,w::Fn>> choices;
    if (quick && s.m.settings.modemOn()) {
        choices.emplace_back(TR("Network technology"),[] {
            std::vector<std::pair<std::string,w::Fn>> tech;
            const auto checked=cellular::technology(s.m.status);
            for (int code:cellular::technologies) if (canSelectTechnology(code)) {
                std::string name=cellular::technologyLabel(code);
                if (code==checked) name+=" " LV_SYMBOL_OK;
                tech.emplace_back(std::move(name),[code]{selectTechnology(code,true);});
            }
            w::choose(TR("Network technology"),tech);
        });
    }
    for (auto mode:{LteMode::Both,LteMode::Voice,LteMode::Data,LteMode::Off}) {
        if (!s.m.features.cellular && (mode==LteMode::Voice || mode==LteMode::Both)) continue;
        choices.emplace_back(cellular::serviceLabel(mode),[mode,quick] {
            const auto apply=[mode,quick] {
                if (!canChangeMobile() || s.m.settings.radio_silence) return;
                if (mode!=s.m.settings.lteMode()) {
                    s.m.settings.setLteMode(mode);
                    settingsChanged();
                }
                if (quick) quickRadios();
            };
            if (mode!=LteMode::Off || mode==s.m.settings.lteMode()) return apply();
            w::confirm(TR("Turn the modem off?"), s.m.features.emergency_call ?
                TR("Ordinary calls, SMS and data stop. Confirmed 112 can temporarily start the modem.") :
                TR("Calls, SMS and data are unavailable until you turn it on again."),
                TR("Turn off"),apply,TR("Cancel"));
        });
    }
    w::choose(TR("Cellular services"),choices);
}

void powerMenu() {
    w::choose(TR("Power"), {{TR(LV_SYMBOL_REFRESH " Restart"), [] {
                             if(s.be->alarmBook.ring())return;
                             showToast(TR(LV_SYMBOL_REFRESH " Restarting"), TR("Saving and stopping the radio"), 0);
                             s.be->restart();
                         }},
                        {TR(LV_SYMBOL_POWER " Power off"), [] {
                             defer([] {
                                 if(s.be->alarmBook.ring())return;
                                 showOff();
                                 s.be->powerOff();
                             });
                         }}});
}

void powerOffFailed(const std::string& why) {
    if (!s.off) return;
    s.off = false;
    if (s.off_scr) {
        lv_obj_t* o = s.off_scr;
        s.off_scr = nullptr;
        s.shown = Screen::None;
        present();
        lv_obj_del(o);
    }
    updateBar();
    showToast(TR(LV_SYMBOL_POWER " Still on"), why, 0);
}

void settingsChanged() {
    hideToast();
    if(displayInverted!=s.m.settings.display_inverted){displayInverted=s.m.settings.display_inverted;refreshOpportunity();lv_obj_invalidate(lv_scr_act());lv_obj_invalidate(lv_layer_top());}
    const bool localeChanged = i18n::current() != s.m.settings.language;
    i18n::select(s.m.settings.language);
    if (localeChanged) s.pin_dirty = s.call_dirty = s.warn_dirty = true;
    theme::selectFontPack(s.m.settings.font_pack,s.m.settings.font_size);
    s.be->saveSettings(s.m.settings);
    if(s.alarm_timezone!=s.m.settings.timezone_idx){s.alarm_timezone=s.m.settings.timezone_idx;s.be->alarmTimezoneChanged();}
    if (s.app) s.app->onChange({Change::Settings});
    updateBar();
    s.menu_dirty = true;
    s.face_dirty = true;
}

}
