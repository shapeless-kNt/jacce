#include <cstring>
#include <algorithm>
#include <string>
#include <vector>

#include "check.h"
#include "protocol/RrcHubStore.h"
#include "protocol/RrcLinkWatchdog.h"
#include "protocol/RrcResume.h"
#include "protocol/RustRrcEngineRoutes.h"

using handheld::rrc::HubStore;
using handheld::rrc::StoredHub;

namespace {
StoredHub hub(uint8_t tag, const char* name) {
    StoredHub h;
    h.address[0] = tag; h.address[15] = uint8_t(tag + 1);
    h.publicKey[0] = uint8_t(tag ^ 0x5a); h.publicKey[63] = tag;
    std::memcpy(h.name, name, std::min(std::strlen(name), sizeof h.name - 1));
    return h;
}
}

TEST(hubs_come_back_with_address_key_and_name) {
    const StoredHub before[2] = {hub(7, "Base camp"), hub(9, "A name that fills the thirty-two!")};
    std::vector<uint8_t> blob(HubStore::blobLimit(16));
    const size_t n = HubStore::encode(before, 2, blob.data(), blob.size());
    CHECK_EQ(n, HubStore::blobLimit(2));

    StoredHub after[16];
    CHECK_EQ(HubStore::decode(blob.data(), n, after, 16), 2);
    for (int i = 0; i < 2; ++i) {
        CHECK(!std::memcmp(after[i].address, before[i].address, 16));
        CHECK(!std::memcmp(after[i].publicKey, before[i].publicKey, 64));
        CHECK(!std::strncmp(after[i].name, before[i].name, 32));
        CHECK_EQ(after[i].name[32], 0);
    }
}

TEST(an_empty_list_is_a_valid_blob) {
    uint8_t blob[16];
    const size_t n = HubStore::encode(nullptr, 0, blob, sizeof blob);
    CHECK_EQ(n, size_t(9));
    StoredHub after[1];
    CHECK_EQ(HubStore::decode(blob, n, after, 1), 0);
}

TEST(a_damaged_or_foreign_blob_is_refused) {
    const StoredHub before[1] = {hub(3, "hub")};
    std::vector<uint8_t> blob(HubStore::blobLimit(1));
    const size_t n = HubStore::encode(before, 1, blob.data(), blob.size());
    StoredHub after[4];
    auto bad = blob;
    bad[20] ^= 1;
    CHECK_EQ(HubStore::decode(bad.data(), n, after, 4), -1);
    CHECK_EQ(HubStore::decode(blob.data(), n - 1, after, 4), -1);
    bad = blob;
    bad[0] = 'X';
    CHECK_EQ(HubStore::decode(bad.data(), n, after, 4), -1);
    CHECK_EQ(HubStore::decode(blob.data(), n, after, 0), -1);
    CHECK_EQ(HubStore::encode(before, 1, blob.data(), 8), size_t(0));
}

