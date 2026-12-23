#pragma once

#include "RrcTypes.h"
#include <algorithm>
#include <cstring>
#include <memory>
#include <new>

namespace handheld::rrc {

// Reply bursts can arrive between two UI polls, even when both asynchronous
// disk slots are occupied. Retain the complete frames, scoped to one hub.
class ReplyLog {
public:
    // A 3659-byte resource can expand to 10977 bytes of UTF-8.
    // Allocate frames lazily so short sessions retain only the used slots.
    static constexpr size_t Capacity = 26;
    uint32_t revision() const { return last_; }
    void clear() { for (auto& slot : slots_) slot.reset(); last_ = 0; }

    bool append(const uint8_t key[16], const ReplyView& reply) {
        if (!reply.text[0] || last_ == UINT32_MAX) return false;
        for (size_t i = 0; i < std::min<size_t>(last_, Capacity); ++i)
            if (!std::memcmp(slots_[i]->key, key, 16)) return false;
        auto& slot = slots_[last_ % Capacity];
        if (!slot) slot.reset(new (std::nothrow) Slot{});
        if (!slot) return false;
        auto& next = *slot;
        std::memcpy(next.key, key, 16);
        next.value = reply;
        next.value.sequence = ++last_;
        return true;
    }

    size_t read(uint32_t after, ReplyView* out, size_t capacity) const {
        if (!out || after >= last_) return 0;
        uint32_t at = std::max(after, last_ > Capacity ? last_ - uint32_t(Capacity) : 0u);
        size_t used = 0;
        while (at < last_ && used < capacity) out[used++] = slots_[at++ % Capacity]->value;
        return used;
    }
private:
    struct Slot { uint8_t key[16]{}; ReplyView value; };
    std::unique_ptr<Slot> slots_[Capacity];
    uint32_t last_ = 0;
};

}
