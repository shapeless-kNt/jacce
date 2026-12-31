#pragma once

#include <Arduino.h>
#include <time.h>
#include <sys/time.h>
#include "hal/ClockConfidence.h"

class RustClock {
public:
    uint64_t nowMs() {
        uint32_t m = millis();
        if (m < _lastMs) _high += (1ULL << 32);
        _lastMs = m;
        return _high | (uint64_t)m;
    }

    static uint64_t epochSecs() {
        time_t t = time(nullptr);
        return (t > 1700000000) ? (uint64_t)t : 0;
    }

    static uint64_t epochMs() {
        struct timeval tv {};
        if (gettimeofday(&tv, nullptr) != 0 || tv.tv_sec <= 1700000000) return 0;
        return uint64_t(tv.tv_sec) * 1000 + uint64_t(tv.tv_usec / 1000);
    }

    static uint64_t synchronizedEpochSecs() {
        return handheld::ClockConfidence::synchronized() ? epochSecs() : 0;
    }

private:
    uint32_t _lastMs = 0;
    uint64_t _high = 0;
};
