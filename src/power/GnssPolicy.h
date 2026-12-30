#pragma once

#include <cstdint>

namespace jacce::power {

struct GnssInputs {
    bool time_enabled = true;
    bool location_enabled = false;
    bool clock_synced = false;
    uint32_t gnss_syncs = 0;
    bool conserve = false;
    uint32_t network_syncs = 0;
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

    bool step(const GnssInputs& in, uint32_t now, bool allowed = true) {
        if (holding_ && int32_t(now - hold_until_) >= 0) holding_ = false;
        if (!started_) {
            started_ = true;
            next_at_ = now;
        }
        // Observe successful SNTP callbacks even while the rail is disabled.
        // Never extend a refresh deadline just because the clock is still valid.
        if (in.network_syncs != network_syncs_) {
            network_syncs_ = in.network_syncs;
            if (in.clock_synced) closeWindow(in, now, true);
        }
        // Keep expired deadlines current during long periods with GNSS off.
        if (!allowed || !in.time_enabled) {
            if (int32_t(now - next_at_) >= 0) next_at_ = now;
            if (!allowed) {
                window_ = false;
                why_ = Why::Off;
                return false;
            }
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

    // Only batch confirmed clock-only traffic. Keep at least one full
    // extra nominal period of headroom within a 192-byte slice at low rates.
    uint32_t serviceMs(uint32_t normal, bool alone, uint32_t detectedBaud, bool full) const {
        if (full) return 1;
        if (!alone || holding_ || (why_ != Why::Sync && why_ != Why::Refresh)) return normal;
        return detectedBaud == 9600 ? 50 : detectedBaud == 38400 ? 20 : normal;
    }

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
    uint32_t syncs_at_open_ = 0, network_syncs_ = 0;
};

}
