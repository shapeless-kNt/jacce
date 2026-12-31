#pragma once
#include <cassert>
#include <functional>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
#include <algorithm>
#include <string>
using TaskHandle_t = void *;
using BaseType_t = int;
#define IRAM_ATTR
enum { pdFALSE, pdTRUE, pdPASS };
enum { LOW, HIGH, OUTPUT, INPUT_PULLUP, SERIAL_8N1 };
enum hardwareSerial_error_t { UART_NO_ERROR, UART_BREAK_ERROR, UART_BUFFER_FULL_ERROR,
                              UART_FIFO_OVF_ERROR, UART_FRAME_ERROR, UART_PARITY_ERROR };
uint32_t t = 0;
uint32_t gaugeDelayUs = 0;
inline uint32_t micros() { return t * 1000u + gaugeDelayUs; }
inline void delayMicroseconds(uint32_t us) { gaugeDelayUs += us; }
uint32_t millis() {
    return t;
}
void pinMode(int, int) {}
uint32_t outputLatch = 0;
void digitalWrite(int pin, int level) {
    if (level) outputLatch |= 1u << pin;
    else outputLatch &= ~(1u << pin);
}
int simulatedLowPin = -1;
int digitalRead(int pin) {
    return pin == simulatedLowPin ? LOW : HIGH;
}
using gpio_num_t = int;
int gpio_get_level(gpio_num_t pin) { return digitalRead(pin); }
unsigned taskNotifications = 0;
void xTaskNotifyGive(void *) { ++taskNotifications; }
unsigned riNotifications = 0;
void vTaskNotifyGiveFromISR(void *task, int *) { assert(task); ++riNotifications; }
void portYIELD_FROM_ISR(int) {}
constexpr uint32_t portMAX_DELAY=UINT32_MAX;
unsigned stackChecks = 0, stackRoom=9999;
int uxTaskGetStackHighWaterMark(void *) {
    ++stackChecks;
    return stackRoom;
}
int xTaskCreatePinnedToCore(void (*)(void *), const char *, uint32_t, void *, int, TaskHandle_t *, int) {
    return pdPASS;
}
#define pdMS_TO_TICKS(t) t
inline uint32_t xTaskGetTickCount() { return millis(); }
void vTaskDelay(uint32_t ticks) { t += ticks; }
void simulatedWait(int, uint32_t);
inline uint32_t ulTaskNotifyTake(int clear, uint32_t ms) { simulatedWait(clear, ms); return 0; }
struct Preferences {
    inline static std::map<std::string,std::vector<uint8_t>> values;
    std::string space;
    bool begin(const char *name, bool) { space = std::string(name) + "/"; return true; }
    void end() {}
    uint8_t getUChar(const char *key, uint8_t v) {
        const auto it = values.find(space + key);
        return it == values.end() || it->second.empty() ? v : it->second.front();
    }
    bool getBool(const char *key, bool v) { return getUChar(key,v) != 0; }
    unsigned getBytes(const char *key, void *target, unsigned n) {
        const auto it = values.find(space + key);
        if (it == values.end() || it->second.size() > n) return 0;
        std::memcpy(target, it->second.data(), it->second.size());
        return it->second.size();
    }
    unsigned putBytes(const char *key, const void *input, unsigned n) {
        auto p = static_cast<const uint8_t *>(input);
        values[space + key].assign(p, p + n);
        return n;
    }
};
struct FakeSerial {
    std::vector<uint8_t> tx, rx;
    int available() { return rx.size(); }
    size_t readBytes(uint8_t *d, size_t n) {
        assert(rx.size() >= n);
        memcpy(d, rx.data(), n);
        rx.erase(rx.begin(), rx.begin() + n);
        return n;
    }
    size_t write(const uint8_t *d, size_t n) {
        tx.insert(tx.end(), d, d + n);
        return n;
    }
    void setRxBufferSize(unsigned) {}
    void begin(int, int, int, int) {}
    template <class F> void onReceiveError(F) {}
    template <class F> void onReceive(F) {}
    void println(const char *x) { puts(x); }
    template <class... Ts> void printf(const char *fmt, Ts... ts) { std::printf(fmt, ts...); }
} Serial, Serial1;
namespace jacce::hal {
struct I2cGuard {
    I2cGuard() {}
    ~I2cGuard() {}
};
} // namespace jacce::hal

