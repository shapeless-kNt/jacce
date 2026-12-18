#pragma once

#include <cstddef>
#include <cstdint>

namespace handheld::gnss {

struct UbxUtc {
    uint16_t year = 0;
    uint8_t month = 0, day = 0, hour = 0, minute = 0, second = 0;
    int32_t nano = 0;
    uint32_t accuracyNs = 0;
    uint8_t flags = 0;

    bool trusted() const { return (flags & 0x07) == 0x07 && accuracyNs < 1000000000u; }
};

inline size_t ubxPollTimeUtc(uint8_t out[8]) {
    out[0] = 0xB5; out[1] = 0x62; out[2] = 0x01; out[3] = 0x21; out[4] = 0; out[5] = 0;
    uint8_t a = 0, b = 0;
    for (int i = 2; i < 6; ++i) { a = uint8_t(a + out[i]); b = uint8_t(b + a); }
    out[6] = a; out[7] = b;
    return 8;
}

class UbxReader {
public:
    bool feed(uint8_t c) {
        switch (_state) {
        case 0: if (c == 0xB5) _state = 1; return false;
        case 1: _state = c == 0x62 ? 2 : (c == 0xB5 ? 1 : 0); return false;
        case 2: _cls = c; _a = c; _b = _a; _state = 3; return false;
        case 3: _id = c; sum(c); _state = 4; return false;
        case 4: _len = c; sum(c); _state = 5; return false;
        case 5:
            _len |= uint16_t(c) << 8; sum(c); _at = 0;
            if (_len > sizeof _payload) { _state = 0; return false; }
            _state = _len ? 6 : 7; return false;
        case 6: _payload[_at++] = c; sum(c); if (_at == _len) _state = 7; return false;
        case 7: _state = c == _a ? 8 : 0; return false;
        case 8:
            _state = 0;
            if (c != _b || _cls != 0x01 || _id != 0x21 || _len != 20) return false;
            decode();
            return true;
        }
        _state = 0;
        return false;
    }
    const UbxUtc& utc() const { return _utc; }

private:
    void sum(uint8_t c) { _a = uint8_t(_a + c); _b = uint8_t(_b + _a); }
    uint32_t u32(size_t at) const {
        return uint32_t(_payload[at]) | uint32_t(_payload[at + 1]) << 8 | uint32_t(_payload[at + 2]) << 16 |
               uint32_t(_payload[at + 3]) << 24;
    }
    void decode() {
        _utc.accuracyNs = u32(4);
        _utc.nano = int32_t(u32(8));
        _utc.year = uint16_t(_payload[12] | _payload[13] << 8);
        _utc.month = _payload[14]; _utc.day = _payload[15];
        _utc.hour = _payload[16]; _utc.minute = _payload[17]; _utc.second = _payload[18];
        _utc.flags = _payload[19];
    }
    uint8_t _payload[32]{};
    UbxUtc _utc;
    uint16_t _len = 0, _at = 0;
    uint8_t _state = 0, _cls = 0, _id = 0, _a = 0, _b = 0;
};

}
