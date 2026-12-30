#pragma once
#include <cstdint>

namespace jacce::hal::motion {
// Only a successfully configured wake-up Any Motion sensor replaces the
// raw stream. Pickup alone cannot detect all movements.
struct Gestures {
    bool motion = false, pickup = false;
    bool rearmMotion = false, rearmPickup = false;

    bool needRaw(bool wake, bool falls, bool dedicated) const {
        return falls || (wake && !(dedicated && motion));
    }
    bool ready(bool wake, bool raw) const {
        return wake && (motion || pickup || raw);
    }
    // Consume flags only after the sensor parser returns. Reconfiguration
    // inside the FIFO callback could interfere with a transfer in progress.
    template<class Arm>
    void rearm(Arm arm) {
        if (rearmMotion) motion = arm(false);
        if (rearmPickup) pickup = arm(true);
        rearmMotion = rearmPickup = false;
    }
};

// Retry on successful FIFO passes only. Never change the accelerometer
// configuration while it belongs to the fall detector.
struct MotionRecovery {
    uint32_t since = 0, wait = 0;

    template<class Arm, class Confirm, class Stop, class Start>
    void service(uint32_t now, bool eligible, bool& motion, bool& raw,
                 Arm arm, Confirm confirm, Stop stop, Start start) {
        if (!eligible || (motion && !raw)) {
            wait = 0;
            return;
        }
        if (wait && now - since < wait) return;
        since = now;
        if (!wait) {
            wait = 2000;
            return;
        }
        wait = wait < 32000 ? wait * 2 : 60000;
        if ((motion || arm()) && confirm()) {
            motion = true;
            if (!raw || stop()) {
                raw = false;
                wait = 0;
            }
        } else {
            motion = false;
            if (!raw) raw = start();
        }
    }
};

inline bool fifoDue(uint32_t elapsed, uint32_t latency, bool fall, bool wake, bool raw,
                    bool high, bool held, bool error) {
    if (error && elapsed < 250) return false;
    // A new edge always wins. A permanently asserted line must not cause
    // 200 reads/s in a 5 ms UI loop. Keep the fall path unchanged.
    if (high) return !held || fall || elapsed >= 40;
    const uint32_t interval = fall ? 250u : wake && (raw || latency < 500) ? latency : 1000u;
    return elapsed >= interval;
}
}
