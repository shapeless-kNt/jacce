#pragma once

#include <cstdint>

namespace jacce::net {

enum class DataMode : uint8_t { Off, OnDemand, Always };

enum class LinkState : uint8_t { Down, Starting, Up, Failed };

struct DataInputs {
    DataMode mode = DataMode::OnDemand;
    bool registered = false;
    LinkState link = LinkState::Down;
    bool hub_set = false;
    uint32_t queued = 0;
    bool sync_busy = false;
    bool utility_active = false;
};

class DataPolicy {
public:
    static constexpr uint32_t kSendGraceMs = 15000;
    static constexpr uint32_t kLingerMs = 60000;
    static constexpr uint32_t kTimedMs = 90000;
    static constexpr uint32_t kLimitSessionMs = 300000;
    static constexpr uint32_t kRetryMs = 60000;
    static constexpr uint32_t kDownRepeatMs = 10000;

    enum class Action : uint8_t { None, Up, Down };
    enum class Reason : uint8_t { Send, Sync, Manual };

    void setInterval(uint16_t minutes, uint32_t now) {
        interval_ms_ = uint32_t(minutes) * 60000u;
        last_timed_ = now;
    }
    uint16_t intervalMinutes() const { return uint16_t(interval_ms_ / 60000u); }

    void request(Reason r, uint32_t now) {
        switch (r) {
            case Reason::Send:
                if (!send_pending_) send_at_ = now;
                send_pending_ = true;
                break;
            case Reason::Sync:
                sync_wanted_ = true;
                extend(now, kLingerMs);
                break;
            case Reason::Manual: hold_ = true; break;
        }
    }

    void release() {
        hold_ = false;
        send_pending_ = false;
        sync_wanted_ = false;
        until_valid_ = false;
    }

    Action step(const DataInputs& in, uint32_t now) {

        if (in.mode == DataMode::OnDemand && interval_ms_ && in.hub_set && now - last_timed_ >= interval_ms_) {
            last_timed_ = now;
            sync_wanted_ = true;
            extend(now, kTimedMs);
        }

        if (send_pending_) {
            if (in.queued == 0) send_pending_ = false;
            else if (now - send_at_ >= kSendGraceMs) {
                send_pending_ = false;
                extend(now, kLingerMs);
            }
        }
        const bool up_or_starting = in.link == LinkState::Up || in.link == LinkState::Starting;
        if (up_or_starting && !session_) {
            session_ = true;
            session_at_ = now;
        } else if (!up_or_starting && session_) {
            session_ = false;
        }

        if (session_ && (in.queued > 0 || in.sync_busy) && now - session_at_ < kLimitSessionMs) extend(now, kLingerMs);

        want_ = wants(in, now);
        if (want_) {
            if (!in.registered || up_or_starting) return Action::None;
            if (up_sent_ && now - up_at_ < kRetryMs) return Action::None;
            up_sent_ = true;
            up_at_ = now;
            return Action::Up;
        }
        up_sent_ = false;
        if (!up_or_starting) return Action::None;
        if (down_sent_ && now - down_at_ < kDownRepeatMs) return Action::None;
        down_sent_ = true;
        down_at_ = now;
        return Action::Down;
    }

    bool wantUp() const { return want_; }

    bool takeSyncOnConnect() {
        const bool s = sync_wanted_;
        sync_wanted_ = false;
        return s;
    }

private:
    bool wants(const DataInputs& in, uint32_t now) {
        switch (in.mode) {
            case DataMode::Off: return false;
            case DataMode::Always: return true;
            case DataMode::OnDemand: break;
        }
        if (hold_ || in.utility_active) return true;
        if (!in.hub_set) return false;
        if (until_valid_ && int32_t(until_ - now) > 0) {
            down_sent_ = false;
            return true;
        }
        until_valid_ = false;
        return false;
    }
    void extend(uint32_t now, uint32_t ms) {
        const uint32_t t = now + ms;
        if (!until_valid_ || int32_t(t - until_) > 0) until_ = t;
        until_valid_ = true;
    }

    uint32_t interval_ms_ = 0, last_timed_ = 0;
    uint32_t send_at_ = 0, until_ = 0, session_at_ = 0, up_at_ = 0, down_at_ = 0;
    bool send_pending_ = false, sync_wanted_ = false, hold_ = false, until_valid_ = false;
    bool session_ = false, up_sent_ = false, down_sent_ = false, want_ = false;
};

}
