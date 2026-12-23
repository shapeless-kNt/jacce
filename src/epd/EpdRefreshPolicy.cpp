#include "EpdRefreshPolicy.h"

#include <algorithm>

namespace jacce::epd {

void Rect::join(const Rect& o) {
    if (o.empty()) return;
    if (empty()) {
        *this = o;
        return;
    }
    x1 = std::min(x1, o.x1);
    y1 = std::min(y1, o.y1);
    x2 = std::max(x2, o.x2);
    y2 = std::max(y2, o.y2);
}

void EpdRefreshPolicy::markDirty(const Rect& r, uint32_t now_ms) {
    if (r.empty()) return;
    if (!pending_) first_change_ms_ = now_ms;
    pending_ = true;
    last_change_ms_ = now_ms;
    dirty_.join(r);
    if (typingActive(now_ms) || (interacting_ && now_ms-interaction_last_ms_<cfg_.interaction_ms)) urgent_pending_=true;
}

void EpdRefreshPolicy::requestFull(uint32_t now_ms) {
    full_requested_ = true;
    markDirty(Rect{0, 0, int16_t(cfg_.width - 1), int16_t(cfg_.height - 1)}, now_ms);
}

void EpdRefreshPolicy::typing(uint32_t now_ms) {
    typing_ = true;
    typing_last_ms_ = now_ms;
    interaction(now_ms);
}

void EpdRefreshPolicy::interaction(uint32_t now_ms) {
    interacting_=true;
    interaction_last_ms_=now_ms;
    if(pending_) urgent_pending_=true;
}

void EpdRefreshPolicy::reconcile(const Rect& actual,uint32_t changed) {
    if(!pending_ || full_requested_) return;
    dirty_=actual;
    changed_=changed;
    if(actual.empty()) {
        opportunity_=false;
        pending_=false;
        urgent_pending_=false;
    }
}

RefreshRequest EpdRefreshPolicy::poll(uint32_t now_ms, bool panel_busy) {
    RefreshRequest req;
    if(opportunity_ && now_ms-event_ms_>cfg_.event_ms) opportunity_=false;
    if (!pending_ || panel_busy) return req;
    const bool typing=typingActive(now_ms);
    const bool interacting=interacting_ && now_ms-interaction_last_ms_<cfg_.interaction_ms;
    if(!typing) typing_=false;
    if(!interacting) interacting_=false;
    const bool urgent=urgent_pending_||typing||interacting;

    const uint32_t settle=full_requested_?cfg_.settle_ms:
        urgent?(typing?cfg_.typing_settle_ms:0):cfg_.settle_ms;
    const bool settled=now_ms-last_change_ms_>=settle;
    const bool overdue=now_ms-first_change_ms_>=cfg_.max_defer_ms;
    if(!settled&&!overdue)return req;
    // Count actual ink transitions only once, on dispatch. A minute tick
    // and a battery icon can span the whole screen with very few changes.
    const uint32_t budget=uint32_t(cfg_.width)*cfg_.height*cfg_.changed_screens;
    const bool due=now_ms-last_clean_ms_>=cfg_.min_clean_ms && accumulated_>=budget;
    const bool clean=due && opportunity_ && (!arcade_ || game_event_) && !typing;
    if(full_requested_ || clean) {
        req.kind=RefreshKind::Full;
        req.area=Rect{0,0,int16_t(cfg_.width-1),int16_t(cfg_.height-1)};
        accumulated_=0;
        last_clean_ms_=now_ms;
        ++full_total_;
    } else {
        req.kind=RefreshKind::Partial;
        req.area=dirty_;
        accumulated_+=std::min(budget-accumulated_,changed_);
        ++partial_total_;
    }
    opportunity_=false;
    changed_=0;
    dirty_=Rect{};pending_=false;full_requested_=false;urgent_pending_=false;
    return req;
}

}
