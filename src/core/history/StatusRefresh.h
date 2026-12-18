#pragma once

#include <cstdint>

namespace handheld::history {

class StatusRefresh {
public:
    static constexpr uint32_t GraceMs = 30000;
    void finish(bool unavailable, uint32_t now) {
        if (!unavailable) { *this = {}; return; }
        if (!_failing) { _since = now; _failing = true; }
        if (uint32_t(now - _since) >= GraceMs) _delayed = true;
    }
    bool delayed() const { return _delayed; }
private:
    uint32_t _since = 0;
    bool _failing = false, _delayed = false;
};

}
