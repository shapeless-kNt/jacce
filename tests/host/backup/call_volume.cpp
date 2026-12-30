#include "CallVolume.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

using jacce::fw::CallVolume;

struct Preferences {
    int saved = -1;
    bool writeOk = true;
    bool readOk = true;
    unsigned writes = 0;
    bool isKey(const char* key) const {
        assert(!std::strcmp(key, "call_vol"));
        return saved >= 0;
    }
    uint8_t getUChar(const char* key, uint8_t fallback) const {
        return isKey(key) && readOk ? uint8_t(saved) : fallback;
    }
    size_t putUChar(const char* key, uint8_t value) {
        assert(!std::strcmp(key, "call_vol"));
        assert(value <= 5);
        ++writes;
        if (!writeOk) return 0;
        saved = value;
        return 1;
    }
};

static void idleRead() {
    constexpr uint8_t unset = CallVolume::unset;
    for (uint8_t saved = 0; saved <= 5; ++saved) {
        for (uint8_t actual = 0; actual <= 5; ++actual) {
            Preferences p;
            CallVolume source;
            assert(!source.observedIdle(actual)); // no NVS lookup yet
            source.load(p);
            assert(!source.hasPreference());
            for (int32_t bad : {INT32_MIN, -256, -1, 6, 255, 256, INT32_MAX})
                assert(!source.observedIdle(bad));
            assert(!source.dirty() && !source.hasPreference());
            assert(source.observedIdle(saved) && source.hasPreference() && source.dirty());
            assert(!source.observedIdle(actual));
            assert(source.sync(p) && p.saved == saved && p.writes == 1);
            assert(!source.observedIdle(actual) && !source.dirty());

            CallVolume target;
            target.load(p);
            assert(target.hasPreference() && !target.observedIdle(actual));
            assert(target.sync(p) && p.writes == 1 && p.saved == saved);
            assert(target.reported(actual, true) == (actual == saved ? unset : saved));
            target.endCall();
            assert(!target.observedIdle(actual));
            target.requested(actual);
            assert(target.reported(actual, true) == unset);
            target.endCall();
            assert(!target.observedIdle(saved));
            assert(target.sync(p) && p.saved == actual && p.writes == (saved == actual ? 1u : 2u));
        }
    }

    Preferences p;
    CallVolume v;
    v.load(p);
    v.requested(4);
    assert(!v.observedIdle(4) && !v.dirty());
    v.rejected(4);
    assert(!v.observedIdle(4) && !v.hasPreference());
    v.endCall();
    assert(v.observedIdle(0));
    p.writeOk = false;
    assert(!v.sync(p) && v.dirty() && !v.observedIdle(2) && p.saved == -1);
    p.writeOk = true;
    p.readOk = false;
    assert(!v.sync(p) && v.dirty() && p.saved == 0 && p.writes == 2);
    p.readOk = true;
    assert(v.sync(p) && !v.dirty() && p.saved == 0 && p.writes == 2);

    CallVolume unreadable;
    p.readOk = false;
    unreadable.load(p);
    assert(!unreadable.hasPreference() && !unreadable.observedIdle(3));
    assert(!unreadable.sync(p) && p.saved == 0 && p.writes == 2);
    p.readOk = true;

    CallVolume concurrent;
    p.saved = -1;
    concurrent.load(p);
    assert(concurrent.observedIdle(3));
    p.saved = 5;
    assert(concurrent.sync(p) && p.saved == 5 && p.writes == 2);
    assert(concurrent.reported(3, true) == 5);

    CallVolume manual;
    p.saved = -1;
    manual.load(p);
    assert(manual.observedIdle(3));
    manual.requested(2);
    assert(manual.reported(2, true) == unset);
    manual.load(p); // a reload must not discard an unsaved preference
    assert(manual.sync(p) && p.saved == 2 && p.writes == 3);
}

int main() {
    idleRead();
    constexpr uint8_t unset = CallVolume::unset;
    for (uint8_t step = 0; step <= 5; ++step) {
        Preferences p;
        CallVolume v;
        v.load(p);
        assert(v.sync(p) && p.saved == -1);
        assert(v.reported(step, true) == unset && !v.dirty());
        v.endCall();
        v.requested(step);
        uint8_t other = (step + 1) % 6;
        assert(v.reported(other, true) == unset && !v.dirty());
        assert(v.reported(step, true) == unset && v.dirty());
        assert(v.sync(p) && !v.dirty() && p.saved == step && p.writes == 1);
        v.endCall();
        assert(v.reported(other, true) == step);
        assert(v.reported(other, true) == unset);
        assert(v.reported(step, true) == unset);
        assert(!v.dirty() && v.sync(p) && p.writes == 1);

        CallVolume restored;
        restored.load(p);
        assert(restored.unreported(false)==unset);
        assert(restored.unreported(true)==step);
        assert(restored.unreported(true)==unset);
        assert(!restored.dirty() && restored.sync(p) && p.writes==1);
        restored.endCall();
        restored.requested(other);
        assert(restored.unreported(true)==unset);
        restored.rejected(other);
        assert(restored.unreported(true)==unset);
        restored.endCall();
        for (uint8_t actual = 0; actual <= 5; ++actual) {
            assert(restored.reported(actual, false) == unset);
            assert(restored.reported(actual, true) == (actual == step ? unset : step));
            assert(restored.reported(other, true) == unset);
            restored.endCall();
        }
        restored.requested(other);
        restored.rejected(other);
        assert(restored.reported(other, true) == unset && !restored.dirty());
        restored.endCall();
        restored.requested(other);
        restored.endCall();
        assert(restored.reported(other, true) == step && !restored.dirty());
        restored.endCall();
        restored.requested(other);
        assert(restored.reported(other, false) == unset && restored.dirty());
        assert(restored.reported(step, true) == unset);
        restored.endCall();

        p.writeOk = false;
        assert(!restored.sync(p) && restored.dirty() && p.saved == step);
        p.writeOk = true;
        p.readOk = false;
        assert(!restored.sync(p) && restored.dirty());
        p.readOk = true;
        assert(restored.sync(p) && !restored.dirty() && p.saved == other);
        p.saved = step;
        assert(!restored.sync(p));
        p.saved = -1;
        assert(!restored.sync(p));
    }

    Preferences p;
    CallVolume v;
    v.requested(3);
    v.requested(4);
    assert(v.reported(3, true) == unset && v.sync(p) && p.saved == 3);
    assert(v.reported(4, true) == unset && v.sync(p) && p.saved == 4);
    v.requested(1);
    v.requested(2);
    v.rejected(2);
    assert(v.reported(1, true) == unset && v.sync(p) && p.saved == 1);
    v.requested(1);
    assert(v.reported(1, true) == unset && !v.dirty());
    assert(p.writes == 3);
    for (int invalid = 6; invalid <= 255; ++invalid) {
        CallVolume fresh;
        p.saved = invalid;
        fresh.load(p);
        assert(!fresh.observedIdle(1) && !fresh.hasPreference());
        assert(!fresh.sync(p));
        fresh.requested(uint8_t(invalid));
        fresh.rejected(-invalid);
        fresh.rejected(invalid);
        assert(fresh.reported(uint8_t(invalid), true) == unset);
        assert(fresh.reported(3, true) == unset && !fresh.dirty());
    }
    std::puts("PASS call volume idle capture, preferences, restore and backup checkpoint");
}
