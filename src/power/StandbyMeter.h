#pragma once
#include <cstdint>
#include "ModemPath.h"
#include "HoldTimes.h"
#include "LoRaRest.h"

namespace jacce::power {
// UI task only. Retain the latest uninterrupted locked interval in RAM.
// Use gauge samples at both boundaries, excluding the unlock and USB sample.
struct StandbyReport {
    uint32_t seconds = 0;
    int32_t usedMah = 0;
    int32_t meanTenthsMa = 0;
    uint16_t sleepPermille = 0;
    uint8_t profile = 3;
    bool modemOn = false;
    ModemPath path = ModemPath::Unknown;
};

// Actual operating conditions beyond the 32-bit settings signature.
// Avoid grouping scanning with connected BLE, or a failed sleep request
// with an observed high BUSY. Never include instantaneous signal strength.
struct StandbyEnvironment {
    int16_t band = -1;
    int8_t ims = -1, registration = -1;
    uint8_t bluetooth = 0, devices = 0, access = 0;
    LoRaRest radio = LoRaRest::Unknown;
    bool operator!=(const StandbyEnvironment& other) const {
        return access != other.access || band != other.band || ims != other.ims || registration != other.registration ||
               bluetooth != other.bluetooth || devices != other.devices || radio != other.radio;
    }
};

struct StandbyMeter {
    StandbyEnvironment environment;
    StandbyReport last;
    ModemPath path = ModemPath::Unknown;
    bool enabled = false, active = false, modem = false;
    uint32_t start = 0, sleptStart = 0;
    int64_t total = 0;
    int32_t initialMah = 0;

    // A trace is valid for one hardware/configuration state. Keep its rate
    // over a short unlock, but recompute runtime with the latest capacity.
    uint32_t signature = 0, rateUa = 0, measuredAt = 0, previous = 0;
    int64_t integral = 0;
    uint32_t rateStart = 0, intervals = 0;

    // StandbyContext reserves the low two bits for the selected profile.
    // Retain rates, never capacities, only within the same hardware group.
    struct Rate { uint32_t ua = 0, at = 0; };
    Rate history[3]{};

    bool hasRates() const {
        return rateUa || history[0].ua || history[1].ua || history[2].ua;
    }

    void invalidate() {
        for (auto& h : history) h = {};
        active = false;
        rateUa = 0;
    }
    void observe(bool eligible, bool on, uint32_t key = 0, bool usb = false,
                 ModemPath transport = ModemPath::Unknown, StandbyEnvironment actual = {}) {
        if (!on) transport = ModemPath::Unknown;
        if (usb || on != modem || path != transport || environment != actual ||
            ((signature ^ key) & ~3u)) {
            invalidate();
        } else if (signature != key) {
            const unsigned old = signature & 3u, next = key & 3u;
            if (old < 3) history[old] = {rateUa, measuredAt};
            const auto prior = next < 3 ? history[next] : Rate{};
            // The active profile owns its rate exclusively. A gap or a
            // user job must not leave a second, stale copy in history.
            if (next < 3) history[next] = {};
            rateUa = prior.ua;
            measuredAt = prior.at;
            active = false;
        }
        environment = actual;
        path = transport;
        signature = key;
        if (!eligible || usb) active = false;
        modem = on;
        enabled = eligible && !usb;
    }

    static constexpr uint32_t maxAgeMs = 3600000u;
    uint32_t freshRate(unsigned profile, uint32_t now) const {
        // An unclassified signature can still describe the current interval.
        if (profile == (signature & 3u)) return now - measuredAt <= maxAgeMs ? rateUa : 0;
        if (profile >= 3) return 0;
        const auto& r = history[profile];
        return now - r.at <= maxAgeMs ? r.ua : 0;
    }

    void expire(uint32_t now) {
        for (auto& h : history)
            if (h.ua && now - h.at > maxAgeMs) h = {};
        if (rateUa && now - measuredAt > maxAgeMs) rateUa = 0;
    }

    uint32_t profileMinutes(unsigned profile, uint32_t now, uint16_t mah) const {
        const auto ua = freshRate(profile, now);
        if (!ua || !mah || mah == UINT16_MAX) return 0;
        return uint32_t(uint64_t(mah) * 60000 / ua);
    }

    uint32_t minutes(uint32_t now, uint16_t mah) {
        expire(now);
        return profileMinutes(signature & 3u, now, mah);
    }

    // A user job may start and finish entirely between gauge reads.
    // Keep normal network maintenance and panel refreshes in standby cost.
    static bool userWork(const HoldTimes& before, const HoldTimes& after) {
        constexpr SleepHold jobs[] = {SleepHold::Audio, SleepHold::Game,
            SleepHold::Alert, SleepHold::Utility, SleepHold::Light};
        for (auto job : jobs)
            if (before.ms[unsigned(job)] != after.ms[unsigned(job)]) return true;
        return false;
    }

    void sample(uint32_t now, uint32_t slept, int32_t mah, int32_t ma, int32_t filteredMa = 0,
                bool work = false) {
        if (ma > 0 || mah <= 0 || mah >= UINT16_MAX) { invalidate(); return; }
        if (!enabled) return;
        // A missing sample during continuous standby invalidates the
        // displayed projection too. A deliberate short unlock still
        // preserves the most recent complete interval.
        if (active && (work || now - previous > 20000u)) rateUa = 0;
        if (!active || now - start >= 604800000u || now - previous > 60000u) {
            previous = now;
            integral = 0;
            rateStart = now;
            intervals = 0;
            active = true;
            start = now;
            sleptStart = slept;
            initialMah = mah;
            total = 0;
            return;
        }
        const uint32_t dt = now - previous;
        if (!dt) return;
        previous = now;
        // Avoid aliasing the 10 s reads with periodic work. Allow the
        // BQ27220 averaging filter to settle after unlock/USB transients.
        // Only restart the projection. Keep the actual draw and wake diagnostics.
        if (work || dt > 20000u || now - rateStart >= 21600000u) {
            rateStart = now;
            intervals = 0;
            integral = 0;
        } else {
            const int32_t draw = now - rateStart >= 60000 && filteredMa < 0 ? filteredMa : ma;
            integral -= int64_t(draw) * dt;
            ++intervals;
        }
        total += int64_t(ma) * dt;
        const uint32_t span = now - start;
        if (span < 60000) return;
        const uint32_t duration = now - rateStart;
        if (duration >= 600000 && intervals >= 50) {
            rateUa = integral >= duration ? uint32_t(integral * 1000 / duration) : 0;
            measuredAt = now;
        }
        // Signed 16-bit gauge samples. Round only the final weighted
        // mean, preserving the sign for a draw of less than one mA.
        const auto sleep = (uint64_t(slept - sleptStart) * 1000 + span / 2) / span;
        const auto draw = int32_t((total * 10 - span / 2) / span);
        last = {span / 1000, initialMah - mah, draw, uint16_t(sleep > 1000 ? 1000 : sleep),
                uint8_t(signature & 3u), modem, path};
    }
};
inline StandbyMeter standbyMeter;
}
