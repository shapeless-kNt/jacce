#include "FakeBackend.h"
#include "core/config/FirmwareVersion.h"
#include "ui/BootScreen.h"
#include "ui/CalendarTasks.h"
#include "ui/Cellular.h"
#include "ui/WifiSignal.h"
#include "ui/CellDiagnostics.h"
#include "ui/LockNotice.h"
#include "Shell.h"
#include "DisplayPolarity.h"
#include "Theme.h"
#include <fstream>
#include "FeedDownload.h"
#include "Text.h"
#include <ctime>
#include "Widgets.h"
#include "ClockSettings.h"
#include "PasscodePolicy.h"
#include "ui/apps/VoiceChoice.h"
#include "assets/assets.h"
#include <algorithm>
#include <array>
#include <fstream>
#include "boards/tdeckmax/hal/KeyboardMap.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <set>
#include <vector>

using namespace jacce::ui;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while(0)
static lv_color_t pixels[240*320], buffer[240*320];
static uint32_t timestamp=0;
static lv_point_t touchPt{};
static bool touchDown=false;
static void pointerRead(lv_indev_drv_t*,lv_indev_data_t* data) {
    data->point=touchPt;
    data->state=touchDown?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
}
static void flush(lv_disp_drv_t* d, const lv_area_t* a, lv_color_t* color) {
    for(int y=a->y1; y<=a->y2; ++y) for(int x=a->x1; x<=a->x2; ++x)
        if (x>=0 && x<240 && y>=0 && y<320) {auto col=color[(y-a->y1)*(a->x2-a->x1+1)+x-a->x1];pixels[y*240+x]=displayInverted?(col.full?lv_color_black():lv_color_white()):col;}
    lv_disp_flush_ready(d);
}
static void tick() { for(int i=0;i<4;i++){ timestamp+=50; lv_tick_inc(50); shell::tick(timestamp); lv_timer_handler(); } }
static void singleSide(){shell::userInput();shell::sideButton();}
static void tapPoint(int x,int y) {
    touchPt={lv_coord_t(x),lv_coord_t(y)};
    touchDown=true; tick(); touchDown=false; tick();
}
static lv_obj_t* findLabel(lv_obj_t* root, const std::string& value) {
    if (lv_obj_has_flag(root, LV_OBJ_FLAG_HIDDEN)) return nullptr;
    if (lv_obj_check_type(root, &lv_label_class)) {
        const std::string label=lv_label_get_text(root);
        const std::string translated=TR(value.c_str());
        if(label==translated || label==value || (label.size()>translated.size()+2 && label.compare(label.size()-translated.size()-2, translated.size()+2,"  "+translated)==0)) return root;
    }
    for(uint32_t i=0;i<lv_obj_get_child_cnt(root);++i) if(auto* r=findLabel(lv_obj_get_child(root,i),value)) return r;
    return nullptr;
}
static lv_obj_t* findType(lv_obj_t* root,const lv_obj_class_t* type) {
    if (lv_obj_check_type(root,type)) return root;
    for(uint32_t i=0;i<lv_obj_get_child_cnt(root);++i) if(auto* r=findType(lv_obj_get_child(root,i),type)) return r;
    return nullptr;
}
static bool hasLabelText(lv_obj_t* root, const std::string& value) {
    if (lv_obj_has_flag(root, LV_OBJ_FLAG_HIDDEN)) return false;
    if (lv_obj_check_type(root, &lv_label_class) &&
        std::string(lv_label_get_text(root)).find(value) != std::string::npos) return true;
    for (uint32_t i=0; i<lv_obj_get_child_cnt(root); ++i)
        if (hasLabelText(lv_obj_get_child(root, i), value)) return true;
    return false;
}

static void checkDiagnosticRow(const char* label, const std::string& value) {
    auto* row = findLabel(lv_scr_act(), label);
    while (row && !lv_obj_check_type(row, &lv_btn_class)) row = lv_obj_get_parent(row);
    if (!row || !findLabel(row, value)) std::fprintf(stderr, "Missing row %s = %s\n", label, value.c_str());
    CHECK(row && findLabel(row, value));
    lv_area_t a{};
    lv_obj_get_coords(findLabel(row, value), &a);
    CHECK(a.x1 >= 0 && a.x2 < 240);
}
static void checkCellDiagnostics() {
    using namespace jacce;
    model::Status st;
    modem::ModemEvent e;
    auto read = [&](uint32_t id, const char* text, int v = -1, int v2 = -1) {
        e.id = id; e.text = text; e.value = v; e.value2 = v2;
        cellular::diagnostics(st, e);
    };
    auto equals = [](const char* actual, const char* expected) {
        return actual && std::string(actual) == TR(expected);
    };
    CHECK(equals(cellular::unavailable(st), "Unavailable"));
    CHECK(equals(cellular::observed(-2), "Not supported"));
    CHECK(equals(cellular::observed(-1), "Unknown"));
    CHECK(equals(cellular::observed(0), "No"));
    CHECK(equals(cellular::observed(1), "Yes"));
    CHECK(equals(cellular::observed(2), "Unknown"));
    CHECK(equals(cellular::networkRegistration(2), "Registering"));
    CHECK(equals(cellular::networkRegistration(3), "Denied"));
    CHECK(equals(cellular::networkRegistration(4), "Unknown"));
    CHECK(equals(cellular::networkRegistration(6), "SMS only"));
    CHECK(equals(cellular::dataLink(model::DataLink::Failed), "Error"));
    e.state = modem::ModemState::Idle;
    cellular::state(st, e);
    CHECK(!cellular::unavailable(st));
    st.creg = st.cereg = 1;
    st.ims_registered = 0;
    read(4, "LTE / AUTO / 4.001V");
    read(5, "FDN=0 MO=1 SMS=3");
    read(14, "LTE", 20);
    read(18, "", -103, -19);
    read(16, "", 1, 0);
    CHECK(st.ims_supported == 1 && st.volte_available == 0 && st.call_volte == -1);
    CHECK(st.radio_tech == "LTE" && st.lte_band == 20);
    CHECK(cellular::signalStrength(st) == "-103 dBm");
    CHECK(cellular::signalQuality(st) == (i18n::current() == i18n::Language::English ? "-9.5 dB" : "-9,5 dB"));
    CHECK(equals(cellular::gsmFallback(st), "Unknown"));
    CHECK(equals(cellular::smsSending(st), "Yes"));
    read(4, "LTE / LTE only / ?");
    CHECK(equals(cellular::gsmFallback(st), "No"));
    read(5, "FDN=? MO=? SMS=?");
    CHECK(equals(cellular::smsSending(st), "Unknown"));
    read(5, "FDN=1 MO=0 SMS=0");
    CHECK(equals(cellular::smsSending(st), "No"));
    for (auto v : {"ims", "xcap", "data.example,user", "1234567890.example"}) {
        read(15, v);
        CHECK(st.internet_apn.empty());
    }
    read(15, "data.example");
    CHECK(st.internet_apn == "data.example");
    read(17, "CEREG 3 / 15");
    CHECK(st.reg_error == "CEREG 3 / 15" && st.reg_error == st.last_error);
    read(19, "", 2);
    CHECK(equals(cellular::observed(st.call_volte), "Unknown") && !st.last_call_csfb);
    read(19, "", 0, 1);
    CHECK(st.last_call_csfb);
    e.value = 1; e.value2 = 0; e.registered = true;
    cellular::registration(st,e);
    CHECK(st.lte_band == -1 && st.rsrp == -999 && st.rsrq_x2 == -999);
    CHECK(st.volte_available == -1 && st.ims_registered == -1 && st.call_volte == 0);
    read(14, "GSM", 20);
    st.csq = 0;
    CHECK(st.lte_band == -1 && cellular::signalStrength(st) == "CSQ 0/31");
    CHECK(cellular::signalQuality(st) == TR("Unavailable"));
    read(16, "", -2, -1);
    CHECK(st.ims_supported == -2 && st.volte_available == -1);
    e.state = modem::ModemState::NoSim;
    cellular::state(st,e);
    CHECK(st.csq == -1 && st.radio_tech.empty() && st.internet_apn.empty());
    CHECK(st.call_volte == -1 && st.ims_supported == -1 && !st.last_call_csfb);
    e.state = modem::ModemState::Error; e.error = modem::ErrorReason::Unresponsive;
    cellular::state(st,e);
    CHECK(equals(cellular::unavailable(st), "Error"));
    CHECK(st.last_error == TR("Modem not responding"));
}
static void checkCellularStatus() {
    using namespace jacce;
    using M = modem::ModemState;
    model::Status st;
    modem::ModemEvent e;
    e.state = M::Idle;
    cellular::state(st, e);
    e.value = 0; e.value2 = 1; e.registered = true;
    cellular::registration(st, e);
    st.signal_bars = cellular::bars(17);
    for (auto state : {M::Outgoing, M::Active, M::Idle, M::Incoming, M::Active}) {
        e.state = state;
        cellular::state(st, e);
        CHECK(st.onNetwork() && cellular::signalIcon(st) == 0xe133);
    }
    for (auto csq : {0, 1, 99}) {
        st.signal_bars = cellular::bars(csq);
        CHECK(st.onNetwork() && cellular::signalIcon(st) != 0xe121);
    }
    e.id = 10; e.text = "VoPS 1 / IMS 0 / EPS 2"; cellular::diagnostics(st, e);
    e.id = 11; e.text = "ATD / EPS lost / CEREG 0"; cellular::diagnostics(st, e);
    CHECK(st.voice_diag == "VoPS 1 / IMS 0 / EPS 2" && st.eps_loss == e.text);
    e.id = 12; e.text = "IPV4V6 / NETWORK"; cellular::diagnostics(st, e);
    e.id = 13; e.text = "IMS YES"; cellular::diagnostics(st, e);
    CHECK(st.pdp1 == "IPV4V6 / NETWORK" && st.radio_ims == "IMS YES");
    e.value2 = 2; e.registered = false;
    cellular::registration(st, e);
    CHECK(!st.onNetwork() && cellular::signalIcon(st) == 0xe134);
    CHECK(cellular::signalIcon(st, true) == 0xe135);
    CHECK(st.last_detach == "0 / 2" && st.modem_event.empty());
    CHECK(st.voice_diag.empty() && st.eps_loss == "ATD / EPS lost / CEREG 0");
    CHECK(st.pdp1 == "IPV4V6 / NETWORK" && st.radio_ims.empty());
    e.id = 13; e.text = "CHECKING"; cellular::diagnostics(st, e);
    st.apn_error = "READ ERROR"; st.apn_request = model::Status::ApnRequest::Failed;
    e.id = 0; e.text = "RDY / modem reboot"; cellular::diagnostics(st, e);
    e.id = 4; e.text = "LTE / LTE only / 3.749V"; cellular::diagnostics(st, e);
    CHECK(st.forcedRadioMode());
    e.value = -1; e.text = "SMS: not registered";
    CHECK(cellular::smsFailure(e) == "SMS: not registered");
    e.value = 304; e.text = "CMGS: CMS 304 after data";
    st.sms_error = cellular::smsFailure(e);
    CHECK(st.sms_error == e.text);
    e.flag = true;
    CHECK(cellular::smsFailure(e).find(TR("Check before resending.")) != std::string::npos);
    e.state = M::Booting; e.flag = false; cellular::state(st, e);
    CHECK(!st.forcedRadioMode() && !st.onNetwork() && st.creg == -1);
    CHECK(st.last_detach == "0 / 2" && st.modem_event == "RDY / modem reboot");
    CHECK(st.sms_error == "CMGS: CMS 304 after data");
    CHECK(st.pdp1.empty() && st.radio_ims.empty() && st.apn_error.empty());
    CHECK(st.apn_request == model::Status::ApnRequest::Idle);
    CHECK(st.eps_loss == "ATD / EPS lost / CEREG 0");
    e.id = 11; e.text.clear(); cellular::diagnostics(st,e);
    CHECK(st.eps_loss.empty());
    e.text = "EPS lost"; cellular::diagnostics(st,e);
    e.id = 10; e.text = "VoPS 0"; cellular::diagnostics(st,e);
    e.state = M::NoSim; cellular::state(st,e);
    CHECK(st.voice_diag.empty() && st.eps_loss.empty());
    for (bool coalesced : {false,true}) {
        st.modem_model="A7682E";st.baseband="test-revision";st.ims_profile="profile";
        st.ims_registered=st.ims_voice=st.ims_sms=1;
        st.apn_request=model::Status::ApnRequest::Requested;
        e.id=12;e.text="CHECKING";cellular::diagnostics(st,e);
        if (!coalesced) { e.id=13;e.text="RESTART";cellular::diagnostics(st,e); }
        e.state=M::Booting;e.flag=coalesced;cellular::state(st,e);
        CHECK(st.modem_model=="A7682E" && st.baseband=="test-revision" && st.ims_profile=="profile");
        CHECK(st.sim_busy && st.apn_request==model::Status::ApnRequest::Requested);
        CHECK(st.radio_ims=="RESTART" && st.pdp1=="CHECKING" && st.ims_registered==-1);
        CHECK(st.ims_voice==-1 && st.ims_sms==-1);
        e.state=M::Off;cellular::state(st,e);
        CHECK(!st.sim_busy && st.modem_model.empty() && st.baseband.empty() && st.ims_profile.empty());
        CHECK(st.pdp1.empty() && st.radio_ims.empty() && st.apn_request==model::Status::ApnRequest::Idle);
    }
}
// Independent scenarios start at the settings root, even after a prior
// scenario left an editor or details page open.
static void settingsRoot(){
    shell::openApp("settings");tick();
    for(unsigned depth=0;depth<12&&!(findLabel(lv_scr_act(),"Device & controls")&&findLabel(lv_scr_act(),"Alerts & SOS"));++depth){
        shell::back();tick();
        CHECK(std::string(shell::currentAppId())=="settings");
    }
    CHECK(findLabel(lv_scr_act(),"Device & controls"));
}
static void treePress(const std::string& text,bool held=false) {
    auto* obj=findLabel(lv_scr_act(),text);
    while(obj&&!lv_obj_check_type(obj,&lv_btn_class))obj=lv_obj_get_parent(obj);
    if(!obj)std::fprintf(stderr,"Missing node %s\n",text.c_str());
    CHECK(obj);lv_event_send(obj,held?LV_EVENT_LONG_PRESSED:LV_EVENT_SHORT_CLICKED,nullptr);
    lv_event_send(obj,LV_EVENT_CLICKED,nullptr);tick();
}
static void click(const std::string& text) {
    auto* label=w::modalOpen()?findLabel(lv_layer_top(),text):findLabel(lv_scr_act(),text);
    if (!label) label=findLabel(lv_layer_top(),text);
    if (!label) std::fprintf(stderr,"Missing label: %s\n",text.c_str());
    CHECK(label);
    auto* obj=label;
    while(obj && !lv_obj_check_type(obj,&lv_btn_class)) obj=lv_obj_get_parent(obj);
    if(!obj)std::fprintf(stderr,"Not a button %s\n",text.c_str());
    CHECK(obj); lv_event_send(obj,LV_EVENT_CLICKED,nullptr); tick();
}
static void touchButton(const std::string& text) {
    auto* label = findLabel(lv_scr_act(),text);
    CHECK(label);
    auto* button = lv_obj_get_parent(label);
    CHECK(lv_obj_check_type(button,&lv_btn_class));
    lv_area_t a{};
    lv_obj_get_coords(button,&a);
    CHECK(a.x1>=0 && a.x2<240 && a.y1>=0 && a.y2<320);
    tapPoint((a.x1+a.x2)/2,(a.y1+a.y2)/2);
}
static lv_obj_t* activeKeyboard() {
    auto* label=findLabel(lv_scr_act(),LV_SYMBOL_KEYBOARD "  Hide keyboard " LV_SYMBOL_DOWN);
    CHECK(label);
    auto* panel=lv_obj_get_parent(lv_obj_get_parent(label));
    auto* matrix=lv_obj_get_child(panel,1);
    CHECK(lv_obj_check_type(matrix,&lv_btnmatrix_class));
    return matrix;
}
static void collectAscii(std::set<char>& chars) {
    auto* matrix=activeKeyboard();
    const char** map=lv_btnmatrix_get_map(matrix);
    for (;**map;++map) {
        if (std::string(*map)==TR("Space")) chars.insert(' ');
        else if (std::strlen(*map)==1 && **map>=32 && **map<=126) chars.insert(**map);
    }
}
static void tapKeyboard(const char* key) {
    auto* label=findLabel(lv_scr_act(),LV_SYMBOL_KEYBOARD "  Hide keyboard " LV_SYMBOL_DOWN);
    CHECK(label);
    auto* panel=lv_obj_get_parent(lv_obj_get_parent(label));
    auto* matrix=lv_obj_get_child(panel,1);
    CHECK(lv_obj_check_type(matrix,&lv_btnmatrix_class));
    CHECK(lv_obj_get_height(panel)==156);
    lv_area_t coords{}; lv_obj_get_coords(panel,&coords);
    CHECK(coords.y1==164 && coords.y2==319);
    auto* m=reinterpret_cast<lv_btnmatrix_t*>(matrix);
    lv_obj_update_layout(matrix);
    for (uint16_t i=0;i<m->btn_cnt;++i) {
        const char* t=lv_btnmatrix_get_btn_text(matrix,i);
        if(t && std::string(t)==TR(key)) {
            lv_area_t a=m->button_areas[i], screen{};
            lv_obj_get_coords(matrix,&screen);
            tapPoint(screen.x1+(a.x1+a.x2)/2,screen.y1+(a.y1+a.y2)/2);
            return;
        }
    }
    std::fprintf(stderr,"Missing keyboard key %s\n",key);
    CHECK(false);
}
static void toggleKeyboard(bool full) {
    auto* label=findLabel(lv_scr_act(), full?LV_SYMBOL_KEYBOARD "  Keyboard " LV_SYMBOL_UP:
                                                    LV_SYMBOL_KEYBOARD "  Hide keyboard " LV_SYMBOL_DOWN);
    CHECK(label);
    lv_area_t c{}; lv_obj_get_coords(lv_obj_get_parent(label),&c);
    tapPoint((c.x1+c.x2)/2,(c.y1+c.y2)/2);
    CHECK(findLabel(lv_scr_act(), full?LV_SYMBOL_KEYBOARD "  Hide keyboard " LV_SYMBOL_DOWN:
                                                    LV_SYMBOL_KEYBOARD "  Keyboard " LV_SYMBOL_UP));
}
static void fill(const char* text) {
    auto* field=findType(lv_scr_act(),&lv_textarea_class);
    CHECK(field); lv_textarea_set_text(field,text);
}
static lv_obj_t* findField(lv_obj_t* root, const char* placeholder) {
    if (lv_obj_check_type(root,&lv_textarea_class) &&
        std::string(lv_textarea_get_placeholder_text(root)) == TR(placeholder)) return root;
    for (uint32_t i=0;i<lv_obj_get_child_cnt(root);++i)
        if (auto* result=findField(lv_obj_get_child(root,i),placeholder)) return result;
    return nullptr;
}
static void fillField(const char* placeholder,const char* text) {
    auto* field=findField(lv_scr_act(),placeholder);
    CHECK(field); lv_textarea_set_text(field,text);
}
static void snap(const char* name) {
    const char* dir=std::getenv("JACCE_SNAP_DIR"); if(!dir) return;
    std::string path=std::string(dir)+"/"+name+".pgm";
    FILE* f=std::fopen(path.c_str(),"wb"); CHECK(f);
    std::fprintf(f,"P5\n240 320\n255\n");
    for(auto p:pixels) std::fputc(p.full?255:0,f);
    std::fclose(f);
}

// Find the radio row on either the face or the independent top layer.
static lv_obj_t* radioLabel(lv_obj_t* root) {
    if (lv_obj_has_flag(root, LV_OBJ_FLAG_HIDDEN)) return nullptr;
    if (lv_obj_check_type(root, &lv_label_class) &&
        lv_obj_get_style_text_font(root, LV_PART_MAIN) == theme::kFontStatusIcons)
        return root;
    for (uint32_t i=0; i<lv_obj_get_child_cnt(root); ++i)
        if (auto* row = radioLabel(lv_obj_get_child(root, i))) return row;
    return nullptr;
}

static void checkWifiSignal() {
    using W = jacce::model::WifiState;
    jacce::model::Status st;
    st.wifi = W::Connected;
    for (int rssi : {0, 1, -127, -128}) {
        st.wifi_rssi = int8_t(rssi);
        CHECK(!wifiSignal::valid(rssi) && wifiSignal::icon(st)==0xe136);
    }
    CHECK(wifiSignal::bars(-55)==4 && wifiSignal::bars(-56)==3);
    CHECK(wifiSignal::bars(-65)==3 && wifiSignal::bars(-66)==2);
    CHECK(wifiSignal::bars(-75)==2 && wifiSignal::bars(-76)==1);
    CHECK(wifiSignal::bars(-85)==1 && wifiSignal::bars(-86)==0);
    st.wifi_rssi = -45;
    st.wifi = W::NoNetwork;
    CHECK(wifiSignal::icon(st)==0xe136 && wifiSignal::icon(st,true)==0xe136);
    st.wifi = W::Off;
    CHECK(wifiSignal::icon(st,true)==0xe123);
    st.wifi = W::Connecting;
    CHECK(wifiSignal::icon(st)==0xe136 && wifiSignal::icon(st,true)==0xe135);
    wifiSignal::Filter f;
    CHECK(!f.changed(-65,-66,10));
    CHECK(!f.changed(-65,-64,500));
    CHECK(!f.changed(-65,-66,1200));
    CHECK(f.changed(-65,-66,2300));
    CHECK(f.changed(-66,-60,2301));
    CHECK(f.changed(-60,0,2302));
    CHECK(!f.changed(-65,-66,UINT32_MAX-400));
    CHECK(f.changed(-65,-66,699));
}

