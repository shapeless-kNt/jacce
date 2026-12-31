#include "app/PowerManager.h"
#include "power/WakeStats.h"
#include <soc/gpio_reg.h>
#include <soc/soc.h>

#include <Arduino.h>
#include <atomic>
#include <mutex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <driver/gpio.h>
#include <esp_pm.h>
#include <esp_debug_helpers.h>
#include <esp_heap_caps.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <hal/gpio_ll.h>

#include "config/BoardConfig.h"

namespace jacce::fw::pm {
namespace {

// Retain only code addresses through a task watchdog reboot. No stack
// contents, registers, task payloads or flash writes in the interrupt.
constexpr unsigned kWatchdogDepth = 28;
RTC_NOINIT_ATTR volatile uint32_t watchdogPc[kWatchdogDepth];
RTC_NOINIT_ATTR volatile unsigned watchdogDepth;

constexpr int kCount = int(Hold::Count);
std::mutex holdMutex;
power::HoldClock holdClock;

constexpr int kLimitMhz = 240;
int wantedFloorMhz = 80;

// One physical lock covers the union of all application holds. The clock
// keeps each owner and its elapsed time independent under the same mutex.
esp_pm_lock_handle_t awakeLock = nullptr;
std::atomic<uint16_t> held{0}, seen{0};
bool sleepWanted = true;
bool sleepOn = false;
uint16_t standbyFloor = 0;
bool locksReady = true;
uint16_t floorMhz = 240;

volatile uint32_t sleptTotalMs = 0;
uint32_t sleptRemUs = 0;

static_assert(configTICK_RATE_HZ == 1000, "Wake deadlines require millisecond ticks");
esp_err_t IRAM_ATTR onSleepEnter(int64_t plannedUs, void*) {
    power::deadlines.enter(xTaskGetTickCountFromISR(), plannedUs);
    return ESP_OK;
}
esp_err_t IRAM_ATTR onSleepExit(int64_t slept_us, void*) {
    using namespace jacce::power;
    if (slept_us <= 0) { wakeCounters.add(Skipped); return ESP_OK; }
    // IDF times the call even on rejection. Query the success-gated cause
    // mask after cache restoration, before a subsequent sleep overwrites it.
    const uint32_t causes = esp_sleep_get_wakeup_causes();
    if (!causes || (causes & BIT(ESP_SLEEP_WAKEUP_UNDEFINED))) {
        wakeCounters.add(Unknown);
        return ESP_OK;
    }
    if (causes & BIT(ESP_SLEEP_WAKEUP_GPIO)) {
        const uint32_t pending = REG_READ(GPIO_STATUS_REG);
        wakeCounters.add(Gpio);
        if (pending & BIT(IMU_INT)) wakeCounters.add(Imu);
        if (pending & BIT(KB_INT)) wakeCounters.add(Kbd);
        if (pending & BIT(TOUCH_INT)) wakeCounters.add(Touch);
        if (pending & BIT(MODEM_RI)) wakeCounters.add(Ri);
        if (pending & BIT(LORA_IRQ)) wakeCounters.add(Lora);
        if (pending & BIT(BOOT_BUTTON)) wakeCounters.add(Boot);
        if (!(pending & (BIT(IMU_INT) | BIT(KB_INT) | BIT(TOUCH_INT) |
                         BIT(MODEM_RI) | BIT(LORA_IRQ) | BIT(BOOT_BUTTON)))) wakeCounters.add(NoPin);
    }
    if (causes & BIT(ESP_SLEEP_WAKEUP_TIMER)) {
        wakeCounters.add(Timer);
        deadlines.timer(wakeCounters, causes == BIT(ESP_SLEEP_WAKEUP_TIMER));
    }
    if (causes & ~(BIT(ESP_SLEEP_WAKEUP_TIMER) | BIT(ESP_SLEEP_WAKEUP_GPIO))) wakeCounters.add(Other);
    if (causes & (causes - 1)) wakeCounters.add(Mixed);
    const uint32_t us = sleptRemUs + uint32_t(slept_us);
    sleptTotalMs = sleptTotalMs + us / 1000;
    sleptRemUs = us % 1000;
    return ESP_OK;
}

bool configure(bool light_sleep) {
    esp_pm_config_t cfg = {};
    cfg.max_freq_mhz = kLimitMhz;
    cfg.min_freq_mhz = standbyFloor ? standbyFloor : wantedFloorMhz;
    cfg.light_sleep_enable = light_sleep && locksReady;
    const esp_err_t err = esp_pm_configure(&cfg);
    if (err != ESP_OK) {
        Serial.printf("[pwr] esp_pm_configure failed (%d), clock policy unchanged\n", int(err));
        return false;
    }
    floorMhz = uint16_t(cfg.min_freq_mhz);
    sleepOn = cfg.light_sleep_enable;
    return true;
}

}

extern "C" void IRAM_ATTR esp_task_wdt_isr_user_handler() {
    esp_backtrace_frame_t frame{};
    esp_backtrace_get_start(&frame.pc, &frame.sp, &frame.next_pc);
    unsigned count = 0;
    do {
        watchdogPc[count++] = frame.pc;
    } while (count < kWatchdogDepth && frame.next_pc && esp_backtrace_get_next_frame(&frame));
    watchdogDepth = count;
}

void init() {
    // A CPU-only reset can leave peripheral interrupt enables and wake
    // levels behind. Disarm just our sources before the first GPIO service
    // is installed. No handler exists yet to acknowledge a held level.
    constexpr uint8_t inputs[] = {KB_INT, TOUCH_INT, IMU_INT, MODEM_RI, BOOT_BUTTON, LORA_IRQ, EPD_BUSY};
    const bool watchdogReset = esp_reset_reason() == ESP_RST_INT_WDT || esp_reset_reason() == ESP_RST_TASK_WDT;
    const uint32_t pending = GPIO.pcpu_int;
    uint32_t cleared = 0;
    for (const uint8_t pin : inputs) {
        const auto gpio = gpio_num_t(pin);
        const unsigned enabled = GPIO.pin[pin].int_ena;
        const unsigned type = GPIO.pin[pin].int_type;
        gpio_intr_disable(gpio);
        if (watchdogReset && (enabled || type))
            Serial.printf("[pwr] retained GPIO %u enabled %u type %u pending %u\n", unsigned(pin), enabled, type,
                          unsigned(pin < 32 && (pending & (uint32_t(1) << pin))));
        gpio_wakeup_disable(gpio);
        gpio_set_intr_type(gpio, GPIO_INTR_DISABLE);
        if (pin < 32) cleared |= uint32_t(1) << pin;
        else gpio_ll_clear_intr_status_high(&GPIO, uint32_t(1) << (pin - 32));
    }
    gpio_ll_clear_intr_status(&GPIO, cleared);
    const unsigned depth = watchdogDepth;
    watchdogDepth = 0;
    if (esp_reset_reason() == ESP_RST_TASK_WDT && depth && depth <= kWatchdogDepth) {
        for (unsigned i = 0; i < depth; ++i)
            Serial.printf("[pwr] watchdog pc %08x\n", unsigned(watchdogPc[i]));
    }

    if (esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "jacce", &awakeLock) != ESP_OK) {
        awakeLock = nullptr;
        locksReady = false;
        Serial.println("[pwr] application lock unavailable, disabling light sleep");
    }
    hold(Hold::Boot, true);
    hold(Hold::Usb, true);

