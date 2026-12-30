#pragma once

#include <cstdint>
#include <ctime>

namespace jacce::net {

// UI-owned hint, never serialized with the traffic counters. A new GPS fix,
// manual clock change or timezone update can happen between any two polls.
class TrafficMonth {
    int64_t first_ = 0;
    uint32_t span_ = 0;
    uint32_t month_ = 0;
public:
    template<class Convert>
    uint32_t resolve(int64_t epoch, Convert localTime) {
        if (epoch < 1700000000) return 0;
        if (epoch >= first_ && uint64_t(epoch - first_) < span_) return month_;
        std::time_t now = epoch;
        std::tm local{};
        if (!localTime(&now, &local)) return 0;
        month_ = uint32_t(local.tm_year + 1900) * 100 + local.tm_mon + 1;
        first_ = epoch;
        // All supported offsets, including DST, are within +/-24h. Even
        // moving between extremes cannot cross a month boundary inside
        // this window. Use the shortest month and leave two days each side.
        const int day = local.tm_mday;
        span_ = (day >= 3 && day < 26) ? uint32_t(26 - day) * 86400u : 0;
        return month_;
    }
};

} // namespace jacce::net
