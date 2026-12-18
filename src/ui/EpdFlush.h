#pragma once

#include <lvgl.h>

#include <cstdint>

#include "../epd/EpdRefreshPolicy.h"
#include "DisplayPolarity.h"

namespace jacce::ui {

inline epd::Rect copyRedrawnAreas(const lv_color_t* buf, uint8_t* ink, int w, int h) {
    epd::Rect all;
    lv_disp_t* d = _lv_refr_get_disp_refreshing();
    if (!d) return all;
    for (uint16_t i = 0; i < d->inv_p; ++i) {
        if (d->inv_area_joined[i]) continue;
        const lv_area_t& a = d->inv_areas[i];
        const int x1 = a.x1 < 0 ? 0 : a.x1, y1 = a.y1 < 0 ? 0 : a.y1;
        const int x2 = a.x2 >= w ? w - 1 : a.x2, y2 = a.y2 >= h ? h - 1 : a.y2;
        if (x2 < x1 || y2 < y1) continue;
        for (int y = y1; y <= y2; ++y) {
            const lv_color_t* src = buf + size_t(y) * w;
            uint8_t* dst = ink + size_t(y) * w;
            for (int x = x1; x <= x2; ++x) dst[x] = physicalInk(src[x].full,displayInverted);
        }
        all.join(epd::Rect{int16_t(x1), int16_t(y1), int16_t(x2), int16_t(y2)});
    }
    return all;
}

}
