#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>

namespace jacce::ui {

class InputQueue {
public:
    static constexpr size_t kLimitPending = 64;

    void key(uint32_t k) {
        if (k != 0 && !(k & kTouchBit) && pending_.size() < kLimitPending) pending_.push_back(k);
    }

    void touch(uint8_t id) {
        if (pending_.size() < kLimitPending) pending_.push_back(kTouchBit | id);
    }

    template <class ShellKey, class ShellTouch>
    void pump(ShellKey&& shellKey, ShellTouch&& shellTouch) {
        while (!pending_.empty() && !for_lvgl_) {
            const uint32_t k = pending_.front();
            pending_.pop_front();
            if (k & kTouchBit) shellTouch(uint8_t(k & 0xFF));
            else if (!shellKey(k)) for_lvgl_ = k;
        }
    }

    bool nextForLvgl(uint32_t& k) {
        if (!for_lvgl_) return false;
        k = for_lvgl_;
        for_lvgl_ = 0;
        return true;
    }

    bool idle() const { return pending_.empty() && !for_lvgl_; }
    void clear() { pending_.clear(); for_lvgl_=0; }

private:
    static constexpr uint32_t kTouchBit = 0x80000000u;
    std::deque<uint32_t> pending_;
    uint32_t for_lvgl_ = 0;
};

}
