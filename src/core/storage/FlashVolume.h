#pragma once

#include <esp_littlefs.h>

namespace handheld::storage::flash {

// Match the partition labels in FlashStore. The high-level call for
// totalBytes walks the allocation tree. The driver only traverses it
// when used_bytes is requested, which can take hundreds of milliseconds.
inline const char* mountedLabel() {
    if (esp_littlefs_mounted("littlefs")) return "littlefs";
    if (esp_littlefs_mounted("spiffs")) return "spiffs";
    return nullptr;
}

inline bool space(size_t& total, size_t* used = nullptr) {
    const char* label = mountedLabel();
    return label && esp_littlefs_info(label, &total, used) == ESP_OK && total != 0;
}

// Both totalBytes() and usedBytes() request an allocation
// walk. Take one consistent sample and reject an invalid capacity.
inline bool aboveReserve(size_t reserve) {
    size_t total = 0, used = 0;
    return space(total, &used) && used <= total && total - used > reserve;
}

} // namespace handheld::storage::flash
