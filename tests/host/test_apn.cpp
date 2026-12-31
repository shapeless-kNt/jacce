#include "FakeModem.h"
#include "ModemTrials.h"
#include "check.h"

#include <algorithm>
#include <string>
using namespace jacce::modem;
using fake::L;
using fake::Rig;

namespace {
ModemConfig production() {
    ModemConfig c;
    c.auto_pdp = c.recover_sms_before_prompt = true;
    c.recovery_pulse_ms = 200;
    c.restart_off_ms = 2300;
    c.guard_manual_restart = true;
    c.allow_sleep = false;
    c.pwrkey_pulse_ms = 50;
    return c;
}
struct Store : fake::SimDb {
    SimDigest pdp, v4;
    bool bound = false, remembered = false, allow_write = true;
    bool loadPdpOwner(SimDigest& out) override { out = pdp; return bound; }
    bool savePdpOwner(const SimDigest& d) override { pdp = d; return bound = true; }
    bool loadPppPreference(SimDigest& out) override { out=v4; return remembered; }
    bool savePppPreference(const SimDigest& d) override {
        if (!allow_write) return false;
        v4=d; return remembered=true;
    }
};
struct ProfileStore : Store {
    NetworkProfile wanted, seen;
    ProfileState state=ProfileState::None;
    bool different=false;
    bool ownerWrite=true;
    unsigned attempts=0, samples=0;
    std::vector<NetworkProfile> choices;
    uint8_t incomplete=0;
    bool savePdpOwner(const SimDigest& owner) override {
        return ownerWrite && Store::savePdpOwner(owner);
    }
    ProfileState pendingProfile(NetworkProfile& value) override {
        CHECK(has);
        if (state!=ProfileState::Waiting) return state;
        if (!different) CHECK(std::equal(std::begin(d.bytes),std::end(d.bytes),value.owner.bytes));
        wanted.owner=value.owner;
        if (different) wanted.owner.bytes[0]^=1;
        value=wanted;
        return state;
    }
    void observeProfile(const NetworkProfile& value) override {
        CHECK(std::equal(std::begin(d.bytes),std::end(d.bytes),value.owner.bytes));
        ++samples;
        seen.owner=value.owner;
        if (!value.apn.empty()) { seen.apn=value.apn; seen.ipv4=value.ipv4; }
        if (value.mode>=0) seen.mode=value.mode;
        if (value.ims>=0) seen.ims=value.ims;
        if (value.operator_set) {
            seen.operator_set=true;
            seen.operator_plmn=value.operator_plmn;
            seen.operator_act=value.operator_act;
        }
    }
    void profileState(ProfileState s) override {
        state=s;
        if (s==ProfileState::Applying) ++attempts;
    }
    void chosenProfile(const NetworkProfile& p) override {
        choices.push_back(p);
        observeProfile(p);
    }
    void profileIncomplete(const SimDigest& owner,uint8_t fields) override {
        CHECK(std::equal(std::begin(d.bytes),std::end(d.bytes),owner.bytes));
        incomplete|=fields;
    }
};
std::string ctx(std::string name, std::string type = "IPV4V6") {
    return L("+CGDCONT: 1,\"" + type + "\",\"" + name + "\",\"\",0,0,,,,");
}
std::string set(std::string name) { return "AT+CGDCONT=1,\"IPV4V6\",\"" + name + "\""; }
constexpr auto dest = "+390000000000", atd = "ATD+390000000000;";
struct Phone : Rig {
    std::string records, write_reply = L("OK");
    bool persist = true;
    Phone(Store* db=nullptr) : Rig(db, production()) {
        resp["AT+CGMM"] = L("A7682E") + L("OK");
        resp["AT+CIMI"] = L("222010123456789") + L("OK");
        resp["AT+CRSM=176,28589,0,0,4"] = L("+CRSM: 144,0,\"00000002\"") + L("OK");
        resp["AT+CSPN?"] = L("+CSPN: \"TIM\",1") + L("OK");
        resp["AT+CGCONTRDP=1"] = L("ERROR");
        resp["AT+CFUN?"] = L("+CFUN: 1") + L("OK");
        resp["AT+CIREG?"] = L("+CIREG: 1,1,15") + L("OK");
        resp["AT+CFUN=0"] = L("+CPIN: NOT INSERTED") + L("+CEREG: 0") + L("OK");
        hook = [this](const std::string& c) -> std::optional<std::string> {
            if (c=="AT+CGDCONT?") return records + L("+CGDCONT: 8,\"IPV4V6\",\"ims\",\"\",0,0,0,0,1,1") + L("OK");
            if (c.rfind("AT+CGDCONT=",0)==0) {
                if (persist) records = L("+CGDCONT: " + c.substr(11));
                return write_reply;
            }
            if (c.rfind("AT+CMGS=",0)==0) return "\r\n>";
            if (c.find("^Z")!=c.npos) return resp.count("body") ? resp.at("body") : L("+CMGS: 7")+L("OK");
            return {};
        };
    }
    int sent(std::string c) const { return std::count(uart.cmds.begin(),uart.cmds.end(),c); }
    int prefix(std::string c) const {
        return std::count_if(uart.cmds.begin(),uart.cmds.end(),[&](const std::string& v){return v.rfind(c,0)==0;});
    }
    bool order(std::initializer_list<std::string> cmds) const {
        auto it=uart.cmds.begin();
        for (const auto& c:cmds) {
            it=std::find(it,uart.cmds.end(),c);
            if (it==uart.cmds.end()) return false;
            ++it;
        }
        return true;
    }
    std::string status(unsigned id) const {
        std::string v;
        for (const auto& e : events.of(ModemEvent::Type::Diagnostics)) if(e.id==id) v=e.text;
        return v;
    }
};
struct ProfilePhone : Phone {
    int mode=2, ims=1;
    bool packet=true;
    bool detached=false;
    bool persistMode=true,persistIms=true;
    ProfilePhone(ProfileStore& store) : Phone(&store) {
        const auto base=hook;
        hook=[this,base](const std::string& c)->std::optional<std::string>{
            if (c=="AT+COPS=2") detached=true;
            if (c=="AT+COPS=0" || c.rfind("AT+COPS=1,",0)==0) detached=false;
            if (detached) {
                if (c=="AT+COPS?") return L("+COPS: 2")+L("OK");
                if (c=="AT+CREG?") return L("+CREG: 1,0")+L("OK");
                if (c=="AT+CEREG?") return L("+CEREG: 1,11")+L("OK");
                if (c=="AT+CGACT?") return L("+CGACT: 1,0")+L("+CGACT: 8,0")+L("OK");
            }
            if (c=="AT+CNMP?") return L("+CNMP: "+std::to_string(mode))+L("OK");
            if (c=="AT+CGATT?") return L(packet ? "+CGATT: 1" : "+CGATT: 0")+L("OK");
            if (c=="AT+CGATT=0" || c=="AT+CGATT=1") {
                packet=c.back()=='1';
                return L("OK");
            }
            if (c=="AT*IMSRCFG=\"switch\"")
                return L(ims==1 ? "*IMSRCFG: \"switch\",\"on\"" : "*IMSRCFG: \"switch\",\"off\"")+L("OK");
            if (persistMode && (c=="AT+CNMP=2" || c=="AT+CNMP=13" || c=="AT+CNMP=38"))
                mode=std::stoi(c.substr(8));
            if (c=="AT*IMSCFG=\"switch\",on" && persistIms) ims=1;
            return base(c);
        };
        records=ctx("office.net");
    }
    ModemEvent result(unsigned id) const {
        ModemEvent last;
        for (const auto& e:events.of(ModemEvent::Type::SimService)) if (e.id==id) last=e;
        CHECK_EQ(last.id,id);
        return last;
    }
};
struct SnapshotStore : ProfileStore {
    SnapshotState snapshot=SnapshotState::Failed;
    NetworkProfile value;
    uint8_t volume=255;
    unsigned results=0;
    fake::Board* offBeforeResult=nullptr;
    void backupSnapshot(SnapshotState state,const NetworkProfile& profile,uint8_t v) override {
        if (offBeforeResult) CHECK(!offBeforeResult->rail && !offBeforeResult->key);
        ++results;
        snapshot=state; value=profile; volume=v;
    }
};
void checkReadOnly(const Phone& p,size_t from=0) {
    const std::string allowed[]={"AT","AT+CGMM","AT+CLCC","AT+CPIN?","AT+CICCID","AT+CIMI",
        "AT+CGDCONT?","AT*IMSRCFG=\"switch\"","AT+CNMP?","AT+CLVL=?","AT+CLVL?",
        "AT+COUTGAIN=?","AT+COUTGAIN?"};
    for (size_t i=from;i<p.uart.cmds.size();++i)
        CHECK(std::find(std::begin(allowed),std::end(allowed),p.uart.cmds[i])!=std::end(allowed));
}
}

TEST(backup_snapshot_cold_reads_exact_cid_family_switch_mode_and_volume_without_initialization) {
    for (bool alternate:{false,true}) {
        SnapshotStore db;
        ProfilePhone p(db);
        db.offBeforeResult=&p.board;
        p.mode=13; p.ims=0; p.records=ctx("PreExisting.net","IP");
        NativeAudio audio;
        p.m->serviceAudio(audio); // the board binds this even while powered off
        p.resp["AT+CLVL=?"]=alternate ? L("ERROR") : L("+CLVL: (10-60)")+L("OK");
        p.resp["AT+CLVL?"]=L("+CLVL: 30")+L("OK");
        p.resp["AT+COUTGAIN=?"]=L("+COUTGAIN: (0-7)")+L("OK");
        p.resp["AT+COUTGAIN?"]=L("+COUTGAIN: 4")+L("OK");
        CHECK(p.m->requestBackupSnapshot());
        CHECK(p.m->backupSnapshotPending());
        CHECK(!p.m->requestBackupSnapshot());
        p.step(5000);
        CHECK(!p.m->backupSnapshotPending() && p.m->state()==ModemState::Off);
        CHECK(db.results==1 && db.snapshot==SnapshotState::Ready);
        CHECK(db.value.apn=="PreExisting.net" && db.value.ipv4 && db.value.ims==0 && db.value.mode==13);
        CHECK_EQ(db.volume,alternate?3:2);
        CHECK(p.order({"AT+CGMM","AT+CLCC","AT+CPIN?","AT+CICCID","AT+CIMI","AT+CGDCONT?",
                       "AT*IMSRCFG=\"switch\"","AT+CNMP?","AT+CLVL=?",
                       alternate?"AT+COUTGAIN?":"AT+CLVL?","AT+CICCID","AT+CIMI"}));
        CHECK(!db.has && !db.bound && !db.samples && db.choices.empty() && p.sms.stored.empty());
        checkReadOnly(p);
    }
}

TEST(backup_snapshot_without_sim_or_with_locked_sim_reads_only_global_volume) {
    for (unsigned i=0;i<4;++i) {
        SnapshotStore db;
        ProfilePhone p(db);
        db.offBeforeResult=&p.board;
        p.resp["AT+CPIN?"]= i==0 ? L("+CME ERROR: 10") :
            L(i==1 ? "+CPIN: NOT INSERTED" : i==2 ? "+CPIN: SIM PIN" : "+CPIN: SIM PUK")+L("OK");
        p.resp["AT+CLVL?"]=i==3 ? L("ERROR") : L("+CLVL: 5")+L("OK");
        p.resp["AT+COUTGAIN=?"]=L("ERROR");
        CHECK(p.m->requestBackupSnapshot());
        p.step(6000);
        CHECK_EQ(db.results,1u);
        CHECK(db.snapshot==(i<2 ? SnapshotState::NoSim : SnapshotState::Locked));
        CHECK_EQ(db.volume,i==3 ? 255 : 5);
        CHECK(db.value.apn.empty() && db.value.mode<0 && db.value.ims<0);
        CHECK(!p.sent("AT+CICCID") && !p.sent("AT+CIMI") && !p.sent("AT+CGDCONT?"));
        CHECK(!db.samples && !db.has && p.m->state()==ModemState::Off);
        checkReadOnly(p);
    }
}

TEST(backup_snapshot_clvl_read_unsupported_rechecks_the_alternate_gain_scale) {
    SnapshotStore db;
    ProfilePhone p(db);
    db.offBeforeResult=&p.board;
    p.resp["AT+CLVL=?"]=L("+CLVL: (10-60)")+L("OK");
    p.resp["AT+CLVL?"]=L("+CME ERROR: 4");
    p.resp["AT+COUTGAIN=?"]=L("+COUTGAIN: (0-7)")+L("OK");
    p.resp["AT+COUTGAIN?"]=L("+COUTGAIN: 6")+L("OK");
    CHECK(p.m->requestBackupSnapshot());
    p.step(5000);
    CHECK(db.results==1 && db.snapshot==SnapshotState::Ready && db.volume==4);
    CHECK(p.order({"AT+CLVL=?","AT+CLVL?","AT+COUTGAIN=?","AT+COUTGAIN?","AT+CICCID","AT+CIMI"}));
    checkReadOnly(p);
}

TEST(backup_snapshot_invalid_or_stale_response_is_never_delivered_as_partial_profile) {
    for (unsigned i=0;i<9;++i) {
        SnapshotStore db;
        ProfilePhone p(db);
        db.offBeforeResult=&p.board;
        const auto base=p.hook;
        p.hook=[&p,base,i](const std::string& c)->std::optional<std::string>{
            if (i==0 && c=="AT+CIMI" && p.sent(c)==2) return L("222010123456780")+L("OK");
            if (i==1 && c=="AT+CNMP?") return L("+CNMP: 2,38")+L("OK");
            if (i==2 && c=="AT+CGDCONT?") return ctx("a")+ctx("b")+L("OK");
            if (i==3 && c=="AT+CGDCONT?") return ctx("ims")+L("OK");
            if (i==4 && c=="AT+CLVL?") return L("+CLVL: 3,5")+L("OK");
            if (i==5 && c=="AT+CLVL?") return L("+CLVL: 6")+L("OK");
            if (i==6 && c=="AT+CLVL?") return "";
            if (i==7 && c=="AT+CIMI" && p.sent(c)==2)
                return L("222010123456789")+L("OK")+L("+SIMCARD: REMOVED");
            if (i==8 && c=="AT+CGMM") return L("A7600E")+L("OK");
            return base(c);
        };
        p.resp["AT+CLVL?"]=L("+CLVL: 3")+L("OK");
        CHECK(p.m->requestBackupSnapshot());
        p.step(12000);
        CHECK_EQ(db.results,1u);
        CHECK(db.snapshot==SnapshotState::Failed);
        CHECK(db.value.apn.empty() && db.volume==255 && db.value.mode<0 && db.value.ims<0);
        CHECK(!p.board.rail && p.m->state()==ModemState::Off);
        checkReadOnly(p);
    }
}

TEST(backup_snapshot_cancel_does_not_init_or_drop_an_active_call) {
    SnapshotStore db;
    ProfilePhone p(db);
    db.offBeforeResult=&p.board;
    CHECK(p.m->requestBackupSnapshot());
    p.m->cancelBackupSnapshot();
    p.m->cancelBackupSnapshot();
    p.step(3000);
    CHECK(db.results==1 && db.snapshot==SnapshotState::Busy && !p.board.rail);
    checkReadOnly(p);
    db.offBeforeResult=nullptr;
    CHECK(p.bootToIdle());
    const auto first=p.uart.cmds.size();
    p.resp["AT+CLVL?"]="";
    CHECK(p.m->requestBackupSnapshot());
    p.step(100);
    CHECK(p.m->backupSnapshotPending());
    checkReadOnly(p,first);
    p.feed(L("RING"));
    CHECK(db.results==2 && db.snapshot==SnapshotState::Busy);
    CHECK(p.m->state()==ModemState::Incoming && p.board.rail);
    p.m->cancelBackupSnapshot();
    CHECK(p.m->requestBackupSnapshot());
    CHECK(db.results==3 && db.snapshot==SnapshotState::Busy);
    CHECK(p.m->answer());
    p.feed(L("+CLVL: 2")+L("OK"));
    p.step(100);
    CHECK_EQ(p.sent("ATA"),1);
    CHECK_EQ(db.results,3u);
}

TEST(backup_snapshot_warm_retains_mux_and_rechecks_identity_without_profile_writes) {
    for (bool mux:{false,true}) {
        SnapshotStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        if (mux) {
            CHECK(p.m->requestMux());
            p.step(1000);
            CHECK(p.m->muxReady());
            CHECK(p.m->holdAwake(true));
        }
        const auto before=p.uart.cmds.size();
        const auto samples=db.samples;
        NativeAudio audio;
        p.m->serviceAudio(audio);
        p.records=ctx("new.net","IP");
        p.resp["AT+CLVL?"]=L("+CLVL: 4")+L("OK");
        CHECK(p.m->requestBackupSnapshot());
        p.step(500);
        CHECK_EQ(db.results,1u);
        CHECK(db.snapshot==SnapshotState::Ready && db.volume==4 && db.value.apn=="new.net" && db.value.ipv4);
        CHECK(std::equal(std::begin(db.d.bytes),std::end(db.d.bytes),db.value.owner.bytes));
        CHECK_EQ(db.samples,samples);
        CHECK(p.m->state()==ModemState::Idle && p.board.rail && p.m->muxReady()==mux);
        checkReadOnly(p,before);
    }
}

TEST(backup_snapshot_cold_sim_busy_settles_and_unsupported_queries_leave_unknown_values) {
    SnapshotStore db;
    ProfilePhone p(db);
    db.offBeforeResult=&p.board;
    const auto base=p.hook;
    p.hook=[&p,base](const std::string& c)->std::optional<std::string>{
        if (c=="AT+CPIN?" && p.sent(c)<3) return L("+CME ERROR: 14");
        if (c=="AT+CNMP?" || c=="AT*IMSRCFG=\"switch\"" || c=="AT+CLVL=?" || c=="AT+COUTGAIN=?")
            return L("+CME ERROR: 4");
        return base(c);
    };
    CHECK(p.m->requestBackupSnapshot());
    p.feed(L("+CPIN: NOT INSERTED")+L("+CMTI: \"SM\",2"));
    p.step(5500);
    CHECK_EQ(p.sent("AT+CPIN?"),3);
    CHECK(db.results==1 && db.snapshot==SnapshotState::Ready && db.value.apn=="office.net");
    CHECK(db.volume==255 && db.value.mode==-1 && db.value.ims==-1);
    CHECK(!p.board.rail && p.m->state()==ModemState::Off && p.sms.stored.empty());
    checkReadOnly(p);
}

TEST(backup_snapshot_cold_unresponsive_device_returns_to_off_without_regular_restart) {
    SnapshotStore db;
    ProfilePhone p(db);
    db.offBeforeResult=&p.board;
    p.powered=false;
    CHECK(p.m->requestBackupSnapshot());
    p.step(75000);
    CHECK(db.results==1 && db.snapshot==SnapshotState::Failed && !p.m->backupSnapshotPending());
    CHECK(!p.board.rail && p.m->state()==ModemState::Off);
    checkReadOnly(p);
}

TEST(backup_snapshot_idle_sleep_and_existing_poll_do_not_cause_busy) {
    SnapshotStore db;
    ProfilePhone p(db);
    p.cfg.allow_sleep=true;
    p.cfg.idle_before_sleep_ms=200;
    p.m=std::make_unique<Modem>(ModemDeps{p.uart,p.clock,p.board,p.sms,db,p.events,nullptr},p.cfg);
    CHECK(p.bootToIdle());
    p.step(1000);
    CHECK(p.m->dtrHigh());
    p.resp["AT+CLVL?"]=L("+CLVL: 3")+L("OK");
    CHECK(p.m->requestBackupSnapshot());
    p.step(1000);
    CHECK(db.results==1 && db.snapshot==SnapshotState::Ready && db.volume==3);
    CHECK(p.m->simService(SimAction::Info));
    CHECK(p.m->requestBackupSnapshot());
    p.step(1000);
    CHECK(db.results==2 && db.snapshot==SnapshotState::Ready && db.volume==3);
    CHECK(p.sent("AT+SPIC")>0);
}

TEST(network_profile_unwritable_store_rejects_all_profile_changes_but_allows_info) {
    struct Unwritable : ProfileStore {
        unsigned checks=0;
        bool canRecordProfile(const SimDigest& owner) override {
            CHECK(has && std::equal(std::begin(d.bytes),std::end(d.bytes),owner.bytes));
            ++checks;
            return false;
        }
    } db;
    ProfilePhone p(db);
    p.mode=38; p.ims=0; p.records.clear();
    p.resp["AT+CIREG?"]=L("+CIREG: 1,0")+L("OK");
    CHECK(p.bootToIdle());
    CHECK(db.checks>0);
    const auto initial=db.checks;
    CHECK(!p.m->simService(SimAction::AutoApn));
    CHECK(!p.m->simService(SimAction::SetApn,"example.net"));
    CHECK(!p.m->simService(SimAction::PppIpv4));
    CHECK(!p.m->simService(SimAction::EnableIms));
    CHECK(!p.m->simService(SimAction::AutoNetwork));
    CHECK_EQ(db.checks,initial+5);
    CHECK(p.m->simService(SimAction::Info));
    p.step(800);
    CHECK(p.sent("AT+CGDCONT?")>0);
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    CHECK_EQ(p.prefix("AT+CNMP="),0);
    CHECK_EQ(p.prefix("AT*IMSCFG="),0);
    CHECK_EQ(p.prefix("AT+CFUN="),0);
    CHECK(db.choices.empty() && !p.m->autoNetworkPending());
}

TEST(network_profile_captures_actual_values_and_manual_family_without_automatic_writes) {
    ProfileStore db;
    ProfilePhone p(db);
    p.mode=13; p.ims=0;
    CHECK(p.bootToIdle());
    CHECK_EQ(db.seen.apn,"office.net");
    CHECK(!db.seen.ipv4 && db.seen.mode==13 && db.seen.ims==0);
    CHECK(db.choices.empty());
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    CHECK(p.m->simService(SimAction::PppIpv4));
    p.step(800);
    CHECK(db.seen.ipv4 && db.seen.apn=="office.net");
    CHECK(p.m->simService(SimAction::SetApn,"example.net"));
    p.step(800);
    CHECK(!db.seen.ipv4 && db.seen.apn=="example.net");
    CHECK(p.m->simService(SimAction::AutoNetwork));
    p.step(800);
    CHECK_EQ(db.seen.mode,2);
    CHECK_EQ(db.choices.size(),3u);
    CHECK(db.choices[0].ipv4 && db.choices[0].apn=="office.net");
    CHECK(!db.choices[1].ipv4 && db.choices[1].apn=="example.net");
    CHECK_EQ(db.choices[2].mode,2);
    CHECK_EQ(db.incomplete,0);
}

TEST(network_profile_readback_distinguishes_user_choices_from_automatic_observations) {
    for (unsigned i=0;i<5;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        p.mode=38; p.ims=0;
        p.resp["AT+CIREG?"]=L("+CIREG: 1,0")+L("OK");
        CHECK(p.bootToIdle());
        CHECK(p.m->simService(SimAction::Info));
        p.step(500);
        CHECK(db.choices.empty());
        const auto base=p.hook;
        p.hook=[&p,base,i](const std::string& c)->std::optional<std::string>{
            if (i==1 && c=="AT*IMSRCFG=\"switch\"") return L("ERROR");
            if (i==2 && c=="AT+CNMP?") return L("+CNMP: 2")+L("+CNMP: 13")+L("OK");
            if (i==3 && c=="AT+CFUN=1") p.records=ctx("reverted.net");
            if (i==4 && c=="AT*IMSCFG=\"switch\",on") return L("+SIMCARD: REMOVED")+L("OK");
            return base(c);
        };
        if (i==2) CHECK(p.m->simService(SimAction::AutoNetwork));
        else if (i==3) CHECK(p.m->simService(SimAction::SetApn,"new.net"));
        else CHECK(p.m->simService(SimAction::EnableIms));
        p.step(1000);
        if (!i) {
            CHECK_EQ(db.choices.size(),1u);
            CHECK_EQ(db.choices.front().ims,1);
            CHECK_EQ(db.incomplete,0);
        } else {
            CHECK(db.choices.empty());
            CHECK_EQ(db.incomplete,i==2 ? 4 : i==3 ? 1 : 2);
        }
    }
}

TEST(network_profile_matches_sim_and_verifies_every_field_after_restart) {
    for (bool ipv4:{true,false}) {
        ProfileStore db;
        db.wanted.apn="archive.net"; db.wanted.ipv4=ipv4;
        db.wanted.mode=2; db.wanted.ims=1;
        db.state=ProfileState::Waiting;
        ProfilePhone p(db);
        p.mode=38; p.ims=0;
        if (!ipv4) p.records.clear();
        CHECK(p.bootToIdle());
        CHECK_EQ(db.attempts,1u);
        CHECK(db.choices.empty());
        CHECK(db.state==ProfileState::Applied);
        CHECK_EQ(db.seen.apn,"archive.net");
        CHECK(db.seen.ipv4==ipv4 && db.seen.mode==2 && db.seen.ims==1);
        const auto write=ipv4 ? "AT+CGDCONT=1,\"IP\",\"archive.net\"" : set("archive.net");
        CHECK(p.order({"AT+CGDCONT?","AT+CNMP?","AT*IMSRCFG=\"switch\"","AT+CLCC","AT+CNMP=2",
                       "AT+CLCC","AT*IMSCFG=\"switch\",on","AT+CLCC","AT+CFUN=0","AT+CGDCONT?",write,
                       "AT+CGDCONT?","AT+CFUN=1","AT+CFUN?","AT+CPIN?","AT+CICCID","AT+CIMI",
                       "AT+CNMP?","AT*IMSRCFG=\"switch\"","AT+CGDCONT?"}));
        CHECK_EQ(p.prefix("AT+CGDCONT="),1);
        CHECK_EQ(p.sent("AT+CFUN=0"),1);
        CHECK(!p.m->autoNetworkPending());
    }
}

