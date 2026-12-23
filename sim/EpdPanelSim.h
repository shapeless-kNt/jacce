#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "EpdRefreshPolicy.h"

class EpdPanelSim {
public:
    struct Timing {
        uint32_t partial_ms = 705;
        uint32_t full_ms = 1207;
    };
    using RefreshDone = std::function<void(jacce::epd::RefreshKind, const jacce::epd::Rect&, uint32_t now)>;

    EpdPanelSim(int w, int h, Timing timing, jacce::epd::EpdRefreshPolicy::Config policy_cfg);

    void setFrame(const std::vector<uint8_t>& ink, const jacce::epd::Rect& redrawn, uint32_t now);
    void transition(uint32_t now,bool game){policy_.transition(now,game);}
    void arcade(bool on){policy_.arcade(on);}
    void requestFull(uint32_t now) { policy_.requestFull(now); }
    void typing(uint32_t now) { policy_.typing(now); }
    void interaction(uint32_t now) { policy_.interaction(now); }
    void tick(uint32_t now);

    bool busy() const { return active_.kind != jacce::epd::RefreshKind::None; }

    void render(uint32_t* argb, uint32_t now) const;

    const jacce::epd::EpdRefreshPolicy& policy() const { return policy_; }
    void onRefreshDone(RefreshDone cb) { done_cb_ = std::move(cb); }

    jacce::epd::RefreshKind lastKind() const { return last_kind_; }
    const jacce::epd::Rect& lastArea() const { return last_area_; }
    uint32_t lastEndMs() const { return last_end_ms_; }

    int width() const { return w_; }
    int height() const { return h_; }

private:
    struct Active {
        jacce::epd::RefreshKind kind = jacce::epd::RefreshKind::None;
        jacce::epd::Rect area;
        uint32_t start = 0;
        uint32_t duration = 0;
    };

    void finish(uint32_t now);
    bool inArea(int x, int y, const jacce::epd::Rect& r) const {
        return x >= r.x1 && x <= r.x2 && y >= r.y1 && y <= r.y2;
    }

    int w_, h_;
    Timing timing_;
    jacce::epd::EpdRefreshPolicy policy_;
    std::vector<uint8_t> frame_;
    std::vector<uint8_t> shown_;
    std::vector<uint8_t> target_;
    std::vector<uint8_t> ghost_;
    bool have_frame_ = false;
    Active active_;
    RefreshDone done_cb_;
    jacce::epd::RefreshKind last_kind_ = jacce::epd::RefreshKind::None;
    jacce::epd::Rect last_area_;
    uint32_t last_end_ms_ = 0;
};
