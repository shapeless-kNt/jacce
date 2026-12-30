// Standalone probe for the packed font checker.
// Include the generated translation unit to inspect its private glyph pools.
#include <stdio.h>
#include "assets/assets.h"
#include "assets/font_ink.c"

int main(void) {
    static uint8_t frame[240 * 320 + 1];
    const size_t n = sizeof frame - 1;
    memset(frame, 0x55, sizeof frame);
    if (jacce_ink_assets_init(NULL, n) || jacce_ink_assets_init(frame, 1)) return 1;
    if (!jacce_ink_assets_init(frame, n) || frame[n] != 0x55) return 2;
    for (size_t i = 0; i < n; ++i) if (frame[i] != 0) return 3;
    if (fwrite(ink_bitmap_pool, sizeof ink_bitmap_pool, 1, stdout) != 1) return 4;
    if (fwrite(ink_metrics_pool, sizeof ink_metrics_pool, 1, stdout) != 1) return 5;
    if (fwrite(fallback_pixels, sizeof fallback_pixels, 1, stdout) != 1) return 6;
    return 0;
}
