#pragma once

#include <atomic>
#include <cstdint>
#include <time.h>

namespace handheld {

class ClockConfidence {
public:
    static bool synchronized() { return (_state.load(std::memory_order_acquire) & Synced) != 0; }
    static void markSynchronized(time_t epoch) {
        if (epoch > 1700000000) _state.fetch_or(Synced, std::memory_order_release);
    }
    // A configured server or a stale "synced" bit is not a fresh sample.
    static bool networkSyncCompleted(time_t epoch) {
        if (epoch <= 1700000000) return false;
        markSynchronized(epoch);
        _networkSyncs.fetch_add(1, std::memory_order_release);
        return true;
    }
    static uint32_t networkSyncCount() { return _networkSyncs.load(std::memory_order_acquire); }
    static bool canSeedApproximate() { return _state.load(std::memory_order_acquire) == 0; }
    static void networkSyncStarted() {

        _state.fetch_or(NetworkStarted, std::memory_order_release);
    }

private:
    enum : uint8_t { Synced = 1, NetworkStarted = 2 };
    inline static std::atomic<uint8_t> _state{0};
    inline static std::atomic<uint32_t> _networkSyncs{0};
};

}
