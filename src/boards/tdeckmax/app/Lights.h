#pragma once
#include "app/PowerManager.h"
#include "config/BoardConfig.h"
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <cstdint>

namespace jacce::fw {
// UI task only. The board reserves LEDC timer 0 and channels 0/1 for its
// two lights. Do not mix explicit reservations with automatic channel assignment.
class Lights {
    static constexpr auto speed = LEDC_LOW_SPEED_MODE;
    static constexpr auto timer = LEDC_TIMER_0;
    struct Output {
        gpio_num_t pin;
        ledc_channel_t channel;
        uint8_t wanted = 0, duty = 0;
        bool initialized = false, routed = false;

        bool apply() {
            if (initialized && wanted == duty) return true;
            if (!wanted) {
                if (routed) {
                    // A zero duty buffered until the next PWM cycle is
                    // insufficient if we pause the shared timer immediately.
                    if (ledc_stop(speed, channel, 0) != ESP_OK) return false;
                } else {
                    gpio_config_t cfg{};
                    cfg.pin_bit_mask = 1ULL << pin;
                    cfg.mode = GPIO_MODE_OUTPUT;
                    if (gpio_set_level(pin, 0) != ESP_OK || gpio_config(&cfg) != ESP_OK) return false;
                }
            } else if (!routed) {
                ledc_channel_config_t cfg{};
                cfg.gpio_num = pin;
                cfg.speed_mode = speed;
                cfg.channel = channel;
                cfg.timer_sel = timer;
                cfg.duty = wanted;
                if (ledc_channel_config(&cfg) != ESP_OK) {
                    initialized = false;
                    return false;
                }
                routed = true;
            } else if (ledc_set_duty(speed, channel, wanted) != ESP_OK ||
                       ledc_update_duty(speed, channel) != ESP_OK) {
                // Invalidate the cached duty even if the request is reversed.
                initialized = false;
                return false;
            }
            initialized = true;
            duty = wanted;
            return true;
        }
    };
    Output front_{gpio_num_t(EPD_FRONTLIGHT_PWM), LEDC_CHANNEL_0};
    Output keys_{gpio_num_t(KB_BACKLIGHT_PWM), LEDC_CHANNEL_1};
    bool configured_ = false, running_ = false, retry_ = false;
    uint32_t attempted_ = 0;

    bool start() {
        if (running_) return true;
        if (configured_) {
            if (ledc_timer_resume(speed, timer) != ESP_OK) return false;
        } else {
            ledc_timer_config_t cfg{};
            cfg.speed_mode = speed;
            cfg.timer_num = timer;
            cfg.freq_hz = 5000;
            cfg.duty_resolution = LEDC_TIMER_8_BIT;
            cfg.clk_cfg = LEDC_USE_XTAL_CLK;
            if (ledc_timer_config(&cfg) != ESP_OK) return false;
            configured_ = true;
        }
        running_ = true;
        return true;
    }

    void update(uint32_t now) {
        const bool lit = front_.wanted || keys_.wanted;
        if (lit) pm::hold(pm::Hold::Light, true);
        const bool ready = !lit || start();
        // Always attempt both shutdowns, even if the other channel failed.
        const bool frontOk = (!front_.wanted || ready) && front_.apply();
        const bool keysOk = (!keys_.wanted || ready) && keys_.apply();
        retry_ = !frontOk || !keysOk;
        if (!lit && !retry_) {
            if (running_) {
                running_ = ledc_timer_pause(speed, timer) != ESP_OK;
                retry_ = running_;
            }
            pm::hold(pm::Hold::Light, false);
        }
        attempted_ = now;
    }
public:
    void set(uint8_t level, bool keyboard, uint32_t now) {
        constexpr uint8_t duty[] = {0, 40, 120, 255};
        const auto front = duty[level & 3];
        const uint8_t keys = keyboard ? 128 : 0;
        if (front_.wanted == front && keys_.wanted == keys &&
            (retry_ || (front_.initialized && keys_.initialized))) return;
        front_.wanted = front;
        keys_.wanted = keys;
        update(now);
    }
    void service(uint32_t now) {
        if (retry_ && int32_t(now - attempted_) >= 1000) update(now);
    }
};
}
