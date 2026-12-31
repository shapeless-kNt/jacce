#include "hal/Keyboard.h"
#include "hal/KeyboardRecovery.h"
#include "power/WakeStats.h"
#include "hal/KeyboardMap.h"

#include <Adafruit_TCA8418.h>
#include <Arduino.h>
#include <Wire.h>

#include "hal/I2cBus.h"
#include <freertos/FreeRTOS.h>
#include <freertos/idf_additions.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <lvgl.h>

#include "Shell.h"
#include "app/PowerManager.h"
#include "config/BoardConfig.h"

namespace jacce::hal {
namespace {

using namespace keymap;

Adafruit_TCA8418 tca;

int keyRegister(uint8_t reg) {
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(KB_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return -1;
    if (Wire.requestFrom(uint8_t(KB_I2C_ADDR), uint8_t(1)) != 1) return -1;
    return Wire.read();
}

int eventCount() {
    const int value = keyRegister(0x03);
    return value < 0 ? -1 : value & 0x0F;
}

bool keyIrqConfigured(bool repair = false) {
    const jacce::hal::I2cGuard i2c;
    const int cfg = keyRegister(TCA8418_REG_CFG);
    if (cfg < 0) return false;
    if (cfg & TCA8418_REG_CFG_KE_IEN) return true;
    if (!repair) return false;

    // Preserve all other CFG bits. Never clear INT or consume a queued
    // event here. Only trust the new configuration after readback.
    const uint8_t expected = uint8_t(cfg | TCA8418_REG_CFG_KE_IEN);
    Wire.beginTransmission(KB_I2C_ADDR);
    const bool sent = Wire.write(uint8_t(TCA8418_REG_CFG)) == 1 && Wire.write(expected) == 1;
    return Wire.endTransmission(true) == 0 && sent && keyRegister(TCA8418_REG_CFG) == expected;
}

int readKeyEvent(){
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(KB_I2C_ADDR);
    Wire.write(uint8_t(TCA8418_REG_KEY_EVENT_A));
    if(Wire.endTransmission(false)!=0||Wire.requestFrom(uint8_t(KB_I2C_ADDR),uint8_t(1))!=1)return -1;
    return Wire.read();
}

constexpr UBaseType_t kQueueLen = 64;
constexpr uint32_t kPollMs = 10;

constexpr uint32_t kSafetyMs = 250, kProvenMs = 2000;
constexpr int kStuckPasses = 20;

SemaphoreHandle_t kbdWake = nullptr;
void IRAM_ATTR onKbdInt() {
    jacce::fw::pm::maskFromIsr(KB_INT);
    BaseType_t higher = pdFALSE;
    if (kbdWake) xSemaphoreGiveFromISR(kbdWake, &higher);
    if (higher == pdTRUE) portYIELD_FROM_ISR();
}
constexpr uint32_t kTaskStack = 3072;
constexpr UBaseType_t kTaskPriority = 3;

}

bool Keyboard::begin() {
    const jacce::hal::I2cGuard i2c;
    present_ = tca.begin(KB_I2C_ADDR, &Wire);
    if (!present_) return false;
    tca.matrix(kRows, kCols);

    for(unsigned i=0;i<16;++i){const int n=eventCount();if(n<=0)break;if(readKeyEvent()<0)break;}
    tca.writeRegister(TCA8418_REG_INT_STAT,0x1F);

    keyIrqConfigured(true);
    pinMode(KB_INT, INPUT_PULLUP);

    kbdWake = xSemaphoreCreateBinary();
    auto q = xQueueCreateWithCaps(kQueueLen, sizeof(uint32_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    queue_ = q;
    if (!q || !kbdWake || xTaskCreatePinnedToCoreWithCaps(taskMain, "kbd", kTaskStack, this, kTaskPriority, nullptr, 1,
                                              MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        queue_ = nullptr;
        if (q) vQueueDeleteWithCaps(q);
        if (kbdWake) { vSemaphoreDelete(kbdWake); kbdWake=nullptr; }
        Serial.println("[kbd] no reader task: keys are read by the UI loop");
    }
    return true;
}

void Keyboard::setPaused(bool pause) {
    if (!present_ || paused()==pause) return;
    ++requested_;
    if (kbdWake) xSemaphoreGive(kbdWake);
    else retryAt_=0;
}

bool Keyboard::syncMatrix() {
    const uint32_t target=requested_.load();
    const bool enable=!(target&1u);
    decoder_={};
    held_.store(0);
    if (queue_) xQueueReset(static_cast<QueueHandle_t>(queue_));
    const I2cGuard lock;
    // No keypad rows/columns means no scanning. Keep the controller and
    // shared I2C bus powered, with the unused lines in their input mode.
    constexpr uint8_t regs[]={TCA8418_REG_KP_GPIO_1,TCA8418_REG_KP_GPIO_2,TCA8418_REG_KP_GPIO_3};
    for (auto reg:regs) tca.writeRegister(reg,0);
    for (auto reg:regs) if (keyRegister(reg)!=0) return false;
    // Discard both edges and any held modifiers before accepting PIN input.
    for (unsigned i=0;i<16;++i) {
        const int n=eventCount();
        if (n<0 || (n && readKeyEvent()<0)) return false;
        if (!n) break;
    }
    if (eventCount()!=0) return false;
    tca.writeRegister(TCA8418_REG_INT_STAT,0x1F);
    if (enable) {
        tca.matrix(kRows,kCols);
        constexpr unsigned rows=(1u<<kRows)-1, cols=(1u<<kCols)-1;
        if (keyRegister(regs[0])!=int(rows) || keyRegister(regs[1])!=int(cols&255) ||
            keyRegister(regs[2])!=int(cols>>8)) return false;
        keyIrqConfigured(true);
    }
    applied_.store(target);
    return true;
}

void Keyboard::taskMain(void* self) {
    auto* kb = static_cast<Keyboard*>(self);
    auto q = static_cast<QueueHandle_t>(kb->queue_);

    uint32_t failSince = 0, failReads = 0;
    bool attached = false, byInt = false, configured = false;
    KeyboardRecovery recovery;
    int lowPasses = 0;
    unsigned emptyLow = 0;
    for (;;) {
        if (kb->pending()) {
            if (attached) jacce::fw::pm::wakeDetach(KB_INT);
            attached=byInt=configured=false;
            recovery={};
            lowPasses=0;
            emptyLow=0;
            if (!kb->syncMatrix()) xSemaphoreTake(kbdWake,pdMS_TO_TICKS(250));
            continue;
        }
        if (kb->paused()) {
            xSemaphoreTake(kbdWake,portMAX_DELAY);
            continue;
        }
        kb->bus_ok_ = true;
        const auto before = kb->pressSequence();
        bool any = false, drained = false;
        while (const uint32_t k = kb->readChip(&drained)) {
            any = true;
            if (xQueueSend(q, &k, 0) != pdTRUE) break;
        }
        const bool activity = any || before != kb->pressSequence();
        // Publish the queued keys and modifier state before waking the UI.
        if (kb->pending()) continue;
        if (activity && kb->wake_) kb->wake_();
        if (activity && byInt && kb->bus_ok_ && !recovery.proven) {
            recovery.proven = true;
            Serial.println("[kbd] keys arrive through INT");
        }
        byInt = false;
        if (!kb->bus_ok_) {
            emptyLow = 0;
            recovery.proven = false;
            // The TCA can hold INT low until the bus is usable again.
            // Masking the ISR alone leaves light-sleep wake armed.
            if (attached) {
                jacce::fw::pm::wakeDetach(KB_INT);
                attached = false;
            }
            if (!failReads++) failSince = millis();
            vTaskDelay(pdMS_TO_TICKS(failReads < 5 ? 100 : 250));
            continue;
        }
        if (failReads) {
            Serial.printf("[kbd] TCA8418 (0x%02X) did not answer for %lu ms (%lu reads failed); answering again\n",
                          KB_I2C_ADDR, (unsigned long)(millis() - failSince), (unsigned long)failReads);
            failReads = 0;
        }
        const bool retrying = recovery.polling;
        if (retrying) {
            power::wakeCounters.add(power::KeyFallback);
            // Even with the MCU interrupt detached, the controller
            // latches INT until acknowledged after draining its FIFO.
            // After repeated empty clears on a stuck line, keep checking
            // the FIFO at full rate but retry the clear every eighth poll.
            // A release-only batch also needs an immediate acknowledgement.
            bool high = digitalRead(KB_INT) != LOW;
            if (drained || high) emptyLow = 0;
            if (!high && (emptyLow < 8 || emptyLow % 8 == 0)) {
                const jacce::hal::I2cGuard i2c;
                tca.writeRegister(TCA8418_REG_INT_STAT, 0x1F);
                high = digitalRead(KB_INT) != LOW;
            }
            if (!high && !drained) ++emptyLow;
            else emptyLow = 0;
            const auto ms = recovery.pollMs(millis(), activity, high, kbdWake != nullptr);
            if (ms) {
                vTaskDelay(pdMS_TO_TICKS(ms));
                continue;
            }
            // Discard a token left by a previous attachment, never a FIFO event.
            xSemaphoreTake(kbdWake, 0);
            lowPasses = 0;
        }
        {

            const jacce::hal::I2cGuard i2c;
            tca.writeRegister(TCA8418_REG_INT_STAT, 0x1F);
        }
        if (digitalRead(KB_INT) == LOW) {
            if (++lowPasses >= kStuckPasses) {
                recovery.fault(millis());
                if (attached) jacce::fw::pm::wakeDetach(KB_INT);
                attached = false;
                Serial.println("[kbd] INT held low, polling");
            }
            vTaskDelay(pdMS_TO_TICKS(kPollMs));
            continue;
        }
        lowPasses = 0;
        // Drain retained events and clear INT before arming the level.
        // A held line takes the polling path without ever attaching an ISR.
        if (!attached) {
            configured = keyIrqConfigured();
            attached = jacce::fw::pm::wakeAttach(KB_INT, false, onKbdInt);
            if (!attached) {
                jacce::fw::pm::wakeDetach(KB_INT);
                recovery.fault(millis(), retrying);
                continue;
            }
        } else if (!jacce::fw::pm::rearm(KB_INT, false)) {
            jacce::fw::pm::wakeDetach(KB_INT);
            attached = false;
            recovery.fault(millis());
            continue;
        }
        // A key can arrive after the final empty FIFO read but before
        // clearing INT. Recheck once with the level armed. Do not mark
        // this as IRQ delivery. Yield even if a faulty count persists.
        const int retained = eventCount();
        if (retained > 0) {
            vTaskDelay(pdMS_TO_TICKS(kPollMs));
            continue;
        }
        if (retained < 0) configured = recovery.proven = false;
        unsigned probesUntilVerify = 8, clean = 0;
        // An empty safety probe does not need another FIFO read, a
        // write-one-to-clear or IRQ rearming. Keep the semaphore armed.
        for (;;) {
            if (kb->pending()) break;
            const auto tick = xTaskGetTickCount();
            const auto grid = kb->share_.load(std::memory_order_relaxed);
            const bool idle = grid != 0;
            const bool canExtend = configured && grid == 1000 && !recovery.proven;
            if (!canExtend) clean = 0;
            const uint32_t period = recovery.proven ? kProvenMs :
                clean == 8 ? 1000u : configured && idle ? 500u : kSafetyMs;
            const auto timeout = power::idleTicks(tick, pdMS_TO_TICKS(period));
            power::deadlines.arm(power::DueKey, tick, timeout);
            byInt = xSemaphoreTake(kbdWake, timeout) == pdTRUE;
            power::deadlines.clear(power::DueKey);
            if (byInt) break;
            power::wakeCounters.add(power::KeyTimeout);
            const bool low = digitalRead(KB_INT) == LOW;
            const int count = low ? 0 : eventCount();
            if (count < 0) {
                configured = recovery.proven = false;
                break;
            }
            if (!low && !count) {
                // A level ISR masks itself before posting. Preserve a racing
                // token, otherwise rearm through the normal outer loop.
                if (!jacce::fw::pm::wakeArmed(KB_INT, false)) {
                    byInt = xSemaphoreTake(kbdWake, 0) == pdTRUE;
                    if (!byInt) recovery.proven = false;
                    break;
                }
                // Recheck the controller once before extending a quiet wait.
                // This does not count as a key delivered through the ISR.
                if (canExtend && clean < 8 && ++clean == 8 && !keyIrqConfigured()) {
                    configured = false;
                    probesUntilVerify = 8;
                    continue;
                }
                // A transient I2C error must not pin the idle task at
                // 250 ms until the next key. Only reuse existing wakes.
                if (idle && !configured && !recovery.proven && --probesUntilVerify == 0) {
                    configured = keyIrqConfigured(true);
                    probesUntilVerify = 64;
                }
                continue;
            }
            // Accept an IRQ coincident with timeout. A low level alone
            // cannot prove delivery and must not preserve a long wait.
            byInt = xSemaphoreTake(kbdWake, 0) == pdTRUE;
            if (byInt) break;
            recovery.fault(millis());
            jacce::fw::pm::wakeDetach(KB_INT);
            attached = false;
            Serial.println("[kbd] missed INT, polling");
            break;
        }
    }
}

uint32_t Keyboard::poll() {
    if (!present_) return 0;
    if (pending()) {
        if (queue_ || (retryAt_ && int32_t(millis()-retryAt_)<0)) return 0;
        if (!syncMatrix()) { retryAt_=millis()+250; return 0; }
        retryAt_=0;
    }
    if (paused()) return 0;
    if (!queue_) return readChip();
    uint32_t k = 0;
    return xQueueReceive(static_cast<QueueHandle_t>(queue_), &k, 0) == pdTRUE ? k : 0;
}

uint32_t Keyboard::readChip(bool* drained) {
    const jacce::hal::I2cGuard i2c;
    for (unsigned attempt=0;attempt<16;++attempt) {
        const int n = eventCount();
        if (n < 0) bus_ok_ = false;
        if (n <= 0) break;
        const int event=readKeyEvent();if(event<0){bus_ok_=false;break;}const auto raw=uint8_t(event);
        if (drained) *drained = true;
        if(raw&0x80)++presses_;
        const char c=decoder_.feed(raw);
        held_.store(decoder_.heldMask(),std::memory_order_relaxed);
        switch(c) {
            case kMic: return jacce::ui::shell::kKeyMic;
            case kNone: continue;
            case kDel: return LV_KEY_BACKSPACE;
            case kEnt: return LV_KEY_ENTER;
            default: return uint32_t(uint8_t(c)) | (decoder_.bothSymbolsHeld()?jacce::ui::shell::kTerminalChord:0);
        }
    }
    return 0;
}

}
