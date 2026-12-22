#include "check.h"
#include "net/DataPolicy.h"
#include "net/LinkPolicy.h"

using namespace jacce::net;
using A = DataPolicy::Action;
using R = DataPolicy::Reason;

namespace {
DataInputs base(DataMode m = DataMode::OnDemand) {
    DataInputs in;
    in.mode = m;
    in.registered = true;
    in.hub_set = true;
    return in;
}
}

TEST(off_never_comes_up) {
    DataPolicy p;
    auto in = base(DataMode::Off);
    p.request(R::Sync, 0);
    p.request(R::Manual, 0);
    CHECK(p.step(in, 1) == A::None);
    in.link = LinkState::Up;
    CHECK(p.step(in, 2) == A::Down);
}

TEST(always_up_while_registered) {
    DataPolicy p;
    auto in = base(DataMode::Always);
    in.registered = false;
    CHECK(p.step(in, 0) == A::None);
    in.registered = true;
    CHECK(p.step(in, 1) == A::Up);
    in.link = LinkState::Starting;
    CHECK(p.step(in, 2) == A::None);
    in.link = LinkState::Failed;
    CHECK(p.step(in, 3) == A::None);
    CHECK(p.step(in, 3 + DataPolicy::kRetryMs) == A::Up);
}

TEST(failed_negotiations_back_off_from_each_attempt_across_clock_wrap) {
    DataPolicy p;
    auto in = base(DataMode::Always);
    uint32_t t = UINT32_MAX - 10000u;
    CHECK(p.step(in, t) == A::Up);
    const uint32_t delays[] = {60000, 120000, 240000, 480000, 480000};
    for (uint32_t wait : delays) {
        in.link = LinkState::Starting;
        CHECK(p.step(in, t + 50) == A::None);
        CHECK(p.step(in, t + 44000) == A::None);
        // A negotiation timeout can end directly in Down.
        in.link = LinkState::Down;
        CHECK(p.step(in, t + 45000) == A::None);
        CHECK(p.step(in, t + wait - 1) == A::None);
        t += wait;
        CHECK(p.step(in, t) == A::Up);
    }
}

TEST(failed_without_starting_counts_once_and_success_clears_the_backoff) {
    DataPolicy p;
    auto in = base();
    in.utility_active = true;
    CHECK(p.step(in, 0) == A::Up);
    in.link = LinkState::Failed;
    for (uint32_t t = 1; t < 60000; t += 250) CHECK(p.step(in, t) == A::None);
    CHECK(p.step(in, 60000) == A::Up);
    CHECK(p.step(in, 60001) == A::None);
    CHECK(p.step(in, 179999) == A::None);
    CHECK(p.step(in, 180000) == A::Up);
    in.link = LinkState::Up;
    CHECK(p.step(in, 180001) == A::None);
    in.link = LinkState::Down;
    CHECK(p.step(in, 180002) == A::Up);
    in.link = LinkState::Failed;
    CHECK(p.step(in, 240001) == A::None);
    CHECK(p.step(in, 240002) == A::Up);
}

TEST(recovered_phone_clears_failed_ppp_delay_without_starting_unwanted_data) {
    DataPolicy p;
    auto in = base(DataMode::Always);
    CHECK(p.step(in, 0) == A::Up);
    in.link = LinkState::Failed;
    CHECK(p.step(in, 60000) == A::Up);
    CHECK(p.step(in, 62000) == A::None);
    p.afterTelephony();
    in.registered = false;
    CHECK(p.step(in, 63000) == A::None);
    in.registered = true;
    CHECK(p.step(in, 64000) == A::Up);
    in.mode = DataMode::Off;
    p.afterTelephony();
    CHECK(p.step(in, 65000) == A::None);
    in.mode = DataMode::OnDemand;
    CHECK(p.step(in, 66000) == A::None);
}

