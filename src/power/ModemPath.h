#pragma once
#include <cstdint>

namespace jacce::power {
// Durations of the host's guarded DTR request. No claim about the
// modem's internal state. Subtract snapshots across locked intervals.
struct DtrTimes {
    uint32_t high = 0, after20 = 0;
    void difference(DtrTimes end, DtrTimes start) {
        high = end.high - start.high;
        after20 = end.after20 - start.after20;
    }
};
struct DtrClock {
    DtrTimes total;
    uint32_t since = 0;
    bool active = false;
    DtrTimes snapshot(uint32_t now) const {
        auto result = total;
        if (active) {
            const uint32_t span = now - since;
            result.high += span;
            if (span > 20000u) result.after20 += span - 20000u;
        }
        return result;
    }
    void change(bool on, uint32_t now) {
        if (on == active) return;
        total = snapshot(now);
        since = now;
        active = on;
    }
};
// Describes the configured transport, never an assertion of physical sleep.
enum class ModemPath : uint8_t { Unknown, Direct, Mux, NoRi, Unconfirmed, DtrFault };
constexpr const char* pathName(ModemPath path) {
    switch (path) {
        case ModemPath::Direct: return "UART + RI";
        case ModemPath::Mux: return "CMUX";
        case ModemPath::NoRi: return "RI --";
        case ModemPath::DtrFault: return "DTR --";
        case ModemPath::Unconfirmed: return "AT --";
        default: return "--";
    }
}
}
