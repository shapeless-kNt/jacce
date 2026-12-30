#pragma once
#include <atomic>
#include <cstdint>

namespace jacce::power::sd {
enum Event : unsigned { None, Selected, Released };
// The SD SPI transaction lock serializes producers. The UI never touches SPI.
inline std::atomic<unsigned> event{None};
inline void begin() { event.store(Selected, std::memory_order_relaxed); }
inline void end() { event.store(Released, std::memory_order_relaxed); }

struct Indicator {
    uint32_t last = 0;
    bool visible = false;

    bool update(uint32_t now, bool show) {
        unsigned observed = event.load(std::memory_order_relaxed);
        if (observed == Released)
            event.compare_exchange_strong(observed, None, std::memory_order_relaxed);
        const bool old = visible;
        if (observed != None) last = now;
        visible = show && (observed != None || (old && now - last < 1500u));
        return old != visible;
    }
    unsigned glyph(bool mounted) const {
        return !mounted ? 0xe12b : visible ? 0xe12a : 0xe169;
    }
};
}
