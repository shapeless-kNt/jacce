#pragma once
#include <cstdint>

namespace jacce::power {
enum class SleepHold : uint8_t {
    Boot, Usb, Modem, Gnss, Panel, Light, Audio, Wifi, Game, Bluetooth, Alert, Utility, Ssh, Irc, Irc2, Count
};
inline constexpr unsigned holdCount = unsigned(SleepHold::Count);
static_assert(holdCount <= 16);

// Only the UI timeout changes. This never grants permission to suspend.
constexpr bool uiCanBatch(uint16_t holds, bool locked, bool parked) {
    return !holds || (locked && parked && holds == (1u << unsigned(SleepHold::Modem)));
}
inline constexpr const char* holdNames[] = {
    "boot", "usb", "modem", "gnss", "panel", "light", "audio", "wifi", "game", "ble", "alert", "utility", "ssh", "irc", "irc2"
};
static_assert(sizeof holdNames / sizeof *holdNames == holdCount);

// Milliseconds requested by the application, excluding other system locks.
// The final entry is the union. Individual requests may overlap.
struct HoldTimes {
    uint32_t ms[holdCount + 1]{};
    void difference(const HoldTimes& end, const HoldTimes& start) {
        for (unsigned i=0; i<=holdCount; ++i) ms[i] = end.ms[i] - start.ms[i];
    }
};

// Serialized by the PM task-side mutex. Subtract on entry, add on exit.
// Unsigned deltas remain valid across millis() wrap for each report.
struct HoldClock {
    HoldTimes elapsed;
    uint16_t mask = 0;
    void change(unsigned i, bool on, uint32_t now) {
        if (i >= holdCount) return;
        const uint16_t bit = uint16_t(1u << i);
        if (bool(mask & bit) == on) return;
        const bool active = mask != 0;
        mask ^= bit;
        const uint32_t delta = on ? 0u - now : now;
        elapsed.ms[i] += delta;
        if (active != bool(mask)) elapsed.ms[holdCount] += delta;
    }
    HoldTimes snapshot(uint32_t now) const {
        auto result = elapsed;
        if (mask) {
            for (unsigned i=0; i<holdCount; ++i)
                if (mask & (1u << i)) result.ms[i] += now;
            result.ms[holdCount] += now;
        }
        return result;
    }
};
}
