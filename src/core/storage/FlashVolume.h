#pragma once

#include <esp_littlefs.h>

namespace handheld::storage::flash {

// Match the native and legacy labels in FlashStore. Asking Arduino for
// totalBytes also walks the allocation tree. The driver only traverses it
// when used_bytes is requested, which can take hundreds of ms on the MAX.
inline const char* mountedLabel() {
    if (esp_littlefs_mounted("littlefs")) return "littlefs";
    if (esp_littlefs_mounted("spiffs")) return "spiffs";
    return nullptr;
}

inline bool space(size_t& total, size_t* used = nullptr) {
    const char* label = mountedLabel();
    return label && esp_littlefs_info(label, &total, used) == ESP_OK && total != 0;
}

} // namespace handheld::storage::flash
