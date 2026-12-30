#pragma once
#include <cstdint>

namespace jacce::hal {
// Exactly one charger is fitted. Remember its address, never its state.
// The caller owns I2cGuard throughout each operation, including fallback.
template<uint8_t primary, uint8_t alternate>
class Charger {
    uint8_t preferred_ = primary;

    template<class Bus>
    static int read(Bus& bus, uint8_t addr, uint8_t reg) {
        bus.beginTransmission(addr);
        bus.write(reg);
        if (bus.endTransmission(false) != 0 || bus.requestFrom(addr, uint8_t(1)) != 1) return -1;
        return bus.read();
    }

    template<class Bus>
    int probe(Bus& bus, uint8_t reg) {
        int value = read(bus, preferred_, reg);
        if (value >= 0) return value;
        const uint8_t other = preferred_ == primary ? alternate : primary;
        value = read(bus, other, reg);
        if (value >= 0) preferred_ = other;
        return value;
    }

    template<class Bus>
    static bool update(Bus& bus, uint8_t reg, uint8_t mask, uint8_t bits) {
        // Preserve the board's original write order. Never write using
        // a cached register value, even after an unsuccessful transfer.
        const uint8_t addresses[] = {primary, alternate};
        for (auto addr : addresses) {
            const int current = read(bus, addr, reg);
            if (current < 0) continue;
            const auto next = uint8_t((current & ~mask) | bits);
            if (next == current && reg == 0) return true;
            bus.beginTransmission(addr);
            bus.write(reg);
            bus.write(next);
            if (bus.endTransmission() == 0) return true;
        }
        return false;
    }

public:
    uint8_t address() const { return preferred_; }
    template<class Bus> int status(Bus& bus) { return probe(bus, 0x0B); }
    static int usb(int raw) {
        if (raw < 0) return -1;
        const int source = (raw >> 5) & 7;
        return (raw & 4) && source != 0 && source != 7;
    }
    template<class Bus> int hiz(Bus& bus) {
        const int raw = probe(bus, 0x00);
        return raw < 0 ? -1 : (raw >> 7) & 1;
    }
    template<class Bus> bool setHiz(Bus& bus, bool on) {
        return update(bus, 0x00, 0x80, on ? 0x80 : 0);
    }
    template<class Bus> bool setBatfetOff(Bus& bus, bool off) {
        return update(bus, 0x09, off ? 0x28 : 0x20, off ? 0x20 : 0);
    }
};
}
