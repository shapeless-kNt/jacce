#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <esp_system.h>

#if defined(JACCE_TDECKPRO)

#include "entropy/Entropy.h"

namespace RustEntropy {
inline void fill(uint8_t* buf, size_t len) { jacce::entropy::fillOrAbort(buf, len); }
}

#else

namespace RustEntropy {

inline void fill(uint8_t* buf, size_t len) {
    size_t i = 0;
    while (i + 4 <= len) {
        uint32_t r = esp_random();
        memcpy(buf + i, &r, 4);
        i += 4;
    }
    if (i < len) {
        uint32_t r = esp_random();
        memcpy(buf + i, &r, len - i);
    }
}

}

#endif
