#include "hal/Haptics.h"

#include <Arduino.h>
#include <Wire.h>

#include "hal/I2cBus.h"

#include "config/BoardConfig.h"
#include "hal/Xl9555.h"

namespace jacce::hal {
namespace {

constexpr uint8_t kStatus = 0x00, kMode = 0x01, kRtpIn = 0x02, kLibrary = 0x03, kWaveSeq1 = 0x04, kWaveSeq2 = 0x05,
                  kGo = 0x0C, kOverdrive = 0x0D, kSustainPos = 0x0E, kSustainNeg = 0x0F, kBreak = 0x10,
                  kAudioLimit = 0x13, kFeedback = 0x1A, kControl3 = 0x1D;
constexpr uint8_t kStandby = 0x40;

bool w(uint8_t reg, uint8_t v) {
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(HAPTIC_I2C_ADDR);
    Wire.write(reg);
    Wire.write(v);
    return Wire.endTransmission() == 0;
}

bool r(uint8_t reg, uint8_t& v) {
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(HAPTIC_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(uint8_t(HAPTIC_I2C_ADDR), uint8_t(1)) != 1) return false;
    v = Wire.read();
    return true;
}

}

bool Haptics::begin(Xl9555& io) {
    if (!io.set(XL9555_MOTOR_EN, true)) { ready_ = false; return false; }
    delay(2);
    uint8_t st = 0, fb = 0, c3 = 0;
    bool ok = r(kStatus, st);
    id_ = st >> 5;
    ok = ok && w(kMode, 0x00) && w(kRtpIn, 0x00) && w(kWaveSeq1, StrongClick) && w(kWaveSeq2, 0) &&
         w(kOverdrive, 0) && w(kSustainPos, 0) && w(kSustainNeg, 0) && w(kBreak, 0) && w(kAudioLimit, 0x64);
    ok = ok && r(kFeedback, fb) && w(kFeedback, fb & 0x7F);
    ok = ok && r(kControl3, c3) && w(kControl3, c3 | 0x20);
    uint8_t mode = 0;
    ok = ok && w(kLibrary, 1) && w(kMode, kStandby) && r(kMode, mode) && (mode & kStandby);
    ready_ = ok;
    sequence_ = retryStop_ = false;
    standby_.record(false, ok, millis());
    stopping_ = false;
    Serial.printf("[haptic] DRV2605 %s (device id %u)\n", ok ? "ready" : "NOT ready", unsigned(id_));
    return ok;
}

bool Haptics::play(uint8_t effect) {
    if (!ready_) return false;
    stopping_ = sequence_ = retryStop_ = false;
    standby_ = {};
    if (w(kMode, 0x00) && w(kWaveSeq1, effect) && w(kWaveSeq2, 0) && w(kGo, 1)) {
        started_ = millis();
        sequence_ = true;
        return true;
    }
    stop();
    return false;
}

bool Haptics::pulse(bool on) {
    if (!ready_) return false;
    if (!on) { stop(); return true; }
    stopping_ = sequence_ = retryStop_ = false;
    standby_ = {};
    if (w(kGo, 0) && w(kRtpIn, 0) && w(kMode, 5) && w(kRtpIn, 48)) return true;
    stop();
    return false;
}

void Haptics::stop() {
    if (!ready_ || standby_.confirmedOff()) return;
    sequence_ = false;
    stopping_ = true;
    service();
}

void Haptics::configure(Xl9555& io, bool enabled) {
    if (io_ && wanted_ == enabled) return;
    const bool initial = !io_;
    io_ = &io;
    wanted_ = enabled;
    if (initial && !enabled) {
        uint16_t in;
        if (io.readInputs(in) && !(in & (1u << XL9555_MOTOR_EN))) {
            enable_.record(false, true, millis());
            return;
        }
    }
    if (!enabled) {
        ready_ = stopping_ = false;
        cutPending_ = true;
    }
    service();
}

void Haptics::service() {
    // Library effects have a finite GO sequence. Alarm RTP is controlled
    // separately by the notification pattern, without this deadline.
    if (ready_ && sequence_ && millis() - started_ >= 2000u) {
        sequence_ = false;
        stopping_ = true;
    }
    if (ready_ && stopping_ && standby_.due(false, millis())) {
        // Attempt standby even if a preceding transaction was NACKed.
        w(kRtpIn, 0);
        w(kGo, 0);
        uint8_t mode = 0;
        const bool ok = w(kMode, kStandby) && r(kMode, mode) && (mode & kStandby);
        standby_.record(false, ok, millis());
        stopping_ = !ok;
        if (!ok && retryStop_) {
            // The driver may still be active. Reuse the verified shutdown
            // path even if vibrations remain enabled in preferences.
            ready_ = stopping_ = false;
            cutPending_ = true;
            enable_ = {};
        }
        retryStop_ = !ok;
    }
    if (io_ && enable_.due(wanted_, millis())) {
        // A partial init may have cleared STANDBY. Always finish a
        // pending shutdown before attempting to initialise again.
        const bool recovering = cutPending_;
        if (wanted_ && !recovering) cutPending_ = !begin(*io_);
        if (cutPending_) {
            uint16_t in;
            // Silence RTP even if the expander is unavailable.
            w(kMode, kStandby);
            cutPending_ = !io_->set(XL9555_MOTOR_EN, false) || !io_->readInputs(in) ||
                          (in & (1u << XL9555_MOTOR_EN));
        }
        if (wanted_ && recovering && !cutPending_) {
            enable_.record(false, true, millis());
            return;
        }
        enable_.record(wanted_, wanted_ ? ready_ : !cutPending_, millis());
    }
}

bool Haptics::busy() {
    if (!ready_ || stopping_ || !sequence_) return false;
    if (millis() - started_ >= 2000u) { stop(); return false; }
    uint8_t go = 0;
    if (r(kGo, go) && (go & 1)) return true;
    stop();
    return false;
}

}
