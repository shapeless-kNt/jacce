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
};

class FuelGauge {
public:
    bool read(GaugeReading& out);
    bool batteryVoltage(uint16_t& mv, bool& detected);

    uint8_t failedCmd() const { return failed_cmd_; }
    const char* failedStep() const { return failed_step_; }
    int failedCode() const { return failed_code_; }

private:
    uint8_t failed_cmd_ = 0;
    const char* failed_step_ = "";
    int failed_code_ = 0;
    bool word(uint8_t cmd, uint16_t& v);
};

}
