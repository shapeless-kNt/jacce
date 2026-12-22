#pragma once

#include <cstdint>

namespace jacce::power {

struct GnssInputs {
    bool time_enabled = true;
    bool location_enabled = false;
    bool clock_synced = false;
    uint32_t gnss_syncs = 0;
    bool conserve = false;
};

class GnssPolicy {
public:
    static constexpr uint32_t kWindowMs = 6u * 60000u;
    static constexpr uint32_t kRefreshWindowMs = 90000u;
    static constexpr uint32_t kFirstRetryMs = 30u * 60000u;
    static constexpr uint32_t kLimitRetryMs = 4u * 3600000u;
    static constexpr uint32_t kRefreshMs = 24u * 3600000u;

    enum class Why : uint8_t { Off, Sync, Refresh, Hold, Location };

    void hold(uint32_t now, uint32_t ms) {
        if (!holding_ || int32_t((now + ms) - hold_until_) > 0) hold_until_ = now + ms;
        holding_ = true;
    }

    bool step(const GnssInputs& in, uint32_t now) {
        if (holding_ && int32_t(now - hold_until_) >= 0) holding_ = false;
        if (!started_) {
            started_ = true;
            next_at_ = now;
        }
        if (window_) {
            const bool done = purpose_ == Why::Sync ? in.clock_synced : in.gnss_syncs != syncs_at_open_;
            const bool refresh = purpose_ == Why::Refresh;
            const uint32_t budget = in.conserve ? (refresh ? 45000u : 120000u)
                                                : (refresh ? kRefreshWindowMs : kWindowMs);
            const bool timeout = now - window_at_ >= budget;
            if (!in.time_enabled || done || timeout) closeWindow(in, now, done);
        }
        if (!window_ && in.time_enabled && int32_t(now - next_at_) >= 0) {
            window_ = true;
            window_at_ = now;
            purpose_ = in.clock_synced ? Why::Refresh : Why::Sync;
            syncs_at_open_ = in.gnss_syncs;
        }
        why_ = in.location_enabled ? Why::Location : window_ ? purpose_ : holding_ ? Why::Hold : Why::Off;
        return why_ != Why::Off;
    }

    void release(const GnssInputs& in, uint32_t now) {
        holding_ = false;
        if (window_) closeWindow(in, now, false);
    }

    Why why() const { return why_; }

    uint32_t msUntilNextWindow(uint32_t now) const {
        if (window_ || int32_t(now - next_at_) >= 0) return 0;
        return next_at_ - now;
    }
    uint32_t retryMs() const { return retry_ms_; }

    static const char* name(Why w) {
        switch (w) {
            case Why::Off: return "off";
            case Why::Sync: return "clock sync";
            case Why::Refresh: return "daily refresh";
            case Why::Hold: return "console hold";
            case Why::Location: return "location on";
        }
        return "?";
    }

private:
    void closeWindow(const GnssInputs& in, uint32_t now, bool done) {
        window_ = false;
        if (done || in.clock_synced) {
            retry_ms_ = kFirstRetryMs;
            next_at_ = now + kRefreshMs;
        } else {
            next_at_ = now + retry_ms_;
            retry_ms_ = retry_ms_ >= kLimitRetryMs / 2 ? kLimitRetryMs : retry_ms_ * 2;
        }
    }

    bool started_ = false;
    bool window_ = false;
    bool holding_ = false;
    Why purpose_ = Why::Sync;
    Why why_ = Why::Off;
    uint32_t window_at_ = 0;
    uint32_t next_at_ = 0;
    uint32_t hold_until_ = 0;
    uint32_t retry_ms_ = kFirstRetryMs;
    uint32_t syncs_at_open_ = 0;
};

}
