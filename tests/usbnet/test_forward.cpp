#include "ForwardPolicy.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

namespace net = jacce::fw::usbnet;

constexpr int usb = 3, ppp = 7, other = 9;
constexpr uint32_t base = 0xc0a8f400, remote = 0xcb00715a; // 192.168.244.0 and TEST-NET-3

static void check_addresses() {
    static_assert(net::subnet == base);
    for (uint32_t address = base - 1; address <= base + 256; ++address) {
        const bool inside = address >= base && address <= base + 255;
        const bool client = address >= base + 2 && address <= base + 254;
        assert(net::local(address) == inside);
        assert(net::peer(address) == client);
        assert(net::canRoute(true, usb, ppp, ppp, usb, ppp, address, remote, false) == client);
        assert(net::canRoute(true, usb, ppp, ppp, ppp, usb, remote, address, true) == client);
        // A packet from the uplink without a matching translation must never pass.
        assert(!net::canRoute(true, usb, ppp, ppp, ppp, usb, remote, address, false));
        if (inside) assert(!net::canRoute(true, usb, ppp, ppp, usb, ppp, base + 2, address, false));
    }
    assert(!net::canRoute(true, usb, ppp, ppp, usb, ppp, remote, 0xc6336401, false));
    assert(!net::canRoute(true, usb, ppp, ppp, ppp, usb, remote, 0xc6336401, true));
}

static void check_interfaces() {
    // Both directions must close when disconnected, when another uplink becomes
    // the default, or when an unrelated interface tries to use the USB route.
    constexpr int interfaces[] = {-1, 0, usb, ppp, other};
    for (bool enabled : {false, true}) {
        for (int def : interfaces) {
            const bool connected = enabled && def == ppp;
            for (int from : interfaces) {
                for (int to : interfaces) {
                    assert(net::canRoute(enabled, usb, ppp, def, from, to, base + 2, remote, false)
                           == (connected && from == usb && to == ppp));
                    assert(net::canRoute(enabled, usb, ppp, def, from, to, remote, base + 2, true)
                           == (connected && from == ppp && to == usb));
                }
            }
        }
    }
    for (int bad : {-1, 0}) {
        assert(!net::canRoute(true, bad, ppp, ppp, bad, ppp, base + 2, remote, false));
        assert(!net::canRoute(true, bad, ppp, ppp, ppp, bad, remote, base + 2, true));
        assert(!net::canRoute(true, usb, bad, bad, usb, bad, base + 2, remote, false));
        assert(!net::canRoute(true, usb, bad, bad, bad, usb, remote, base + 2, true));
    }
    assert(!net::canRoute(true, usb, usb, usb, usb, usb, base + 2, remote, false));
    assert(!net::canRoute(true, usb, usb, usb, usb, usb, remote, base + 2, true));
}

int main() {
    check_addresses();
    check_interfaces();
    std::puts("USB to PPP routing and translated return traffic passed");
}
