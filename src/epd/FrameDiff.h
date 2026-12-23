#pragma once

#include <cstdint>
#include <cstring>

#include "EpdRefreshPolicy.h"

namespace jacce::epd {

inline Rect diffWithin(const uint8_t* a, const uint8_t* b, int w, const Rect& within, uint32_t* changed=nullptr) {
    if(changed) *changed=0;
    Rect d;
    if (within.empty()) return d;
    const int x1 = within.x1, x2 = within.x2, n = x2 - x1 + 1;
    for (int y = within.y1; y <= within.y2; ++y) {
        const uint8_t* ra = a + size_t(y) * w;
        const uint8_t* rb = b + size_t(y) * w;
        if (std::memcmp(ra + x1, rb + x1, size_t(n)) == 0) continue;
        int l = x1, r = x2;
        while (ra[l] == rb[l]) ++l;
        while (ra[r] == rb[r]) --r;
        if(changed) for(int x=l;x<=r;++x) *changed+=ra[x]!=rb[x];
        d.join(Rect{int16_t(l), int16_t(y), int16_t(r), int16_t(y)});
    }
    return d;
}

}
