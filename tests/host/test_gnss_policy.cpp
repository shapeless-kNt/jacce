#include "check.h"
#include "power/GnssPolicy.h"
#include "core/hal/ClockConfidence.h"

using namespace jacce::power;
using P = GnssPolicy;

namespace {
constexpr uint32_t kMin = 60000;
}

TEST(on_at_boot_until_the_clock_is_set) {
    GnssPolicy p;
    GnssInputs in;
    CHECK(p.step(in, 0));
    CHECK(p.why() == P::Why::Sync);
    CHECK(p.step(in, 5 * kMin));
    in.clock_synced = true;
    in.gnss_syncs = 1;
    CHECK(!p.step(in, 6 * kMin));
    CHECK_EQ(p.msUntilNextWindow(6 * kMin), P::kRefreshMs);
}

TEST(sntp_ends_a_sync_window_too) {
    GnssPolicy p;
    GnssInputs in;
    CHECK(p.step(in, 0));
    in.clock_synced = true;
    CHECK(!p.step(in, kMin));
}

TEST(no_clock_backs_off_up_to_the_cap) {
    GnssPolicy p;
    GnssInputs in;
    uint32_t t = 0;
    CHECK(p.step(in, t));
    t += P::kWindowMs;
    CHECK(!p.step(in, t));
    uint32_t wait = P::kFirstRetryMs;
    for (int i = 0; i < 6; ++i) {
        CHECK(!p.step(in, t + wait - 1));
        t += wait;
        CHECK(p.step(in, t));
        CHECK(p.why() == P::Why::Sync);
        t += P::kWindowMs;
        CHECK(!p.step(in, t));
        wait = wait * 2 > P::kLimitRetryMs ? P::kLimitRetryMs : wait * 2;
    }
    CHECK_EQ(p.msUntilNextWindow(t), P::kLimitRetryMs);
}

TEST(daily_refresh_ends_at_a_new_gnss_sync) {
    GnssPolicy p;
    GnssInputs in;
    in.clock_synced = true;
    CHECK(p.step(in, 0));
    CHECK(p.why() == P::Why::Refresh);
    in.gnss_syncs = 3;
    CHECK(!p.step(in, kMin));
    CHECK(!p.step(in, kMin + P::kRefreshMs - 1));
    CHECK(p.step(in, kMin + P::kRefreshMs));
    CHECK(p.why() == P::Why::Refresh);
    CHECK(p.step(in, 2 * kMin + P::kRefreshMs));
    CHECK(!p.step(in, kMin + P::kRefreshMs + P::kWindowMs));
    CHECK_EQ(p.msUntilNextWindow(kMin + P::kRefreshMs + P::kWindowMs), P::kRefreshMs);
}

TEST(short_refresh_does_not_stop_navigation) {
    GnssPolicy p;
    GnssInputs in;
    in.clock_synced = true;
    CHECK(p.step(in, 0));
    CHECK(!p.step(in, 90000));
    in.location_enabled = true;
    CHECK(p.step(in, 90001));
}

TEST(location_keeps_it_on) {
    GnssPolicy p;
    GnssInputs in;
    in.location_enabled = true;
    in.clock_synced = true;
    in.gnss_syncs = 1;
    CHECK(p.step(in, 0));
    CHECK(p.step(in, 10 * P::kRefreshMs));
    CHECK(p.why() == P::Why::Location);
    in.location_enabled = false;
    in.gnss_syncs = 2;
    CHECK(!p.step(in, 10 * P::kRefreshMs + 1));
}

TEST(time_off_and_location_off_never_on) {
    GnssPolicy p;
    GnssInputs in;
    in.time_enabled = false;
    for (uint32_t t = 0; t < 3 * P::kRefreshMs; t += P::kWindowMs) CHECK(!p.step(in, t));
}

TEST(console_hold) {
    GnssPolicy p;
    GnssInputs in;
    in.clock_synced = true;
    in.gnss_syncs = 1;
    p.step(in, 0);
    in.gnss_syncs = 2;
    CHECK(!p.step(in, kMin));
    p.hold(kMin, 10 * kMin);
    CHECK(p.step(in, 2 * kMin));
    CHECK(p.why() == P::Why::Hold);
    p.hold(3 * kMin, kMin);
    CHECK(p.step(in, 10 * kMin));
    CHECK(!p.step(in, 11 * kMin));
}

