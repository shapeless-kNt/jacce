#pragma once

#include <cstdint>

namespace handheld::outgoing {

// Reserve a durable range per sending identity. Repeated text or audio still has
// a distinct message ID, across a clock correction or restart. Retries reuse
// the stored timestamp and never allocate a new one.
class TimestampAllocator {
public:
    static constexpr uint64_t ReserveMs = 5 * 60000;
    void restore(uint64_t markMs) { _last = _reserved = markMs; }
    // `save(uint64_t mark)` stores the mark, true when it is in flash. False: no value, nothing was used.
    template <class Store>
    bool next(uint64_t nowMs, Store&& save, uint64_t& value) {
        // Milliseconds must remain distinct after conversion to binary64 seconds.
        constexpr uint64_t limit = (1ULL << 51) - ReserveMs;
        if (_last >= limit || nowMs > limit) return false;
        const uint64_t candidate = nowMs > _last ? nowMs : _last + 1;
        if (candidate > _reserved) {
            if (!save(candidate + ReserveMs)) return false;
            _reserved = candidate + ReserveMs;
        }
        value = _last = candidate;
        return true;
    }
private:
    uint64_t _last = 0, _reserved = 0;
};
constexpr double timestampSeconds(uint64_t ms) { return double(ms) / 1000.0; }

} // namespace handheld::outgoing