TEST(unaccepted_data_requests_keep_the_first_interval) {
    DataPolicy p;
    auto in = base(DataMode::Always);
    for (uint32_t t = 0; t < 600000; t += 60000) {
        CHECK(p.step(in, t) == A::Up);
        CHECK(p.step(in, t + 59999) == A::None);
    }
    in.link = LinkState::Starting;
    CHECK(p.step(in, 600000) == A::None);
    in.link = LinkState::Down;
    CHECK(p.step(in, 600001) == A::Up);
    CHECK(p.step(in, 720000) == A::None);
    CHECK(p.step(in, 720001) == A::Up);
}

TEST(ending_demand_resets_retries_while_manual_retries_still_require_registration) {
    DataPolicy p;
    auto in = base();
    in.utility_active = true;
    CHECK(p.step(in, 0) == A::Up);
    in.link = LinkState::Failed;
    CHECK(p.step(in, 60000) == A::Up);
    CHECK(p.step(in, 120000) == A::None);
    in.utility_active = false;
    CHECK(p.step(in, 120001) == A::None);
    in.utility_active = true;
    CHECK(p.step(in, 120002) == A::Up);
    CHECK(p.step(in, 180002) == A::Up);
    CHECK(p.step(in, 240002) == A::None);
    in.registered = false;
    p.request(R::Manual, 240003);
    CHECK(p.step(in, 240003) == A::None);
    in.registered = true;
    CHECK(p.step(in, 240004) == A::Up);
    CHECK(p.step(in, 300003) == A::None);
    CHECK(p.step(in, 300004) == A::Up);
    in.link = LinkState::Starting;
    p.request(R::Manual, 300005);
    CHECK(p.step(in, 300005) == A::None);
}

TEST(idle_on_demand_stays_down) {
    DataPolicy p;
    auto in = base();
    for (uint32_t t = 0; t < 3600000; t += 1000) CHECK(p.step(in, t) == A::None);
}

TEST(send_waits_for_lora_first) {
    DataPolicy p;
    auto in = base();
    in.queued = 1;
    p.request(R::Send, 1000);
    CHECK(p.step(in, 2000) == A::None);
    in.queued = 0;
    CHECK(p.step(in, 1000 + DataPolicy::kSendGraceMs) == A::None);
    CHECK(!p.wantUp());
}

TEST(send_brings_lte_up_after_grace_then_lingers) {
    DataPolicy p;
    auto in = base();
    in.queued = 1;
    p.request(R::Send, 0);
    CHECK(p.step(in, DataPolicy::kSendGraceMs - 1) == A::None);
    CHECK(p.step(in, DataPolicy::kSendGraceMs) == A::Up);
    in.link = LinkState::Up;
    const uint32_t t0 = DataPolicy::kSendGraceMs + 5000;
    CHECK(p.step(in, t0) == A::None);
    in.queued = 0;
    CHECK(p.step(in, t0 + 1000) == A::None);
    CHECK(p.step(in, t0 + DataPolicy::kLingerMs + 1000) == A::Down);
    in.link = LinkState::Down;
    CHECK(p.step(in, t0 + DataPolicy::kLingerMs + 2000) == A::None);
}

TEST(no_hub_no_on_demand) {
    DataPolicy p;
    auto in = base();
    in.hub_set = false;
    in.queued = 1;
    p.request(R::Send, 0);
    p.request(R::Sync, 0);
    CHECK(p.step(in, DataPolicy::kSendGraceMs) == A::None);
}

TEST(sync_comes_up_at_once_and_resyncs_on_connect) {
    DataPolicy p;
    auto in = base();
    p.request(R::Sync, 100);
    CHECK(p.step(in, 200) == A::Up);
    CHECK(p.takeSyncOnConnect());
    CHECK(!p.takeSyncOnConnect());
}

