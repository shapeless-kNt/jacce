#pragma once

#include <cstdint>

namespace RnodePreamble {
// Round up to whole symbols. The preamble spans at least 24 ms at normal
// rates or 6 ms above 30 kbit/s, with an absolute minimum of 18 symbols.
constexpr long symbols(int sf, uint32_t bandwidthHz, int codingRate4) {
    constexpr long minimum = 18;
    if (sf < 5 || sf > 12 || !bandwidthHz || bandwidthHz > 500000 ||
        codingRate4 < 5 || codingRate4 > 8) return minimum;
    const uint32_t chips = 1u << sf;
    const bool fast = 4u * sf * bandwidthHz > 30000u * chips * codingRate4;
    const uint32_t divisor = 1000u * chips;
    const long count = ((fast ? 6u : 24u) * bandwidthHz + divisor - 1) / divisor;
    return count < minimum ? minimum : count;
}
}
