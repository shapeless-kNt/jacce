#pragma once

#include <cstdint>

namespace jacce::ui {

class TouchKeyFilter {
public:
    static constexpr uint8_t kKeys = 3;
    static constexpr uint32_t kSilenceMs = 300;
    static constexpr uint32_t kRepressMs = 250;

    bool key(uint8_t id, bool down, uint32_t now_ms) {
        last_report_ = now_ms;
        seen_ = true;
        if (id >= kKeys) return false;
        if (down == held_[id]) return false;
        held_[id] = down;
        if (!down) return false;
        if (acted_[id] && now_ms - acted_at_[id] < kRepressMs) return false;
        acted_[id] = true;
        acted_at_[id] = now_ms;
        return true;
    }

    void other(uint32_t now_ms) {
        last_report_ = now_ms;
        seen_ = true;
        release();
    }

    bool idle(uint32_t now_ms) {
        if (!seen_ || now_ms - last_report_ <= kSilenceMs) return false;
        seen_ = false;
        release();
        return true;
    }

    bool held(uint8_t id) const { return id < kKeys && held_[id]; }

private:
    void release() {
        for (bool& h : held_) h = false;
    }

    bool held_[kKeys] = {};
    bool acted_[kKeys] = {};
    uint32_t acted_at_[kKeys] = {};
    uint32_t last_report_ = 0;
    bool seen_ = false;
};

}
