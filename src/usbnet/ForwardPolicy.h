#pragma once
#include <cstdint>
namespace jacce::fw::usbnet {
// Host order. Only the USB peer is allowed to originate forwarded traffic.
constexpr uint32_t subnet = 0xc0a8f400u;  // 192.168.244.0/24
constexpr bool local(uint32_t address) { return (address & 0xffffff00u) == subnet; }
constexpr bool peer(uint32_t address) { return address > subnet + 1 && address < subnet + 255; }
constexpr bool canRoute(bool enabled, int usb, int ppp, int def, int from, int to,
                        uint32_t source, uint32_t destination, bool translatedReply) {
    if (!enabled || usb <= 0 || ppp <= 0 || usb == ppp || def != ppp) return false;
    if (from == usb && to == ppp) return peer(source) && !local(destination);
    return from == ppp && to == usb && translatedReply && peer(destination);
}
}
