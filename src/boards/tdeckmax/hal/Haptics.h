#pragma once

#include <cstdint>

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
    bool begin(Xl9555& io);
    bool play(uint8_t effect);
    bool pulse(bool on);
    void stop();
    bool busy();
    uint8_t deviceId() const { return id_; }
    bool ready() const { return ready_; }

private:
    bool ready_ = false;
    uint8_t id_ = 0;
};

}