TEST(network_profile_rechecks_saved_apn_on_reset_and_return_of_sim_without_replaying_radio) {
    for (bool ipv4:{true,false}) {
        ProfileStore db;
        db.wanted.apn="office.net";
        db.wanted.ipv4=ipv4;
        db.state=ProfileState::Waiting;
        ProfilePhone p(db);
        p.ims=0; p.mode=38;
        p.records=ctx("office.net",ipv4 ? "IP" : "IPV4V6");
        CHECK(p.bootToIdle());
        CHECK(db.state==ProfileState::Applied && db.bound);
        CHECK_EQ(p.prefix("AT+CFUN="),0);
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
        for (int reset=0;reset<3;++reset) {
            db.state=ProfileState::Waiting;
            if (reset==0) p.records.clear();
            if (reset==1) {
                db.pdp.bytes[3]^=1; // Last PDP owner was another SIM.
                p.records=ctx("foreign.net");
            }
            p.feed(L("RDY"));
            p.step(5000);
            CHECK(db.state==ProfileState::Applied);
            CHECK_EQ(db.attempts,unsigned(reset+2));
            CHECK(std::equal(std::begin(db.d.bytes),std::end(db.d.bytes),db.pdp.bytes));
            CHECK_EQ(p.prefix("AT+CGDCONT="),std::min(reset+1,2));
            CHECK_EQ(p.sent("AT+CFUN=0"),std::min(reset+1,2));
            CHECK_EQ(p.prefix("AT+CNMP="),0);
            CHECK_EQ(p.prefix("AT*IMSCFG="),0);
            CHECK_EQ(db.seen.apn,"office.net");
            CHECK_EQ(db.seen.ipv4,ipv4);
        }
    }
}

TEST(network_profile_no_rewrite_for_existing_values_and_partial_read_only_mismatch) {
    for (bool partial:{true,false}) {
        ProfileStore db;
        db.state=ProfileState::Waiting;
        if (!partial) db.wanted.apn="office.net";
        db.wanted.mode=partial ? 13 : 2;
        db.wanted.ims=partial ? 0 : 1;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        CHECK(db.state==(partial ? ProfileState::Mismatch : ProfileState::Applied));
        CHECK_EQ(db.seen.mode,partial ? 13 : 2);
        CHECK_EQ(db.seen.ims,1);
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
        CHECK_EQ(p.prefix("AT+CFUN="),0);
        CHECK_EQ(p.prefix("AT+CNMP="),partial ? 1 : 0);
        CHECK_EQ(p.prefix("AT*IMSCFG="),0);
        CHECK(p.m->simService(SimAction::SetApn,"manual.net"));
        p.step(800);
        CHECK_EQ(db.seen.apn,"manual.net");
    }
}

TEST(network_profile_other_sim_failure_and_protected_profiles_never_trigger_fallback_writes) {
    for (unsigned i=0;i<6;++i) {
        ProfileStore db;
        db.state=i==0 ? ProfileState::Failed : ProfileState::Waiting;
        db.different=i==1;
        db.wanted.apn=i==2 ? "evil\"\rAT" : "restored.net";
        ProfilePhone p(db);
        if (i==3) p.records=ctx("ims");
        if (i==4) p.records=ctx("existing","IPV6");
        if (i==5) p.records=ctx("one")+ctx("two");
        CHECK(p.bootToIdle());
        CHECK(db.state==(i==1 ? ProfileState::Waiting : ProfileState::Failed));
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
        CHECK_EQ(p.prefix("AT+CFUN="),0);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.prefix("AT*IMSCFG="),0);
        CHECK_EQ(p.prefix("AT+CGCONTRDP="),0);
    }
}

TEST(network_profile_ok_is_not_proof_and_bad_readback_cannot_retry) {
    for (unsigned i=0;i<5;++i) {
        ProfileStore db;
        db.state=ProfileState::Waiting;
        db.wanted.apn="desired.net"; db.wanted.mode=2; db.wanted.ims=1;
        ProfilePhone p(db);
        if (i==0) p.persist=false;
        if (i==1) { p.mode=38; p.persistMode=false; }
        if (i==2) { p.ims=0; p.persistIms=false; }
        if (i==3) {
            const auto inner=p.hook;
            p.hook=[&p,inner](const std::string& cmd) {
                if (cmd=="AT+CFUN=1") p.records=ctx("reverted.net");
                return inner(cmd);
            };
        }
        if (i==4) p.resp["AT+CFUN=0"]=L("+SIMCARD: REMOVED")+L("OK");
        CHECK(p.bootToIdle());
        CHECK(db.state==ProfileState::Failed);
        CHECK_EQ(db.attempts,1u);
        CHECK_EQ(p.prefix("AT+CGDCONT="),i==4 ? 0 : 1);
        CHECK_EQ(p.sent("AT+CFUN=0"),1);
        CHECK(!p.m->autoNetworkPending());
    }
}

TEST(network_profile_ambiguous_identity_never_becomes_a_new_sim) {
    for (unsigned scenario=0;scenario<8;++scenario) {
        ProfileStore db;
        db.wanted.apn="desired.net";
        db.state=scenario%2 ? ProfileState::Waiting : ProfileState::None;
        ProfilePhone p(db);
        const auto cmd=scenario<4 ? "AT+CICCID" : "AT+CIMI";
        const auto row=scenario<4 ? L("+ICCID: 89860318760238610932") : L("222010123456789");
        switch (scenario%4) {
            case 0: p.resp[cmd]=L("ERROR"); break;
            case 1: p.resp[cmd]=L("OK"); break;
            case 2: p.resp[cmd]=row+row+L("OK"); break;
            case 3: p.resp[cmd]=row+L(std::string(4096,'9'))+L("OK"); break;
        }
        CHECK(p.bootToIdle());
        CHECK(p.events.hasWarning(Warning::SimIdentityUnavailable));
        CHECK(!db.has && !db.attempts && !db.samples);
        CHECK_EQ(p.sent("AT+CGDCONT?"),0);
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
        CHECK(!p.m->simService(SimAction::SetApn,"data.net"));
    }
}

TEST(network_profile_restore_rejects_ambiguous_mode_before_write_and_during_verification) {
    for (bool verify:{false,true}) {
        ProfileStore db;
        db.wanted.apn="desired.net"; db.wanted.mode=13;
        db.state=ProfileState::Waiting;
        ProfilePhone p(db);
        const auto base=p.hook;
        p.hook=[&p,base,verify](const std::string& c)->std::optional<std::string>{
            if (c=="AT+CNMP?" && p.sent(c)==(verify ? 2 : 1)) return L("+CNMP: 2,38")+L("OK");
            return base(c);
        };
        CHECK(p.bootToIdle());
        CHECK(db.state==ProfileState::Failed);
        CHECK(!db.bound);
        CHECK_EQ(p.prefix("AT+CGDCONT="),verify ? 1 : 0);
        CHECK_EQ(p.prefix("AT+CNMP="),verify ? 1 : 0);
    }
}

TEST(network_profile_read_only_mismatch_still_applies_writable_fields) {
    ProfileStore db;
    db.state=ProfileState::Waiting;
    db.wanted.apn="desired.net"; db.wanted.mode=13; db.wanted.ims=0;
    ProfilePhone p(db);
    CHECK(p.bootToIdle());
    CHECK(db.state==ProfileState::Mismatch && db.seen.apn=="desired.net");
    CHECK(db.seen.mode==13 && db.seen.ims==1);
    CHECK_EQ(p.sent("AT+CNMP=13"),1);
    CHECK_EQ(p.prefix("AT*IMSCFG="),0);
    CHECK_EQ(p.prefix("AT+CGDCONT="),1);
    CHECK_EQ(p.prefix("AT+CGDCONT=8"),0);
}

TEST(network_profile_rejects_missing_identity_or_preference_write_failure) {
    for (unsigned i=0;i<3;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        if (!i) {
            p.resp["AT+CICCID"]=p.resp["AT+CIMI"]=L("ERROR");
            p.mode=38; p.ims=0; p.resp["AT+CIREG?"]=L("+CIREG: 1,0")+L("OK");
        } else if (i==1) db.ownerWrite=false;
        else { db.state=ProfileState::Waiting; db.wanted.apn="office.net"; db.ownerWrite=false; }
        CHECK(p.bootToIdle());
        if (!i) {
            CHECK(!p.m->simService(SimAction::AutoNetwork));
            CHECK(!p.m->simService(SimAction::EnableIms));
            CHECK(!p.m->simService(SimAction::SetApn,"example.net"));
            CHECK(!db.samples && !db.incomplete);
        } else if (i==1) CHECK_EQ(db.incomplete,1);
        else CHECK(db.state==ProfileState::Failed);
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    }
}

TEST(cellular_radio_verifies_every_mode_and_rejects_unconfirmed_changes) {
    ProfileStore db;
    ProfilePhone p(db);
    CHECK(p.bootToIdle());
    NativeAudio audio;
    p.m->serviceAudio(audio); // Production always attaches this endpoint.
    CHECK(p.m->holdAwake(true));
    CHECK(!p.m->simService(SimAction::RadioMode,"14"));
    CHECK(!p.m->simService(SimAction::RadioMode,"13\rAT"));
    CHECK(!p.m->simService(SimAction::RadioMode,"2","1"));
    for (int target:{13,38,2}) {
        const auto mode=std::to_string(target);
        CHECK(p.m->simService(SimAction::Info));
        CHECK(p.m->simService(SimAction::RadioMode,mode));
        CHECK(!p.m->simService(SimAction::ScanOperators));
        p.step(500);
        const auto event=p.result(11);
        CHECK(event.flag && event.value==target);
        CHECK(p.order({"AT+CLCC","AT+CNMP="+mode,"AT+CNMP?"}));
        CHECK_EQ(db.seen.mode,target);
        CHECK_EQ(p.sent("AT+CNMP="+mode),1);
    }
    p.persistMode=false;
    CHECK(p.m->simService(SimAction::RadioMode,"38"));
    p.step(500);
    CHECK(!p.result(11).flag);
    CHECK_EQ(db.incomplete,4);
    CHECK_EQ(db.choices.size(),3u);
    CHECK_EQ(p.prefix("AT+CFUN="),0);
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
}

TEST(cellular_gsm_selection_requires_confirmed_access_technology) {
    for (const char* readback : {"+COPS: 1,2,\"00101\",7", "+COPS: 1,2,\"00101\""}) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        p.resp["AT+COPS?"]=L(readback)+L("OK");
        CHECK(p.m->simService(SimAction::SelectOperator,"00101","0"));
        p.step(28000);
        const auto result=p.result(13);
        CHECK(!result.flag && result.text=="VERIFY ERROR");
        CHECK(db.choices.empty());
        CHECK_EQ(p.sent("AT+COPS=1,2,\"00101\",0"),1);
        CHECK_EQ(p.sent("AT+COPS=0"),0);
    }
}

TEST(cellular_operator_manual_auto_and_failed_verification) {
    ProfileStore db;
    ProfilePhone p(db);
    CHECK(p.bootToIdle());
    CHECK(!p.m->simService(SimAction::SelectOperator,"","0"));
    CHECK(!p.m->simService(SimAction::SelectOperator,"22201","2"));
    CHECK(!p.m->simService(SimAction::SelectOperator,"1234"));
    CHECK(!p.m->simService(SimAction::SelectOperator,"22201\";"));
    p.resp["AT+COPS?"]=L("+COPS: 1,2,\"001234\",3")+L("OK");
    CHECK(p.m->simService(SimAction::SelectOperator,"001234","0"));
    p.step(300);
    CHECK(p.order({"AT+CLCC","AT+COPS=1,2,\"001234\",0","AT+COPS=3,2","AT+COPS?","AT+COPS=3,0"}));
    const auto selected=p.result(13);
    CHECK(selected.flag && selected.value==1 && selected.value2==0 && selected.text=="001234");
    CHECK(db.seen.operator_set && db.seen.operator_plmn=="001234" && db.seen.operator_act==0);
    CHECK(p.m->simService(SimAction::SelectOperator,"22201","7"));
    p.step(28000);
    CHECK(!p.result(13).flag);
    CHECK_EQ(db.incomplete,8);
    CHECK_EQ(db.choices.size(),1u);
    CHECK_EQ(db.seen.operator_plmn,"001234");
    p.resp["AT+COPS?"]=L("+COPS: 0")+L("OK");
    CHECK(p.m->simService(SimAction::SelectOperator));
    p.step(300);
    const auto automatic=p.result(13);
    CHECK(automatic.flag && !automatic.value && automatic.text.empty() && automatic.value2==-1);
    CHECK(db.seen.operator_set && db.seen.operator_plmn.empty() && db.seen.operator_act==-1);
    CHECK_EQ(db.choices.size(),2u);
    CHECK_EQ(p.sent("AT+COPS=0"),1);
    CHECK_EQ(p.prefix("AT+CFUN="),0);
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
}

TEST(cellular_menu_gsm_operator_accepts_slow_registration_but_never_skips_readback) {
    for (const auto* act:{"0","3"}) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        const auto select=std::string("AT+COPS=1,2,\"00101\",")+act;
        p.resp[select]="";
        p.resp["AT+COPS?"]=L("+COPS: 1,2,00101,0")+L("OK");
        CHECK(p.m->simService(SimAction::SelectOperator,"00101",act));
        p.step(500);
        CHECK_EQ(p.sent(select),1);
        const auto commands=p.uart.cmds.size();
        p.step(116000,50);
        CHECK_EQ(p.uart.cmds.size(),commands);
        CHECK(p.board.rail && db.choices.empty() && !db.incomplete);
        p.feed(L("OK"));
        p.step(500);
        CHECK(p.result(13).flag && db.choices.size()==1);
        CHECK_EQ(db.seen.operator_plmn,"00101");
        CHECK_EQ(db.seen.operator_act,act[0]-'0');
        CHECK(p.order({select,"AT+COPS=3,2","AT+COPS?","AT+COPS=3,0"}));
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.prefix("AT+CFUN="),0);
    }
}

TEST(cellular_operator_restore_follows_restart_and_operator_only_preserves_apn_discovery) {
    for (int i=0;i<5;++i) {
        ProfileStore db;
        db.wanted.operator_set=true;
        db.wanted.operator_plmn=i==2 ? "bad\";" : "00101";
        db.wanted.operator_act=i==3 ? 9 : 7;
        if (i==1) {
            db.wanted.mode=38;
            db.wanted.apn="archive.net";
        }
        db.state=ProfileState::Waiting;
        ProfilePhone p(db);
        p.resp["AT+COPS?"]=L(i==4 ? "+COPS: 0,2,\"00101\",7" : "+COPS: 1,2,\"00101\",7")+L("OK");
        CHECK(p.bootToIdle(35000));
        CHECK(db.state==(i<2 ? ProfileState::Applied : ProfileState::Failed));
        CHECK_EQ(p.prefix("AT+COPS=1,"),i==2 || i==3 ? 0 : 1);
        if (i==0) CHECK(p.order({"AT+COPS=1,2,\"00101\",7","AT+COPS?","AT+COPS=3,0","AT+CGDCONT?"}));
        if (i==1) CHECK(p.order({"AT+CNMP=38","AT+CFUN=0","AT+CFUN=1","AT+CIMI","AT+CNMP?",
                                 "AT+CGDCONT?","AT+CLCC","AT+COPS=1,2,\"00101\",7","AT+COPS?"}));
        CHECK_EQ(db.seen.operator_set,i<2);
        CHECK(db.choices.empty());
    }
}

TEST(cellular_recovery_never_reapplies_a_gsm_profile_to_lte_only) {
    for (int act:{0,3}) for (int mode:{2,38}) {
        ProfileStore db;
        db.wanted.operator_set=true;
        db.wanted.operator_plmn="00101";
        db.wanted.operator_act=int8_t(act);
        db.state=ProfileState::Waiting;
        ProfilePhone p(db);
        p.mode=mode;
        p.resp["AT+COPS?"]=L("+COPS: 1,2,\"00101\",0")+L("OK");
        CHECK(p.bootToIdle());
        CHECK_EQ(p.prefix("AT+COPS=1,"),mode==38 ? 0 : 1);
        CHECK(db.state==(mode==38 ? ProfileState::Mismatch : ProfileState::Applied));
        CHECK(db.seen.operator_set && db.seen.operator_plmn=="00101" && db.seen.operator_act==act);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK(p.order({"AT+CNMP?","AT+CGDCONT?"}));
        CHECK(db.choices.empty());
    }
}

TEST(cellular_recovery_never_reapplies_an_lte_profile_to_gsm_only) {
    for (int mode:{2,13,38}) {
        ProfileStore db;
        db.wanted.operator_set=true;
        db.wanted.operator_plmn="00101";
        db.wanted.operator_act=7;
        db.state=ProfileState::Waiting;
        ProfilePhone p(db);
        p.mode=mode;
        p.resp["AT+COPS?"]=L("+COPS: 1,2,\"00101\",7")+L("OK");
        CHECK(p.bootToIdle());
        CHECK_EQ(p.prefix("AT+COPS=1,"),mode==13 ? 0 : 1);
        CHECK(db.state==(mode==13 ? ProfileState::Mismatch : ProfileState::Applied));
        CHECK(db.seen.operator_set && db.seen.operator_plmn=="00101" && db.seen.operator_act==7);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK(p.order({"AT+CNMP?","AT+CGDCONT?"}));
        CHECK(db.choices.empty() && p.mode==mode);
    }
}

TEST(cellular_operator_releases_previous_manual_plmn_on_hot_swap) {
    Store db;
    Phone p(&db);
    p.records=ctx("office.net");
    CHECK(p.bootToIdle());
    p.resp["AT+COPS?"]=L("+COPS: 1,2,\"001234\",7")+L("OK");
    CHECK(p.m->simService(SimAction::SelectOperator,"001234","7"));
    p.step(500);
    p.feed(L("+SIMCARD: REMOVED"));
    CHECK(p.m->state()==ModemState::NoSim);
    p.resp["AT+COPS?"]=L("+COPS: 0")+L("OK");
    p.resp["AT+CIMI"]=L("005010123456789")+L("OK");
    p.feed(L("+CPIN: READY"));
    p.step(800);
    CHECK(p.order({"AT+COPS=1,2,\"001234\",7","AT+CIMI","AT+CLCC","AT+COPS=0","AT+COPS?",
                   "AT+COPS=3,0","AT+CGDCONT?"}));
    CHECK_EQ(p.sent("AT+COPS=0"),1);
    CHECK_EQ(p.prefix("AT+COPS=1,"),1);
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
}

TEST(cellular_scan_multiline_long_records_urc_and_oversize) {
    ProfileStore db;
    ProfilePhone p(db);
    CHECK(p.bootToIdle());
    std::string first="+COPS: ";
    for (int i=0;i<40;++i) {
        if (i) first+=",";
        first+="(1,\"Carrier\",\"C\",\""+std::to_string(22000+i)+"\",7)";
    }
    const std::string second="+COPS: (2,\"Home\",\"H\",\"00101\",3),,(0-4),(0-2)";
    p.echo=true;
    p.resp["AT+COPS=?"]=L(first)+L("+CEREG: 1")+L(second)+L("OK");
    CHECK(p.m->simService(SimAction::ScanOperators));
    CHECK(!p.m->simService(SimAction::AtCommand,"AT"));
    p.step(1500);
    const auto scan=p.result(12);
    CHECK(scan.flag && scan.text==first+"\n"+second);
    CHECK_EQ(p.m->droppedLines(),0u);
    p.resp["AT+COPS=?"]=L(first)+L(std::string(8193,'A'))+L("OK");
    CHECK(p.m->simService(SimAction::ScanOperators));
    p.step(1500);
    CHECK(!p.result(12).flag);
    CHECK_EQ(p.m->droppedLines(),1u);
    p.feed(L(std::string(513,'A')));
    CHECK_EQ(p.m->droppedLines(),2u); // ordinary parser limits restored
    p.resp["AT+COPS=?"]=L(first+",(1,\"broken\"")+L("OK");
    CHECK(p.m->simService(SimAction::ScanOperators));
    p.step(1500);
    CHECK(!p.result(12).flag);
    CHECK(db.choices.empty());
}

TEST(cellular_detached_scan_handles_62s_without_watchdog_power_cut_or_data_repair) {
    for (bool mux:{false,true}) {
        ProfileStore db;
        ProfilePhone p(db);
        p.cfg.managed_standby=p.cfg.allow_sleep=p.cfg.ri_sleep=true;
        p.cfg.idle_before_sleep_ms=250;
        p.cfg.idle_clcc_ms=3000;
        p.cfg.signal_poll_ms=5000;
        p.clock.t=UINT32_MAX-33000;
        p.m=std::make_unique<Modem>(ModemDeps{p.uart,p.clock,p.board,p.sms,db,p.events,nullptr},p.cfg);
        CHECK(p.bootToIdle());
        if (mux) {
            CHECK(p.m->requestMux());
            p.step(500);
            CHECK(p.m->muxReady());
        }
        bool restoring=false;
        unsigned rechecks=0;
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+COPS=0") restoring=true;
            if (restoring && c=="AT+COPS?") {
                if (!rechecks++) return L("+CME ERROR: 30");
                if (rechecks<=3) return L("+COPS: 2")+L("OK");
            }
            if (p.detached && c=="AT+CREG?") return L("+CREG: 1,0")+L("+CREG: 0")+L("OK");
            if (p.detached && c=="AT+CEREG?") return L("+CEREG: 1,11")+L("+CEREG: 11")+L("OK");
            return base(c);
        };
        p.resp["AT+COPS=?"]="";
        CHECK(p.m->simService(SimAction::ScanOperators));
        p.step(1300);
        CHECK(p.order({"AT+COPS?","AT+CLCC","AT+COPS=2","AT+COPS?","AT+CREG?","AT+CEREG?","AT+CGACT?","AT+COPS=?"}));
        const auto mark=p.uart.cmds.size();
        p.m->setStandby(true,3000,true);
        p.step(35000);
        p.feed(L("+CGEV: ME DETACH")+L("+CREG: 0")+L("+CEREG: 11")+L("*BANDIND: 0,1"));
        p.m->onRingIndicator();
        p.step(27000);
        CHECK_EQ(p.uart.cmds.size(),mark);
        CHECK(p.m->autoNetworkPending() && p.board.rail && !p.m->dtrHigh());
        const std::string row="+COPS: (1,\"GSM\",\"G\",\"00101\",0),(1,\"LTE\",\"L\",\"00101\",7),,(0-4),(0-2)";
        for (char c:L(row)+L("OK")) p.feed(std::string(1,c));
        p.step(6000);
        CHECK(p.result(12).flag && p.result(12).text==row);
        CHECK_EQ(p.sent("AT+COPS=0"),1);
        CHECK_EQ(p.sent("AT+COPS=2"),1);
        CHECK_EQ(p.sent("AT+COPS=?"),1);
        CHECK_EQ(p.prefix("AT+CFUN="),0);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK(p.m->registered() && p.m->state()==ModemState::Idle);
        CHECK(p.tr.find("RAIL OFF")<0 && !p.board.pulses && db.choices.empty());
    }
}

TEST(cellular_scan_disables_and_restores_only_the_previously_enabled_uart_sleep) {
    for (int i=0;i<5;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        p.cfg.managed_standby=p.cfg.allow_sleep=p.cfg.ri_sleep=true;
        p.m=std::make_unique<Modem>(ModemDeps{p.uart,p.clock,p.board,p.sms,db,p.events,nullptr},p.cfg);
        CHECK(p.bootToIdle());
        CHECK(p.m->sleepConfigured());
        if (i==1) p.resp["AT+CSCLK=0"]=L("ERROR");
        if (i==2) p.resp["AT+COPS=?"]=L("ERROR");
        if (i==3) p.resp["AT+CSCLK=1"]=L("ERROR");
        if (i==4) p.resp["AT+COPS=?"]="";
        if (!i || i==3) p.resp["AT+COPS=?"]=L("+COPS: (1,\"A\",\"A\",\"00101\",7)")+L("OK");
        CHECK(p.m->simService(SimAction::ScanOperators));
        p.step(1500);
        if (i==4) {
            CHECK(!p.m->sleepConfigured());
            CHECK(p.m->dialEmergency("112"));
            p.feed(L("OK"));
            p.step(100);
            CHECK_EQ(p.sent("ATD112;"),1);
            CHECK_EQ(p.sent("AT+CSCLK=1"),1);
            p.feed(L("NO CARRIER"));
            p.step(1500);
        }
        CHECK_EQ(p.sent("AT+CSCLK=0"),1);
        CHECK_EQ(p.sent("AT+CSCLK=1"),2);
        CHECK_EQ(p.sent("AT+COPS=?"),i==1 ? 0 : 1);
        if (i!=1) CHECK(p.order({"AT+CSCLK=0","AT+COPS=2","AT+COPS=?","AT+COPS=0","AT+CSCLK=1"}));
        CHECK_EQ(p.m->sleepConfigured(),i!=3);
        CHECK_EQ(p.result(12).flag,i==0 || i==3);
        CHECK(!p.m->dtrHigh() && p.tr.find("RAIL OFF")<0 && !p.board.pulses);
    }
}

TEST(cellular_scan_preserves_rows_after_rejoin_refusal_only_for_the_same_live_session) {
    const std::string row="+COPS: (1,\"A\",\"A\",\"00101\",7)";
    for (int i=0;i<5;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+COPS=0") return L("ERROR");
            return base(c);
        };
        p.resp["AT+COPS=?"]=L(row)+L("OK");
        CHECK(p.m->simService(SimAction::ScanOperators));
        p.step(1500);
        CHECK_EQ(p.sent("AT+COPS=0"),1);
        if (i==1) p.feed(L("+SIMCARD: REMOVED"));
        if (i==2) p.feed(L("UNDER-VOLTAGE WARNNING"));
        if (i==3) p.feed(L("RDY"));
        if (i==4) p.m->powerOff();
        p.step(30000);
        const auto e=p.result(12);
        CHECK_EQ(e.flag,!i);
        CHECK_EQ(e.value,i ? 0 : 1);
        CHECK_EQ(e.text==row,!i);
        CHECK_EQ(p.sent("AT+COPS=?"),1);
        CHECK(db.choices.empty());
    }
}