static void checkRadioFrames(FakeBackend& backend, bool face) {
    using M = jacce::model::ModemState;
    auto& st = shell::model().status;
    const auto saved = st;
    const auto clock = backend.now();
    // Keep minute and charge indicators constant across the two blink phases.
    CHECK(backend.setClock(clock - clock%60 + 15));
    st.charging = true;
    st.battery_pct = 100;
    const std::string prefix = face ? "cell-face-" : "cell-menu-";
    auto refresh = [] { shell::settingsChanged(); tick(); lv_refr_now(nullptr); };
    auto glyph = [&](unsigned slot = 0) {
        auto* label = radioLabel(face ? lv_scr_act() : lv_layer_top());
        CHECK(label);
        // All status symbols are three-byte UTF-8 private-use code points.
        const char* text = lv_label_get_text(label);
        CHECK(text && std::strlen(text) >= 3*(slot+1));
        const auto* p = reinterpret_cast<const unsigned char*>(text+3*slot);
        CHECK(p[0]==0xee && (p[1]&0xc0)==0x80 && (p[2]&0xc0)==0x80);
        return 0xe000u | ((p[1]&63u)<<6) | (p[2]&63u);
    };
    auto compare = [&](unsigned code, const char* name, unsigned slot = 0) {
        CHECK(glyph(slot) == code);
        auto* label = radioLabel(face ? lv_scr_act() : lv_layer_top());
        lv_area_t a{};
        lv_obj_get_coords(label,&a);
        lv_point_t offset{};
        lv_label_get_letter_pos(label,slot,&offset);
        const int x0=a.x1+offset.x, y0=a.y1+offset.y;
        CHECK(x0>=0 && x0+16<=240 && y0>=0 && y0+16<=(face ? 24 : w::kBarH));
        auto* font = theme::kFontStatusIcons;
        lv_font_glyph_dsc_t d{};
        CHECK(lv_font_get_glyph_dsc(font,&d,code,0) && !d.is_placeholder);
        const auto* bits = lv_font_get_glyph_bitmap(font,code);
        CHECK(d.bpp==1 && font->line_height==16);
        int ink=0;
        for (int y=0;y<16;++y) for (int x=0;x<16;++x) {
            const int gx=x-d.ofs_x, gy=y-(16-font->base_line-d.box_h-d.ofs_y);
            bool black=false;
            if (gx>=0 && gx<d.box_w && gy>=0 && gy<d.box_h) {
                CHECK(bits);
                const int bit=gy*d.box_w+gx;
                black=bits[bit/8] & (0x80u>>(bit%8));
            }
            CHECK(black == (pixels[(y0+y)*240+x0+x].full==0));
            ink+=black;
        }
        CHECK((ink==0)==(code==0xe135));
        snap((prefix+name).c_str());
        return lv_point_t{lv_coord_t(x0),lv_coord_t(y0)};
    };

    st.modem=M::Off;
    refresh();
    compare(0xe121,"off");
    st.modem=M::Idle;
    st.registration=1; st.creg=0; st.cereg=1;
    st.radio_tech.clear(); st.rsrp=-999; st.csq=17; st.signal_bars=cellular::bars(17);
    CHECK(cellular::signalIcon(st)==0xe133);
    st.csq=-1; st.signal_bars=-1;
    CHECK(cellular::signalIcon(st)==0xe134);
    struct Rat { const char* name; unsigned index; };
    for (auto rat : {Rat{"GSM",0},Rat{"GPRS",1},Rat{"EDGE",1},Rat{"UMTS",2},Rat{"NR",4},Rat{"LTE",3}}) {
        st.radio_tech=rat.name;
        refresh();
        compare(0xe150+5*rat.index,rat.name);
    }
    struct Level { int dbm; unsigned bars; const char* name; };
    for (auto level : {Level{-113,1,"lte-1"},Level{-105,2,"lte-2"},Level{-92,3,"lte-3"},Level{-80,4,"lte-4"}}) {
        st.rsrp=level.dbm;
        refresh();
        compare(0xe150+15+level.bars,level.name);
    }
    st.registration=0; st.cereg=0;
    refresh();
    compare(0xe134,"no-service");
    CHECK(cellular::signalIcon(st,true)==0xe134);
    st.modem=M::Booting;
    CHECK(cellular::signalIcon(st)==0xe134 && cellular::signalIcon(st,true)==0xe135);
    st.modem=M::Registering;
    st.cereg=2;
    refresh();
    const auto initial=glyph();
    CHECK(initial==0xe134 || initial==0xe135);
    const unsigned opposite=initial==0xe134?0xe135:0xe134;
    const auto origin=compare(initial,initial==0xe134?"search-on":"search-off");
    const std::vector<lv_color_t> before(pixels,pixels+240*320);
    uint32_t firstEdge=0;
    for (int i=0;i<48;++i) {
        timestamp+=50; lv_tick_inc(50); shell::tick(timestamp); lv_timer_handler();
        if (glyph()==(firstEdge ? opposite : initial)) continue;
        lv_refr_now(nullptr);
        if (firstEdge) {
            CHECK(timestamp-firstEdge==1100 && glyph()==initial);
            CHECK(!std::memcmp(before.data(),pixels,sizeof(pixels)));
            break;
        }
        firstEdge=timestamp;
        const auto other=compare(opposite,opposite==0xe134?"search-on":"search-off");
        CHECK(other.x==origin.x && other.y==origin.y);
        for (int y=0;y<320;++y) for (int x=0;x<240;++x)
            if (x<origin.x || x>=origin.x+16 || y<origin.y || y>=origin.y+16)
                CHECK(before[y*240+x].full==pixels[y*240+x].full);
    }
    CHECK(firstEdge && glyph()==initial);

    // Drive the real simulated Wi-Fi association. The cellular icon stays
    // fixed while Wi-Fi alone blinks, and vice versa after association.
    auto& settings = shell::model().settings;
    const auto originalSettings = settings;
    st.modem = M::Idle;
    st.registration = 1;
    st.cereg = 1;
    settings.wifi_on = false;
    settings.wifi_networks.clear();
    refresh();
    const auto cell = glyph();
    const auto wifiOrigin = compare(0xe123,"wifi-off",1);
    settings.wifi_on = true;
    refresh();
    compare(0xe136,"wifi-no-network",1);
    CHECK(wifiSignal::icon(st,true) == 0xe136);
    settings.wifi_networks = {{"Casa","testpassword",{}}};
    refresh();
    CHECK(st.wifi == jacce::model::WifiState::Connecting);
    compare(0xe136,"wifi-joining",1);
    const auto start = timestamp;
    const std::vector<lv_color_t> joining(pixels,pixels+240*320);
    while (glyph(1) != 0xe135 && timestamp-start < 1200) {
        timestamp += 50; lv_tick_inc(50); shell::tick(timestamp); lv_timer_handler();
        CHECK(glyph()==cell);
    }
    lv_refr_now(nullptr);
    CHECK(timestamp-start==950); // 150 ms already elapsed during refresh().
    const auto gap = compare(0xe135,"wifi-blink",1);
    CHECK(gap.x==wifiOrigin.x && gap.y==wifiOrigin.y);
    for (int y=0;y<320;++y) for (int x=0;x<240;++x)
        if (x<gap.x || x>=gap.x+16 || y<gap.y || y>=gap.y+16)
            CHECK(joining[y*240+x].full==pixels[y*240+x].full);
    for (int i=0;i<3;++i) tick();
    CHECK(st.wifi==jacce::model::WifiState::Connected && st.wifi_rssi==-48);
    lv_refr_now(nullptr);
    compare(0xe122,"wifi-4",1);
    // A changed RSSI alone must reach the second glyph without a status
    // event or another layout pass, even with an unchanged first glyph.
    for (auto v : {Level{-56,3,"wifi-3"},Level{-66,2,"wifi-2"},Level{-76,1,"wifi-1"},
                   Level{-86,0,"wifi-weak"},Level{0,0,"wifi-unknown"}}) {
        st.wifi_rssi = int8_t(v.dbm);
        tick(); lv_refr_now(nullptr);
        const auto pos=compare(0xe136+v.bars,v.name,1);
        CHECK(pos.x==gap.x && pos.y==gap.y && glyph()==cell);
    }
    st.wifi_rssi = -55;
    st.modem = M::Registering;
    st.registration = 0;
    st.cereg = 2;
    tick();
    for (int i=0;i<6;++i) tick();
    CHECK(glyph()==0xe135 && glyph(1)==0xe122);
    settings = originalSettings;
    st=saved;
    CHECK(backend.setClock(clock));
    refresh();
}

// Check the compositor against the source artwork. A white rectangle without
// any labels must fail even if it is also present in the no-message view.
static void checkLockArt(bool withCard) {
    auto* image=findType(lv_scr_act(),&lv_img_class);
    CHECK(image);
    auto* src=static_cast<const lv_img_dsc_t*>(lv_img_get_src(image));
    CHECK(src && src->header.cf==LV_IMG_CF_INDEXED_1BIT);
    lv_area_t a{}; lv_obj_get_coords(image,&a);
    const bool custom=src->header.h==320;
    const int top=custom ? 186 : 122;
    const int pitch=(src->header.w+7)/8;
    for (int y=custom ? 117 : a.y1; y<=(custom ? 257 : a.y2); ++y)
        for (int x=a.x1;x<=a.x2;++x) {
            if (withCard && x>=8 && x<232 && y>=top && y<top+64) continue;
            const auto v=src->data[8+(y-a.y1)*pitch+(x-a.x1)/8];
            const bool black=v & (0x80u>>((x-a.x1)%8));
            CHECK(black==(pixels[y*240+x].full==0));
        }
}

static lv_obj_t* lockCard(lv_obj_t* o) {
    if (lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)) return nullptr;
    if (lv_obj_get_width(o)==224 && lv_obj_get_height(o)==64 &&
        lv_obj_has_flag(o,LV_OBJ_FLAG_CLICKABLE)) return o;
    for (uint32_t i=0;i<lv_obj_get_child_cnt(o);++i)
        if (auto* found=lockCard(lv_obj_get_child(o,i))) return found;
    return nullptr;
}

static lv_obj_t* checkLockFrame(const char* name, bool expected) {
    lv_refr_now(nullptr);
    CHECK(!shell::ownerUnlocked() && findLabel(lv_scr_act(),"Unlock"));
    auto* card=lockCard(lv_scr_act());
    CHECK(bool(card)==expected);
    checkLockArt(expected);
    if (card) {
        lv_area_t a{}; lv_obj_get_coords(card,&a);
        CHECK(a.x1==8 && a.y1==(shell::model().settings.custom_wallpaper ? 186 : 122));
        CHECK(lv_obj_get_style_border_width(card,LV_PART_MAIN)>=1);
        CHECK(lv_obj_get_style_radius(card,LV_PART_MAIN)>0);
        CHECK(pixels[a.y1*240+120].full==0 && pixels[a.y2*240+120].full==0);
        auto* label=findType(card,&lv_label_class);
        CHECK(label && lv_obj_is_visible(label) && *lv_label_get_text(label));
    }
    if (name) snap(name);
    return card;
}

static void tapLockCard() {
    auto* card=checkLockFrame(nullptr,true);
    lv_area_t a{}; lv_obj_get_coords(card,&a);
    tapPoint((a.x1+a.x2)/2,(a.y1+a.y2)/2);
    CHECK(!shell::ownerUnlocked());
    auto* field=findType(lv_scr_act(),&lv_textarea_class);
    CHECK(field && lv_textarea_get_password_mode(field));
}

// Use LVGL's actual keypad hit areas so the test exercises the touch path.
static void enterLockCode(const char* code) {
    auto* pad=findType(lv_scr_act(),&lv_btnmatrix_class);
    CHECK(pad);
    auto* matrix=reinterpret_cast<lv_btnmatrix_t*>(pad);
    lv_area_t bounds{}; lv_obj_get_coords(pad,&bounds);
    for (size_t pos=0;;++pos) {
        const std::string key=code[pos] ? std::string(1,code[pos]) : LV_SYMBOL_OK;
        uint16_t i=0;
        while (i<matrix->btn_cnt && key!=lv_btnmatrix_get_btn_text(pad,i)) ++i;
        CHECK(i<matrix->btn_cnt);
        const auto a=matrix->button_areas[i];
        tapPoint(bounds.x1+(a.x1+a.x2)/2,bounds.y1+(a.y1+a.y2)/2);
        if (!code[pos]) break;
        CHECK(!shell::ownerUnlocked());
    }
    tick();
}

static void captureReleaseTour(FakeBackend::Config config) {
    using namespace jacce;
    constexpr char version[]="jacceOS " RSDECK_VERSION_STRING;
    // Same order as the four real stages in boards/tdeckmax/main.cpp.
    static const char* const stages[]={"I/O expander","Keyboard & touch","Mesh (LoRa, Reticulum)","Modem"};
    i18n::select(config.language);
    theme::selectFontPack(config.font_pack,config.font_size);
    boot::show(stages,4,version);
    for (uint8_t i=0;i<4;++i) {
        boot::stageBegin(i);
        boot::stageEnd(i,boot::StageResult::Ok);
    }
    boot::finish();
    lv_refr_now(nullptr);
    CHECK(findLabel(lv_scr_act(),"Ready") && findLabel(lv_scr_act(),version));
    snap("tour-boot");
    config.seed=false;
    FakeBackend backend(config,{});
    shell::Options options; options.start_locked=false; options.auto_lock=false; options.version=version;
    shell::start(backend,nullptr,{},options);
    int64_t epoch=0;
    CHECK(clock::parseLocal("2026-12-21 09:41",epoch) && backend.setClock(epoch+12));
    auto& st=shell::model().status;
    st.modem=model::ModemState::Idle;
    st.modem_model="A7682E";
    st.registration=st.creg=st.cereg=1;
    st.radio_tech="LTE"; st.rsrp=-92; st.rsrq_x2=-19; st.lte_band=3;
    st.operator_name="Demo";
    st.ims_supported=st.ims_switch=st.ims_registered=st.ims_voice=st.volte_available=1;
    st.data=model::DataLink::Up; st.uplink=model::Uplink::Lte;
    shell::home(); tick();
    CHECK(findLabel(lv_scr_act(),"Open apps"));
    snap("tour-home");
    click("Open apps");
    CHECK(findLabel(lv_scr_act(),"Settings"));
    snap("tour-menu");
    click("Settings"); click("About");
    CHECK(hasLabelText(lv_scr_act(),version));
    CHECK(findLabel(lv_scr_act(),"Lilygo T-Deck MAX"));
    CHECK(!findLabel(lv_scr_act(),"This device"));
    CHECK(findLabel(lv_scr_act(),"Thanks to the authors of BitchX"));
    CHECK(findLabel(lv_scr_act(),"Thanks to NeURo for BitchR"));
    snap("tour-about");
    shell::scrollPage(1); tick(); snap("tour-credits");
    shell::back(); tick(); click("Connections"); click("SIM"); click("Modem diagnostics");
    checkDiagnosticRow("Operator","Demo");
    checkDiagnosticRow("Radio technology","LTE");
    checkDiagnosticRow("IMS registered","Yes");
    CHECK(st.last_error.empty());
    snap("tour-modem");
    shell::stop();
}

static void checkLteAndGravity(FakeBackend::Config config) {
    using namespace jacce;
    using Mode = model::LteMode;
    using Data = model::LteData;
    config.seed = false;
    FakeBackend backend(config, {});
    shell::Options options;
    options.start_locked = false;
    options.auto_lock = false;
    shell::start(backend, nullptr, {}, options);
    auto& m = shell::model();
    auto& s = m.settings;
    const auto& saved = backend.savedSettings();
    auto back = [] { shell::back(); tick(); };
    auto mode = [&](Mode expected, const char* text) {
        CHECK(w::modalOpen() && saved.lteMode() == expected);
        for (auto* name : {text, "Quick controls", "Keyboard", "Invert", "Mute"}) {
            auto* label = findLabel(lv_layer_top(), name);
            CHECK(label && std::string(lv_label_get_text(label)) == TR(name));
            auto* font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
            CHECK(lv_txt_get_width(TR(name), std::strlen(TR(name)), font, 0, LV_TEXT_FLAG_NONE) <= lv_obj_get_width(label));
            CHECK(lv_font_get_line_height(font) <= lv_obj_get_height(label));
        }
        CHECK(saved.modemOn() == (expected != Mode::Off));
        CHECK(saved.voiceOn() == (expected == Mode::Voice || expected == Mode::Both));
        CHECK((saved.lteData() != Data::Off) == (expected == Mode::Data || expected == Mode::Both));
    };
    s.setLteMode(Mode::Off);
    shell::settingsChanged();
    settingsRoot();
    tapPoint(120,11); mode(Mode::Off, "LTE off");
    tapPoint(42,65); mode(Mode::Data, "LTE data");
    CHECK(saved.lteData() == Data::OnDemand);
    tapPoint(42,65); mode(Mode::Voice, "LTE voice");
    tapPoint(42,65); mode(Mode::Both, "LTE v+d");
    snap("quick-lte");
    click("?"); CHECK(w::helpOpen() && hasLabelText(w::helpBody(), "v+d"));
    shell::key(LV_KEY_ESC); tick();
    tapPoint(42,65); mode(Mode::Off, "LTE off");
    click("Close");
    click("Connections"); click("Mobile network"); click("LTE mode");
    click("Voice, SMS and data"); CHECK(saved.lteMode() == Mode::Both);
    snap("tour-mobile");
    click("LTE mode"); click("LTE off");
    CHECK(w::modalOpen());
    snap("tour-modem-off");
    click("Cancel");
    CHECK(saved.lteMode() == Mode::Both);
    click("Mobile data");
    snap("tour-mobile-data");
    click("Always on");
    CHECK(saved.lteData() == Data::Always);
    click("LTE mode"); click("Voice and SMS");
    CHECK(saved.voiceOn() && saved.lteData() == Data::Off);
    tapPoint(120,11); click("LTE voice"); mode(Mode::Both, "LTE v+d");
    CHECK(saved.lteData() == Data::Always);
    click("Close"); click("LTE mode"); click("Data only");
    CHECK(!saved.voiceOn() && saved.lteData() == Data::Always);
    click("Mobile data"); click("On demand");
    CHECK(saved.lteData() == Data::OnDemand);
    s.radio_silence = true;
    shell::settingsChanged(); tick();
    tapPoint(120,11); tapPoint(42,65);
    CHECK(w::modalOpen() && saved.lteMode() == Mode::Data && !saved.modemOn() && saved.lteData() == Data::Off);
    click("Close");
    s.radio_silence = false;
    shell::settingsChanged(); tick();
    CHECK(saved.lteMode() == Mode::Data && saved.lteData() == Data::OnDemand);
    click("Advanced"); click("Modem diagnostics");
    checkDiagnosticRow("Call alerts", TR("Silent"));
    back(); back();
    back(); click("Reticulum"); click("Advanced"); click("Gravity");
    auto value = [](const char* name) {
        auto* field = findField(lv_scr_act(), name);
        CHECK(field);
        return std::string(lv_textarea_get_text(field));
    };
    CHECK(value("LoRa") == "0" && value("TCP via Wi-Fi") == "0" && value("TCP via LTE") == "0");
    auto priority = saved.uplink_priority;
    fillField("LoRa", "1"); fillField("TCP via Wi-Fi", "2"); fillField("TCP via LTE", "-1");
    click("?"); CHECK(w::helpOpen() && hasLabelText(w::helpBody(), "Reticulum"));
    click("Close"); tick();
    CHECK(value("TCP via LTE") == "-1");
    snap("gravity");
    for (auto invalid : {"", "-", "1+2", "2147483648", "-2147483649", "-21474836480"}) {
        fillField("TCP via LTE", invalid); click("Save");
        CHECK(w::modalOpen() && findLabel(lv_layer_top(), "Invalid gravity"));
        CHECK(!s.gravity_lora && !s.gravity_wifi && !s.gravity_lte);
        click("OK");
    }
    fillField("LoRa", "+1"); fillField("TCP via Wi-Fi", "2147483647"); fillField("TCP via LTE", "-2147483648");
    click("Save");
    CHECK(saved.gravity_lora == 1 && saved.gravity_wifi == INT32_MAX && saved.gravity_lte == INT32_MIN);
    CHECK(saved.uplink_priority == priority && saved.lteMode() == Mode::Data);
    click("Gravity"); click("Reset all to 0"); back();
    CHECK(saved.gravity_lte == INT32_MIN);
    click("Gravity"); click("Reset all to 0"); click("Save");
    CHECK(!saved.gravity_lora && !saved.gravity_wifi && !saved.gravity_lte);

    s.banners = true;
    s.lock_preview = model::LockPreview::Full;
    shell::settingsChanged(); tick();
    m.status.modem = model::ModemState::Idle;
    m.status.registration = 1;
    CHECK(backend.inject("sms","") && backend.inject("call","")); tick();
    CHECK(m.unreadTotal() == 1 && m.missedCalls() == 1 && backend.phoneAlerts() == 0);
    CHECK(!locknotice::current(m).count && !hasLabelText(lv_layer_top(),"Bob"));
    shell::dial("+390000001234"); tick();
    CHECK(m.call.state == model::CallState::Idle && findLabel(lv_layer_top(),"Voice and SMS off"));
    shell::dial("112"); tick();
    CHECK(w::modalOpen()); click("Call 112");
    CHECK(m.call.state == model::CallState::Dialing && m.call.number == "112");
    tapPoint(120,11); CHECK(!w::modalOpen() && saved.lteMode() == Mode::Data);
    backend.hangUp(); tick();
    CHECK(saved.lteMode() == Mode::Data && !saved.voiceOn());
    s.emergency_contact = "+390000001234";
    backend.emergencyContactCall(); tick();
    CHECK(m.call.state == model::CallState::Dialing && m.call.number == s.emergency_contact);
    backend.hangUp(); tick();
    CHECK(!s.voiceOn());
    s.setLteMode(Mode::Voice);
    shell::settingsChanged(); tick();
    CHECK(locknotice::current(m).target.type == locknotice::Type::Sms);
    CHECK(m.unreadTotal() == 1 && m.missedCalls() == 1);
    shell::stop();
}

