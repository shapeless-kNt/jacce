#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace jacce::power {

struct PowerState {
    bool standby = false, ble = false;
    uint32_t ri = 0;
    uint8_t profile = 1;
    bool usb = false;
    bool lora = false;
    uint8_t modem = 0;
    uint8_t data = 0;
    bool hub = false;
    uint8_t wifi = 0;
    bool gnss = false;
    uint8_t front = 0;
    bool kbd_light = false;
    bool silence = false;
    uint16_t cpu_mhz = 0;
    bool modem_sleep = false;
    bool sd = false;
    bool rrc = false;

    uint16_t rails = 0;

    bool operator==(const PowerState& o) const {
        return profile == o.profile && standby == o.standby && ble == o.ble && ri == o.ri && usb == o.usb && lora == o.lora && modem == o.modem && data == o.data && hub == o.hub &&
               wifi == o.wifi && gnss == o.gnss && front == o.front && kbd_light == o.kbd_light &&
               silence == o.silence && cpu_mhz == o.cpu_mhz && modem_sleep == o.modem_sleep && sd == o.sd &&
               rrc == o.rrc && rails == o.rails;
    }
    bool operator!=(const PowerState& o) const { return !(*this == o); }
};

struct PowerSample {
    uint16_t mv = 0;
    int16_t ma_mean = 0;
    int16_t ma_min = 0;
    int16_t ma_max = 0;
    uint16_t readings = 0;
    int16_t avg_ma = 0;
    uint16_t rem_mah = 0;
    uint8_t soc = 0;
    int16_t temp_dc = 0;
    uint16_t epd = 0;
    uint16_t awake = 0;

    uint8_t sleep_pct = 0;
};

constexpr const char* kPowerHeader =
    "up_s,utc,why,mv,ma_mean,ma_min,ma_max,n,avg_ma,rem_mah,soc,temp_dc,epd,usb,lora,modem,data,hub,wifi,gnss,front,"
    "kbd_light,silence,cpu_mhz,modem_sleep,sd,rrc,rails,awake,sleep_pct,standby,ble,ri,profile";

inline size_t formatPowerRow(char* out, size_t cap, uint32_t up_s, int64_t utc, char why, const PowerSample& b,
                             const PowerState& s) {
    const int n = std::snprintf(out, cap, "%lu,%lld,%c,%u,%d,%d,%d,%u,%d,%u,%u,%d,%u,%d,%d,%u,%u,%d,%u,%d,%u,%d,%d,%u,%d,%d,%d,%04x,%02x,%u,%d,%d,%lu,%u",
                                (unsigned long)up_s, (long long)utc, why, unsigned(b.mv), int(b.ma_mean),
                                int(b.ma_min), int(b.ma_max), unsigned(b.readings), int(b.avg_ma), unsigned(b.rem_mah),
                                unsigned(b.soc), int(b.temp_dc), unsigned(b.epd), int(s.usb), int(s.lora),
                                unsigned(s.modem), unsigned(s.data), int(s.hub), unsigned(s.wifi), int(s.gnss),
                                unsigned(s.front), int(s.kbd_light), int(s.silence), unsigned(s.cpu_mhz),
                                int(s.modem_sleep), int(s.sd), int(s.rrc), unsigned(s.rails), unsigned(b.awake),
                                unsigned(b.sleep_pct), int(s.standby), int(s.ble), (unsigned long)s.ri, unsigned(s.profile));
    return n > 0 && size_t(n) < cap ? size_t(n) : 0;
}

class CurrentStats {
public:
    void add(int16_t ma) {
        if (!n_ || ma < min_) min_ = ma;
        if (!n_ || ma > max_) max_ = ma;
        sum_ += ma;
        ++n_;
    }
    void fill(PowerSample& s) const {
        s.readings = n_ > 0xFFFF ? 0xFFFF : uint16_t(n_);
        s.ma_mean = n_ ? int16_t(sum_ >= 0 ? (sum_ + int32_t(n_) / 2) / int32_t(n_) : (sum_ - int32_t(n_) / 2) / int32_t(n_)) : 0;
        s.ma_min = n_ ? min_ : 0;
        s.ma_max = n_ ? max_ : 0;
    }
    void reset() { *this = CurrentStats{}; }

private:
    int32_t sum_ = 0;
    uint32_t n_ = 0;
    int16_t min_ = 0, max_ = 0;
};

}
