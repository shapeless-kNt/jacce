#include "FakeModem.h"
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
        // Simulate an older installation that only recorded the SIM identity.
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
