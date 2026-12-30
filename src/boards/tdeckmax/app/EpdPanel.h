#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "EpdRefreshPolicy.h"

namespace jacce::fw {

class EpdPanel {
public:
    EpdPanel(int16_t width, int16_t height);

    bool begin();
    // Single UI consumer. A racing completion either sees this request
    // or leaves busy_ false, so the caller keeps its short timeout.
    bool wakeWhenDone(void (*wake)()) {
        completion_.store(wake);
        if (busy_.load()) return true;
        completion_.store(nullptr);
        return false;
    }

    void setFrame(const uint8_t* ink, const epd::Rect& redrawn, uint32_t now_ms);
    void transition(uint32_t now,bool game){policy_.transition(now,game);}
    void arcade(bool on){policy_.arcade(on);}
    void requestFull(uint32_t now_ms) { policy_.requestFull(now_ms); }
    void typing(uint32_t now_ms) { policy_.typing(now_ms); }
    void interaction(uint32_t now_ms) { policy_.interaction(now_ms); }

    void tick(uint32_t now_ms);

    bool idle(uint32_t now_ms) const { return !busy(now_ms) && !retry_.load() && !policy_.pending(); }

    const epd::EpdRefreshPolicy& policy() const { return policy_; }

private:
    void start(const epd::RefreshRequest& r, uint32_t now_ms);
    static void taskMain(void* self);
    void runJob();

    bool busy(uint32_t now_ms) const {
        return busy_.load(std::memory_order_acquire) || (busy_timed_ && int32_t(busy_until_ - now_ms) > 0);
    }

    struct Job {
        bool full = false;
        int16_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        uint32_t partial_count=0, full_count=0;
    };

    int16_t w_, h_;
    std::vector<uint8_t> frame_;
    std::vector<uint8_t> dispatched_;
    epd::EpdRefreshPolicy policy_;
    uint32_t busy_until_ = 0;
    bool busy_timed_ = false;
    bool have_frame_ = false;
    bool ready_ = false;
    void* task_ = nullptr;
    Job job_;
    std::atomic<void (*)()> completion_{nullptr};
    std::atomic<bool> busy_{false}, retry_{false};
};

}
