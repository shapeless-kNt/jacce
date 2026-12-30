#pragma once
#include <cstdint>

namespace jacce::hal {
// On a failed registration, stuck INT or missing interrupt keep draining
// the TCA8418 FIFO. Retry the interrupt only after a quiet, high line.
// A press restores fast scanning even when it produces no character.
struct KeyboardRecovery {
    uint32_t lastBusy = 0;
    bool polling = false;
    bool proven = false;
    bool quietRetry = false;

    // Retrying registration after two quiet seconds is not user input.
    // Keep the retry interval, but skip a second burst of 10 ms scans.
    void fault(uint32_t now, bool retry = false) {
        quietRetry = retry;
        polling = true;
        proven = false;
        lastBusy = now;
    }

    uint32_t pollMs(uint32_t now, bool activity, bool high, bool haveSemaphore) {
        if (activity) {
            lastBusy = now;
            quietRetry = false;
        }
        const uint32_t idle = now - lastBusy;
        if (!quietRetry && idle < 1000) return 10;
        if (idle >= 2000 && high && haveSemaphore) {
            polling = false;
            return 0;
        }
        // Limit polling to 25 probes/s while the line stays idle. The hardware FIFO
        // retains both edges of even a short tap until the next probe.
        return 40;
    }
};
}