TEST(cellular_scan_late_finals_cannot_release_rejoin_after_a_lost_probe) {
    for (bool mux:{false,true}) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        if (mux) {
            CHECK(p.m->requestMux());
            p.step(200);
            CHECK(p.m->muxReady());
        }
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (p.detached && (c=="AT+CSQ" || c=="AT+CNMP?")) return "";
            return base(c);
        };
        p.resp["AT+COPS=?"]="";
        CHECK(p.m->simService(SimAction::ScanOperators));
        p.step(66400);
        CHECK_EQ(p.uart.cmds.back(),std::string("AT+CSQ"));
        p.feed(L("+COPS: (1,\"A\",\"A\",\"00101\",7)")+L("OK")+L("+CSQ: bad")+L("OK"));
        p.step(9000);
        CHECK_EQ(p.uart.cmds.back(),std::string("AT+CNMP?"));
        p.feed(L("+CSQ: 31,99")+L("OK"));
        CHECK_EQ(p.sent("AT+COPS=0"),0);
        p.feed(L("+CNMP: 2")+L("OK"));
        p.step(500);
        CHECK_EQ(p.sent("AT+COPS=0"),1);
        CHECK_EQ(p.sent("AT+COPS=?"),1);
        CHECK(p.m->registered() && p.m->state()==ModemState::Idle);
        CHECK(!p.result(12).flag && p.result(12).text=="Timeout");
        CHECK(!p.board.pulses && p.tr.find("RAIL OFF")<0);
    }
}

TEST(cellular_scan_repeated_release_of_both_inputs_starts_a_guarded_warm_recovery) {
    for (int i=0;i<4;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        p.cfg.managed_standby=p.cfg.allow_sleep=p.cfg.ri_sleep=true;
        p.m=std::make_unique<Modem>(ModemDeps{p.uart,p.clock,p.board,p.sms,db,p.events,nullptr},p.cfg);
        CHECK(p.bootToIdle());
        p.resp["AT+COPS=?"]="";
        CHECK(p.m->simService(SimAction::ScanOperators));
        p.step(1300);
        CHECK_EQ(p.sent("AT+COPS=?"),1);
        const auto mark=p.uart.cmds.size();
        p.board.lines_low=true;
        p.step(6200);
        CHECK_EQ(p.uart.cmds.size(),mark);
        if (i==1) p.board.lines_low=false;
        if (i==2) p.feed(L("+CEREG: 11"));
        if (i==3) p.feed("+CO");
        const auto base=p.hook;
        if (!i) p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (!p.board.pulses) return "";
            return base(c);
        };
        p.step(2100);
        if (i) {
            CHECK_EQ(p.uart.cmds.size(),mark);
            p.board.lines_low=false;
            p.feed(i==3 ? "PS: (1,\"A\",\"A\",\"00101\",7)\r\n"+L("OK") :
                         L("+COPS: (1,\"A\",\"A\",\"00101\",7)")+L("OK"));
            p.step(400);
            CHECK(p.result(12).flag && p.m->registered() && !p.board.pulses);
        } else {
            // Repeat a real loss, with no power-down URC or supply alarm.
            p.step(2400);
            CHECK(p.m->error()==ErrorReason::Unresponsive);
            CHECK(p.order({"AT+COPS=?","AT+CSQ","AT+CNMP?"}));
            CHECK_EQ(p.sent("AT+COPS=0"),0);
            p.step(10000);
            CHECK_EQ(p.board.pulses,1);
            CHECK_EQ(p.board.last_pulse_ms,200u);
            CHECK(!p.detached && p.m->registered() && p.m->state()==ModemState::Idle);
            CHECK_EQ(p.sent("AT+COPS=?"),1);
            CHECK(!p.result(12).flag);
        }
        CHECK(p.tr.find("RAIL OFF")<0 && db.choices.empty() && p.prefix("AT+CNMP=")==0);
    }
}

TEST(cellular_recovery_requires_an_explicit_choice_and_verified_mode_on_the_right_sim) {
    for (int i=0;i<7;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        p.mode=i==1 ? 38 : 13;
        if (i==2) p.resp["AT+CGMM"]=L("A7600E")+L("OK");
        if (i==3) p.resp["AT+CPIN?"]=L("+CME ERROR: 10");
        if (i==4) p.persistMode=false;
        if (i==5) p.resp["AT+CLCC"]=L("+CLCC: 1,1,4,0,0")+L("OK");
        CHECK(!p.m->simService(SimAction::RecoverNetwork,"38"));
        p.m->start();
        CHECK(!p.m->simService(SimAction::RecoverNetwork,"13"));
        CHECK(!p.m->simService(SimAction::RecoverNetwork,"38","2"));
        CHECK(p.m->simService(SimAction::RecoverNetwork,"38"));
        CHECK(!p.m->simService(SimAction::RecoverNetwork,"2"));
        if (i==6) p.m->powerOff();
        p.step(6000);
        CHECK_EQ(p.prefix("AT+CNMP="),i==0 || i==4 ? 1 : 0);
        if (!i) CHECK(p.order({"AT+CGMM","AT+CICCID","AT+CIMI","AT+CNMP?","AT+CLCC",
                              "AT+CNMP=38","AT+CNMP?","AT+CMGF?"}));
        CHECK_EQ(p.result(11).flag,i<2);
        CHECK_EQ(db.choices.size(),i<2 ? 1u : 0u);
        if (i<2) CHECK_EQ(p.result(11).value,38);
        unsigned replies=0;
        for (const auto& e:p.events.of(ModemEvent::Type::SimService)) if (e.id==11) ++replies;
        CHECK_EQ(replies,1u);
    }
}

TEST(cellular_recovery_explicit_mode_takes_priority_over_gsm_rollback) {
    for (int i=0;i<4;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        p.mode=13;
        CHECK(p.bootToIdle());
        CHECK(!p.m->simService(SimAction::RecoverNetwork,"2"));
        p.feed(L("+CREG: 0")+L("+CEREG: 0"));
        p.resp["AT+CREG?"]="";
        p.step(3100);
        CHECK_EQ(p.uart.cmds.back(),std::string("AT+CREG?"));
        p.powered=false;
        if (!i) CHECK(p.m->simService(SimAction::RecoverNetwork,"2"));
        p.step(11400);
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        p.powered=true;
        p.needs_pwrkey=true;
        p.resp["AT+CREG?"]=L("+CREG: 1,1")+L("OK");
        if (i==2) {
            // Let the mock track observations of the newly inserted SIM.
            // The core still has the previous request owner's digest.
            db.has=false;
            p.resp["AT+CIMI"]=L("222010123456788")+L("OK");
        }
        if (i) CHECK(p.m->simService(SimAction::RecoverNetwork,i==3 ? "38" : "2"));
        p.step(10000);
        CHECK_EQ(p.sent("AT+CNMP=2"),i<2 ? 1 : 0);
        CHECK_EQ(p.sent("AT+CNMP=38"),i==3 ? 1 : 0);
        CHECK_EQ(db.choices.size(),i==2 ? 0u : 1u);
        CHECK(p.m->registered() && p.m->state()==ModemState::Idle);
        CHECK_EQ(p.result(11).flag,i!=2);
        CHECK_EQ(p.board.pulses,1);
        CHECK(p.tr.find("RAIL OFF")<0);
    }
}

// Drop the command channel on a registration poll. A CREG status of
// "searching" alone is not a lost modem, and must never trigger writes.
static void loseRegistrationChannel(ProfilePhone& p) {
    p.resp["AT+CREG?"]="";
    const int reads=p.sent("AT+CREG?");
    if (p.m->state()==ModemState::Off) p.m->start();
    else p.feed(L("+CREG: 0")+L("+CEREG: 0"));
    for (int i=0;i<200 && p.sent("AT+CREG?")==reads;++i) p.step(100);
    CHECK_EQ(p.sent("AT+CREG?"),reads+1);
    p.powered=false;
    for (int i=0;i<450 && p.m->state()!=ModemState::Error;++i) p.step(100);
    CHECK(p.m->error()==ErrorReason::Unresponsive);
    p.resp["AT+CREG?"]=L("+CREG: 1,1")+L("OK");
    p.powered=true;
    p.needs_pwrkey=true;
}

TEST(gsm_rollback_only_after_loss_and_fresh_gsm_readback_on_the_same_sim) {
    for (int mode:{2,13,38}) {
        ProfileStore db;
        ProfilePhone p(db);
        p.mode=mode;
        CHECK(p.bootToIdle());
        p.resp["AT+CREG?"]=L("+CREG: 1,2")+L("OK");
        p.resp["AT+CEREG?"]=L("+CEREG: 1,11")+L("OK");
        p.feed(L("+CREG: 2")+L("+CEREG: 11"));
        p.step(30000,50);
        CHECK(p.m->state()==ModemState::Registering);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        p.resp["AT+CEREG?"]=L("+CEREG: 1,1")+L("OK");
        p.feed(L("+CREG: 1")+L("+CEREG: 1"));
        p.step(500);
        loseRegistrationChannel(p);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        p.step(40000,50);
        CHECK(p.m->registered() && p.m->state()==ModemState::Idle);
        CHECK_EQ(p.prefix("AT+CNMP="),mode==13 ? 1 : 0);
        CHECK_EQ(p.mode,mode==13 ? 2 : mode);
        if (mode==13) {
            CHECK(p.order({"AT+CREG?","AT","AT","AT+CGMM","AT+CICCID","AT+CIMI",
                           "AT+CNMP?","AT+CLCC","AT+CNMP=2","AT+CNMP?"}));
            CHECK_EQ(db.seen.mode,2);
        } else CHECK(db.choices.empty());
        CHECK_EQ(p.board.pulses,1);
        CHECK(p.tr.find("RAIL OFF")<0 && !p.prefix("AT+CFUN=") && !p.prefix("ATD"));
    }
}

TEST(gsm_rollback_requires_enabled_power_recovery_and_profile_management) {
    for (bool profiles:{false,true}) {
        ProfileStore db;
        ProfilePhone p(db);
        p.mode=13;
        p.cfg.auto_pdp=profiles;
        if (profiles) p.cfg.recovery_pulse_ms=0;
        p.m=std::make_unique<Modem>(ModemDeps{p.uart,p.clock,p.board,p.sms,db,p.events,nullptr},p.cfg);
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (!p.powered) return "";
            return base(c);
        };
        loseRegistrationChannel(p);
        p.step(50000,50);
        CHECK(p.m->registered());
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.mode,13);
        CHECK(db.choices.empty());
    }
}

namespace {
struct TrialStore : ProfileStore {
    std::string saved;
    std::string savedGsm(const SimDigest&) override { return saved; }
    SimDigest receipt;
    bool dcs=false, armed=false, failArm=false, failClear=false;
    unsigned arms=0,clears=0;
    GsmTrial gsmTrial(const SimDigest& owner) override {
        if (!armed) return GsmTrial::None;
        return std::equal(std::begin(receipt.bytes),std::end(receipt.bytes),owner.bytes)
            ? (dcs ? GsmTrial::DcsOwned : GsmTrial::Owned) : GsmTrial::Other;
    }
    bool setGsmTrial(const SimDigest& owner,bool arm) override { return change(owner,arm,false); }
    bool setDcsTrial(const SimDigest& owner,bool arm) override { return change(owner,arm,true); }
    bool change(const SimDigest& owner,bool arm,bool qualified) {
        if (arm) {
            ++arms;
            if (armed || failArm) return false;
            receipt=owner;
            dcs=qualified;
        } else {
            ++clears;
            if (gsmTrial(owner)!=(qualified?GsmTrial::DcsOwned:GsmTrial::Owned) || failClear) return false;
        }
        armed=arm;
        return true;
    }
    void observeProfile(const NetworkProfile& p) override {
        CHECK(p.mode!=13);
        ProfileStore::observeProfile(p);
    }
};
constexpr char testBands[]="0X0000000000000180,0X00000000000800D5,0X0000";
constexpr char testDcs[]  ="0X0000000000000080,0X00000000000800D5,0X0000";
struct DcsPhone:ProfilePhone {
    bool dcs=false,manual=false,direct=false;
    int expectedAct=3;
    DcsPhone(TrialStore& store) : ProfilePhone(store) {
        resp["AT+CGMR"]=L("A011B15A7682M7")+L("OK");
        resp["AT+CNSMOD?"]=L("+CNSMOD: 1,8")+L("OK");
        resp["AT+COPS?"]=L("+COPS: 0,2,\"22201\",7")+L("OK");
        resp["AT+CPSI?"]=L("+CPSI: LTE,Online,222-01,0x0010,321,78,EUTRAN-BAND20,6300,5,0,32,47,39,11")+L("OK");
        const auto base=hook;
        hook=[this,base,&store](const std::string& c)->std::optional<std::string>{
            if (c=="AT+CNBP?") return L(std::string("+CNBP: ")+(dcs?testDcs:testBands))+L("OK");
            if (c.rfind("AT+CNBP=",0)==0) {
                CHECK(store.armed && store.dcs);
                dcs=c.substr(8)==testDcs;
                CHECK(dcs || c.substr(8)==testBands);
                return L("OK");
            }
            if (c.rfind("AT+CGATT=",0)==0) CHECK(false);
            if (c=="AT+COPS=2") {
                CHECK(direct && mode==2 && !dcs && !manual && !detached && store.armed);
                detached=true;
                return L("OK")+L("+CREG: 0")+L("+CEREG: 11");
            }
            if (detached && c=="AT+CGATT?") return L("+CGATT: 0")+L("OK");
            if (c=="AT+COPS=?") {
                CHECK(direct && mode==2 && !dcs && !manual && detached && store.armed);
                return L("+COPS: (1,\"Other\",\"B\",\"00101\",0),(1,\"Home\",\"A\",\"22201\",7),")+
                       L("+CEREG: 0")+L("(1,\"Home\",\"A\",\"22201\",3),,(0-4),(0-2)")+L("OK");
            }
            if (mode==13 && dcs && !manual) {
                if (c=="AT+COPS?") return L("+CME ERROR: 30");
                if (c=="AT+CREG?") return L("+CREG: 1,0")+L("OK");
                if (c=="AT+CEREG?") return L("+CEREG: 1,0")+L("OK");
                if (c=="AT+CGATT?") return L("+CGATT: 0")+L("OK");
                if (c=="AT+CGACT?") return L("+CGACT: 1,0")+L("+CGACT: 8,0")+L("OK");
            }
            if (c.rfind("AT+COPS=1,",0)==0) {
                CHECK(c==(direct && expectedAct==3 ? "AT+COPS=1,2,\"22201\",3" : "AT+COPS=1,2,\"22201\",0"));
                CHECK(store.armed && store.dcs);
                if (direct) CHECK(detached && mode==2 && !dcs && sent("AT+COPS=?")==1 && !sent("AT+COPS=0"));
                else CHECK(!detached && mode==13 && dcs);
                detached=false; manual=true;
                return L("OK")+L("+CEREG: 0")+L("+CREG: 1")+L("+CNSMOD: 3");
            }
            if (c=="AT+COPS=0") {
                manual=detached=false;
                return L("OK")+L("+CREG: 1")+L("+CEREG: 1");
            }
            if (manual && c=="AT+COPS?") return L("+COPS: 1,2,\"22201\",0")+L("OK");
            if (manual && c=="AT+CPSI?") return L(direct ? "+CPSI: GSM,Online,222-01,0x0123,1,42,37,0,5" :
                                                         "+CPSI: GSM,Online,222-01,0x0123,1,612,37,0,5")+L("OK");
            if (manual && c=="AT+CEREG?") return L("+CEREG: 1,0")+L("OK");
            if (manual && c=="AT+CNSMOD?") return L("+CNSMOD: 1,3")+L("OK");
            return base(c);
        };
    }
};
}

TEST(gsm_trial_manual_home_selects_before_rejoin_without_changing_preferences) {
    for (bool mux:{false,true}) {
        TrialStore db;
        db.saved=mux ? "00101" : "22201";
        DcsPhone p(db);
        p.direct=true;
        p.resp["AT+CGREG?"]=L("+CGREG: 1,1")+L("OK");
        CHECK(p.bootToIdle());
        if (mux) {
            CHECK(p.m->requestMux());
            p.step(500);
            CHECK(p.m->muxReady());
        }
        CHECK(ModemRegression{*p.m}.trialGsm(true) && !ModemRegression{*p.m}.trialGsm());
        p.step(3000);
        CHECK(p.result(11).flag && p.result(11).value==2 && p.mode==2);
        CHECK(p.manual && !p.dcs && db.armed && db.dcs && db.clears==0);
        CHECK_EQ(ModemRegression{*p.m}.trialGsmFlags(),0x107u+(mux ? 16u : 8u)+128+512+1024+2048+8192+16384+32768+2097152+
                                      (7u<<22)+(7u<<25)+(1u<<31));
        CHECK(p.order({"AT+CNMP?","AT+CNBP?","AT+COPS?","AT+CPSI?","AT+CLCC","AT+COPS=2","AT+COPS?",
                       "AT+CREG?","AT+CEREG?","AT+CGATT?","AT+CGACT?","AT+CLCC","AT+COPS=?","AT+CLCC","AT+COPS=1,2,\"22201\",3",
                       "AT+COPS=3,2","AT+COPS?","AT+CPSI?","AT+CNMP?","AT+CNBP?","AT+COPS=3,0","AT+CGREG?"}));
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(2500);
        CHECK(!db.armed && !p.manual && !p.dcs && p.mode==2 && p.result(11).flag);
        CHECK_EQ(db.clears,1u);
        CHECK_EQ(p.sent("AT+COPS=0"),1);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.prefix("AT+CNBP="),0);
        CHECK_EQ(p.sent("AT+COPS=2"),1);
        CHECK_EQ(p.sent("AT+CGATT?"),1);
        CHECK_EQ(p.prefix("AT+CGATT="),0);
        CHECK_EQ(p.sent("AT+COPS=?"),1);
    }
}

TEST(gsm_trial_scan_uses_first_available_home_access_and_never_reattaches_between_steps) {
    enum Case { GsmFirst, EgprsFirst, ForbiddenDuplicate, LongReport, NoHome, CurrentOnly,
                UnknownOnly, MissingAct, ForbiddenOnly, OtherOperator, Truncated, Oversize,
                Rejected, LateService, NoNameUntilRejoin };
    const std::string gsm="(1,\"Home\",\"A\",\"22201\",0)";
    const std::string edge="(1,\"Home\",\"A\",\"22201\",3)";
    const std::string forbidden="(3,\"Home\",\"A\",\"22201\",0)";
    for (auto s:{GsmFirst,EgprsFirst,ForbiddenDuplicate,LongReport,NoHome,CurrentOnly,
                 UnknownOnly,MissingAct,ForbiddenOnly,OtherOperator,Truncated,Oversize,
                 Rejected,LateService,NoNameUntilRejoin}) {
        TrialStore db;
        DcsPhone p(db);
        p.direct=true;
        p.expectedAct=s==GsmFirst || s==LongReport ? 0 : 3;
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (s==NoNameUntilRejoin && p.detached && c=="AT+COPS=3,0") return L("+CME ERROR: 30");
            if (c!="AT+COPS=?") return base(c);
            CHECK(db.armed && p.detached && p.mode==2 && !p.dcs && !p.manual);
            std::string list="+COPS: (1,\"Home\",\"A\",\"22201\",7),";
            switch(s) {
                case GsmFirst: list+=gsm+","+edge; break;
                case EgprsFirst: list+=edge+","+gsm; break;
                case ForbiddenDuplicate: list+=gsm+","+forbidden+","+edge; break;
                case LongReport:
                    for (int i=0;i<50;++i) list+="(1,\"Long Name\",\"XYZ\",\""+std::to_string(30000+i)+"\",3),";
                    list+=gsm; break;
                case NoHome: case NoNameUntilRejoin: list+="(1,\"Home\",\"A\",\"22201\",7)"; break;
                case CurrentOnly: list+="(2,\"Home\",\"A\",\"22201\",0)"; break;
                case UnknownOnly: list+="(0,\"Home\",\"A\",\"22201\",3)"; break;
                case MissingAct: list+="(1,\"Home\",\"A\",\"22201\")"; break;
                case ForbiddenOnly: list+=gsm+","+forbidden; break;
                case OtherOperator: list+="(1,\"Home\",\"A\",\"222010\",0)"; break;
                case Truncated: return L(list+gsm+",(1,\"Tail\"")+L("OK");
                case Oversize: return L(list+gsm+","+std::string(8192,'x'))+L("OK");
                case Rejected: return L(list+gsm)+L("+CME ERROR: 30");
                case LateService: return L(list+gsm)+L("+CREG: 1")+L("OK");
            }
            return L(list+",,(0-4),(0-2)")+L("OK");
        };
        CHECK(ModemRegression{*p.m}.trialGsm(true));
        p.step(5000);
        const auto flags=ModemRegression{*p.m}.trialGsmFlags();
        const bool eligible=s==GsmFirst || s==EgprsFirst || s==ForbiddenDuplicate || s==LongReport;
        const bool valid=s!=Truncated && s!=Oversize && s!=Rejected;
        CHECK_EQ(p.result(11).flag,eligible);
        CHECK_EQ(flags&3u,3u);
        CHECK_EQ(bool(flags&4u),valid);
        CHECK_EQ(bool(flags&64u),valid && !eligible && s!=LateService);
        CHECK_EQ(bool(flags&256u),eligible && p.expectedAct==3);
        CHECK_EQ(ModemRegression{*p.m}.trialCme(),s==Rejected ? 30 : -1);
        CHECK_EQ(p.sent("AT+COPS=2"),1);
        CHECK_EQ(p.sent("AT+COPS=?"),1);
        CHECK_EQ(p.prefix("AT+COPS=1,"),int(eligible));
        CHECK_EQ(p.sent("AT+COPS=0"),0);
        CHECK(db.armed && p.mode==2 && !p.dcs && db.choices.empty());
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(7000);
        CHECK(!db.armed && p.result(11).flag && !p.manual && !p.detached);
        CHECK_EQ(p.sent("AT+COPS=0"),1);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.prefix("AT+CNBP="),0);
        CHECK_EQ(p.prefix("AT+CGATT="),0);
        if (s==NoNameUntilRejoin) CHECK(p.order({"AT+COPS=3,0","AT+COPS=0","AT+COPS=3,0","AT+COPS?"}));
    }
}

TEST(gsm_trial_scan_failure_or_cancel_keeps_receipt_and_cannot_select_from_late_rows) {
    enum Case { Refused, Unverified, Attached, Context, SearchPending, Cancel, Timeout };
    for (auto s:{Refused,Unverified,Attached,Context,SearchPending,Cancel,Timeout}) {
        TrialStore db;
        DcsPhone p(db);
        p.direct=true;
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (s==Refused && c=="AT+COPS=2") return L("+CME ERROR: 30");
            if (p.detached) {
                if (s==Unverified && c=="AT+COPS?") return L("+COPS: 0")+L("OK");
                if (s==Attached && c=="AT+CGATT?") return L("+CGATT: 1")+L("OK");
                if (s==Context && c=="AT+CGACT?") return L("+CGACT: 8,1")+L("OK");
                if (s==SearchPending && c=="AT+CREG?") return L("+CREG: 1,2")+L("OK");
                if (c=="AT+COPS=?") return "";
            }
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm(true));
        p.step(9500);
        if (s==Cancel || s==Timeout) {
            CHECK_EQ(p.sent("AT+COPS=?"),1);
            if (s==Cancel) ModemRegression{*p.m}.cancelTrialGsm();
            else p.step(60000,50);
            p.feed(L("+COPS: (1,\"Home\",\"A\",\"22201\",3)")+L("OK"));
            p.step(500);
        }
        CHECK(db.armed && !p.result(11).flag);
        CHECK_EQ(p.prefix("AT+COPS=1,"),0);
        CHECK_EQ(p.sent("AT+COPS=?"),int(s==Cancel || s==Timeout));
        CHECK_EQ(ModemRegression{*p.m}.trialGsmFlags()&(4u|64u|256u),0u);
        p.hook=base;
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(7000);
        CHECK(!db.armed && !p.manual && !p.detached && p.result(11).flag);
        CHECK_EQ(p.sent("AT+COPS=0"),int(s!=Refused));
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.prefix("AT+CNBP="),0);
    }
}

TEST(gsm_trial_unquoted_numeric_operator_must_match_cell_and_access_technology) {
    enum Case { Valid, AlphaFormat, TooShort, TooLong, BadCharacter, WrongAct, WrongPlmn };
    for (auto s:{Valid,AlphaFormat,TooShort,TooLong,BadCharacter,WrongAct,WrongPlmn}) {
        TrialStore db;
        DcsPhone p(db);
        p.direct=true;
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+COPS?" && !p.detached) {
                if (!p.manual) return L("+COPS: 0,2,22201,7")+L("OK");
                if (s==AlphaFormat) return L("+COPS: 1,0,22201,0")+L("OK");
                if (s==TooShort) return L("+COPS: 1,2,2201,0")+L("OK");
                if (s==TooLong) return L("+COPS: 1,2,2220100,0")+L("OK");
                if (s==BadCharacter) return L("+COPS: 1,2,222A1,0")+L("OK");
                if (s==WrongAct) return L("+COPS: 1,2,22201,7")+L("OK");
                if (s==WrongPlmn) return L("+COPS: 1,2,222010,0")+L("OK");
                return L("+COPS: 1,2,22201,3")+L("OK");
            }
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm(true));
        p.step(29500);
        CHECK(db.armed && p.manual);
        CHECK_EQ(p.result(11).flag,s==Valid);
        CHECK_EQ((ModemRegression{*p.m}.trialGsmFlags()&(1u<<23))!=0,s==Valid);
        p.hook=base;
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(2300);
        CHECK(!db.armed && !p.manual && p.result(11).flag);
    }
}

TEST(gsm_trial_direct_operator_accepts_slow_selection_without_power_cycle_or_reset) {
    TrialStore db;
    DcsPhone p(db);
    p.direct=true;
    CHECK(p.bootToIdle());
    const auto base=p.hook;
    p.hook=[&](const std::string& c)->std::optional<std::string>{
        if (c=="AT+COPS=1,2,\"22201\",3") return "";
        return base(c);
    };
    CHECK(ModemRegression{*p.m}.trialGsm(true));
    p.step(3000);
    CHECK_EQ(p.prefix("AT+COPS=1,"),1);
    const auto commands=p.uart.cmds.size();
    p.step(111000,50);
    CHECK_EQ(p.uart.cmds.size(),commands);
    CHECK(p.board.rail && db.armed && !p.manual && p.mode==2);
    p.detached=false; p.manual=true;
    p.feed(L("OK")+L("+CEREG: 0")+L("+CREG: 1")+L("+CNSMOD: 2"));
    p.step(1200);
    CHECK(db.armed && p.result(11).flag && p.result(11).value==2);
    CHECK((ModemRegression{*p.m}.trialGsmFlags()&(1u<<23))!=0);
    CHECK(p.m->simService(SimAction::RadioMode,"2"));
    p.step(2200);
    CHECK(!db.armed && !p.manual && p.result(11).flag);
    CHECK_EQ(p.prefix("AT+CNMP="),0);
    CHECK_EQ(p.prefix("AT+CNBP="),0);
    CHECK_EQ(p.prefix("AT+CFUN="),0);
}

