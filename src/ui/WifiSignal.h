#pragma once

#include "Model.h"

namespace jacce::ui::wifiSignal {

// The station reports zero when there is no sample. Never turn a missing
// measurement into a full-strength signal, even while the IP is still valid.
constexpr bool valid(int rssi) { return rssi > -127 && rssi < 0; }

constexpr unsigned bars(int rssi) {
    return !valid(rssi) ? 0 : rssi >= -55 ? 4 : rssi >= -65 ? 3 :
           rssi >= -75 ? 2 : rssi >= -85 ? 1 : 0;
}

inline unsigned icon(const model::Status& st, bool blinkOff = false) {
    using State = model::WifiState;
    if (st.wifi == State::Off) return 0xe123;
    if (st.wifi == State::Connecting && blinkOff) return 0xe135;
    const unsigned level = st.wifi == State::Connected ? bars(st.wifi_rssi) : 0;
    return level == 4 ? 0xe122 : 0xe136 + level;
}

// Keep the existing 6 dB reporting filter for the numeric readout. A smaller
// change crossing a bar boundary must also be shown if it persists. Use the
// existing station polls so fluctuations never schedule extra display wakes.
class Filter {
public:
    void reset() { pending_ = -1; }

    bool changed(int previous, int sample, uint32_t now) {
        const int level = int(bars(sample));
        if (valid(previous) != valid(sample) || sample - previous >= 6 || previous - sample >= 6) {
            reset();
            return true;
        }
        if (level == int(bars(previous))) {
            reset();
        } else if (pending_ != level) {
            pending_ = level;
            since_ = now;
        } else if (uint32_t(now - since_) >= 1100u) {
            reset();
            return true;
        }
        return false;
    }

private:
    int pending_ = -1;
    uint32_t since_ = 0;
};

} // namespace jacce::ui::wifiSignal
