#include "check.h"
#include "power/EnergyPolicy.h"
#include "power/GnssPolicy.h"
#include "power/PowerTransition.h"

using namespace jacce::power;
using Profile = EnergyProfile;

TEST(idle_floor_preserves_driver_headroom) {
    for (unsigned i=0; i<3; ++i) {
        EnergyPolicy p{Profile(i),false};
        CHECK_EQ(p.idleFloor(false,true,false),0u);
        CHECK_EQ(p.idleFloor(true,true,false),40u);
        CHECK(!p.restModem(false,false));
        CHECK(!p.restModem(true,true));
        CHECK_EQ(p.restModem(true,false),i==2);
        p.standby=true;
        CHECK_EQ(p.idleFloor(true,true,false),40u >> i);
        CHECK_EQ(p.idleFloor(true,false,false),i==2 ? 40u : 0u);
        CHECK_EQ(p.idleFloor(true,true,true),0u);
        CHECK_EQ(p.idleFloor(true,false,true),0u);
    }
}

TEST(gnss_only_batches_clock_windows_with_uart_headroom) {
    for (unsigned i = 0; i < 3; ++i) {
        const EnergyPolicy profile{Profile(i), true};
        const auto normal = profile.serviceWaitMs(1);
        for (bool refresh : {false,true}) {
            GnssPolicy gps;
            GnssInputs in;
            in.conserve = true;
            in.clock_synced = refresh;
            CHECK(gps.step(in, 0));
            CHECK_EQ(gps.serviceMs(normal,true,0,false),10u);
            for (unsigned baud : {9600u,38400u,115200u}) {
                const auto wait = gps.serviceMs(normal,true,baud,false);
                CHECK_EQ(wait, baud == 9600 ? 50u : baud == 38400 ? 20u : 10u);
                CHECK_EQ(gps.serviceMs(normal,false,baud,false),10u);
                CHECK_EQ(gps.serviceMs(normal,true,baud,true),1u);
                // Full 8N1 line, including five ms scheduling jitter.
                CHECK((baud * (wait+5) + 9999) / 10000 <= 192);
            }
            gps.hold(1,1000);
            CHECK(gps.step(in,1));
            CHECK_EQ(gps.serviceMs(normal,true,9600,false),10u);
            in.location_enabled = true;
            CHECK(gps.step(in,1002));
            CHECK_EQ(gps.serviceMs(normal,true,9600,false),10u);
        }
    }
}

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
        CHECK_EQ(p.motionLatencyMs(true, false), 250u);
        CHECK_EQ(p.motionLatencyMs(true, true), 200u);
        CHECK_EQ(p.rrcRetryFloorMs(), 0u);
        CHECK_EQ(p.serviceWaitMs(0), 100u);
        CHECK_EQ(p.serviceWaitMs(0,true), 100u);
        CHECK_EQ(p.wifiRetryMs(255), 30000u);
        p.standby = true;
        CHECK_EQ(p.maximum(), i == 2);
        CHECK_EQ(p.motionLatencyMs(true, false), i==2 ? 500u : 250u);
        CHECK_EQ(p.motionLatencyMs(false, false), 250u);
        CHECK_EQ(p.motionLatencyMs(false, true), 200u);
        CHECK_EQ(p.motionLatencyMs(true, true), 200u);
        CHECK(p.batch());
        CHECK_EQ(p.lteCheckMs(0), 3000u);
        CHECK_EQ(p.lteCheckMs(1), i==2 ? 90000u : i==1 ? 60000u : 30000u);
        CHECK_EQ(p.lteCheckMs(2), i==2 ? 300000u : i==1 ? 60000u : 30000u);
        for(unsigned j=3;j<=255;++j) CHECK_EQ(p.lteCheckMs(j), 3000u);
        CHECK_EQ(p.serviceWaitMs(0), i == 2 ? 1000u : 500u);
        CHECK_EQ(p.serviceWaitMs(0,true),1000u);
        for (unsigned mask=1;mask<1024;++mask)
            CHECK_EQ(p.serviceWaitMs(mask,true),p.serviceWaitMs(mask));
        CHECK_EQ(p.rrcRetryFloorMs(), i == 2 ? 30000u : i ? 15000u : 7500u);
        CHECK_EQ(p.serviceWaitMs(4), i == 2 ? 80u : i ? 40u : 20u);
        for (unsigned mask = 1; mask < 1024; ++mask)
            if (mask != 4) CHECK_EQ(p.serviceWaitMs(mask), 10u);
        CHECK_EQ(p.wifiRetryMs(0), 30000u);
        CHECK_EQ(p.wifiRetryMs(255), i == 2 ? 480000u : i ? 120000u : 60000u);
    }
}