static void checkLockPopups(FakeBackend::Config config) {
    using namespace jacce;
    using P=model::LockPreview;
    config.seed=false;
    config.pin="392581";
    FakeBackend backend(config,{});
    shell::Options options; options.start_locked=true; options.auto_lock=false;
    shell::start(backend,nullptr,{},options);
    auto& m=shell::model();
    int64_t epoch=0;
    CHECK(clock::parseLocal("2026-12-21 09:41",epoch) && backend.setClock(epoch+12));
    m.status.modem=model::ModemState::Idle;
    m.status.registration=1; m.status.cereg=1;
    m.status.radio_tech="LTE"; m.status.rsrp=-92;
    auto preview=[&](P mode) {
        m.settings.lock_preview=mode;
        shell::settingsChanged(); tick();
        CHECK(backend.savedSettings().lock_preview==mode);
    };
    auto absent=[](const char* text) {
        CHECK(!hasLabelText(lv_scr_act(),text) && !hasLabelText(lv_layer_top(),text));
    };
    const char* text=config.language==i18n::Language::Italian ? "Ci vediamo al faro" :
                     config.language==i18n::Language::Spanish ? "Quedamos en el faro" : "Meet at the pier";
    // Inject through the simulator event queue. Only the fictional display
    // names and copy are substituted before the next UI poll.
    auto incoming=[&](model::Kind kind,const char* body) {
        const bool sms=kind==model::Kind::Sms;
        const auto n=m.unreadTotal();
        CHECK(backend.inject(sms?"sms":"lxmf","") && m.unreadTotal()==n+1);
        for (auto& cv:m.conversations) if (cv.kind==kind) {
            cv.title=sms ? "Nora" : "Leo";
            CHECK(!cv.messages.empty() && cv.messages.back().id);
            cv.messages.back().text=body;
            const auto id=cv.id;
            tick();
            return id;
        }
        CHECK(false);
        return uint32_t(0);
    };
    preview(P::Full);
    CHECK(!m.unreadTotal() && !m.missedCalls());
    checkLockFrame("lock-clear",false);
    const auto sms=incoming(model::Kind::Sms,text);
    auto* card=checkLockFrame("lock-message",true);
    CHECK(hasLabelText(card,"Nora") && hasLabelText(card,text));
    preview(P::Hidden);
    checkLockFrame("lock-hidden",false);
    absent("Nora"); absent(text);
    m.settings.banners=false;
    preview(P::Count);
    card=checkLockFrame("lock-count",true);
    CHECK(findLabel(card,"Message"));
    absent("Nora"); absent(text);
    preview(P::Full);
    tapLockCard();
    absent("Nora"); absent(text);
    snap("lock-pin");
    enterLockCode("392580");
    CHECK(!shell::ownerUnlocked() && findLabel(lv_scr_act(),"Code not accepted."));
    CHECK(m.conversation(sms)->unread==1);
    absent("Nora"); absent(text);
    snap("lock-rejected");
    enterLockCode(config.pin.c_str());
    CHECK(shell::ownerUnlocked() && findLabel(lv_scr_act(),"Settings"));
    CHECK(m.conversation(sms)->unread==1);
    click("Settings"); click("Alerts & SOS"); click("Notifications");
    auto* choice=findLabel(lv_scr_act(),"Text");
    CHECK(choice);
    lv_obj_scroll_to_view(lv_obj_get_parent(choice),LV_ANIM_OFF); tick();
    snap("lock-settings");
    click("Text");
    CHECK(w::modalOpen() && findLabel(lv_layer_top(),"Counts"));
    snap("lock-options");
    click("Counts");
    CHECK(backend.savedSettings().lock_preview==P::Count);
    click("Counts"); click("No message icons");
    CHECK(backend.savedSettings().lock_preview==P::Hidden);
    click("No icons"); click("Counts and newest text");
    CHECK(backend.savedSettings().lock_preview==P::Full);
    shell::lock(); tick();

    // A changed inbox must not redirect an authentication already in progress.
    tapLockCard();
    const auto selected=m.conversation(sms)->messages.back().id;
    const char* replies[][3]={
        {"At ten?", "Alle dieci?", "¿A las diez?"},
        {"I'll bring coffee.", "Porto il caffè.", "Llevo el café."},
        {"The sea is calm.", "Il mare è calmo.", "El mar está en calma."},
        {"See you soon!", "A tra poco!", "¡Hasta pronto!"}
    };
    for (const auto& reply:replies)
        CHECK(incoming(model::Kind::Sms,reply[unsigned(config.language)])==sms);
    for (const char* more:{"10:15","10:25","10:30","11:05"}) CHECK(incoming(model::Kind::Sms,more)==sms);
    const auto other=incoming(model::Kind::Lxmf,"12:00");
    absent("Nora"); absent(text); absent("Leo"); absent("12:00");
    CHECK(!shell::ownerUnlocked() && m.conversation(sms)->unread==9);
    const auto address=m.conversation(sms)->address;
    m.conversation(sms)->address="DEMO";
    enterLockCode(config.pin.c_str());
    CHECK(shell::ownerUnlocked() && findField(lv_scr_act(),"SMS"));
    CHECK(m.conversation(sms)->unread && m.conversation(other)->unread==1);
    CHECK(m.conversation(sms)->messages.front().id==selected);
    auto* target=findLabel(lv_scr_act(),text);
    CHECK(target && lv_obj_is_visible(target));
    CHECK(lv_obj_get_style_border_width(lv_obj_get_parent(target),LV_PART_MAIN)==2);
    snap("lock-opened");
    tick(); tick();
    for (int i = 0; i < 50 && m.conversation(sms)->unread; ++i) {
        auto* msg = findLabel(lv_scr_act(), text);
        CHECK(msg);
        auto* list = lv_obj_get_parent(lv_obj_get_parent(lv_obj_get_parent(msg)));
        lv_obj_scroll_to_y(list, lv_obj_get_scroll_y(list) + 24, LV_ANIM_OFF);
        tick(); tick();
    }
    CHECK(!m.conversation(sms)->unread && m.conversation(other)->unread == 1);
    m.conversation(sms)->address=address;
    absent("Leo");
    shell::lock(); tick();
    card=checkLockFrame("lock-lxmf",true);
    CHECK(hasLabelText(card,"Leo") && hasLabelText(card,"12:00"));
    tapLockCard(); enterLockCode(config.pin.c_str());
    CHECK(findField(lv_scr_act(),"Message") && findLabel(lv_scr_act(),"12:00"));
    tick(); tick(); CHECK(!m.unreadTotal());
    shell::lock(); tick();
    checkLockFrame("lock-read",false);

    // LXMF initially publishes just a preview. Authentication may complete
    // before the requested history is available, or it may never arrive.
    for (bool timeout : {false,true}) {
        CHECK(incoming(model::Kind::Lxmf,"14:15")==other);
        auto* cv=m.conversation(other);
        const auto index=cv->messages.size()-1;
        cv->messages[index].lxmf_preview=true;
        preview(P::Full);
        tapLockCard(); enterLockCode(config.pin.c_str());
        CHECK(shell::ownerUnlocked() && findLabel(lv_scr_act(),"Settings"));
        CHECK(cv->unread==1);
        if (timeout) {
            for (int i=0;i<26;++i) tick();
        } else {
            CHECK(incoming(model::Kind::Lxmf,"14:30")==other);
            CHECK(findLabel(lv_scr_act(),"Settings") && cv->unread==2);
        }
        cv->messages[index].text="14:15 - Porto";
        cv->messages[index].lxmf_preview=false;
        tick();
        if (timeout) {
            CHECK(findLabel(lv_scr_act(),"Settings") && cv->unread==1);
            backend.markRead(other);
        } else {
            tick(); tick();
            auto* exact=findLabel(lv_scr_act(),"14:15 - Porto");
            CHECK(!cv->unread && exact && lv_obj_is_visible(exact));
            CHECK(lv_obj_get_style_border_width(lv_obj_get_parent(exact),LV_PART_MAIN)==2);
        }
        shell::lock(); tick();
        checkLockFrame(nullptr,false);
    }

    // Both bundled alternatives must also remain unmasked when there is no
    // notification. Vary preview policy independently of foreground banners.
    for (unsigned id:{1u,2u}) {
        m.settings.builtin_wallpaper=id;
        preview(P::Count);
        checkLockFrame(id==1 ? "lock-dish" : "lock-deck",false);
    }
    m.settings.banners=true;
    incoming(model::Kind::Sms,text);
    incoming(model::Kind::Sms,"15:30");
    card=checkLockFrame("lock-multiple",true);
    CHECK(findLabel(card,"Messages") && findLabel(card,"2"));
    absent("Nora"); absent(text); absent("15:30");
    // Exercise imported 240x320 art using a public, built-in ink drawing as
    // the fixture. The release captures never depend on private user images.
    wallpaper::Pixels art{};
    std::memcpy(art.data(),img_jacce_radio_dish.data,8);
    std::memcpy(art.data()+8+105*wallpaper::pitch,
                img_jacce_radio_dish.data+8,161*wallpaper::pitch);
    backend.setTestWallpaper(art);
    m.settings.custom_wallpaper=true;
    preview(P::Hidden);
    checkLockFrame("lock-custom-clear",false);
    preview(P::Full);
    card=checkLockFrame("lock-custom-message",true);
    CHECK(hasLabelText(card,"15:30") && hasLabelText(card,"Nora"));
    // Timeout must discard the redirect. Authenticating with the ordinary
    // Unlock button afterwards must leave this conversation unread.
    tapLockCard();
    for (int i=0;i<102;++i) tick();
    checkLockFrame(nullptr,true);
    touchButton("Unlock"); enterLockCode(config.pin.c_str());
    CHECK(findLabel(lv_scr_act(),"Settings") && m.conversation(sms)->unread==2);
    shell::lock(); tick();
    tapLockCard(); enterLockCode(config.pin.c_str());
    tick(); tick(); CHECK(findField(lv_scr_act(),"SMS") && !m.unreadTotal());
    shell::lock(); tick();
    checkLockFrame(nullptr,false);
    m.settings.custom_wallpaper=false;
    m.settings.builtin_wallpaper=0;
    preview(P::Full);
    CHECK(backend.inject("memo","")); tick();
    card=checkLockFrame("lock-voice",true);
    CHECK(hasLabelText(card,TR("Voice note")));
    backend.markRead(other); tick();
    checkLockFrame(nullptr,false);

    // A dismissed or muted event is not a reason to cover the wallpaper.
    model::RrcRoom room;
    room.name="ridge"; room.muted=true; room.unread=2;
    m.rrc.rooms.push_back(room);
    preview(P::Count);
    checkLockFrame(nullptr,false);
    m.rrc.rooms.back().muted=false;
    preview(P::Count);
    card=checkLockFrame("lock-room",true);
    CHECK(hasLabelText(card,TR("RRC Chat")));
    absent("ridge");
    m.rrc.rooms.clear();
    CHECK(backend.inject("call","")); tick();
    CHECK(backend.inject("hangup","")); tick();
    CHECK(m.missedCalls()==1);
    card=checkLockFrame("lock-missed",true);
    CHECK(hasLabelText(card,TR("Missed call")));
    absent("+39");
    tapLockCard(); enterLockCode(config.pin.c_str());
    CHECK(findLabel(lv_scr_act(),"Recent calls") && !m.missedCalls());
    shell::lock(); tick();
    checkLockFrame(nullptr,false);
    shell::stop();
}

// Exercise the real launcher, menus, viewport and read path, including
// asynchronous history and the skin/font selected for this run.
static void checkMessagePath(FakeBackend::Config config) {
    using namespace jacce;
    config.seed = false;
    config.pin = "392581";
    FakeBackend backend(config, {});
    shell::Options options;
    options.start_locked = false;
    options.auto_lock = false;
    shell::start(backend, nullptr, {}, options);
    auto& m = shell::model();
    m.settings.banners = false;
    m.settings.lock_preview = model::LockPreview::Count;
    m.rrc.phase = model::RrcPhase::Online;
    m.rrc.hub = "7039005a0c3de945a5e6be383cdc3c60";
    m.rrc.hub_name = "Base camp";
    shell::settingsChanged();
    auto badge = [](const char* title, const char* number) {
        auto* label = findLabel(lv_scr_act(), title);
        CHECK(label);
        auto* cap = findLabel(lv_obj_get_parent(label), number);
        CHECK(cap && lv_obj_is_visible(cap));
        lv_area_t a, b;
        lv_obj_get_coords(cap, &a);
        lv_obj_get_coords(label, &b);
        CHECK(a.x1 >= 0 && a.x2 < 240 && a.y2 < 320);
        CHECK(a.x1 > b.x2 || a.y2 < b.y1);
    };
    auto back = [] { shell::back(); tick(); };
    shell::openApp("lora"); tick(); back(); back();
    const char* messages[][3] = {
        {"Hello!", "See you at the hut?", "At ten."},
        {"Ciao!", "Ci vediamo al rifugio?", "Alle dieci."},
        {"¡Hola!", "¿Nos vemos en el refugio?", "A las diez."}
    };
    const auto& sample = messages[unsigned(config.language)];
    for (const char* body : sample) backend.receiveRoomLine("ridge", body);
    tick();
    badge("Messaging", "3"); snap("ux-home");
    click("Messaging"); badge("LoRa", "3"); snap("ux-messaging");
    click("LoRa"); badge("RRC Chat", "3"); snap("ux-lora");
    CHECK(!findLabel(lv_obj_get_parent(findLabel(lv_scr_act(), "LXMF Direct")), "3"));
    click("RRC Chat"); badge("#ridge", "3"); snap("ux-rooms");
    backend.roomDelay = 700;
    click("#ridge");
    CHECK(findLabel(lv_scr_act(), "Loading messages...") && !findLabel(lv_scr_act(), "No messages here yet."));
    snap("ux-loading");
    back();
    for (int i = 0; i < 5; ++i) tick();
    CHECK(m.rrc.open_room.empty() && m.rrc.unreadTotal() == 3);
    backend.roomDelay = 0;
    backend.failRoomHistory = true;
    click("#ridge"); tick();
    CHECK(findLabel(lv_scr_act(), "History unavailable") && m.rrc.unreadTotal() == 3);
    snap("ux-retry");
    backend.failRoomHistory = false;
    backend.roomDelay = 650;
    click("Try again");
    click("?"); tick(); tick();
    CHECK(w::helpOpen() && m.rrc.unreadTotal() == 3);
    shell::key(LV_KEY_ESC); tick(); tick();
    for (const char* body : sample) CHECK(findLabel(lv_scr_act(), body));
    CHECK(lv_obj_is_visible(findLabel(lv_scr_act(), sample[0])));
    CHECK(!findLabel(lv_scr_act(), "No messages here yet."));
    snap("ux-room");
    CHECK(m.rrc.unreadTotal() < 3);
    auto* last = findLabel(lv_scr_act(), sample[2]);
    auto* list = lv_obj_get_parent(lv_obj_get_parent(lv_obj_get_parent(last)));
    for (int i = 0; i < 10 && m.rrc.unreadTotal(); ++i) {
        lv_obj_scroll_to_y(list, lv_obj_get_scroll_y(list) + 32, LV_ANIM_OFF);
        tick(); tick();
    }
    CHECK(!m.rrc.unreadTotal() && lv_obj_is_visible(last));
    snap("ux-room-end");
    back(); back();
    CHECK(!findLabel(lv_obj_get_parent(findLabel(lv_scr_act(), "RRC Chat")), "3"));
    backend.roomDelay = 0;
    m.rrc.phase = model::RrcPhase::Recovering;
    backend.receiveRoomLine("ridge", "10:00"); tick();
    badge("RRC Chat", "1");
    CHECK(backend.inject("lxmf","")); tick();
    badge("LXMF Direct", "1"); badge("RRC Chat", "1");
    CHECK(locknotice::current(m).count == 2);
    snap("ux-combined");
    click("RRC Chat"); click("#ridge");
    CHECK(findLabel(lv_scr_act(), "10:00"));
    {
        std::tm day{};
        day.tm_year=126; day.tm_mon=11; day.tm_mday=31;
        day.tm_hour=14; day.tm_min=37; day.tm_sec=8; day.tm_isdst=-1;
        auto stamp=std::mktime(&day);
        CHECK(text::roomTime(stamp, stamp+60)=="14:37");
        CHECK(text::roomTime(stamp, stamp+86400)=="14:37 31/12/26");
        CHECK(text::roomTime(0,stamp)=="--");
        auto* body=findLabel(lv_scr_act(),"10:00");
        auto* bubble=lv_obj_get_parent(body);
        auto* meta=lv_obj_get_child(bubble,-1);
        CHECK(std::string(lv_label_get_text(meta))==text::roomTime(m.rrc.lines.back().time,shell::now()));
        auto height=[](lv_obj_t* label){return lv_obj_get_style_text_font(label,0)->line_height;};
        CHECK(height(meta)<height(body) && height(meta)<height(lv_obj_get_child(bubble,0)));
        auto tapNick=[&]{
            auto* nick=lv_obj_get_child(bubble,0);
            CHECK(lv_obj_has_flag(nick,LV_OBJ_FLAG_CLICKABLE));
            lv_event_send(nick,LV_EVENT_CLICKED,nullptr);tick();tick();
        };
        tapNick();CHECK(w::modalOpen() && !findLabel(lv_layer_top(),"+ Add"));
        CHECK(hasLabelText(lv_layer_top(),"abcdef12345600000000000000000001"));click("OK");
        m.mesh.announces.push_back({"Leo","abcdef12345600000000000000000002"});
        tapNick();CHECK(w::modalOpen() && findLabel(lv_layer_top(),"+ Add"));click("Cancel");
        m.mesh.announces.pop_back();
    }
    tick(); tick(); snap("ux-offline");
    CHECK(!m.rrc.unreadTotal());
    for (int i = 0; i < 10; ++i) backend.receiveRoomLine("ridge", "11:" + std::to_string(i + 10));
    tick();
    CHECK(findLabel(lv_scr_act(), "Newer messages"));
    click("Newer messages");
    CHECK(findLabel(lv_scr_act(), "Older messages") && findLabel(lv_scr_act(), "11:19"));
    click("Older messages"); CHECK(findLabel(lv_scr_act(), "11:10"));
    for (int i=0;i<32;++i) backend.receiveRoomLine("ridge","later-"+std::to_string(i));
    tick();
    auto* composer=findType(lv_scr_act(),&lv_textarea_class);
    CHECK(composer);
    auto* arrow=findLabel(lv_obj_get_parent(composer),LV_SYMBOL_DOWN);
    CHECK(arrow && lv_obj_is_visible(arrow)); snap("jump-test");
    lv_event_send(lv_obj_get_parent(arrow),LV_EVENT_CLICKED,nullptr);
    tick();
    CHECK(findLabel(lv_scr_act(),"later-31"));
    CHECK(m.rrc.unreadTotal() >= 32);
    {
        const std::string destination="abcdef12345600000000000000000002";
        m.mesh.announces.push_back({"Leo",destination});
        auto* nick=lv_obj_get_child(lv_obj_get_parent(findLabel(lv_scr_act(),"later-31")),0);
        lv_event_send(nick,LV_EVENT_CLICKED,nullptr);tick();tick();click("+ Add");
        auto* name=findField(lv_scr_act(),"Name");
        auto* addr=findField(lv_scr_act(),"32 hex digits");
        CHECK(name && addr && std::string(lv_textarea_get_text(name))=="Leo");
        CHECK(std::string(lv_textarea_get_text(addr))==destination);
        m.mesh.announces.pop_back();
    }
    shell::openApp("bitchr"); tick();
    click("#ridge"); tick();
    auto command=[](const char* line) {
        auto* field=findType(lv_scr_act(),&lv_textarea_class);
        CHECK(field); lv_group_focus_obj(field);
        lv_textarea_set_text(field,line);
        shell::key(LV_KEY_ENTER); tick();
    };
    snap("BitchR-chat");
    CHECK(hasLabelText(lv_scr_act(),"[-- MORE --]"));
    CHECK(!m.rrc.lines.empty() && m.rrc.history_newer);
    auto firstPageId=m.rrc.lines.front().id;
    for(int page=0;page<12 && m.rrc.lines.front().id==firstPageId;++page) {
        shell::key(shell::kTerminalChord|'+');tick();
    }
    CHECK(m.rrc.history_older && m.rrc.lines.front().id!=firstPageId);
    for(int page=0;page<12 && m.rrc.lines.front().id!=firstPageId;++page) {
        shell::key(shell::kTerminalChord|'-');tick();
    }
    CHECK(m.rrc.lines.front().id==firstPageId);
    for(int n=1;n<=29;++n) {
        if(n==20 || (n>24 && n<28)) continue;
        command(("/logo "+std::to_string(n)).c_str());
        CHECK(findType(lv_scr_act(),&lv_img_class));
    }
    command("/logo 21");
    CHECK(findType(lv_scr_act(),&lv_img_class));
    command("/logo pandur");
    CHECK(findType(lv_scr_act(),&lv_img_class));
    snap("BitchR-pandur");
    backend.roomDelay=500;
    command("/query Leo");
    auto* typing=findType(lv_scr_act(),&lv_textarea_class);
    CHECK(typing);
    lv_textarea_set_text(typing,"draft");
    tick();tick();tick();
    CHECK(!findLabel(lv_scr_act(),"@Leo"));
    CHECK(typing==findType(lv_scr_act(),&lv_textarea_class) && std::string(lv_textarea_get_text(typing))=="draft");
    backend.roomDelay=0;
    command("/query Leo unintended");
    CHECK(w::noticeOpen() && !findLabel(lv_scr_act(),"@Leo"));click("OK");
    command("/query Missing");
    CHECK(w::noticeOpen() && !findLabel(lv_scr_act(),"@Missing"));click("OK");
    command("/query Leo");
    command("/query @leo");
    CHECK(findLabel(lv_scr_act(),"@Leo"));
    command("/query Ada");
    shell::key(16); tick();
    CHECK(findLabel(lv_scr_act(),"@Leo"));
    shell::key(14); tick();
    CHECK(findLabel(lv_scr_act(),"@Ada"));
    command("/close");
    shell::key(shell::kTerminalChord|'1');
    tick();
    command("/query Leo");
    CHECK(findLabel(lv_scr_act(),"@Leo"));
    command("/window 1");
    auto completeHub=[](const char* start,const char* expected) {
        auto* input=findType(lv_scr_act(),&lv_textarea_class);
        CHECK(input);lv_group_focus_obj(input);lv_textarea_set_text(input,start);
        shell::key(LV_KEY_NEXT);tick();
        CHECK(std::string(lv_textarea_get_text(findType(lv_scr_act(),&lv_textarea_class)))==expected);
    };
    completeHub("/join #ri","/join #ridge ");
    completeHub("/query Le","/query Leo ");
    completeHub("@Le","@Leo ");
    {
        auto* field=findType(lv_scr_act(),&lv_textarea_class);
        lv_textarea_set_text(field,"é @Leoggi");
        lv_textarea_set_cursor_pos(field,5);
        shell::key(LV_KEY_NEXT);tick();
        CHECK(std::string(lv_textarea_get_text(field))=="é @Leo oggi");
        CHECK(lv_textarea_get_cursor_pos(field)==7);
    }
    m.rrc.phase=model::RrcPhase::Online;tick();
    command("/names ridge");tick();
    CHECK(findLabel(lv_scr_act(),"/names #ridge") && backend.lastRoomCommand=="/who ridge");back();tick();
    command("/history RiDGe 7");tick();
    CHECK(backend.lastRoomCommand=="/history ridge 7");back();tick();
    command("/topic RiDGe");tick();
    CHECK(backend.lastRoomCommand=="/topic ridge");back();tick();
    completeHub("/names #ri","/names #ridge ");
    m.rrc.phase=model::RrcPhase::Recovering;tick();
    command("/join #ridge"); tick();
    CHECK(m.rrc.open_room=="ridge");
    command("/query Leo");
    command("/close");
    CHECK(!findLabel(lv_scr_act(),"@Leo"));
    jacce::model::RrcLine pm;
    pm.id=101; pm.nick="Leo"; pm.text="first";
    pm.peer="abcdef12345600000000000000000001";
    m.rrc.replies.push_back(pm);
    pm.id++; pm.text="second"; pm.peer.back()='2';
    m.rrc.replies.push_back(pm);
    command("/query ABCDEF12345600000000000000000001");
    CHECK(findLabel(lv_scr_act(),"<Leo> first"));
    command("/me private-only");
    CHECK(std::string(lv_textarea_get_text(findType(lv_scr_act(),&lv_textarea_class)))=="/me private-only");
    CHECK(!findLabel(lv_scr_act(),"<Leo> second"));
    pm.id++;pm.nick="Leon";pm.peer.back()='1';pm.text="third";
    m.rrc.replies.push_back(pm);
    backend.rrcNickname(m.rrc.nickname);tick();tick();
    CHECK(findLabel(lv_scr_act(),"@Leon") && findLabel(lv_scr_act(),"<Leon> third"));
    CHECK(findLabel(lv_scr_act(),"<Leo> first") && !findLabel(lv_scr_act(),"<Leo> second"));
    CHECK(std::string(lv_textarea_get_text(findType(lv_scr_act(),&lv_textarea_class)))=="/me private-only");
    command("/clear");
    command("/win 1");
    command("/query ABCDEF12345600000000000000000001");
    CHECK(!findLabel(lv_scr_act(),"<Leo> first"));
    command("/wc");
    command("/help");
    CHECK(findLabel(lv_scr_act(),"Commands"));
    back();
    shell::lock(); tick();
    backend.receiveRoomLine("ridge", "12:00");
    auto before = m.rrc.unreadTotal();
    tick(); tick();
    CHECK(before && m.rrc.unreadTotal() == before);
    shell::stop();
}

