#pragma once

#include <cstdint>

namespace jacce::hal {

struct GaugeReading {
    uint8_t soc_pct = 0;
    uint16_t voltage_mv = 0;
    int16_t current_ma = 0;
    int16_t avg_current_ma = 0;
    uint16_t remaining_mah = 0;
    int16_t temp_dc = 0;
    uint16_t full_mah = 0;
    uint16_t design_mah = 0;
    bool discharging = false;
    bool full = false;
    bool present = false;
    bool sleepFlag = false;
};

class FuelGauge {
public:
    // Display omits design capacity (design_mah = 0). All live fields are fresh.
    enum class Mode : uint8_t { Fresh, Display };
    // Optional discharge runtime in minutes. Unavailable values are UINT16_MAX.
    bool read(GaugeReading& out, Mode mode = Mode::Fresh, uint16_t* runtime = nullptr);
    uint16_t timeToEmpty();
    bool batteryVoltage(uint16_t& mv, bool& detected);

    uint8_t failedCmd() const { return failed_cmd_; }
    const char* failedStep() const { return failed_step_; }
    int failedCode() const { return failed_code_; }

private:
    uint8_t failed_cmd_ = 0;
    const char* failed_step_ = "";
    int failed_code_ = 0;
    bool words(uint8_t cmd, uint16_t* out, uint8_t count);
};

}