namespace {
struct LocalFlash {
    std::vector<uint8_t> bytes;
    bool writable=true;
    unsigned writes=0;
    bool exists(const char*) const {return !bytes.empty();}
    bool readFileFully(const char*,uint8_t* p,size_t cap,size_t& n) const {
        if(bytes.size()>cap)return false;
        n=bytes.size();memcpy(p,bytes.data(),n);return true;
    }
    bool writeAtomic(const char*,const uint8_t* p,size_t n) {
        ++writes;
        if(!writable)return false;
        bytes.assign(p,p+n);return true;
    }
};
}
TEST(resume_only_confirmed_session) {
    using handheld::rrc::Resume;
    LocalFlash flash;
    uint8_t me[16]={1},other[16]={2},hubA[16]={3},hubB[16]={4};
    Resume r;
    r.load(&flash,me);CHECK(!r.pending());
    r.select(hubA);r.membership("ignored",true);
    CHECK(r.flush(&flash,0,false)&&flash.writes==0);
    r.welcomed(hubA);r.membership("one",true);r.membership("two",true);
    flash.writable=false;CHECK(!r.flush(&flash,1,false));
    flash.writable=true;CHECK(!r.flush(&flash,2,false));CHECK(r.flush(&flash,3001,false));
    for(unsigned n=0;n<100;n++){
        r.load(&flash,me);
        CHECK(r.pending()&&!memcmp(r.pending(),hubA,16));
        r.select(hubA);CHECK(!r.pending());r.welcomed(hubA);
        CHECK(!strcmp(r.room(0),"one")&&!strcmp(r.room(1),"two"));
        r.membership("one",true);CHECK(r.flush(&flash,3002+n,false));
    }
    CHECK(flash.writes==2);CHECK(r.contains("one")&&r.contains("two")&&!r.contains("ignored"));
    r.membership("one",false);CHECK(r.flush(&flash,4000,true));r.load(&flash,me);
    CHECK(!r.room(0)[0]&&!strcmp(r.room(1),"two"));
    r.load(&flash,other);CHECK(!r.pending());
    flash.bytes[35]^=1;r.load(&flash,me);CHECK(!r.pending());flash.bytes[35]^=1;
    r.load(&flash,me);r.select(hubB);r.welcomed(hubB);CHECK(!r.room(1)[0]);
    CHECK(r.flush(&flash,5000,false));r.load(&flash,me);CHECK(r.pending()&&!memcmp(r.pending(),hubB,16));
    r.clear();CHECK(r.flush(&flash,5001,false));r.load(&flash,me);CHECK(!r.pending());
}
TEST(resume_unreachable_destination_without_unconfirmed_memberships) {
    using handheld::rrc::Resume;
    LocalFlash flash;
    uint8_t me[16]={11}, hub[16]={22};
    Resume r;
    r.load(&flash,me);
    r.request(hub);
    r.membership("unconfirmed",true);
    CHECK(r.flush(&flash,0,false));
    r.load(&flash,me);
    CHECK(r.pending() && !memcmp(r.pending(),hub,16));
    CHECK(!r.contains("unconfirmed"));
    r.request(hub);
    CHECK(r.flush(&flash,1,false) && flash.writes==1);
    r.clear();
    CHECK(r.flush(&flash,2,false));
    r.load(&flash,me);
    CHECK(!r.pending());
}
TEST(repeated_tcp_replacements) {
    using handheld::rrc::TcpRoute;
    using Event=TcpRoute::Event;
    TcpRoute link;
    for(uint32_t generation=1;generation<=1000;++generation){
        CHECK(link.observe(generation)==Event::Ready);
        CHECK(link.observe(generation)==Event::None);
        if(generation%2==0){
            CHECK(link.observe(0)==Event::Lost);
            CHECK(link.observe(0)==Event::None);
        }
    }
}

TEST(rrc_prefers_the_tcp_socket_and_tracks_wifi_lte_replacements) {
    using handheld::rrc::SessionRoutes;
    SessionRoutes paths;
    constexpr uint8_t tcp = 1, radio = 0;
    CHECK(!paths.any() && !paths.ip());
    CHECK_EQ(paths.next(0, false), SessionRoutes::None);
    CHECK(paths.observe(radio, 7));
    CHECK(paths.observe(tcp, 10)); // Wireless LAN
    CHECK(!paths.observe(tcp, 10));
    CHECK(paths.waitForIp(0));
    CHECK_EQ(paths.next(0, false), tcp);
    paths.attempted(tcp, 0, true);
    CHECK_EQ(paths.next(1999, false), SessionRoutes::None);
    CHECK(paths.waitForIp(1999) && !paths.waitForIp(2000));
    CHECK_EQ(paths.next(2000, false), radio);
    CHECK(paths.observe(tcp, 11)); // LTE, same socket slot without a down tick
    CHECK_EQ(paths.next(2000, false), tcp);
    paths.attempted(tcp, 2000, true);
    CHECK(paths.observe(tcp, 0));
    CHECK(!paths.ip() && !paths.waitForIp(2001));
    CHECK(paths.usable(radio) && !paths.usable(tcp));
    paths.resetSearch();
    CHECK_EQ(paths.next(2001, false), radio);
    paths.attempted(radio, 2001, true);
    CHECK_EQ(paths.next(5000, true), SessionRoutes::None);
    CHECK(paths.observe(tcp, 12)); // Wireless LAN restored while the radio path remains live
    CHECK_EQ(paths.next(5000, true), tcp);
    CHECK(paths.usable(radio));
    paths.attempted(tcp, 5000, true);
    CHECK_EQ(paths.next(8000, true), SessionRoutes::None);
}

