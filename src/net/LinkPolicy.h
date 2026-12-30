#pragma once

#include <cstdint>
#include "power/EnergyPolicy.h"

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
    bool tcp_lte_demand = false;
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

// Association can outlive a usable Internet connection. Only an outstanding
// hub operation can request cellular fallback. DataPolicy owns PPP retries.
class HubFailover {
public:
    static constexpr uint32_t timeoutMs(power::EnergyPolicy policy) {
        return policy.profile == model::EnergyProfile::Performance ? 15000u :
               policy.profile == model::EnergyProfile::Balanced ? 30000u : 45000u;
    }

    static constexpr uint32_t cooldownMs(power::EnergyPolicy policy) {
        return policy.profile == model::EnergyProfile::Performance ? 60000u :
               policy.profile == model::EnergyProfile::Balanced ? (policy.standby ? 240000u : 120000u) :
               (policy.standby ? 600000u : 300000u);
    }

    LinkDecision step(const LinkInputs& in, uint32_t now, bool tcpWanted, bool tcpConnected,
                      bool ltePermitted, power::EnergyPolicy policy) {
        auto d = decide(in);
        if (!ltePermitted || !tcpWanted || in.priority != Priority::WifiFirst || !d.wifi_allowed) {
            reset();
            return d;
        }
        if (!in.wifi_connected) {
            if (phase_ == Phase::TestWifi && in.lte_up) enter(Phase::Lte, now);
            else if (phase_ != Phase::Lte || !in.lte_up) enter(Phase::Away, now);
            return d;
        }

        const auto holdLte = [&](Uplink active) {
            d.lte_allowed = d.tcp_lte_demand = true;
            d.active = active;
            return d;
        };
        const auto timeout = timeoutMs(policy);
        const auto cooldown = cooldownMs(policy);
        const auto elapsed = uint32_t(now - since_);
        switch (phase_) {
        case Phase::Away:
            // A new station association alone cannot confirm hub connectivity.
            if (in.lte_up) {
                enter(Phase::TestWifi, now);
                return holdLte(Uplink::Wifi);
            }
            enter(Phase::Wifi, now);
            break;
        case Phase::Lte:
            if (!in.lte_up) {
                enter(Phase::Starting, now);
                return holdLte(Uplink::Wifi);
            }
            if (sustained(!tcpConnected, now, timeout)) {
                // Neither network reached the hub. Release the extra PPP
                // session while the station continues its ordinary TCP retries.
                enter(Phase::Cooldown, now);
                return d;
            }
            if (elapsed < cooldown) return holdLte(Uplink::Lte);
            enter(Phase::TestWifi, now);
            return holdLte(Uplink::Wifi);
        case Phase::TestWifi:
            // Ignore the old TCP state on the switch itself. Only a stable
            // connection on the new route can release the working fallback.
            if (!in.lte_up || sustained(tcpConnected, now, 3000u)) {
                reset();
                return d;
            }
            if (!tcpConnected && elapsed >= timeout) {
                enter(Phase::Lte, now);
                return holdLte(Uplink::Lte);
            }
            return holdLte(Uplink::Wifi);
        case Phase::Cooldown:
            if (tcpConnected) reset();
            if (tcpConnected || elapsed < cooldown) return d;
            enter(Phase::Starting, now);
            break;
        case Phase::Wifi:
        case Phase::Starting:
            break;
        }
        if (tcpConnected) {
            reset();
            return d;
        }
        if (phase_ == Phase::Wifi && !sustained(true, now, timeout)) return d;
        if (!in.lte_up) {
            if (phase_ != Phase::Starting) enter(Phase::Starting, now);
            return holdLte(Uplink::Wifi);
        }
        enter(Phase::Lte, now);
        return holdLte(Uplink::Lte);
    }

    void reset() { *this = {}; }

private:
    enum class Phase : uint8_t { Wifi, Away, Starting, Lte, TestWifi, Cooldown };
    Phase phase_ = Phase::Wifi;
    bool timing_ = false;
    uint32_t since_ = 0, observed_ = 0;
    void enter(Phase phase, uint32_t now) {
        phase_ = phase;
        since_ = now;
        timing_ = false;
    }
    bool sustained(bool condition, uint32_t now, uint32_t interval) {
        if (!condition) timing_ = false;
        else if (!timing_) { timing_ = true; observed_ = now; }
        return timing_ && uint32_t(now - observed_) >= interval;
    }
};

}