TEST(gsm_trial_packet_home_is_optional_for_voice_and_must_be_solicited) {
    enum Case { Home, WithArea, Roaming, NoPacket, Unsolicited, Multiple, Error, Timeout };
    for (bool direct:{false,true}) for (auto s:{Home,WithArea,Roaming,NoPacket,Unsolicited,Multiple,Error,Timeout}) {
        TrialStore db;
        DcsPhone p(db);
        p.direct=direct;
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+CGREG?") {
                if (s==Timeout) return "";
                if (s==Error) return L("ERROR");
                if (s==Multiple) return L("+CGREG: 1,1")+L("+CGREG: 1,5")+L("OK");
                if (s==Unsolicited) return L("+CGREG: 1")+L("OK");
                if (s==Roaming) return L("+CGREG: 1,5")+L("OK");
                if (s==NoPacket) return L("+CGREG: 1,0")+L("OK");
                if (s==WithArea) return L("+CGREG: 2,1,\"0012\",\"2345\"")+L("OK");
                return L("+CGREG: 0,1")+L("OK");
            }
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm(direct));
        p.step(16500);
        CHECK(db.armed && p.result(11).flag && p.result(11).value==(direct ? 2 : 13));
        CHECK_EQ((ModemRegression{*p.m}.trialGsmFlags()&(1u<<24))!=0,s==Home || s==WithArea);
        CHECK_EQ((ModemRegression{*p.m}.trialGsmFlags()&(1u<<23))!=0,direct);
        const auto count=p.sent("AT+CGREG?");
        CHECK_EQ(count,s==Roaming || s==Multiple ? 1 : direct && s!=Timeout ? 3 : 2);
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(10000);
        CHECK(!db.armed && !p.manual && !p.dcs && p.mode==2 && p.result(11).flag);
        CHECK_EQ(p.sent("AT+CGREG?"),count);
        CHECK(!(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24)));
    }
}

TEST(gsm_packet_probe_accepts_verified_cell_before_optional_cnsmod) {
    TrialStore db;
    DcsPhone p(db);
    p.direct=true;
    p.resp["AT+CGREG?"]=L("+CGREG: 1,1")+L("OK");
    CHECK(p.bootToIdle());
    const auto base=p.hook;
    p.hook=[&](const std::string& c)->std::optional<std::string>{
        auto reply=base(c);
        if (c.rfind("AT+COPS=1,",0)==0) return L("OK")+L("+CEREG: 0")+L("+CREG: 1");
        return reply;
    };
    CHECK(ModemRegression{*p.m}.trialGsm(true));
    p.step(3500);
    CHECK(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24));
    CHECK_EQ(p.sent("AT+CGREG?"),1);
}

TEST(gsm_packet_probe_joins_late_only_after_an_independent_home_cell_refresh) {
    for (bool direct:{false,true}) for (bool mux:{false,true}) {
        TrialStore db;
        DcsPhone p(db);
        p.direct=direct;
        p.clock.t=UINT32_MAX-25000;
        CHECK(p.bootToIdle());
        p.step(15000);
        CHECK_EQ(p.sent("AT+CGREG?"),0);
        if (mux) {
            CHECK(p.m->requestMux());
            p.step(500);
            CHECK(p.m->muxReady());
        }
        std::vector<uint32_t> reads;
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+CGREG?") {
                reads.push_back(p.clock.t);
                return L(reads.size()==1 ? "+CGREG: 1,2" : "+CGREG: 1,1")+L("OK");
            }
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm(direct));
        p.step(7300);
        CHECK(p.result(11).flag && db.armed && p.manual);
        CHECK(!(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24)));
        CHECK_EQ(reads.size(),1u);
        if (mux) CHECK(p.m->holdAwake(true));
        p.step(6500);
        CHECK(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24));
        CHECK(p.order({"AT+CGREG?","AT+CPSI?","AT+CGREG?"}));
        p.step(27000);
        CHECK(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24));
        CHECK(reads.size()>=5 && reads.size()<=7);
        for (size_t j=1;j<reads.size();++j) CHECK(reads[j]-reads[j-1]>=6000u);
        if (mux) p.m->holdAwake(false);
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        CHECK(!(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24)));
        const auto before=reads.size();
        p.step(42000,50);
        CHECK_EQ(reads.size(),before);
        CHECK(!db.armed && p.result(11).flag);
    }
}

TEST(gsm_packet_probe_revokes_roaming_changed_network_and_lost_identity_even_with_late_ok) {
    for (const auto& event:{"+CGREG: 5","+CGREG: 2,5,\"0001\",\"0034\"","+CREG: 5","+CREG: 0",
             "+CEREG: 1","+CNSMOD: 8","+COPS: 1,2,\"22202\",0","+CPSI: GSM,Online,222-02,0x0001,1,527,37,0,5",
             "+SIMCARD: REMOVED"}) {
        TrialStore db;
        DcsPhone p(db);
        p.direct=true;
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+CGREG?") return L("+CGREG: 1,1")+(p.sent(c)==2 ? "" : L("OK"));
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm(true));
        p.step(3500);
        CHECK(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24));
        p.step(5200);
        CHECK_EQ(p.sent("AT+CGREG?"),2);
        p.feed(L(event));
        CHECK(!(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24)));
        p.feed(L("OK"));
        p.step(16000);
        CHECK(!(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24)));
        CHECK_EQ(p.sent("AT+CGREG?"),2);
    }
}

TEST(gsm_packet_probe_grant_expires_while_busy_and_stops_after_measurement) {
    TrialStore db;
    DcsPhone p(db);
    p.direct=true;
    p.resp["AT+CGREG?"]=L("+CGREG: 1,1")+L("OK");
    CHECK(p.bootToIdle() && ModemRegression{*p.m}.trialGsm(true));
    p.step(5000);
    CHECK(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24));
    p.clock.t+=12001u; // No opportunity to tick in the interval.
    CHECK(!(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24)));
    p.step(300);
    CHECK(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24));
    p.step(170000,50);
    CHECK(!(ModemRegression{*p.m}.trialGsmFlags()&(1u<<24)));
    const auto count=p.sent("AT+CGREG?");
    p.step(60000,50);
    CHECK_EQ(p.sent("AT+CGREG?"),count);
    CHECK_EQ(p.prefix("AT+CGATT="),0);
    CHECK_EQ(p.prefix("AT+CNMP="),0);
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
}

TEST(gsm_trial_manual_cancel_and_reset_never_rerun_selection) {
    for (bool cancel:{false,true}) {
        TrialStore db;
        DcsPhone p(db);
        p.direct=true;
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+COPS=1,2,\"22201\",3") return "";
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm(true));
        p.step(3000);
        CHECK(db.armed && p.mode==2 && !p.dcs);
        if (cancel) {
            ModemRegression{*p.m}.cancelTrialGsm();
            p.detached=false; p.manual=true;
            p.feed(L("OK"));
            p.step(650);
            CHECK(!p.result(11).flag && db.armed);
            CHECK(p.m->simService(SimAction::RadioMode,"2"));
            p.step(2300);
            CHECK(!db.armed && !p.manual && p.result(11).flag);
            CHECK_EQ(p.prefix("AT+COPS=1,"),1);
            CHECK_EQ(p.prefix("AT+CNMP="),0);
            CHECK_EQ(p.prefix("AT+CNBP="),0);
        } else {
            DcsPhone q(db);
            q.manual=true;
            CHECK(q.bootToIdle());
            CHECK(!db.armed && !q.manual && !q.dcs && q.mode==2 && db.clears==1);
            CHECK_EQ(q.sent("AT+COPS=0"),1);
            CHECK_EQ(q.prefix("AT+COPS=1,"),0);
            CHECK_EQ(q.prefix("AT+CNMP="),0);
            CHECK_EQ(q.prefix("AT+CNBP="),0);
        }
    }
}

TEST(gsm_trial_roundtrip_is_one_shot_and_never_a_profile_change) {
    for (bool mux:{false,true}) {
        TrialStore db;
        DcsPhone p(db);
        CHECK(!ModemRegression{*p.m}.trialGsm() && p.bootToIdle());
        if (mux) {
            CHECK(p.m->requestMux());
            p.step(6500);
            CHECK(p.m->muxReady());
        }
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+CNMP=13" || c=="AT+CNMP=2" || c=="AT+CGATT=0" || c=="AT+CGATT=1") CHECK(db.armed);
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm() && !ModemRegression{*p.m}.trialGsm());
        p.step(6500);
        CHECK(db.armed && p.mode==13 && p.result(11).flag && p.result(11).value==13);
        CHECK(p.packet && (ModemRegression{*p.m}.trialGsmFlags()&56u)==24u);
        CHECK_EQ(ModemRegression{*p.m}.trialGsmFlags(),24u+1024+2048+4096+8192+16384+32768+65536+2097152+
                                      (7u<<25)+(1u<<31));
        CHECK(p.manual && p.dcs);
        CHECK(!ModemRegression{*p.m}.trialGsm() && !p.m->simService(SimAction::RadioMode,"38"));
        CHECK(p.m->simService(SimAction::Info));
        p.step(6500);
        CHECK(db.seen.mode==2 && db.choices.empty() && !db.incomplete);
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(6500);
        CHECK(!db.armed && db.arms==1 && db.clears==1 && db.choices.empty());
        CHECK(p.mode==2 && p.result(11).flag && p.result(11).value==2);
        CHECK_EQ(p.sent("AT+CNMP=13"),1);
        CHECK_EQ(p.sent("AT+CNMP=2"),1);
        CHECK(p.packet && (ModemRegression{*p.m}.trialGsmFlags()&56u)==56u);
        CHECK_EQ(ModemRegression{*p.m}.trialGsmFlags()&(131072+262144),131072u+262144u);
        CHECK(!p.manual && !p.dcs);
        CHECK_EQ(p.sent("AT+CGATT?"),1);
        CHECK_EQ(p.prefix("AT+CGATT="),0);
        CHECK(p.order({"AT+CNMP?","AT+CLCC","AT+CNMP=13","AT+CNMP?",
                       "AT+CLCC","AT+CNMP=2","AT+CNMP?"}));
    }
}

TEST(gsm_trial_dcs_accepts_home_cell_id_with_alpha_operator_without_cached_numeric_plmn) {
    TrialStore db;
    DcsPhone p(db);
    p.resp["AT+COPS?"]=L("+COPS: 0,0,\"Sample Network\",7")+L("OK");
    CHECK(p.bootToIdle() && ModemRegression{*p.m}.trialGsm());
    p.step(7200);
    CHECK(db.armed && p.manual && p.dcs && p.result(11).flag);
    CHECK(p.order({"AT+CNBP?","AT+COPS?","AT+CPSI?","AT+CLCC","AT+CNBP="+std::string(testDcs),
                   "AT+CNBP?","AT+CLCC","AT+CNMP=13","AT+CNMP?","AT+CNBP?","AT+CLCC",
                   "AT+CREG?","AT+CEREG?","AT+CGATT?","AT+CGACT?","AT+CLCC","AT+COPS=1,2,\"22201\",0",
                   "AT+COPS=3,2","AT+COPS?","AT+CPSI?","AT+CNMP?","AT+CNBP?","AT+COPS=3,0"}));
    CHECK(p.m->simService(SimAction::RadioMode,"2"));
    p.step(6500);
    CHECK(p.order({"AT+CNMP=2","AT+CNMP?","AT+COPS=3,0","AT+COPS?","AT+CLCC","AT+COPS=0",
                   "AT+COPS?","AT+CNBP?","AT+CLCC","AT+CNBP="+std::string(testBands),
                   "AT+CNBP?","AT+CNMP?","AT+COPS?"}));
    CHECK(!db.armed && !p.manual && !p.dcs && p.mode==2 && p.result(11).flag);
    CHECK_EQ(p.sent("AT+COPS=?"),0);
}

TEST(gsm_trial_dcs_unqualified_identity_or_band_mask_cannot_change_modem_settings) {
    enum Case { UnexpectedBands, DuplicateBands, Manual, Malformed, Foreign, Roaming, NoCell, NoLte, Lost };
    for (auto s:{UnexpectedBands,DuplicateBands,Manual,Malformed,Foreign,Roaming,NoCell,NoLte,Lost}) {
        TrialStore db;
        DcsPhone p(db);
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (s==UnexpectedBands && c=="AT+CNBP?") return L(std::string("+CNBP: ")+testDcs)+L("OK");
            if (s==DuplicateBands && c=="AT+CNBP?") {
                const auto row=L(std::string("+CNBP: ")+testBands);
                return row+row+L("OK");
            }
            if (s==Manual && c=="AT+COPS?") return L("+COPS: 1,2,\"22201\",7")+L("OK");
            if (s==Malformed && c=="AT+COPS?") return L("+COPS: 0,2,\"22A01\",7")+L("OK");
            if (s==Foreign && c=="AT+COPS?") return L("+COPS: 0,2,\"22202\",7")+L("OK");
            if (s==NoLte && c=="AT+COPS?") return L("+COPS: 0,2,\"22201\",0")+L("OK");
            if (s==Roaming && c=="AT+COPS?") return L("+CREG: 5")+L("+COPS: 0,2,\"22201\",7")+L("OK");
            if (s==NoCell && c=="AT+CPSI?") return L("+CPSI: LTE,Online")+L("OK");
            if (s==Lost && c=="AT+CPSI?") return L("+CPSI: NO SERVICE, Low Power Mode")+L("OK");
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm());
        p.step(500);
        CHECK(!p.result(11).flag && !db.armed && !db.arms && db.choices.empty());
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.prefix("AT+CNBP="),0);
        CHECK_EQ(p.sent("AT+COPS=2"),0);
        CHECK_EQ(p.prefix("AT+COPS=1,"),0);
    }
}

TEST(gsm_trial_dcs_cancel_at_band_and_no_service_barriers_leaves_verified_recovery) {
    for (bool switched:{false,true}) {
        TrialStore db;
        DcsPhone p(db);
        CHECK(p.bootToIdle() && ModemRegression{*p.m}.trialGsm());
        p.step(switched ? 4900 : 400);
        CHECK(db.armed && p.dcs && !p.detached && p.mode==(switched ? 13 : 2));
        ModemRegression{*p.m}.cancelTrialGsm();
        p.step(500);
        CHECK(!p.result(11).flag && (ModemRegression{*p.m}.trialGsmFlags()&524288u));
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        ModemRegression{*p.m}.cancelTrialGsm();
        p.step(6800);
        CHECK(!db.armed && !p.manual && !p.dcs && p.mode==2 && p.result(11).flag);
        CHECK_EQ(p.sent("AT+CNMP=13"),int(switched));
        CHECK_EQ(p.prefix("AT+COPS=1,"),0);
        CHECK_EQ(p.sent("AT+COPS=0"),0);
        CHECK_EQ(db.clears,1u);
    }
}

TEST(gsm_trial_dcs_cannot_continue_on_sim_removal_or_restore_to_other_sim) {
    TrialStore db;
    DcsPhone p(db);
    CHECK(p.bootToIdle() && ModemRegression{*p.m}.trialGsm());
    p.step(500);
    CHECK(db.armed && p.dcs);
    p.feed(L("+SIMCARD: REMOVED"));
    CHECK(p.m->state()==ModemState::NoSim);
    // Let the fake profile store bind subsequent observations to the new
    // SIM while retaining the independent one-shot receipt for the first.
    db.has=false;
    p.resp["AT+CIMI"]=L("005010123456789")+L("OK");
    p.feed(L("+CPIN: READY"));
    p.step(7500);
    CHECK(db.has && db.gsmTrial(db.d)==GsmTrial::Other);
    CHECK(db.armed && p.dcs && !db.clears && !p.m->simService(SimAction::RadioMode,"2"));
    CHECK_EQ(p.prefix("AT+CNMP="),0);
    CHECK_EQ(p.prefix("AT+CNBP="),1);
    CHECK_EQ(p.sent("AT+COPS=2"),0);
    CHECK_EQ(p.prefix("AT+COPS=1,"),0);
}

TEST(gsm_trial_dcs_requires_inactive_contexts_home_gsm_and_dcs_channel) {
    enum Case { StillAttached, ContextActive, SelectionRefused, OtherCell, WrongBand, StillLte };
    for (auto s:{StillAttached,ContextActive,SelectionRefused,OtherCell,WrongBand,StillLte}) {
        TrialStore db;
        DcsPhone p(db);
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (s==StillAttached && c=="AT+CGATT?") return L("+CGATT: 1")+L("OK");
            if (s==ContextActive && c=="AT+CGACT?") return L("+CGACT: 1,1")+L("OK");
            if (s==SelectionRefused && c=="AT+COPS=1,2,\"22201\",0") return L("+CME ERROR: 30");
            if (s==OtherCell && p.manual && c=="AT+CPSI?")
                return L("+CPSI: GSM,Online,222-02,0x0123,1,612,37,0,5")+L("OK");
            if (s==WrongBand && p.manual && c=="AT+CPSI?")
                return L("+CPSI: GSM,Online,222-01,0x0123,1,23,37,0,5")+L("OK");
            if (s==StillLte && p.manual && c=="AT+COPS?")
                return L("+COPS: 1,2,\"22201\",7")+L("OK");
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm());
        p.step(34000);
        CHECK(db.armed && p.dcs && !p.result(11).flag);
        CHECK((ModemRegression{*p.m}.trialGsmFlags()&(524288u|65536u))==524288u);
        CHECK_EQ(p.prefix("AT+COPS=1,"),s==StillAttached || s==ContextActive ? 0 : 1);
        const auto flags=ModemRegression{*p.m}.trialGsmFlags();
        CHECK_EQ(bool(flags&(1u<<28)),s==SelectionRefused);
        CHECK_EQ(bool(flags&(1u<<30)),s==OtherCell || s==WrongBand || s==StillLte);
        CHECK_EQ(bool(flags&(1u<<31)),s==OtherCell || s==WrongBand || s==StillLte);
        p.hook=base;
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(6800);
        CHECK(!db.armed && !p.manual && !p.detached && !p.dcs && p.mode==2 && p.result(11).flag);
        CHECK_EQ(p.sent("AT+CGATT?"),1);
        CHECK_EQ(p.prefix("AT+CGATT="),0);
        CHECK_EQ(p.sent("AT+COPS=?"),0);
    }
}

TEST(gsm_trial_dcs_only_selects_with_fresh_proof_of_no_search_and_no_data) {
    enum Case { Eps11, CsSearch, EpsSearch, CsHome, EpsHome, CsUnknown, Missing, Ambiguous,
                MalformedPdp, LateCs, LateSearch, LineBusy };
    for (auto s:{Eps11,CsSearch,EpsSearch,CsHome,EpsHome,CsUnknown,Missing,Ambiguous,
                 MalformedPdp,LateCs,LateSearch,LineBusy}) {
        TrialStore db;
        DcsPhone p(db);
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (p.mode==13 && !p.manual) {
                if (s==Eps11 && c=="AT+CEREG?") return L("+CEREG: 1,11")+L("OK");
                if (s==CsSearch && c=="AT+CREG?") return L("+CREG: 1,2")+L("OK");
                if (s==EpsSearch && c=="AT+CEREG?") return L("+CEREG: 1,2")+L("OK");
                if (s==CsHome && c=="AT+CREG?") return L("+CREG: 1,1")+L("OK");
                if (s==EpsHome && c=="AT+CEREG?") return L("+CEREG: 1,1")+L("OK");
                if (s==CsUnknown && c=="AT+CREG?") return L("+CREG: 1,4")+L("OK");
                if (s==Missing && c=="AT+CGATT?") return L("OK");
                if (s==Ambiguous && c=="AT+CGATT?") return L("+CGATT: 1")+L("+CGATT: 0")+L("OK");
                if (s==MalformedPdp && c=="AT+CGACT?") return L("+CGACT: 1,0")+L("+CGACT: 8,?")+L("OK");
                if (s==LateCs && c=="AT+CGACT?") return L("+CREG: 1")+L("+CGACT: 1,0")+L("OK");
                if (p.sent("AT+CGACT?") && c=="AT+CLCC") {
                    if (s==LateSearch) return L("+CEREG: 2")+L("OK");
                    if (s==LineBusy) return L("+CLCC: 1,0,0,0,0")+L("OK");
                }
            }
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm());
        p.step(7100);
        CHECK_EQ(p.result(11).flag,s==Eps11);
        CHECK_EQ(p.prefix("AT+COPS=1,"),s==Eps11 ? 1 : 0);
        CHECK_EQ(p.sent("AT+COPS=2"),0);
        CHECK_EQ(p.prefix("AT+CGATT="),0);
        CHECK_EQ(ModemRegression{*p.m}.trialCme(),-1);
        const auto f=ModemRegression{*p.m}.trialGsmFlags();
        CHECK_EQ(bool(f&(1u<<25)),s!=CsSearch && s!=CsHome && s!=CsUnknown);
        CHECK_EQ(bool(f&(1u<<26)),s!=CsSearch && s!=CsHome && s!=CsUnknown && s!=EpsSearch && s!=EpsHome);
        CHECK_EQ(bool(f&(1u<<27)),s==Eps11 || s==MalformedPdp || s==LateCs || s==LateSearch || s==LineBusy);
        p.hook=base;
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(7000);
        CHECK(!db.armed && !p.manual && !p.dcs && p.mode==2 && p.result(11).flag);
    }
}

TEST(gsm_trial_selection_deadline_and_failure_detail_are_independent_for_each_trial) {
    enum Case { Delayed, Silent, Rejected, FailedRead, NoService };
    for (bool direct:{false,true}) for (auto s:{Delayed,Silent,Rejected,FailedRead,NoService}) {
        TrialStore db;
        DcsPhone p(db);
        p.direct=direct;
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        const auto command=direct ? "AT+COPS=1,2,\"22201\",3" : "AT+COPS=1,2,\"22201\",0";
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c==command) {
                if (s==Delayed || s==Silent) return "";
                if (s==Rejected) return L("+CME ERROR: 32");
            }
            if (p.manual && c=="AT+COPS?") {
                if (s==FailedRead) return L("+CME ERROR: 31");
                if (s==NoService) return L("+CME ERROR: 30");
            }
            return base(c);
        };
        CHECK(ModemRegression{*p.m}.trialGsm(direct));
        p.step(direct ? 3000 : 6500);
        CHECK_EQ(p.sent(command),1);
        if (s==Delayed || s==Silent) {
            const auto sent=p.uart.cmds.size();
            p.step(117000,50);
            CHECK_EQ(p.uart.cmds.size(),sent);
            if (s==Delayed) {
                p.detached=false; p.manual=true;
                p.feed(L("OK")+L("+CEREG: 0")+L("+CREG: 1")+L("+CNSMOD: 2"));
            }
        }
        p.step(30000,50);
        CHECK(p.result(11).flag==(s==Delayed));
        const auto f=ModemRegression{*p.m}.trialGsmFlags();
        CHECK_EQ(bool(f&(1u<<28)),s==Rejected);
        CHECK_EQ(bool(f&(1u<<29)),s==Silent);
        CHECK_EQ(bool(f&(1u<<30)),s==FailedRead || s==NoService);
        CHECK_EQ(bool(f&(1u<<31)),s!=Rejected && s!=Silent);
        const int cme=s==Rejected ? 32 : s==FailedRead ? 31 : s==NoService ? 30 : -1;
        CHECK_EQ(ModemRegression{*p.m}.trialCme(),cme);
        p.hook=base;
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(7500);
        CHECK(!db.armed && !p.manual && !p.dcs && p.mode==2 && p.result(11).flag);
        CHECK_EQ(ModemRegression{*p.m}.trialCme(),cme);
        CHECK_EQ(p.prefix("AT+COPS=1,"),1);
        CHECK_EQ(p.sent("AT+COPS=2"),int(direct));
        CHECK_EQ(p.prefix("AT+CGATT="),0);
    }
}

TEST(gsm_trial_dcs_restore_receipt_survives_each_unconfirmed_readback) {
    enum Case { BadOperator, ManualAgain, ForeignBands, MaskIgnored, ModeChanged, FinalManual };
    for (auto s:{BadOperator,ManualAgain,ForeignBands,MaskIgnored,ModeChanged,FinalManual}) {
        TrialStore db;
        DcsPhone p(db);
        CHECK(p.bootToIdle() && ModemRegression{*p.m}.trialGsm());
        p.step(7200);
        CHECK(db.armed && p.manual && p.dcs && p.result(11).flag);
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (s==BadOperator && c=="AT+COPS?") return L("+COPS: 0")+L("+COPS: 0")+L("OK");
            if (s==ManualAgain && c=="AT+COPS=0") return L("OK");
            if (s==ForeignBands && c=="AT+CNBP?") return L("+CNBP: 0X0000,0X0000,0X0000")+L("OK");
            if (s==MaskIgnored && c.rfind("AT+CNBP=",0)==0) return L("OK");
            if (s==ModeChanged && !p.dcs && c=="AT+CNMP?") return L("+CNMP: 38")+L("OK");
            if (s==FinalManual && !p.dcs && c=="AT+COPS?") return L("+COPS: 1")+L("OK");
            return base(c);
        };
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(29000);
        CHECK(db.armed && !db.clears && !p.result(11).flag);
        CHECK((ModemRegression{*p.m}.trialGsmFlags()&1048576u)!=0);
        if (s==BadOperator) CHECK_EQ(p.sent("AT+COPS=0"),0);
        if (s==ForeignBands) CHECK_EQ(p.prefix("AT+CNBP="),1);
        p.hook=base;
        CHECK(p.m->simService(SimAction::RadioMode,"2"));
        p.step(6800);
        CHECK(!db.armed && !p.manual && !p.detached && !p.dcs && p.mode==2 && p.result(11).flag);
        CHECK_EQ(db.clears,1u);
        CHECK_EQ(p.sent("AT+CNMP=2"),1);
    }
}

