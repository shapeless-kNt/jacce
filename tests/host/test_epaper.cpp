#include "Gdeq031T10.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>

namespace {
using Bytes = std::vector<uint8_t>;
struct Event {
    char kind;
    uint32_t timeout;
    Bytes bytes;
};
struct Trace {
    std::vector<Event> events;
    int writes = 0, waits = 0, failWrite = 0, failWait = 0;
} t;
struct MockBus {
    void reset() { t.events.push_back({'R', 0, {}}); }
    void settle() { t.events.push_back({'S', 0, {}}); }
    bool waitReady(uint32_t timeout) {
        t.events.push_back({'W', timeout, {}});
        return ++t.waits != t.failWait;
    }
    bool write(bool data, const uint8_t* src, size_t count) {
        assert(src && count && count <= 9600 && (data || count == 1));
        t.events.push_back({data ? 'D' : 'C', 0, Bytes(src, src + count)});
        return ++t.writes != t.failWrite;
    }
};
using Panel = Gdeq031T10<MockBus>;
struct Rect { int left, top, right, bottom; };
constexpr Rect all{0, 0, 239, 319};
constexpr Rect testArea{13, 255, 37, 256};
Bytes pixels(240 * 320);

// Check each CS transaction, including command/data polarity and the order
// of BUSY waits. Encode the expected raster one pixel at a time.
void verify(Rect r, bool full, bool init, bool reset = false) {
    if (full) r = all;
    const int left = (r.left / 8) * 8;
    const int right = (r.right / 8) * 8 + 7;
    const int stride = (right - left + 1) / 8;
    Bytes image((r.bottom - r.top + 1) * stride, 0xff);
    for (int y = r.top; y <= r.bottom; ++y)
        for (int x = left; x <= right; ++x)
            if (pixels[y * 240 + x])
                image[(y - r.top) * stride + (x - left) / 8] &= ~(0x80 >> (x % 8));

    size_t cursor = 0;
    auto expect = [&](char kind, const Bytes& bytes = {}, uint32_t timeout = 0) {
        assert(cursor < t.events.size());
        const auto& e = t.events[cursor++];
        assert(e.kind == kind && e.timeout == timeout && e.bytes == bytes);
    };
    auto reg = [&](uint8_t code, const Bytes& args = {}) {
        expect('C', {code});
        for (auto v : args) expect('D', {v});
    };
    auto psr = [&] {
        reg(0x00, {0x1e, 0x0d});
        expect('S');
        reg(0x00, {0x1f, 0x0d});
    };
    auto select = [&] {
        reg(0x91);
        reg(0x90, {uint8_t(left), uint8_t(right),
                   uint8_t(r.top / 256), uint8_t(r.top % 256),
                   uint8_t(r.bottom / 256), uint8_t(r.bottom % 256), 1});
    };
    if (reset) expect('R');
    if (full) {
        expect('S');
        if (init) psr();
        select();
        reg(0x10);
        expect('D', image);
        reg(0x92);
        expect('S');
    }
    expect('S');
    select();
    reg(0x13);
    expect('D', image);
    reg(0x92);
    expect('S');
    if (!full) select();
    reg(0xe0, {2});
    reg(0xe5, {uint8_t(full ? 0x5a : 0x79)});
    reg(0x50, {uint8_t(full ? 0x97 : 0xd7)});
    reg(0x04);
    expect('W', {}, 2000);
    reg(0x12);
    expect('W', {}, 12000);
    if (!full) reg(0x92);
    reg(0x02);
    expect('W', {}, 2000);
    expect('S');
    psr();
    select();
    reg(0x10);
    expect('D', image);
    reg(0x92);
    expect('S');
    assert(cursor == t.events.size());
}

bool draw(Panel& d, Rect r, bool full = false) {
    return d.refresh(pixels.data(), full, r.left, r.top, r.right, r.bottom);
}

void faultTests(bool full, bool cold) {
    Panel d;
    if (!cold) assert(draw(d, all, true));
    t = {};
    assert(draw(d, testArea, full));
    verify(testArea, full || cold, cold, cold);
    const int count = t.writes, waits = t.waits;
    // Fail every write in turn, then each BUSY wait. Abort immediately,
    // reset once, and promote the next partial request to a full frame.
    for (int i = 1; i <= count + waits; ++i) {
        if (cold) d.begin();
        t = {};
        if (i <= count) t.failWrite = i;
        else t.failWait = i - count;
        assert(!draw(d, testArea, full));
        assert((i <= count ? t.writes : t.waits + count) == i);
        assert(t.events.back().kind == 'R');
        assert(std::count_if(t.events.begin(), t.events.end(),
                             [](const Event& e) { return e.kind == 'R'; }) == 1);
        t = {};
        assert(draw(d, testArea));
        verify(all, true, true);
    }
}
} // namespace

int main() {
    Panel d;
    assert(!d.refresh(nullptr, false, 0, 0, 239, 319));
    for (Rect bad : {Rect{-1, 0, 1, 1}, Rect{0, -1, 1, 1}, Rect{0, 0, 240, 1},
                     Rect{0, 0, 1, 320}, Rect{12, 0, 11, 0}, Rect{0, 2, 0, 1}})
        assert(!draw(d, bad));
    assert(t.events.empty());

    pixels.front() = 1;
    pixels[7] = 255;
    pixels[15] = 1;
    pixels.back() = 1;
    assert(draw(d, {0, 0, 0, 0}));
    verify(all, true, true, true);

    for (Rect r : {Rect{0, 0, 0, 0}, Rect{239, 0, 239, 0}, Rect{0, 319, 0, 319},
                   Rect{239, 319, 239, 319}, Rect{87, 0, 87, 319}, Rect{0, 256, 239, 256},
                   Rect{7, 255, 8, 255}, testArea, all}) {
        pixels[r.top * 240 + r.left] ^= 1;
        t = {};
        assert(draw(d, r));
        verify(r, false, false);
    }

    faultTests(true, true);
    faultTests(true, false);
    faultTests(false, false);

    std::mt19937 rng(54513);
    for (int pass = 0; pass < 1500; ++pass) {
        Rect r{int(rng() % 240), int(rng() % 320), int(rng() % 240), int(rng() % 320)};
        if (r.left > r.right) std::swap(r.left, r.right);
        if (r.top > r.bottom) std::swap(r.top, r.bottom);
        for (int y = r.top; y <= r.bottom; ++y)
            for (int x = r.left; x <= r.right; ++x) pixels[y * 240 + x] = rng() % 2;
        const bool full = pass % 53 == 0;
        t = {};
        assert(draw(d, r, full));
        verify(r, full, false);
    }
    std::puts("GDEQ031T10 passed: SPI traces, edge windows, fault recovery and 1500 random updates");
}