static void checkUsbMode(FakeBackend::Config config) {
    using namespace jacce::model;
    config.pin="835190";
    FakeBackend b(config,{});
    shell::Options options;options.auto_lock=false;options.start_locked=true;
    shell::start(b,nullptr,{},options);tick();
    auto& m=shell::model();
    CHECK(m.settings.usb_default==UsbMode::ChargeOnly && m.settings.usb_timeout==10);
    auto attach=[&](uint32_t n){
        m.status.usb_mode=UsbMode::ChargeOnly;
        m.status.usb_session=n;
        tick();
    };
    auto type=[](const char* text){while(*text)shell::key(*text++);shell::key(LV_KEY_ENTER);tick();};
    auto wait=[](unsigned n){while(n--)tick();};
    auto cancel=[](){shell::key(LV_KEY_ESC);tick();};
    attach(1);
    CHECK(findLabel(lv_layer_top(),"USB connection"));
    CHECK(hasLabelText(lv_layer_top(),"10 s"));
    for(auto button:{"Charge only","Serial","Storage"}){
        auto* label=findLabel(lv_layer_top(),button);CHECK(label);
        lv_area_t a{};lv_obj_get_coords(label,&a);
        CHECK(a.x1>=0 && a.x2<240 && a.y1>=0 && a.y2<320);
    }
    snap("usb-choice");
    wait(48);
    CHECK(!b.chargeChoices && !b.serialChoices && !b.storageChoices);
    wait(2);CHECK(b.chargeChoices==1 && !w::modalOpen() && !shell::ownerUnlocked());
    attach(2);click("Serial");
    CHECK(!b.serialChoices && findLabel(lv_scr_act(),"USB serial"));
    type("000000");CHECK(!b.serialChoices && !shell::ownerUnlocked());
    cancel();CHECK(!b.serialChoices && !shell::ownerUnlocked());
    attach(3);click("Storage");
    CHECK(!b.storageChoices && findLabel(lv_scr_act(),"USB storage"));
    type("835190");CHECK(shell::ownerUnlocked() && b.storageChoices==1);
    CHECK(findLabel(lv_layer_top(),"Eject all drives on the computer. This device will restart automatically."));
    click("OK");
    attach(4);click("Serial");CHECK(b.serialChoices==1 && m.status.usb_mode==UsbMode::SerialPort);
    attach(5);click("Charge only");CHECK(m.status.usb_mode==UsbMode::ChargeOnly);
    settingsRoot();click("Device & controls");click("USB Configuration");
    shell::openApp("calc");tick();
    CHECK(std::string(shell::currentAppId())=="calc");
    shell::openApp("settings");tick();
    CHECK(findLabel(lv_scr_act(),"Choose USB mode"));
    snap("usb-settings");
    click("Start");CHECK(findLabel(lv_layer_top(),"Set the USB mode to Serial, then tap Start."));click("OK");
    CHECK(b.fakeUsb.phase==usbconfig::Phase::Idle);
    click("Choose USB mode");click("Serial");CHECK(b.serialChoices==2);
    click("Start");click("Yes");CHECK(b.fakeUsb.phase==usbconfig::Phase::Listening);click("Cancel");
    click("Choose USB mode");click("Charge only");CHECK(!b.usbConfigStart());
    click("USB timeout");fill("121");click("Save");CHECK(m.settings.usb_timeout==10);
    fill("0");click("Save");CHECK(b.savedSettings().usb_timeout==0);
    click("Default mode");click("Serial");click("Cancel");CHECK(m.settings.usb_default==UsbMode::ChargeOnly);
    click("Default mode");click("Serial");click("Enable");CHECK(b.savedSettings().usb_default==UsbMode::SerialPort);
    attach(6);wait(56);
    CHECK(findLabel(lv_layer_top(),"No timeout") && b.serialChoices==2);
    cancel();CHECK(!w::modalOpen() && m.status.usb_mode==UsbMode::ChargeOnly);
    click("Default mode");click("Storage");click("Cancel");CHECK(m.settings.usb_default==UsbMode::SerialPort);
    click("USB timeout");fill("2");click("Save");click("Cancel");CHECK(m.settings.usb_timeout==0);
    click("Save");click("Enable");CHECK(b.savedSettings().usb_timeout==2);
    attach(7);wait(11);CHECK(b.serialChoices==3 && !w::modalOpen());
    click("Default mode");click("Charge only");CHECK(b.savedSettings().usb_default==UsbMode::ChargeOnly);
    click("File access");click("USB password");
    fillField("New password (6+)","only-usb");fillField("Repeat password","wrong");click("Save");
    CHECK(b.fakeUsbPassword.empty() && m.settings.usb_auth==UsbAuth::None);
    fillField("New password (6+)","only-usb");fillField("Repeat password","only-usb");click("Save");
    CHECK(b.savedSettings().usb_auth==UsbAuth::Password);
    click("Default mode");click("Storage");click("Enable");CHECK(b.savedSettings().usb_default==UsbMode::Storage);
    attach(8);wait(11);
    CHECK(w::usbInput() && lv_textarea_get_password_mode(w::usbInput()) && b.storageChoices==1);
    click(LV_SYMBOL_KEYBOARD "  Keyboard " LV_SYMBOL_UP);
    CHECK(findLabel(lv_layer_top(),LV_SYMBOL_KEYBOARD "  Hide keyboard " LV_SYMBOL_DOWN));
    snap("usb-password");
    type("incorrect");CHECK(w::usbInput() && b.storageChoices==1);
    type("only-usb");CHECK(b.storageChoices==2);click("OK");
    click("File access");click("No password");fill("123456");click("Save");
    CHECK(m.settings.usb_auth==UsbAuth::Password);
    shell::back();tick();click("File access");click("Use passcode");fill("835190");click("Save");
    CHECK(m.settings.usb_auth==UsbAuth::Passcode);
    attach(9);click("Storage");CHECK(w::usbInput());
    type("835190");CHECK(b.storageChoices==3);click("OK");
    attach(10);click("Storage");CHECK(w::usbInput());attach(0);
    CHECK(!w::modalOpen() && b.storageChoices==3);
    attach(11);m.call.preparing=true;tick();CHECK(!w::modalOpen() && b.storageChoices==3);
    m.call.preparing=false;
    shell::lock();tick();click("Sleep");attach(12);
    CHECK(findLabel(lv_layer_top(),"USB connection"));
    wait(11);CHECK(b.storageChoices==3 && !w::modalOpen() && !shell::ownerUnlocked());
    // The device PIN doubles as the configured storage PIN in this session only.
    type("835190");CHECK(shell::ownerUnlocked() && b.storageChoices==4 && !w::usbInput());click("OK");
    m.settings.usb_auth=UsbAuth::Password;
    b.fakeUsbPassword="only-usb";
    shell::lock();tick();attach(13);click("Storage");type("835190");
    CHECK(shell::ownerUnlocked() && w::usbInput() && b.storageChoices==4);
    click("Cancel");CHECK(b.storageChoices==4 && m.status.usb_mode==UsbMode::ChargeOnly);
    attach(14);click("Storage");CHECK(w::usbInput());
    shell::lock();tick();CHECK(!w::usbInput() && !shell::ownerUnlocked());
    click("Unlock");type("835190");wait(11);CHECK(b.storageChoices==4);
    m.settings.usb_default=UsbMode::SerialPort;
    shell::lock();tick();attach(15);wait(11);
    CHECK(findLabel(lv_scr_act(),"USB serial") && b.serialChoices==3);
    attach(0);click("Unlock");type("835190");CHECK(b.serialChoices==3);
    shell::lock();tick();attach(16);wait(11);type("835190");
    CHECK(shell::ownerUnlocked() && b.serialChoices==4 && m.status.usb_mode==UsbMode::SerialPort);
    shell::lock();tick();CHECK(m.status.usb_mode==UsbMode::ChargeOnly);
    attach(17);click("Serial");type("835190");CHECK(b.serialChoices==5);
    attach(18);shell::lock();tick();wait(11);
    CHECK(!w::modalOpen() && !shell::ownerUnlocked() && b.serialChoices==5);
    click("Unlock");type("835190");wait(11);
    CHECK(shell::ownerUnlocked() && b.serialChoices==5 && m.status.usb_mode==UsbMode::ChargeOnly);
    // A restart after host eject must not re-enter storage with the cable left in.
    m.settings.usb_default=UsbMode::Storage;
    m.settings.usb_auth=UsbAuth::None;
    shell::lock();tick();
    m.status.usb_after_eject=true;
    attach(19);wait(11);
    CHECK(!w::modalOpen() && !shell::ownerUnlocked() && findLabel(lv_scr_act(),"Unlock"));
    click("Unlock");type("835190");wait(11);
    CHECK(!w::modalOpen() && m.status.usb_mode==UsbMode::ChargeOnly && b.storageChoices==4);
    settingsRoot();click("Device & controls");click("USB Configuration");
    click("Choose USB mode");click("Serial");CHECK(b.serialChoices==6);
    m.status.usb_after_eject=false;attach(0);attach(20);
    CHECK(findLabel(lv_layer_top(),"USB connection"));click("Charge only");
    CHECK(b.storageChoices==4 && m.status.usb_mode==UsbMode::ChargeOnly);
    shell::stop();
    std::puts("USB choice, timeout, lock, authentication, settings and interruption checks passed");
}

static void checkRrcCommands(FakeBackend::Config config) {
    using namespace jacce;
    config.seed = false;
    config.pin = "392581";
    FakeBackend backend(config, {});
    shell::Options options;
    options.start_locked = options.auto_lock = false;
    shell::start(backend, nullptr, {}, options);
    auto& m = shell::model();
    m.settings.banners = false;
    auto& r = m.rrc;
    r.hub = "7039005a0c3de945a5e6be383cdc3c60";
    r.hub_name = "Base camp";
    r.phase = model::RrcPhase::Online;
    backend.receiveRoomLine("ridge", "09:15");
    shell::openApp("rrc"); tick();
    click("#ridge"); tick();
    const auto count = r.lines.size();
    CHECK(count == 1);
    auto back = [] { shell::back(); tick(); };
    auto submit = [](const char* command) {
        fill(command);
        auto* field = findField(lv_scr_act(), "Message");
        CHECK(field);
        lv_group_focus_obj(field);
        CHECK(shell::key(LV_KEY_ENTER)); tick();
    };
    submit("  /WHO ");
    CHECK(backend.lastRoomCommand == "/who ridge");
    CHECK(r.command_pending && findLabel(lv_scr_act(), "Waiting for a reply..."));
    tick(); tick(); tick();
    CHECK(!r.command_pending && r.replies.size() == 2 && r.lines.size() == count);
    CHECK(findLabel(lv_scr_act(), "Hub replies") && findLabel(lv_scr_act(), "/who #ridge"));
    CHECK(findLabel(lv_scr_act(), r.replies[0].text) && findLabel(lv_scr_act(), "17"));
    snap("commands-who");
    for (int i = 0; i < 6; ++i) { shell::scrollPage(1); tick(); }
    CHECK(lv_obj_is_visible(findLabel(lv_scr_act(), "17")));
    click("?"); CHECK(w::helpOpen()); shell::key(LV_KEY_ESC); tick();
    back(); CHECK(findLabel(lv_scr_act(), "#ridge"));
    backend.denyRoomCommand = true;
    submit("/who #side"); tick(); tick(); tick();
    CHECK(backend.lastRoomCommand == "/who side" && r.lines.size() == count);
    const auto denied = r.replies.back().text;
    CHECK(denied.find("Permission denied") == 0 && findLabel(lv_scr_act(), denied));
    CHECK(lv_obj_get_height(findLabel(lv_scr_act(), denied)) > 2 * lv_font_get_line_height(theme::kFontBody));
    snap("commands-denied");
    back();
    backend.denyRoomCommand = false;
    submit("/msg");
    CHECK(w::noticeOpen() && findLabel(lv_layer_top(), "Invalid command. Try /help."));
    CHECK(r.lines.size() == count);
    click("OK");
    submit("/msg unknown private");
    tick(); tick(); tick();
    CHECK(findLabel(lv_scr_act(), "Unknown or ambiguous nickname. Use the full 32-digit identity."));
    CHECK(!findLabel(lv_scr_act(), "private") && r.lines.size() == count);
    snap("commands-error");
    back();
    submit("/help");
    CHECK(findLabel(lv_scr_act(), "Commands") && findLabel(lv_scr_act(), "/who"));
    snap("commands-menu");
    click("/list"); tick(); tick(); tick();
    CHECK(backend.lastRoomCommand == "/list" && findLabel(lv_scr_act(), "#hut #weather #radio"));
    back();
    fill("draft");
    click("More"); click("Commands"); click("/ping"); tick(); tick(); tick();
    CHECK(findLabel(lv_scr_act(), "PONG"));
    back();
    CHECK(std::string(lv_textarea_get_text(findField(lv_scr_act(), "Message"))) == "draft");
    submit("/clear"); CHECK(w::modalOpen()); click("Cancel");
    CHECK(r.lines.size() == count);
    submit("/disconnect"); CHECK(w::modalOpen()); click("Cancel");
    CHECK(r.online());
    submit("/nick abcdefghijklmnopqrstuvwxyz0123456789");
    CHECK(r.nickname=="abcdefghijklmnopqrstuvwxyz012345");
    r.nickname_limit=6;
    submit("/nick abcde\xc3\xa9xyz");CHECK(r.nickname=="abcde");
    submit("/nick ab   cd");CHECK(r.nickname=="ab cd");
    r.nickname_limit=32;
    submit("/nick Mira"); CHECK(r.nickname == "Mira");
    submit("/me hello"); CHECK(r.lines.size() == count + 1 && r.lines.back().text == "hello");
    const std::string full = "An explanation that spans several lines. " + std::string(320, 'A') + " END";
    {
        // The details callback must own both values after the caller returns.
        std::string title = "Status", message = full;
        shell::toast(title, message);
        std::fill(title.begin(), title.end(), '?');
        std::fill(message.begin(), message.end(), '?');
    }
    tick();
    CHECK(findLabel(lv_layer_top(), "Tap for details"));
    click("Tap for details");
    auto* body = findLabel(lv_layer_top(), "Status\n\n" + full);
    CHECK(w::noticeOpen() && body);
    auto* viewport = lv_obj_get_parent(body);
    CHECK(lv_obj_get_scroll_bottom(viewport) > 0);
    for (unsigned i = 0; i < 20; ++i) { shell::key(LV_KEY_DOWN); tick(); }
    CHECK(lv_obj_get_scroll_bottom(viewport) <= 1);
    click("OK");
    shell::openApp("bitchr"); tick();
    click("#ridge"); tick();
    for(int i=0;i<8;i++) tick();
    submit("/history 4"); tick(); tick(); tick();
    CHECK(backend.lastRoomCommand=="/history ridge 4");
    back();
    submit("/help hub"); CHECK(w::noticeOpen()); click("OK");
    model::RrcHub radio; radio.address=r.hub; radio.route="LoRa"; radio.hops=2;
    r.hubs.insert(r.hubs.begin(),radio);
    r.air_ms=36000;
    auto previous=r.lines.size();
    submit("queued");
    submit("/me testing");
    submit("/msg 00112233445566778899aabbccddeeff private");
    submit("/msg Leo byname");
    submit("/msg Missing unknown");
    CHECK(w::noticeOpen());click("OK");
    submit("/coda");
    CHECK(w::noticeOpen() && hasLabelText(lv_layer_top(),"#ridge queued") &&
          hasLabelText(lv_layer_top(),"#ridge /me testing") && hasLabelText(lv_layer_top(),"private") &&
          hasLabelText(lv_layer_top(),"abcdef12345600000000000000000001 byname") &&
          !hasLabelText(lv_layer_top(),"unknown"));
    click("OK");
    CHECK(r.lines.size()==previous);
    submit("/queue"); CHECK(w::noticeOpen() && hasLabelText(lv_layer_top(),"queued")); click("OK");
    submit("/queue clear");
    CHECK(r.lines.size()==previous);
    r.air_ms=0;
    submit(std::string(165,'a').c_str());
    for(int i=0;i<25;i++) tick();
    CHECK(r.lines.size()==previous+2);
    CHECK(r.lines.back().text.size()<165);
    submit("/join #other"); tick(); tick(); tick();
    CHECK(r.open_room=="other");
    auto savedHub=r.hub;
    submit("/quit");tick();
    CHECK(r.hub==savedHub && !r.hub.empty() && std::string(shell::currentAppId())!="bitchr");
    for(auto quit:{"/bye","/exit"}) {
        shell::openApp("bitchr");tick();
        auto* hubInput=findField(lv_scr_act(),"/help");CHECK(hubInput);
        lv_group_focus_obj(hubInput);lv_textarea_set_text(hubInput,quit);
        CHECK(shell::key(LV_KEY_ENTER));tick();tick();
        CHECK(r.hub==savedHub && std::string(shell::currentAppId())!="bitchr");
    }
    shell::stop();
}

#include "direct_path.inc"
#include "nearby_path.inc"