TEST(gsm_trial_dcs_recovers_after_uart_loss_without_packet_changes) {
    TrialStore db;
    DcsPhone p(db);
    CHECK(p.bootToIdle() && ModemRegression{*p.m}.trialGsm());
    p.step(6500);
    CHECK(p.mode==13 && db.armed);
    loseRegistrationChannel(p);
    p.step(40000,50);
    CHECK(p.m->registered() && p.mode==2 && !db.armed && p.packet);
    CHECK_EQ(p.sent("AT+CGATT?"),1);
    CHECK_EQ(p.prefix("AT+CGATT="),0);
    CHECK_EQ(p.sent("AT+CNMP=13"),1);
    CHECK_EQ(p.sent("AT+CNMP=2"),1);
    CHECK_EQ((ModemRegression{*p.m}.trialGsmFlags()&56u),56u);
}

TEST(gsm_trial_verified_modem_restart_cannot_replay_stale_plmn_or_consume_import) {
    for (bool direct:{false,true}) for (int act:{0,3}) {
        TrialStore db;
        DcsPhone p(db);
        p.direct=direct;
        CHECK(p.bootToIdle() && ModemRegression{*p.m}.trialGsm(direct));
        p.step(7000);
        CHECK(db.armed && p.manual);
        db.wanted.operator_set=true;
        db.wanted.operator_plmn="00101";
        db.wanted.operator_act=int8_t(act);
        db.wanted.apn="archive.net";
        db.state=ProfileState::Waiting;
        loseRegistrationChannel(p);
        p.step(45000,50);
        CHECK(!db.armed && db.clears==1 && p.mode==2 && !p.manual && !p.dcs && p.m->registered());
        CHECK_EQ(p.prefix("AT+COPS=1,"),1);
        CHECK_EQ(p.sent("AT+COPS=0"),1);
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
        CHECK_EQ(p.prefix("AT+CFUN="),0);
        CHECK(db.state==ProfileState::Waiting && db.attempts==0 && db.choices.empty() && !db.incomplete);
        CHECK(db.wanted.operator_set && db.wanted.operator_plmn=="00101" && db.wanted.operator_act==act);
        CHECK_EQ(db.wanted.apn,"archive.net");
    }
}

TEST(gsm_trial_dcs_never_claims_an_unconfirmed_selection) {
    TrialStore db;
    DcsPhone p(db);
    CHECK(p.bootToIdle());
    p.persistMode=false;
    CHECK(ModemRegression{*p.m}.trialGsm());
    p.step(6500);
    CHECK(db.armed && p.mode==2 && !p.result(11).flag);
    CHECK_EQ((ModemRegression{*p.m}.trialGsmFlags()&56u),8u);
    CHECK(p.m->simService(SimAction::RadioMode,"2"));
    p.step(6500);
    CHECK_EQ((ModemRegression{*p.m}.trialGsmFlags()&56u),40u);
    CHECK_EQ(p.prefix("AT+CGATT"),0);
    CHECK(!db.armed && db.clears==1 && p.packet);
    CHECK_EQ(p.sent("AT+CNMP=2"),0);
    CHECK(db.choices.empty() && !db.incomplete);
}

TEST(gsm_trial_preexisting_receipt_recovers_packet_domain_only_when_needed) {
    enum Case { AlreadyAttached, Detached, Ambiguous, Refused, FailedVerify, Other };
    for (auto scenario:{AlreadyAttached,Detached,Ambiguous,Refused,FailedVerify,Other}) {
        TrialStore db;
        ProfilePhone origin(db);
        CHECK(origin.bootToIdle());
        db.receipt=db.d;
        db.armed=true;
        if (scenario==Other) db.receipt.bytes[0]^=1;
        ProfilePhone p(db);
        p.packet=scenario==AlreadyAttached;
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (scenario==Ambiguous && c=="AT+CGATT?") return L("+CGATT: 1")+L("+CGATT: 0")+L("OK");
            if (scenario==Refused && c=="AT+CGATT=1") return L("ERROR");
            if (scenario==FailedVerify && c=="AT+CGATT=1") return L("OK");
            return base(c);
        };
        CHECK(p.bootToIdle());
        p.step(500);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.sent("AT+CGATT=0"),0);
        if (scenario==Other) {
            CHECK(db.armed && !p.packet);
            CHECK_EQ(p.prefix("AT+CGATT"),0);
            continue;
        }
        const int writes=(scenario==AlreadyAttached || scenario==Ambiguous) ? 0 : 1;
        CHECK_EQ(p.sent("AT+CGATT=1"),writes);
        if (scenario==Ambiguous || scenario==Refused || scenario==FailedVerify) {
            CHECK(db.armed && !p.packet && (ModemRegression{*p.m}.trialGsmFlags()&512u));
            p.hook=base;
            CHECK(p.m->simService(SimAction::RadioMode,"2"));
            p.step(500);
            CHECK_EQ(p.sent("AT+CGATT=1"),writes+1);
            CHECK_EQ(p.prefix("AT+CNMP="),0);
        }
        CHECK(!db.armed && p.packet && db.choices.empty());
        CHECK_EQ(db.clears,1u);
    }
}

TEST(gsm_trial_refuses_stale_auto_ambiguous_read_and_storage_failure) {
    for (int scenario=0;scenario<4;++scenario) {
        TrialStore db;
        DcsPhone p(db);
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+CNMP?" && !db.arms) {
                if (scenario==0) return L("+CNMP: 38")+L("OK");
                if (scenario==1) return L("+CNMP: 2")+L("+CNMP: 2")+L("OK");
                if (scenario==2) return L("ERROR");
            }
            return base(c);
        };
        db.failArm=scenario==3;
        CHECK(ModemRegression{*p.m}.trialGsm());
        p.step(6500);
        CHECK(!p.result(11).flag && !db.armed && !db.clears && db.choices.empty());
        CHECK_EQ(db.arms,unsigned(scenario==3));
        CHECK_EQ(p.prefix("AT+CNMP="),0);
    }
}

TEST(gsm_trial_reboots_restore_only_the_original_sim_after_fresh_readback) {
    enum Case { BeforeWrite, AfterWrite, OtherSim, ChangedMode, FailedVerify, FailedErase, NoIdentity };
    for (auto scenario:{BeforeWrite,AfterWrite,OtherSim,ChangedMode,FailedVerify,FailedErase,NoIdentity}) {
        TrialStore db;
        {
            DcsPhone p(db);
            CHECK(p.bootToIdle() && ModemRegression{*p.m}.trialGsm());
            p.step(6500);
            CHECK(db.armed && p.mode==13);
        }
        if (scenario==OtherSim) db.receipt.bytes[0]^=1;
        db.failClear=scenario==FailedErase;
        DcsPhone q(db);
        q.dcs=q.manual=scenario!=BeforeWrite;
        q.mode=scenario==BeforeWrite ? 2 : scenario==ChangedMode ? 38 : 13;
        if (scenario==NoIdentity) q.resp["AT+CIMI"]=L("ERROR");
        q.persistMode=scenario!=FailedVerify;
        CHECK(q.bootToIdle());
        q.step(6500);
        const bool write=scenario==AfterWrite || scenario==FailedVerify || scenario==FailedErase;
        CHECK_EQ(q.sent("AT+CNMP=2"),int(write));
        CHECK_EQ(q.sent("AT+CNMP=13"),0);
        CHECK_EQ(q.prefix("AT+CGATT="),0);
        CHECK_EQ(db.armed,scenario!=BeforeWrite && scenario!=AfterWrite);
        CHECK_EQ(db.clears,unsigned(scenario==BeforeWrite || scenario==AfterWrite || scenario==FailedErase));
        if (write) CHECK(q.order({"AT+CGMM","AT+CICCID","AT+CIMI","AT+CNMP?","AT+CLCC","AT+CNMP=2","AT+CNMP?"}));
        CHECK(db.choices.empty() && !db.incomplete);
        if (scenario==OtherSim || scenario==NoIdentity)
            CHECK(!q.m->simService(SimAction::RadioMode,"2"));
        if (scenario==FailedErase || scenario==FailedVerify) {
            db.failClear=false;
            DcsPhone retry(db);
            retry.dcs=q.dcs;
            retry.manual=q.manual;
            retry.mode=q.mode;
            CHECK(retry.bootToIdle() && !db.armed && retry.mode==2);
            CHECK_EQ(retry.sent("AT+CNMP=2"),int(scenario==FailedVerify));
        }
    }
}

TEST(gsm_manual_choice_survives_a_silent_poll_if_the_probe_answers) {
    for (bool mux:{false,true}) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        CHECK(p.m->simService(SimAction::RadioMode,"13"));
        p.step(500);
        CHECK(p.result(11).flag && p.mode==13);
        if (mux) {
            CHECK(p.m->requestMux());
            p.step(500);
            CHECK(p.m->muxReady());
        }
        const auto at=p.sent("AT");
        p.feed(L("+CREG: 0")+L("+CEREG: 0"));
        p.resp["AT+CREG?"]="";
        p.step(13500,50);
        CHECK(p.sent("AT")>at);
        CHECK_EQ(p.sent("AT+CNMP=13"),1);
        CHECK_EQ(p.sent("AT+CNMP=2"),0);
        CHECK_EQ(p.mode,13);
        CHECK_EQ(p.prefix("AT+CGATT="),0);
        CHECK(p.tr.find("RAIL OFF")<0 && !p.board.pulses);
    }
}

TEST(gsm_rollback_boot_loop_recovers_with_no_previous_registration) {
    ProfileStore db;
    ProfilePhone p(db);
    p.mode=13;
    loseRegistrationChannel(p);
    CHECK(p.sent("AT+CNMP?")>0);
    CHECK_EQ(p.prefix("AT+CNMP="),0);
    // The first CPIN may still be settling. A READY indication and a
    // solicited READY row can then arrive together on the retry.
    const auto base=p.hook;
    int polls=0;
    p.hook=[&](const std::string& c)->std::optional<std::string>{
        if (c=="AT+CPIN?") return ++polls==1 ? L("ERROR") :
            L("+CPIN: READY")+L("+CPIN: READY")+L("OK");
        return base(c);
    };
    p.step(40000,50);
    CHECK(polls>=2 && p.m->registered());
    CHECK_EQ(p.sent("AT+CNMP=2"),1);
    CHECK_EQ(p.mode,2);
    CHECK(p.order({"AT+CPIN?","AT+CPIN?","AT+CIMI","AT+CNMP?","AT+CLCC","AT+CNMP=2","AT+CNMP?"}));
}

TEST(gsm_rollback_keeps_the_previous_guard_after_an_explicit_refusal) {
    enum Case { LeaveForced, LeaveManual, EnterManual };
    for (auto scenario:{LeaveForced,LeaveManual,EnterManual}) {
        ProfileStore db;
        ProfilePhone p(db);
        const auto manual="AT+COPS=1,2,\"00101\",3";
        if (scenario==LeaveForced) p.mode=13;
        CHECK(p.bootToIdle());
        if (scenario==LeaveManual) {
            p.resp["AT+COPS?"]=L("+COPS: 1,2,\"00101\",3")+L("OK");
            CHECK(p.m->simService(SimAction::SelectOperator,"00101","3"));
            p.step(500);
            CHECK(p.result(13).flag);
        }
        const auto rejected=scenario==LeaveForced ? "AT+CNMP=2" :
                            scenario==LeaveManual ? "AT+COPS=0" : manual;
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            // The optional status refresh cannot repair the cached mode.
            if (c=="AT+CNMP?") return L("ERROR");
            if (c==rejected) return L(scenario==LeaveForced ? "ERROR" : "+CME ERROR: 30");
            return base(c);
        };
        CHECK(scenario==LeaveForced ? p.m->simService(SimAction::RadioMode,"2") :
              scenario==LeaveManual ? p.m->simService(SimAction::SelectOperator) :
                                      p.m->simService(SimAction::SelectOperator,"00101","3"));
        p.step(500);
        CHECK_EQ(p.sent(rejected),1);
        CHECK(!p.result(scenario==LeaveForced ? 11 : 13).flag);
        p.hook=base;
        p.resp["AT+COPS?"]=L("+COPS: 0,2,\"00101\",7")+L("OK");
        loseRegistrationChannel(p);
        p.step(40000,50);
        CHECK(p.m->registered() && p.mode==2);
        CHECK_EQ(p.sent("AT+CNMP=2"),scenario==LeaveForced ? 2 : 0);
        CHECK_EQ(p.sent("AT+COPS=0"),scenario==LeaveManual ? 2 : 0);
    }
}

TEST(gsm_rollback_handles_loss_during_write_or_before_readback) {
    for (bool mux:{false,true}) for (bool final:{false,true}) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        if (mux) {
            CHECK(p.m->requestMux());
            p.step(500);
            CHECK(p.m->muxReady());
        }
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (!p.powered) return "";
            if (c=="AT+CNMP=13") {
                p.mode=13;
                p.powered=false;
                return final ? L("OK") : "";
            }
            return base(c);
        };
        CHECK(p.m->simService(SimAction::RadioMode,"13"));
        for (int i=0;i<400 && p.m->state()!=ModemState::Error;++i) p.step(100);
        CHECK_EQ(p.sent("AT+CNMP=13"),1);
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        p.needs_pwrkey=p.powered=true;
        p.step(40000,50);
        CHECK_EQ(p.sent("AT+CNMP=13"),1);
        CHECK_EQ(p.sent("AT+CNMP=2"),1);
        CHECK(p.order({"AT+CNMP=13","AT+CGMM","AT+CIMI","AT+CNMP?","AT+CLCC","AT+CNMP=2","AT+CNMP?"}));
        CHECK(p.m->registered() && p.mode==2);
    }
}

TEST(manual_gsm_startup_timeout_is_distinct_from_a_cnmp_request) {
    for (int scenario : {0,1,2}) {
        ProfileStore db;
        db.wanted.operator_set=true;
        db.wanted.operator_plmn="00101";
        db.wanted.operator_act=0;
        db.state=ProfileState::Waiting;
        ProfilePhone p(db);
        p.cfg.managed_standby=true;
        p.board.lines_low=scenario!=0;
        p.clock.t=UINT32_MAX-5000;
        p.m=std::make_unique<Modem>(ModemDeps{p.uart,p.clock,p.board,p.sms,db,p.events,nullptr},p.cfg);
        auto base=p.hook;
        uint32_t sent=0;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if(c=="AT+COPS=1,2,\"00101\",0")sent=p.clock.t;
            if(sent)return "";
            return base(c);
        };
        p.m->start();
        for(unsigned n=0;n<8600 && p.m->state()!=ModemState::Error;++n){
            p.step(10);
            if(scenario==2 && sent && p.clock.t-sent==7000)p.board.lines_low=false;
        }
        CHECK(sent!=0);
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        const unsigned limit=scenario==1 ? 10400 : 67400;
        CHECK(p.clock.t-sent>=limit && p.clock.t-sent<limit+100);
        CHECK_EQ(bool(ModemRegression{*p.m}.radioTimeouts()&4096),scenario==1);
        CHECK((ModemRegression{*p.m}.radioTimeouts()&(2048|256|16))==(2048|256|16));
        CHECK(p.sent("AT+CNMP=13")==0);
    }
}

namespace {
struct ReplayPhone : ProfilePhone {
    std::string selection;
    uint32_t started=0;
    bool released=false;
    ReplayPhone(ProfileStore& db,int act=0,int pref=2,int eps=11):ProfilePhone(db) {
        db.wanted.operator_set=true;
        db.wanted.operator_plmn="00101";
        db.wanted.operator_act=int8_t(act);
        db.state=ProfileState::Waiting;
        mode=pref;
        selection="AT+COPS=1,2,\"00101\","+std::to_string(act);
        resp["AT+CREG?"]=L("+CREG: 1,0")+L("OK");
        resp["AT+CEREG?"]=L("+CEREG: 1,"+std::to_string(eps))+L("OK");
        const auto base=hook;
        hook=[this,base](const std::string& c)->std::optional<std::string>{
            if (c==selection) {
                started=clock.t;
                return L("+CREG: 4")+L("+CEREG: 11");
            }
            if (c=="AT+COPS=0") {
                released=true;
                resp["AT+CREG?"]=L("+CREG: 1,1")+L("OK");
                resp["AT+CEREG?"]=L("+CEREG: 1,1")+L("OK");
                return L("OK")+L("+CREG: 1")+L("+CEREG: 1");
            }
            return base(c);
        };
        clock.t=UINT32_MAX-40000;
    }
    void startReplay() {
        m->start();
        for (int i=0;i<800 && !started;i++) step(10);
        CHECK(started!=0);
        step(64000,50);
        feed(L("+CREG: 0")+L("+CEREG: 11"));
    }
};
}

TEST(gsm_stalled_startup_replay_releases_only_confirmed_idle_operator_once) {
    for (int act:{0,3}) for (int eps:{0,11}) {
        ProfileStore db;
        ReplayPhone p(db,act,2,eps);
        p.startReplay();
        p.step(15900,50);
        CHECK(!p.released && !p.m->registered());
        CHECK_EQ(ModemRegression{*p.m}.radioTimeouts(),2304u);
        p.step(6000,50);
        CHECK(p.released && p.m->registered() && p.mode==2);
        CHECK(p.order({p.selection,"AT+CSQ","AT+CICCID","AT+CIMI","AT+CNMP?","AT+CREG?","AT+CEREG?","AT+CLCC",
                       "AT+COPS=0","AT+COPS=3,2","AT+COPS?","AT+COPS=3,0"}));
        CHECK_EQ(p.sent("AT+COPS=0"),1);
        CHECK_EQ(p.sent(p.selection),1);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
        CHECK_EQ(p.prefix("AT+CFUN="),0);
        CHECK(db.wanted.operator_set && db.wanted.operator_plmn=="00101" && db.wanted.operator_act==act);
        CHECK(db.choices.empty() && db.attempts==1 && !db.incomplete);
        p.feed(L("+CREG: 0")+L("+CEREG: 11"));
        p.step(50000,50);
        CHECK_EQ(p.sent("AT+COPS=0"),1);
    }
}

TEST(gsm_stalled_startup_never_releases_unverified_busy_or_changed_subscriber) {
    enum Case { GsmOnly, LteSelection, ProbeError, NoMarker, AmbiguousMarker, SimChanged,
        SubscriberChanged, SimGone, ChangedMode, AmbiguousMode, Searching, EpsSearching,
        Registered, CsUnknown, CsRejected, EpsRejected, DuringChecks, ActiveCall, Ri, Alarm,
        LateRegistration, ExplicitRefusal, LateSuccess };
    for (auto s:{GsmOnly,LteSelection,ProbeError,NoMarker,AmbiguousMarker,SimChanged,
                 SubscriberChanged,SimGone,ChangedMode,AmbiguousMode,Searching,EpsSearching,
                 Registered,CsUnknown,CsRejected,EpsRejected,DuringChecks,ActiveCall,Ri,Alarm,
                 LateRegistration,ExplicitRefusal,LateSuccess}) {
        ProfileStore db;
        ReplayPhone p(db,s==LteSelection ? 7 : 0,s==GsmOnly ? 13 : 2);
        p.startReplay();
        if (s==ExplicitRefusal) p.feed(L("ERROR"));
        if (s==LateSuccess) p.feed(L("OK"));
        if (s==ProbeError) p.resp["AT+CSQ"]=L("+CSQ: 9,0")+L("ERROR");
        if (s==NoMarker) p.resp["AT+CSQ"]=L("OK");
        if (s==AmbiguousMarker) p.resp["AT+CSQ"]=L("+CSQ: 9,0")+L("+CSQ: 0,0")+L("OK");
        p.step(5000,50);
        if (s==Searching) p.feed(L("+CREG: 2")+L("+CREG: 0"));
        if (s==EpsSearching) p.feed(L("+CEREG: 2")+L("+CEREG: 11"));
        if (s==Registered) p.feed(L("+CREG: 1"));
        if (s==Ri) p.m->onRingIndicator();
        if (s==Alarm) p.feed(L("UNDER-VOLTAGE WARNNING"));
        if (s==SimGone) p.feed(L("+SIMCARD: REMOVED"));
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (s==SimChanged && c=="AT+CICCID") return L("+CICCID: 89860318760238610933")+L("OK");
            if (s==SubscriberChanged && c=="AT+CIMI") return L("222010123456788")+L("OK");
            if (s==ChangedMode && c=="AT+CNMP?") return L("+CNMP: 13")+L("OK");
            if (s==AmbiguousMode && c=="AT+CNMP?") return L("+CNMP: 2")+L("+CNMP: 2")+L("OK");
            if (s==CsUnknown && c=="AT+CREG?") return L("+CREG: 1,4")+L("OK");
            if (s==CsRejected && c=="AT+CREG?") return L("+CREG: 1,3")+L("OK");
            if (s==EpsRejected && c=="AT+CEREG?") return L("+CEREG: 1,3")+L("OK");
            if (s==DuringChecks && c=="AT+CEREG?") return L("+CREG: 2")+L("+CEREG: 1,11")+L("OK");
            if (s==ActiveCall && c=="AT+CLCC") return L("+CLCC: 1,0,0,0,0")+L("OK");
            if (s==LateRegistration && c=="AT+CLCC") return L("+CREG: 1")+L("OK");
            return base(c);
        };
        p.step(55000,50);
        CHECK_EQ(p.sent("AT+COPS=0"),0);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK_EQ(p.prefix("AT+COPS=1,"),1);
        CHECK(db.choices.empty() && db.wanted.operator_plmn=="00101");
    }
}

TEST(gsm_stalled_live_manual_request_is_never_released_by_boot_recovery) {
    ProfileStore db;
    ProfilePhone p(db);
    CHECK(p.bootToIdle());
    p.resp["AT+COPS=1,2,\"00101\",0"]="";
    p.resp["AT+CREG?"]=L("+CREG: 1,0")+L("OK");
    p.resp["AT+CEREG?"]=L("+CEREG: 1,11")+L("OK");
    CHECK(p.m->simService(SimAction::SelectOperator,"00101","0"));
    p.step(1000);
    p.feed(L("+CREG: 0")+L("+CEREG: 11"));
    p.step(167000,50);
    CHECK(!p.result(13).flag);
    CHECK_EQ(p.sent("AT+COPS=0"),0);
    CHECK_EQ(p.prefix("AT+CNMP="),0);
}

TEST(gsm_rollback_releases_manual_gsm_once_and_keeps_the_saved_choice_suspended) {
    for (int act:{0,3}) for (int mode:{2,13}) {
        ProfileStore db;
        ProfilePhone p(db);
        p.mode=mode;
        CHECK(p.bootToIdle());
        const auto rat=std::to_string(act);
        const auto manual="AT+COPS=1,2,\"00101\","+rat;
        p.resp["AT+COPS?"]=L("+COPS: 1,2,\"00101\","+rat)+L("OK");
        CHECK(p.m->simService(SimAction::SelectOperator,"00101",rat));
        p.step(500);
        CHECK(p.result(13).flag && p.sent(manual)==1);
        loseRegistrationChannel(p);
        // The real store presents a saved manual selection on every boot.
        db.wanted.operator_set=true;
        db.wanted.operator_plmn="00101";
        db.wanted.operator_act=int8_t(act);
        db.state=ProfileState::Waiting;
        p.resp["AT+COPS?"]=L("+COPS: 0,2,\"00101\",7")+L("OK");
        p.step(40000,50);
        CHECK(p.m->registered() && p.m->state()==ModemState::Idle);
        CHECK_EQ(p.sent("AT+COPS=0"),1);
        CHECK_EQ(p.sent("AT+CNMP=2"),mode==13 ? 1 : 0);
        CHECK_EQ(p.prefix("AT+COPS=1,"),1);
        CHECK(db.state==ProfileState::Mismatch);
        CHECK(db.seen.operator_set && db.seen.operator_plmn=="00101" && db.seen.operator_act==act);
        CHECK(p.order({manual,"AT+CGMM","AT+CIMI","AT+CLCC","AT+COPS=0","AT+COPS?"}));
        db.state=ProfileState::Waiting;
        p.m->powerOff();
        p.step(500);
        p.m->start();
        p.step(6000);
        CHECK(p.m->registered());
        CHECK_EQ(p.prefix("AT+COPS=1,"),1);
        CHECK(db.seen.operator_set && db.seen.operator_act==act);
        // A deliberate later request must still be possible.
        p.resp["AT+COPS?"]=L("+COPS: 1,2,\"00101\","+rat)+L("OK");
        CHECK(p.m->simService(SimAction::SelectOperator,"00101",rat));
        p.step(500);
        CHECK_EQ(p.sent(manual),2);
        CHECK(p.result(13).flag);
    }
}

TEST(gsm_rollback_preserves_pending_import_without_replaying_forced_gsm) {
    for (int target:{2,13,38}) {
        ProfileStore db;
        ProfilePhone p(db);
        p.mode=13;
        CHECK(p.bootToIdle());
        loseRegistrationChannel(p);
        db.wanted.mode=int8_t(target);
        db.wanted.apn="archive.net";
        db.state=ProfileState::Waiting;
        p.step(50000,50);
        CHECK(p.m->registered() && p.m->state()==ModemState::Idle);
        CHECK_EQ(p.sent("AT+CNMP=2"),1);
        CHECK_EQ(p.sent("AT+CNMP=13"),0);
        CHECK_EQ(p.sent("AT+CNMP=38"),target==38 ? 1 : 0);
        CHECK_EQ(p.mode,target==38 ? 38 : 2);
        CHECK(db.choices.empty());
        CHECK(db.wanted.mode==target && db.wanted.apn=="archive.net");
        CHECK_EQ(db.attempts,target==13 ? 0u : 1u);
        CHECK(db.state==(target==13 ? ProfileState::Failed : ProfileState::Applied));
        CHECK_EQ(p.sent(set("archive.net")),target==13 ? 0 : 1);
    }
}