TEST(rrc_discovery_avoids_disabled_radios_and_repeat_broadcasts) {
    using handheld::rrc::SessionRoutes;
    SessionRoutes paths;
    const uint64_t start = UINT32_MAX - 1000;
    CHECK(!paths.observe(0, 0)); // off or receive only
    CHECK(!paths.observe(SessionRoutes::None, 42));
    CHECK(!paths.usable(SessionRoutes::Count));
    CHECK_EQ(paths.next(start, false), SessionRoutes::None);
    CHECK(paths.observe(1, 5) && paths.observe(2, 9));
    paths.attempted(1, start, true);
    CHECK_EQ(paths.next(start + 1999, false), SessionRoutes::None);
    CHECK_EQ(paths.next(start + 2000, false), 2);
    paths.attempted(2, start + 2000, true);
    CHECK_EQ(paths.next(start + 600000, false), SessionRoutes::None);
    CHECK(paths.observe(0, 3));
    CHECK_EQ(paths.next(start + 600000, true), SessionRoutes::None);
    CHECK_EQ(paths.next(start + 600000, false), 0);
    CHECK(paths.observe(0, 0) && paths.observe(1, 0) && paths.observe(2, 0));
    paths.resetSearch();
    CHECK(!paths.any());
    CHECK_EQ(paths.next(start + 900000, false), SessionRoutes::None);
}

TEST(rrc_full_queue_allows_one_retry_without_starving_lora) {
    using handheld::rrc::SessionRoutes;
    SessionRoutes paths;
    CHECK(paths.observe(1, 23) && paths.observe(0, 7));
    paths.attempted(1, 0, false);
    CHECK_EQ(paths.next(1999, false), SessionRoutes::None);
    CHECK_EQ(paths.next(2000, false), 0);
    paths.attempted(0, 2000, true);
    CHECK(!paths.waitForIp(2001));
    CHECK_EQ(paths.next(4000, false), 1);
    paths.attempted(1, 4000, false);
    CHECK_EQ(paths.next(6000, false), SessionRoutes::None);
    paths.resetSearch();
    CHECK_EQ(paths.next(6001, false), 1);
}

TEST(rrc_standby_slows_retries_without_blocking_a_new_path) {
    using handheld::rrc::SessionRoutes;
    for (auto floor : {15000u, 30000u}) {
        SessionRoutes paths;
        CHECK(paths.observe(1, 21));
        paths.attempted(1, 500, false);
        CHECK_EQ(paths.next(2500, false, floor), SessionRoutes::None);
        CHECK(paths.observe(0, 7));
        CHECK_EQ(paths.next(2500, false, floor), 0);
        paths.attempted(0, 2500, true);
        CHECK_EQ(paths.next(2499 + floor, false, floor), SessionRoutes::None);
        CHECK_EQ(paths.next(2500 + floor, false, floor), 1);
        paths.attempted(1, 2500 + floor, false);
        CHECK_EQ(paths.next(2500 + 2 * floor, false, floor), SessionRoutes::None);
    }
}

