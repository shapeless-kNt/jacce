#pragma once
#include <cstdint>
#include <string_view>
#include <algorithm>
namespace jacce::security {
constexpr uint32_t kIterations = 600000;
constexpr size_t kMinLength = 6, kLimitLength = 64;
inline bool validPasscode(std::string_view value) {
    if (value.size() < kMinLength || value.size() > kLimitLength) return false;
    bool different = false;
    for (char c : value) {
        if (c < 32 || c > 126) return false;
        different |= c != value.front();
    }
    return different && value.front() != ' ' && value.back() != ' ';
}

inline uint32_t delayMs(uint32_t failures) {
    if (!failures) return 0;
    return std::min<uint32_t>(300000, 1000u << std::min<uint32_t>(failures - 1, 9));
}
inline bool waiting(uint32_t now, uint32_t since, uint32_t failures) {
    return uint32_t(now - since) < delayMs(failures);
}
inline bool constantEqual(const uint8_t* a, const uint8_t* b, size_t n) {
    uint8_t difference = 0;
    for (size_t i = 0; i < n; ++i) difference |= a[i] ^ b[i];
    return difference == 0;
}
}
