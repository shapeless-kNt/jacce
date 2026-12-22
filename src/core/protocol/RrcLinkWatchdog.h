#pragma once

#include <stdint.h>

namespace handheld::rrc {

// The hub may ignore the first keepalive if its own outbound timer has
// not expired. A late first poll must not suppress the final probe at 2K.
class LinkWatchdog {
public:
    static constexpr uint32_t AdmissionMs = 5000;
    enum class Action : uint8_t { Wait, Probe, Retry, FinalProbe, Close };

    Action poll(uint32_t now, uint32_t lastInbound, uint32_t interval, uint32_t grace) {
        const uint32_t elapsed = now - since_;
        if (phase_ == Phase::FinalPending)
            return elapsed >= AdmissionMs ? Action::Close : Action::Retry;
        if (phase_ == Phase::FinalSent)
            return elapsed >= grace ? Action::Close : Action::Wait;

        const uint32_t idle = now - lastInbound;
        if (idle >= 2u * interval) {
            // A blocked first offer may have just succeeded. Give it its
            // response window instead of transmitting two packets in a burst.
            if (phase_ == Phase::FirstSent && elapsed < interval / 2 && elapsed < grace) {
                phase_ = Phase::FinalSent;
                return Action::Wait;
            }
            phase_ = Phase::FinalPending;
            since_ = now;
            return Action::FinalProbe;
        }
        if (phase_ == Phase::FirstPending) return Action::Retry;
        if (phase_ != Phase::Quiet || idle < interval) return Action::Wait;
        phase_ = Phase::FirstPending;
        return Action::Probe;
    }

    // Called only for a successful offer on the same live link generation.
    bool admitted(uint32_t now) {
        if (phase_ != Phase::FirstPending && phase_ != Phase::FinalPending) return false;
        since_ = now;
        phase_ = phase_ == Phase::FinalPending ? Phase::FinalSent : Phase::FirstSent;
        return phase_ == Phase::FinalSent;
    }
    bool stale() const { return phase_ == Phase::FinalPending || phase_ == Phase::FinalSent; }
    void received() { phase_ = Phase::Quiet; }

private:
    enum class Phase : uint8_t { Quiet, FirstPending, FirstSent, FinalPending, FinalSent };
    Phase phase_ = Phase::Quiet;
    uint32_t since_ = 0;
};

} // namespace handheld::rrc
