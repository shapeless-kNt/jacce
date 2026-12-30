#pragma once
#include <cstdint>

namespace jacce::power {
// Single owner. An unconfirmed power write must neither be reported as
// success nor retried at the foreground frame rate on a shared I2C bus.
class PowerTransition {
    bool requested_ = false, confirmed_ = false;
    uint32_t attempted_ = 0, backoff_ = 0;
public:
    bool due(bool wanted, uint32_t now) const {
        return wanted != requested_ ||
               (!confirmed_ && uint32_t(now - attempted_) >= backoff_);
    }
    void record(bool wanted, bool ok, uint32_t now) {
        if (wanted != requested_ || ok) backoff_ = 0;
        requested_ = wanted;
        confirmed_ = ok;
        attempted_ = now;
        if (!ok) backoff_ = backoff_ == 0 ? 1000 : backoff_ >= 16000 ? 30000 : backoff_ * 2;
    }
    bool confirmedOff() const { return confirmed_ && !requested_; }
};
}