TEST(rrc_authenticated_upgrade_requires_an_idle_session_and_the_same_socket) {
    using handheld::rrc::SessionRoutes;
    using Probe = SessionRoutes::Probe;
    SessionRoutes paths;
    const uint64_t start = UINT32_MAX - 1000;
    CHECK(paths.observe(0, 7) && paths.observe(1, 21));
    CHECK(paths.probeState(start, true, true) == Probe::Cancel);
    paths.startProbe(1, start);
    CHECK(paths.probeState(start, false, true) == Probe::Wait); // A path is not a proof.
    CHECK(paths.probeState(start + 3000, true, false) == Probe::Wait); // Send pending.
    CHECK(paths.probeState(start + 4000, true, true) == Probe::Promote);
    CHECK_EQ(paths.takeProbe(), 1);
    CHECK_EQ(paths.takeProbe(), SessionRoutes::None);
    paths.startProbe(1, start + 5000);
    CHECK(paths.observe(1, 22)); // Switch from wireless LAN to LTE without changing the socket index.
    CHECK(paths.probeState(start + 5100, true, true) == Probe::Cancel);
    CHECK_EQ(paths.takeProbe(), SessionRoutes::None);
    CHECK(paths.usable(0) && paths.usable(1));
    paths.startProbe(1, start + 6000);
    CHECK(paths.probeState(start + 20999, false, true) == Probe::Wait);
    CHECK(paths.probeState(start + 21000, true, true) == Probe::Cancel);
    paths.failedIp(paths.takeProbe(), start + 21000, true);
    CHECK_EQ(paths.next(start + 21001, true), SessionRoutes::None);
    CHECK_EQ(paths.next(start + 140999, true), SessionRoutes::None);
    CHECK_EQ(paths.next(start + 141000, true), 1);
    CHECK(paths.usable(0));
}

TEST(rrc_dead_tcp_gateway_does_not_hide_radio_or_another_live_uplink) {
    using handheld::rrc::SessionRoutes;
    SessionRoutes paths;
    CHECK(paths.observe(0, 9) && paths.observe(1, 2));
    paths.failedIp(1, 1000, false);
    paths.resetSearch();
    CHECK(paths.deferred(1, 3000));
    CHECK(!paths.waitForIp(3000));
    CHECK_EQ(paths.next(3000, false), 0);
    CHECK_EQ(paths.next(3000, true), SessionRoutes::None);
    CHECK(paths.observe(2, 1));
    CHECK_EQ(paths.next(3001, false), 2);
    CHECK(!paths.deferred(1, 31000));
    CHECK_EQ(paths.next(31000, false), 1);
    paths.failedIp(1, 32000, true);
    CHECK(paths.observe(0, 0)); // Never wait on an unavailable radio link.
    CHECK_EQ(paths.next(32001, false), 1);
    CHECK(paths.observe(0, 10));
    CHECK_EQ(paths.next(32002, false), 2);
    CHECK(paths.observe(1, 3));
    CHECK_EQ(paths.next(32003, false), 1);
}

TEST(rrc_retries_only_unsent_messages_and_backs_off_one_room_at_a_time) {
    using namespace handheld::rrc;
    for (auto phase : {SendPhase::Saving, SendPhase::Sending}) {
        CHECK(SessionRoutes::keepUnsent(phase, false, false));
        CHECK(!SessionRoutes::keepUnsent(phase, true, false));
        CHECK(!SessionRoutes::keepUnsent(phase, true, true));
    }
    for (auto phase : {SendPhase::Idle, SendPhase::Awaiting, SendPhase::Transmitted,
                       SendPhase::Unconfirmed, SendPhase::NotSent, SendPhase::Confirmed})
        CHECK(!SessionRoutes::keepUnsent(phase, false, false));
    uint8_t first = 0, second = 0;
    for (auto delay : {5000u, 10000u, 20000u, 40000u, 80000u, 160000u, 300000u, 300000u})
        CHECK_EQ(SessionRoutes::roomRetry(first), delay);
    CHECK_EQ(SessionRoutes::roomRetry(second), 5000u);
    CHECK_EQ(SessionRoutes::roomRetry(first), 300000u);
}

