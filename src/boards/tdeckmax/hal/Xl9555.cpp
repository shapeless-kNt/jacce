#include "hal/Xl9555.h"

#include <Arduino.h>
#include <Wire.h>

#include "hal/I2cBus.h"

#include "config/BoardConfig.h"

namespace jacce::hal {

namespace {
constexpr uint8_t kRegInput0 = 0x00;
constexpr uint8_t kRegOutput0 = 0x02;
constexpr uint8_t kRegConfig0 = 0x06;

constexpr uint16_t pinBit(uint8_t pin) { return uint16_t(1u << pin); }
constexpr uint16_t kSafeOutputs = pinBit(XL9555_LORA_EN) |
                                  pinBit(XL9555_LORA_SEL) | pinBit(XL9555_TOUCH_RST) | pinBit(XL9555_KB_RST);

constexpr uint16_t kUsedPins = 0x07FF;
constexpr uint16_t kSafeConfig = uint16_t(~kUsedPins);
}

// A transient NACK during the first probe must not leave the cache full
// of ones. Otherwise the next unrelated write could press PWRKEY.
Xl9555::Xl9555() : out_(kSafeOutputs) {}

bool Xl9555::write16(uint8_t reg, uint16_t v) {
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(XL9555_ADDR);
    Wire.write(reg);
    Wire.write(uint8_t(v & 0xFF));
    Wire.write(uint8_t(v >> 8));

    return Wire.endTransmission() == 0;
}

bool Xl9555::read16(uint8_t reg, uint16_t& v) {
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(XL9555_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(uint8_t(XL9555_ADDR), uint8_t(2)) != 2) return false;
    const uint8_t lo = Wire.read();
    const uint8_t hi = Wire.read();
    v = uint16_t(lo | (hi << 8));
    return true;
}

bool Xl9555::present() {
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(XL9555_ADDR);
    return Wire.endTransmission() == 0;
}
bool Xl9555::readInputs(uint16_t& v) { return read16(kRegInput0, v); }
bool Xl9555::readOutputs(uint16_t& v) { return read16(kRegOutput0, v); }
bool Xl9555::readConfig(uint16_t& v) { return read16(kRegConfig0, v); }

bool Xl9555::apply(uint16_t outputs, uint16_t config) {
    std::lock_guard<std::mutex> g(mtx_);
    if (!write16(kRegOutput0, outputs)) return false;
    out_ = outputs;
    return write16(kRegConfig0, config);
}

bool Xl9555::set(uint8_t pin, bool high) {
    if (pin >= 16) return false;
    std::lock_guard<std::mutex> g(mtx_);
    const uint16_t v = high ? uint16_t(out_ | pinBit(pin)) : uint16_t(out_ & ~pinBit(pin));
    // P0 carries the converter enable, P1 carries PWRKEY. Address just the
    // relevant port, even if a previous I2C transaction was interrupted.
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(XL9555_ADDR);
    Wire.write(uint8_t(kRegOutput0 + (pin >> 3)));
    Wire.write(uint8_t(pin < 8 ? v : v >> 8));
    // A lost ACK on release must not cause another P1 write (e.g. audio
    // select) to reassert PWRKEY from the cached value. The same applies
    // to the requested power-off state on P0.
    if (!high && (pin == XL9555_MODEM_PWRKEY || pin == XL9555_MODEM_EN || pin == XL9555_MOTOR_EN ||
                  pin == XL9555_AMP_EN || pin == XL9555_GPS_EN || pin == XL9555_IMU_1V8_EN)) out_ = v;
    if (Wire.endTransmission() != 0) return false;
    out_ = v;
    return true;
}

// Only when LTE is explicitly disabled, including offline boot. Recovery
// must preserve P01..P07 even if initialisation never populated out_.
bool Xl9555::confirmModemOff(bool recover) {
    std::lock_guard<std::mutex> g(mtx_);
    constexpr uint16_t en = pinBit(XL9555_MODEM_EN);
    uint16_t out, cfg, in;
    out_ &= ~en;
    if (!readOutputs(out) || !readConfig(cfg)) return false;
    if (out & en) {
        if (!recover) return false;
        static_assert(XL9555_MODEM_EN == 0);
        {
            const I2cGuard lock;
            Wire.beginTransmission(XL9555_ADDR);
            Wire.write(kRegOutput0);
            Wire.write(uint8_t(out & ~en));
            if (Wire.endTransmission() != 0) return false;
        }
        if (!readOutputs(out) || (out & en)) return false;
    }
    if ((cfg & en) && (!write16(kRegConfig0, uint16_t(cfg & ~en)) ||
                       !readConfig(cfg) || (cfg & en))) return false;
    return readInputs(in) && !(in & en);
}

Xl9555::ModemRail Xl9555::sustainModem() {
    constexpr uint16_t en = pinBit(XL9555_MODEM_EN), key = pinBit(XL9555_MODEM_PWRKEY);
    std::lock_guard<std::mutex> g(mtx_);
    uint16_t cfg = 0, outputs = 0;
    if (!readConfig(cfg) || !readOutputs(outputs)) return ModemRail::Unknown;
    const bool reset = (cfg & kUsedPins) != 0;
    const bool disabled = !(outputs & en);
    const bool held = outputs & key;
    if (!reset && !disabled && !held) {
        // A release can be physically applied despite a lost I2C ACK.
        out_ = uint16_t((out_ | en) & ~key);
        return ModemRail::Ready;
    }

    // On XL9555 reset, a high output latch can be a floating *input*.
    // Reload our managed latch values before restoring their directions.
    // A held PWRKEY must never be copied back during later audio changes.
    out_ = uint16_t((out_ | en) & ~key);
    const uint16_t target = uint16_t((out_ & kUsedPins) | (outputs & ~kUsedPins));
    if (!write16(kRegOutput0, target) ||
        (reset && !write16(kRegConfig0, uint16_t(cfg & ~kUsedPins))) ||
        !readConfig(cfg) || !readOutputs(outputs) ||
        (cfg & kUsedPins) || (outputs & (en | key)) != en) return ModemRail::RestoreFailed;
    return reset ? ModemRail::Reconfigured : disabled ? ModemRail::Enabled : ModemRail::Released;
}

bool expanderSafeDefaults(Xl9555& io, bool keepLiveModem, bool powerImu) {
    if (!io.present()) {
        Serial.println("[io] XL9555 not found at 0x20");
        return false;
    }
    uint16_t in = 0, cfg = 0, latched = 0;
    const bool sampled = io.readInputs(in) && io.readConfig(cfg);
    if (sampled)
        Serial.printf("[io] before init: inputs P0=0x%02X P1=0x%02X, config P0=0x%02X P1=0x%02X (Q23 evidence)\n",
                      in & 0xFF, in >> 8, cfg & 0xFF, cfg >> 8);
    // The host may restart while the modem is still registered. An XL9555
    // reset leaves input pins and high latches, which are not evidence of EN.
    // Carry only P00 across the reset. Always release P10 before enabling it.
    constexpr uint16_t en = pinBit(XL9555_MODEM_EN);
    const bool live = keepLiveModem && sampled && !(cfg & en) && (in & en) &&
                      io.readOutputs(latched) && (latched & en);
    const uint16_t target = kSafeOutputs | (live ? en : 0) | (powerImu ? pinBit(XL9555_IMU_1V8_EN) : 0);
    if (!io.apply(target, kSafeConfig)) {
        Serial.println("[io] XL9555 write failed");
        return false;
    }
    uint16_t out = 0;
    if (!io.readOutputs(out) || !io.readConfig(cfg) || !io.readInputs(in)) return false;
    Serial.printf("[io] safe defaults: outputs P0=0x%02X P1=0x%02X config P0=0x%02X P1=0x%02X inputs P0=0x%02X "
                  "P1=0x%02X modem EN %s\n",
                  out & 0xFF, (out >> 8) & 0x07, cfg & 0xFF, cfg >> 8, in & 0xFF, in >> 8,
                  live ? "retained" : "off");
    return (out & kUsedPins) == target && cfg == kSafeConfig &&
           ((in ^ target) & (en | pinBit(XL9555_MODEM_PWRKEY))) == 0;
}

}
