#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

template <class Bus>
class Gdeq031T10 {
public:
    static constexpr int width = 240;
    static constexpr int height = 320;

    bool refresh(const uint8_t* pixels, bool full, int left, int top, int right, int bottom) {
        if (!pixels || left < 0 || top < 0 || right >= width || bottom >= height ||
            left > right || top > bottom) return false;

        full = full || !valid_;
        Window window = full ? Window{0, 0, width - 1, height - 1}
                             : Window{left & ~7, top, right | 7, bottom};
        if (window.right - window.left == 7) {
            if (window.left) window.left -= 8;
            else window.right += 8;
        }
        if (window.top == window.bottom) {
            if (window.top) --window.top;
            else ++window.bottom;
        }

        if (!valid_) std::memset(previous_, 0xff, sizeof previous_);
        valid_ = false;
        bus_.reset();
        if (!bus_.waitReady(1000) || !command(Booster, {0x17, 0x17, 0x17}) ||
            !command(PowerOn) || !bus_.waitReady(2000)) {
            bus_.reset();
            return false;
        }

        const bool sent = transfer(pixels, window, full);
        const bool off = command(PowerOff) && bus_.waitReady(2000) && command(DeepSleep, {0xa5});
        valid_ = sent && off;
        if (!valid_) bus_.reset();
        return valid_;
    }

private:
    enum Command : uint8_t {
        Panel = 0x00, PowerOff = 0x02, PowerOn = 0x04, Booster = 0x06, DeepSleep = 0x07,
        OldImage = 0x10, Display = 0x12, NewImage = 0x13, Interval = 0x50, Resolution = 0x61,
        SetWindow = 0x90, PartialIn = 0x91, PartialOut = 0x92
    };
    struct Window {
        int left, top, right, bottom;
    };
    static constexpr int stride = width / 8;
    static constexpr uint8_t whiteIsOne = 0xd7;
    static constexpr uint8_t ignorePrevious = 0x20;
    alignas(4) uint8_t previous_[height * stride];
    Bus bus_;
    bool valid_ = false;

    bool command(Command code, std::initializer_list<uint8_t> data = {}) {
        const uint8_t value = code;
        return bus_.write(false, &value, 1) &&
               (!data.size() || bus_.write(true, data.begin(), data.size()));
    }

    bool transfer(const uint8_t* pixels, Window w, bool full) {
        const uint8_t interval = full ? whiteIsOne | ignorePrevious : whiteIsOne;
        if (!command(Panel, {0x1f, 0x0d}) ||
            !command(Resolution, {width, height >> 8, height & 0xff}) ||
            !command(Interval, {interval})) return false;
        if (!full && (!command(PartialIn) ||
            !command(SetWindow, {uint8_t(w.left), uint8_t(w.right),
                                 uint8_t(w.top >> 8), uint8_t(w.top),
                                 uint8_t(w.bottom >> 8), uint8_t(w.bottom), 1}))) return false;

        if (!plane(OldImage, pixels, w) || !plane(NewImage, pixels, w) ||
            !command(Display) || !bus_.waitReady(12000)) return false;
        return (full || command(PartialOut)) && command(Interval, {whiteIsOne});
    }

    bool plane(Command code, const uint8_t* pixels, Window w) {
        if (!command(code)) return false;
        const int rowBytes = (w.right - w.left + 1) / 8;
        for (int y = w.top; y <= w.bottom; ++y) {
            auto* row = previous_ + y * stride + w.left / 8;
            if (code == NewImage) {
                const auto* src = pixels + y * width + w.left;
                for (int i = 0; i < rowBytes; ++i) {
                    uint8_t packed = 0;
                    for (int bit = 0; bit < 8; ++bit)
                        packed = uint8_t((packed << 1) | (*src++ == 0));
                    row[i] = packed;
                }
            }
            if (!bus_.write(true, row, rowBytes)) return false;
        }
        return true;
    }
};
