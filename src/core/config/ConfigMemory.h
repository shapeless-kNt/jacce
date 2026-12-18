#pragma once

#include <esp_heap_caps.h>
#include <Arduino.h>
#include "config/BoardConfig.h"
#include "storage/StorageContract.h"
#include "storage/StorageJsonAllocator.h"
#include <limits>

namespace handheld::config {

struct Memory {
    static constexpr size_t AllocationOverhead = 32;
    static constexpr size_t charge(size_t bytes) {
        return !bytes ? 0 : bytes > SIZE_MAX - AllocationOverhead ? SIZE_MAX
            : bytes + AllocationOverhead;
    }

    static constexpr size_t stringCharge(size_t length) {
        return length < 14 ? 0 : length > SIZE_MAX - 16 ? SIZE_MAX
            : charge((length + 16) & ~size_t(15));
    }
    static bool admits(size_t incrementalCharge) {
#if defined(STORAGE_ASYNC_WRITES) && STORAGE_ASYNC_WRITES
        using storage::Budget;
        const size_t free = ESP.getFreeHeap(), largest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
        return free >= Budget::CardHeapFloor && largest >= Budget::CardLargestBlockFloor &&
            incrementalCharge <= free - Budget::CardHeapFloor &&
            incrementalCharge <= largest - Budget::CardLargestBlockFloor;
#else
        (void)incrementalCharge;
        return true;
#endif
    }

    static bool reserveString(String& value, size_t length) {
        return admits(stringCharge(length)) && value.reserve(length) && admits(0);
    }
};

class JsonAllocator final : public storage::JsonAllocator {
public:
    using storage::JsonAllocator::JsonAllocator;
    void* allocate(size_t size) override {
        if (size > SIZE_MAX - headerBytes() ||
            !Memory::admits(Memory::charge(size + headerBytes()))) return nullptr;
        void* result = storage::JsonAllocator::allocate(size);
        if (result && !Memory::admits(0)) {
            storage::JsonAllocator::deallocate(result);
            return nullptr;
        }
        return result;
    }
};

}