TEST(gsm_rollback_abstains_on_changed_identity_or_inconclusive_checks) {
    enum Case { Auto, Lte, Swap, NoSim, OtherModel, Alarm, Busy, BadMode, PowerOff };
    for (auto scenario:{Auto,Lte,Swap,NoSim,OtherModel,Alarm,Busy,BadMode,PowerOff}) {
        ProfileStore db;
        ProfilePhone p(db);
        p.mode=13;
        CHECK(p.bootToIdle());
        loseRegistrationChannel(p);
        if (scenario==Auto) p.mode=2;
        if (scenario==Lte) p.mode=38;
        if (scenario==Swap) {
            db.has=false;
            p.resp["AT+CIMI"]=L("222010123456788")+L("OK");
        }
        if (scenario==NoSim) p.resp["AT+CPIN?"]=L("+CME ERROR: 10");
        if (scenario==OtherModel) p.resp["AT+CGMM"]=L("A7600E")+L("OK");
        if (scenario==Busy) p.resp["AT+CLCC"]=L("+CLCC: 1,1,4,0,0")+L("OK");
        if (scenario==PowerOff) p.m->powerOff();
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (scenario==BadMode && c=="AT+CNMP?") return L("+CNMP: 13")+L("+CNMP: 38")+L("OK");
            if (scenario==Alarm && c=="AT+CNMP?") return L("+CNMP: 13")+L("UNDER-VOLTAGE WARNNING")+L("OK");
            return base(c);
        };
        p.step(40000,50);
        CHECK_EQ(p.prefix("AT+CNMP="),0);
        CHECK(db.choices.empty());
        if (scenario==PowerOff) CHECK(!p.board.rail);
    }
}

TEST(gsm_rollback_never_loops_on_a_failed_write_or_mismatched_readback) {
    for (bool refused:{true,false}) {
        ProfileStore db;
        ProfilePhone p(db);
        p.mode=13;
        p.persistMode=false;
        if (refused) p.resp["AT+CNMP=2"]=L("ERROR");
        CHECK(p.bootToIdle());
        loseRegistrationChannel(p);
        const auto base=p.hook;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+CREG?") p.powered=false;
            if (!p.powered) return "";
            return base(c);
        };
        p.step(50000,50);
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        CHECK_EQ(p.sent("AT+CNMP=2"),1);
        p.powered=true;
        p.hook=base;
        p.step(125000,50);
        CHECK_EQ(p.sent("AT+CNMP=2"),1);
        CHECK_EQ(p.mode,13);
        CHECK(db.choices.empty());
    }
}

TEST(cellular_scan_never_detaches_without_verified_selection_and_idle_call_list) {
    for (int i=0;i<5;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        if (i==0) p.resp["AT+COPS?"]=L("+COPS: 2")+L("OK");
        if (i==1) p.resp["AT+COPS?"]=L("+COPS: 1,2,\"1234\",0")+L("OK");
        if (i==2) p.resp["AT+COPS?"]=L("+COPS: 4,2,\"12345\",7")+L("OK");
        if (i==3) p.resp["AT+CLCC"]=L("+CLCC: 1,0,0,0,0")+L("OK");
        if (i==4) p.resp["AT+CLCC"]=L("OK")+L("RING");
        CHECK(p.m->simService(SimAction::ScanOperators));
        p.step(2000);
        CHECK(!p.result(12).flag);
        CHECK_EQ(p.sent("AT+COPS=2"),0);
        CHECK_EQ(p.sent("AT+COPS=?"),0);
    }
}

TEST(cellular_scan_restores_manual_choice_and_format_on_success_refusal_damage_and_timeout) {
    for (int i=0;i<5;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        const auto base=p.hook;
        bool numeric=false;
        p.hook=[&](const std::string& c)->std::optional<std::string>{
            if (c=="AT+COPS=3,2") numeric=true;
            if (c=="AT+COPS=3,1") numeric=false;
            if (c=="AT+COPS?" && !p.detached)
                return L(numeric ? "+COPS: 1,2,\"001234\",7" : "+COPS: 1,1,\"OP\",7")+L("OK");
            if (i==4 && c=="AT+CGACT?") return L("+CGACT: 8,1")+L("OK");
            return base(c);
        };
        p.resp["AT+COPS=?"]=i==1 ? L("ERROR") : i==2 ? L("+COPS: (3,")+L("OK") :
            i==3 ? "" : L("+COPS: (1,\"OP\",\"O\",\"001234\",7)")+L("OK");
        CHECK(p.m->simService(SimAction::ScanOperators));
        p.step(i==3 ? 70000 : 4000);
        CHECK_EQ(p.result(12).flag,i==0);
        CHECK_EQ(p.sent("AT+COPS=?"),i==4 ? 0 : 1);
        CHECK(p.order({"AT+COPS?","AT+COPS=3,2","AT+COPS?","AT+CLCC","AT+COPS=2",
                       "AT+COPS=1,2,\"001234\",7","AT+COPS?","AT+COPS=3,1"}));
        CHECK_EQ(p.sent("AT+COPS=0"),0);
        CHECK_EQ(p.sent("AT+COPS=1,2,\"001234\",7"),1);
        CHECK(!p.detached && p.m->registered() && db.choices.empty());
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    }
}

TEST(cellular_scan_distinguishes_voltage_alarm_from_powerdown_and_restart) {
    for (int i=0;i<6;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        p.resp["AT+COPS=?"]="";
        CHECK(p.m->simService(SimAction::ScanOperators));
        p.step(1300);
        CHECK_EQ(p.sent("AT+COPS=?"),1);
        if (i==0) p.feed(L("UNDER-VOLTAGE WARNNING POWER DOWN"));
        if (i==1) p.feed(L("OVER-VOLTAGE WARNING")+L("POWERD DOWN"));
        if (i==2) p.feed(L("UNDER-VOLTAGE WARNNING")+L("OK"));
        if (i==3) p.feed(L("NORMAL POWER DOWN"));
        if (i==4) p.feed(L("RDY"));
        if (i==5) {
            p.m->powerOff();
            CHECK(p.m->networkCommandPending());
            CHECK_EQ(p.sent("AT+CPOF"),0);
            p.feed(L("OK"));
        }
        p.detached=false;
        p.step(500);
        CHECK(!p.result(12).flag);
        CHECK_EQ(p.result(12).text,i<3 ? "Voltage alarm" : i==3 ? "Modem powered down" :
                 i==4 ? "Modem restarted" : "Power off requested");
        CHECK_EQ(p.m->supplyAlarm(),i<3);
        p.step(90000);
        if (i<2 || i==5) CHECK(!p.board.rail && p.m->state()==ModemState::Off);
        if (i==2) CHECK(p.board.rail && p.m->supplyAlarm() && !p.board.pulses);
        if (i==3 || i==4) CHECK(p.board.rail && p.m->state()==ModemState::Idle);
        CHECK_EQ(p.sent("AT+COPS=?"),1);
        CHECK_EQ(p.sent("AT+COPS=0"),0);
    }
}

TEST(cellular_console_validates_filters_notifications_and_never_logs_plaintext) {
    ProfileStore db;
    ProfilePhone p(db);
    struct Log : ModemLogger {
        std::string text;
        void log(const char* tag,const char* message) override { text+=tag; text+=message; }
    } log;
    p.cfg.at_trace=true;
    p.m=std::make_unique<Modem>(ModemDeps{p.uart,p.clock,p.board,p.sms,db,p.events,&log},p.cfg);
    CHECK(p.bootToIdle());
    for (auto bad:{"AT\nAT","AT+CFUN=0","AT+CMUX=0","AT+CNMP=13","AT+COPS=?","AT+CSQ;ATD112;"})
        CHECK(!p.m->simService(SimAction::AtCommand,bad));
    p.echo=true;
    p.resp["AT+CREG?"]=L("+CREG: 1")+L("+CREG: 0,1")+L("+CEREG: 1")+L("OK");
    CHECK(p.m->simService(SimAction::AtCommand,"AT+CREG?"));
    p.step(200);
    CHECK_EQ(p.result(14).text,"+CREG: 0,1\nOK");
    p.resp["ATI"]=L("A7682E")+L("Revision: PRIVATE42")+L("OK");
    CHECK(p.m->simService(SimAction::AtCommand,"ATI"));
    p.step(200);
    CHECK_EQ(p.result(14).text,"A7682E\nRevision: PRIVATE42\nOK");
    p.resp["AT+CMICGAIN=3"]=L("+CME ERROR: 4");
    CHECK(p.m->simService(SimAction::AtCommand,"AT+CMICGAIN=3"));
    p.step(200);
    const auto refusal=p.result(14);
    CHECK(!refusal.flag && refusal.text=="+CME ERROR: 4");
    CHECK(log.text.find("AT+CMICGAIN")==std::string::npos && log.text.find("PRIVATE42")==std::string::npos);
}

TEST(cellular_timeout_ignores_late_final_until_identifiable_marker) {
    ProfileStore db;
    ProfilePhone p(db);
    CHECK(p.bootToIdle());
    p.resp["ATI"]="";
    p.resp["AT+CSQ"]="";
    CHECK(p.m->simService(SimAction::AtCommand,"ATI"));
    p.step(20020);
    CHECK(!p.result(14).flag && p.result(14).text=="Timeout");
    CHECK(p.order({"ATI","AT+CSQ"}));
    p.feed(L("OK"));
    CHECK(!p.m->simService(SimAction::AtCommand,"AT"));
    p.feed(L("+CSQ: 24,99")+L("OK"));
    CHECK(p.m->simService(SimAction::AtCommand,"AT"));
    p.step(200);
    CHECK(p.result(14).flag && p.result(14).text=="OK");
}

TEST(cellular_removal_while_applying_does_not_commit_to_a_missing_sim) {
    for (bool radio:{true,false}) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        p.resp[radio ? "AT+CNMP=13" : "AT+COPS=1,2,\"00101\",7"]=L("+SIMCARD: REMOVED")+L("OK");
        CHECK(radio ? p.m->simService(SimAction::RadioMode,"13") :
                      p.m->simService(SimAction::SelectOperator,"00101","7"));
        p.step(300);
        CHECK(p.m->state()==ModemState::NoSim);
        const auto result=p.result(radio ? 11 : 13);
        CHECK(!result.flag && !result.text.empty() && db.choices.empty());
        CHECK_EQ(db.incomplete,radio ? 4 : 8);
    }
}

TEST(cellular_scan_cancel_is_once_only_and_drains_before_emergency_dial) {
    for (int i=0;i<4;++i) {
        ProfileStore db;
        ProfilePhone p(db);
        CHECK(p.bootToIdle());
        p.resp["AT+COPS=?"]="";
        CHECK(p.m->simService(SimAction::ScanOperators));
        p.step(1400);
        CHECK(!p.m->dial(dest));
        if (!i) {
            CHECK(p.m->dial("112"));
            CHECK_EQ(p.sent("ATD112;"),0);
        } else if (i==1) p.feed(L("RING"));
        else if (i==2) p.feed(L("+SIMCARD: REMOVED"));
        else p.step(66000);
        if (i!=3) p.feed(L("+COPS: (1,\"A\",\"A\",\"00101\",7)")+L("OK"));
        p.step(300);
        if (!i) CHECK_EQ(p.sent("ATD112;"),1);
        if (i==1) CHECK(p.m->state()==ModemState::Incoming);
        if (i==2) CHECK(p.m->state()==ModemState::NoSim);
        if (i==3) {
            CHECK(p.m->simService(SimAction::AtCommand,"AT+CSQ"));
            p.step(300);
            CHECK(p.result(14).flag);
        } else CHECK(!p.m->simService(SimAction::ScanOperators));
        CHECK(!p.result(12).flag);
        unsigned replies=0;
        for (const auto& e:p.events.of(ModemEvent::Type::SimService)) if (e.id==12) ++replies;
        CHECK_EQ(replies,1u);
        CHECK_EQ(p.sent("AT+COPS=?"),1);
    }
}

TEST(network_profile_ringing_preempts_restore_and_releases_modem) {
    ProfileStore db;
    db.state=ProfileState::Waiting;
    db.wanted.apn="desired.net";
    ProfilePhone p(db);
    p.resp["AT+CLCC"]=L("+CLCC: 1,1,4,0,0,\"390000000000\",145");
    p.m->start();
    p.step(2000);
    CHECK(p.m->state()==ModemState::Incoming);
    p.feed(L("OK"));
    CHECK(db.state==ProfileState::Failed && !p.m->autoNetworkPending());
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    CHECK_EQ(p.sent("AT+CFUN=0"),0);
}

TEST(network_profile_reidentified_sim_does_not_trigger_a_second_apn_write) {
    struct Swapped : ProfileStore {
        void observeProfile(const NetworkProfile& value) override { CHECK(value.apn.empty()); }
    } db;
    db.state=ProfileState::Waiting;
    db.wanted.apn="desired.net";
    ProfilePhone p(db);
    auto base=p.hook;
    p.hook=[&p,base](const std::string& c) {
        if (c=="AT+CFUN=1") {
            p.resp["AT+CIMI"]=L("ERROR");
            p.records=ctx("other.net","IP");
        }
        return base(c);
    };
    CHECK(p.bootToIdle());
    CHECK(db.state==ProfileState::Failed);
    CHECK_EQ(db.attempts,1u);
    CHECK_EQ(p.prefix("AT+CGDCONT="),1);
    CHECK_EQ(p.sent("AT+CFUN=0"),1);
    CHECK(!db.bound && db.choices.empty());
}

TEST(ipcp_repair_requires_verified_dual_stack_inactive_ims_and_idle_home_network) {
    for (unsigned scenario = 0; scenario < 11; ++scenario) {
        Store db;
        Phone p(&db);
        const auto unregistered = L("+CIREG: 2,0,0") + L("OK");
        p.resp["AT+CIREG?"] = unregistered;
        p.records = ctx("internet.net");
        CHECK(p.bootToIdle());
        CHECK(p.m->requestMux());
        p.step(2000);
        CHECK(p.m->muxReady());
        CHECK(!p.m->tryPppRecovery(true));
        p.m->noteIpcpLoop();
        CHECK(!p.m->tryPppRecovery(true));
        p.step(10500);
        if (scenario == 1) p.feed(L("+CIREGU: 1,1"));
        if (scenario == 2) p.resp["AT+CIREG?"] = L("ERROR");
        if (scenario == 3) p.resp["AT+CIREG?"] = L("+CIREG: 2,1,1") + L("OK");
        if (scenario == 4) p.records = ctx("changed.net");
        if (scenario == 5) p.resp["AT+CLCC"] = L("OK") + L("RING");
        if (scenario == 6) p.feed(L("+CEREG: 5"));
        if (scenario == 7) db.bound = false;
        if (scenario == 8) p.resp["AT+CLCC"] = L("OK") + L("+CIREGU: 1,1");
        if (scenario == 9) p.m->tryPppRecovery(false);
        if (scenario == 10) p.resp["AT+CLCC"] = L("OK") + L("+CMTI: \"SM\",2");
        const bool tried = p.m->tryPppRecovery(true);
        p.step(2500);
        if (!scenario) {
            CHECK(tried);
            CHECK(p.order({"AT+CGDCONT?", "AT+CIREG?", "AT+CLCC", "AT+CFUN=0", "AT+CGDCONT?",
                           "AT+CGDCONT=1,\"IP\",\"internet.net\"", "AT+CGDCONT?", "AT+CFUN=1", "AT+CFUN?"}));
            CHECK_EQ(p.status(12),"IPV4 / PPP");
            CHECK(db.remembered);
            CHECK_EQ(p.sent("AT+CFUN=0"),1);
            p.m->noteIpcpLoop();
            p.step(11000);
            CHECK(!p.m->tryPppRecovery(true));
        } else {
            CHECK_EQ(p.sent("AT+CFUN=0"),0);
            CHECK_EQ(p.prefix("AT+CGDCONT="),0);
            CHECK(!db.remembered);
        }
        CHECK_EQ(p.prefix("AT+CGDCONT=8"),0);
    }
}

TEST(ppp_manual_change_requires_known_owner_then_preserves_only_existing_ipv4) {
    Store db;
    Phone p(&db);
    p.records=ctx("office.net");
    CHECK(p.bootToIdle());
    CHECK(!p.m->simService(SimAction::PppIpv4,"different"));
    CHECK(!p.m->simService(SimAction::PppIpv4,{},"1"));
    CHECK(p.m->simService(SimAction::PppIpv4));
    p.step(800);
    const std::string v4 = "AT+CGDCONT=1,\"IP\",\"office.net\"";
    CHECK(p.order({"AT+CLCC","AT+CFUN=0","AT+CGDCONT?",v4,"AT+CGDCONT?","AT+CFUN=1","AT+CPIN?"}));
    CHECK_EQ(p.sent(v4),1);
    CHECK_EQ(p.status(12),"IPV4 / PPP");
    CHECK(db.remembered);
    Phone same(&db);
    same.records=ctx("office.net","IP");
    CHECK(same.bootToIdle());
    CHECK_EQ(same.prefix("AT+CGDCONT="),0);
    CHECK_EQ(same.sent("AT+CFUN=0"),0);
    CHECK_EQ(same.status(12),"IPV4 / PPP");
    CHECK(same.m->simService(SimAction::AutoApn));
    same.step(800);
    CHECK_EQ(same.sent(set("office.net")),1);
    CHECK_EQ(same.status(12),"IPV4V6 / SAVED");
    Phone after(&db);
    after.records=ctx("office.net","IP");
    CHECK(after.bootToIdle());
    CHECK_EQ(after.sent(set("office.net")),1);
}
TEST(ppp_change_refused_on_unsafe_or_unowned_profile) {
    for (int i=0;i<5;++i) {
        Store db;
        Phone p(&db);
        p.records=ctx("office.net");
        CHECK(p.bootToIdle());
        if(i==0) db.bound=false;
        if(i==1) db.pdp.bytes[3]^=1;
        if(i==2) p.records=ctx("ims");
        if(i==3) p.records=ctx("office.net","IPV6");
        if(i==4) p.records=ctx("office.net")+ctx("office.net");
        CHECK(p.m->simService(SimAction::PppIpv4));
        p.step(500);
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
        CHECK_EQ(p.sent("AT+CFUN=0"),0);
        CHECK(!db.remembered);
    }
}
TEST(ppp_partial_failure_always_restores_radio_and_never_acks_a_failed_save) {
    for(int i=0;i<3;++i) {
        Store db;
        Phone p(&db);
        p.records=ctx("data.example");
        CHECK(p.bootToIdle());
        if(i==0) p.persist=false;
        if(i==1) p.write_reply=L("ERROR");
        if(i==2) db.allow_write=false;
        CHECK(p.m->simService(SimAction::PppIpv4));
        p.step(800);
        CHECK_EQ(p.sent("AT+CFUN=1"),1);
        CHECK_EQ(p.prefix("AT+CGDCONT="),1);
        CHECK(!db.remembered);
        bool confirmed=true;
        for(const auto& e:p.events.of(ModemEvent::Type::SimService)) if(e.id==10) confirmed=e.flag;
        CHECK(!confirmed);
    }
}
TEST(italian_sim_verifies_default_context_before_radio_cycle_then_checks_ims) {
    Phone p;
    CHECK(p.bootToIdle());
    CHECK(p.order({"AT+CIMI","AT+CGDCONT?","AT+CGCONTRDP=1","AT+CRSM=176,28589,0,0,4","AT+CSPN?",
          set("wap.tim.it"),"AT+CGDCONT?","AT+CFUN=0","AT+CFUN=1","AT+CFUN?","AT+CPIN?",
          "AT+CMGF?","AT+CNMI?","AT+CLIP?","AT+CEREG?","AT+CIREG?"}));
    CHECK_EQ(p.prefix("AT+CGDCONT="),1);
    CHECK_EQ(p.sent("AT+CFUN=0"),1);
    CHECK_EQ(p.status(12),"IPV4V6 / SIM");
    CHECK_EQ(p.status(13),"IMS YES");
    CHECK(!p.forbiddenSeen() && !p.m->autoNetworkPending());
    CHECK(p.m->dial(dest));
    p.step(100);
    CHECK(p.order({"AT+CIREG?","AT+CIREG?",atd}));
    p.feed(L("NO CARRIER"));
    p.step(100);
    p.feed(L("RING"));
    CHECK(p.m->state()==ModemState::Incoming);
    CHECK(p.m->answer());
    p.step(100);
    CHECK_EQ(p.sent("ATA"),1);
    p.feed(L("NO CARRIER"));
    p.step(100);
    CHECK(p.m->sendSms(dest,"prova",55));
    p.step(100);
    CHECK_EQ(p.events.of(ModemEvent::Type::SmsSent).size(),1u);
    CHECK_EQ(p.prefix("AT+CMGS="),1);
}
TEST(saved_internet_is_preserved_and_already_dual_is_idempotent) {
    for(bool dual:{false,true}) {
        Phone p;
        p.records=ctx("office.net",dual?"IPV4V6":"IP");
        CHECK(p.bootToIdle());
        CHECK_EQ(p.sent(set("office.net")),dual?0:1);
        CHECK_EQ(p.prefix("AT+CGDCONT="),dual?0:1);
        CHECK_EQ(p.sent("AT+CFUN=0"),dual?0:1);
        CHECK_EQ(p.status(12),"IPV4V6 / SAVED");
        p.feed(L("RDY"));
        p.step(4000);
        CHECK_EQ(p.sent("AT+CFUN=0"),dual?0:1);
    }
}
TEST(dynamic_apn_beats_directory_and_ims_cid_is_never_cloned) {
    Phone p;
    p.resp["AT+CGCONTRDP=1"]=L("+CGCONTRDP: 1,5,\"special.mnc001.mcc222.gprs\",\"10.0.0.2\"")+L("OK");
    CHECK(p.bootToIdle());
    CHECK_EQ(p.sent(set("special")),1);
    CHECK_EQ(p.status(12),"IPV4V6 / NETWORK");
    Phone q;
    q.resp["AT+CGCONTRDP=1"]=L("+CGCONTRDP: 8,6,\"ims\"")+L("OK");
    CHECK(q.bootToIdle());
    CHECK_EQ(q.sent(set("wap.tim.it")),1);
    CHECK_EQ(q.prefix("AT+CGDCONT="),1);
}
TEST(ambiguous_roaming_mvno_and_manual_repair) {
    Phone p;
    p.resp["AT+CRSM=176,28589,0,0,4"]=L("ERROR");
    p.resp["AT+COPS?"]=L("+COPS: 0,2,\"22210\",7")+L("OK");
    CHECK(p.bootToIdle());
    CHECK_EQ(p.status(12),"APN REQUIRED");
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    for(auto invalid:{"ims","mms","sos","bad\"","a\rAT",""}) CHECK(!p.m->simService(SimAction::SetApn,invalid));
    CHECK(p.m->simService(SimAction::SetApn,"example.net"));
    p.step(1000);
    CHECK(p.order({set("example.net"),"AT+CFUN=0","AT+CFUN=1","AT+CIREG?"}));
    CHECK_EQ(p.status(12),"IPV4V6 / MANUAL");
    CHECK(!p.m->autoNetworkPending());
    bool confirmed=false;
    for(const auto& e:p.events.of(ModemEvent::Type::SimService)) if(e.id==10) confirmed=e.flag;
    CHECK(confirmed);
}
TEST(home_prefix_only_when_ef_ad_unavailable) {
    Phone p;
    p.resp["AT+CRSM=176,28589,0,0,4"]=L("ERROR");
    p.resp["AT+COPS?"]=L("+COPS: 0,2,\"22201\",7")+L("OK");
    CHECK(p.bootToIdle());
    CHECK(p.order({"AT+COPS=3,2","AT+COPS?","AT+COPS=3,0",set("wap.tim.it")}));
}
TEST(change_sim_does_not_inherit_the_previous_owner_apn) {
    Store db;
    Phone p(&db);
    CHECK(p.bootToIdle() && db.bound);
    Phone q(&db);
    q.records=p.records;
    q.resp["AT+CIMI"]=L("222100123456789")+L("OK");
    q.resp["AT+CSPN?"]=L("+CSPN: \"Ho.\",1")+L("OK");
    CHECK(q.bootToIdle());
    CHECK_EQ(q.sent(set("web.ho-mobile.it")),1);
    CHECK_EQ(q.sent(set("wap.tim.it")),0);
    CHECK_EQ(db.saves,1);
}
TEST(auto_apn_recheck_after_sim_change_requires_a_fresh_match_without_pdp_owner) {
    for (const char* family : {"IP", "IPV4V6"}) {
        Store db;
        Phone first(&db);
        CHECK(first.bootToIdle() && db.has && db.bound);
        // Model a profile containing only the SIM identity.
        db.bound = false;
        Phone next(&db);
        next.records = ctx("wap.tim.it", family);
        next.resp["AT+CIMI"] = L("222100123456789") + L("OK");
        next.resp["AT+CSPN?"] = L("+CSPN: \"Unknown MVNO\",1") + L("OK");
        CHECK(next.bootToIdle());
        CHECK_EQ(next.status(12), "APN REQUIRED");
        CHECK(!db.bound);

        const auto recheck = [&](bool expected) {
            const auto mark = next.events.ev.size();
            CHECK(next.m->simService(SimAction::AutoApn));
            next.step(1000);
            int replies = 0;
            for (size_t i = mark; i < next.events.ev.size(); ++i) {
                const auto& e = next.events.ev[i];
                if (e.type != ModemEvent::Type::SimService || e.id != 10) continue;
                CHECK_EQ(e.flag, expected);
                CHECK_EQ(e.value, expected ? 1 : 0);
                ++replies;
            }
            CHECK_EQ(replies, 1);
        };
        recheck(false);
        CHECK_EQ(next.status(12), "APN REQUIRED");
        CHECK_EQ(next.prefix("AT+CGDCONT="), 0);
        CHECK_EQ(next.prefix("AT+CFUN="), 0);
        CHECK(!db.bound && !db.remembered);

        next.resp["AT+CSPN?"] = L("+CSPN: \"Ho.\",1") + L("OK");
        recheck(true);
        CHECK_EQ(next.status(12), "IPV4V6 / SIM");
        CHECK_EQ(next.prefix("AT+CGDCONT="), 1);
        CHECK(next.order({set("web.ho-mobile.it"), "AT+CGDCONT?", "AT+CFUN=0", "AT+CFUN=1", "AT+CPIN?"}));
        CHECK_EQ(next.prefix("AT+CFUN="), 2);
        CHECK(db.bound && !db.remembered);
        CHECK_EQ(db.saves, 1);
        CHECK(!next.forbiddenSeen());
    }
}
TEST(unreadable_service_and_complex_profiles_never_modified) {
    for(auto bad:{ctx("ims"),ctx("sos"),ctx("corp","IPV6"),ctx("test")+ctx("b"),
             L("+CGDCONT: 1,\"IP\",\"test\",\"\",0,0,1"), L("+CGDCONT: 1,\"IP\",\"bad"),
             L("+CGDCONT: 1,"+std::string(560,'x')),L("+CGDCONT 1,\"IP\",\"xx\"")}) {
        Phone p;
        p.records=bad;
        CHECK(p.bootToIdle());
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
        CHECK_EQ(p.sent("AT+CFUN=0"),0);
    }
}
TEST(assigned_address_must_clear_before_writing) {
    for(bool clears:{true,false}) {
        Phone p;
        p.records=L("+CGDCONT: 1,\"IP\",\"corp\",\"10.2.3.4\",0,0,,,,");
        auto normal=p.hook;
        p.hook=[&](const std::string& c){
            if (clears && c=="AT+CFUN=0") p.records=ctx("corp","IP");
            return normal(c);
        };
        CHECK(p.bootToIdle());
        CHECK(p.order({"AT+CFUN=0","AT+CGDCONT?","AT+CFUN=1","AT+CFUN?"}));
        CHECK_EQ(p.sent(set("corp")),clears?1:0);
        CHECK_EQ(p.status(12),clears?"IPV4V6 / SAVED":"PROTECTED");
    }
}
TEST(no_cycle_on_rejected_or_non_sticking_write) {
    for(bool reject:{true,false}) {
        Phone p;
        p.persist=false;
        if(reject) p.write_reply=L("+CME ERROR: 3");
        CHECK(p.bootToIdle());
        CHECK_EQ(p.sent("AT+CFUN=0"),0);
        CHECK_EQ(p.status(12),reject?"WRITE ERROR":"VERIFY ERROR");
    }
}
TEST(lost_minimum_response_still_attempts_online_without_reset_loop) {
    Phone p;
    p.resp["AT+CFUN=0"]="";
    CHECK(p.bootToIdle(30000));
    CHECK_EQ(p.sent("AT+CFUN=1"),1);
    CHECK_EQ(p.status(13),"RADIO ERROR");
    CHECK_EQ(p.sent("AT+CFUN=0"),1);
    CHECK(p.sent("AT+CIREG?")>=1);
}
TEST(online_readback_has_a_retry_budget) {
    Phone p;
    p.resp["AT+CFUN?"]=L("+CFUN: 0")+L("OK");
    p.m->start();
    p.step(2500);
    CHECK_EQ(p.sent("AT+CFUN=1"),2);
    CHECK_EQ(p.sent("AT+CFUN=0"),1);
    CHECK(p.m->state()==ModemState::Error);
    CHECK_EQ(p.status(13),"RADIO ERROR");
}
TEST(ims_can_register_late_and_a_loss_before_dial_suppresses_atd) {
    Phone p;
    p.resp["AT+CREG?"]=L("+CREG: 0,2")+L("OK");
    p.resp["AT+CIREG?"]=L("+CIREG: 1,0,0")+L("OK");
    CHECK(p.bootToIdle());
    CHECK_EQ(p.status(13),"IMS NO");
    p.resp["AT+CIREG?"]=L("+CIREG: 1,1,15")+L("OK");
    p.step(6000);
    CHECK_EQ(p.status(13),"IMS YES");
    p.resp["AT+CIREG?"]=L("+CIREG: 1,0,0")+L("OK");
    CHECK(p.m->dial(dest));
    p.step(500);
    CHECK_EQ(p.sent(atd),0);
    CHECK_EQ(p.status(2),"LOCAL / IMS not ready");
    CHECK(p.m->state()==ModemState::Idle);
    CHECK(p.m->dial("112"));
    p.step(500);
    CHECK_EQ(p.sent("ATD112;"),1);
}
TEST(legacy_voice_and_unknown_models_are_untouched) {
    for(bool legacy:{true,false}) {
        Phone p;
        p.resp["AT+CIREG?"]=L("+CIREG: 1,0")+L("OK");
        if (legacy) p.resp["AT+CEREG?"]=L("+CEREG: 0,0")+L("OK");
        else p.resp["AT+CGMM"]=L("A7600E")+L("OK");
        CHECK(p.bootToIdle());
        CHECK(p.m->dial(dest));
        p.step(500);
        CHECK_EQ(p.sent(atd),1);
        if(!legacy) CHECK_EQ(p.sent("AT+CGDCONT?"),0);
    }
}
TEST(check_ims_again_on_explicit_recheck_only_if_down) {
    Phone p;
    p.records=ctx("saved");
    p.resp["AT+CIREG?"]=L("+CIREG: 1,0")+L("OK");
    CHECK(p.bootToIdle());
    CHECK_EQ(p.sent("AT+CFUN=0"),0);
    CHECK(p.m->simService(SimAction::AutoApn));
    p.step(500);
    CHECK_EQ(p.sent("AT+CFUN=0"),1);
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    CHECK_EQ(p.status(13),"IMS NO");
    CHECK(p.m->simService(SimAction::SetApn,"test"));
    p.feed(L("RING"));
    p.step(100);
    CHECK_EQ(p.sent(set("test")),0);
    CHECK(p.m->state()==ModemState::Incoming);
}
TEST(post_data_timeout_does_not_replay_sms) {
    Phone p;
    p.resp["body"]=L("+CMS ERROR: 332");
    p.resp["AT+CGSMS?"]=L("+CGSMS: 3")+L("OK");
    p.resp["AT+CGSMS=?"]=L("+CGSMS: (0-3)")+L("OK");
    CHECK(p.bootToIdle());
    CHECK(p.m->sendSms(dest,"unico",98));
    p.step(500);
    CHECK_EQ(p.prefix("AT+CMGS="),1);
    const auto failed=p.events.of(ModemEvent::Type::SmsSendFailed);
    CHECK(failed.size()==1 && failed[0].flag);
    CHECK(p.events.of(ModemEvent::Type::SmsSent).empty());
    CHECK(p.sent("AT+CGSMS?")>=1);
    CHECK_EQ(p.prefix("AT+CGSMS="), 0);
    CHECK_EQ(p.prefix("AT+CSCA="), 0);
    CHECK_EQ(p.status(8), "332 / CGSMS unchanged");
}
TEST(abandoned_preflight_cannot_arm_a_later_dial) {
    Phone p;
    p.resp["AT+CREG?"]=L("+CREG: 0,2")+L("OK");
    CHECK(p.bootToIdle());
    p.resp["AT+CIREG?"]="";
    CHECK(p.m->dial(dest));
    p.step(10);
    CHECK(p.m->hangUp());
    CHECK(p.m->dial("+390000000001"));
    p.feed(L("+CIREG: 1,1,15")+L("OK"));
    p.step(10);
    CHECK_EQ(p.prefix("ATD"),0);
    p.feed(L("+CIREG: 1,0,0")+L("OK"));
    CHECK_EQ(p.prefix("ATD"),0);
    CHECK_EQ(p.sent("AT+CEER"),0);
    CHECK_EQ(p.status(2),"LOCAL / IMS not ready");
}
TEST(new_call_accepts_one_action_while_the_previous_final_is_pending) {
    for (bool answer : {true, false}) {
        for (const char* final : {"OK", "+CME ERROR: 3"}) {
            Phone p;
            p.records = ctx("saved.example");
            CHECK(p.bootToIdle());
            const char* command = answer ? "ATA" : "AT+CHUP";
            const auto request = [&] { return answer ? p.m->answer() : p.m->hangUp(); };
            p.resp[command] = "";
            p.feed(L("+CLCC: 1,1,4,0,0,\"390000000001\",145"));
            CHECK(request());
            CHECK(!request());
            p.step(10);
            CHECK_EQ(p.sent(command), 1);
            p.feed(L("+CLCC: 1,1,6,0,0") + L("RING") +
                   L("+CLCC: 2,1,4,0,0,\"390000000002\",145"));
            CHECK(p.m->state() == ModemState::Incoming);
            CHECK(request());
            CHECK(!request());
            CHECK_EQ(p.sent(command), 1);
            CHECK(!p.board.audio);
            // A's final and a duplicate release for A cannot complete B.
            p.feed(L(final) + L("+CLCC: 1,1,6,0,0"));
            CHECK(p.m->state() == ModemState::Incoming);
            CHECK_EQ(p.sent(command), 2);
            CHECK(!request());
            CHECK(!p.events.hasWarning(Warning::HangupFailed));
            CHECK(!p.events.hasWarning(Warning::CallError));
            p.feed(L("OK"));
            p.step(50);
            CHECK(p.m->state() == (answer ? ModemState::Active : ModemState::Idle));
            CHECK(p.board.audio == answer);
            CHECK_EQ(p.sent(command), 2);
            const auto calls = p.events.of(ModemEvent::Type::Call);
            CHECK(!calls.empty() && calls.back().number == "+390000000002" &&
                  calls.back().call_phase == (answer ? CallPhase::Active : CallPhase::Ended));
            CHECK_EQ(p.prefix("ATD"), 0);
        }
    }
}

