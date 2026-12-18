#pragma once

#include <cstdint>
#include <mutex>

namespace jacce::hal {

class Xl9555 {
public:
    bool present();
    bool readInputs(uint16_t& v);
    bool readOutputs(uint16_t& v);
    bool readConfig(uint16_t& v);

    bool apply(uint16_t outputs, uint16_t config);
    bool set(uint8_t pin, bool high);
    uint16_t outputs() const { return out_; }

private:
    bool write16(uint8_t reg, uint16_t v);
    bool read16(uint8_t reg, uint16_t& v);
    uint16_t out_ = 0xFFFF;
    std::mutex mtx_;
};

bool expanderSafeDefaults(Xl9555& io);

}
