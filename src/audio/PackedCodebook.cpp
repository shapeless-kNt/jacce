#include <cstddef>
#include <cstdint>
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#if !CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY
#error "Codec2 tables require external BSS"
#endif
#else
#define EXT_RAM_BSS_ATTR
#endif

extern "C" {
#define __EMBEDDED__
#include "defines.h"
}

namespace {
#include "newamp1_packed.inc"
constexpr size_t rows = 512, width = 20, entries = rows * width;
static_assert(sizeof(low) / sizeof(low[0]) == 2 * rows * (width - 1));
static_assert(sizeof(sums) == rows);
static_assert(sizeof(float) == 4 && sizeof(double) == 8);
EXT_RAM_BSS_ATTR float samples[2 * entries];

bool unpack() {
    size_t bit = 0, index = 0;
    for (size_t row = 0; row < 2 * rows; ++row) {
        int32_t remaining = ((sums[row / 2] >> (4 * (row % 2))) & 15) - 4;
        int32_t previous = 0;
        for (size_t column = 0; column < width; ++column) {
            int32_t sample = remaining;
            if (column + 1 < width) {
                uint32_t code = low[index++];
                for (;;) {
                    if (bit >= sizeof(high) * 8) return false;
                    const bool stop = (high[bit / 8] >> (bit % 8)) & 1;
                    ++bit;
                    if (stop) break;
                    code += 65536;
                    if (code >= (1u << 22)) return false;
                }
                const int32_t value = static_cast<int32_t>(code >> 1);
                sample = previous + ((code & 1) ? -value - 1 : value);
                if (row < rows) previous = sample;
                remaining -= sample;
            }
            // Use a double intermediate like the original decimal literals.
            // The reference decoder defines the expected floating-point values.
            samples[row * width + column] = static_cast<float>(sample * 0.0001);
        }
    }
    return true;
}
}

extern "C" const struct lsp_codebook newamp1vq_cb[] = {
    {20, 9, 512, samples}, {20, 9, 512, samples + entries}, {0, 0, 0, nullptr}
};

namespace jacce::audio {
bool prepareVoiceTables() {
    // C++ synchronizes first use. Both the encoder and decoder then use the
    // original contiguous float layout, without work in the frame loop.
    static const bool ready = unpack();
    return ready;
}
}