TEST(queued_action_expires_if_new_call_ends_in_the_same_read_as_old_final) {
    for (bool answer : {true, false}) {
        Phone p;
        p.records = ctx("saved.example");
        CHECK(p.bootToIdle());
        const char* command = answer ? "ATA" : "AT+CHUP";
        const auto request = [&] { return answer ? p.m->answer() : p.m->hangUp(); };
        p.resp[command] = "";
        p.feed(L("RING"));
        CHECK(request());
        p.step(10);
        p.feed(L("VOICE CALL: END") + L("+CLCC: 2,1,4,0,0"));
        CHECK(request());
        // B is already gone. Its queued action must never apply to C,
        // even when the modem reuses the call index immediately.
        p.feed(L("OK") + L("+CLCC: 2,1,6,0,0") + L("+CLCC: 2,1,4,0,0"));
        p.step(50);
        CHECK(p.m->state() == ModemState::Incoming);
        CHECK_EQ(p.sent(command), 1);
        CHECK(!p.board.audio);
        CHECK(request());
        CHECK_EQ(p.sent(command), 2);
    }
}

TEST(guard_voice_fallback_after_an_observed_reboot) {
    Phone p;
    p.resp["AT+CIREG?"]=L("+CIREG: 1,0,0")+L("OK");
    CHECK(p.bootToIdle());
    CHECK(p.m->dial(dest));
    p.step(100);
    CHECK_EQ(p.sent(atd),1);
    p.feed(L("RDY"));
    p.step(3000);
    CHECK(p.m->dial(dest));
    p.step(1000);
    CHECK_EQ(p.sent(atd),1);
    CHECK_EQ(p.status(2),"LOCAL / IMS not ready");
    CHECK_EQ(p.sent("AT+CFUN=0"),1);
}
TEST(service_bearer_and_malformed_dynamic_must_never_be_overwritten) {
    for(auto line:{"+CGCONTRDP: 1,5,\"ims\"","+CGCONTRDP: 1,5,\"sos\"","+CGCONTRDP: 1,5,\"s\"bad"}) {
        Phone p;
        p.resp["AT+CGCONTRDP=1"]=L(line)+L("OK");
        CHECK(p.bootToIdle());
        CHECK_EQ(p.prefix("AT+CGDCONT="),0);
        CHECK_EQ(p.status(12),"PROTECTED");
    }
}
TEST(incoming_clcc_while_checking_free_line) {
    Phone p;
    p.resp["AT+CLCC"]=L("+CLCC: 1,1,4,0,0,\"390000000000\",145");
    p.m->start();
    p.step(2000);
    CHECK(p.m->state()==ModemState::Incoming);
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    CHECK_EQ(p.sent("AT+CFUN=0"),0);
    p.feed(L("OK"));
    CHECK(!p.m->autoNetworkPending());
}
TEST(removed_sim_while_minimum_does_not_bind_or_write_old_apn) {
    Store db;
    Phone p(&db);
    p.records=L("+CGDCONT: 1,\"IP\",\"net\",\"10.2.3.4\",0,0");
    p.resp["AT+CFUN=0"]=L("+SIMCARD: REMOVED")+L("OK");
    CHECK(p.bootToIdle());
    CHECK_EQ(p.sent("AT+CFUN=1"),1);
    CHECK_EQ(p.sent(set("net")),0);
    CHECK(!db.bound);
}
TEST(matching_prefix_while_roaming_cannot_override_missing_ef_ad) {
    Phone p;
    p.resp["AT+CRSM=176,28589,0,0,4"]=L("ERROR");
    p.resp["AT+CEREG?"]=L("+CEREG: 0,5")+L("OK");
    p.resp["AT+COPS?"]=L("+COPS: 0,2,\"22201\",7")+L("OK");
    CHECK(p.bootToIdle());
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    CHECK_EQ(p.status(12),"APN REQUIRED");
}
TEST(late_attach_allows_exactly_one_more_apn_discovery) {
    for(bool available:{true,false}) {
        Phone p;
        p.resp["AT+CEREG?"]=L("+CEREG: 0,2")+L("OK");
        p.resp["AT+CSPN?"]=L("+CSPN: \"unknown\",1")+L("OK");
        CHECK(p.bootToIdle());
        CHECK_EQ(p.status(12),"APN REQUIRED");
        if (available) p.resp["AT+CGCONTRDP=1"]=L("+CGCONTRDP: 1,5,\"late.net\"")+L("OK");
        p.resp["AT+CEREG?"]=L("+CEREG: 0,1")+L("OK");
        p.feed(L("+CEREG: 1"));
        p.step(500);
        p.feed(L("+CEREG: 2")+L("+CEREG: 1"));
        p.step(500);
        CHECK_EQ(p.sent("AT+CGCONTRDP=1"),2);
        CHECK_EQ(p.sent(set("late.net")),available?1:0);
        CHECK_EQ(p.sent("AT+CFUN=0"),available?1:0);
    }
}
TEST(gsm_transition_lost_uart_guards_fallback_but_allows_new_ims_call) {
    for (bool needsKey : {false, true}) {
        Phone p;
        p.resp["AT+CIREG?"] = L("+CIREG: 2,0,0") + L("OK");
        CHECK(p.bootToIdle());
        CHECK(p.m->dial(dest));
        p.step(100);
        CHECK_EQ(p.sent(atd), 1);
        p.feed(L("+CLCC: 1,0,2,0,0") + L("+CEREG: 0"));
        p.powered = false;
        for (int i = 0; i < 900 && p.m->state() != ModemState::Error; ++i) p.step(50);
        CHECK(p.m->error() == ErrorReason::Unresponsive);
        CHECK_EQ(p.status(11), "ATD / EPS lost / UART lost");
        CHECK(!p.board.audio && !p.board.key && !p.uart.dtr);
        p.powered = true;
        p.needs_pwrkey = needsKey;
        p.step(p.cfg.error_retry_ms + 6000);
        CHECK(p.m->state() == ModemState::Idle);
        CHECK(p.tr.find("RAIL OFF") < 0);
        CHECK_EQ(p.board.pulses, int(needsKey));
        if (needsKey) CHECK_EQ(p.board.last_pulse_ms, 200u);
        CHECK_EQ(p.sent(atd), 1);
        CHECK(p.m->dial(dest));
        p.step(300);
        CHECK_EQ(p.sent(atd), 1);
        CHECK_EQ(p.status(2), "LOCAL / IMS not ready");
        p.resp["AT+CIREG?"] = L("+CIREG: 2,1,15") + L("OK");
        CHECK(p.m->dial(dest));
        p.step(300);
        CHECK_EQ(p.sent(atd), 2);
        CHECK_EQ(p.prefix("AT+CNMP=") + p.prefix("AT+CNBP=") + p.prefix("AT+CEMODE="), 0);
    }
}

TEST(warm_retry_never_replays_submitted_sms_or_ignores_radio_off) {
    for (bool turnOff : {false, true}) {
        Phone p;
        CHECK(p.bootToIdle());
        p.resp["body"] = "";
        CHECK(p.m->sendSms(dest, "test", 42));
        p.step(200);
        CHECK_EQ(p.prefix("AT+CMGS="), 1);
        p.powered = false;
        p.step(41000);
        p.m->setVolume(1);
        p.m->setVolume(2);
        p.m->setVolume(3);
        for (int i = 0; i < 700 && p.m->state() != ModemState::Error; ++i) p.step(50);
        CHECK(p.m->error() == ErrorReason::Unresponsive);
        const auto failed = p.events.of(ModemEvent::Type::SmsSendFailed);
        CHECK(failed.size() == 1 && failed[0].flag && failed[0].id == 42);
        if (turnOff) p.m->powerOff();
        p.powered = true;
        p.step(p.cfg.error_retry_ms + 6000);
        CHECK(p.m->state() == (turnOff ? ModemState::Off : ModemState::Idle));
        CHECK(p.board.rail == !turnOff && !p.board.pulses);
        CHECK_EQ(p.prefix("AT+CMGS="), 1);
        CHECK_EQ(p.prefix("ATD"), 0);
    }
}

TEST(late_uart_reply_cancels_key_press) {
    for (const auto* reply : {"*ATREADY: 1", "RDY", "OK", "ERROR"}) {
        Phone p;
        p.powered = false;
        p.m->start();
        p.step(p.cfg.rail_settle_ms + p.cfg.first_probe_timeout_ms + 30);
        p.powered = true;
        p.feed(L(reply));
        p.step(3500);
        CHECK_EQ(p.board.pulses, 0);
        CHECK(p.m->state() == ModemState::Idle);
        CHECK_EQ(p.sent("AT"), 2);
    }
}

TEST(ready_during_rail_settle_preserves_delay_and_avoids_key) {
    Phone p;
    p.m->start();
    p.step(500);
    p.feed(L("*ATREADY:1"));
    p.step(990);
    CHECK(p.uart.cmds.empty());
    p.step(3000);
    CHECK_EQ(p.board.pulses, 0);
    CHECK(p.m->state() == ModemState::Idle);
}

TEST(refused_pdu_mode_does_not_cut_a_responsive_radio) {
    Phone p;
    // Keep an existing dual-stack APN so an unrelated first-SIM CFUN
    // reattach does not run its own CMGF setup in this scenario.
    p.records = ctx("saved.example");
    p.resp["AT+CMGF?"] = L("+CMGF: 1") + L("OK");
    p.resp["AT+CMGF=0"] = L("ERROR");
    p.m->start();
    p.step(4000);
    CHECK(p.m->error() == ErrorReason::InitFailed);
    CHECK(!p.m->sendSms(dest, "test", 42));
    p.resp["AT+CMGF=0"] = L("OK");
    p.step(p.cfg.error_retry_ms + 4000);
    CHECK(p.m->state() == ModemState::Idle);
    CHECK_EQ(p.sent("AT+CMGF=0"), 2);
    CHECK_EQ(p.prefix("AT+CFUN="), 0);
    CHECK_EQ(p.prefix("AT+CMGS="), 0);
    CHECK(p.tr.find("RAIL OFF") < 0 && !p.board.pulses);
}

TEST(silent_modem_gets_one_recovery_pulse_then_boot_timeout) {
    Phone p;
    CHECK(p.bootToIdle());
    p.powered = false;
    for (int i = 0; i < 3; ++i) CHECK(p.m->setVolume(i + 1));
    for (int i = 0; i < 800 && p.m->state() != ModemState::Error; ++i) p.step(50);
    CHECK(p.m->error() == ErrorReason::Unresponsive);
    p.step(p.cfg.error_retry_ms + p.cfg.boot_timeout_ms + 100);
    CHECK(p.m->error() == ErrorReason::BootTimeout);
    CHECK(!p.board.rail && !p.board.key);
    CHECK_EQ(p.board.pulses, 1);
    CHECK_EQ(p.board.last_pulse_ms, 200u);
    CHECK(p.m->msUntilNextWork() > p.cfg.error_retry_ms);
}

TEST(ims_loss_supersedes_stale_query_before_and_after_final_ok) {
    for (bool before : {true,false}) {
        Phone p;
        p.resp["AT+CREG?"] = L("+CREG: 0,2") + L("OK");
        CHECK(p.bootToIdle());
        p.resp["AT+CIREG?"] = "";
        CHECK(p.m->dial(dest));
        p.step(50);
        const auto lost = L("+CIREGU: 0,0");
        p.feed(L("+CIREG: 2,1,15") + (before ? lost + L("OK") : L("OK") + lost));
        p.step(200);
        CHECK_EQ(p.prefix("ATD"), 0);
        CHECK_EQ(p.status(13), "IMS NO");
        CHECK_EQ(p.status(2), "LOCAL / IMS not ready");
        CHECK(!p.board.audio);
    }
}

TEST(ims_query_cannot_span_eps_attachments_or_authorize_after_timeout) {
    for (bool timeout : {false,true}) {
        Phone p;
        CHECK(p.bootToIdle());
        p.resp["AT+CIREG?"] = "";
        CHECK(p.m->dial(dest));
        p.step(100);
        if (!timeout) p.feed(L("+CIREG: 2,1,15") + L("+CEREG: 0") + L("+CEREG: 1") + L("OK"));
        p.step(2900);
        CHECK_EQ(p.prefix("ATD"), 0);
        CHECK(!p.board.audio);
        CHECK(p.m->state() == ModemState::Idle);
    }
}

TEST(ims_query_cannot_span_home_roaming_transition) {
    Phone p;
    CHECK(p.bootToIdle());
    p.resp["AT+CIREG?"] = "";
    CHECK(p.m->dial(dest));
    p.step(100);
    p.feed(L("+CIREG: 2,1,15") + L("+CEREG: 5") + L("OK"));
    p.step(200);
    CHECK_EQ(p.prefix("ATD"), 0);
    CHECK(!p.board.audio);
    CHECK(p.m->state() == ModemState::Idle);
}

TEST(max_silent_clcc_uses_at_before_queued_sms) {
    Phone p;
    CHECK(p.bootToIdle());
    p.resp["AT+CLCC"] = "";
    p.m->onRingIndicator();
    p.step(100);
    CHECK_EQ(p.uart.cmds.back(), "AT+CLCC");
    p.powered = false;
    CHECK(p.m->sendSms(dest,"test",99));
    p.step(12000);
    CHECK(p.m->error() == ErrorReason::Unresponsive);
    CHECK_EQ(p.prefix("AT+CMGS="), 0);
    CHECK(p.tr.find("RAIL OFF") < 0);
    const auto errors = p.events.of(ModemEvent::Type::SmsSendFailed);
    CHECK(errors.size() == 1 && errors.back().id == 99 && !errors.back().flag);
}

TEST(max_idle_clcc_loss_requires_both_lines_and_both_at_timeouts) {
    for (bool low : {false,true}) {
        Phone p;
        CHECK(p.bootToIdle());
        p.board.lines_low=low;
        p.powered=false;
        const auto mark=p.uart.cmds.size();
        p.m->onRingIndicator();
        p.step(8990);
        CHECK_EQ(p.uart.cmds.size(),mark+1);
        CHECK_EQ(p.uart.cmds.back(),"AT+CLCC");
        p.step(2400);
        CHECK_EQ(p.uart.cmds.size(),mark+3);
        CHECK_EQ(p.uart.cmds[mark+1],"AT");
        CHECK_EQ(p.uart.cmds[mark+2],"AT");
        CHECK(p.m->state()==ModemState::Idle);
        p.step(10);
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        CHECK_EQ(p.m->msUntilNextWork(),low ? p.cfg.reg_poll_ms : p.cfg.error_retry_ms);
        p.powered=true;
        p.needs_pwrkey=true;
        p.step(p.cfg.reg_poll_ms+5000);
        if (low) {
            CHECK(p.m->state()==ModemState::Idle);
            CHECK_EQ(p.board.pulses,1);
            CHECK_EQ(p.board.last_pulse_ms,200u);
            p.powered=false;
            p.m->onRingIndicator();
            p.step(11400);
            CHECK(p.m->error()==ErrorReason::Unresponsive);
            CHECK_EQ(p.m->msUntilNextWork(),p.cfg.error_retry_ms);
        } else {
            CHECK(p.m->state()==ModemState::Error && !p.board.pulses);
        }
        CHECK(p.tr.find("RAIL OFF")<0 && !p.forbiddenSeen());
    }
}

TEST(max_input_sensing_is_deadline_only_and_yields_to_uart_before_key) {
    for (int scenario=0; scenario<5; ++scenario) {
        Phone p;
        CHECK(p.bootToIdle());
        p.board.lines_low=true;
        p.powered=false;
        p.m->onRingIndicator();
        for (int i=0; i<3; ++i) {
            p.step(i==0 ? 8990 : 1190);
            CHECK_EQ(p.board.sense_count,i);
            p.step(10);
            CHECK_EQ(p.board.sense_count,i+1);
            // A released RX under weak bias may itself produce NUL.
            p.feed(std::string(1,'\0'));
        }
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        for (int i=0; i<50; ++i) CHECK_EQ(p.m->msUntilNextWork(),p.cfg.reg_poll_ms);
        CHECK_EQ(p.board.sense_count,3);
        p.step(p.cfg.reg_poll_ms+p.cfg.rail_settle_ms+p.cfg.first_probe_timeout_ms+
               p.cfg.pwrkey_release_ms-10);
        CHECK_EQ(p.board.sense_count,3);
        p.step(10);
        CHECK_EQ(p.board.sense_count,4);
        CHECK(!p.board.key && !p.board.pulses);
        if (scenario==0) p.feed(std::string(1,'\0'));
        if (scenario==1) p.feed(L("RING"));
        if (scenario==2) p.feed(L("UNDER-VOLTAGE WARNNING"));
        if (scenario==3) p.feed("RI");
        if (scenario==4) p.board.lines_low=false;
        p.step(250);
        CHECK_EQ(p.board.sense_count,4);
        CHECK_EQ(p.board.pulses,scenario==0 ? 1 : 0);
        if (scenario==0) CHECK_EQ(p.board.last_pulse_ms,200u);
        if (scenario==3) p.feed("NG\r\n");
        if (scenario==1 || scenario==3) CHECK(p.m->state()==ModemState::Incoming);
        CHECK(p.tr.find("RAIL OFF")<0 && !p.forbiddenSeen());
        CHECK_EQ(p.sent("ATA")+p.prefix("ATD")+p.prefix("AT+CMGS="),0);
    }
}