int main() {
    using namespace jacce;
    CHECK(jacce_ink_assets_init());
    CHECK(jacce_images_init());
    lv_init();
    static lv_disp_draw_buf_t draw; lv_disp_draw_buf_init(&draw,buffer,nullptr,240*320);
    static lv_disp_drv_t drv; lv_disp_drv_init(&drv);
    drv.hor_res=240; drv.ver_res=320; drv.draw_buf=&draw; drv.flush_cb=flush;
    auto* disp=lv_disp_drv_register(&drv);
    static lv_indev_drv_t ptr; lv_indev_drv_init(&ptr); ptr.type=LV_INDEV_TYPE_POINTER;
    ptr.read_cb=pointerRead; lv_indev_drv_register(&ptr);
    theme::init(disp); w::init();
    for(uint8_t pack=0;pack<theme::kFontPackCount;++pack)
      for(uint8_t size=0;size<theme::kFontSizeCount;++size)
       for(auto role:{theme::FontRole::Small,theme::FontRole::Body,theme::FontRole::Emphasis,theme::FontRole::Title})
        for(uint32_t cp:{0xE0,0xE8,0xE9,0xEC,0xF2,0xF9,0xE1,0xED,0xF3,0xFA,0xF1,0xFC,0xBF,0xA1,0xC1,0xC9,0xCD,0xD3,0xDA,0xD1,0xDC}){
            lv_font_glyph_dsc_t glyph{};
            CHECK(lv_font_get_glyph_dsc(theme::fontFor(pack,role,size),&glyph,cp,0));
            CHECK(!glyph.is_placeholder);
        }
    FakeBackend::Config config; config.cellular=true; config.emergency_call=true;
    if (const char* pack=std::getenv("JACCE_FONT_PACK_TEST")) config.font_pack=uint8_t(std::atoi(pack));
    if (const char* size=std::getenv("JACCE_FONT_SIZE_TEST")) config.font_size=uint8_t(std::atoi(size));
    if (const char* lang=std::getenv("JACCE_LANGUAGE_TEST")) config.language=i18n::valid(uint8_t(std::atoi(lang)));
    if (!std::getenv("JACCE_LOCK_ONLY") && !std::getenv("JACCE_HELP_ONLY")) {
        checkUsbMode(config);
        if (std::getenv("JACCE_USB_MODE_ONLY")) return 0;
        checkRrcCommands(config);
        if (std::getenv("JACCE_COMMANDS_ONLY")) return 0;
        checkMessagePath(config);
        checkDirectPath(config);
        checkNearbyPath(config);
        if (std::getenv("JACCE_MESSAGES_ONLY")) return 0;
    }
    if (std::getenv("JACCE_LOCK_ONLY")) {
        captureReleaseTour(config);
        checkLockPopups(config);
        std::puts("Lock screen UI checks passed");
        return 0;
    }
    FakeBackend backend(config, {});
    shell::Options options; options.start_locked=true; options.auto_lock=false;
    shell::start(backend,nullptr,{},options); tick();
    CHECK(jacce::security::validPasscode("long-example-123"));
    CHECK(jacce::security::validPasscode("528491"));
    CHECK(!jacce::security::validPasscode("12345"));
    CHECK(!jacce::security::validPasscode("111111"));
    CHECK(!jacce::security::validPasscode(" leading space"));
    CHECK(jacce::security::delayMs(1)==1000);
    CHECK(jacce::security::delayMs(UINT32_MAX)==300000);
    CHECK(jacce::security::waiting(5, UINT32_MAX-10, 1));
    shell::key(LV_KEY_ENTER); tick();
    snap("08-enroll");
    click("Emergency 112"); snap("09-emergency-confirm");
    for(const char* item:{"Cancel","Call 112"}){
        auto* label=findLabel(lv_layer_top(),item);CHECK(label);
        auto* btn=lv_obj_get_parent(label);lv_area_t a{};lv_obj_get_coords(btn,&a);
        CHECK(a.x1>=0 && a.x2<240 && a.y1>=0 && a.y2<320);
    }
    click("Cancel");
    CHECK(shell::model().call.state==model::CallState::Idle);
    fill("1234"); shell::key(LV_KEY_ENTER); tick();
    CHECK(backend.passcodeState()==PasscodeState::Missing);
    fill("528491"); shell::key(LV_KEY_ENTER); tick();
    fill("628491"); shell::key(LV_KEY_ENTER); tick();
    CHECK(backend.passcodeState()==PasscodeState::Missing);
    fill("528491"); shell::key(LV_KEY_ENTER); tick();
    fill("528491"); shell::key(LV_KEY_ENTER); tick();
    CHECK(backend.passcodeState()==PasscodeState::Enrolled);
    shell::model().settings.frontlight=2;
    shell::model().settings.kbd_backlight=true;
    CHECK(backend.effectiveFrontlight()==2 && backend.effectiveKeyboardLight());
    singleSide(); tick();
    CHECK(!backend.lightingAwake() && backend.effectiveFrontlight()==0 && !backend.effectiveKeyboardLight());
    CHECK(shell::model().settings.frontlight==2 && shell::model().settings.kbd_backlight);
    snap("00-home");
    while (timestamp<5100) tick(); // Let the fake modem finish its startup timer.
    checkWifiSignal();
    checkRadioFrames(backend,true);
    singleSide(); tick();
    CHECK(backend.lightingAwake() && backend.effectiveFrontlight()==2 && backend.effectiveKeyboardLight());
    toggleKeyboard(true); snap("14-pin-full-keyboard");
    tapKeyboard("123");
    for (const char* k : {"5","2","8","4","9","2"}) tapKeyboard(k);
    CHECK(std::string(lv_textarea_get_text(findType(lv_scr_act(),&lv_textarea_class)))=="528492");
    singleSide(); tick();
    CHECK(!findType(lv_scr_act(),&lv_textarea_class));
    CHECK(!backend.lightingAwake());
    singleSide();tick();
    CHECK(std::string(lv_textarea_get_text(findType(lv_scr_act(),&lv_textarea_class))).empty());
    snap("10-unlock");
    shell::key(LV_KEY_ESC); tick();
    CHECK(!backend.lightingAwake());
    singleSide(); tick(); CHECK(backend.lightingAwake());
    for (int i=0;i<101;++i) tick();
    CHECK(!backend.lightingAwake());
    singleSide(); tick(); CHECK(backend.lightingAwake());
    click("Emergency 112");
    auto* confirmLabel=findLabel(lv_layer_top(),"Call 112");CHECK(confirmLabel);
    lv_area_t confirmArea{};lv_obj_get_coords(lv_obj_get_parent(confirmLabel),&confirmArea);
    tapPoint((confirmArea.x1+confirmArea.x2)/2,(confirmArea.y1+confirmArea.y2)/2);
    CHECK(shell::model().call.state==model::CallState::Dialing);
    CHECK(shell::model().call.number=="112");
    snap("11-emergency-dial");
    backend.hangUp(); tick();
    shell::key(LV_KEY_ENTER); tick();
    fill("528491"); shell::key(LV_KEY_ENTER); tick();
    CHECK(!findType(lv_scr_act(),&lv_textarea_class));

    {auto& st=shell::model().status;auto old=st;lv_obj_t* bar=nullptr;
     for(unsigned i=0;i<lv_obj_get_child_cnt(lv_layer_top());++i){auto* o=lv_obj_get_child(lv_layer_top(),i);if(lv_obj_get_width(o)==240&&lv_obj_get_height(o)==w::kBarH&&lv_obj_get_child_cnt(o)==3){bar=o;break;}}
     CHECK(bar);for(int battery:{-1,0,9,10,99,100})for(bool charging:{false,true}){
      st.battery_pct=battery;st.charging=charging;shell::settingsChanged();lv_obj_update_layout(bar);
      lv_area_t a{},b{},c{};lv_obj_get_coords(lv_obj_get_child(bar,0),&a);lv_obj_get_coords(lv_obj_get_child(bar,1),&b);lv_obj_get_coords(lv_obj_get_child(bar,2),&c);
      CHECK(a.x2+1<b.x1&&b.x2+1<c.x1&&c.x2<240);
     }st=old;shell::settingsChanged();tick();}
    if (std::getenv("JACCE_HELP_ONLY")) {
        auto checkHelp = [] {
            click("?");
            CHECK(w::helpOpen() && w::helpBody());
            CHECK(lv_obj_get_child_cnt(w::helpBody()) >= 2);
            shell::key(LV_KEY_DOWN); tick();
            shell::key(LV_KEY_ESC); tick();
            CHECK(!w::modalOpen());
        };
        checkHelp();
        for (const char* id : {"phone","contacts","sms","lxmf","lora","rrc","mesh","btchat",
                "espnow","steps","games","calc","calendar","tasks","notes","alarm","library",
                "files","navigation","player","stream","rss","ping","traceroute","ssh","settings"}) {
            shell::openApp(id); tick();
            std::fprintf(stderr,"Help check: %s\n",id);
            CHECK(std::string(shell::currentAppId()) == id);
            checkHelp();
        }
        shell::stop();
        std::puts("Launcher and app help checks passed");
        return 0;
    }
    snap("44-launcher");
    checkRadioFrames(backend,false);

    for(const char* app:{"Phone","Contacts","Messaging","Utilities","Media","Games","Tools","Settings"}) {
        auto* label=findLabel(lv_scr_act(),app);CHECK(label);
        auto* btn=lv_obj_get_parent(label);CHECK(lv_obj_check_type(btn,&lv_btn_class));
        lv_area_t b{};lv_obj_get_coords(btn,&b);
        CHECK(b.x1>=0 && b.x2<240 && b.y1>=0 && b.y2<320);
        CHECK(lv_color_to1(pixels[(b.y1+30)*240+b.x1+100])==1);
    }
    auto* label=findLabel(lv_scr_act(),"Messaging");CHECK(label);
    lv_area_t press{};lv_obj_get_coords(lv_obj_get_parent(label),&press);
    touchPt={lv_coord_t(press.x1+100),lv_coord_t(press.y1+30)};
    touchDown=true;tick();
    CHECK(lv_color_to1(pixels[(press.y1+30)*240+press.x1+100])==0);
    snap("31-launcher-pressed");
    touchDown=false;tick();
    CHECK(findLabel(lv_scr_act(),"SMS"));CHECK(findLabel(lv_scr_act(),"LoRa"));CHECK(findLabel(lv_scr_act(),"BT Chat"));CHECK(findLabel(lv_scr_act(),"ESP-NOW"));snap("70-messaging");
    const bool priorWifi=shell::model().settings.wifi_on;click("ESP-NOW");if(findLabel(lv_scr_act(),"Enable Wi-Fi"))click("Enable Wi-Fi");fill("0123456789abcdef0123456789abcdef");click("Join");CHECK(findLabel(lv_scr_act(),"Encrypted room"));fill("hello ESP");click("Send");CHECK(findLabel(lv_scr_act(),"hello ESP"));snap("77-espnow");shell::back();tick();CHECK(backend.fakeEsp.active);click("ESP-NOW");click("Encrypted room");CHECK(!backend.fakeEsp.active);shell::back();tick();shell::model().settings.wifi_on=priorWifi;shell::settingsChanged();tick();

    settingsRoot();click("Device & controls");click("USB Configuration");
    shell::model().status.usb_session=1;tick();click("Serial");click("Start");click("Yes");
    backend.feedUsb("JACCE-CONFIG/1\ndevice_name=USB-test\n.\n");tick();CHECK(findLabel(lv_scr_act(),"Review received configuration"));CHECK(shell::model().settings.display_name=="jacceOS");snap("78-usb-review");click("Cancel");CHECK(shell::model().settings.display_name=="jacceOS");
    click("Start");click("Yes");backend.feedUsb("JACCE-CONFIG/1\ndevice_name=jacceOS\n.\n");tick();click("Apply");CHECK(findLabel(lv_scr_act(),"Configuration apply requested."));
    shell::back();tick();shell::back();tick();shell::back();tick();click("Utilities");CHECK(findLabel(lv_scr_act(),"Steps"));CHECK(findLabel(lv_scr_act(),"Files"));CHECK(!findLabel(lv_scr_act(),"RSS"));CHECK(!findLabel(lv_scr_act(),"Library"));CHECK(findLabel(lv_scr_act(),"Alarm"));CHECK(findLabel(lv_scr_act(),"Calculator"));CHECK(findLabel(lv_scr_act(),"Calendar"));CHECK(findLabel(lv_scr_act(),"Tasks"));snap("71-office");
    click("Calculator");fill("sin(30)+2^3");click("=");CHECK(findLabel(lv_scr_act(),"8.5"));snap("72-calculator");
    shell::back();tick();click("Tasks");click("New");fill("Test task");click("Save");CHECK(findLabel(lv_scr_act(),"Test task"));shell::back();tick();click("Tasks");CHECK(findLabel(lv_scr_act(),"Test task"));snap("73-tasks");
    shell::back();tick();click("Calendar");snap("74-calendar");click("1");fill("Linked event");auto* flag=findType(lv_scr_act(),&lv_checkbox_class);CHECK(flag);lv_obj_add_state(flag,LV_STATE_CHECKED);lv_event_send(flag,LV_EVENT_VALUE_CHANGED,nullptr);tick();click("Save");
    auto events=jacce::utility::lines(backend.utilityLoad("calendar"));CHECK(events.size()==1&&jacce::utility::calendarEvent(events.front()).task==1);shell::back();tick();click("Tasks");CHECK(findLabel(lv_scr_act(),"Linked event"));snap("linked-task");auto* linkedLabel=findLabel(lv_scr_act(),"Linked event");CHECK(linkedLabel);
    auto* linkedParent=lv_obj_get_parent(linkedLabel);lv_obj_t* linkedCheck=nullptr;
    for(uint32_t i=0;i<lv_obj_get_child_cnt(linkedParent);++i){auto* child=lv_obj_get_child(linkedParent,i);if(lv_obj_check_type(child,&lv_checkbox_class)&&std::string(lv_checkbox_get_text(child)).find("-01")!=std::string::npos)linkedCheck=child;}
    CHECK(linkedCheck);lv_obj_add_state(linkedCheck,LV_STATE_CHECKED);lv_event_send(linkedCheck,LV_EVENT_VALUE_CHANGED,nullptr);tick();CHECK(jacce::utility::calendarEvent(jacce::utility::lines(backend.utilityLoad("calendar")).front()).task==2);
    shell::back();tick();click("Calendar");click("1");auto* storedFlag=findType(lv_scr_act(),&lv_checkbox_class);CHECK(storedFlag&&lv_obj_has_state(storedFlag,LV_STATE_CHECKED));lv_obj_clear_state(storedFlag,LV_STATE_CHECKED);lv_event_send(storedFlag,LV_EVENT_VALUE_CHANGED,nullptr);tick();click("Save");shell::back();tick();click("Tasks");CHECK(!findLabel(lv_scr_act(),"Linked event"));CHECK(jacce::utility::calendarEvent(jacce::utility::lines(backend.utilityLoad("calendar")).front()).title=="Linked event");shell::back();tick();shell::back();tick();
    click("Media");CHECK(findLabel(lv_scr_act(),"RSS"));CHECK(findLabel(lv_scr_act(),"Player"));CHECK(findLabel(lv_scr_act(),"Stream"));CHECK(findLabel(lv_scr_act(),"Library"));CHECK(!findLabel(lv_scr_act(),"Notes"));snap("75-media");shell::back();tick();
    click("Tools");CHECK(!findLabel(lv_scr_act(),"Files"));CHECK(!findLabel(lv_scr_act(),"Steps"));CHECK(!findLabel(lv_scr_act(),"Navigation"));CHECK(findLabel(lv_scr_act(),"SSH"));CHECK(!findLabel(lv_scr_act(),"RSS"));snap("76-tools");
    for(auto app:{"BitchR","BitchX"}) {
        click(app);
        CHECK(hasLabelText(lv_scr_act(),app)); snap(app);
        if(std::string(app)=="BitchR") {
            click("?");
            CHECK(w::helpOpen() && hasLabelText(w::helpBody(),app));
            w::closeHelp();
        } else {
            CHECK(!findLabel(lv_scr_act(),"Connect"));
            fill("/help"); shell::key(LV_KEY_ENTER); tick();
            CHECK(hasLabelText(lv_scr_act(),config.language == i18n::Language::Italian ? "vero BitchX" : config.language == i18n::Language::Spanish ? "BitchX original" : "original BitchX") && !w::noticeOpen());
            fill("/clear"); shell::key(LV_KEY_ENTER); tick();
            fill("/server irc.ircnet.com 6667 fox #ex"); tick(); snap("BitchX-input"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.ircSimulated && backend.classicIrc);
            snap("BitchX-ircnet");
            jacce::irc::Session session;
            auto server=[&](const char* body){
                CHECK(session.receive(jacce::irc::Message(body),
                    [&](const std::string& line){ return backend.ircSend(0,line); },
                    [&](jacce::irc::Event event){backend.ircEvents.push_back(event);}));
                tick();
            };
            server("PING :sample");
            CHECK(backend.lastIrcLine=="PONG :sample");
            server(":irc.example 001 fox :Welcome");
            CHECK(session.ready);
            server(":fox!user@host JOIN :#ex");
            server(":irc.example 353 fox = #ex :fox @Ada Bob");
            server(":Ada!user@host PRIVMSG #ex :ciao");
            CHECK(hasLabelText(lv_scr_act(),"[2] #ex") && hasLabelText(lv_scr_act(),"<Ada> ciao"));
            snap("BitchX-simulated-join");
            server(":extra!a@b JOIN #ex");
            server(":extra!a@b NICK :changed");
            CHECK(hasLabelText(lv_scr_act(),"extra nick"));
            server(":changed!a@b QUIT :offline");
            CHECK(hasLabelText(lv_scr_act(),"changed quit"));
            server(":stranger!a@b QUIT :offline");
            CHECK(!hasLabelText(lv_scr_act(),"stranger quit"));
            auto beforeLocal=backend.lastIrcLine;
            auto localCommand=[&](const char* command){fill(command);shell::key(LV_KEY_ENTER);tick();};
            localCommand("/on msg \"Ada *\" {echo fired $1-}");
            localCommand("/shook msg Ada local");
            CHECK(hasLabelText(lv_scr_act(),"fired local"));
            localCommand("/pretend :Ada!u@example PRIVMSG fox :testhook");
            CHECK(hasLabelText(lv_scr_act(),"fired testhook"));
            localCommand("/pretend PING :local");
            CHECK(hasLabelText(lv_scr_act(),"PONG :local") && backend.lastIrcLine==beforeLocal);
            localCommand("/on -msg \"Ada *\"");
            localCommand("/alias twice {@ function_return = $0 * 2}");
            localCommand("/echo total=$twice(21)");
            CHECK(hasLabelText(lv_scr_act(),"total=42"));
            localCommand("/alias inner {bless; echo $x $0}");
            localCommand("/alias outer {local x nested; inner ok}");
            localCommand("/outer");
            CHECK(hasLabelText(lv_scr_act(),"nested ok"));
            localCommand("/echo net=$servername()/$serverport()/$isconnected()");
            CHECK(hasLabelText(lv_scr_act(),"net=irc.ircnet.com/6667/1"));
            localCommand("/echo win=$winchan()/$winvisible()");
            CHECK(hasLabelText(lv_scr_act(),"win=#ex/1"));
            localCommand("/echo first=$setitem(test 0 alpha)");
            CHECK(hasLabelText(lv_scr_act(),"first=1"));
            localCommand("/echo result=$getitem(TEST 0)");
            CHECK(hasLabelText(lv_scr_act(),"result=alpha"));
            localCommand("/cdcc secure #1");
            CHECK(lv_textarea_get_password_mode(findType(lv_scr_act(),&lv_textarea_class)));
            localCommand("CaseTest27");
            CHECK(backend.lastIrcLine=="/bx pack 1 CaseTest27");
            CHECK(!lv_textarea_get_password_mode(findType(lv_scr_act(),&lv_textarea_class)));
            CHECK(!hasLabelText(lv_scr_act(),"CaseTest27"));
            localCommand("/cdcc request Carol #2 resend");
            CHECK(lv_textarea_get_password_mode(findType(lv_scr_act(),&lv_textarea_class)));
            localCommand("CaseTest27");
            CHECK(backend.lastIrcLine=="PRIVMSG Carol :\001CDCC RESEND #2 CaseTest27\001");
            CHECK(!hasLabelText(lv_scr_act(),"CaseTest27"));
            localCommand("/cdcc request #ex #2");
            CHECK(!lv_textarea_get_password_mode(findType(lv_scr_act(),&lv_textarea_class)));
            localCommand("/msg * room");
            CHECK(backend.lastIrcLine=="PRIVMSG #ex :room");
            localCommand("/clear");
            shell::key(shell::kTerminalChord|'-');tick();
            shell::key(shell::kTerminalChord|'+');tick();
            fill("/input \"Name\" {echo Hello $0}");shell::key(LV_KEY_ENTER);tick();
            fill("Ada");shell::key(LV_KEY_ENTER);tick();
            CHECK(hasLabelText(lv_scr_act(),"Hello Ada"));
            fill("/bind Q ENTER_DIGRAPH");shell::key(LV_KEY_ENTER);tick();
            fill("caf");
            shell::key(shell::kTerminalChord|'#');shell::key('e');shell::key(39);tick();
            CHECK(std::string(lv_textarea_get_text(findType(lv_scr_act(),&lv_textarea_class)))=="caf\xc3\xa9");
            fill("/bind Q /query Ada");shell::key(LV_KEY_ENTER);tick();
            shell::key(shell::kTerminalChord|'#');tick();
            CHECK(std::string(lv_textarea_get_text(findType(lv_scr_act(),&lv_textarea_class)))=="/query Ada");
            fill("/ignore Bob public"); shell::key(LV_KEY_ENTER); tick();
            server(":Bob!x@y PRIVMSG #ex :hidden_message");
            CHECK(!hasLabelText(lv_scr_act(),"hidden_message"));
            fill("/unignore Bob"); shell::key(LV_KEY_ENTER); tick();
            server(":Bob!x@y PRIVMSG #ex :visible_message");
            CHECK(hasLabelText(lv_scr_act(),"visible_message"));
            fill("/scano"); shell::key(LV_KEY_ENTER); tick();
            CHECK(hasLabelText(lv_scr_act(),"[1] @1"));
            server(":srv MODE #ex +o Bob");
            fill("/scano"); shell::key(LV_KEY_ENTER); tick();
            CHECK(hasLabelText(lv_scr_act(),"@Ada @Bob"));
            fill("test"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.lastIrcLine=="PRIVMSG #ex :test");
            fill("/close"); shell::key(LV_KEY_ENTER); tick();
            fill("/join #example"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.lastIrcLine=="join #example");
            fill("hello"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.lastIrcLine=="PRIVMSG #example :hello");
            fill("/query Ada"); shell::key(LV_KEY_ENTER); tick();
            fill("secret"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.lastIrcLine=="PRIVMSG Ada :secret");
            localCommand("/wi");
            CHECK(backend.lastIrcLine=="WHOIS Ada");
            localCommand("/set num_of_whowas 6");
            localCommand("/ww Bob");
            CHECK(backend.lastIrcLine=="WHOWAS Bob 6");
            localCommand("/window name privata");
            localCommand("/echo testwin=$winnam()/$iscurchan(#example)/$getset(num_of_whowas)");
            CHECK(hasLabelText(lv_scr_act(),"testwin=privata/1/6"));
            localCommand("/window push");
            localCommand("/window new");
            localCommand("/window name appunti");
            localCommand("/window echo \"nota locale\"");
            CHECK(hasLabelText(lv_scr_act(),"nota locale"));
            localCommand("/window pop");
            CHECK(hasLabelText(lv_scr_act(),"privata"));
            localCommand("/window refnum appunti");
            CHECK(hasLabelText(lv_scr_act(),"nota locale"));
            localCommand("/window push");
            localCommand("/window kill");
            localCommand("/window goto privata");
            localCommand("/window pop");
            CHECK(hasLabelText(lv_scr_act(),"privata"));
            localCommand("/window name Ada");
            server(":Bob!x@y PRIVMSG #example :unreadtest");
            localCommand("/window unread");
            CHECK(hasLabelText(lv_scr_act(),"unreadtest"));
            localCommand("/window last");
            CHECK(hasLabelText(lv_scr_act(),"Ada"));
            fill("/saveirc 1"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.savedIrc[0].find("BX1 irc.ircnet.com")!=std::string::npos);
            CHECK(backend.savedIrc[0].find("secret")==std::string::npos);
            fill("/load 1"); shell::key(LV_KEY_ENTER); tick();
            fill("/alias hi /msg Ada"); shell::key(LV_KEY_ENTER); tick();
            fill("/server +two.example 6697 neo"); shell::key(LV_KEY_ENTER); tick();
            fill("/join #example"); shell::key(LV_KEY_ENTER); tick();
            fill("second"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.ircTarget==1 && backend.lastIrcLine=="PRIVMSG #example :second");
            fill("/alias hi /msg Bob"); shell::key(LV_KEY_ENTER); tick();
            fill("/hi test"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.ircTarget==1 && backend.lastIrcLine=="PRIVMSG Bob :test");
            fill("/disconnect"); shell::key(LV_KEY_ENTER); tick();
            fill("/window 2"); shell::key(LV_KEY_ENTER); tick();
            fill("/hi hello"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.ircTarget==0 && backend.lastIrcLine=="PRIVMSG Ada :hello");
            fill("/assign greet Ciao"); shell::key(LV_KEY_ENTER); tick();
            fill("/alias greet /msg $0 $greet $1-"); shell::key(LV_KEY_ENTER); tick();
            fill("/greet Leo come va"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.lastIrcLine=="PRIVMSG Leo :Ciao come va");
            fill("/alias salute {if ($0 == Leo) {msg $0 $greet} {echo skip}}"); shell::key(LV_KEY_ENTER); tick();
            fill("/salute Leo"); shell::key(LV_KEY_ENTER); tick();
            CHECK(backend.lastIrcLine=="PRIVMSG Leo :Ciao");
            fill("/history"); shell::key(LV_KEY_ENTER); tick();
            CHECK(!w::noticeOpen() && hasLabelText(lv_scr_act(),"/query Ada"));
            fill("/window"); shell::key(LV_KEY_ENTER); tick();
            CHECK(!w::modalOpen() && hasLabelText(lv_scr_act(),"[2] #example"));
            shell::back();tick(); CHECK(backend.ircSimulated);
            shell::openApp("bitchx");tick();CHECK(backend.ircSimulated);
            fill("/quit");shell::key(LV_KEY_ENTER);tick();tick();CHECK(!backend.ircSimulated);
            continue;
        }
        shell::back();tick();
    }
    for(auto app:{"PING","TRACEROUTE"}){
        click(app);fill("example.test");click("Start");
        for(int i=0;i<35;++i)tick();
        CHECK(findLabel(lv_scr_act(),"Stop"));
        shell::back();tick();click(app);CHECK(findLabel(lv_scr_act(),"Stop"));
        CHECK(backend.utilityResult(app[0]=='P'?6:7).find(app[0]=='P'?"RX/TX":"203.0.113.4")!=std::string::npos);
        snap(app[0]=='P'?"ping":"traceroute");click("Stop");CHECK(findLabel(lv_scr_act(),"Start"));
        shell::back();tick();
    }
    click("SSH");CHECK(findLabel(lv_scr_act(),"SHA256 host key"));CHECK(findLabel(lv_scr_act(),"Password"));snap("ssh");shell::back();tick();shell::back();tick();
    shell::openApp("alarm");tick();CHECK(findLabel(lv_scr_act(),"No alarms"));click("New");snap("alarm-edit");click("Save");
    CHECK(backend.alarmBook.entries[0].used&&backend.alarmBook.entries[0].enabled);
    backend.alarmBook.entries[0].next=backend.now()-1;tick();CHECK(backend.alarmBook.ring());CHECK(findLabel(lv_scr_act(),"Snooze · 9 min"));snap("alarm-ringing");
    click("Snooze · 9 min");CHECK(!backend.alarmBook.ring()&&backend.alarmBook.entries[0].snooze>backend.now());timestamp+=540000;tick();CHECK(backend.alarmBook.ring());click("Stop");CHECK(!backend.alarmBook.ring());CHECK(backend.eraseAlarm(0));shell::back();tick();
    shell::openApp("btchat");tick();if(findLabel(lv_scr_act(),"Start discovery"))click("Start discovery");tick();CHECK(findLabel(lv_scr_act(),"Bench peer"));click("Bench peer");CHECK(findLabel(lv_scr_act(),"543210"));click("Pair");CHECK(findLabel(lv_scr_act(),"Connected securely"));fill("hello");click("Send");CHECK(findLabel(lv_scr_act(),"hello"));shell::back();tick();CHECK(findLabel(lv_scr_act(),"Bench peer"));shell::back();tick();
    for(unsigned repeat=0;repeat<8;++repeat){shell::openApp("btchat");tick();CHECK(findLabel(lv_scr_act(),"BT Chat"));shell::back();tick();}

    shell::model().settings.mic=false;shell::settingsChanged();
    shell::openApp("files");tick();snap("files-drives");touchButton("Modem");tick();
    CHECK(!findLabel(lv_scr_act(),"fixture.wav")&&findLabel(lv_scr_act(),"Unlock"));
    fill("528491");click("Unlock");tick();
    treePress("Audio");tick();CHECK(findLabel(lv_scr_act(),"clip.amr"));treePress("Audio");
    {
        auto& sd=shell::model().status.storage_ok;
        const bool previous=sd;sd=true;
        treePress("fixture.wav");CHECK(w::modalOpen()&&findLabel(lv_layer_top(),"Copy"));
        click("Cancel");CHECK(std::string(shell::currentAppId())=="files");sd=previous;
    }
    treePress("fixture.wav",true);CHECK(findLabel(lv_layer_top(),"Copy to microSD"));
    click("Delete from modem");click("Cancel");CHECK(backend.removedModemFile.empty());
    treePress("fixture.wav",true);click("Delete from modem");click("Delete");tick();
    CHECK(backend.removedModemFile=="fixture.wav");treePress("Modem");treePress("microSD");
    for(int i=0;i<26;i++)tick();
    snap("files-tree");
    auto* pasteOff=findLabel(lv_scr_act(),"Paste");
    CHECK(pasteOff&&lv_obj_has_state(lv_obj_get_parent(pasteOff),LV_STATE_DISABLED));
    click("New folder");snap("files-new");fill("Photos");click("Create");CHECK(backend.created=="/Photos");
    treePress("Voice",true);click("Rename");snap("files-rename");fill("Audio");tick();
    auto* entry=findType(lv_scr_act(),&lv_textarea_class);CHECK(entry);
    auto* renameButton=findLabel(lv_obj_get_parent(entry),"Rename");
    CHECK(renameButton);lv_event_send(lv_obj_get_parent(renameButton),LV_EVENT_CLICKED,nullptr);tick();
    CHECK(backend.movedFrom=="/Voice"&&backend.movedTo=="/Audio");
    treePress("Voice",true);CHECK(w::modalOpen());click("Cancel");
    treePress("unknown.bin");
    auto* disabledOpen=findLabel(lv_layer_top(),"Open");
    while(disabledOpen&&!lv_obj_check_type(disabledOpen,&lv_btn_class))disabledOpen=lv_obj_get_parent(disabledOpen);
    CHECK(disabledOpen&&lv_obj_has_state(disabledOpen,LV_STATE_DISABLED));
    click("Cancel");{
        lv_area_t box{};lv_obj_get_coords(findLabel(lv_scr_act(),"speech.amr"),&box);
        CHECK(box.y1>0&&box.y2<320);
        touchPt={lv_coord_t(box.x1+5),lv_coord_t((box.y1+box.y2)/2)};
        touchDown=true;for(int n=0;n<5;++n)tick();touchDown=false;tick();
        CHECK(w::modalOpen()&&std::string(shell::currentAppId())=="files");
    }
    snap("files-details");click("Copy as");snap("files-copy");CHECK(findLabel(lv_scr_act(),"Destination path"));
    shell::back();tick();treePress("speech.amr",true);click("Delete");click("Cancel");CHECK(backend.deletedPath.empty());
    click("Select");treePress("speech.amr");treePress("test.txt");snap("files-multi");click("Copy");
    treePress("Voice");snap("files-folder");click("Paste");snap("files-paste");click("Cancel");
    CHECK(backend.pasted.empty());click("Paste");click("Paste");tick();
    CHECK(backend.pasted.size()==2&&backend.pasteDir=="/Voice"&&!backend.pasteMove);
    shell::back();tick();treePress("unknown.bin");click("Cut");treePress("Voice");click("Paste");click("Paste");tick();
    CHECK(backend.pasted.size()==1&&backend.pasted[0]=="/unknown.bin"&&backend.pasteMove);
    shell::back();tick();
    treePress("speech.amr");tick();CHECK(std::string(shell::currentAppId())=="player");
    click("Play");CHECK(backend.playingPath=="/speech.amr");click("Stop");shell::back();tick();
    shell::openApp("files");tick();treePress("test.txt");tick();
    CHECK(std::string(shell::currentAppId())=="library");shell::back();tick();
    backend.fixtureSd=false;shell::openApp("notes");tick();click("Voice notes");
    CHECK(findLabel(lv_scr_act(),"Microphone disabled in Privacy."));
    CHECK(!findLabel(lv_scr_act(),"Record"));click("Enable microphone");
    CHECK(w::modalOpen());click("Enable");tick();CHECK(backend.savedSettings().mic);
    CHECK(findLabel(lv_scr_act(),"Insert a microSD card to record voice notes."));
    CHECK(!findLabel(lv_scr_act(),"Record"));snap("voice-no-sd");
    backend.fixtureSd=true;click("Retry");tick();CHECK(findLabel(lv_scr_act(),"Record"));
    CHECK(hasLabelText(lv_scr_act(),"24 min 0 s"));
    click(jacce::ui::apps::voicechoice::label(3));click("microSD · 20 min 0 s");
    CHECK(hasLabelText(lv_scr_act(),"20 min 0 s"));click("Record");tick();
    CHECK(backend.lastDestination==2&&backend.utilityStatus(2)==1);
    CHECK(findLabel(lv_scr_act(),"G.711u HW"));
    auto* stopNote=findLabel(lv_scr_act(),"Stop");
    CHECK(stopNote&&lv_obj_is_visible(stopNote));
    backend.jobData[2]="G.711u HW   00:00:02";
    for(unsigned t=0;t<15;++t)tick();
    CHECK(findLabel(lv_scr_act(),"G.711u HW   00:00:02"));
    CHECK(lv_obj_is_visible(stopNote));
    CHECK(backend.recordedPath.substr(backend.recordedPath.size()-3)==".au");
    shell::back();tick();CHECK(backend.utilityStatus(2)==1);
    shell::openApp("notes");tick();click("Stop");tick();CHECK(backend.utilityStatus(2)==0);
    click("demo.au");CHECK(backend.utilityStatus(0)==0);
    click("Play");CHECK(backend.playingPath=="/Voice/demo.au");snap("voice-controls");
    click("+60s");click("+10s");CHECK(backend.position.frame==3500);
    click("Pause");CHECK(backend.position.paused);
    click("-10s");click("-60s");CHECK(backend.position.frame==0&&backend.position.paused);
    click("Play");CHECK(!backend.position.paused);click(std::string(LV_SYMBOL_STOP " ")+TR("Stop"));tick();
    CHECK(backend.utilityStatus(0)==0);
    click("Delete");snap("voice-delete");
    CHECK(findLabel(lv_scr_act(),"Deleting this recording is irreversible."));
    auto* confirm=lv_obj_get_parent(findLabel(lv_scr_act(),"OK"));
    CHECK(lv_obj_has_state(confirm,LV_STATE_DISABLED));
    lv_event_send(confirm,LV_EVENT_CLICKED,nullptr);tick();CHECK(backend.deletedPath.empty());
    click("Cancel");CHECK(backend.deletedPath.empty());click("Delete");
    auto* consent=findType(lv_scr_act(),&lv_checkbox_class);
    CHECK(consent);lv_obj_add_state(consent,LV_STATE_CHECKED);lv_event_send(consent,LV_EVENT_VALUE_CHANGED,nullptr);tick();
    click("OK");tick();CHECK(backend.deletedPath=="/Voice/demo.au");
    CHECK(!findLabel(lv_scr_act(),"demo.au"));click("old.wav");click("Play");
    CHECK(backend.playingPath=="/Voice/old.wav");shell::back();tick();CHECK(!backend.utilityStatus(0));
    shell::back();tick();shell::back();tick();
    shell::openApp("stream");tick();CHECK(findLabel(lv_scr_act(),"MP3 radio over Wi-Fi or LTE"));click("Add favorite");
    fill("https://example.net/live.mp3");click("Save favorite");tick();
    CHECK(backend.utilityLoad("stream")=="https://example.net/live.mp3\n");snap("stream");click("https://example.net/live.mp3");CHECK(findLabel(lv_scr_act(),"Playing stream…"));CHECK(backend.streamInfo().title=="Bench track");for(int i=0;i<35;++i)tick();snap("stream-icy");
    shell::openApp("rss");tick();click("Add favorite");
    fill("https://example.net/news.xml");click("Save favorite");tick();
    click("https://example.net/news.xml");tick();
    CHECK(backend.utilityStatus(1)==1&&backend.utilityStatus(3)==1);
    backend.jobState[3]=-1;tick();tick();
    CHECK(findLabel(lv_scr_act(),"Retry")&&!findLabel(lv_scr_act(),"No feed entries"));
    click("Retry");tick();CHECK(backend.utilityStatus(1)==1&&backend.utilityStatus(3)==1);
    backend.jobState[3]=2;tick();tick();CHECK(hasLabelText(lv_scr_act(),"News item"));
    if(auto* path=std::getenv("JACCE_TEST_RSS")){
        std::ifstream input(path,std::ios::binary);
        CHECK(input.good());
        std::string xml((std::istreambuf_iterator<char>(input)),{});
        jacce::utility::FeedDownload feed;
        while(!feed.complete(xml.size())){
            const auto offset=feed.data.size();
            feed.data.append(xml,offset,feed.next(xml.size()));
        }
        auto articles=jacce::utility::feedItems(feed.data);
        CHECK(articles.size()==10);
        click("Refresh");tick();
        backend.jobData[3]=feed.data;backend.jobState[3]=2;tick();tick();
        CHECK(backend.utilityStatus(1)==1);
        CHECK(hasLabelText(lv_scr_act(),jacce::text::foldForFont(articles.front().title).substr(0,8)));
    }
    CHECK(backend.utilityStatus(1)==1&&backend.streamInfo().title=="Bench track");
    backend.fixtureIntOnly=true;backend.fixtureSd=false;
    shell::openApp("notes");tick();click("Voice notes");click("Record");tick();
    CHECK(backend.lastDestination==0);
    CHECK(findLabel(lv_scr_act(),"Recording") && findLabel(lv_scr_act(),"Stop"));
    backend.jobData[2]="G.711u HW   00:00:03";
    for(unsigned t=0;t<20;++t)tick();
    CHECK(findLabel(lv_scr_act(),"G.711u HW   00:00:03"));
    snap("voice-internal");
    CHECK(backend.utilityStatus(2)==1&&backend.utilityStatus(1)==0);
    shell::openApp("stream");tick();CHECK(!findLabel(lv_scr_act(),"Stop"));
    for(int wait=0;wait<45;wait++)tick();
    CHECK(backend.utilityStatus(1)==0&&backend.utilityStatus(2)==1);
    shell::openApp("notes");tick();click("Stop");tick();CHECK(backend.utilityStatus(2)==0);
    backend.fixtureIntOnly=false;backend.fixtureSd=true;
    shell::openApp("stream");tick();
    shell::back();tick();
    shell::openApp("lxmf");tick();CHECK(findLabel(lv_scr_act(),"LXMF node"));
    click("LXMF node");snap("node");CHECK(findLabel(lv_scr_act(),"LXMF node") && findLabel(lv_scr_act(),"Announce"));shell::back();tick();tick();
    CHECK(findLabel(lv_scr_act(),"LoRa"));shell::openApp("sms");tick();
    CHECK(findLabel(lv_scr_act(),"SMS")&&!findLabel(lv_scr_act(),"Announce"));
    settingsRoot();
    snap("02-settings");
    click("Find");tick();
    auto* searchBox=findType(lv_scr_act(),&lv_textarea_class);
    CHECK(searchBox);
    const char* locale = std::getenv("JACCE_LANGUAGE_TEST");
    const char* search = locale && *locale == '1' ? "   oRoLoGio   fuso  " :
                         locale && *locale == '2' ? "   rELoj   zona  " : "   cLoCk   zone  ";
    lv_textarea_set_text(searchBox, search);
    tick();
    CHECK(findLabel(lv_scr_act(),"Time zone") && !findLabel(lv_scr_act(),"Network time"));
    lv_textarea_set_text(searchBox,"   ");tick();
    CHECK(findLabel(lv_scr_act(),"Try font, clock, LoRa or PIN."));
    shell::back();tick();
    backend.dataUsage.update({1024,2048},202612);click("Connections");click("Mobile network");click("Data usage");CHECK(findLabel(lv_scr_act(),"Lifetime"));CHECK(findLabel(lv_scr_act(),"Current month"));CHECK(findLabel(lv_scr_act(),"Since reset"));snap("data-usage");click("Reset counter");click("Reset");CHECK(backend.dataUsage.trip.total()==0&&backend.dataUsage.lifetime.total()==3072);shell::back();tick();shell::back();tick();shell::back();tick();

    click("Mute");CHECK(backend.savedSettings().mute_audio);
    click("Unmute");CHECK(!backend.savedSettings().mute_audio);
    tapPoint(120,11);CHECK(w::modalOpen());CHECK(findLabel(lv_layer_top(),"Quick controls"));snap("57-quick-controls");
    click("?"); CHECK(w::helpOpen());
    shell::key(LV_KEY_ESC); tick();
    CHECK(!w::helpOpen() && w::modalOpen());
    CHECK(findLabel(lv_layer_top(),"100%"));
    click("\xee\x85\x82");CHECK(backend.savedSettings().audio_volume==90);CHECK(findLabel(lv_layer_top(),"90%"));
    click("\xee\x85\x81");CHECK(backend.savedSettings().audio_volume==100);
    click("Mute");CHECK(backend.savedSettings().mute_audio);
    CHECK(findLabel(lv_layer_top(),"Unmute"));
    click("\xee\x85\x82");CHECK(backend.savedSettings().audio_volume==90);CHECK(!backend.savedSettings().mute_audio);
    click("Mute");click("Unmute");CHECK(!backend.savedSettings().mute_audio);
    click("\xee\x85\x81");CHECK(backend.savedSettings().audio_volume==100);
    click("LoRa");CHECK(!backend.savedSettings().lora_power);CHECK(w::modalOpen());
    click("LoRa");CHECK(backend.savedSettings().lora_power);
    const auto initialLight=backend.savedSettings().frontlight;
    if(initialLight<3){click("\xee\x85\x83");CHECK(backend.savedSettings().frontlight==initialLight+1);click("\xee\x85\x84");}
    else{click("\xee\x85\x84");CHECK(backend.savedSettings().frontlight==initialLight-1);click("\xee\x85\x83");}
    CHECK(backend.savedSettings().frontlight==initialLight);
    const auto initialKbd=backend.savedSettings().kbd_backlight;click("Keyboard");CHECK(backend.savedSettings().kbd_backlight!=initialKbd);click("Keyboard");CHECK(backend.savedSettings().kbd_backlight==initialKbd);
    click("Invert");CHECK(backend.savedSettings().display_inverted&&displayInverted);snap("inverted-controls");click("Invert");CHECK(!displayInverted);
    click("Close");CHECK(!w::modalOpen());
    CHECK(!findLabel(lv_scr_act(),"SIM"));click("Connections");CHECK(!findLabel(lv_scr_act(),"Reticulum over IP"));click("SIM");click("Refresh SIM information");CHECK(findLabel(lv_scr_act(),"Bench SIM"));snap("64-SIM");
    {
        checkCellularStatus();
        checkCellDiagnostics();
        auto& st=shell::model().status;
        st.creg=5;st.cereg=1;st.ims_switch=1;st.ims_registered=0;
        st.baseband="A7682E-SIMULATOR";st.smsc=1;st.sms_error="CMS 330";st.call_error="CME 30";
        st.modem_event="RDY / modem reboot";st.transport="UART OK";
        st.radio_mode="LTE / AUTO / 3.749V";st.sim_services="FDN=0 MO=1 SMS=3";
        st.sms_stage="CMGS: CMS 330 after data";st.call_stage="ATD CME 30";
        click("Modem diagnostics");
        for (auto name:{"5 / 1","IMS switch","IMS registered","SMSC present","CMS 330","CME 30","A7682E-SIMULATOR",
                        "RDY / modem reboot","UART OK","LTE / AUTO / 3.749V","FDN=0 MO=1 SMS=3",
                        "CMGS: CMS 330 after data","ATD CME 30","Call alerts","Incoming since boot"})
            CHECK(findLabel(lv_scr_act(),name));
        CHECK(!findLabel(lv_scr_act(),"Automatic network"));
        CHECK(!findLabel(lv_scr_act(),"Enable IMS"));
        CHECK(findLabel(lv_scr_act(),"Ask SIMCom for a delta that matches the exact baseband revision."));
        CHECK(!hasLabelText(lv_scr_act(),"MADL"));
        snap("modem-diagnostics");shell::back();tick();
        const auto saved = st;
        st.modem=model::ModemState::Idle;st.registration=1;st.ims_switch=0;st.ims_registered=0;
        st.modem_model="A7682E";st.gauge_mv=3980;st.data=model::DataLink::Down;
        st.plmn="310260";st.ims_profile="20211109_SIMCOM_1103";
        st.sms_stage="CMGS: CMS 332 after data";st.sms_path="332 / next SMS CGSMS 2";
        st.tx_power="ATD 4031/min 3864 mV / EN1 KEY0";
        st.call_stage="ATD modem reboot";
        st.voice_diag="VoPS 1 / IMS 0 / EPS 2";st.eps_loss="ATD / EPS lost / CEREG 0";
        st.pdp1="APN REQUIRED";st.radio_ims="IMS NO";
        st.ims_supported=1;st.volte_available=0;st.radio_tech="LTE";st.lte_band=20;
        st.rsrp=-103;st.rsrq_x2=-19;st.operator_name="Test network";
        st.reg_error="CEREG 3 / 15";st.last_error="CME 30";
        st.baseband="A011B15V03A7682M7_A7682E_V102210927";
        click("Modem diagnostics");
        checkDiagnosticRow("Operator","Test network");
        checkDiagnosticRow("Radio technology","LTE");
        checkDiagnosticRow("IMS registered","No");
        checkDiagnosticRow("VoLTE available","No");
        checkDiagnosticRow("VoLTE on last call","Unknown");
        checkDiagnosticRow("Data link","Disconnected");
        checkDiagnosticRow("Internet APN","Unknown");
        checkDiagnosticRow("IMS supported","Yes");
        checkDiagnosticRow("Active IMS profile","Unknown");
        checkDiagnosticRow("IMS catalog version","20211109_SIMCOM_1103");
        checkDiagnosticRow("LTE band","B20");
        checkDiagnosticRow("Signal (RSRP)","-103 dBm");
        checkDiagnosticRow("Quality (RSRQ)",i18n::current()==i18n::Language::English ? "-9.5 dB" : "-9,5 dB");
        checkDiagnosticRow("GSM / CS registration","Roaming");
        checkDiagnosticRow("LTE registration","Yes");
        checkDiagnosticRow("GSM fallback","Unknown");
        checkDiagnosticRow("SMS sending supported","Yes");
        checkDiagnosticRow("Last registration error","CEREG 3 / 15");
        checkDiagnosticRow("Last error","CME 30");
        snap("modem-summary");
        for (auto name : {"310260","20211109_SIMCOM_1103","CMGS: CMS 332 after data",
            "Network timeout. Check delivery before sending again.","332 / next SMS CGSMS 2",
            "ATD 4031/min 3864 mV / EN1 KEY0","ATD modem reboot","Enable IMS","IMS voice",
            "IMS is not registered. VoLTE unavailable. GSM voice may still work."}) CHECK(findLabel(lv_scr_act(),name));
        for (auto name : {"Voice network indicators","VoPS 1 / IMS 0 / EPS 2","Last EPS loss during a call",
             "ATD / EPS lost / CEREG 0","B18 requires MADL via the modem USB port. Never use LFOTA for this image."})
            CHECK(findLabel(lv_scr_act(),name));
        click("Baseband USB");CHECK(w::modalOpen());
        for (auto token : {"60%","SIMCom","BOOT","3 s","SHA-256"}) CHECK(hasLabelText(lv_layer_top(),token));
        for (auto item : {"Cancel","Restart"}) {
            auto* label=findLabel(lv_layer_top(),item);CHECK(label);
            lv_area_t a{};lv_obj_get_coords(lv_obj_get_parent(label),&a);
            CHECK(a.x1>=0 && a.x2<240 && a.y1>=0 && a.y2<320);
        }
        snap("baseband-usb");click("Cancel");CHECK(!w::modalOpen());
        click("Baseband USB");click("Restart");
        // The fake backend cannot switch to USB service. Failure must stay visible until acknowledged.
        CHECK(w::modalOpen() && findLabel(lv_layer_top(),"Turn off mobile data and USB sharing. Check power, battery and modem."));
        click("OK");CHECK(!w::modalOpen() && st.ims_switch==0);
        click("Enable IMS");CHECK(w::modalOpen());click("No");CHECK(!w::modalOpen() && st.ims_switch==0);
        click("Enable IMS");click("Yes");CHECK(st.ims_switch==1 && st.ims_registered==0);
        CHECK(!findLabel(lv_scr_act(),"Enable IMS"));
        for (auto item : {"PDP 1","APN REQUIRED","Radio / IMS","IMS NO","Manual APN","Recheck APN"})
            CHECK(findLabel(lv_scr_act(),item));
        snap("modem-apn");
        click("Manual APN");CHECK(findField(lv_scr_act(),"Internet APN"));
        for (const auto& invalid : std::vector<std::string>{"","imS","example.mms","bad..apn","a,b",std::string(63,'a')}) {
            fillField("Internet APN",invalid.c_str());
            click("Save");CHECK(w::modalOpen() && findLabel(lv_layer_top(),"Invalid APN"));
            click("OK");CHECK(!w::modalOpen() && st.pdp1=="APN REQUIRED");
        }
        fillField("Internet APN","data.example");
        // Let horizontal scrolling settle after replacing the overlength input.
        tick();tick();tick();snap("apn-entry");
        click("Save");CHECK(w::modalOpen());snap("apn-confirm");
        click("No");CHECK(!w::modalOpen() && st.pdp1=="APN REQUIRED");
        CHECK(std::string(lv_textarea_get_text(findField(lv_scr_act(),"Internet APN")))=="data.example");
        click("Save");st.ussd_busy=true;click("Yes");
        CHECK(w::modalOpen() && findLabel(lv_layer_top(),"Unavailable") && st.pdp1=="APN REQUIRED");
        click("OK");st.ussd_busy=false;st.modem=model::ModemState::Registering;
        click("Save");click("Yes");
        CHECK(!w::modalOpen() && st.pdp1=="IPV4V6 / MANUAL" && st.ims_registered==0);
        CHECK(findLabel(lv_scr_act(),"IPV4V6 / MANUAL") && !hasLabelText(lv_scr_act(),"data.example"));
        CHECK(findLabel(lv_scr_act(),"APN checked. Verify IMS registration separately."));
        click("Recheck APN");CHECK(w::modalOpen());snap("apn-recheck");
        click("No");CHECK(!w::modalOpen() && st.pdp1=="IPV4V6 / MANUAL");
        click("Recheck APN");click("Yes");
        CHECK(st.pdp1=="IPV4V6 / SAVED" && st.ims_registered==0 && findLabel(lv_scr_act(),"IMS NO"));
        shell::back();tick();st.pdp1="APN REQUIRED";
        click("Modem diagnostics");click("Recheck APN");click("Yes");
        CHECK(st.pdp1=="IPV4V6 / SIM" && findLabel(lv_scr_act(),"IPV4V6 / SIM"));
        st.modem=model::ModemState::Idle;
        shell::back();tick();st.pdp1="PROTECTED";
        click("Modem diagnostics");CHECK(!findLabel(lv_scr_act(),"Manual APN"));
        click("Recheck APN");click("Yes");
        CHECK(st.pdp1=="PROTECTED" && findLabel(lv_scr_act(),"APN change not confirmed."));
        shell::back();tick();st.pdp1="IPV4V6 / SAVED";st.apn_error.clear();
        auto& linkSettings=shell::model().settings;
        const auto oldData=linkSettings.lte_data;
        const auto oldPriority=linkSettings.uplink_priority;
        linkSettings.lte_data=model::LteData::Always;linkSettings.uplink_priority=model::UplinkPriority::LteFirst;
        st.apn_request=model::Status::ApnRequest::Idle;st.data=model::DataLink::Up;
        st.internet_apn="web.example";
        click("Modem diagnostics");
        checkDiagnosticRow("Internet APN","web.example");
        checkDiagnosticRow("Data link","Connected");
        CHECK(!findLabel(lv_scr_act(),"Manual APN") && !findLabel(lv_scr_act(),"Recheck APN"));
        CHECK(findLabel(lv_scr_act(),"Turn off mobile data before changing the APN."));
        shell::back();tick();st.data=model::DataLink::Down;st.sim_lock=1;
        linkSettings.lte_data=oldData;linkSettings.uplink_priority=oldPriority;
        click("Modem diagnostics");CHECK(!findLabel(lv_scr_act(),"Manual APN"));
        st.sim_lock=0;
        shell::back();tick();
        st.modem_model="Other";
        click("Modem diagnostics");CHECK(!hasLabelText(lv_scr_act(),"MADL"));
        CHECK(!findLabel(lv_scr_act(),"Manual APN") && !findLabel(lv_scr_act(),"Recheck APN"));
        shell::back();tick();
        st.modem_model="A7682E";st.baseband="A011B18V03A7682M7_A7682E_V102210927";
        click("Modem diagnostics");CHECK(!hasLabelText(lv_scr_act(),"MADL"));
        shell::back();tick();st=saved;
        for (auto mode : {"LTE / LTE only / 3.749V", "GSM / GSM only / ?"}) {
            st.radio_mode=mode;
            click("Modem diagnostics");click("Automatic network");CHECK(w::modalOpen());
            click("No");CHECK(!w::modalOpen() && st.radio_mode==mode);
            click("Automatic network");click("Yes");
            CHECK(st.radio_mode=="LTE / AUTO / 3.749V" && !findLabel(lv_scr_act(),"Automatic network"));
            shell::back();tick();
        }
        st.sim_lock=1;st.sim_result=2;
        shell::back();tick();click("SIM");
        CHECK(findLabel(lv_scr_act(),"SIM request failed. Check remaining attempts."));
        click("Enter SIM PIN");fill("12");click("Send");CHECK(findLabel(lv_layer_top(),"Invalid code"));
        st.sim_lock=2;shell::back();tick();click("Unblock SIM (PUK)");
        fill("12345678");fillField("New SIM PIN","0000");fillField("Repeat new SIM PIN","1111");
        click("Send");CHECK(findLabel(lv_layer_top(),"Invalid code"));
        st.sim_lock=0;st.sim_result=0;shell::back();tick();
    }
    click("USSD services");fill("*123#");click("Send");CHECK(findLabel(lv_scr_act(),"Bench USSD reply"));snap("65-USSD");click("Cancel USSD");
    shell::back();tick();shell::back();tick();
    click("Alerts & SOS");click("Notifications");snap("58-notifications");
    click("Calls & messages");click("SMS");snap("59-sms-alert");
    click("Alert mode");click("Sound only");CHECK(backend.notificationProfiles().get(jacce::notify::Event::Sms).mode==1);
    click("Melody composer");snap("60-melody-composer");click("Clear");shell::key('1');tick();shell::key('2');tick();CHECK(std::string(lv_textarea_get_text(findType(lv_scr_act(),&lv_textarea_class)))=="C4/250 D4/250");click("Undo");fill("C4/100 D4/200 R/100");click("Save");
    CHECK(backend.notificationProfiles().get(jacce::notify::Event::Sms).source==jacce::notify::Source::Composer);
    click("Vibration composer");snap("61-vibration-composer");click("Clear");click("Pulse");click("Pause");CHECK(std::string(lv_textarea_get_text(findType(lv_scr_act(),&lv_textarea_class)))=="250,250");fill("100,200,300");click("Save");
    CHECK(std::string(backend.notificationProfiles().get(jacce::notify::Event::Sms).pattern)=="100,200,300");
    shell::back();tick();shell::back();tick();shell::back();tick();shell::back();tick();

    click("Language"); snap("54-language");
    const auto targetLanguage=i18n::valid((static_cast<uint8_t>(config.language)+1)%3);
    click(i18n::name(targetLanguage));
    CHECK(i18n::current()==targetLanguage&&backend.savedSettings().language==targetLanguage);
    CHECK(findLabel(lv_scr_act(),TR("Language")));
    CHECK(std::string(lv_label_get_text(findLabel(lv_scr_act(),TR("Language"))))==TR("Language"));
    snap("55-language-switched");
    click(i18n::name(config.language));
    CHECK(i18n::current()==config.language&&backend.savedSettings().language==config.language);
    shell::back();tick();

    for(const char* item:{"Display & fonts","Device & controls","Connections","Energy management","Security & privacy","Alerts & SOS"}) {
        auto* target=findLabel(lv_scr_act(),item);CHECK(target);
        lv_area_t pos{};lv_obj_get_coords(target,&pos);
        CHECK(pos.y1>=22 && pos.y2<320);
    }
    {
        const auto initial = shell::model().settings;
        using Profile = model::EnergyProfile;
        auto backPage = [] { shell::back(); tick(); };
        click("Energy management");
        snap("energy");
        click("?");
        CHECK(findLabel(lv_layer_top(), "Help"));
        snap("energy-help");
        click("Close");
        click("Power profile");
        snap("energy-profiles");
        CHECK(initial.energy_profile == Profile::Balanced);
        click("?");
        CHECK(findLabel(lv_layer_top(), "Help"));
        CHECK(hasLabelText(lv_layer_top(), TR("Maximum savings")) && hasLabelText(lv_layer_top(), "SMS"));
        snap("energy-profiles-help");
        click("Close");
        CHECK(shell::model().settings.energy_profile == Profile::Balanced);
        click("Maximum savings");
        CHECK(!w::modalOpen() && shell::model().settings.energy_profile == Profile::Maximum);
        CHECK(backend.savedSettings().energy_profile == Profile::Maximum);
        CHECK(backend.savedSettings().modem_power == initial.modem_power && backend.savedSettings().lte_data == initial.lte_data);
        click("Performance");
        CHECK(backend.savedSettings().energy_profile == Profile::Performance);
        click("Balanced");
        const auto& saved = backend.savedSettings();
        CHECK(saved.energy_profile == Profile::Balanced && saved.modem_power == initial.modem_power);
        CHECK(saved.lora_power == initial.lora_power && saved.wifi_on == initial.wifi_on);
        CHECK(saved.gnss_on == initial.gnss_on && saved.bluetooth_on == initial.bluetooth_on);
        CHECK(saved.lte_data == initial.lte_data && saved.radio_silence == initial.radio_silence);
        backPage(); click("Motion sensor"); snap("energy-motion");
        click("Steps"); CHECK(!backend.savedSettings().step_counter && shell::model().motion.available);
        click("Motion wake"); CHECK(!shell::model().motion.available);
        click("Steps"); click("Motion wake"); CHECK(shell::model().motion.available);
        backPage(); click("Sound & vibration"); snap("energy-sound");
        click("Vibration"); click("Cancel"); CHECK(backend.savedSettings().vibration_on);
        click("Vibration"); click("Turn off"); CHECK(!backend.savedSettings().vibration_on);
        click("Vibration"); CHECK(backend.savedSettings().vibration_on);
        backPage(); click("Background activity"); snap("energy-background");
        CHECK(findLabel(lv_scr_act(), "Automatic NTP"));
        backPage(); click("Advanced"); snap("energy-advanced");
        click("Power log"); CHECK(backend.savedSettings().power_log);
        click("Power log"); CHECK(!backend.savedSettings().power_log);
        backPage(); backPage();
    }
    click("Find"); fill(config.language==i18n::Language::Italian?"dimensione":config.language==i18n::Language::Spanish?"tamano":"font size"); tick(); snap("03-search");
    click("Text size"); CHECK(findLabel(lv_scr_act(),"Standard"));
    shell::back(); tick(); shell::back(); tick();

    click("Device & controls");click("Show shortcuts");CHECK(!backend.savedSettings().show_shortcuts);click("Show shortcuts");CHECK(backend.savedSettings().show_shortcuts);click("Date & time");
    snap("04-clock");
    click("Network time (NTP)");
    CHECK(shell::model().settings.ntp_enabled);
    click("Automatic NTP");CHECK(!backend.savedSettings().ntp_enabled);
    click("Automatic NTP");CHECK(backend.savedSettings().ntp_enabled);
    click("NTP server");fill("time.example.net");click("Save");
    CHECK(backend.savedSettings().ntp_server=="time.example.net");
    snap("40-ntp");
    shell::back();tick();
    click("Set date & time");
    snap("13-date-input");
    auto* date_field=findType(lv_scr_act(),&lv_textarea_class);
    auto* date_pad=findType(lv_scr_act(),&lv_btnmatrix_class);
    CHECK(date_field && date_pad);
    auto pressDate = [&](const char* label) {
        for (uint16_t i=0;i<15;++i) {
            const char* text=lv_btnmatrix_get_btn_text(date_pad,i);
            if (text && std::string(text)==TR(label)) {
                lv_btnmatrix_set_selected_btn(date_pad,i);
                lv_event_send(date_pad,LV_EVENT_VALUE_CHANGED,nullptr);
                tick();
                return;
            }
        }
        CHECK(false);
    };
    pressDate("Clear");

    using namespace jacce::hal::keymap;
    Decoder decoder;
    constexpr auto matrixEvent=[](int row,int col,bool pressed) {
        return uint8_t((pressed?0x80:0)|(row*kCols+kCols-col));
    };
    decoder.feed(matrixEvent(3,5,true));
    char zero=decoder.feed(matrixEvent(3,6,true));
    CHECK(zero=='0');

    CHECK(!shell::key(zero));
    lv_group_send_data(static_cast<lv_group_t*>(lv_obj_get_group(date_field)),zero);
    decoder.feed(matrixEvent(3,5,false));
    CHECK(std::string(lv_textarea_get_text(date_field))=="0");
    pressDate("0");
    CHECK(std::string(lv_textarea_get_text(date_field))=="00");
    pressDate("Del");
    CHECK(std::string(lv_textarea_get_text(date_field))=="0");
    pressDate("Clear");
    for (const char* k : {"2","0","2","6","-","0","2","-","3","0","Space","1","2",":","0","0"}) pressDate(k);
    CHECK(std::string(lv_textarea_get_text(date_field))=="2026-02-30 12:00");
    click("Save");
    CHECK(findType(lv_scr_act(),&lv_textarea_class));

    fill("2026-12-16 14:25");
    click("Save");
    CHECK(clock::formatLocal(shell::now()).substr(0,16)=="2026-12-16 14:25");
    CHECK(findLabel(lv_scr_act(),"Date & time"));
    click("Time zone");
    click("London");
    CHECK(shell::model().settings.timezone_idx==9);
    CHECK(clock::formatLocal(shell::now()).substr(0,16)=="2026-12-16 13:25");
    shell::back(); tick();

    click("Keys");
    CHECK(shell::model().settings.touch_feedback);
    click("Key feedback");CHECK(!backend.savedSettings().touch_feedback);
    click("Key feedback");CHECK(backend.savedSettings().touch_feedback);
    click("Side button");click("Home / apps");CHECK(backend.savedSettings().side_action==1);
    click("Side button");click("Lock / PIN");CHECK(backend.savedSettings().side_action==0);
    snap("41-keys");shell::back();tick();shell::back();tick();
    click("Alerts & SOS");click("Emergency");click("Emergency contact");fill("12345");click("Save");
    CHECK(backend.savedSettings().emergency_contact.empty());
    fill("+390000000001");click("Save");CHECK(backend.savedSettings().emergency_contact=="+390000000001");
    shell::back();tick();
    shell::back();tick();

    shell::model().settings.wifi_networks={{"Casa","testpassword",{}}};
    shell::settingsChanged();tick();
    click("Connections");click("Wi-Fi");click("Casa");click("IP settings");click("Static IPv4");
    const char* ipNames[]={"IP address","Subnet mask","Gateway","DNS 1","DNS 2 (optional)"};
    const char* ipValues[]={"192.168.10.5","255.255.255.0","192.168.10.1","192.168.10.1",""};
    for(int i=0;i<5;++i)fillField(ipNames[i],ipValues[i]);
    click("Save");CHECK(backend.savedSettings().wifi_networks[0].ip.manual);
    CHECK(backend.savedSettings().wifi_networks[0].ip.address=="192.168.10.5");
    snap("42-wifi-ip");
    shell::model().settings.wifi_on=true;shell::settingsChanged();
    for(int i=0;i<20;++i)tick();
    CHECK(shell::model().status.wifi==model::WifiState::Connected);
    CHECK(shell::model().status.wifi_ip=="192.168.10.5" && shell::model().status.ntp_synced);
    click("DHCP");CHECK(!backend.savedSettings().wifi_networks[0].ip.manual);
    for(int i=0;i<20;++i)tick();
    CHECK(shell::model().status.wifi_ip=="192.168.10.100" && shell::model().status.ntp_synced);
    shell::model().settings.ntp_enabled=false;shell::settingsChanged();tick();
    CHECK(!shell::model().status.ntp_running&&!shell::model().status.ntp_synced);
    shell::model().settings.ntp_enabled=true;shell::model().settings.wifi_on=false;shell::settingsChanged();tick();
    shell::back();tick();shell::back();tick();shell::back();tick();
    click("Display & fonts");
    shell::model().settings.kbd_backlight=false;
    click("Keyboard light");
    CHECK(shell::model().settings.kbd_backlight);
    CHECK(findLabel(lv_scr_act(),"On"));
    for (int i=0;i<30;++i) tick();
    snap("05-display");
    CHECK(theme::selectedFontPack()==config.font_pack);
    CHECK(theme::selectedFontSize()==config.font_size);
    click("Text size"); snap("30-size-picker");
    for(uint8_t z=0;z<theme::kFontSizeCount;++z) {
        click(theme::fontSizeName(z));
        CHECK(theme::selectedFontSize()==z && backend.savedSettings().font_size==z);
        CHECK(theme::kFontBody->dsc==theme::fontFor(config.font_pack,theme::FontRole::Body,z)->dsc);
    }
    click(theme::fontSizeName(config.font_size)); shell::back(); tick();
    click("Font family");
    snap("26-font-picker");
    for(uint8_t i=0;i<theme::kFontPackCount;++i) {
        click(theme::fontPackName(i));
        CHECK(theme::selectedFontPack()==i);
        CHECK(shell::model().settings.font_pack==i && backend.savedSettings().font_pack==i);
        CHECK(theme::kFontBody->dsc==theme::fontFor(i,theme::FontRole::Body,config.font_size)->dsc);
        CHECK(theme::kFontSmall->dsc==theme::fontFor(i,theme::FontRole::Small,config.font_size)->dsc);
    }
    click(theme::fontPackName(config.font_pack));
    shell::back(); tick();
    click("Wallpaper");
    snap("27-wallpaper-gallery");
    const lv_img_dsc_t* builtinArts[]={&img_jacce_radio_dish,&img_jacce_cyberdeck};
    const char* builtinNames[]={"Radio dish","Cyberdeck"};
    for (uint8_t i=0;i<2;++i) {
        click(builtinNames[i]);
        CHECK(shell::model().settings.builtin_wallpaper==i+1);
        CHECK(backend.savedSettings().builtin_wallpaper==i+1);
        singleSide();tick();
        auto* img=findType(lv_scr_act(),&lv_img_class);
        CHECK(img && lv_img_get_src(img)==builtinArts[i]);
        CHECK(lv_obj_get_width(img)==240 && lv_obj_get_height(img)==161);
        snap(i==0?"28-night-relay":"29-eclipse-station");
        singleSide();tick();fill("528491");shell::key(LV_KEY_ENTER);tick();
        settingsRoot();click("Display & fonts");click("Wallpaper");
    }
    click("jacceOS");
    CHECK(backend.savedSettings().builtin_wallpaper==0);

    click("Import from SD");
    click("Import");
    CHECK(shell::model().settings.custom_wallpaper && backend.lockWallpaper());
    if (const char* path=std::getenv("JACCE_WALLPAPER_TEST")) {
        std::ifstream input(path,std::ios::binary);
        std::array<uint8_t,wallpaper::fileSize> raw{};
        wallpaper::Pixels decoded{};
        input.read(reinterpret_cast<char*>(raw.data()),raw.size());
        CHECK(input && input.peek()==std::char_traits<char>::eof());
        CHECK(wallpaper::decode(raw.data(),raw.size(),decoded));
        backend.setTestWallpaper(decoded);
    }
    singleSide(); tick();
    CHECK(!backend.lightingAwake());

    const auto& art=*backend.lockWallpaper();
    for (size_t y=117;y<=257;++y)
        for (size_t x=0;x<240;++x)
            CHECK(lv_color_to1(pixels[y*240+x]) ==
                  ((art[8+y*wallpaper::pitch+x/8] & (0x80>>(x%8))) ? 0 : 1));
    CHECK(findLabel(lv_scr_act(),"Unlock"));
    snap("24-custom-wallpaper");
    singleSide(); tick(); fill("528491"); shell::key(LV_KEY_ENTER); tick();
    settingsRoot();  click("Display & fonts");
    click("Wallpaper"); click("jacceOS");
    CHECK(!shell::model().settings.custom_wallpaper && !backend.lockWallpaper());
    singleSide(); tick(); CHECK(!backend.lightingAwake());
    auto* restored=findType(lv_scr_act(),&lv_img_class);
    CHECK(restored && lv_img_get_src(restored)==&img_jacce_house);
    CHECK(lv_obj_get_width(restored)==192 && lv_obj_get_height(restored)==161);
    snap("25-restored-wallpaper");
    singleSide(); tick(); fill("528491"); shell::key(LV_KEY_ENTER); tick();
    settingsRoot();  click("Display & fonts");

    shell::back(); tick();
    click("Security & privacy");click("Privacy");
    click("Radio silence");
    CHECK(shell::model().settings.radio_silence);
    CHECK(!shell::model().settings.modemOn());
    CHECK(!shell::model().settings.loraTransmits());
    CHECK(!shell::model().settings.wifiOn());
    click("Radio silence");
    CHECK(!shell::model().settings.radio_silence);
    shell::back(); tick();
    shell::back(); tick();
    shell::back(); tick();
    snap("01-launcher");
    shell::openApp("contacts"); tick();
    click("+ Add");
    auto* name=findField(lv_scr_act(),"Name"); CHECK(name);
    std::set<char> ascii;
    toggleKeyboard(true); snap("15-keyboard-abc"); collectAscii(ascii);
    tapKeyboard("Shift"); snap("16-keyboard-shift"); collectAscii(ascii); tapKeyboard("A");
    tapKeyboard("b"); tapKeyboard("123"); snap("17-keyboard-numbers"); collectAscii(ascii);
    tapKeyboard("0"); tapKeyboard("@"); tapKeyboard("#+="); snap("18-keyboard-symbols"); collectAscii(ascii);
    for (char c=32;c<=126;++c) CHECK(ascii.count(c));
    tapKeyboard("{"); tapKeyboard("}"); tapKeyboard("€");
    tapKeyboard("More"); snap("19-keyboard-more"); tapKeyboard("…");
    tapKeyboard("ABC"); tapKeyboard("àé"); snap("20-keyboard-accents"); tapKeyboard("è");
    tapKeyboard("ÀÉ"); snap("21-keyboard-accents-upper"); tapKeyboard("É");
    tapKeyboard("ABC"); tapKeyboard("Space");

    CHECK(!shell::key('X'));
    lv_group_send_data(static_cast<lv_group_t*>(lv_obj_get_group(name)),'X');
    CHECK(std::string(lv_textarea_get_text(name))=="Ab0@{}€…èÉ X");
    tapKeyboard(LV_SYMBOL_LEFT); tapKeyboard(LV_SYMBOL_BACKSPACE);
    CHECK(std::string(lv_textarea_get_text(name))=="Ab0@{}€…èÉX");
    toggleKeyboard(false); snap("22-keyboard-minified");
    CHECK(std::string(lv_textarea_get_text(name))=="Ab0@{}€…èÉX");

    toggleKeyboard(true); shell::openApp("rrc"); tick();
    CHECK(!findLabel(lv_scr_act(),LV_SYMBOL_KEYBOARD "  Hide keyboard " LV_SYMBOL_DOWN));
    snap("06-rrc");
    const std::string usbDestination="abcdef0123456789abcdef0123456789";
    shell::model().status.usb_session=2;tick();click("Serial");
    CHECK(backend.usbConfigStart());
    backend.feedUsb("JACCE-CONFIG/1\nrrc_hub=ABCDEF0123456789ABCDEF0123456789\n.\n");
    CHECK(shell::model().settings.rrc_hub.empty());
    CHECK(backend.usbConfigApply());
    CHECK(shell::model().rrc.hub==usbDestination);
    backend.rrcConnect("");tick();
    CHECK(shell::model().rrc.hub.empty());
    CHECK(shell::model().settings.rrc_hub==usbDestination);
    snap("rrc-usb");
    click("Connect by address");
    auto* address=findField(lv_scr_act(),"32 hex digits");CHECK(address);
    CHECK(std::string(lv_textarea_get_text(address))==usbDestination);
    snap("rrc-usb-address");
    click("Connect");
    CHECK(shell::model().rrc.hub==usbDestination);
    backend.rrcConnect("");backend.rrcSaveHub(usbDestination,false);tick();
    CHECK(shell::model().settings.rrc_hub.empty());
    click("Connect by address");
    fill("1234");
    click("Connect");
    CHECK(shell::model().rrc.hub.empty());
    fill("0123456789abcdef0123456789abcdef");
    click("Connect");
    CHECK(shell::model().rrc.hub=="0123456789abcdef0123456789abcdef");
    uint32_t conv=0;
    for (const auto& c : shell::model().conversations) if (c.kind==model::Kind::Lxmf) { conv=c.id; break; }
    CHECK(conv);
    shell::openConversation(conv); tick();
    auto* compose=findField(lv_scr_act(),"Message"); CHECK(compose);
    toggleKeyboard(true); tapKeyboard("h"); tapKeyboard("i"); tapKeyboard("Enter"); tapKeyboard("àé"); tapKeyboard("à");
    CHECK(std::string(lv_textarea_get_text(compose))=="hi\nà");
    snap("23-keyboard-message");
    singleSide(); tick();
    CHECK(!backend.lightingAwake());
    CHECK(!findLabel(lv_scr_act(),LV_SYMBOL_KEYBOARD "  Hide keyboard " LV_SYMBOL_DOWN));
    CHECK(!findType(lv_scr_act(),&lv_textarea_class));
    singleSide(); tick(); fill("528491"); shell::key(LV_KEY_ENTER); tick();
    CHECK(backend.lightingAwake());
    shell::openApp("settings");tick();click("Phone");click("Call recording");
    click("Mode");click("Manual");tick();snap("call-legal");click("Cancel");tick();
    CHECK(backend.testPolicy.mode==0);
    click("Mode");click("Manual");tick();click("I understand and accept");tick();
    CHECK(backend.testPolicy.mode==1&&backend.testPolicy.accepted);
    click("Audio quality");click("WAV · PCM");tick();CHECK(!backend.testPolicy.amr);
    click("Audio quality");click("AMR · Compact");tick();CHECK(backend.testPolicy.amr);
    snap("call-options");click("Mode");click("Disabled");tick();CHECK(!backend.testPolicy.mode);
    shell::openApp("phone"); tick();
    for (int i=0;i<30;++i) tick();
    snap("07-phone");
    {
        auto& m=shell::model();
        m.settings.radio_silence=false;m.settings.modem_power=true;
        m.status.modem=model::ModemState::Idle;
        fill("++39");shell::key(LV_KEY_ENTER);tick();
        CHECK(m.call.state==model::CallState::Idle);CHECK(findLabel(lv_layer_top(),"Invalid number"));
        fill("+39 000 000 1234");shell::key(LV_KEY_ENTER);tick();
        CHECK(m.call.state==model::CallState::Dialing && m.call.number=="+390000001234");
        for(int i=0;i<24;++i)tick();
        CHECK(m.call.state==model::CallState::Active);snap("call-active");
        CHECK(findLabel(lv_scr_act(),std::string(TR("VoLTE")) + " · " + TR("Unknown")));
        m.settings.mic=true;
        m.status.call_volte=1;
        click("Mute");CHECK(m.call.muted);click("Unmute");CHECK(!m.call.muted);
        CHECK(findLabel(lv_scr_act(),std::string(TR("VoLTE")) + " · " + TR("Yes")));
        m.status.call_volte=-1;
        click("Vol +");CHECK(m.call.volume==4);
        CHECK(!findLabel(lv_scr_act(),"Record"));
        shell::key('r');tick();CHECK(backend.utilityStatus(2)==0);
        backend.testRecorder.supported=true;backend.testRecorder.leg=41;
        m.status.storage_ok=true;tick();CHECK(!findLabel(lv_scr_act(),"Record"));
        backend.testPolicy.mode=1;backend.testPolicy.accepted=true;
        shell::key('r');tick();CHECK(backend.utilityStatus(2)==0);
        click("Confirm");tick();CHECK(backend.utilityStatus(2)==1);
        snap("call-recording");shell::key('p');tick();CHECK(backend.utilityStatus(2)==0);
        touchButton("Resume");tick();click("Confirm");tick();CHECK(backend.utilityStatus(2)==1);
        touchButton("Stop");tick();CHECK(backend.utilityStatus(2)==0);
        backend.testPolicy.mode=2;backend.testRecorder.leg=42;tick();
        CHECK(backend.utilityStatus(2)==0&&!findLabel(lv_layer_top(),"Confirm"));
        m.call.state=model::CallState::Idle;tick();
        m.call.state=model::CallState::Active;backend.testRecorder.leg=43;tick();
        CHECK(backend.utilityStatus(2)==0);click("Confirm");tick();CHECK(backend.utilityStatus(2)==1);
        shell::key('9');tick();snap("call-dtmf");
        touchButton(LV_SYMBOL_CLOSE " Hang up");CHECK(m.call.state==model::CallState::Idle);
        CHECK(backend.utilityStatus(2)==0);backend.testPolicy={};backend.testRecorder={};
        shell::openApp("sms");tick();click("+ New");
        fill("++39");shell::key(LV_KEY_ENTER);tick();CHECK(findLabel(lv_layer_top(),"Invalid number"));
        fill("+39 000 000 1234");shell::key(LV_KEY_ENTER);tick();
        CHECK(findField(lv_scr_act(),"SMS"));
        const auto id=backend.openConversation(model::Kind::Sms,"+390000001234","test");
        auto* cv=m.conversation(id);CHECK(cv && cv->messages.empty());
        m.settings.setLteMode(model::LteMode::Data);shell::settingsChanged();tick();
        fill("Bench SMS");shell::key(LV_KEY_ENTER);tick();
        CHECK(cv->messages.empty() && findLabel(lv_layer_top(),"SMS not sent"));
        CHECK(std::string(lv_textarea_get_text(findField(lv_scr_act(),"SMS")))=="Bench SMS");
        m.settings.setLteMode(model::LteMode::Voice);shell::settingsChanged();tick();
        m.status.modem=model::ModemState::Registering;
        fill("Bench SMS");shell::key(LV_KEY_ENTER);tick();
        CHECK(cv->messages.empty());
        CHECK(std::string(lv_textarea_get_text(findField(lv_scr_act(),"SMS")))=="Bench SMS");
        m.status.modem=model::ModemState::Idle;backend.rejectSms=true;
        shell::key(LV_KEY_ENTER);tick();
        CHECK(cv->messages.empty());
        CHECK(std::string(lv_textarea_get_text(findField(lv_scr_act(),"SMS")))=="Bench SMS");
        backend.rejectSms=false;shell::key(LV_KEY_ENTER);tick();
        CHECK(cv->messages.size()==1 && cv->messages.front().state==model::Delivery::Sending);
        for(int i=0;i<10;++i)tick();
        CHECK(cv->messages.front().state==model::Delivery::Sent);
        fill(std::string(153,'^').c_str());shell::key(LV_KEY_ENTER);tick();
        CHECK(w::modalOpen());click("Cancel");CHECK(cv->messages.size()==1);
        fill("fail");shell::key(LV_KEY_ENTER);tick();for(int i=0;i<10;++i)tick();
        CHECK(cv->messages.size()==2 && cv->messages.back().state==model::Delivery::Failed);
        CHECK(cv->messages.back().sms_error=="CMGS: CMS 330");
        CHECK(findLabel(lv_layer_top(),"CMGS: CMS 330"));
        m.status.sms_error="CMS 500";
        CHECK(hasLabelText(lv_scr_act(),"CMGS: CMS 330"));snap("sms-rejected");
        shell::openApp("contacts"); tick(); if(!findLabel(lv_scr_act(),"+ Add")){shell::back();tick();} click("+ Add");
        shell::openApp("phone");tick();
        fill("");tick();
        auto* directory=findLabel(lv_scr_act(),"Contacts");
        auto* callText=findLabel(lv_scr_act(),LV_SYMBOL_CALL " Call");
        CHECK(directory && callText);
        CHECK(lv_obj_get_style_text_font(directory,0)->line_height<lv_obj_get_style_text_font(callText,0)->line_height);
        CHECK(lv_obj_get_width(directory)<=lv_obj_get_width(lv_obj_get_parent(directory)));
        click("Contacts");CHECK(findLabel(lv_scr_act(),"+ Add"));
        shell::openApp("phone");tick();
        m.call_log.push_back({"00390000001234","",model::CallDir::Incoming,shell::now(),10,true});
        const auto addAction=std::string(TR("+ Add")).substr(2);
        fill("+39 000 000 1234");tick();snap("phone-add");click(addAction);
        auto* phoneField=findField(lv_scr_act(),"+39 ...");
        CHECK(phoneField && std::string(lv_textarea_get_text(phoneField))=="+39 000 000 1234");
        fillField("Name", "Bench mobile");click("Save");
        shell::openApp("phone");tick();
        fill("");tick();click(m.missedCalls()?std::string(TR("Recent"))+" "+std::to_string(m.missedCalls()):"Recent");CHECK(findLabel(lv_scr_act(),"Bench mobile"));
        shell::back();tick();m.call_log.pop_back();
        m.contacts.push_back({987654, "Local test", "+39 02 12345678", ""});
        fill("0212345678");tick();CHECK(findLabel(lv_scr_act(),"Local test"));
        fill("212345678");tick();CHECK(findLabel(lv_scr_act(),addAction));
        m.contacts.back().phone="0212345678";
        fill("+390212345678");tick();CHECK(findLabel(lv_scr_act(),"Local test"));
        fill("00390212345678");tick();CHECK(findLabel(lv_scr_act(),"Local test"));
        m.contacts.pop_back();
        fill("000000123");tick();CHECK(findLabel(lv_scr_act(),addAction));
        fill("00390000001234");tick();CHECK(findLabel(lv_scr_act(),"Bench mobile"));
        fill("003900000012345");tick();CHECK(findLabel(lv_scr_act(),addAction));
        CHECK(!findLabel(lv_scr_act(),"Bench mobile"));
        lv_textarea_del_char(findField(lv_scr_act(),"Number"));tick();
        CHECK(findLabel(lv_scr_act(),"Bench mobile"));
        auto* callButton=lv_obj_get_parent(findLabel(lv_scr_act(),LV_SYMBOL_CALL " Call"));
        auto* editButton=lv_obj_get_parent(findLabel(lv_scr_act(),"Edit"));
        CHECK(lv_obj_get_width(callButton)==150 && lv_obj_get_width(editButton)>50);
        CHECK(lv_obj_get_y(callButton)==lv_obj_get_y(editButton));
        click("Edit");
        CHECK(findLabel(lv_scr_act(),"+390000001234"));
        click(LV_SYMBOL_CALL " Call");
        CHECK(m.call.state==model::CallState::Dialing && m.call.number=="+390000001234");
        backend.hangUp();tick();click("SMS");
        CHECK(findField(lv_scr_act(),"SMS") && hasLabelText(lv_scr_act(),"CMGS: CMS 330"));
        fill("Contact SMS");shell::key(LV_KEY_ENTER);tick();
        for(int i=0;i<10;++i)tick();
        CHECK(m.conversation(id)->messages.size()==3 && m.conversation(id)->messages.back().state==model::Delivery::Sent);
        const auto sender=backend.openConversation(model::Kind::Sms,"Bench","Bench");
        m.conversation(sender)->sms_sender_id=true;
        shell::openConversation(sender);tick();CHECK(!findField(lv_scr_act(),"SMS"));
        CHECK(findLabel(lv_scr_act(),"Sender ID only. Replies are unavailable."));
    }
    settingsRoot();
     click("Security & privacy");click("Screen lock"); click("Change passcode");
    fillField("Current code","528491");
    fillField("New code (6+)","392581");
    fillField("Repeat new code","392581");
    click("Save");
    CHECK(backend.unlock("392581"));
    CHECK(!backend.unlock("528491"));
    shell::lock(); tick();
    shell::key(LV_KEY_ENTER); tick();
    fill("392581"); shell::key(LV_KEY_ENTER); tick();
    CHECK(!findType(lv_scr_act(),&lv_textarea_class));

    shell::model().settings.frontlight=0;
    shell::model().settings.kbd_backlight=false;
    singleSide(); tick();
    CHECK(!backend.lightingAwake());
    singleSide(); tick();
    CHECK(backend.lightingAwake() && backend.effectiveFrontlight()==0 && !backend.effectiveKeyboardLight());
    fill("392581"); shell::key(LV_KEY_ENTER); tick();
    CHECK(!findType(lv_scr_act(),&lv_textarea_class));
    CHECK(shell::model().settings.frontlight==0 && !shell::model().settings.kbd_backlight);

    shell::userInput();
    for(int i=0;i<4;++i){shell::sideButton();tick();CHECK(!findLabel(lv_scr_act(),"Call 112"));}
    shell::sideButton();tick();CHECK(findLabel(lv_scr_act(),"Call 112"));
    CHECK(backend.lightingAwake());CHECK(!findType(lv_scr_act(),&lv_textarea_class));
    snap("43-emergency-sliders");
    auto trackArea=[](const char* title){auto* l=findLabel(lv_scr_act(),title);CHECK(l);lv_area_t a{};lv_obj_get_coords(lv_obj_get_parent(l),&a);CHECK(a.x1>=0&&a.x2<240&&a.y1>=0&&a.y2<320);return a;};
    auto slide=[&](const char* title,bool full){
        const auto a=trackArea(title);int y=(a.y1+a.y2)/2;
        touchPt={lv_coord_t(a.x1+25),lv_coord_t(y)};touchDown=true;tick();
        touchPt={lv_coord_t((a.x1+a.x2)/2),lv_coord_t(y)};tick();
        if(full){touchPt={lv_coord_t(a.x2-10),lv_coord_t(y)};tick();}
        touchDown=false;tick();
    };
    const auto a=trackArea("Call 112");
    tapPoint(a.x2-10,(a.y1+a.y2)/2);CHECK(shell::model().call.state==model::CallState::Idle);
    slide("Call 112",false);CHECK(shell::model().call.state==model::CallState::Idle);
    slide("Call emergency contact",true);CHECK(shell::model().call.number=="+390000000001");
    backend.hangUp();tick();CHECK(findLabel(lv_scr_act(),"Unlock"));
    for(int i=0;i<5;++i){shell::sideButton();tick();}
    CHECK(findLabel(lv_scr_act(),"Power off"));
    slide("Call 112",true);CHECK(shell::model().call.number=="112");
    backend.hangUp();tick();CHECK(findLabel(lv_scr_act(),"Unlock"));
    for(int i=0;i<5;++i){shell::sideButton();tick();}
    CHECK(findLabel(lv_scr_act(),"Power off"));click("Cancel");
    CHECK(findLabel(lv_scr_act(),"Unlock"));CHECK(!backend.lightingAwake());

    CHECK(findLabel(lv_scr_act(),"Sleep"));snap("45-lock-sleep");
    click("Sleep");CHECK(!findLabel(lv_scr_act(),"Unlock"));CHECK(!backend.lightingAwake());CHECK(findType(lv_scr_act(),&lv_img_class));CHECK(findLabel(lv_scr_act(),std::string("jacceOS")+TR(" is asleep")));snap("46-sleep");
    {jacce::alarm::Entry alarm;alarm.used=alarm.enabled=1;alarm.hour=7;CHECK(backend.saveAlarm(0,alarm));backend.alarmBook.entries[0].next=backend.now()-1;tick();CHECK(findLabel(lv_scr_act(),"Stop"));CHECK(backend.lightingAwake());shell::key('x');tick();CHECK(backend.alarmBook.ring());click("Stop");CHECK(findLabel(lv_scr_act(),"Unlock"));CHECK(!backend.lightingAwake());CHECK(backend.eraseAlarm(0));click("Sleep");}
    for(int i=0;i<10;++i)tick();
    backend.mockMotion(false);tick();CHECK(findLabel(lv_scr_act(),"Unlock"));
    click("Sleep");tapPoint(220,180);CHECK(findLabel(lv_scr_act(),"Unlock"));

    shell::model().settings.fall_detection=true; shell::settingsChanged(); tick();
    backend.mockMotion(true);tick();CHECK(findLabel(lv_scr_act(),"Cancel SOS"));snap("47-fall-sos");
    slide("Cancel SOS",false);CHECK(findLabel(lv_scr_act(),"Cancel SOS"));
    slide("Cancel SOS",true);CHECK(backend.fallAlerts()==0);CHECK(findLabel(lv_scr_act(),"Unlock"));
    click("Sleep");backend.mockMotion(true);tick();CHECK(findLabel(lv_scr_act(),"Cancel SOS"));
    for(int i=0;i<51;++i)tick();CHECK(backend.fallAlerts()==1);CHECK(findLabel(lv_scr_act(),"Unlock"));
    for(int i=0;i<30;++i)tick();CHECK(backend.fallAlerts()==1);

    shell::model().status.modem=model::ModemState::Idle;
    click("Sleep");CHECK(backend.inject("call",""));tick();
    CHECK(shell::model().call.state==model::CallState::Incoming);
    CHECK(backend.alertActive());CHECK(backend.lightingAwake());
    CHECK(findLabel(lv_scr_act(),"Incoming call"));CHECK(findLabel(lv_scr_act(),"Voicemail"));
    CHECK(findLabel(lv_scr_act(),"+39 000 000 0001"));
    snap("66-incoming-locked");
    shell::key(LV_KEY_ENTER);tick();
    CHECK(!backend.alertActive());CHECK(shell::model().call.state==model::CallState::Incoming);
    click("Voicemail");CHECK(findLabel(lv_layer_top(),"Continue"));click("Continue");tick();
    CHECK(shell::model().call.state==model::CallState::Idle);CHECK(findLabel(lv_scr_act(),"Unlock"));
    click("Sleep");CHECK(backend.inject("call",""));tick();
    touchButton(LV_SYMBOL_CALL " Answer");CHECK(shell::model().call.state==model::CallState::Active);
    CHECK(!backend.alertActive());touchButton(LV_SYMBOL_CLOSE " Hang up");
    CHECK(shell::model().call.state==model::CallState::Idle);CHECK(findLabel(lv_scr_act(),"Unlock"));

    singleSide();tick();fill("392581");shell::key(LV_KEY_ENTER);tick();
    CHECK(findLabel(lv_scr_act(),"Games"));CHECK(findLabel(lv_scr_act(),"Tools"));snap("48-eight-apps");
    click("Games");CHECK(findLabel(lv_scr_act(),"Trail"));snap("49-games");
    {jacce::games::HighScores scores;for(unsigned i=1;i<=10;i++)CHECK(scores.insert(i*100,"XYZ"));CHECK(backend.saveHighScores(0,scores));}
    click("Trail");tick();CHECK(findLabel(lv_scr_act(),"High scores"));CHECK(findLabel(lv_scr_act(),"10"));CHECK(findLabel(lv_scr_act(),"1000"));snap("62-high-scores");click("New");tick();snap("50-trail");shell::key('w');for(int i=0;i<6;++i)tick();
    shell::touchKey(shell::TouchKey::Left);tick();CHECK(findLabel(lv_scr_act(),"Exit game?"));snap("64-game-confirm");
    shell::key(LV_KEY_ENTER);tick();CHECK(!findLabel(lv_scr_act(),"Exit game?"));
    shell::touchKey(shell::TouchKey::Left);tick();CHECK(findLabel(lv_scr_act(),"Exit game?"));shell::touchKey(shell::TouchKey::Left);tick();CHECK(!findLabel(lv_scr_act(),"Exit game?"));
    shell::back();tick();click("Exit");
    click("Rebound");tick();CHECK(findLabel(lv_scr_act(),"High scores"));click("New");tick();shell::key('w');shell::key('a');tick();snap("51-rebound");shell::back();tick();click("Exit");
    click("Stack");tick();CHECK(findLabel(lv_scr_act(),"High scores"));click("New");tick();shell::key('p');shell::key('w');tick();snap("52-stack");shell::back();tick();click("Exit");
    {auto scores=backend.highScores(2);CHECK(scores.insert(5000,"---"));CHECK(backend.saveHighScores(2,scores));}
    click("Stack");CHECK(findLabel(lv_scr_act(),"5000"));click("New");CHECK(findLabel(lv_scr_act(),"New high score"));fill("ABC");click("Save");CHECK(findLabel(lv_scr_act(),"ABC"));CHECK(backend.highScores(2).pending()<0);snap("63-high-score-saved");
    shell::back();tick();shell::back();tick();click("Utilities");click("Steps");snap("53-steps");CHECK(findLabel(lv_scr_act(),"1243"));
    click("Step goal"); click("Help"); CHECK(w::helpOpen());
    shell::key(LV_KEY_ENTER); tick();
    CHECK(!w::helpOpen() && w::modalOpen()); click("Cancel");
    click("Stop counting");
    CHECK(!backend.savedSettings().step_counter && findLabel(lv_scr_act(),"Counting disabled"));
    CHECK(findLabel(lv_scr_act(),"1243"));
    snap("steps-stopped");
    click("Advanced"); click("Motion wake");
    CHECK(backend.savedSettings().fall_detection && shell::model().motion.available);
    click("Detect falls");
    CHECK(!shell::model().motion.available);
    click("Motion wake");
    shell::back(); tick();
    click("Start counting");
    CHECK(backend.savedSettings().step_counter && findLabel(lv_scr_act(),"1243"));
    singleSide();tick();CHECK(findLabel(lv_scr_act(),"Unlock"));
    for(int i=0;i<5;++i){shell::sideButton();tick();}
    slide("Power off",false);CHECK(findLabel(lv_scr_act(),"Power off"));
    {auto a=trackArea("Power off");int y=(a.y1+a.y2)/2;
      shell::pointerSample(a.x2-10,y,true);shell::pointerSample(a.x2-10,y,false);tick();CHECK(!backend.mockPowerOff());
      shell::pointerSample(a.x1+25,y,true);shell::pointerSample(a.x2-10,y,true);shell::pointerSample(0,0,false);tick();}CHECK(backend.mockPowerOff());CHECK(findLabel(lv_scr_act(),std::string("jacceOS")+TR(" is off")));snap("56-power-off");

    setenv("TZ", clock::zones[0].posix, 1); tzset();
    int64_t epoch=0;
    CHECK(clock::parseLocal("2028-02-29 12:00",epoch));
    CHECK(!clock::parseLocal("2027-02-29 12:00",epoch));
    CHECK(!clock::parseLocal("2026-03-29 02:30",epoch));
    CHECK(!clock::parseLocal("2026-10-25 02:30",epoch));
    CHECK(!clock::parseLocal("2026-12-16 24:00",epoch));
    CHECK(!clock::parseLocal("2026-12-16 12:60",epoch));
    shell::stop();
    shell::start(backend,nullptr,{},options);tick();
    CHECK(i18n::current()==config.language);
    CHECK(shell::model().settings.language==config.language);
    shell::stop();
    checkLteAndGravity(config);
    checkLockPopups(config);
    FakeBackend::Config slowConfig; slowConfig.pin="392581"; slowConfig.auth_delay_ms=120000;
    FakeBackend slow(slowConfig,{});
    options.auto_lock=true;
    shell::start(slow,nullptr,{},options); tick();
    shell::model().settings.auto_lock_s=30;
    singleSide(); tick(); CHECK(slow.lightingAwake());
    fill("392581"); shell::key(LV_KEY_ENTER); tick();
    CHECK(findLabel(lv_scr_act(),"Checking code… The first unlock after restart may take a few seconds."));
    snap("12-checking");
    for(int i=0;i<590;++i) tick();
    CHECK(findLabel(lv_scr_act(),"Checking code… The first unlock after restart may take a few seconds."));
    for(int i=0;i<20;++i) tick();
    CHECK(findLabel(lv_scr_act(),"Settings"));
    for(int i=0;i<100;++i) tick();
    CHECK(findLabel(lv_scr_act(),"Settings"));
    for(int i=0;i<70;++i) tick();
    CHECK(!findLabel(lv_scr_act(),"Settings"));
    CHECK(!slow.lightingAwake());
    singleSide(); tick(); CHECK(slow.lightingAwake());
    fill("392581"); shell::key(LV_KEY_ENTER); tick();
    CHECK(findLabel(lv_scr_act(),"Checking code… The first unlock after restart may take a few seconds."));
    singleSide(); tick();
    CHECK(!slow.lightingAwake());CHECK(!findLabel(lv_scr_act(),"Checking code..."));
    for(int i=0;i<610;++i) tick();
    CHECK(!findLabel(lv_scr_act(),"Settings"));
    CHECK(!slow.lightingAwake());
    std::puts("UI flow, keyboard touch pages, lighting, calendar and delayed-auth regression checks passed");
    return 0;
}
