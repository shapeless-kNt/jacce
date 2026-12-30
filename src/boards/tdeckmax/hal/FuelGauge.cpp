#include "hal/FuelGauge.h"

#include <Wire.h>

#include "hal/I2cBus.h"

#include "config/BoardConfig.h"

namespace jacce::hal {

namespace {
// One BQ27220 on the shared bus. All callers hold I2cGuard, including
// the modem task. SLUSCB7A 7.3.1.3 requires 66 us at 400 kHz.
uint32_t lastStopUs;
struct VoltageSample {
    uint32_t at;
    uint16_t mv, flags;
    bool valid;
} voltage;
}

bool FuelGauge::words(uint8_t cmd, uint16_t* out, uint8_t count) {
    const uint32_t elapsed = micros() - lastStopUs;
    if (elapsed < 66) delayMicroseconds(66 - elapsed);
    Wire.beginTransmission(FUEL_GAUGE_ADDR);
    Wire.write(cmd);
    const uint8_t sent = Wire.endTransmission(false);
    const auto length = uint8_t(count * 2);
    const uint8_t got = sent ? 0 : Wire.requestFrom(uint8_t(FUEL_GAUGE_ADDR), length);
    lastStopUs = micros();
    if (got != length) {
        failed_cmd_ = cmd;
        failed_step_ = sent ? "write" : "read";
        failed_code_ = sent ? sent : got;
        return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        const uint8_t lo = Wire.read();
        out[i] = uint16_t(lo) | (uint16_t(Wire.read()) << 8);
    }
    return true;
}

bool FuelGauge::batteryVoltage(uint16_t& mv, bool& detected) {
    const jacce::hal::I2cGuard i2c;
    // TX diagnostics only. A start/end event can occur on the same tick
    // as another voltage sample. Do not query the gauge again at this rate.
    if (!voltage.valid || uint32_t(millis() - voltage.at) >= 500) {
        uint16_t pair[2];
        voltage.valid = false;
        if (!words(0x08, pair, 2)) return false;
        voltage = {millis(), pair[0], pair[1], true};
    }
    mv = voltage.mv;
    detected = (voltage.flags & (1u << 3)) != 0;
    return true;
}

// TI SLUUBD4A 2.11. Optional telemetry must never fail the safety read.
uint16_t FuelGauge::timeToEmpty() {
    const jacce::hal::I2cGuard i2c;
    uint16_t minutes;
    return words(0x16, &minutes, 1) ? minutes : UINT16_MAX;
}

bool FuelGauge::read(GaugeReading& out, Mode mode, uint16_t* runtime) {
    const jacce::hal::I2cGuard i2c;
    // SLUUBD4A table 2-1. Read only consecutive, defined command bytes.
    // Always fetch fresh voltage and temperature for the update guard.
    uint16_t live[4], capacity[4], soc, design = 0;
    if (runtime) *runtime = UINT16_MAX;
    // Keep temperature, voltage, flags and current in one transfer even
    // after TX. Splitting it adds another STOP and a 66 us bus guard.
    voltage.valid = false;
    if (!words(0x06, live, 4)) return false;
    const auto [temp, mv, st, cur] = live;
    // TimeToEmpty follows AverageCurrent at 0x16. Extend the same burst
    // only for a valid discharging battery on the runtime screen.
    const bool extended = runtime && (st & 8u) && mv && mv < 6000 && int16_t(cur) < 0 &&
                          words(0x10, capacity, 4);
    if (!extended && !words(0x10, capacity, 3)) return false;
    if (!words(0x2C, &soc, 1)) return false;
    if (mode == Mode::Fresh && !words(0x3C, &design, 1)) return false;
    if (extended) *runtime = capacity[3];
    const uint16_t rem = capacity[0], full = capacity[1], avg = capacity[2];
    voltage = {millis(), mv, st, true};
    out.avg_current_ma = int16_t(avg);
    out.remaining_mah = rem;
    out.temp_dc = int16_t(int32_t(temp) - 2731);
    out.soc_pct = soc > 100 ? 100 : uint8_t(soc);
    out.voltage_mv = mv;
    out.current_ma = int16_t(cur);
    out.full_mah = full;
    out.design_mah = design;
    out.discharging = st & (1u << 0);
    out.present = st & (1u << 3);
    // SLUUBD4A table 2-6. Temporarily clear during ADC conversions.
    out.sleepFlag = st & (1u << 12);
    out.full = st & (1u << 9);
    return true;
}

}
