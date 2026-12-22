#include "check.h"
#include "net/LinkPolicy.h"

using namespace jacce::net;
using jacce::model::EnergyProfile;
using jacce::power::EnergyPolicy;

namespace {
LinkDecision run(Priority p, bool enabled, bool wifi, bool lte) {
    LinkInputs in;
    in.priority = p;
    in.wifi_enabled = enabled;
    in.wifi_connected = wifi;
    in.lte_up = lte;
    return decide(in);
}
}

TEST(wifi_first_prefers_wifi_and_holds_lte_back) {
    auto d = run(Priority::WifiFirst, true, true, true);
    CHECK(d.active == Uplink::Wifi);
    CHECK(!d.lte_allowed);
    d = run(Priority::WifiFirst, true, false, true);
    CHECK(d.active == Uplink::Lte);
    CHECK(d.lte_allowed);
    d = run(Priority::WifiFirst, true, false, false);
    CHECK(d.active == Uplink::None);
    CHECK(d.wifi_allowed && d.lte_allowed);
}

TEST(lte_first_uses_wifi_between_sessions) {
    auto d = run(Priority::LteFirst, true, true, false);
    CHECK(d.active == Uplink::Wifi);
    CHECK(d.lte_allowed && d.wifi_allowed);
    d = run(Priority::LteFirst, true, true, true);
    CHECK(d.active == Uplink::Lte);
}

TEST(wifi_only_never_lte) {
    auto d = run(Priority::WifiOnly, true, false, true);
    CHECK(!d.lte_allowed);
    CHECK(d.active == Uplink::None);
    d = run(Priority::WifiOnly, true, true, false);
    CHECK(d.active == Uplink::Wifi);
}

TEST(lte_only_never_wifi) {
    auto d = run(Priority::LteOnly, true, true, false);
    CHECK(!d.wifi_allowed);
    CHECK(d.active == Uplink::None);
    d = run(Priority::LteOnly, true, true, true);
    CHECK(d.active == Uplink::Lte);
}

TEST(wifi_off_is_off_everywhere) {
    for (Priority p : {Priority::WifiFirst, Priority::LteFirst, Priority::WifiOnly, Priority::LteOnly}) {
        const auto d = run(p, false, true, false);
        CHECK(!d.wifi_allowed);
        CHECK(d.active != Uplink::Wifi);
    }
}

TEST(hub_outage_requires_continuous_demand_and_respects_explicit_policies) {
    constexpr EnergyPolicy policy{EnergyProfile::Performance, false};
    HubFailover h;
    for (Priority p : {Priority::WifiOnly, Priority::LteOnly, Priority::LteFirst}) {
        LinkInputs in{p, true, true, true};
        for (auto now : {0u, 60000u, 900000u}) {
            const auto d = h.step(in, now, true, false, true, policy);
            CHECK(!d.tcp_lte_demand);
            CHECK(d.active == decide(in).active && d.lte_allowed == decide(in).lte_allowed);
        }
    }
    LinkInputs in{Priority::WifiFirst, true, true, false};
    CHECK(!h.step(in, 0, true, false, true, policy).lte_allowed);
    CHECK(!h.step(in, 15000, true, true, true, policy).lte_allowed);
    CHECK(!h.step(in, 15001, true, false, true, policy).lte_allowed);
    CHECK(!h.step(in, 30000, true, false, true, policy).lte_allowed);
    CHECK(h.step(in, 30001, true, false, true, policy).tcp_lte_demand);
    CHECK(!h.step(in, 30002, true, false, false, policy).lte_allowed);
    CHECK(!h.step(in, 60000, false, false, true, policy).lte_allowed);
    CHECK(!h.step(in, 61000, true, false, true, policy).lte_allowed);
    CHECK(h.step(in, 76000, true, false, true, policy).tcp_lte_demand);
    CHECK(!h.step(in, 76001, true, true, true, policy).tcp_lte_demand);
}

