#pragma once

#include <cstdint>
#include <atomic>
#include "hal/KeyboardMap.h"

namespace jacce::hal {

class Keyboard {
public:
    bool begin();

    uint32_t poll();
    bool held(char c) const {return c>='a'&&c<='z'&&(held_.load(std::memory_order_relaxed)&(1u<<(c-'a')));}
    uint32_t pressSequence()const{return presses_.load();}
    bool present() const { return present_; }

    void onKeys(void (*wake)()) { wake_ = wake; }

private:
    uint32_t readChip();
    static void taskMain(void* self);
    bool present_ = false;
    bool bus_ok_ = true;
    void (*wake_)() = nullptr;
    void* queue_ = nullptr;
    keymap::Decoder decoder_;
    std::atomic<uint32_t> held_{0},presses_{0};
};

}