TEST(millis_wrap) {
    GnssPolicy p;
    GnssInputs in;
    const uint32_t t0 = 0xFFFFFFFFu - 2 * kMin;
    CHECK(p.step(in, t0));
    CHECK(p.step(in, t0 + 5 * kMin));
    CHECK(!p.step(in, t0 + P::kWindowMs));
    CHECK(!p.step(in, t0 + P::kWindowMs + P::kFirstRetryMs - 1));
    CHECK(p.step(in, t0 + P::kWindowMs + P::kFirstRetryMs));
}

TEST(console_release) {
    GnssPolicy p;
    GnssInputs in;
    CHECK(p.step(in, 0));
    p.release(in, 2 * kMin);
    CHECK(!p.step(in, 2 * kMin));
    CHECK(!p.step(in, 2 * kMin + P::kFirstRetryMs - 1));
    CHECK(p.step(in, 2 * kMin + P::kFirstRetryMs));
    p.hold(40 * kMin, 10 * kMin);
    p.release(in, 41 * kMin);
    CHECK(!p.step(in, 41 * kMin));
}

TEST(network_sample_during_retry_avoids_refresh_until_tomorrow) {
    using C = handheld::ClockConfidence;
    const auto previous = C::networkSyncCount();
    C::networkSyncStarted();
    CHECK(!C::networkSyncCompleted(1700000000));
    CHECK_EQ(C::networkSyncCount(),previous);
    CHECK(C::networkSyncCompleted(1800000000));
    CHECK(C::synchronized());
    CHECK_EQ(C::networkSyncCount(),previous+1);
    for (bool standby : {true,false}) {
        GnssPolicy p;
        GnssInputs in;
        in.conserve=standby;
        uint32_t t=UINT32_MAX-400;
        CHECK(p.step(in,t));
        t+=standby ? 120000u : P::kWindowMs;
        CHECK(!p.step(in,t));
        CHECK_EQ(p.msUntilNextWindow(t),P::kFirstRetryMs);
        t+=500;
        in.clock_synced=true;
        in.network_syncs=C::networkSyncCount();
        CHECK(!p.step(in,t));
        CHECK_EQ(p.retryMs(),P::kFirstRetryMs);
        CHECK(!p.step(in,t+P::kFirstRetryMs));
        CHECK(!p.step(in,t+P::kRefreshMs-1));
        CHECK(p.step(in,t+P::kRefreshMs));
        CHECK(p.why()==P::Why::Refresh);
        ++in.network_syncs;
        CHECK(!p.step(in,t+P::kRefreshMs+1));
    }
}

TEST(network_samples_preserve_location_and_hold) {
    GnssPolicy p;
    GnssInputs in;
    in.clock_synced=true;
    in.network_syncs=1;
    CHECK(!p.step(in,0));
    p.hold(1,5000);
    CHECK(p.step(in,1));
    CHECK(p.why()==P::Why::Hold);
    in.location_enabled=true;
    ++in.network_syncs;
    CHECK(p.step(in,5001));
    CHECK(p.why()==P::Why::Location);
    in.location_enabled=false;
    CHECK(!p.step(in,5002));
    CHECK_EQ(p.msUntilNextWindow(5002),P::kRefreshMs-1);
}

TEST(disabled_receiver_never_counts_as_a_failed_attempt) {
    GnssPolicy p;
    GnssInputs in;
    CHECK(p.step(in,0));
    CHECK(!p.step(in,5,false));
    CHECK(p.why()==P::Why::Off);
    CHECK(p.step(in,P::kWindowMs+1));
    in.clock_synced=true;
    ++in.network_syncs;
    uint32_t t=P::kWindowMs+2;
    CHECK(!p.step(in,t,false));
    CHECK(!p.step(in,t+P::kRefreshMs-1));
    for(unsigned day=1;day<=60;++day) {
        t+=P::kRefreshMs;
        CHECK(!p.step(in,t,false));
    }
    CHECK(p.step(in,t+1));
    CHECK(p.why()==P::Why::Refresh);
}

TEST(frequent_network_samples_do_not_start_the_receiver) {
    GnssPolicy p;
    GnssInputs in;
    in.clock_synced=true;
    for(unsigned i=0;i<24*7;++i) {
        ++in.network_syncs;
        CHECK(!p.step(in,i*3600000u));
        CHECK(!p.step(in,i*3600000u+3599999u));
    }
    CHECK(p.step(in,(24*7-1)*3600000u+P::kRefreshMs));
}

int main() { return jacce_test::runAll(); }
