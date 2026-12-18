#pragma once

#include <cstdint>

namespace handheld::announce {
constexpr uint16_t Off = 0;
constexpr uint16_t MinimumMinutes = 30;
constexpr uint16_t UpperBoundMinutes = 360;
constexpr uint16_t StepMinutes = 5;

constexpr uint16_t normalizeMinutes(int32_t minutes) {
    return minutes == Off ? Off : minutes < MinimumMinutes ? MinimumMinutes :
        minutes > UpperBoundMinutes ? UpperBoundMinutes : uint16_t(minutes);
}
}
