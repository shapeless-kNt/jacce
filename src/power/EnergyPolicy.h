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

    constexpr bool batch() const { return standby && profile != EnergyProfile::Performance; }
    constexpr bool maximum() const { return standby && profile == EnergyProfile::Maximum; }
    constexpr uint32_t rrcRetryFloorMs() const {
        return maximum() ? 30000u : batch() ? 15000u : 0u;
    }
    constexpr uint32_t wifiRetryMs(unsigned failures) const {
        const unsigned cap = maximum() ? 4 : batch() ? 2 : 0;
        return 30000u << (failures > cap ? cap : failures);
    }
    constexpr uint32_t serviceWaitMs(uint16_t activity) const {
        if (!activity) return maximum() ? 500 : batch() ? 250 : 100;
        if (activity == 4 && batch()) return maximum() ? 80 : 40;
        return 10;
    }
};

constexpr bool motionRequired(bool steps, bool wake, bool falls) {
    return steps || wake || falls;
}
}
