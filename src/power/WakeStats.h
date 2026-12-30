#pragma once
#include "HoldTimes.h"
#include "ModemPath.h"
#include <atomic>
#include <cstdint>

namespace jacce::power {
// Fixed-size counters only. No extra timers, I/O or logging in the idle path.
// A counter has one producer (PM callbacks run under the IDF switch lock).
enum Wake : unsigned {
    Timer, Gpio, Other, Unknown, Skipped, Mixed, Imu, Kbd, Touch, Ri, Lora, Boot, NoPin,
    UiTimeout, MeshTimeout, KeyTimeout, PhoneTimeout, KeyFallback,
    ImuRead, PanelJobs, PanelMs, UiBusy, UiQuiet, MeshPass,
    DueUi, DueMesh, DueKey, DuePhone, DueOther, DueMultiple, SubTick,
    SoloUi, SoloMesh, SoloKey, SoloPhone, Count
};
struct WakeCounters {
    std::atomic<uint32_t> v[Count]{};
    void add(Wake id, uint32_t amount = 1) {
        v[id].store(v[id].load(std::memory_order_relaxed) + amount, std::memory_order_relaxed);
    }
};
static_assert(alignof(WakeCounters) >= 4);
inline WakeCounters wakeCounters;

// Publish each deadline before blocking. Sleep entry uses the
// minimum of the expected idle ticks and the next timer deadline.
// Only compare exact ticks. A match is a candidate, not an ISR identity.
// Align periodic safety probes to the same RTOS tick grid, instead of
// letting each task drift by its own processing time. Approach the grid
// gradually after an interrupt. Never extend the original timeout or
// turn a near boundary into a tight polling loop. Tick wrap simply
// changes the phase once. Only used for interruptible idle waits.
constexpr uint32_t idleTicks(uint32_t now, uint32_t period) {
    if (!period) return 0;
    const uint32_t phase = now % period;
    const uint32_t limit = period / 4;
    return period - (phase < limit ? phase : limit);
}

struct Deadlines {
    std::atomic<uint32_t> due[4]{};
    uint32_t target = 0;
    bool fractional = false;
    void arm(Wake slot, uint32_t tick, uint32_t delay) {
        due[slot - DueUi].store(tick + delay, std::memory_order_relaxed);
    }
    void clear(Wake slot) { due[slot - DueUi].store(0, std::memory_order_relaxed); }
    void enter(uint32_t tick, uint64_t us) {
        fractional = us > UINT32_MAX || (uint32_t(us) % 1000 != 0);
        target = tick + uint32_t(us) / 1000;
    }
    void timer(WakeCounters& counters, bool timerOnly = true) const {
        if (fractional) { counters.add(SubTick); return; }
        unsigned matches = 0, candidate = 0;
        for (unsigned i = 0; i < 4; ++i) {
            // Zero is reserved for inactive tasks, even at tick rollover.
            if (!target || due[i].load(std::memory_order_relaxed) != target) continue;
            counters.add(Wake(DueUi + i));
            candidate = i;
            ++matches;
        }
        if (!matches) counters.add(DueOther);
        else if (matches > 1) counters.add(DueMultiple);
        // Only one tracked deadline and no simultaneous non-timer wake.
        // Untracked sources may still share this tick.
        else if (timerOnly) counters.add(Wake(SoloUi + candidate));
    }
};
inline Deadlines deadlines;

struct WakeSample {
    HoldTimes holds;
    DtrTimes dtr;
    uint32_t v[Count]{};
    void read(const WakeCounters& src) {
        for (unsigned i = 0; i < Count; ++i) v[i] = src.v[i].load(std::memory_order_relaxed);
    }
    void difference(const WakeSample& now, const WakeSample& start) {
        holds.difference(now.holds, start.holds);
        dtr.difference(now.dtr, start.dtr);
        for (unsigned i = 0; i < Count; ++i) v[i] = now.v[i] - start.v[i];
    }
};

// UI task, at existing fuel gauge boundaries. Keep the last complete report
// when unlocking. Worst is the interval with the largest awake fraction.
struct WakeWindow {
    // Published with last/worst only. The current settings and 60 s
    // standby report may describe two different sampling intervals.
    struct Context { uint8_t profile; bool modem; ModemPath path; };
    Context context{3,false,ModemPath::Unknown};
    WakeSample start, previous, last, worst;
    uint32_t at = 0, sleptAt = 0, began = 0, seconds = 0;
    uint32_t peakMs = 0, peakAwake = 0;
    uint32_t sleptStart = 0, awakeMs = 0;
    int32_t peakMa = 0;
    // End-of-interval observations, not time spent asleep.
    uint32_t bqSleep = 0, bqSamples = 0;
    void sample(bool first, uint32_t now, uint32_t slept, int32_t ma,
                const WakeCounters& src = wakeCounters, HoldTimes holds = {}, DtrTimes dtr = {},
                Context observed = {3,false,ModemPath::Unknown}, bool bqFlag = false) {
        WakeSample current;
        current.read(src);
        current.holds = holds;
        current.dtr = dtr;
        if (first) {
            start = previous = current;
            began = at = now;
            sleptStart = sleptAt = slept;
            return;
        }
        const uint32_t dt = now - at;
        if (!dt) return;
        const uint32_t ds = slept - sleptAt;
        const uint32_t awake = ds < dt ? dt - ds : 0;
        if (at == began || uint64_t(awake) * peakMs > uint64_t(peakAwake) * dt) {
            worst.difference(current, previous);
            peakMs = dt;
            peakAwake = awake;
            peakMa = ma;
        }
        // Preserve the published report until the next complete interval.
        if (at == began) bqSleep = bqSamples = 0;
        ++bqSamples;
        if (bqFlag) ++bqSleep;
        last.difference(current, start);
        context = observed;
        const uint32_t span = now - began;
        seconds = span / 1000;
        awakeMs = slept - sleptStart < span ? span - (slept - sleptStart) : 0;
        previous = current;
        at = now;
        sleptAt = slept;
    }
};
inline WakeWindow wakeWindow;
}
