#pragma once

#include <cstdint>

namespace jacce::hal {

class Xl9555;

struct TouchReport {
    bool key = false;
    uint8_t key_id = 0;
    bool key_down = false;
    bool down = false;
    uint16_t x = 0, y = 0;
};

class Touch {
public:
    bool begin(Xl9555& io);

    bool poll(TouchReport& out);
    bool ready() const { return ready_; }

    bool lowPowerScan(bool on);

private:
    bool ready_ = false;
};

}
