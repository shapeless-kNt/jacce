#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <atomic>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <mbedtls/sha256.h>
#include "config/BoardConfig.h"
#include "hal/FuelGauge.h"
#include "hal/Xl9555.h"
#include "modem/BasebandSession.h"
#include "BasebandOta.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

int jacceUsbStatus(bool diag);

namespace jacce::fw::baseband {
// One-shot RTC flag is consumed before any modem initialization. No service
// entry through USB, external reset, watchdog, power-up or firmware update.
static RTC_NOINIT_ATTR volatile uint32_t ticket[2];
constexpr uint32_t magic = 0x7acceb07u;
constexpr uint32_t otaMagic = 0x7acceb10u;
static RTC_NOINIT_ATTR char manifestPin[64];
static bool fromCard = false;
inline void arm() {
    const auto pin = ota::takePin();
    const auto mode = pin.size()==sizeof manifestPin ? otaMagic : magic;
    if (mode == otaMagic) memcpy(manifestPin,pin.data(),sizeof manifestPin);
    ticket[0] = mode;
    ticket[1] = ~mode;
}
inline bool consume() {
    const uint32_t mode = ticket[0];
    bool start = esp_reset_reason() == ESP_RST_SW && (mode == magic || mode == otaMagic) && ticket[1] == ~mode;
    fromCard = start && mode == otaMagic;
    ticket[0] = 0; ticket[1] = 0;
    return start;
}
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
    // Do not change the XL9555 outputs or probe the modem during recovery.
    Serial.println("[LFOTA] hold power 20 min");
    for (unsigned i=0;i<1200;++i) delay(1000);
    if (!marker(false)) Serial.println("[LFOTA] persistent hold");
}
static std::atomic<bool> badUart{false};

class Device {
    using Upload = modem::package::Upload;
    bool (*pump_)();
    lv_obj_t* label_;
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
        pinMode(BOOT_BUTTON, INPUT_PULLUP);
    }
    bool show(const std::string& msg) {
        lv_label_set_text(label_,msg.c_str());
        lv_obj_center(label_);
        lv_obj_update_layout(label_);
        lv_refr_now(nullptr);
        return pump_() && lv_obj_get_height(label_) <= 310;
    }
    uint32_t now() { return millis(); }
    void pause(uint32_t ms) { delay(ms); }
    int read() { return Serial1.read(); }
    int hostRead() { return Serial.read(); }
    void reply(const std::string& msg) { Serial.printf("JACCE7 %s\n",msg.c_str()); }
    void progress(size_t bytes) { reply("PROGRESS " + std::to_string(bytes)); }
    bool write(const uint8_t* d, size_t n) {
        if (badUart.load() || Serial1.write(d,n) != n) return false;
        Serial1.flush(true); // wait for TX, never discard an early RX result
        return !badUart.load();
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
        return !badUart.load() && powerOk_;
    }
    bool lock() { return locked = marker(true); }
    bool unlock() {
        if (!marker(false)) return false;
        locked = false;
        return true;
    }
    uint8_t* allocate(size_t n) {
        // Single allocation, reclaimed by the mandatory ESP restart.
        return static_cast<uint8_t*>(heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    std::string hash(const uint8_t* bytes, size_t size) {
        uint8_t digest[32];
        if (mbedtls_sha256(bytes,size,digest,0)) return {};
        const char* hex="0123456789abcdef";
        std::string out;
        out.reserve(64);
        for (auto v : digest) { out += hex[v>>4]; out += hex[v&15]; }
        return out;
    }
    bool confirm(const Upload& u) {
        std::string msg = "A7682E / LFOTA\n" + u.target + "\nSHA-256\n";
        for (size_t i=0;i<u.sha.size();i+=16) msg += u.sha.substr(i,16) + "\n";
        msg += TR("Verify hash. Hold BOOT 3 s.");
        if (!show(msg)) return false;
        const auto start = now();
        bool released = false;
        uint32_t up = start;
        while (now()-start < 90000) {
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
    Serial1.setRxBufferSize(8192);
    Serial1.begin(MODEM_BAUD,SERIAL_8N1,MODEM_UART_RX,MODEM_UART_TX);
    Serial1.onReceiveError([](hardwareSerial_error_t e){ if (e!=UART_NO_ERROR) badUart.store(true); });
    pinMode(MODEM_DTR, OUTPUT);
    digitalWrite(MODEM_DTR, LOW);
    if (!io.set(XL9555_MODEM_PWRKEY,false) || !io.set(XL9555_MODEM_EN,true)) return false;
    delay(1500);
    Identity probe;
    if (query(d,Query::Probe,probe)) return true;
    delay(300);
    if (query(d,Query::Probe,probe)) return true;
    if (!io.set(XL9555_MODEM_PWRKEY,true)) return false;
    delay(50);
    if (!io.set(XL9555_MODEM_PWRKEY,false)) return false;
    for (unsigned i=0;i<25 && d.ok();++i) {
        delay(500);
        if (query(d,Query::Probe,probe)) { delay(1000); return true; }
    }
    return false;
}

inline void run(hal::Xl9555& io, bool (*pump)()) {
    Device d(pump);
    const bool screen = fromCard ? d.show("jacceOS / LFOTA\nA7682E\nSD / SHA-256") :
                        d.show(std::string("jacceOS / Baseband USB\nA7682E\n\n") +
                               TR("Start jacce-baseband.py on the PC."));
    const bool ready = screen && boot(d,io);
    const char* error = "startup";
    if (ready && fromCard) {
        ota::Staged stage{std::string(manifestPin,sizeof manifestPin)};
        error = modem::maintenance::stagedSession(d,stage);
    } else if (ready) error = modem::maintenance::session(d);
    if (error) {
        d.reply(std::string("ERROR ") + error);
        d.show(std::string("LFOTA / ") + error + "\n\n" + (d.locked ?
            TR("Keep power connected. Wait 20 minutes.") : TR("Restarting")));
    }
    if (d.locked) {
        // Includes unconfirmed reboot and all interrupted binary transfers.
        protect(true);
    } else if (ready) {
        if (!error) d.show(fromCard ? std::string("LFOTA OK\n") + TR("Restarting") : TR("Restarting"));
        Serial1.print("AT+CPOF\r");
        Serial1.flush(true);
        delay(4500);
    } else delay(3000);
    Serial.flush();
    esp_restart();
}
} // namespace jacce::fw::baseband
