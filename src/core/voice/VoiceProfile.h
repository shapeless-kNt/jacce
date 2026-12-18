#pragma once
#include "ratspeak_protocol.h"
#include <cstdint>

namespace handheld::voice {

inline rs_handheld_voice_profile_t profileInfo(uint8_t profile) {
    rs_handheld_voice_profile_t info{};
    rs_handheld_voice_profile(profile, &info);
    return info;
}

inline uint32_t mediaAge(const rs_handheld_voice_profile_t& info) {
    return info.interval_ms + 160;
}
}
