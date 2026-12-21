#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace jacce::hal {

inline SemaphoreHandle_t i2cMutex() {
    static SemaphoreHandle_t mutex = xSemaphoreCreateRecursiveMutex();
    return mutex;
}

class I2cGuard {
public:
    I2cGuard() { xSemaphoreTakeRecursive(i2cMutex(), portMAX_DELAY); }
    ~I2cGuard() { xSemaphoreGiveRecursive(i2cMutex()); }
    I2cGuard(const I2cGuard&) = delete;
    I2cGuard& operator=(const I2cGuard&) = delete;
};

}
