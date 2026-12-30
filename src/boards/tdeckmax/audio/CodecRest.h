#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include "power/PowerTransition.h"

namespace handheld::voice {

// Serialize owner handoff with recovery, not with audio streaming. Neither
// audio nor I2C locks may be held by the caller when starting a session.
class CodecRest {
    std::mutex mutex_;
    std::atomic<bool> pending_{false};
    jacce::power::PowerTransition retry_;
    const void* owner_ = nullptr;
    int (*const read_)(uint8_t);
    bool verifyOnly_ = false;

    template<class Clock>
    void verify(Clock now) {
        // ES8311 rev 10: clocks, analog power and VMID, PGA/modulator,
        // DAC power and reference. Ignore unrelated and reserved bits.
        static constexpr uint8_t checks[][3] = {
            {0x01,0x3f,0x00}, {0x0d,0xff,0xfc}, {0x0e,0x60,0x60}, {0x12,0x03,0x02}
        };
        bool ok = true;
        for (const auto& test : checks) {
            const int v = read_(test[0]);
            if (v < 0 || (v & test[1]) != test[2]) {
                // A failed read alone is not a reason to replay the sequence.
                verifyOnly_ = v < 0;
                ok = false;
                break;
            }
        }
        retry_.record(false, ok, now());
        pending_ = !ok;
    }

    template<class Write, class Clock>
    void suspend(Write write, Clock now) {
        static constexpr uint8_t seq[][2] = {
            {0x32, 0x00}, {0x17, 0x00}, {0x0e, 0xff}, {0x12, 0x02}, {0x14, 0x00},
            {0x0d, 0xfa}, {0x15, 0x00}, {0x02, 0x10}, {0x00, 0x00}, {0x00, 0x1f},
            {0x01, 0x30}, {0x01, 0x00}, {0x45, 0x00}, {0x0d, 0xfc}, {0x02, 0x00}
        };
        bool ok = true;
        for (const auto& r : seq) ok = write(r[0], r[1]) && ok;
        verifyOnly_ = false;
        if (ok) verify(now);
        else {
            retry_.record(false, false, now());
            pending_ = true;
        }
    }

public:
    explicit CodecRest(int (*read)(uint8_t)) : read_(read) {}
    bool claim(const void* device) {
        std::lock_guard<std::mutex> g(mutex_);
        if (owner_) return false;
        owner_ = device;
        verifyOnly_ = false;
        pending_ = false;
        return true;
    }

    bool owns(const void* device) {
        std::lock_guard<std::mutex> g(mutex_);
        return owner_ == device;
    }

    // No channel was opened. A failed presence probe must not trigger
    // a full sequence on every foreground retry of prepare().
    void absent(const void* device, uint32_t now) {
        std::lock_guard<std::mutex> g(mutex_);
        if (owner_ != device) return;
        retry_ = {};
        retry_.record(false, false, now);
        pending_ = true;
        owner_ = nullptr;
    }

    // nullptr is reserved for the initial shutdown before the UI starts.
    template<class Write, class Clock>
    void release(const void* device, Write write, Clock now) {
        std::lock_guard<std::mutex> g(mutex_);
        if (owner_ != device) return;
        retry_ = {};
        suspend(write, now);
        owner_ = nullptr;
    }

    template<class Probe, class Write, class Clock>
    void service(Probe probe, Write write, Clock now) {
        if (!pending_.load()) return;
        std::unique_lock<std::mutex> g(mutex_, std::try_to_lock);
        if (!g || owner_ || !pending_.load() || !retry_.due(false, now())) return;
        // Don't issue fifteen more writes against a missing peripheral.
        if (verifyOnly_) verify(now);
        else if (!probe()) retry_.record(false, false, now());
        else suspend(write, now);
    }
};

}