TEST(rrc_reboot_preserves_all_confirmed_rooms_until_explicit_leave_or_disconnect) {
    using namespace handheld::rrc;
    LocalFlash flash;
    uint8_t local[16] = {19}, target[16] = {61};
    Resume saved;
    saved.load(&flash, local);
    saved.welcomed(target);
    for (size_t i = 0; i < RoomCapacity; ++i)
        saved.membership(("channel" + std::to_string(i)).c_str(), true);
    CHECK(saved.flush(&flash, 20, false));
    Resume reboot;
    reboot.load(&flash, local);
    CHECK(reboot.pending() && !memcmp(reboot.pending(), target, 16));
    reboot.select(target);
    reboot.membership("channel0", false);
    reboot.welcomed(target);
    CHECK(reboot.flush(&flash, 21, false));
    reboot.load(&flash, local);
    CHECK(!reboot.contains("channel0"));
    for (size_t i = 1; i < RoomCapacity; ++i)
        CHECK(reboot.contains(("channel" + std::to_string(i)).c_str()));
    reboot.clear();
    CHECK(reboot.flush(&flash, 22, false));
    reboot.load(&flash, local);
    CHECK(!reboot.pending());
    for (size_t i = 0; i < RoomCapacity; ++i) CHECK(!reboot.room(i)[0]);
}
namespace {
using Watchdog = handheld::rrc::LinkWatchdog;
using Tick = Watchdog::Action;
constexpr uint32_t K = 70000, Grace = 6360;
}

TEST(rrc_late_first_keepalive_cannot_skip_the_final_probe) {
    Watchdog w;
    CHECK(w.poll(K - 1, 0, K, Grace) == Tick::Wait);
    CHECK(w.poll(K + 80, 0, K, Grace) == Tick::Probe);
    CHECK(!w.admitted(K + 80));
    // At 2K+10 the first send is only K-70 ms old. A periodic-only
    // scheduler would enter Stale here without ever sending its final FF.
    CHECK(w.poll(2*K + 10, 0, K, Grace) == Tick::FinalProbe);
    CHECK(w.stale());
    CHECK(w.admitted(2*K + 15));
    CHECK(w.poll(2*K + 15 + Grace - 1, 0, K, Grace) == Tick::Wait);
    CHECK(w.poll(2*K + 15 + Grace, 0, K, Grace) == Tick::Close);
}

TEST(rrc_a_live_link_sends_only_one_probe_per_idle_interval) {
    Watchdog w;
    uint32_t received = UINT32_MAX - 1000;
    for (unsigned i = 0; i < 10; ++i) {
        CHECK(w.poll(received + K - 1, received, K, Grace) == Tick::Wait);
        CHECK(w.poll(received + K, received, K, Grace) == Tick::Probe);
        CHECK(!w.admitted(received + K));
        received += K + 330;
        w.received();
        CHECK(!w.stale());
        CHECK(w.poll(received, received, K, Grace) == Tick::Wait);
    }
}

TEST(rrc_final_grace_starts_at_admission_even_across_millis_wrap) {
    Watchdog w;
    const uint32_t stale = UINT32_MAX - 100;
    const uint32_t inbound = stale - 2*K;
    CHECK(w.poll(stale, inbound, K, Grace) == Tick::FinalProbe);
    const uint32_t sent = stale + Watchdog::AdmissionMs - 1;
    CHECK(w.poll(sent, inbound, K, Grace) == Tick::Retry);
    CHECK(w.admitted(sent));
    const uint32_t recovered = sent + Grace - 1;
    CHECK(w.poll(recovered, inbound, K, Grace) == Tick::Wait);
    w.received();
    CHECK(!w.stale());
    CHECK(w.poll(recovered + 1, recovered, K, Grace) == Tick::Wait);
    CHECK(w.poll(recovered + K, recovered, K, Grace) == Tick::Probe);
}

TEST(rrc_blocked_final_offer_cannot_extend_its_own_deadline) {
    Watchdog w;
    CHECK(w.poll(K, 0, K, Grace) == Tick::Probe);
    CHECK(w.poll(2*K - 1, 0, K, Grace) == Tick::Retry);
    CHECK(w.poll(2*K, 0, K, Grace) == Tick::FinalProbe);
    CHECK(w.poll(2*K + 10, 0, K, Grace) == Tick::Retry);
    CHECK(w.poll(2*K + Watchdog::AdmissionMs - 1, 0, K, Grace) == Tick::Retry);
    CHECK(w.poll(2*K + Watchdog::AdmissionMs, 0, K, Grace) == Tick::Close);
}

