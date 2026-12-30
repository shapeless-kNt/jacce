#pragma once
#include <atomic>
#include <cstdint>

namespace jacce::fw::phone {
// One UI producer and one telephony worker. Only the worker can acknowledge
// the handover, after shutting down CMUX, PPP and the modem power rail.
class ModemLease {
    enum Phase : uint8_t { Idle, Requested, Granted };
    std::atomic<Phase> phase_{Idle};
public:
    bool busy() const { return phase_.load() != Idle; }
    bool held() const { return phase_.load() == Granted; }
    bool request() {
        Phase idle = Idle;
        return phase_.compare_exchange_strong(idle, Requested);
    }
    bool grant() {
        Phase requested = Requested;
        return phase_.compare_exchange_strong(requested, Granted);
    }
    // At the deadline the worker may already have granted the request.
    // Either cancel it or accept ownership. Never abandon a suspended task.
    bool cancel() {
        Phase requested = Requested;
        return phase_.compare_exchange_strong(requested, Idle);
    }
    void release() { phase_.store(Idle); }
};
}
