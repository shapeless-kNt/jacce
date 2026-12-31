#pragma once
// Collect the public room directory across separate hub notices.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace handheld::rrc {

class ListLines {
public:
    static constexpr size_t Capacity = 2048;
    static constexpr uint64_t QuietMs = 4000;  // a line takes about 0.3 s at SF 7, 0.6 s at SF 8, and may wait for the channel

    // A roomless notice of the hub while a list is awaited. True = part of the list, nothing else to do with it.
    bool take(const uint8_t* bytes, size_t length, uint64_t now) {
        if (!bytes || !length) return false;
        std::string_view line(reinterpret_cast<const char*>(bytes), length);
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.remove_suffix(1);
        if (line == Header) {
            _length = 0; _omitted = 0; _active = true; _last = now;
            add(line);
            return true;
        }
        if (!_active || line.size() < 3 || line.substr(0, 2) != "  " || line.find('\n') != line.npos) return false;
        _last = now;
        if ((_omitted || !add(line)) && _omitted < UINT32_MAX) ++_omitted;
        return true;
    }
    void reset() { _active = false; _omitted = _length = 0; }
    bool active() const { return _active; }
    bool complete(uint64_t now) const { return _active && now - _last >= QuietMs; }
    // The list as one message; the parser knows the "(+N more)" of a list that was cut.
    std::string_view finish() {
        if (!_active) return {};
        if (_omitted) {
            char more[24];
            const int n = std::snprintf(more, sizeof more, "(+%u more)", unsigned(_omitted));
            std::memcpy(_text + _length, more, size_t(n));  // room for it is kept by add()
            _length += size_t(n);
        }
        _active = false;
        return {_text, _length};
    }

private:
    static constexpr std::string_view Header = "Registered public rooms:";
    bool add(std::string_view line) {
        if (line.size() > Capacity - 25 - _length) return false;
        std::memcpy(_text + _length, line.data(), line.size());
        _length += line.size();
        _text[_length++] = '\n';
        return true;
    }
    char _text[Capacity]{};
    size_t _length = 0;
    uint32_t _omitted = 0;
    uint64_t _last = 0;
    bool _active = false;
};

}  // namespace handheld::rrc