TEST(hub_failover_keeps_wifi_during_ppp_setup_and_tests_it_before_releasing_lte) {
    for (auto profile : {EnergyProfile::Performance, EnergyProfile::Balanced, EnergyProfile::Maximum}) {
        for (bool standby : {true, false}) {
            const EnergyPolicy policy{profile, standby};
            const auto grace = HubFailover::timeoutMs(policy);
            const auto cooldown = HubFailover::cooldownMs(policy);
            HubFailover h;
            LinkInputs in{Priority::WifiFirst, true, true, false};
            uint32_t now = UINT32_MAX - 1000;
            auto poll = [&](uint32_t elapsed, bool connected) {
                now += elapsed;
                return h.step(in, now, true, connected, true, policy);
            };
            CHECK(!poll(0, false).lte_allowed);
            CHECK(!poll(grace - 1, false).tcp_lte_demand);
            const auto setup = poll(1, false);
            CHECK(setup.active == Uplink::Wifi && setup.wifi_allowed && setup.lte_allowed && setup.tcp_lte_demand);
            CHECK(poll(120000, false).tcp_lte_demand);
            in.lte_up = true;
            CHECK(poll(10, false).active == Uplink::Lte);
            CHECK(poll(cooldown - 1, true).active == Uplink::Lte);
            const auto test = poll(1, true);
            CHECK(test.active == Uplink::Wifi && test.tcp_lte_demand);
            CHECK(poll(grace - 1, false).active == Uplink::Wifi);
            CHECK(poll(1, false).active == Uplink::Lte);
            CHECK(poll(cooldown, true).active == Uplink::Wifi);
            CHECK(poll(10, true).tcp_lte_demand);
            CHECK(poll(2999, true).tcp_lte_demand);
            const auto back = poll(1, true);
            CHECK(back.active == Uplink::Wifi && !back.lte_allowed && !back.tcp_lte_demand);
        }
    }
}

TEST(hub_unreachable_on_both_links_releases_lte_until_cooldown_expires) {
    constexpr EnergyPolicy policy{EnergyProfile::Maximum, true};
    constexpr auto grace = HubFailover::timeoutMs(policy);
    constexpr auto cooldown = HubFailover::cooldownMs(policy);
    static_assert(cooldown > HubFailover::cooldownMs({EnergyProfile::Balanced, true}));
    HubFailover h;
    LinkInputs in{Priority::WifiFirst, true, true, true};
    auto poll = [&](uint32_t now) { return h.step(in, now, true, false, true, policy); };
    CHECK(!poll(0).lte_allowed);
    CHECK(poll(grace).active == Uplink::Lte);
    CHECK(poll(grace + 10).active == Uplink::Lte);
    const auto release = poll(2 * grace + 10);
    CHECK(release.active == Uplink::Wifi && !release.tcp_lte_demand && !release.lte_allowed);
    in.lte_up = false;
    CHECK(!poll(2 * grace + cooldown + 9).tcp_lte_demand);
    CHECK(poll(2 * grace + cooldown + 10).tcp_lte_demand);
}

TEST(wifi_association_flaps_keep_the_working_cellular_hub) {
    constexpr EnergyPolicy policy{EnergyProfile::Balanced, false};
    HubFailover h;
    LinkInputs in{Priority::WifiFirst, true, false, true};
    auto poll = [&](uint32_t now) { return h.step(in, now, true, true, true, policy); };
    CHECK(poll(0).active == Uplink::Lte);
    in.wifi_connected = true;
    CHECK(poll(100).tcp_lte_demand);
    in.wifi_connected = false;
    CHECK(poll(200).active == Uplink::Lte);
    in.wifi_connected = true;
    CHECK(poll(300).active == Uplink::Lte);
    CHECK(poll(200 + HubFailover::cooldownMs(policy)).active == Uplink::Wifi);
    in.priority = Priority::WifiOnly;
    CHECK(!poll(200000).tcp_lte_demand);
}

int main() { return jacce_test::runAll(); }