// Exercise the expander and fuel gauge drivers at the register level.
// Only the codec, XL9555 and the BQ27220 may be addressed in this test.
struct FakeWire {
    bool ack = true, gauge = true;
    uint16_t bits = 0, config = 0xf800, mv = 4031, flags = 8;
    uint16_t forcedLow = 0, forcedHigh = 0;
    unsigned failCuts = 0, rejectedCuts = 0, portWrites = 0;
    uint32_t pressLatency = 0;
    unsigned railOffs = 0, powerPulses = 0, failedAmpWrites = 0;
    uint32_t railOffAt=0, railOnAt=0;
    uint32_t pressAt = 0, releaseAt = 0;
    unsigned failAmpMutes = 0, failKeyReleases = 0, failedKeyWrites = 0;
    int address = 0, count = 0;
    uint8_t bytes[3]{};
    uint64_t reply = 0;
    unsigned gaugeReads = 0;
    bool failNextConfig = false;
    uint32_t failedConfigAt = 0, recoveredConfigAt = 0;
    int shortCmd = -1;
    unsigned bursts=0; bool shortBurst=false; int16_t current=-17;
    uint32_t lastStop = 0;
    void beginTransmission(uint8_t a) {
        assert(a == 0x18 || a == 0x20 || a == 0x55);
        address = a;
        count = 0;
    }
    void write(uint8_t b) {
        assert(count < 3);
        bytes[count++] = b;
    }
    int endTransmission(bool stop = true) {
        if (!ack || (address == 0x55 && !gauge)) return 2;
        if (count < 2) return 0;
        assert(stop && address == 0x20);
        uint16_t v = bytes[1];
        if (count == 3) v |= uint16_t(bytes[2]) << 8;
        if (bytes[0] == 6) {
            assert(count == 3);
            // Set the output latches to a safe value before enabling drivers.
            if (config == 0xffff) assert(!(bits & 0x100u));
            config = v;
            return 0;
        }
        assert(bytes[0] == 2 || bytes[0] == 3);
        ++portWrites;
        if (count == 2)
            v = bytes[0] == 2 ? (bits & 0xff00u) | v : (bits & 0xffu) | (v << 8);
        if ((bits & 0x100u) && !(v & 0x100u) && failKeyReleases) {
            --failKeyReleases;
            ++failedKeyWrites;
            return 2;
        }
        if (bytes[0] == 2 && !(v & 0x40u) && failAmpMutes) {
            --failAmpMutes;
            ++failedAmpWrites;
            return 2;
        }
        if (!(v & 1u) && (bits & 1u) && failCuts) {
            --failCuts;
            ++rejectedCuts;
            return 2;
        }
        if (!(v & 1u) && (bits & 1u)) {
            ++railOffs;
            railOffAt=t;
        }
        if ((v & 1u) && !(bits & 1u)) railOnAt=t;
        if ((v & 0x100u) && !(bits & 0x100u)) {
            t += pressLatency;
            ++powerPulses;
            pressAt = t;
        }
        if (!(v & 0x100u) && (bits & 0x100u)) releaseAt = t;
        // Mute the shared amplifier on IO06 before switching IO12.
        if (config != 0xffff && ((v ^ bits) & 0x400u)) assert(!(bits & 0x40u));
        bits = v;
        return 0;
    }
    uint8_t requestFrom(uint8_t a, uint8_t n) {
        assert(a == address && count == 1);
        if (a == 0x55) {
            if (gaugeReads++) assert(micros() - lastStop >= 66);
            lastStop = micros();
            switch (bytes[0]) {
                case 0x0c: assert(n == 2); reply = uint16_t(-17); break;
                case 0x06:
                    assert(n == 8 || n == 2);
                    reply = 2981 | uint64_t(mv)<<16 | uint64_t(flags)<<32 | uint64_t(uint16_t(current))<<48;
                    break;
                case 0x08: assert(n == 4); reply = mv | uint64_t(flags)<<16; break;
                case 0x10:
                    assert(n == 6 || n == 8);
                    reply = 1800 | uint64_t(4000)<<16 | uint64_t(uint16_t(-9))<<32 | uint64_t(12000)<<48;
                    if(n==8){++bursts;if(shortBurst)return 7;}
                    break;
                case 0x16: assert(n == 2); reply = 12000; break;
                case 0x2c: assert(n == 2); reply = 45; break;
                case 0x3c: assert(n == 2); reply = 4200; break;
                default: assert(false);
            }
            if (bytes[0] == shortCmd) return n - 1;
        } else {
            assert(n == 2);
            assert(a == 0x20 && (bytes[0] == 0 || bytes[0] == 2 || bytes[0] == 6));
            if (bytes[0] == 6 && failNextConfig) {
                failNextConfig = false;
                failedConfigAt = t;
                return 0;
            }
            if (bytes[0] == 6 && failedConfigAt && !recoveredConfigAt) recoveredConfigAt = t;
            reply = bytes[0] == 6 ? config : bytes[0] == 0 ? (bits & ~forcedLow) | forcedHigh : bits;
        }
        return n;
    }
    uint8_t read() {
        const auto v = uint8_t(reply);
        reply >>= 8;
        return v;
    }
} Wire;
