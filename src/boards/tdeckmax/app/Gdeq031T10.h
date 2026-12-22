#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>

// GDEQ031T10, monochrome UC8253. Coordinates are inclusive. The panel retains
// the previous picture in its OLD SRAM while the host prepares the next one.
template <class Bus>
class Gdeq031T10 {
public:
    static constexpr int width = 240;
    static constexpr int height = 320;

    void begin() {
        bus_.reset();
        started_ = true;
        valid_ = false;
    }

    bool refresh(const uint8_t* pixels, bool full, int left, int top, int right, int bottom) {
        if (!pixels || left < 0 || top < 0 || right >= width || bottom >= height ||
            left > right || top > bottom) return false;

        if (!started_) begin();
        full = full || !valid_;
        const Window area = full ? Window{0, 0, width - 1, height - 1}
                                 : Window{left & ~7, top, right | 7, bottom};
        const size_t count = pack(pixels, area);
        const bool ok = transfer(area, count, full);
        if (!ok) begin();
        valid_ = ok;
        return ok;
    }

private:
    enum Command : uint8_t {
        Panel = 0x00, PowerOff = 0x02, PowerOn = 0x04, OldImage = 0x10, Display = 0x12, NewImage = 0x13,
        Interval = 0x50, SetWindow = 0x90, PartialIn = 0x91, PartialOut = 0x92,
        Cascade = 0xe0, ForceTemperature = 0xe5
    };
    struct Window {
        int left, top, right, bottom;
    };
    Bus bus_;
    bool started_ = false;
    bool valid_ = false;
    alignas(4) uint8_t packed_[height * (width / 8)];

    size_t pack(const uint8_t* pixels, Window w) {
        size_t used = 0;
        for (int y = w.top; y <= w.bottom; ++y) {
            const uint8_t* src = pixels + y * width + w.left;
            for (int x = w.left; x <= w.right; x += 8) {
                uint8_t value = 0;
                for (int bit = 0; bit < 8; ++bit)
                    value = uint8_t((value << 1) | (*src++ == 0));
                packed_[used++] = value;
            }
        }
        return used;
    }

    bool command(Command code, std::initializer_list<uint8_t> data = {}) {
        const uint8_t value = code;
        if (!bus_.write(false, &value, 1)) return false;
        for (uint8_t arg : data)
            if (!bus_.write(true, &arg, 1)) return false;
        return true;
    }

    bool prepare() {
        if (!command(Panel, {0x1e, 0x0d})) return false;
        bus_.settle();
        return command(Panel, {0x1f, 0x0d});
    }

    bool select(Window w) {
        return command(PartialIn) &&
               command(SetWindow, {uint8_t(w.left), uint8_t(w.right),
                                   uint8_t(w.top >> 8), uint8_t(w.top),
                                   uint8_t(w.bottom >> 8), uint8_t(w.bottom), 1});
    }

    bool plane(Command image, Window area, size_t count, bool configure) {
        bus_.settle();
        if ((configure && !prepare()) || !select(area) || !command(image) ||
            !bus_.write(true, packed_, count) || !command(PartialOut)) return false;
        bus_.settle();
        return true;
    }

    bool transfer(Window area, size_t count, bool full) {
        // A full cycle seeds both image planes. For differential refreshes
        // only NEW changes before the panel drives the selected rows.
        if (full && !plane(OldImage, area, count, !valid_)) return false;
        if (!plane(NewImage, area, count, false)) return false;
        if (!full && !select(area)) return false;
        if (!command(Cascade, {0x02}) ||
            !command(ForceTemperature, {uint8_t(full ? 0x5a : 0x79)}) ||
            !command(Interval, {uint8_t(full ? 0x97 : 0xd7)}) ||
            !command(PowerOn) || !bus_.waitReady(2000) ||
            !command(Display) || !bus_.waitReady(12000)) return false;
        if (!full && !command(PartialOut)) return false;
        // UC8253 POF shuts down the panel voltages without entering deep sleep.
        if (!command(PowerOff) || !bus_.waitReady(2000)) return false;
        // Seed the next differential update with the image just displayed.
        return plane(OldImage, area, count, true);
    }
};
