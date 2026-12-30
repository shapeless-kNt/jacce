#pragma once

#include "protocol/RrcTypes.h"

namespace handheld::rrc {

// Interface 0 is the radio. Other interfaces use TCP or local IP.
// Each request targets one live interface, never the whole radio set.
class SessionRoutes {
public:
    static constexpr uint8_t Count = 7;
    static constexpr uint8_t None = UINT8_MAX;
    enum class Probe : uint8_t { Cancel, Wait, Promote };

    bool observe(uint8_t id, uint32_t generation) {
        if (id >= Count || _generation[id] == generation) return false;
        _generation[id] = generation;
        const auto bit = uint8_t(1u << id);
        _live = generation ? uint8_t(_live | bit) : uint8_t(_live & ~bit);
        _asked &= uint8_t(~bit);
        _blocked &= uint8_t(~bit);
        if (_failedIp == id) _failedIp = None;
        if (_probe == id) _probe = None;
        return true;
    }

    bool any() const { return _live != 0; }
    bool ip() const { return (_live & ~1u) != 0; }
    bool usable(uint8_t id) const { return id < Count && _generation[id]; }
    void resetSearch() { _asked = _blocked = 0; _lastRequest = 0; }

    // A connected gateway can advertise a dead route. Give the radio time to
    // answer before using that same IP socket again. A new generation is fresh.
    void failedIp(uint8_t id, uint64_t now, bool upgrade) {
        if (!id || !usable(id)) return;
        _failedIp = id;
        _ipRetryAt = now + (upgrade ? 120000 : 30000);
    }

    bool deferred(uint8_t id, uint64_t now) const {
        return id != None && id == _failedIp && usable(0) && now < _ipRetryAt;
    }

    void startProbe(uint8_t id, uint64_t now) {
        _probe = id && usable(id) ? id : None;
        _probeUntil = now + 15000;
    }
    uint8_t takeProbe() {
        const auto id = _probe;
        _probe = None;
        return id;
    }
    Probe probeState(uint64_t now, bool verified, bool idle) const {
        if (_probe == None || !usable(0) || now >= _probeUntil) return Probe::Cancel;
        return verified && idle ? Probe::Promote : Probe::Wait;
    }

    uint8_t next(uint64_t now, bool ipOnly, uint32_t retryFloor = 0) const {
        if (_asked && now - _lastRequest < 2000) return None;
        const auto eligible = uint8_t(available(now) & (ipOnly ? 0x7e : 0x7f));
        const auto untried = uint8_t(eligible & ~_asked);
        if (!untried && now - _lastRequest < retryFloor) return None;
        const auto candidates = untried ? untried : uint8_t(eligible & _blocked);
        for (uint8_t id = 1; id < Count; ++id)
            if (candidates & (1u << id)) return id;
        return (candidates & 1u) ? 0 : None;
    }

    void attempted(uint8_t id, uint64_t now, bool admitted) {
        if (!usable(id)) return;
        const auto bit = uint8_t(1u << id);
        // Try other paths first. Allow one retry for a full stamp queue.
        if (!admitted && !(_asked & bit)) _blocked |= bit;
        else _blocked &= uint8_t(~bit);
        _asked |= bit;
        _lastRequest = now;
    }

    bool waitForIp(uint64_t now) const {
        return (available(now) & ~1u) && (!(_asked & ~1u) || (!(_asked & 1u) && now - _lastRequest < 2000));
    }

    static uint32_t roomRetry(uint8_t& attempts) {
        if (attempts >= 6) return 300000;
        return uint32_t(5000) << attempts++;
    }

    static bool keepUnsent(SendPhase phase, bool admitted, bool started) {
        return !admitted && !started && (phase == SendPhase::Saving || phase == SendPhase::Sending);
    }

private:
    uint8_t available(uint64_t now) const {
        return deferred(_failedIp, now) ? uint8_t(_live & ~(1u << _failedIp)) : _live;
    }
    uint64_t _lastRequest = 0, _probeUntil = 0, _ipRetryAt = 0;
    uint32_t _generation[Count]{};
    uint8_t _live = 0, _asked = 0, _blocked = 0;
    uint8_t _failedIp = None, _probe = None;
};

} // namespace handheld::rrc
