#pragma once

#include <cstdint>

namespace jacce::epd {

struct Rect {

    int16_t x1 = 0, y1 = 0, x2 = -1, y2 = -1;

    bool empty() const { return x2 < x1 || y2 < y1; }
    int32_t area() const { return empty() ? 0 : int32_t(x2 - x1 + 1) * int32_t(y2 - y1 + 1); }
    void join(const Rect& o);
};

enum class RefreshKind : uint8_t { None, Partial, Full };

struct RefreshRequest {
    RefreshKind kind = RefreshKind::None;
    Rect area;
};

class EpdRefreshPolicy {
public:
    struct Config {
        int16_t width = 240;
        int16_t height = 320;
        uint32_t settle_ms = 25;
        uint32_t max_defer_ms = 200;
        uint32_t min_clean_ms = 3600000;
        uint16_t changed_screens = 4;
        uint32_t event_ms = 400;
        uint32_t interaction_ms = 900;
        uint32_t typing_settle_ms = 0;
        uint32_t typing_idle_ms = 2500;
    };

    explicit EpdRefreshPolicy(const Config& cfg) : cfg_(cfg) {}
    EpdRefreshPolicy() : EpdRefreshPolicy(Config{}) {}

    void markDirty(const Rect& r, uint32_t now_ms);

    void requestFull(uint32_t now_ms);

    void typing(uint32_t now_ms);
    void interaction(uint32_t now_ms);
    void arcade(bool on){arcade_=on;}

    Rect pendingArea() const { return dirty_; }
    void reconcile(const Rect& actual, uint32_t changed=0);
    // A one-frame opportunity, never a request to redraw an idle panel.
    void transition(uint32_t now_ms, bool game=false) {
        opportunity_=true; game_event_=game; event_ms_=now_ms;
    }
    bool explicitFullPending() const { return full_requested_; }
    bool typingActive(uint32_t now_ms) const { return typing_ && now_ms - typing_last_ms_ < cfg_.typing_idle_ms; }

    RefreshRequest poll(uint32_t now_ms, bool panel_busy);

    bool pending() const { return pending_; }
    uint32_t partialCount() const { return partial_total_; }
    uint32_t fullCount() const { return full_total_; }
    const Config& config() const { return cfg_; }

private:
    Config cfg_;
    Rect dirty_;
    bool pending_ = false;
    bool full_requested_ = false;
    uint32_t first_change_ms_ = 0;
    uint32_t last_change_ms_ = 0;
    uint32_t last_clean_ms_=0, event_ms_=0;
    uint32_t changed_=0, accumulated_=0;
    bool opportunity_=false, game_event_=false;
    uint32_t partial_total_ = 0;
    uint32_t full_total_ = 0;
    bool arcade_=false;
    bool typing_ = false;
    bool interacting_ = false;
    bool urgent_pending_ = false;
    uint32_t interaction_last_ms_=0;
    uint32_t typing_last_ms_ = 0;
};

}
