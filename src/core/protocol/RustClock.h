#pragma once

#include <Arduino.h>
#include <time.h>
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

    static uint64_t synchronizedEpochSecs() {
        return handheld::ClockConfidence::synchronized() ? epochSecs() : 0;
    }

private:
    uint32_t _lastMs = 0;
    uint64_t _high = 0;
};
