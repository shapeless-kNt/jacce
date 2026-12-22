#include "check.h"
#include "power/EnergyPolicy.h"
#include "power/GnssPolicy.h"

using namespace jacce::power;
using Profile = EnergyProfile;

TEST(stored_profile_fails_safe) {
    for (unsigned i = 0; i < 256; ++i) {
        const auto p = profileFromStorage(uint8_t(i));
        if (i > 2) CHECK(p == Profile::Balanced);
        else CHECK(uint8_t(p) == i);
    }
}

TEST(all_profiles_preserve_active_work) {
    for (unsigned i = 0; i < 3; ++i) {
        EnergyPolicy p{Profile(i), false};
        CHECK(!p.maximum() && !p.batch());
        CHECK_EQ(p.rrcRetryFloorMs(), 0u);
        CHECK_EQ(p.serviceWaitMs(0), 100u);
        CHECK_EQ(p.wifiRetryMs(255), 30000u);
        p.standby = true;
        CHECK_EQ(p.maximum(), i == 2);
        CHECK_EQ(p.batch(), i != 0);
        CHECK_EQ(p.serviceWaitMs(0), i == 2 ? 500u : i ? 250u : 100u);
        CHECK_EQ(p.rrcRetryFloorMs(), i == 2 ? 30000u : i ? 15000u : 0u);
        CHECK_EQ(p.serviceWaitMs(4), i == 2 ? 80u : i ? 40u : 10u);
        for (unsigned mask = 1; mask < 512; ++mask)
            if (mask != 4) CHECK_EQ(p.serviceWaitMs(mask), 10u);
        CHECK_EQ(p.wifiRetryMs(0), 30000u);
        CHECK_EQ(p.wifiRetryMs(255), i == 2 ? 480000u : i ? 120000u : 30000u);
    }
}

TEST(shared_motion_power) {
    for (unsigned bits = 0; bits < 8; ++bits)
        CHECK_EQ(motionRequired(bits & 1, bits & 2, bits & 4), bits != 0);
}

TEST(conserve_time_only_windows) {
    for (int synced = 0; synced < 2; ++synced) {
        GnssPolicy gps;
        GnssInputs in;
        in.conserve = true;
        in.clock_synced = synced;
        const uint32_t start = UINT32_MAX - 10000u;
        const uint32_t deadline = start + (synced ? 45000u : 120000u);
        CHECK(gps.step(in, start));
        CHECK(gps.step(in, deadline - 1));
        CHECK(!gps.step(in, deadline));
        in.location_enabled = true;
        CHECK(gps.step(in, deadline + 1));
        CHECK(gps.why() == GnssPolicy::Why::Location);
    }
}

int main() { return jacce_test::runAll(); }
