#pragma once
#include <Arduino.h>
#include <atomic>
#include <cassert>
namespace jacce::fw::pm {
enum class Hold { Ssh };
inline std::atomic<bool> awake{false};
inline std::atomic<unsigned> waits{0};
inline void hold(Hold,bool value) {
    const bool previous=awake.exchange(value);
    assert(previous!=value);
}
inline void receiveWait(Hold owner,unsigned ms) {
    assert(ms==30);
    hold(owner,false);
    ++waits;
    vTaskDelay(ms);
    hold(owner,true);
}
}