TEST(session_cap_stops_a_stuck_queue) {
    DataPolicy p;
    auto in = base();
    in.queued = 3;
    p.request(R::Send, 0);
    uint32_t t = DataPolicy::kSendGraceMs;
    CHECK(p.step(in, t) == A::Up);
    in.link = LinkState::Up;
    bool down = false;
    for (; t < DataPolicy::kLimitSessionMs + DataPolicy::kLingerMs + 60000; t += 1000)
        if (p.step(in, t) == A::Down) {
            down = true;
            break;
        }
    CHECK(down);
    CHECK(t >= DataPolicy::kLimitSessionMs);
}

TEST(timer_session) {
    DataPolicy p;
    auto in = base();
    p.setInterval(15, 0);
    CHECK(p.step(in, 15 * 60000 - 1) == A::None);
    CHECK(p.step(in, 15 * 60000) == A::Up);
    CHECK(p.takeSyncOnConnect());
    in.link = LinkState::Up;
    CHECK(p.step(in, 15 * 60000 + DataPolicy::kTimedMs + 1) == A::Down);
}

TEST(manual_hold_until_release) {
    DataPolicy p;
    auto in = base();
    in.hub_set = false;
    p.request(R::Manual, 0);
    CHECK(p.step(in, 0) == A::Up);
    in.link = LinkState::Up;
    CHECK(p.step(in, 3600000) == A::None);
    p.release();
    CHECK(p.step(in, 3600001) == A::Down);
    CHECK(p.step(in, 3600002) == A::None);
}

TEST(wraparound) {
    DataPolicy p;
    auto in = base();
    const uint32_t t0 = 0xFFFFFFFFu - 5000;
    p.request(R::Sync, t0);
    CHECK(p.step(in, t0) == A::Up);
    in.link = LinkState::Up;
    CHECK(p.step(in, t0 + 30000) == A::None);
    CHECK(p.step(in, t0 + DataPolicy::kLingerMs + 1) == A::Down);
}

TEST(foreground_stream_demand_without_hub_and_release) {
    DataPolicy p;auto in=base();in.hub_set=false;in.utility_active=true;
    CHECK(p.step(in,0)==A::Up);
    in.link=LinkState::Up;CHECK(p.step(in,3600000)==A::None);
    in.utility_active=false;CHECK(p.step(in,3600001)==A::Down);
}
TEST(foreground_stream_demand_never_overrides_off_or_registration) {
    DataPolicy p;auto in=base();in.hub_set=false;in.utility_active=true;
    in.mode=DataMode::Off;CHECK(p.step(in,0)==A::None);
    in.link=LinkState::Up;CHECK(p.step(in,1)==A::Down);
    in.link=LinkState::Down;in.mode=DataMode::OnDemand;in.registered=false;
    CHECK(p.step(in,2)==A::None);
    in.registered=true;CHECK(p.step(in,3)==A::Up);
}
TEST(rrc_wifi_lte_handover) {
    DataPolicy policy;
    auto in=base();
    LinkInputs links;
    links.wifi_enabled=true;
    for(unsigned i=0;i<100;i++){
        const auto now=i*600000u;
        links.wifi_connected=false;links.lte_up=false;
        in.link=LinkState::Down;
        auto route=decide(links);
        in.utility_active=route.active!=Uplink::Wifi && in.hub_set;
        CHECK(route.lte_allowed && policy.step(in,now)==A::Up);
        links.lte_up=true;in.link=LinkState::Up;
        CHECK(decide(links).active==Uplink::Lte);
        CHECK(policy.step(in,now+1)==A::None);
        CHECK(policy.step(in,now+500000)==A::None);
        links.wifi_connected=true;route=decide(links);
        CHECK(route.active==Uplink::Wifi);
        in.utility_active=route.active!=Uplink::Wifi && in.hub_set;
        in.mode=DataMode::Off;
        CHECK(policy.step(in,now+500001)==A::Down);
        in.mode=DataMode::OnDemand;
    }
}
int main() { return jacce_test::runAll(); }