TEST(rrc_recent_admission_and_inbound_traffic_prevent_duplicate_probes) {
    Watchdog w;
    CHECK(w.poll(K, 0, K, Grace) == Tick::Probe);
    CHECK(!w.admitted(2*K - 1));
    CHECK(w.poll(2*K, 0, K, Grace) == Tick::Wait);
    CHECK(w.stale());
    CHECK(w.poll(2*K - 1 + Grace, 0, K, Grace) == Tick::Close);
    w = Watchdog{};
    CHECK(w.poll(2*K, 0, K, Grace) == Tick::FinalProbe);
    w.received();
    CHECK(!w.stale() && !w.admitted(2*K + 10));
    CHECK(w.poll(2*K + Watchdog::AdmissionMs, 2*K, K, Grace) == Tick::Wait);
}

#include "protocol/RrcSessionTiming.h"
#include "protocol/RrcResources.h"

TEST(rrc_ping_echo_and_legacy_expiry) {
    handheld::rrc::PendingPings p;
    uint8_t echo[9]={0x48,1};
    uint32_t lag=0;
    p.sent(echo+1,1000);
    echo[1]=2;
    p.sent(echo+1,1200);
    CHECK(p.match(echo,9,1300,lag));
    CHECK_EQ(lag,100u);
    CHECK(!p.match(echo,9,1301,lag));
    CHECK(!p.match(echo,8,1302,lag));
    CHECK(p.match(nullptr,0,121000,lag));
    CHECK_EQ(lag,120000u);
    p.sent(echo+1,121000);
    CHECK(!p.match(echo,9,241001,lag));
}

TEST(rrc_rate_rolling_window_margin_and_wrap) {
    handheld::rrc::ContentRate r;
    const uint64_t base=UINT32_MAX-100;
    r.configure(3);
    CHECK(r.ready(base)); r.record(base);
    CHECK(r.ready(base+500)); r.record(base+500);
    CHECK(!r.ready(base+60000));
    CHECK(r.ready(base+60001)); r.record(base+60001);
    CHECK(!r.ready(base+60500));
    CHECK(r.ready(base+60501));
    r.configure(1);
    CHECK(!r.ready(base+60501));
    CHECK(r.ready(base+120002));
    r.configure(0);
    for(unsigned i=0;i<192;i++) {CHECK(r.ready(base+120002)); r.record(base+120002);}
    CHECK(!r.ready(base+120002));
}

TEST(rrc_resource_pending_ttl_replacement_and_digest) {
    handheld::rrc::TextOffers offers;
    uint8_t key[16]={};
    uint8_t frame[47]={0xa4,0,0x41,0,1,0x64,'m','o','t','d',2,1,3,0x58,32};
    for(uint8_t i=1;i<=9;++i) {
        frame[3]=frame[11]=frame[15]=i;
        CHECK(offers.add(frame,sizeof frame,key,i,10));
    }
    CHECK(!offers.find(1,10));
    CHECK(offers.find(2,10));
    CHECK(!offers.find(2,10,frame+15));
    CHECK(offers.find(9,10,frame+15));
    frame[11]=10;
    CHECK(offers.add(frame,sizeof frame,key,20,10));
    CHECK(!offers.find(9,21));
    CHECK(offers.find(10,60020));
    CHECK(!offers.find(10,60021));
    CHECK(!offers.add(frame,sizeof frame-1,key,30,10));
    CHECK(!offers.add(frame,sizeof frame,key,30,9));
}

