#pragma once

#include <cstdint>

namespace RadioBandwidth {
struct Value { uint32_t hz; uint8_t code; const char* label; };
inline constexpr Value values[] = {
#if !defined(RSM9)
    {7800, 0x00, "7.8k"}, {10400, 0x08, "10.4k"}, {15600, 0x01, "15.6k"}, {20800, 0x09, "20.8k"},
    {31250, 0x02, "31.25k"}, {41700, 0x0a, "41.7k"},
#endif
    {62500, 0x03, "62.5k"}, {125000, 0x04, "125k"},
    {250000, 0x05, "250k"}, {500000, 0x06, "500k"}
};
inline constexpr int count = sizeof(values) / sizeof(values[0]);

inline constexpr int index(uint32_t requestedHz) {
    for (int i = 0; i < count - 1; ++i)
        if (requestedHz <= values[i].hz) return i;
    return count - 1;
}
inline constexpr uint32_t normalize(uint32_t requestedHz) {
    return values[index(requestedHz)].hz;
}
inline constexpr uint8_t code(uint32_t requestedHz) {
    return values[index(requestedHz)].code;
}
inline constexpr uint32_t fromCode(uint8_t code) {
    for (const auto& value : values) if (value.code == code) return value.hz;
    return 0;
}
}