TEST(max_delayed_mt_during_idle_loss_remains_answerable_before_the_key) {
    for (int delay : {9100, 12000, 15000, 16100, 17450}) {
        Phone p;
        CHECK(p.bootToIdle());
        p.board.lines_low=true;
        p.powered=false;
        p.m->onRingIndicator();
        p.step(delay);
        p.powered=true;
        p.board.lines_low=false;
        p.resp["AT+CLCC"]=L("+CLCC: 1,1,4,0,0")+L("OK");
        if (delay==12000) p.feed(L("+CRING: VOICE"));
        else if (delay==15000) p.feed(L("+CLCC: 1,1,4,0,0"));
        else if (delay==16100) p.feed(L("+CLIP: \"1234\",129"));
        else { p.feed("RI"); p.step(10); p.feed("NG\r\n"); }
        CHECK(p.m->state()==ModemState::Incoming);
        CHECK(p.m->answer());
        if (delay==9100 || delay==16100) {
            CHECK_EQ(p.sent("ATA"),0);
            p.feed(L("OK"));
        }
        p.serve();
        CHECK_EQ(p.sent("ATA"),1);
        CHECK(p.m->state()==ModemState::Active && p.board.audio);
        p.resp["AT+CLCC"]=L("OK");
        p.feed(L("NO CARRIER"));
        p.step(7000);
        CHECK(p.m->state()==ModemState::Idle && p.m->registered());
        CHECK(p.tr.find("RAIL OFF")<0 && !p.board.pulses && !p.board.audio);
        CHECK_EQ(p.prefix("ATD")+p.prefix("AT+CMGS="),0);
    }
}

TEST(max_late_call_survives_warm_at_ok_and_an_expiring_health_probe) {
    for (int delay : {10300, 16100}) {
        Phone p;
        CHECK(p.bootToIdle());
        p.board.lines_low=true;
        p.powered=false;
        p.m->onRingIndicator();
        p.step(delay);
        CHECK_EQ(p.uart.cmds.back(),"AT");
        p.board.lines_low=false;
        p.feed((delay==16100 ? L("OK") : std::string()) + L("RING"));
        CHECK(p.m->state()==ModemState::Incoming);
        CHECK(p.m->answer());
        if (delay==10300) {
            CHECK_EQ(p.sent("ATA"),0);
            p.step(1100); // Last unanswered probe expires, a fresh one runs.
            CHECK(p.m->state()==ModemState::Incoming);
            CHECK_EQ(p.uart.cmds.back(),"AT");
            p.feed(L("OK"));
        }
        CHECK_EQ(p.uart.cmds.back(),"ATA");
        p.powered=true;
        p.serve();
        CHECK_EQ(p.sent("ATA"),1);
        CHECK(p.m->state()==ModemState::Active && p.board.audio);
        CHECK(!p.board.pulses && p.tr.find("RAIL OFF")<0);
    }
}

TEST(max_fragment_across_last_health_deadline_vetoes_early_retry_but_preserves_ring) {
    for (bool valid : {false,true}) {
        Phone p;
        CHECK(p.bootToIdle());
        p.board.lines_low=true;
        p.powered=false;
        p.m->onRingIndicator();
        p.step(11390);
        CHECK_EQ(p.uart.cmds.back(),"AT");
        const auto mark=p.uart.cmds.size();
        p.feed("RI");
        p.step(10);
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        CHECK_EQ(p.m->msUntilNextWork(),p.cfg.error_retry_ms);
        p.step(p.cfg.reg_poll_ms+100);
        CHECK(p.m->state()==ModemState::Error && p.uart.cmds.size()==mark);
        p.feed(valid ? "NG\r\n" : "SE\r\n");
        CHECK_EQ(p.sent("ATA"),0);
        if (valid) {
            CHECK(p.m->state()==ModemState::Incoming);
            p.powered=true;
            CHECK(p.m->answer());
            p.serve();
            CHECK_EQ(p.sent("ATA"),1);
            CHECK(p.m->state()==ModemState::Active && p.board.audio);
            p.feed(L("NO CARRIER"));
            p.step(7000);
            CHECK(p.m->state()==ModemState::Idle && p.m->registered());
        } else {
            CHECK(p.m->state()==ModemState::Error && p.uart.cmds.size()==mark);
        }
        CHECK(!p.board.pulses && p.tr.find("RAIL OFF")<0 && !p.forbiddenSeen());
    }
}

TEST(max_ring_after_warm_ok_across_uart_reads_drains_ate0_only_once) {
    for (int split : {0,1,2,3,4}) {
        Phone p;
        CHECK(p.bootToIdle());
        const int echoes=p.sent("ATE0");
        const std::string ring="RING\r\n";
        p.board.lines_low=true;
        p.powered=false;
        p.m->onRingIndicator();
        p.step(16100);
        CHECK_EQ(p.uart.cmds.back(),"AT");
        p.board.lines_low=false;
        const auto mark=p.uart.cmds.size();
        p.feed(L("OK")+ring.substr(0,split));
        p.step(10);
        CHECK_EQ(p.uart.cmds.size(),mark+1);
        CHECK_EQ(p.uart.cmds.back(),"ATE0");
        p.feed(ring.substr(split));
        CHECK(p.m->state()==ModemState::Incoming);
        CHECK_EQ(p.sent("ATA"),0);
        CHECK(p.m->answer());
        CHECK_EQ(p.uart.cmds.size(),mark+1);
        p.feed(L("OK"));
        CHECK_EQ(p.uart.cmds.back(),"ATA");
        p.powered=true;
        p.serve();
        CHECK_EQ(p.sent("ATA"),1);
        CHECK(p.m->state()==ModemState::Active && p.board.audio);
        p.feed(L("NO CARRIER"));
        p.step(7000);
        CHECK_EQ(p.sent("ATE0"),echoes+1);
        CHECK(p.m->state()==ModemState::Idle && p.m->registered() && !p.board.audio);
        CHECK(!p.board.pulses && p.tr.find("RAIL OFF")<0);
        CHECK_EQ(p.prefix("ATD")+p.prefix("AT+CMGS="),0);
    }
}

TEST(max_idle_loss_does_not_override_warning_power_off_or_returning_rx) {
    for (int scenario=0; scenario<5; ++scenario) {
        Phone p;
        CHECK(p.bootToIdle());
        p.board.lines_low=true;
        p.powered=false;
        p.m->onRingIndicator();
        p.step(11400);
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        if (scenario>=3) p.step(p.cfg.reg_poll_ms+2800);
        if (scenario==0 || scenario==3) p.feed(L("OVER-VOLTAGE WARNNING"));
        else if (scenario==1 || scenario==4) p.board.lines_low=false;
        else p.m->powerOff();
        p.step(8500);
        CHECK(!p.board.pulses);
        if (scenario==2) CHECK(!p.board.rail && p.m->state()==ModemState::Off);
        else if (scenario<3) CHECK(p.board.rail && p.m->state()==ModemState::Error);
    }
}

TEST(max_live_clcc_or_call_never_qualifies_as_silent_idle) {
    for (int scenario=0; scenario<4; ++scenario) {
        Phone p;
        CHECK(p.bootToIdle());
        p.board.lines_low=true;
        if (scenario==0) {
            p.m->onRingIndicator();
            p.serve();
            p.step(18000);
            CHECK(p.m->state()==ModemState::Idle && !p.board.pulses);
            continue;
        }
        if (scenario==1) {
            CHECK(p.m->dial(dest));
            p.serve();
        } else {
            p.feed(L("RING"));
            if (scenario==3) { CHECK(p.m->answer()); p.serve(); }
        }
        p.powered=false;
        for (int i=0; i<500 && p.m->state()!=ModemState::Error; ++i) p.step(50);
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        CHECK(p.m->msUntilNextWork() > p.cfg.error_retry_ms-100);
        CHECK_EQ(p.board.sense_count,0);
        CHECK(!p.board.pulses && p.tr.find("RAIL OFF")<0);
    }
}

TEST(max_silent_registration_respects_backoff_until_registration_succeeds) {
    Phone p;
    p.resp["AT+CREG?"]="";
    p.resp["AT+CEREG?"]="";
    const auto base=p.hook;
    bool stalled=false;
    p.hook=[&](const std::string& c)->std::optional<std::string>{
        if (c=="AT+CREG?") stalled=true;
        if (stalled && c=="AT") return "";
        return base(c);
    };
    p.m->start();
    for (int i=0;i<3;++i) {
        for (int j=0;j<240 && p.m->state()!=ModemState::Error;++j) p.step(100);
        CHECK(p.m->error()==ErrorReason::Unresponsive);
        const auto wait=p.m->msUntilNextWork();
        const auto want=i ? p.cfg.error_retry_ms<<i : p.cfg.reg_poll_ms;
        CHECK(wait<=want && wait>want-100);
        if (wait>want) break;
        stalled=false;
        p.step(wait);
        CHECK(p.m->state()==ModemState::Booting);
        CHECK(p.tr.find("RAIL OFF")<0 && p.prefix("AT+CNMP=")==0);
    }
}

TEST(max_silent_registration_checks_uart_and_limits_early_recovery) {
    for (bool eps : {false,true}) {
        Phone p;
        CHECK(p.bootToIdle());
        for (int attempt=0; attempt<2; ++attempt) {
            p.feed(L("+CREG: 0")+L("+CEREG: 0"));
            CHECK(p.m->state()==ModemState::Registering);
            const size_t mark=p.uart.cmds.size();
            p.resp["AT+CREG?"]=eps ? L("+CREG: 1,0")+L("OK") : "";
            p.resp["AT+CEREG?"]="";
            p.step(p.cfg.reg_poll_ms+100);
            CHECK_EQ(p.uart.cmds.back(),eps ? "AT+CEREG?" : "AT+CREG?");
            p.powered=false;
            p.step(8700);
            CHECK_EQ(p.uart.cmds.size(),mark+(eps ? 2u : 1u));
            p.step(2900);
            const auto sent=p.cmdsFrom(mark);
            CHECK_EQ(sent.size(),eps ? 4u : 3u);
            CHECK_EQ(sent[sent.size()-2],"AT");
            CHECK_EQ(sent.back(),"AT");
            CHECK(p.m->error()==ErrorReason::Unresponsive);
            const auto wait=p.m->msUntilNextWork();
            const auto limit=attempt ? p.cfg.error_retry_ms : p.cfg.reg_poll_ms;
            CHECK(wait<=limit && wait>limit-500);
            p.powered=true;
            p.needs_pwrkey=attempt==0;
            p.resp["AT+CREG?"]=L("+CREG: 1,1")+L("OK");
            p.resp["AT+CEREG?"]=L("+CEREG: 1,1")+L("OK");
            p.step(wait+5000);
            CHECK(p.m->state()==ModemState::Idle && p.m->registered());
            CHECK_EQ(p.board.pulses,1);
            CHECK_EQ(p.board.last_pulse_ms,200u);
            CHECK(p.tr.find("RAIL OFF")<0 && !p.forbiddenSeen());
        }
    }
}

TEST(max_silent_registration_respects_replies_alarms_and_power_off) {
    for (int scenario=0; scenario<3; ++scenario) {
        Phone p;
        CHECK(p.bootToIdle());
        p.feed(L("+CEREG: 0")+L("+CREG: 0"));
        p.powered=false;
        p.step(p.cfg.reg_poll_ms+9200);
        CHECK_EQ(p.uart.cmds.back(),"AT");
        if (scenario==0) {
            p.powered=true;
            p.feed(L("OK"));
            p.step(6000);
            CHECK(p.m->state()==ModemState::Idle && p.m->registered());
        } else {
            p.step(2500);
            CHECK(p.m->error()==ErrorReason::Unresponsive);
            if (scenario==1) {
                p.feed(L("OVER-VOLTAGE WARNNING"));
                CHECK(p.m->msUntilNextWork()>p.cfg.error_retry_ms-1000);
            } else p.m->powerOff();
            p.step(8000);
            CHECK(p.m->state()==(scenario==1 ? ModemState::Error : ModemState::Off));
        }
        CHECK(!p.board.pulses);
    }
}

TEST(max_reg_urc_during_query_survives_error_and_supersedes_old_row) {
    for (auto final : {"OK","ERROR"}) {
        Phone p;
        CHECK(p.bootToIdle());
        p.resp["AT+CEREG?"] = "";
        CHECK(p.m->simService(SimAction::Info));
        p.step(1000);
        CHECK_EQ(p.uart.cmds.back(),"AT+CEREG?");
        p.feed(L("+CEREG: 1,1") + L("+CREG: 0") + L("+CEREG: 0"));
        CHECK(!p.m->registered());
        p.feed(L(final));
        CHECK(!p.m->registered());
    }
}

TEST(b15_begin_alone_does_not_connect_a_fallback_call) {
    Phone p;
    p.resp["AT+CIREG?"] = L("+CIREG: 2,0,0") + L("OK");
    CHECK(p.bootToIdle());
    CHECK(p.m->dial(dest));
    p.step(250);
    CHECK_EQ(p.sent(atd), 1);
    p.feed(L("VOICE CALL: BEGIN"));
    p.step(100);
    CHECK(p.m->state() == ModemState::Outgoing);
    p.feed(L("+CLCC: 2,1,0,0,0") + L("+CLCC: 3,0,0,1,0") +
           L("+CLCC: 4,0,0,0,0,\"393000000000\",145"));
    CHECK(p.m->state() == ModemState::Outgoing);
    p.feed(L("+CLCC: 1,0,3,0,0") + L("VOICE CALL: BEGIN"));
    p.step(100);
    CHECK(p.m->state() == ModemState::Outgoing);
    p.feed(L("+CLCC: 1,0,0,0,0"));
    CHECK(p.m->state() == ModemState::Active);
    CHECK(p.board.audio);
    CHECK_EQ(p.sent(atd), 1);
}

TEST(ims_registration_for_nonvoice_services_does_not_authorize_an_lte_only_call) {
    for (const auto* caps : {"4", "\"0E\"", "10"}) {
        Phone p;
        p.records = ctx("saved.example");
        p.resp["AT+CNMP?"] = L("+CNMP: 38") + L("OK");
        p.resp["AT+CIREG?"] = L(std::string("+CIREG: 2,1,") + caps) + L("OK");
        CHECK(p.bootToIdle());
        CHECK(p.m->dial(dest));
        p.step(250);
        CHECK_EQ(p.status(13), "IMS YES");
        CHECK_EQ(p.status(2), "LOCAL / IMS without voice");
        CHECK_EQ(p.prefix("ATD"), 0);
        CHECK(!p.board.audio);
        CHECK(p.m->state() == ModemState::Idle);
    }
}

TEST(ims_voice_or_unspecified_capabilities_preserve_the_normal_voice_path) {
    for (const auto* suffix : {",1", ",5", ",15", ",\"0f\"", "", ",0", ",00"}) {
        Phone p;
        p.records = ctx("saved.example");
        p.resp["AT+CREG?"] = L("+CREG: 0,2") + L("OK");
        p.resp["AT+CIREG?"] = L(std::string("+CIREG: 2,1") + suffix) + L("OK");
        CHECK(p.bootToIdle());
        CHECK(p.m->dial(dest));
        p.step(250);
        CHECK_EQ(p.sent(atd), 1);
        p.feed(L("VOICE CALL: BEGIN"));
        CHECK(p.m->state() == ModemState::Active);
    }
}

TEST(nonvoice_ims_allows_legacy_fallback_but_requires_clcc_even_in_ps_mode) {
    for (int mode : {0, 1, 2, 3}) {
        Phone p;
        p.records = ctx("saved.example");
        p.resp["AT+CNMP?"] = L("+CNMP: 2") + L("OK");
        p.resp["AT+CEMODE?"] = L("+CEMODE: " + std::to_string(mode)) + L("OK");
        p.resp["AT+CIREG?"] = L("+CIREG: 2,1,4") + L("OK");
        CHECK(p.bootToIdle());
        CHECK(p.m->dial(dest));
        p.step(250);
        CHECK_EQ(p.sent(atd), 1);
        CHECK_EQ(p.status(2), mode == 0 || mode == 3 ? "ATD OK / PS mode / wait CLCC" : "ATD OK / wait CLCC");
        p.feed(L("VOICE CALL: BEGIN"));
        CHECK(p.m->state() == ModemState::Outgoing);
        p.feed(L("+CLCC: 1,0,0,0,0"));
        p.step(50); // finish the CLCC query triggered by BEGIN
        CHECK(p.m->state() == ModemState::Active);
        CHECK_EQ(p.prefix("AT+CEMODE=") + p.prefix("AT+CNMP="), 0);
    }
}

TEST(ims_voice_capability_lost_after_dial_requires_a_matching_active_leg) {
    Phone p;
    p.records = ctx("saved.example");
    CHECK(p.bootToIdle());
    CHECK(p.m->dial(dest));
    p.step(250);
    p.feed(L("+CIREGU: 1,4") + L("VOICE CALL: BEGIN"));
    CHECK(p.m->state() == ModemState::Outgoing);
    p.feed(L("+CLCC: 1,0,0,0,0"));
    p.step(50);
    CHECK(p.m->state() == ModemState::Active);
    CHECK_EQ(p.sent(atd), 1);
}

TEST(late_ims_is_seen_after_one_minute_without_a_radio_write) {
    Phone p;
    p.records = ctx("saved.example");
    p.resp["AT+CIREG?"] = L("+CIREG: 2,0,0") + L("OK");
    CHECK(p.bootToIdle());
    p.step(70000);
    CHECK_EQ(p.status(13), "IMS NO");
    p.resp["AT+CIREG?"] = L("+CIREG: 2,1,15") + L("OK");
    p.step(26000);
    CHECK_EQ(p.status(13), "IMS YES");
    const auto reads = p.sent("AT+CIREG?");
    p.step(40000);
    CHECK_EQ(p.sent("AT+CIREG?"), reads);
    CHECK_EQ(p.prefix("AT+CFUN=") + p.prefix("AT+CGDCONT="), 0);
}

TEST(internet_diagnostic_reads_only_cid_one_and_never_writes_on_refresh) {
    Phone p;
    p.records=ctx("saved.example");
    CHECK(p.bootToIdle());
    CHECK_EQ(p.status(15),"saved.example");
    for (const auto& invalid : {ctx("ims"), ctx("mms.test"), ctx("x")+ctx("y")}) {
        p.records=invalid;
        CHECK(p.m->simService(SimAction::Info));
        p.step(250);
        CHECK(p.status(15).empty());
    }
    CHECK_EQ(p.prefix("AT+CFUN=")+p.prefix("AT+CGDCONT="),0);
}

TEST(incoming_after_clcc_final_in_same_buffer_cancels_pending_radio_restart) {
    Phone p;
    p.records=ctx("saved.example");
    p.resp["AT+CIREG?"]=L("+CIREG: 2,0,0")+L("OK");
    CHECK(p.bootToIdle());
    p.resp["AT+CLCC"]="";
    CHECK(p.m->simService(SimAction::AutoApn));
    p.step(100);
    CHECK_EQ(p.uart.cmds.back(),std::string("AT+CLCC"));
    p.feed(L("OK")+L("RING"));
    CHECK(p.m->state()==ModemState::Incoming);
    CHECK_EQ(p.sent("AT+CFUN=0"),0);
    CHECK_EQ(p.prefix("AT+CGDCONT="),0);
    CHECK_EQ(p.status(12),"INTERRUPTED");
}

namespace {
void startCsfbClcc(Phone& p, bool smsOnly = false, int phase = 2) {
    p.records = ctx("saved.example");
    p.resp["AT+CNMP?"] = L("+CNMP: 2") + L("OK");
    p.resp["AT+CEMODE?"] = L("+CEMODE: 2") + L("OK");
    p.resp["AT+CIREG?"] = L(smsOnly ? "+CIREG: 2,1,4" : "+CIREG: 2,0,0") + L("OK");
    CHECK(p.bootToIdle());
    CHECK(p.m->dial(dest));
    p.step(100);
    CHECK_EQ(p.sent(atd), 1);
    CHECK_EQ(p.status(2), "ATD OK / wait CLCC");
    p.feed(L("+CLCC: 1,0," + std::to_string(phase) + ",0,0") + L("+CEREG: 0"));
    p.serve();
    p.board.lines_low = true;
    p.powered = false;
    const int before = p.sent("AT+CLCC");
    for (int i = 0; i < 500 && p.sent("AT+CLCC") == before; ++i) p.step(10);
    CHECK_EQ(p.sent("AT+CLCC"), before + 1);
    CHECK_EQ(p.uart.cmds.back(), "AT+CLCC");
}
}

TEST(max_silent_csfb_dial_keeps_full_probes_then_recovers_once_without_redial) {
    for (bool needsKey : {false, true}) {
        Phone p;
        startCsfbClcc(p, needsKey);
        const auto mark = p.uart.cmds.size();
        for (int i = 0; i < 3; ++i) {
            p.step(i == 0 ? 8990 : 1190);
            CHECK(p.m->state() == ModemState::Outgoing);
            CHECK_EQ(p.board.sense_count, i);
            p.step(10);
            CHECK_EQ(p.board.sense_count, i + 1);
        }
        CHECK_EQ(p.uart.cmds.size(), mark + 2);
        CHECK_EQ(p.uart.cmds[mark], "AT");
        CHECK_EQ(p.uart.cmds[mark + 1], "AT");
        CHECK(p.m->error() == ErrorReason::Unresponsive);
        CHECK_EQ(p.status(11), "ATD / EPS lost / UART lost");
        CHECK_EQ(p.m->msUntilNextWork(), p.cfg.reg_poll_ms);
        CHECK(!p.board.audio && !p.board.key && !p.uart.dtr);
        p.powered = true;
        p.needs_pwrkey = needsKey;
        p.step(p.cfg.reg_poll_ms + 5000);
        CHECK(p.m->state() == ModemState::Idle);
        CHECK_EQ(p.board.pulses, int(needsKey));
        CHECK_EQ(p.board.sense_count, needsKey ? 4 : 3);
        if (needsKey) CHECK_EQ(p.board.last_pulse_ms, 200u);
        CHECK_EQ(p.prefix("ATD"), 1);
        CHECK(p.tr.find("RAIL OFF") < 0);
        CHECK_EQ(p.prefix("AT+CFUN=") + p.prefix("AT+CGDCONT="), 0);
        // A new explicit fallback attempt must still respect the per-SIM guard.
        CHECK(p.m->dial(dest));
        p.step(300);
        CHECK_EQ(p.prefix("ATD"), 1);
    }
}

TEST(max_csfb_dial_one_driven_sample_or_partial_uart_vetoes_early_retry) {
    for (int veto = 0; veto < 4; ++veto) {
        Phone p;
        startCsfbClcc(p);
        for (int i = 0; i < 3; ++i) {
            p.board.lines_low = i != veto;
            p.step(i == 0 ? 9000 : 1200);
            if (i == 0 && veto == 3) p.feed("RI");
        }
        CHECK(p.m->error() == ErrorReason::Unresponsive);
        CHECK_EQ(p.m->msUntilNextWork(), p.cfg.error_retry_ms);
        p.step(p.cfg.reg_poll_ms + 5000);
        CHECK(p.m->state() == ModemState::Error && !p.board.pulses);
        CHECK_EQ(p.prefix("ATD"), 1);
        CHECK(p.tr.find("RAIL OFF") < 0);
    }
}

TEST(max_detach_after_ims_or_unknown_status_never_arms_early_retry) {
    for (auto response : {L("+CIREG: 2,1,1") + L("OK"), L("ERROR"), L("+CIREG: ?") + L("OK")}) {
        Phone p;
        p.resp["AT+CIREG?"] = response;
        CHECK(p.bootToIdle());
        CHECK(p.m->dial(dest));
        p.step(100);
        CHECK_EQ(p.sent(atd), 1);
        p.feed(L("+CLCC: 1,0,2,0,0") + L("+CEREG: 0"));
        p.serve();
        p.board.lines_low = true;
        p.powered = false;
        for (int i = 0; i < 500 && p.m->state() != ModemState::Error; ++i) p.step(10 * 5);
        CHECK(p.m->error() == ErrorReason::Unresponsive);
        CHECK(p.m->msUntilNextWork() > p.cfg.error_retry_ms - 100);
        CHECK_EQ(p.board.sense_count, 0);
        CHECK(!p.board.pulses);
    }
}

TEST(max_csfb_alerting_or_active_leg_never_arms_early_retry) {
    for (int phase : {3, 0}) {
        Phone p;
        startCsfbClcc(p, false, phase);
        CHECK(p.m->state() == (phase == 3 ? ModemState::Outgoing : ModemState::Active));
        p.step(11400);
        CHECK(p.m->error() == ErrorReason::Unresponsive);
        CHECK_EQ(p.m->msUntilNextWork(), p.cfg.error_retry_ms);
        CHECK_EQ(p.board.sense_count, 0);
        CHECK(!p.board.pulses && p.tr.find("RAIL OFF") < 0);
        CHECK_EQ(p.prefix("ATD"), 1);
    }
}

TEST(max_csfb_late_clcc_answer_or_ring_before_key_prevents_pulse) {
    for (bool incoming : {false, true}) {
        Phone p;
        startCsfbClcc(p);
        if (!incoming) {
            p.step(8990);
            p.powered = true;
            p.feed(L("+CLCC: 1,0,0,0,0") + L("OK"));
            p.serve();
            CHECK(p.m->state() == ModemState::Active);
            CHECK_EQ(p.board.sense_count, 0);
        } else {
            p.step(11400);
            CHECK(p.m->error() == ErrorReason::Unresponsive);
            p.step(p.cfg.reg_poll_ms + p.cfg.rail_settle_ms + p.cfg.first_probe_timeout_ms +
                   p.cfg.pwrkey_release_ms);
            CHECK_EQ(p.board.sense_count, 4);
            p.feed(L("RING"));
            p.step(250);
            CHECK(p.m->state() == ModemState::Incoming);
        }
        CHECK(!p.board.key && !p.board.pulses && p.tr.find("RAIL OFF") < 0);
        CHECK_EQ(p.prefix("ATD"), 1);
    }
}

int main() { return jacce_test::runAll(); }