TEST(rrc_resource_encoding_and_max_expansion) {
    using namespace handheld::rrc;
    TextOffers offers;
    uint8_t key[16]={};
    uint8_t frame[56]={0xa5,0,0x41,0,1,0x64,'m','o','t','d',2,1,3,0x58,32};
    frame[47]=4; frame[48]=0x67;
    memcpy(frame+49,"Latin-1",7);
    CHECK(offers.add(frame,sizeof frame,key,0,10));
    auto* entry=offers.find(1,1);
    CHECK(entry && entry->show && entry->latin1);
    memcpy(frame+6,"blob",4);
    CHECK(offers.add(frame,sizeof frame,key,1,10));
    entry=offers.find(1,2);
    CHECK(entry && !entry->show);
    char out[432];
    uint8_t bytes[]={0xe9,'A',9,0x1b,'Z',10};
    CHECK_EQ(resourceText(out,sizeof out,bytes,sizeof bytes,true),sizeof bytes);
    CHECK(!strcmp(out,"\xc3\xa9" "A Z\n"));
    uint8_t utf8[]={'A',0xe2,0x80,0xae,'B',0xe2,0x80,0x8d,0xc3,0xa9};
    CHECK_EQ(resourceText(out,6,utf8,sizeof utf8,false),8u);
    CHECK(!strcmp(out,"AB\xe2\x80\x8d"));
    std::vector<uint8_t> invalid(3659,255);
    size_t i=0,total=0;
    for(unsigned n=0;i<invalid.size() && n<26;++n) {
        i+=resourceText(out,sizeof out,invalid.data()+i,invalid.size()-i,false);
        total+=strlen(out);
    }
    CHECK_EQ(i,invalid.size()); CHECK_EQ(total,3*invalid.size());
}

TEST(resume_protected_join_only_after_commit) {
    using handheld::rrc::Resume;
    LocalFlash flash;
    uint8_t me[16]={1},hub[16]={2};
    Resume r,reboot;
    r.load(&flash,me);
    r.welcomed(hub);
    r.confirmed("open",true,false,false);
    r.confirmed("keyed",true,true,false);
    CHECK(r.flush(&flash,0,true));
    reboot.load(&flash,me);
    CHECK(reboot.contains("open") && !reboot.contains("keyed"));
    r.confirmed("keyed",true,true,true);
    CHECK(r.flush(&flash,1,true));
    reboot.load(&flash,me);
    CHECK(reboot.contains("keyed"));
    r.confirmed("keyed",true,true,false);
    r.confirmed("left",false,true,true);
    CHECK(r.flush(&flash,2,true));
    reboot.load(&flash,me);
    CHECK(!reboot.contains("keyed") && !reboot.contains("left"));
}
#include "protocol/RrcMemberNotice.h"
TEST(rrc_hub_member_notices) {
    using namespace handheld::rrc;
    PersonView p[2]{};
    p[0].rooms=3; p[1].rooms=1;
    p[0].identity[0]=0xaa; p[1].identity[0]=0xbb;
    strcpy(p[1].nickname,"known");
    auto apply=[&](const char* line){return members::apply(line,"chat",1,p,2);};
    CHECK(apply("members in #chat: @Ada (aa0000000000), +Bob (bb0000000000)"));
    CHECK(p[0].listedOnly && !strcmp(p[0].nickname,"Ada") && p[0].operators==1);
    CHECK(!p[1].listedOnly && !strcmp(p[1].nickname,"known") && p[1].voices==1);
    CHECK(apply("mode for chat is now: +v Ada (aa0000000000) by OP"));
    CHECK(p[0].operators==1 && !p[0].voices);
    CHECK(apply("mode for chat is now: -o aa0000000000"));
    CHECK(!p[0].operators && !p[0].voices);
    CHECK(apply("mode for chat is now: +v aa0000000000"));
    CHECK(p[0].voices==1);
    CHECK(!apply("mode for chatter is now: +o aa0000000000"));
    CHECK(!apply("Ada (aa0000000000) was unbanned from chat by OP"));
    CHECK(!apply("aa0000000000 was banned from other by OP"));
    p[1].identity[0]=0xaa;
    CHECK(!apply("aa0000000000 was banned from chat by OP"));
    p[1].identity[0]=0xbb;
    CHECK(apply("Ada (aa0000000000) was kicked from #chat by OP: reason"));
    CHECK(p[0].rooms==2 && !p[0].voices);
    CHECK(apply("bb0000000000 was banned from chat by OP"));
    CHECK(!p[1].rooms && !p[1].voices);
}

int main() { return jacce_test::runAll(); }
