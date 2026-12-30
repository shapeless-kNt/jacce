#pragma once

#include <cstdint>
#include "power/PowerTransition.h"

namespace jacce::hal {

class Xl9555;

class Haptics {
public:
    enum Effect : uint8_t {
        StrongClick = 1,
        DoubleClick = 10,
        TripleClick = 12,
        StrongBuzz = 14,
    };
    void configure(Xl9555& io, bool enabled);
    bool play(uint8_t effect);
    bool pulse(bool on);
    void stop();
    void service();
    bool busy();
    uint8_t deviceId() const { return id_; }
    bool ready() const { return ready_; }

private:
    bool begin(Xl9555& io);
    Xl9555* io_ = nullptr;
    bool wanted_ = false, cutPending_ = false;
    power::PowerTransition enable_, standby_;
    uint32_t started_ = 0;
    bool sequence_ = false, retryStop_ = false;
    bool stopping_ = false;
    bool ready_ = false;
    uint8_t id_ = 0;
};

}