    Serial.printf("[pwr] reset reason %d\n", int(esp_reset_reason()));
}

void begin() {

    static const uint8_t kKept[] = {
        LORA_CS, LORA_RST, EPD_CS, EPD_DC, EPD_RST, SD_CS, SPI_SCK, SPI_MOSI, MODEM_DTR, EPD_FRONTLIGHT_PWM,
        KB_BACKLIGHT_PWM, I2C_SDA, I2C_SCL, LORA_IRQ, KB_INT, TOUCH_INT, BOOT_BUTTON, MODEM_RI, IMU_INT,
    };
    for (const uint8_t pin : kKept) gpio_sleep_sel_dis(gpio_num_t(pin));
    if (esp_sleep_enable_gpio_wakeup() != ESP_OK) locksReady = false;

    esp_pm_sleep_cbs_register_config_t cbs = {};
    cbs.enter_cb = onSleepEnter;
    cbs.exit_cb = onSleepExit;
    if (esp_pm_light_sleep_register_cbs(&cbs) != ESP_OK) Serial.println("[pwr] sleep callbacks not registered");

    const size_t before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    configure(sleepWanted);
    Serial.printf("[pwr] CPU clock %u to %d MHz, light sleep %s (%u bytes of internal RAM)\n", unsigned(floorMhz),
                  kLimitMhz, sleepOn ? "on" : sleepWanted ? "FAILED" : "off",
                  unsigned(before - heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
}

void hold(Hold why, bool on) {
    const int i = int(why);
    if (i < 0 || i >= kCount) return;
    const uint16_t bit = uint16_t(1u << i);
    // All callers are tasks. Unchanged requests take a single load.
    if (bool(held.load() & bit) == on) return;
    std::lock_guard<std::mutex> g(holdMutex);
    if (bool(holdClock.mask & bit) == on) return;
    if (on) {
        if (!holdClock.mask && awakeLock) esp_pm_lock_acquire(awakeLock);
        seen.fetch_or(bit);
    } else if (holdClock.mask == bit && awakeLock) esp_pm_lock_release(awakeLock);
    holdClock.change(i, on, millis());
    held.store(holdClock.mask);
}

// An open socket is not itself a reason to block automatic light sleep.
// Keep the independent transport and peripheral locks intact. Restore
// the worker lock before its next operation, including cancellation.
void networkWait(Hold owner, uint32_t ms) {
    hold(owner, false);
    vTaskDelay(pdMS_TO_TICKS(ms));
    hold(owner, true);
}

// Only an empty established channel is eligible. Keep the requested
// reconnect, handshake and transfer deadlines independent of this value.
static std::atomic<uint16_t> receiveInterval{0};
void setReceiveInterval(uint16_t ms) {
    receiveInterval.store(ms, std::memory_order_relaxed);
}
void receiveWait(Hold owner, uint32_t activeMs) {
    const uint16_t rest = receiveInterval.load(std::memory_order_relaxed);
    networkWait(owner, rest ? rest : activeMs);
}

power::HoldTimes holdTimes() {
    std::lock_guard<std::mutex> g(holdMutex);
    return holdClock.snapshot(millis());
}

uint16_t holds() { return held.load(); }

uint16_t holdsSeen() { return uint16_t(seen.exchange(held.load()) | held.load()); }

bool lightSleep() { return sleepOn; }
uint16_t cpuFloorMhz() { return floorMhz; }
void setStandbyFloor(uint16_t mhz) {
    // If a board rejects a divider, remember its next higher fallback.
    // Keep active mode independent of the standby limit.
    static uint16_t minimum = 10;
    uint16_t target = mhz && mhz < minimum ? minimum : mhz;
    if (target >= wantedFloorMhz) target = 0;
    if (target == standbyFloor) return;
    const uint16_t previous = standbyFloor;
    for (;;) {
        standbyFloor = target;
        if (configure(sleepWanted)) return;
        if (!target) { standbyFloor = previous; return; }
        minimum = target * 2;
        target = minimum < wantedFloorMhz ? minimum : 0;
    }
}
uint32_t sleptMs() { return sleptTotalMs; }
bool wakeAttach(uint8_t pin, bool active_high, void (*handler)()) {

    // Install the callback while the interrupt type is disabled. A level
    // can already be asserted when the peripheral retained power.
    const auto gpio = gpio_num_t(pin);
    gpio_intr_disable(gpio);
    attachInterrupt(pin, handler, int(GPIO_INTR_DISABLE));
    // The core has no return value. Successful handler registration routes
    // this pin to a CPU even with the trigger disabled. Fail closed if the
    // interrupt service could not be allocated, including on later rearm.
    if (!GPIO.pin[pin].int_ena) {
        gpio_wakeup_disable(gpio);
        gpio_set_intr_type(gpio, GPIO_INTR_DISABLE);
        Serial.printf("[pwr] GPIO %u interrupt unavailable\n", unsigned(pin));
        return false;
    }
    gpio_intr_disable(gpio);
    const auto level = active_high ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL;
    const bool trigger = gpio_set_intr_type(gpio, level) == ESP_OK;
    const bool wake = gpio_wakeup_enable(gpio, level) == ESP_OK;
    return gpio_intr_enable(gpio) == ESP_OK && trigger && wake;
}

void IRAM_ATTR maskFromIsr(uint8_t pin) { gpio_ll_intr_disable(&GPIO, pin); }

bool wakeArmed(uint8_t pin, bool active_high) {
    const auto level = active_high ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL;
    return GPIO.pin[pin].int_ena && GPIO.pin[pin].int_type == level && GPIO.pin[pin].wakeup_enable;
}

bool rearm(uint8_t pin, bool active_high) {
    const auto gpio = gpio_num_t(pin);
    const auto level = active_high ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL;
    // A masked ISR must retain both the intended polarity and sleep wake.
    if (GPIO.pin[pin].int_type != level || !GPIO.pin[pin].wakeup_enable) {
        if (gpio_wakeup_enable(gpio, level) != ESP_OK) return false;
    }
    // A synchronous ISR may already have masked the CPU source on return.
    return gpio_intr_enable(gpio) == ESP_OK;
}

void keepInSleep(uint8_t pin, bool keep) {
    if (keep) gpio_sleep_sel_dis(gpio_num_t(pin));
    else gpio_sleep_sel_en(gpio_num_t(pin));
}

void wakeDetach(uint8_t pin) {
    detachInterrupt(pin);
    gpio_wakeup_disable(gpio_num_t(pin));
}

}
