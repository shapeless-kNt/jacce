#pragma once
#include <cstdint>

namespace jacce::model {
enum class EnergyProfile : uint8_t { Performance, Balanced, Maximum };
}

namespace jacce::power {
using model::EnergyProfile;

constexpr EnergyProfile profileFromStorage(uint8_t raw) {
    return raw <= uint8_t(EnergyProfile::Maximum) ? EnergyProfile(raw) : EnergyProfile::Balanced;
}

// Only change background scheduling. Radio choices and service subscriptions
// remain owned by the user, including on entry to and exit from standby.
struct EnergyPolicy {
    EnergyProfile profile;
    bool standby;

    constexpr bool batch() const { return standby; }
    constexpr bool maximum() const { return standby && profile == EnergyProfile::Maximum; }
    // IDF boosts the clock on work or a peripheral request. Divide the
    // 40 MHz crystal only at idle. Zero restores the normal active floor.
    constexpr uint16_t idleFloor(bool conserve, bool mobileIdle, bool transfer) const {
        if (!conserve || transfer) return 0;
        if (!mobileIdle) return maximum() ? 40 : 0;
        return maximum() ? 10 : batch() && !rapid() ? 20 : 40;
    }
    constexpr bool restModem(bool idlePage, bool transfer) const {
        return standby || (profile == EnergyProfile::Maximum && idlePage && !transfer);
    }
    constexpr uint16_t idleReceiveMs() const {
        return maximum() ? 250 : batch() && !rapid() ? 125 : 0;
    }
    // Change FIFO batching only. Never change the accelerometer sample
    // rate or the deadline used by the fall detector.
    constexpr uint32_t motionLatencyMs(bool wake, bool falls) const {
        return falls ? 200u : (wake && maximum() ? 500u : 250u);
    }
    // A user-selected short check wins over every profile. Invalid persisted
    // values also default to the short interval. RI always takes precedence.
    constexpr uint32_t lteCheckMs(uint8_t limit) const {
        if (!standby || !limit || limit > 2) return 3000u;
        if (profile == EnergyProfile::Performance) return 30000u;
        if (profile == EnergyProfile::Balanced) return 60000u;
        return limit == 2 ? 300000u : 90000u;
    }
    constexpr bool rapid() const { return standby && profile == EnergyProfile::Performance; }
    constexpr uint32_t rrcRetryFloorMs() const {
        return maximum() ? 30000u : rapid() ? 7500u : batch() ? 15000u : 0u;
    }
    constexpr uint32_t wifiRetryMs(unsigned failures) const {
        const unsigned cap = maximum() ? 4 : rapid() ? 1 : batch() ? 2 : 0;
        return 30000u << (failures > cap ? cap : failures);
    }
    constexpr uint32_t serviceWaitMs(uint16_t activity, bool disconnected = false) const {
        // IRQ and mailbox wake the task directly. A completely idle mesh
        // does not need to follow the fast profile's UI refresh rate.
        if (!activity) {
            if (!batch()) return 100;
            return maximum() || disconnected ? 1000 : 500;
        }
        if (activity == 4 && batch()) return maximum() ? 80 : rapid() ? 20 : 40;
        return 10;
    }
};

// One decision per UI frame. USB read errors and unavailable charger
// samples inhibit battery-only behaviour until the next valid sample.
struct RuntimeState {
    bool attached, locked, lit, voice, alert, audio;
    constexpr bool idle() const { return !(attached || lit || voice || alert || audio); }
    constexpr EnergyPolicy policy(EnergyProfile profile) const {
        return {profile, locked && idle()};
    }
    constexpr bool conserve(bool idlePage) const { return idle() && (locked || idlePage); }
};

constexpr uint32_t uiWaitMs(EnergyPolicy policy, bool fast, bool canWait, bool motion,
                            bool inputWake = false) {
    if (fast) return 5;
    if (!canWait || !policy.batch() || policy.rapid()) return 250;
    if (!policy.maximum() || motion) return 500;
    // The locked, motion-free face can share the 1 s mesh deadline.
    // Preserve the shorter poll if any input relies on the UI task.
    return inputWake ? 1000 : 750;
}

// An idle e-paper page remains readable without keeping either LED on.
constexpr uint32_t idleLightMs(EnergyProfile profile) {
    return profile == EnergyProfile::Maximum ? 15000u :
           profile == EnergyProfile::Balanced ? 30000u : 45000u;
}
constexpr bool idlePage(EnergyProfile profile, uint32_t elapsed, bool ordinaryPage) {
    return ordinaryPage && elapsed >= idleLightMs(profile);
}

constexpr bool motionRequired(bool steps, bool wake, bool falls) {
    return steps || wake || falls;
}
}
