// Included by font_ink.c after its generated arrays and dimensions.
// Only used at startup. LVGL still reads its native 1 bpp glyphs directly.
#include <string.h>

extern bool jacce_inflate_ink_pool(const uint8_t*, size_t, uint8_t*, size_t);
enum { INK_COUNT = sizeof ink_metrics_pool / sizeof ink_metrics_pool[0] };

// Each width has one plane per byte of a right-aligned scanline. Concatenate
// just the meaningful bits, preserving the byte boundary between glyphs.
static bool ink_unpack_rows(const uint8_t *scratch, size_t length, const size_t *rows,
                            unsigned first, unsigned last) {
    size_t cursor[INK_MAX_WIDTH+1];
    size_t bytes = 0;
    for (unsigned w = first; w <= last; ++w) {
        cursor[w] = bytes;
        bytes += rows[w] * ((w+7)/8);
    }
    if (bytes != length) return false;

    size_t end = 0;
    for (size_t i = 0; i < INK_COUNT; ++i) {
        const lv_font_fmt_txt_glyph_dsc_t *g = &ink_metrics_pool[i];
        const unsigned w = g->box_w, h = g->box_h;
        if (g->bitmap_index != end || !w) continue;  // already shared or empty
        end += (w*h+7)/8;
        if (w < first || w > last) continue;

        uint8_t *dst = ink_bitmap_pool + g->bitmap_index;
        const unsigned top = 1 + (w-1)%8;
        unsigned bits = 0, pending = 0;
        for (unsigned y = 0; y < h; ++y) {
            size_t offset = cursor[w]++;
            for (unsigned x = 0; x < w; x += 8) {
                unsigned count = x ? 8 : top;
                bits = (bits << count) | (scratch[offset] & ((1u << count)-1));
                offset += rows[w];
                pending += count;
                if (pending >= 8) {
                    pending -= 8;
                    *dst++ = (uint8_t)(bits >> pending);
                }
            }
        }
        if (pending) *dst = (uint8_t)(bits << (8-pending));
    }
    return end == sizeof ink_bitmap_pool;
}

bool jacce_ink_assets_init(uint8_t *scratch, size_t capacity) {
    if (!scratch || capacity < INK_NARROW_SIZE || capacity < INK_WIDE_SIZE) return false;
    // The bitmap pool is free until all seven descriptor planes are consumed.
    _Static_assert(7*INK_COUNT <= sizeof ink_bitmap_pool, "Metric scratch capacity");
    if (!jacce_inflate_ink_pool(ink_metrics_packed, sizeof ink_metrics_packed,
                                ink_bitmap_pool, 7*INK_COUNT)) return false;
    const size_t n = INK_COUNT;
    size_t rows[INK_MAX_WIDTH+1] = {0};
    size_t end = 0;
    for (size_t i = 0; i < n; ++i) {
        const uint8_t *p = ink_bitmap_pool+i;
        const unsigned back = p[0] | (p[n] << 8);
        const int advance = p[2*n], x = (int8_t)p[5*n], y = (int8_t)p[6*n];
        const int w = advance - (int8_t)p[3*n] - 2*x, h = (int8_t)p[4*n] - y;
        if (back > i || w < 0 || w > INK_MAX_WIDTH || h < 0 || h > 255 || (!w != !h)) return false;
        size_t index = 0;
        const size_t length = (w*h+7)/8;
        if (back) {
            index = ink_metrics_pool[i-back].bitmap_index;
            if (!length || index+length > end) return false;
        } else if (length) {
            index = end;
            end += length;
            if (end > sizeof ink_bitmap_pool) return false;
            rows[w] += h;
        }
        ink_metrics_pool[i] = (lv_font_fmt_txt_glyph_dsc_t){
            .bitmap_index=index, .adv_w=advance*16, .box_w=w, .box_h=h, .ofs_x=x, .ofs_y=y
        };
    }
    if (end != sizeof ink_bitmap_pool ||
        !jacce_inflate_ink_pool(ink_narrow_packed, sizeof ink_narrow_packed, scratch, INK_NARROW_SIZE) ||
        !ink_unpack_rows(scratch, INK_NARROW_SIZE, rows, 1, INK_SPLIT) ||
        !jacce_inflate_ink_pool(ink_wide_packed, sizeof ink_wide_packed, scratch, INK_WIDE_SIZE) ||
        !ink_unpack_rows(scratch, INK_WIDE_SIZE, rows, INK_SPLIT+1, INK_MAX_WIDTH) ||
        !jacce_inflate_ink_pool(fallback_packed, sizeof fallback_packed, fallback_pixels, sizeof fallback_pixels)) return false;
    memset(scratch, 0, capacity);
    return true;
}
