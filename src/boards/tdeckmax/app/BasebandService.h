#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "Telephony.h"
#include "usbnet/SerialSession.h"
#include <esp_heap_caps.h>
#include "config/BoardConfig.h"
#include "hal/FuelGauge.h"
#include "hal/Xl9555.h"
#include "modem/BasebandSession.h"
#include "BasebandOta.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

int jacceUsbStatus(bool diag);
bool jacceServiceLink();

namespace jacce::fw::baseband {
inline bool marker(bool busy) {
    Preferences prefs;
    if (!prefs.begin("jacce_bb",false)) return false;
    bool ok = prefs.putBool("busy",busy) == 1 && prefs.getBool("busy",!busy) == busy;
    prefs.end();
    return ok;
}
inline void protect(bool force = false) {
    Preferences prefs;
    bool busy = force;
    if (prefs.begin("jacce_bb",true)) {
        busy = busy || prefs.getBool("busy",false);
        prefs.end();
    }
    if (!busy) return;
    if (!force) usbserial::session.stop(usbserial::retained);
    // Do not change the XL9555 outputs or probe the modem during recovery.
    Serial.println("[LFOTA] hold power 20 min");
    const uint32_t start=millis();
    while (millis()-start<1200000u) {
        if (force) jacceServiceLink();
        delay(force ? 100 : 1000);
    }
    if (!force && !marker(false)) Serial.println("[LFOTA] persistent hold");
}


class Device {
    using Upload = modem::package::Upload;
    using Pages = modem::package::Pages;
    bool (*pump_)();
    lv_obj_t* previous_ = lv_scr_act();
    lv_obj_t* label_;
    Pages payload_;
    uint32_t lastCheck_ = 0;
    bool powerOk_ = true;
public:
    bool locked = false;
    explicit Device(bool (*pump)()) : pump_(pump) {
        auto* scr = ui::theme::createScreen();
        lv_scr_load(scr);
        label_ = lv_label_create(scr);
        lv_obj_set_width(label_,224);
        lv_obj_set_style_text_align(label_,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_set_style_text_font(label_,ui::theme::fontFor(2,ui::theme::FontRole::Small,0),0);
        lv_label_set_long_mode(label_,LV_LABEL_LONG_WRAP);
    }
    ~Device() {
        auto* screen = lv_obj_get_screen(label_);
        lv_scr_load(previous_);
        lv_obj_del(screen);
    }
    bool show(const std::string& msg) {
        lv_label_set_text(label_,msg.c_str());
        lv_obj_center(label_);
        lv_obj_update_layout(label_);
        lv_refr_now(nullptr);
        return pump_() && lv_obj_get_height(label_) <= 310;
    }
    uint32_t now() { return millis(); }
    void pause(uint32_t ms) {
        while (ms > 100) {
            delay(100);
            jacceServiceLink();
            ms -= 100;
        }
        delay(ms);
        jacceServiceLink();
    }
    void rebooting(bool on) { phone::modemResetWindow(on); }
    int read() { return Serial1.read(); }
    int hostRead() { return Serial.read(); }
    void reply(const std::string& msg) {
        Serial.printf("JACCE7 %s%s\n",msg.c_str(),msg.compare(0,5,"INFO ")==0 ? " LIVE" : "");
    }
    void progress(size_t bytes) { Serial.printf("JACCE7 PROGRESS %u\n",unsigned(bytes)); }
    bool write(const uint8_t* d, size_t n) {
        if (phone::modemUartFault() || Serial1.write(d,n) != n) return false;
        Serial1.flush(true); // wait for TX, never discard an early RX result
        return !phone::modemUartFault();
    }
    bool clean() {
        // Consume complete network notifications queued during the upload.
        // A boot, pending call, text payload or stale result fails closed.
        modem::fota::detail::Link<Device> pending(*this);
        return ok() && pending.idle();
    }
    bool power() {
        hal::GaugeReading r;
        return jacceUsbStatus(false)>0 && hal::FuelGauge{}.read(r) && r.present &&
               r.soc_pct>=60 && r.voltage_mv>=3800 && r.voltage_mv<=4400 &&
               r.temp_dc>=50 && r.temp_dc<=450;
    }
    bool ok() {
        // Once streaming, continue on a healthy battery through a USB loss.
        if (locked && now()-lastCheck_>=5000) {
            lastCheck_ = now();
            hal::GaugeReading r;
            if (hal::FuelGauge{}.read(r) && (!r.present || r.voltage_mv<3500 || r.temp_dc>500))
                powerOk_=false;
        }
        const bool present = jacceServiceLink();
        return !phone::modemUartFault() && powerOk_ && (locked || present);
    }
    bool lock() { locked = ok() && marker(true); return locked; }
    bool unlock() {
        if (!marker(false)) return false;
        locked = false;
        return true;
    }
    Pages* allocate(size_t n) {
        auto alloc=[](size_t size) { return heap_caps_malloc(size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); };
        return payload_.reserve(n,alloc,heap_caps_free) ? &payload_ : nullptr;
    }
    std::string hash(const Pages& data) { return ota::hashPages(data); }
    bool confirm(const Upload& u) {
        std::string msg(u.action);
        msg += " " + u.source.substr(0,u.source.size()==35 ? 10 : 7) + "\n";
        if (!u.approval.empty()) msg += u.approval + "\n";
        msg += u.target + "\nSHA-256\n";
        for (size_t i=0;i<u.sha.size();i+=16) msg += u.sha.substr(i,16) + "\n";
        msg += TR("Verify hash. Hold BOOT 3 s.");
        if (!show(msg)) return false;
        const auto start = now();
        bool released = false;
        uint32_t up = start;
        while (now()-start < 90000 && ok()) {
            if (digitalRead(BOOT_BUTTON) == HIGH) { released = true; up=now(); }
            else if (released && now()-up >= 3000)
                return show(TR("Updating modem. Keep USB connected."));
            pause(20);
        }
        return false;
    }
};

inline bool boot(Device& d, hal::Xl9555& io) {
    using namespace modem::maintenance;
    // The phone task has released the configured UART and confirmed EN low.
    // Keep both UART buffers and the USB endpoint in place.
    d.pause(2300);
    if (!d.ok()) return false;
    digitalWrite(MODEM_DTR, LOW);
    if (!io.set(XL9555_MODEM_PWRKEY,false) || !io.set(XL9555_MODEM_EN,true)) return false;
    d.pause(1500);
    Identity probe;
    if (query(d,Query::Probe,probe)) return true;
    d.pause(300);
    if (query(d,Query::Probe,probe)) return true;
    if (!io.set(XL9555_MODEM_PWRKEY,true)) return false;
    delay(50);
    if (!io.set(XL9555_MODEM_PWRKEY,false)) return false;
    for (unsigned i=0;i<25 && d.ok();++i) {
        d.pause(500);
        if (query(d,Query::Probe,probe)) { d.pause(1000); return true; }
    }
    return false;
}

inline void run(hal::Xl9555& io, bool (*pump)(), bool fromCard) {
    Device d(pump);
    ota::Staged stage{ota::takePin()};
    const bool screen = fromCard ? d.show("jacceOS / LFOTA\nA7682E\nSD / SHA-256") :
                        d.show(std::string("jacceOS / Baseband USB\nA7682E\n\n") +
                               TR("Start jacce-baseband.py on the PC."));
    const bool leased = screen && (!fromCard || stage.pin.size()==64) &&
                        jacceServiceLink() && phone::acquireModem(jacceServiceLink);
    const bool ready = leased && boot(d,io);
    if (leased) d.rebooting(false);
    const char* error = "startup";
    if (ready && fromCard) error = modem::maintenance::stagedSession(d,stage);
    else if (ready) error = modem::maintenance::session(d);
    if (error) {
        d.reply(std::string("ERROR ") + error);
        d.show(std::string("LFOTA / ") + error + "\n\n" + (d.locked ?
            TR("Keep power connected. Wait 20 minutes.") : TR("Restart modem")));
    }
    if (d.locked) {
        // Never feed ordinary AT commands into a possible binary stream.
        // Leave the UART isolated if the rail cannot be verified low.
        protect(true);
        bool safe = false;
        for (int attempt=0;attempt<5 && !safe;++attempt) {
            if (attempt) d.pause(500);
            safe=io.set(XL9555_MODEM_PWRKEY,false) && io.confirmModemOff(true);
        }
        if (!safe || !d.unlock()) {
            d.reply("ERROR isolated");
            d.show(std::string(TR("Compatible modem unavailable"))+"\n\n"+
                   TR("Restart the device before retrying."));
            d.pause(10000);
            return;
        }
        d.pause(2300);
        for (int n=Serial1.available();n>0;--n) Serial1.read();
    } else if (error) d.pause(2500);
    else if (fromCard) { d.show("LFOTA OK"); d.pause(2000); }
    // Normal startup probes AT on a powered rail before considering PWRKEY.
    // Keep a responsive module running after a read or a confirmed update.
    if (leased) phone::releaseModem();
    if (jacceServiceLink()) d.reply("CLOSED");
}
} // namespace jacce::fw::baseband