TEST(idle_page_timeout_follows_profile) {
    CHECK(!idlePage(Profile::Performance, 44999, true));
    CHECK(idlePage(Profile::Performance, 45000, true));
    CHECK(!idlePage(Profile::Balanced, 29999, true));
    CHECK(idlePage(Profile::Balanced, 30000, true));
    CHECK(!idlePage(Profile::Maximum, 14999, true));
    CHECK(idlePage(Profile::Maximum, 15000, true));
    CHECK(!idlePage(Profile::Maximum, 60000, false));
    CHECK(!idlePage(Profile::Maximum, 0, true));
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



#include "power/StandbyMeter.h"

TEST(locked_interval_excludes_usb_unlock_and_modem_changes) {
    StandbyMeter meter;
    meter.sample(0, 0, 4100, 700);
    CHECK(!meter.active);
    meter.observe(true, false);
    meter.sample(10000, 300, 4000, -200);
    meter.sample(40000, 15300, 3999, -80);
    CHECK_EQ(meter.last.seconds, 0u);
    meter.sample(70000, 45300, 3998, -160);
    CHECK_EQ(meter.last.seconds, 60u);
    CHECK_EQ(meter.last.meanTenthsMa, -1200);
    CHECK_EQ(meter.last.usedMah, 2);
    CHECK_EQ(meter.last.sleepPermille, 750u);
    meter.observe(false, false);
    meter.sample(80000, 45300, 4000, 700);
    CHECK_EQ(meter.last.usedMah, 2);
    meter.observe(true, false);
    meter.sample(90000, 45300, 4100, -10);
    meter.observe(true, true);
    meter.sample(160000, 45300, 3990, -100);
    CHECK(!meter.last.modemOn);
    meter.sample(220000, 45300, 3986, -240);
    CHECK(meter.last.modemOn);
    CHECK_EQ(meter.last.usedMah, 4);
    CHECK_EQ(meter.last.sleepPermille, 0u);
}

TEST(locked_interval_handles_clock_wrap) {
    StandbyMeter meter;
    meter.observe(true, false);
    meter.sample(UINT32_MAX-9999, UINT32_MAX-9999, 3000, -10);
    meter.sample(50000, 20000, 2999, -60);
    CHECK_EQ(meter.last.seconds, 60u);
    CHECK_EQ(meter.last.sleepPermille, 500u);
}

TEST(locked_projection_tracks_capacity_and_expires) {
    StandbyMeter m;
    const uint32_t t = UINT32_MAX-123000u;
    m.observe(true, true, 7);
    for (unsigned i=0; i<=60; ++i) {
        m.sample(t+10000*i, 9000*i, 3000, i%2 ? -20 : -40);
        if (i<60) CHECK_EQ(m.minutes(t+10000*i, 3000), 0u);
    }
    CHECK_EQ(m.rateUa, 30000u);
    m.observe(false, true, 7);
    CHECK_EQ(m.minutes(t+610000, 3000), 6000u);
    CHECK_EQ(m.minutes(t+620000, 1500), 3000u);
    CHECK_EQ(m.minutes(t+620000, UINT16_MAX), 0u);

    for (int reason=0; reason<5; ++reason) {
        auto z=m;
        z.observe(true, reason!=0, reason==1 ? 8 : 7, reason==2);
        if (reason==3) z.sample(t+610000, 0, 3000, 25);
        if (reason==4) z.sample(t+610000, 0, 0, -25);
        CHECK_EQ(z.minutes(t+610000, 3000), 0u);
    }
    CHECK_EQ(m.minutes(t+4200001, 1500), 0u);
    CHECK_EQ(m.rateUa, 0u);
}

TEST(locked_projection_rejects_sparse_or_invalid_samples) {
    for (int error=0; error<4; ++error) {
        StandbyMeter m;
        m.observe(true, false);
        for (unsigned i=0; i<=60; ++i) {
            if (error==0 && (i==32 || i==33)) continue;
            if (error==1 && i%2) continue;
            if (error==2 && i==31) m.invalidate();
            m.sample(i*10000, 0, 3000, error==3 ? 0 : -20);
        }
        CHECK_EQ(m.minutes(600000, 3000), 0u);
    }
}

TEST(locked_projection_weights_intervals) {
    StandbyMeter m;
    m.observe(true, false);
    for (unsigned i=0; i<=30; ++i) {
        m.sample(i*20000, 0, 1000, -30);
        if (i!=30) m.sample(i*20000+5000, 0, 1000, -10);
    }
    CHECK_EQ(m.minutes(600000, 1000), 2400u);
}

TEST(locked_projection_recovers_after_gap_and_filter_startup) {
    StandbyMeter m;
    m.observe(true, true);
    for (unsigned i=0; i<=100; ++i) {
        if(i==32 || i==33) continue;
        m.sample(i*10000, 0, 1000, i<40 ? -20 : -90, i<40 ? -100 : -20);
    }
    CHECK_EQ(m.minutes(1000000, 1000), 3000u);
}

TEST(rail_retry_survives_wrap_and_caps_failures) {
    PowerTransition rail;
    uint32_t now = UINT32_MAX - 100;
    for (unsigned delay : {1000u,2000u,4000u,8000u,16000u,30000u,30000u}) {
        CHECK(rail.due(false, now));
        rail.record(false, false, now);
        CHECK(!rail.confirmedOff());
        CHECK(!rail.due(false, now + delay - 1));
        now += delay;
    }
    CHECK(rail.due(false, now));
    rail.record(false, true, now);
    CHECK(rail.confirmedOff());
    CHECK(!rail.due(false, now + 600000));
    CHECK(rail.due(true, now));
    rail.record(true, false, now);
    CHECK(!rail.confirmedOff());
    CHECK(rail.due(false, now));
    CHECK(!rail.due(true, now + 999));
    CHECK(rail.due(true, now + 1000));
    rail.record(true, true, now + 1000);
    CHECK(!rail.due(true, now + 2000));
    CHECK(!rail.confirmedOff());
}

TEST(runtime_state_never_batches_voice_or_alerts) {
    for (unsigned bits = 0; bits < 64; ++bits) {
        RuntimeState s{bool(bits & 1), bool(bits & 2), bool(bits & 4), bool(bits & 8),
                       bool(bits & 16), bool(bits & 32)};
        CHECK(s.policy(Profile::Maximum).maximum() == (bits == 2));
        CHECK(s.conserve(false) == (bits == 2));
        CHECK(s.conserve(true) == (bits == 2 || !bits));
    }
}

TEST(ui_event_priority_and_fallback) {
    for (unsigned i = 0; i < 3; ++i) {
        EnergyPolicy p{Profile(i), true};
        CHECK_EQ(uiWaitMs(p, true, true, false), 5u);
        CHECK_EQ(uiWaitMs(p, false, false, false), 250u);
        CHECK_EQ(uiWaitMs(p, false, true, true), i ? 500u : 250u);
        CHECK_EQ(uiWaitMs(p, false, true, false), i == 2 ? 750u : i ? 500u : 250u);
        p.standby = false;
        CHECK_EQ(uiWaitMs(p, false, true, false), 250u);
    }
}

TEST(report_keeps_measured_profile_and_rounds_fractional_current) {
    for (unsigned profile=0;profile<3;++profile) {
        StandbyMeter m;
        m.observe(true,false,64+profile);
        m.sample(0,0,1200,-9);
        m.sample(30000,29000,1200,-7);
        m.sample(60000,58590,1200,-6);
        m.observe(false,false,64+(profile+1)%3);
        CHECK_EQ(m.last.meanTenthsMa,-65);
        CHECK_EQ(m.last.sleepPermille,977u);
        CHECK_EQ(m.last.profile,profile);
        CHECK(!m.hasRates());
        m.observe(true,false,64+profile);
        m.sample(70000,0,1200,0);
        m.sample(73000,3000,1200,-1);
        m.sample(130000,60100,1200,0);
        CHECK_EQ(m.last.meanTenthsMa,-1);
        CHECK_EQ(m.last.sleepPermille,1000u);
    }
}

TEST(report_weights_uneven_gauge_samples) {
    StandbyMeter m;
    m.observe(true, false);
    m.sample(1, 0, 1300, -5);
    m.sample(10001, 1000, 1300, -70);
    m.sample(60001, 49000, 1299, -10);
    CHECK_EQ(m.last.meanTenthsMa, -200);
}

#include "boards/tdeckmax/app/StandbyContext.h"
TEST(standby_projection_drops_stale_data_after_sampling_gaps) {
    for (unsigned profile=0; profile<3; ++profile) {
        jacce::model::Model model;
        model.settings.energy_profile = Profile(profile);
        auto key = [&] { return jacce::fw::standbySignature(model, false, false, true, false); };
        const uint32_t t = UINT32_MAX-609999u;
        StandbyMeter base;
        base.observe(true, false, key());
        for (unsigned i=0; i<=60; ++i) base.sample(t+i*10000, 0, 2000, -8);
        CHECK_EQ(base.minutes(t+600000, 2000), 15000u);
        for (uint32_t gap : {20000u,20001u,60000u,60001u}) {
            auto m=base;
            const uint32_t after=t+600000+gap;
            m.sample(after, 0, 2000, -8);
            CHECK_EQ(m.minutes(after, 2000), gap==20000 ? 15000u : 0u);
            if (gap==20000) continue;
            for (unsigned i=1; i<=60; ++i) {
                m.sample(after+i*10000, 0, 2000, -10);
                CHECK_EQ(m.minutes(after+i*10000, 2000), i<60 ? 0u : 12000u);
            }
        }
        base.observe(false, false, key());
        CHECK_EQ(base.minutes(t+630000, 2000), 15000u);
        model.settings.energy_profile = Profile((profile+1)%3);
        base.observe(false, false, key());
        CHECK_EQ(base.minutes(t+630000, 2000), 0u);
    }
}

TEST(standby_projection_rejects_below_resolution_rate) {
    StandbyMeter m;
    m.observe(true,false);
    for(unsigned i=0;i<=60;++i) m.sample(i*10000,0,1000,-1);
    CHECK_EQ(m.minutes(600000,1000),60000u);
    m.sample(610000,0,1000,0);
    CHECK_EQ(m.minutes(610000,1000),0u);
}

TEST(standby_signature_separates_hardware_and_settings) {
    jacce::model::Model m;
    auto key = [&] { return jacce::fw::standbySignature(m, false, false, true, false); };
    const uint32_t initial = key();
    CHECK(initial != jacce::fw::standbySignature(m, true, false, true, false));
    CHECK(initial != jacce::fw::standbySignature(m, false, true, true, false));
    CHECK(initial != jacce::fw::standbySignature(m, false, false, false, false));
    CHECK(initial != jacce::fw::standbySignature(m, false, false, true, true));
    m.settings.lora_tx = !m.settings.lora_tx;
    CHECK_EQ(initial ^ key(), 1u << 31);
    m.settings.lora_tx = !m.settings.lora_tx;
    m.settings.lte_watchdog = 2;
    CHECK(key() != initial);
    m.settings.lte_watchdog = 1;
    CHECK_EQ(initial, key());
    m.status.data = jacce::model::DataLink::Up;
    CHECK(key() != initial);
}

#include "power/WakeStats.h"

TEST(only_confirmed_park_can_batch_locked_ui_during_modem_hold) {
    constexpr unsigned modem = 1u << unsigned(SleepHold::Modem);
    for (unsigned mask=0; mask<=65535; ++mask) {
        CHECK_EQ(uiCanBatch(mask,true,true),!mask || mask==modem);
        CHECK_EQ(uiCanBatch(mask,false,true),!mask);
        CHECK_EQ(uiCanBatch(mask,true,false),!mask);
    }
    for (const auto p : {Profile::Maximum,Profile::Balanced,Profile::Performance}) {
        const auto period = uiWaitMs({p,true},false,uiCanBatch(modem,true,true),false,true);
        CHECK_EQ(period,p==Profile::Maximum?1000u:p==Profile::Balanced?500u:250u);
        CHECK_EQ(uiWaitMs({p,true},true,true,false,true),5u);
    }
}

TEST(wake_context_follows_completed_window_not_new_settings) {
    WakeWindow w;
    WakeCounters c;
    for (unsigned p=0; p<3; ++p) {
        const auto start=100000*p;
        const WakeWindow::Context online{uint8_t(p),true,ModemPath::Mux};
        w.sample(true,start,0,-12,c,{}, {},online);
        CHECK(!w.context.modem);
        w.sample(false,start+10000,0,-12,c,{}, {},online);
        CHECK(w.context.modem && w.context.profile==p && w.context.path==ModemPath::Mux);
        CHECK(!w.last.dtr.high);
        const WakeWindow::Context offline{uint8_t((p+1)%3),false,ModemPath::Unknown};
        w.sample(true,start+20000,0,-6,c,{}, {},offline);
        CHECK(w.context.modem && w.context.profile==p);
        w.sample(false,start+30000,9800,-6,c,{}, {},offline);
        CHECK(!w.context.modem && w.context.profile==(p+1)%3);
        CHECK(w.context.path==ModemPath::Unknown);
    }
}

TEST(dtr_guard_counts_contiguous_requests_only) {
    DtrClock clock;
    WakeWindow w;
    WakeCounters counters;
    const uint32_t t = UINT32_MAX-9000;
    clock.change(true,t);
    clock.change(true,t+500);
    w.sample(true,t+1000,0,-8,counters,{},clock.snapshot(t+1000));
    CHECK_EQ(clock.snapshot(t+20000).after20,0u);
    clock.change(false,t+20500);
    clock.change(false,t+22500);
    w.sample(false,t+23000,20000,-8,counters,{},clock.snapshot(t+23000));
    CHECK_EQ(w.last.dtr.high,19500u);
    CHECK_EQ(w.last.dtr.after20,500u);
    for (unsigned j=0;j<10;++j) {
        clock.change(true,t+24000+3000*j);
        clock.change(false,t+26500+3000*j);
    }
    w.sample(false,t+54000,30000,-8,counters,{},clock.snapshot(t+54000));
    CHECK_EQ(w.last.dtr.high,44500u);
    CHECK_EQ(w.last.dtr.after20,500u);
    CHECK_EQ(w.worst.dtr.high,25000u);
    CHECK_EQ(w.worst.dtr.after20,0u);
    clock.change(true,t+55000);
    w.sample(true,t+90000,50000,-8,counters,{},clock.snapshot(t+90000));
    w.sample(false,t+100000,59000,-8,counters,{},clock.snapshot(t+100000));
    CHECK_EQ(w.last.dtr.high,10000u);
    CHECK_EQ(w.last.dtr.after20,10000u);
    DtrTimes diff;
    diff.difference({120,70},{UINT32_MAX-79,UINT32_MAX-29});
    CHECK_EQ(diff.high,200u);
    CHECK_EQ(diff.after20,100u);
}

TEST(holds_clip_to_standby_and_count_overlap_once) {
    HoldClock h;
    WakeWindow w;
    WakeCounters counters;
    constexpr unsigned modem = unsigned(SleepHold::Modem);
    constexpr unsigned panel = unsigned(SleepHold::Panel);
    uint32_t t = UINT32_MAX-4999;
    h.change(modem,true,t-2000);
    w.sample(true,t,100,-6,counters,h.snapshot(t));
    h.change(modem,true,t+2000);
    h.change(panel,true,t+3000);
    h.change(modem,false,t+6000);
    h.change(modem,false,t+7000);
    w.sample(false,t+10000,100,-12,counters,h.snapshot(t+10000));
    CHECK_EQ(w.last.holds.ms[modem],6000u);
    CHECK_EQ(w.last.holds.ms[panel],7000u);
    CHECK_EQ(w.last.holds.ms[holdCount],10000u);
    h.change(panel,false,t+11000);
    w.sample(false,t+20000,8600,-7,counters,h.snapshot(t+20000));
    CHECK_EQ(w.awakeMs,11500u);
    CHECK_EQ(w.peakAwake,10000u);
    CHECK_EQ(w.last.holds.ms[holdCount],11000u);
    CHECK_EQ(w.last.holds.ms[panel],8000u);
    CHECK_EQ(w.worst.holds.ms[holdCount],10000u);
    CHECK_EQ(w.worst.holds.ms[panel],7000u);
    w.sample(true,t+31000,19000,-6,counters,h.snapshot(t+31000));
    CHECK_EQ(w.last.holds.ms[holdCount],11000u);
    w.sample(false,t+41000,29001,-5,counters,h.snapshot(t+41000));
    CHECK_EQ(w.last.holds.ms[holdCount],0u);
    CHECK_EQ(w.worst.holds.ms[modem],0u);
    CHECK_EQ(w.awakeMs,0u);
}

TEST(hold_clock_matches_per_millisecond_reference) {
    HoldClock h;
    uint32_t seed=77, now=UINT32_MAX-30000;
    uint32_t reference[holdCount+1]{};
    bool active[holdCount]{};
    for (unsigned step=0;step<60000;++step,++now) {
        seed=1664525u*seed+1013904223u;
        const unsigned i=(seed>>16)%holdCount;
        const bool on=(seed&0x100)!=0;
        active[i]=on;
        h.change(i,on,now);
        h.change(holdCount,true,now);
        if (step%73==0) {
            const auto snap=h.snapshot(now);
            for (unsigned k=0;k<=holdCount;++k) CHECK_EQ(snap.ms[k],reference[k]);
        }
        bool any=false;
        for (unsigned k=0;k<holdCount;++k) {
            reference[k]+=active[k];
            any |= active[k];
        }
        reference[holdCount]+=any;
    }
}


#include "boards/tdeckmax/hal/Charger.h"

namespace {
using TestCharger = jacce::hal::Charger<0x6A,0x6B>;
struct ChargerBus {
    int active=0x6B, addr=0, reg=0, value=0, transfers=0, writes=0, byte=0, next=0;
    bool shortRead=false, badWrite=false;
    void beginTransmission(uint8_t a) { addr=a; byte=0; }
    void write(uint8_t v) { if (!byte++) reg=v; else next=v; }
    int endTransmission(bool stop=true) {
        ++transfers;
        if (addr!=active) return 2;
        if (stop) {
            CHECK_EQ(byte,2);
            ++writes;
            if (badWrite) return 3;
            value=next;
        } else CHECK_EQ(byte,1);
        return 0;
    }
    int requestFrom(uint8_t a,uint8_t count) {
        CHECK_EQ(int(a),active);
        CHECK_EQ(int(count),1);
        return shortRead ? 0 : 1;
    }
    int read() const { return value; }
};
}

TEST(charger_reuses_only_address_and_recovers_after_disconnect) {
    TestCharger ch;
    ChargerBus bus;
    for (int i=0;i<100;++i) {
        bus.value=i%2 ? 0x24 : 0;
        CHECK_EQ(ch.usb(ch.status(bus)),i%2);
        CHECK_EQ(bus.reg,11);
    }
    CHECK_EQ(bus.transfers,101);
    CHECK_EQ(bus.writes,0);
    bus.active=-1;
    CHECK_EQ(ch.usb(ch.status(bus)),-1);
    CHECK_EQ(ch.hiz(bus),-1);
    CHECK(!ch.setHiz(bus,true));
    CHECK(!ch.setBatfetOff(bus,true));
    bus.active=0x6a;
    bus.shortRead=true;
    CHECK_EQ(ch.status(bus),-1);
    CHECK(!ch.setHiz(bus,false));
    CHECK(!ch.setBatfetOff(bus,false));
    CHECK_EQ(bus.writes,0);
    bus.shortRead=false;
    bus.value=-1;
    CHECK_EQ(ch.status(bus),-1);
    CHECK(!ch.setHiz(bus,true));
    CHECK_EQ(bus.writes,0);
    bus.value=0x24;
    CHECK_EQ(ch.usb(ch.status(bus)),1);
    CHECK_EQ(int(ch.address()),0x6a);
    const int count=bus.transfers;
    CHECK_EQ(ch.status(bus),0x24);
    CHECK_EQ(bus.transfers,count+1);
    bus.value=0;
    bus.badWrite=true;
    CHECK(!ch.setHiz(bus,true));
    CHECK(!ch.setBatfetOff(bus,true));
    CHECK_EQ(bus.value,0);
}

TEST(charger_matches_original_masks_for_both_variants) {
    for (int addr : {0x6a,0x6b}) {
        TestCharger ch;
        ChargerBus bus;
        bus.active=addr;
        for (int raw=0;raw<256;++raw) {
            bus.value=raw;
            const int vbus=raw>>5;
            CHECK_EQ(ch.usb(ch.status(bus)),int((raw&4) && vbus && vbus!=7));
            CHECK_EQ(ch.hiz(bus),raw>>7);
            CHECK_EQ(bus.reg,0);
            for (bool on : {false,true}) {
                bus.value=raw;
                int writes=bus.writes;
                CHECK(ch.setHiz(bus,on));
                CHECK_EQ(bus.reg,0);
                CHECK_EQ(bus.value,on ? raw|0x80 : raw&~0x80);
                CHECK_EQ(bus.writes-writes,int(bool(raw&0x80)!=on));
                bus.value=raw;
                CHECK(ch.setBatfetOff(bus,on));
                CHECK_EQ(bus.reg,9);
                CHECK_EQ(bus.value,on ? (raw|0x20)&~0x08 : raw&~0x20);
            }
        }
    }
}

TEST(idle_wait_bounds_convergence_and_rollover) {
    CHECK_EQ(idleTicks(7, 0), 0u);
    for (uint32_t period : {250u, 500u, 750u, 1000u, 2000u}) {
        for (uint32_t phase = 0; phase < period; ++phase) {
            uint32_t tick = phase;
            for (unsigned i = 0; i < 6; ++i) {
                const auto wait = idleTicks(tick, period);
                CHECK(wait >= period - period / 4 && wait <= period);
                tick += wait + 3; // simulated work per probe
            }
            CHECK_EQ(tick % period, 3u);
            const uint32_t start = UINT32_MAX - phase;
            const uint32_t next = start + idleTicks(start, period);
            CHECK(next - start >= period - period / 4 && next - start <= period);
        }
    }
}

TEST(quiet_profiles_share_keyboard_wakeups) {
    for (unsigned i = 0; i < 3; ++i) {
        const EnergyPolicy p{Profile(i), true};
        for (bool motion : {false, true}) {
            const uint32_t ui = uiWaitMs(p, false, true, motion);
            const uint32_t mesh = p.serviceWaitMs(0);
            for (uint32_t t = 0; t < 12000; t += 250) {
                CHECK_EQ(t + 2 + idleTicks(t + 2, 250), t + 250);
                if (t % ui == 0) CHECK_EQ(t + 5 + idleTicks(t + 5, ui), t + ui);
                if (t % mesh == 0) CHECK_EQ(t + 7 + idleTicks(t + 7, mesh), t + mesh);
            }
        }
    }
}
TEST(wake_totals_wrap_and_compare_fraction_not_absolute_time) {
    WakeWindow w;
    WakeCounters c;
    c.add(Timer, UINT32_MAX);
    w.sample(true, UINT32_MAX - 9999, UINT32_MAX - 4999, -5, c);
    c.add(Timer, 2);
    c.add(Imu);
    w.sample(false, 0, 3000, -18, c, {}, {}, {}, true);
    w.sample(false, 0, 3000, -18, c, {}, {}, {}, true);
    CHECK_EQ(w.bqSleep,1u);
    CHECK_EQ(w.bqSamples,1u);
    CHECK_EQ(w.seconds, 10u);
    CHECK_EQ(w.peakAwake, 2000u);
    CHECK_EQ(w.last.v[Timer], 2u);
    c.add(Timer, 4);
    w.sample(false, 20000, 20000, -13, c);
    CHECK_EQ(w.peakMs, 10000u);
    CHECK_EQ(w.last.v[Timer], 6u);
    CHECK_EQ(w.worst.v[Timer], 2u);
    c.add(Gpio);
    c.add(PanelMs, 500);
    w.sample(false, 30000, 24000, -42, c);
    CHECK_EQ(w.peakAwake, 6000u);
    CHECK_EQ(w.peakMa, -42);
    CHECK_EQ(w.worst.v[PanelMs], 500u);
    CHECK_EQ(w.worst.v[Timer], 0u);
    CHECK_EQ(w.last.v[Imu], 1u);
    w.sample(true, 45000, 30000, -20, c);
    CHECK_EQ(w.bqSleep,1u);
    CHECK_EQ(w.bqSamples,3u);
    CHECK_EQ(w.seconds, 40u);
    c.add(PhoneTimeout);
    w.sample(false, 55000, 40001, -8, c);
    CHECK_EQ(w.bqSleep,0u);
    CHECK_EQ(w.bqSamples,1u);
    CHECK_EQ(w.seconds, 10u);
    CHECK_EQ(w.peakAwake, 0u);
    CHECK_EQ(w.last.v[Timer], 0u);
    CHECK_EQ(w.worst.v[PhoneTimeout], 1u);
}

TEST(timer_single_candidates_exclude_mixed_gpio_and_ties) {
    for (unsigned mask=0;mask<16;++mask) for (bool timerOnly : {true,false}) {
        Deadlines d;
        WakeCounters c;
        unsigned n=0;
        for (unsigned i=0;i<4;++i) {
            const bool hit=mask & (1u<<i);
            n+=hit;
            d.arm(Wake(DueUi+i),UINT32_MAX-10,hit?31:32);
        }
        d.enter(10,10000);
        d.timer(c,timerOnly);
        CHECK_EQ(c.v[DueMultiple].load(),unsigned(n>1));
        CHECK_EQ(c.v[DueOther].load(),unsigned(!n));
        for (unsigned i=0;i<4;++i) {
            CHECK_EQ(c.v[DueUi+i].load(),(mask>>i)&1u);
            CHECK_EQ(c.v[SoloUi+i].load(),unsigned(timerOnly && mask==(1u<<i)));
            d.clear(Wake(DueUi+i));
        }
        d.timer(c);
        CHECK_EQ(c.v[DueOther].load(),unsigned(!n)+1);
    }
    Deadlines d;
    WakeCounters c;
    d.arm(DueKey,0,10);
    d.enter(0,10001);
    d.timer(c);
    CHECK_EQ(c.v[SubTick].load(),1u);
    CHECK_EQ(c.v[SoloKey].load(),0u);
}

TEST(timer_deadlines_count_ties_unknown_and_wrap) {
    Deadlines d;
    WakeCounters c;
    d.arm(DueUi, UINT32_MAX - 100, 500);
    d.arm(DueMesh, UINT32_MAX - 200, 600);
    d.arm(DueKey, 100, 300);
    d.arm(DuePhone, 100, 1000);
    d.enter(100, 299000);
    d.timer(c);
    CHECK_EQ(c.v[DueUi].load(), 1u);
    CHECK_EQ(c.v[DueMesh].load(), 1u);
    CHECK_EQ(c.v[DueMultiple].load(), 1u);
    CHECK_EQ(c.v[DueKey].load(), 0u);
    d.enter(100, 299500);
    d.timer(c);
    CHECK_EQ(c.v[SubTick].load(), 1u);
    d.enter(100, 500000);
    d.timer(c);
    CHECK_EQ(c.v[DueOther].load(), 1u);
}

int main() { return jacce_test::runAll(); }

TEST(profile_history_compares_matching_sessions_and_expires_independently) {
    StandbyMeter m;
    const uint32_t base=UINT32_MAX-900000;
    for (unsigned p=0; p<3; ++p) {
        m.observe(true,true,64+p);
        CHECK(!m.active);
        for(unsigned i=0;i<=60;++i)
            m.sample(base+p*610000+i*10000,i*9000,2000,-10*int(p+1));
    }
    const auto now=base+1830000;
    m.observe(false,true,64);
    for (unsigned p=0;p<3;++p) {
        CHECK_EQ(m.profileMinutes(p,now,2000),12000u/(p+1));
        CHECK_EQ(m.profileMinutes(p,now,1000),6000u/(p+1));
    }
    CHECK_EQ(m.minutes(now,1000),6000u);
    CHECK_EQ(m.profileMinutes(3,now,1000),0u);
    for (unsigned why=0;why<5;++why) {
        auto z=m;
        if(why==0) z.observe(false,false,64);
        if(why==1) z.observe(false,true,68);
        if(why==2) z.observe(false,true,64,true);
        if(why==3) z.sample(now,0,1000,1);
        if(why==4) z.invalidate();
        for(unsigned i=0;i<3;i++) CHECK_EQ(z.profileMinutes(i,now,1000),0u);
    }
    m.observe(false,true,65);
    CHECK_EQ(m.profileMinutes(0,base+4200000,1000),6000u);
    CHECK_EQ(m.profileMinutes(0,base+4200001,1000),0u);
    CHECK_EQ(m.profileMinutes(1,base+4200001,1000),3000u);
    m.observe(false,true,64);
    CHECK_EQ(m.minutes(base+4200001,1000),0u);
    CHECK_EQ(m.profileMinutes(2,base+5500000,1000),0u);
}

TEST(standby_rate_expiry_does_not_restore_shadow_or_wrap) {
    for (unsigned p=0; p<3; ++p) {
        StandbyMeter m;
        uint32_t t=UINT32_MAX-900000;
        for(unsigned j=0;j<3;++j) {
            m.observe(true,false,64+(p+j)%3);
            for(unsigned i=0;i<=60;++i,t+=10000) m.sample(t,t,2400,-10);
        }
        m.observe(true,false,64+p);
        CHECK(!m.history[p].ua);
        const uint32_t end=m.measuredAt+StandbyMeter::maxAgeMs;
        CHECK_EQ(m.freshRate(p,end),10000u);
        CHECK(!m.freshRate(p,end+1));
        CHECK(m.freshRate((p+1)%3,end+1));
        CHECK(m.freshRate((p+2)%3,end+1));
        m.expire(end+1);
        CHECK(!m.rateUa && m.hasRates());
        m.expire(end+1300000);
        CHECK(!m.hasRates());
        m.observe(false,false,64+(p+1)%3);
        CHECK(!m.minutes(1000,2400));
    }
}

TEST(standby_signature_profile_bits_are_exclusive) {
    jacce::model::Model m;
    for(unsigned w=0;w<3;++w){
        m.settings.lte_watchdog=w;
        m.settings.energy_profile=Profile::Performance;
        const auto key=jacce::fw::standbySignature(m,true,true,true,true);
        CHECK_EQ(key&3u,0u);
        for(unsigned p=1;p<3;++p){
            m.settings.energy_profile=Profile(p);
            CHECK_EQ(jacce::fw::standbySignature(m,true,true,true,true),key+p);
        }
    }
}

TEST(locked_one_second_ui_wait_requires_independent_input_and_no_motion) {
    for(unsigned i=0;i<3;++i) for(unsigned flags=0;flags<32;++flags){
        const bool standby=flags&1, fast=flags&2, quiet=flags&4, motion=flags&8, wake=flags&16;
        const EnergyPolicy policy{Profile(i),standby};
        const auto wait=uiWaitMs(policy,fast,quiet,motion,wake);
        const bool aligned=i==2 && standby && !fast && quiet && !motion && wake;
        CHECK_EQ(wait,aligned ? 1000u : fast ? 5u : (!standby || !quiet || !i) ? 250u :
                      (i==2 && !motion) ? 750u : 500u);
    }
}

TEST(maximum_input_wake_groups_ui_mesh_and_proven_keyboard) {
    const EnergyPolicy policy{Profile::Maximum,true};
    const uint32_t mesh=policy.serviceWaitMs(0);
    for(unsigned key : {250u,500u,2000u}){
        for(bool wake : {false,true}){
            const auto ui=uiWaitMs(policy,false,true,false,wake);
            uint32_t a=ui,b=mesh,c=key;
            unsigned deadlines=0,frames=0;
            while(true){
                const auto t=std::min(a,std::min(b,c));
                if(t>60000u)break;
                ++deadlines;
                if(t==a){++frames;a=t+5+idleTicks(t+5,ui);}
                if(t==b)b=t+7+idleTicks(t+7,mesh);
                if(t==c)c=t+2+idleTicks(t+2,key);
            }
            CHECK_EQ(frames,wake?60u:80u);
            CHECK_EQ(deadlines,key==250?240u:key==500?(wake?120u:160u):wake?60u:120u);
        }
    }
}

TEST(transport_invalidates_all_three_rates_but_preserves_report) {
    StandbyMeter m;
    for (unsigned p=0;p<3;++p) {
        m.observe(true,true,64+p,false,ModemPath::Direct);
        for (unsigned i=0;i<=60;++i)
            m.sample(1000+p*610000+i*10000,i*9000,2000,-10*int(p+1));
    }
    m.observe(false,true,66,false,ModemPath::Direct);
    for (unsigned p=0;p<3;++p) CHECK_EQ(m.profileMinutes(p,1831000,2000),12000u/(p+1));
    for (auto path:{ModemPath::Mux,ModemPath::NoRi,ModemPath::Unconfirmed,ModemPath::DtrFault,ModemPath::Unknown}) {
        auto copy=m;
        copy.observe(true,true,66,false,path);
        CHECK(!copy.active && copy.last.path==ModemPath::Direct);
        for (unsigned p=0;p<3;++p) CHECK(!copy.profileMinutes(p,1831000,2000));
    }
    m.observe(true,false,66,false,ModemPath::Direct);
    CHECK(m.path==ModemPath::Unknown);
}

TEST(standby_projection_detects_user_work_across_counter_wrap) {
    using namespace jacce::power;
    for(unsigned i=0;i<holdCount;++i){
        HoldTimes before,after;
        before.ms[i]=UINT32_MAX;
        auto h=SleepHold(i);
        CHECK(StandbyMeter::userWork(before,after)==
            (h==SleepHold::Audio || h==SleepHold::Game || h==SleepHold::Utility ||
             h==SleepHold::Light || h==SleepHold::Alert));
        CHECK(!StandbyMeter::userWork(before,before));
    }
}

TEST(unknown_band_does_not_merge_different_cellular_technologies) {
    using namespace jacce;
    model::Model m;
    m.status.modem=model::ModemState::Idle;
    m.status.registration=1;
    m.status.lte_band=-1;
    auto env=[&](const char* tech) {
        m.status.radio_tech=tech;
        return fw::standbyEnvironment(m,true,0,LoRaRest::High);
    };
    const char* names[] = {"","LTE","GSM","GPRS","EDGE","3G"};
    for (auto from : names) {
        StandbyMeter base;
        for (unsigned p=0;p<3;++p) {
            base.observe(true,true,64+p,false,ModemPath::Direct,env(from));
            for(unsigned i=0;i<=60;++i)
                base.sample(1000+p*610000+i*10000,i*9000,2000,-10*int(p+1));
        }
        for (auto to : names) {
            auto meter=base;
            meter.observe(false,true,64,false,ModemPath::Direct,env(to));
            for(unsigned p=0;p<3;++p)
                CHECK_EQ(meter.profileMinutes(p,1831000,2000),from==to?12000u/(p+1):0u);
        }
    }
}

TEST(standby_environment_separates_hardware_without_quiet_signal_churn) {
    using namespace jacce;
    model::Model m;
    m.status.modem=model::ModemState::Idle;
    m.status.registration=1;
    m.status.ims_registered=1;
    m.status.lte_band=3;
    auto env=[&](uint8_t phase=2,LoRaRest radio=LoRaRest::High){
        return fw::standbyEnvironment(m,true,phase,radio);
    };
    const auto normal=env();
    StandbyMeter base;
    for (unsigned p=0;p<3;++p) {
        base.observe(true,true,64+p,false,ModemPath::Direct,normal);
        for(unsigned i=0;i<=60;++i)
            base.sample(1000+p*610000+i*10000,i*9000,2000,-10*int(p+1));
    }
    auto clear=[&](StandbyEnvironment e) {
        auto z=base;
        z.observe(true,true,64,false,ModemPath::Direct,e);
        CHECK(!z.active && z.last.seconds==600);
        for(unsigned p=0;p<3;++p)CHECK(!z.profileMinutes(p,1831000,2000));
    };
    clear(fw::standbyEnvironment(m,true,2,LoRaRest::High,true));
    for(unsigned phase=0;phase<=6;++phase)if(phase!=2)clear(env(phase));
    for(auto state:{LoRaRest::Unknown,LoRaRest::Low,LoRaRest::Active})clear(env(2,state));
    for(bool* flag:{&m.status.storage_ok,&m.motion.available,&m.motion.waking,
                    &m.motion.counting,&m.motion.fall_ready}){
        *flag=!*flag;clear(env());*flag=!*flag;
    }
    const auto offline=fw::standbyEnvironment(m,false,2,LoRaRest::High);
    for (const char* tech : {"LTE","GSM","GPRS","EDGE","3G"}) {
        m.status.radio_tech=tech;
        clear(env());
        CHECK(!(offline!=fw::standbyEnvironment(m,false,2,LoRaRest::High)));
    }
    m.status.radio_tech.clear();
    m.status.lte_band=256;clear(env());m.status.lte_band=3;
    m.status.registration=-1;clear(env());m.status.registration=1;
    m.status.ims_registered=0;clear(env());m.status.ims_registered=1;
    m.status.lte_band=-1;m.status.registration=0;m.status.ims_registered=-1;
    CHECK(!(offline!=fw::standbyEnvironment(m,false,2,LoRaRest::High)));
    m.status.lte_band=3;m.status.registration=m.status.ims_registered=1;
    m.status.csq=6;m.status.rsrp=-120;m.motion.steps=500;
    base.observe(false,true,64,false,ModemPath::Direct,env());
    for(unsigned p=0;p<3;++p)CHECK_EQ(base.profileMinutes(p,1831000,2000),12000u/(p+1));
}
