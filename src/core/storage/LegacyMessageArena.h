#pragma once

#include <esp_heap_caps.h>
#include "StorageContract.h"
#include "AlignedStorageMemory.h"
#include <Arduino.h>
#include <atomic>
#include <cstdlib>

namespace handheld::storage {

class LegacyMessageArena {
public:
    bool reserve() {
        if (_memory) return true;
        if (!Budget::canReserveLegacy(ESP.getFreeHeap(), heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL))) return false;
        void* memory = allocateAlignedStorage(Budget::LegacyScratch);
        if (!memory) return false;
        if (ESP.getFreeHeap() < Budget::CardHeapFloor ||
            heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) < Budget::CardLargestBlockFloor) {
            freeAlignedStorage(memory); return false;
        }
        _memory = memory; _capacity = Budget::LegacyScratch;
        return true;
    }

    bool reduce() {
        if (!_memory || _borrowed.test_and_set(std::memory_order_acquire)) return false;
        void* reduced = !legacyNeeded() && _capacity > Budget::ReducedLegacyScratch
            ? allocateAlignedStorage(Budget::ReducedLegacyScratch) : nullptr;
        if (reduced) {
            freeAlignedStorage(_memory);
            _memory = reduced; _capacity = Budget::ReducedLegacyScratch;
        }
        _borrowed.clear(std::memory_order_release);
        return reduced != nullptr;
    }
    bool available() const { return _memory != nullptr; }
    size_t capacity() const { return _capacity; }

    void noteLegacy() { _legacyNeeded.store(true, std::memory_order_relaxed); }
    bool legacyNeeded() const { return _legacyNeeded.load(std::memory_order_relaxed); }
    void* borrow() {

        if (!_memory || _borrowed.test_and_set(std::memory_order_acquire)) return nullptr;
        return _memory;
    }
    void release() { _borrowed.clear(std::memory_order_release); }

private:
    void* _memory = nullptr;
    size_t _capacity = 0;
    std::atomic<bool> _legacyNeeded{false};
    std::atomic_flag _borrowed = ATOMIC_FLAG_INIT;
};

inline LegacyMessageArena& legacyMessageArena() {
    static LegacyMessageArena arena;
    return arena;
}

class LegacyMessageBorrow {
public:
    explicit LegacyMessageBorrow(bool acquire = true)
        : _memory(acquire ? legacyMessageArena().borrow() : nullptr) {}
    ~LegacyMessageBorrow() { if (_memory) legacyMessageArena().release(); }
    LegacyMessageBorrow(const LegacyMessageBorrow&) = delete;
    LegacyMessageBorrow& operator=(const LegacyMessageBorrow&) = delete;
    void* data() const { return _memory; }
private:
    void* _memory;
};

}
