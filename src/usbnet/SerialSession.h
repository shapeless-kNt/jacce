#pragma once
#include <cstdint>

namespace jacce::fw::usbserial {

// A warm restart can retain the already selected port. This is a volatile
// connection marker, never an identity, PIN, or permission to access files.
struct Ticket {
    uint32_t first, second;
    static constexpr uint32_t tag = 0x534a4331u;
    void revoke() volatile { first = 0; second = 0; }
    void arm() volatile { second = ~tag; first = tag; }
    bool take(bool eligible) volatile {
        const bool ok = eligible && first == tag && second == ~tag;
        revoke();
        return ok;
    }
};

class Session {
    bool pending_ = false, observed_ = false;
    uint32_t last_ = 0;
public:
    bool pending() const { return pending_; }
    bool waitingForHost() const { return !observed_; }
    void boot(volatile Ticket& retained, bool eligible) {
        pending_ = retained.take(eligible);
        observed_ = false;
    }
    void stop(volatile Ticket& retained) {
        pending_ = observed_ = false;
        retained.revoke();
    }
    void start(uint32_t now) {
        pending_ = observed_ = false;
        last_ = now;
    }
    // Never carry a pending restart into a later cable insertion.
    bool resume(int cable, uint32_t now) {
        const bool ok = pending_ && cable == 1;
        pending_ = false;
        if (ok) start(now);
        return ok;
    }
    // A powered-down computer can still supply VBUS. Require actual USB
    // bus activity, with separate allowances for enumeration and short gaps.
    bool alive(volatile Ticket& retained, uint32_t now, int cable, bool sof) {
        if (cable == 0) return false;
        if (sof && (cable == 1 || observed_)) {
            if (!observed_) retained.arm();
            observed_ = true;
            last_ = now;
            return true;
        }
        // Host enumeration of the CDC endpoint can take several seconds
        // on a warm reboot. VBUS loss still ends the session immediately.
        return now - last_ < (observed_ ? 8000u : 20000u);
    }
};
extern volatile Ticket retained;
extern Session session;
}
