#pragma once

#include <cstdint>

namespace jacce::net {

enum class Priority : uint8_t { WifiFirst, LteFirst, WifiOnly, LteOnly };
enum class Uplink : uint8_t { None, Wifi, Lte };

struct LinkInputs {
    Priority priority = Priority::WifiFirst;
    bool wifi_enabled = false;
    bool wifi_connected = false;
    bool lte_up = false;
};

struct LinkDecision {
    bool wifi_allowed = false;
    bool lte_allowed = false;
    Uplink active = Uplink::None;
};

inline LinkDecision decide(const LinkInputs& in) {
    LinkDecision d;
    d.wifi_allowed = in.wifi_enabled && in.priority != Priority::LteOnly;
    const bool wifi = d.wifi_allowed && in.wifi_connected;
    switch (in.priority) {
        case Priority::WifiFirst: d.lte_allowed = !wifi; break;
        case Priority::LteFirst:
        case Priority::LteOnly: d.lte_allowed = true; break;
        case Priority::WifiOnly: d.lte_allowed = false; break;
    }
    const bool lte = d.lte_allowed && in.lte_up;
    switch (in.priority) {
        case Priority::WifiFirst:
        case Priority::WifiOnly: d.active = wifi ? Uplink::Wifi : lte ? Uplink::Lte : Uplink::None; break;
        case Priority::LteFirst:
        case Priority::LteOnly: d.active = lte ? Uplink::Lte : wifi ? Uplink::Wifi : Uplink::None; break;
    }
    return d;
}

}
