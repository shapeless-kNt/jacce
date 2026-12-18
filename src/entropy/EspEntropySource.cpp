#if defined(ESP_PLATFORM)

#include "EspEntropySource.h"

#include <bootloader_random.h>
#include <esp_random.h>

namespace jacce::entropy {

bool EspEntropySource::open() {
    if (open_) return true;
    bootloader_random_enable();
    open_ = true;
    return true;
}

void EspEntropySource::read(uint8_t* out, size_t len) { esp_fill_random(out, len); }

void EspEntropySource::close() {
    if (!open_) return;
    bootloader_random_disable();
    open_ = false;
}

}

#endif
