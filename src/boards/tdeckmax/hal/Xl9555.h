#pragma once

#include <cstdint>
#include <mutex>

namespace jacce::hal {

class Xl9555 {
public:
    Xl9555();
    enum class ModemRail { Ready, Unknown, RestoreFailed, Released, Enabled, Reconfigured };
    bool present();
    bool readInputs(uint16_t& v);
    bool readOutputs(uint16_t& v);
    bool readConfig(uint16_t& v);

    bool apply(uint16_t outputs, uint16_t config);
    bool set(uint8_t pin, bool high);
    // Only the modem owner may use this, with EN requested and the
    // intentional power-on pulse already released.
    ModemRail sustainModem();
    bool confirmModemOff(bool recover = false);
    uint16_t outputs() const { std::lock_guard<std::mutex> g(mtx_); return out_; }

private:
    bool write16(uint8_t reg, uint16_t v);
    bool read16(uint8_t reg, uint16_t& v);
    uint16_t out_;
    mutable std::mutex mtx_;
};

// Preserve a confirmed live modem rail only on an ordinary, radio-enabled boot.
// P02 starts low until GPSManager has a consumer. P03 follows the
// motion policy before any optional service or storage startup.
bool expanderSafeDefaults(Xl9555& io, bool keepLiveModem, bool powerImu);

}
