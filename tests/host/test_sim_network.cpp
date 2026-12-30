#include "FakeModem.h"
#include "check.h"

#include <algorithm>
#include <string>

using namespace jacce::modem;
using fake::L;
using fake::Rig;

namespace {
size_t count(const Rig& r, std::string cmd) {
    return std::count(r.uart.cmds.begin(), r.uart.cmds.end(), cmd);
}
struct Captured : ModemLogger {
    std::string data;
    void log(const char* tag, const char* message) override {
        data += std::string(tag) + message + "\n";
    }
};
}

TEST(modem_plain_uart_then_switch_only_when_requested) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK_EQ(count(r, "AT+CATR=1"), 1u);
    CHECK_EQ(count(r, "AT+CMUX=0"), 0u);
    CHECK(!r.m->muxPending() && !r.m->muxReady());
    r.step(3000);
    CHECK(r.m->dtrHigh());
    CHECK(r.m->requestMux());
    CHECK(!r.m->requestMux());
    CHECK(r.m->muxPending());
    r.step(500);
    CHECK(!r.m->muxPending() && r.m->muxReady());
    CHECK_EQ(count(r, "AT+CMUX=0"), 1u);
    CHECK_EQ(count(r, "AT+CATR=4"), 1u);
    CHECK_EQ(count(r, "AT+CMGF=0"), 1u);
    CHECK_EQ(count(r, "ATE0"), 2u);
    CHECK(!r.m->requestMux());
    CHECK(r.m->dial("+393330000000"));
    CHECK(!r.m->requestMux());
    r.step(50);
    CHECK_EQ(count(r, "ATD+393330000000;"), 1u);
    r.feed(L("NO CARRIER"));
    r.step(500);
    CHECK(r.m->state() == ModemState::Idle);
}

TEST(cmux_refusal_preserves_sms_and_voice) {
    Rig r;
    r.resp["AT+CMUX=0"] = L("ERROR");
    CHECK(r.bootToIdle());
    CHECK(r.m->requestMux());
    r.step(100);
    CHECK(!r.m->muxPending() && !r.m->muxReady());
    CHECK_EQ(count(r, "AT+CATR=4"), 0u);
    r.hook = [](const std::string& c) -> std::optional<std::string> {
        if (c.find("AT+CMGS=") == 0) return "\r\n>";
        if (c.find("^Z") != c.npos) return L("+CMGS: 7") + L("OK");
        return {};
    };
    CHECK(r.m->sendSms("+393330000000", "caffè", 23));
    CHECK(!r.m->requestMux());
    r.step(500);
    CHECK_EQ(r.events.of(ModemEvent::Type::SmsSent).size(), 1u);
    r.feed(L("RING"));
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK(!r.m->requestMux());
}

TEST(mux_failure_restarts_once_and_explicit_power_off_wins) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->requestMux());
    r.step(500);
    r.m->disableMuxAndRestart();
    CHECK(!r.m->muxReady() && !r.board.rail);
    r.step(6000);
    CHECK_EQ(count(r, "AT+CATR=1"), 2u);
    CHECK(r.m->state() == ModemState::Idle);
    CHECK(!r.m->requestMux());
    r.m->restart();
    r.m->powerOff();
    r.step(30000);
    CHECK(!r.board.rail);
    CHECK(r.m->state() == ModemState::Off);
}

TEST(sleep_requires_ri_and_urc_delay) {
    for (auto cmd : {"AT+CFGRI=1", "AT+CURCD=100,1"}) {
        Rig r;
        r.resp[cmd] = L("ERROR");
        CHECK(r.bootToIdle());
        r.step(10000);
        CHECK(!r.m->dtrHigh());
        CHECK_EQ(count(r, "AT+CSCLK=1"), 0u);
        r.feed(L("+CRING: VOICE"));
        CHECK(r.m->state() == ModemState::Incoming);
    }
}

TEST(ims_query_and_revision_are_independent_of_registration) {
    Rig r;
    r.resp["AT+CGMR"] = L("+CGMR: B01A7682E") + L("OK");
    r.resp["AT*IMSRCFG=\"switch\""] = L("*IMSRCFG: \"switch\",\"on\"") + L("OK");
    r.resp["AT+CIREG?"] = L("+CIREG: 0,0") + L("OK");
    CHECK(r.bootToIdle());
    auto e = r.events.of(ModemEvent::Type::VoiceService);
    CHECK(!e.empty());
    if (e.empty()) return;
    CHECK_EQ(e.back().text, std::string("B01A7682E"));
    CHECK_EQ(e.back().value, 1);
    CHECK_EQ(e.back().value2, 0);
    r.feed(L("+CIREGU: 1,3"));
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, 1);
    r.resp["AT+CIREG?"] = L("ERROR");
    CHECK(r.m->simService(SimAction::Info));
    r.step(500);
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, -1);
    CHECK(r.m->registered());
    CHECK_EQ(count(r, "AT+CSCA?"), 2u);
    for (const auto& c : r.uart.cmds)
        CHECK(c.find("IMS") == c.npos || c == "AT*IMSRCFG=\"switch\"");
}

TEST(attach_roaming_and_detach_on_each_domain) {
    Rig r;
    CHECK(r.bootToIdle());
    auto e = r.events.of(ModemEvent::Type::Registration);
    CHECK(!e.empty());
    if (e.empty()) return;
    CHECK_EQ(e.back().value, 1);
    CHECK_EQ(e.back().value2, 1);
    r.feed(L("+CEREG: 5"));
    e = r.events.of(ModemEvent::Type::Registration);
    CHECK(e.back().roaming && e.back().registered && e.back().value2 == 5);
    r.feed(L("+CREG: 0"));
    CHECK(r.m->registered());
    r.feed(L("+CEREG: 3"));
    CHECK(!r.m->registered());
    CHECK(!r.m->sendSms("3330000000", "hello", 42));
    r.feed(L("+CEREG: 1"));
    CHECK(r.m->registered());
}

TEST(removal_invalidates_pending_sms_and_late_results) {
    Rig r;
    CHECK(r.bootToIdle());
    r.hook = [](const std::string& c) -> std::optional<std::string> {
        if (c.find("AT+CMGS=") == 0) return "";
        return {};
    };
    CHECK(r.m->sendSms("3330000000", "first", 1));
    CHECK(r.m->sendSms("3330000000", "second", 2));
    r.step(100);
    r.feed(L("+SIMCARD: NOT AVAILABLE"));
    r.feed(L("+CEREG: 1") + L("+CMTI: \"SM\",2") + L("+CMS ERROR: 310"));
    r.step(100);
    CHECK(!r.m->registered() && r.m->state() == ModemState::NoSim);
    CHECK_EQ(count(r, "AT+CMGR=2"), 0u);
    CHECK_EQ(r.events.of(ModemEvent::Type::SmsSendFailed).size(), 2u);
    CHECK_EQ(r.events.of(ModemEvent::Type::SmsSent).size(), 0u);
    r.resp["AT+CICCID"] = L("+CICCID: \"89860318760238610931\"") + L("OK");
    r.feed(L("+CPIN: READY"));
    r.step(500);
    CHECK(r.m->registered() && r.m->state() == ModemState::Idle);
    CHECK_EQ(r.events.of(ModemEvent::Type::SimChecked).size(), 2u);
    CHECK(r.events.of(ModemEvent::Type::SimChecked).back().sim_changed);
    CHECK_EQ(count(r, "AT+CMGF?"), 2u);
    CHECK_EQ(count(r, "<ESC>"), 1u);
}

TEST(pin_puk_numeric_errors_one_attempt_and_refreshed_counts) {
    for (int code : {11,12}) {
        Rig r;
        r.resp["AT+CPIN?"] = L("+CME ERROR: " + std::to_string(code));
        r.resp["AT+SPIC"] = L("+SPIC: 2 , 9 , 3, 10") + L("OK");
        const std::string cmd = code == 11 ? "AT+CPIN=\"4567\"" : "AT+CPIN=\"12345678\",\"4567\"";
        r.resp[cmd] = L("+CME ERROR: 16");
        r.m->start();
        r.step(5000);
        CHECK(r.m->error() == (code == 11 ? ErrorReason::SimPinRequired : ErrorReason::SimPukRequired));
        CHECK(code == 11 ? r.m->simService(SimAction::Pin, "4567") :
                           r.m->simService(SimAction::Puk, "12345678", "4567"));
        r.step(30000);
        CHECK_EQ(count(r, cmd), 1u);
        const auto e = r.events.of(ModemEvent::Type::SimService);
        CHECK_EQ(e.size(), 2u);
        if (e.size() != 2) continue;
        CHECK(e[0].id == 2 && !e[0].flag);
        CHECK(e[1].id == 7 && e[1].flag && e[1].value == 2 && e[1].value2 == 9);
    }
}

TEST(ussd_alphabet_modes_and_strict_validation) {
    int mode;
    std::string value;
    CHECK(parseUssd("+CUSD: 1,\"004300610066006600E8002020AC\",72", mode, value));
    CHECK_EQ(value, std::string("Caffè €"));
    CHECK_EQ(mode, 1);
    CHECK(parseUssd("+CUSD: 0,\"1234\",15", mode, value));
    CHECK_EQ(value, std::string("1234"));
    CHECK(parseUssd("+CUSD: 0,\"1,23 EUR\",15", mode, value));
    CHECK_EQ(value, std::string("1,23 EUR"));
    CHECK(parseUssd("+CUSD: 2", mode, value));
    CHECK(value.empty() && mode == 2);
    CHECK(!parseUssd("+CUSD: 1,\"abc\",15,0", mode, value));
    CHECK(!parseUssd("+CUSD: 1,\"abc\"junk", mode, value));
    CHECK(!parseUssd("+CUSD: 0,\"abc\",400", mode, value));
    CHECK_EQ(imsRegistration("+CIREG: 1"), -1);
    CHECK_EQ(imsRegistration("+CIREG: 0,2"), -1);
    CHECK_EQ(imsSwitch("*IMSRCFG: \"switch\",\"off\""), 0);
}

TEST(trace_excludes_identity_numbers_and_content) {
    Rig r;
    Captured log;
    ModemConfig cfg;
    cfg.at_trace = true;
    r.m = std::make_unique<Modem>(ModemDeps{r.uart,r.clock,r.board,r.sms,*r.sim,r.events,&log},cfg);
    CHECK(r.bootToIdle());
    CHECK(r.m->simService(SimAction::Ussd, "*8765#"));
    r.step(100);
    r.feed(L("+CUSD: 0,\"private message\",15"));
    CHECK(r.m->dial("+393330000000"));
    r.step(100);
    CHECK(!log.data.empty());
    for (auto token : {"3330000000","8765","private message","89860318760238610932","460010222028133"})
        CHECK(log.data.find(token) == log.data.npos);
}

TEST(mux_urc_fallback_all_ports_then_recover_ring_by_polling) {
    Rig r;
    r.resp["AT+CATR=4"] = L("ERROR");
    r.resp["AT+CATR=0"] = L("ERROR");
    CHECK(r.bootToIdle());
    CHECK(r.m->requestMux());
    r.step(100);
    CHECK(r.m->muxReady());
    CHECK_EQ(count(r, "AT+CATR=0"), 1u);
    CHECK_EQ(count(r, "ATS0=000"), 2u);
    r.resp["AT+CLCC"] = L("+CLCC: 1,1,4,0,0") + L("OK");
    r.step(2500);
    CHECK(!r.m->dtrHigh());
    CHECK(r.m->state() == ModemState::Incoming);
}

TEST(three_timeouts_do_not_transmit_the_next_queued_operation) {
    Rig r;
    CHECK(r.bootToIdle());
    r.hook = [](const std::string&) -> std::optional<std::string> { return ""; };
    for (unsigned v = 1; v <= 3; ++v) CHECK(r.m->setVolume(v));
    CHECK(r.m->sendSms("+393330000000", "wait", 42));
    r.step(30000);
    CHECK(r.m->state() == ModemState::Error);
    CHECK_EQ(r.events.of(ModemEvent::Type::SmsSendFailed).size(), 1u);
    for (const auto& c : r.uart.cmds) CHECK(c.find("AT+CMGS=") == c.npos);
}

TEST(switch_off_during_cmux_does_not_restart_the_radio) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->requestMux());
    r.m->powerOff();
    r.step(60000);
    CHECK(r.m->state() == ModemState::Off);
    CHECK(!r.m->muxReady() && !r.m->muxPending() && !r.board.rail);
}

namespace {
std::string statusLine(const Rig& r, unsigned id) {
    std::string result;
    for (const auto& e : r.events.of(ModemEvent::Type::Diagnostics))
        if (e.id == id) result = e.text;
    return result;
}
ModemConfig phoneDefaults() {
    ModemConfig cfg;
    cfg.allow_sleep = false;
    cfg.probe_after_sleep = true;
    cfg.idle_clcc_ms = 3000;
    return cfg;
}
}

TEST(reachability_even_when_catr_works_but_no_ring_or_ri_arrives) {
    Rig r(nullptr, phoneDefaults());
    r.resp["AT+CIREG?"] = L("+CIREG: 0,0") + L("OK");
    CHECK(r.bootToIdle());
    CHECK_EQ(count(r, "AT+CSCLK=0"), 1u);
    CHECK_EQ(count(r, "AT+CSCLK=1"), 0u);
    r.step(61000);
    CHECK(!r.uart.dtr);
    CHECK(count(r,"AT+CLCC") >= 20);
    CHECK_EQ(count(r,"AT+CIREG?"),4u);
    CHECK_EQ(count(r,"ATA"),0u);
    r.resp["AT+CLCC"]=L("+CLCC: 1,1,4,0,0") + L("OK");
    r.step(3100);
    CHECK(r.m->state()==ModemState::Incoming);
    CHECK(!r.board.audio);
    CHECK(r.m->answer());
    r.step(100);
    CHECK_EQ(count(r,"ATA"),1u);
    CHECK(r.m->state()==ModemState::Active);
    CHECK(r.board.audio);
}

TEST(late_ims_registration_probed_without_manually_refreshing) {
    Rig r(nullptr, phoneDefaults());
    r.resp["AT+CIREG?"]=L("+CIREG: 0,0")+L("OK");
    CHECK(r.bootToIdle());
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2,0);
    r.resp["AT+CIREG?"]=L("+CIREG: 0,1")+L("OK");
    r.step(6000);
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2,1);
    r.step(60000);
    CHECK_EQ(count(r,"AT+CIREG?"),2u);
    CHECK(!r.forbiddenSeen());
}

TEST(radio_diagnostics_never_change_a_profile_on_read) {
    Rig r(nullptr, phoneDefaults());
    CHECK(r.bootToIdle());
    CHECK(!r.m->simService(SimAction::AutoNetwork));
    r.resp["AT+CNSMOD?"]=L("+CNSMOD: 0,8")+L("OK");
    r.resp["AT+CNMP?"]=L("+CNMP: 38")+L("OK");
    r.resp["AT+CBC"]=L("+CBC: 3.749V")+L("OK");
    r.resp["AT+CLCK=\"FD\",2"]=L("+CLCK: 0")+L("OK");
    r.resp["AT+CSMS?"]=L("+CSMS: 0,1,1,1")+L("OK");
    r.resp["AT+CGSMS?"]=L("+CGSMS: 3")+L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(300);
    CHECK_EQ(statusLine(r,4),std::string("LTE / LTE only / 3.749V"));
    CHECK_EQ(statusLine(r,5),std::string("FDN=0 MO=1 SMS=3"));
    CHECK_EQ(count(r,"AT+CNMP=2"),0u);
    for(const auto& c : r.uart.cmds) {
        if (c.rfind("AT+CLCK=",0)==0) CHECK(c=="AT+CLCK=\"FD\",2");
        CHECK(c.rfind("AT+CPIN=",0)!=0 && c.rfind("AT+CSCA=",0)!=0 && c.rfind("AT+CGSMS=",0)!=0);
    }
    CHECK(!r.m->simService(SimAction::AutoNetwork,"1234"));
    r.resp["AT+CNMP?"]=L("+CNMP: 2")+L("OK");
    CHECK(r.m->simService(SimAction::AutoNetwork));
    CHECK(!r.m->simService(SimAction::AutoNetwork));
    r.step(300);
    CHECK_EQ(count(r,"AT+CNMP=2"),1u);
    CHECK_EQ(statusLine(r,4),std::string("LTE / AUTO / 3.749V"));
    CHECK(!r.m->simService(SimAction::AutoNetwork));
    bool ok = false;
    for (const auto& e : r.events.of(ModemEvent::Type::SimService)) if(e.id==8) ok=e.flag;
    CHECK(ok);
}

TEST(unavailable_or_bad_diagnostics_never_enable_a_change) {
    Rig r(nullptr, phoneDefaults());
    CHECK(r.bootToIdle());
    r.resp["AT+CNMP?"]=L("+CNMP: 38,13")+L("OK");
    r.resp["AT+CNSMOD?"]=L("+CNSMOD: 0,99")+L("OK");
    r.resp["AT+CBC"]=L("+CBC: 393331234567")+L("OK");
    r.resp["AT+CSMS?"]=L("+CSMS: 0,1,9,1")+L("OK");
    r.resp["AT+CGSMS?"]=L("ERROR");
    CHECK(r.m->simService(SimAction::Info));
    r.step(500);
    CHECK_EQ(statusLine(r,4),std::string("? / ? / ?"));
    CHECK_EQ(statusLine(r,5),std::string("FDN=? MO=? SMS=?"));
    CHECK(!r.m->simService(SimAction::AutoNetwork));
    r.resp["AT+CNMP?"]=L("+CNMP: 13")+L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(500);
    r.feed(L("+SIMCARD: REMOVED"));
    CHECK(!r.m->simService(SimAction::AutoNetwork));
    CHECK_EQ(count(r,"AT+CNMP=2"),0u);
}

TEST(transient_command_timeouts_do_not_cut_power_if_at_is_alive) {
    Rig r;
    CHECK(r.bootToIdle());
    r.hook=[](const std::string& c)->std::optional<std::string>{
        if (c.rfind("AT+CLVL=",0)==0) return std::string();
        return std::nullopt;
    };
    for(int i=1;i<=3;++i) CHECK(r.m->setVolume(i));
    r.step(29500);
    CHECK(r.m->state()==ModemState::Idle);
    CHECK(r.m->registered());
    CHECK_EQ(statusLine(r,0),std::string("UART probe / AT OK"));
    CHECK(r.tr.find("RAIL OFF")<0);
    CHECK_EQ(count(r,"AT+CPIN?"),1u);
}

TEST(unexpected_restart_drops_queued_operations_and_keeps_rail) {
    Rig r(nullptr, phoneDefaults());
    CHECK(r.bootToIdle());
    r.resp["AT+CMGS=23"] = "\r\n>";
    CHECK(r.m->sendSms("+46708251358","hellohello",42));
    r.step(50);
    CHECK(r.m->dial("+393330000000"));
    r.feed(L("RDY")+L("+CPIN: READY")+L("SMS DONE")+L("PB DONE"));
    r.step(2500);
    CHECK(r.m->state()==ModemState::Idle);
    CHECK_EQ(count(r,"AT+CMGS=23"),1u);
    CHECK_EQ(count(r,"ATD+393330000000;"),0u);
    CHECK_EQ(count(r,"AT+CPIN?"),2u);
    CHECK(r.tr.find("RAIL OFF")<0);
    auto failed=r.events.of(ModemEvent::Type::SmsSendFailed);
    CHECK(failed.size()==1 && failed[0].flag && failed[0].id==42);
    CHECK_EQ(statusLine(r,0),std::string("RDY / modem reboot"));
    CHECK(!r.board.audio);
}

TEST(network_lost_and_recovered_is_not_a_modem_restart) {
    Rig r(nullptr, phoneDefaults());
    CHECK(r.bootToIdle());
    r.feed(L("+CREG: 2")+L("+CEREG: 0"));
    CHECK(r.m->state()==ModemState::Registering);
    CHECK(!r.m->registered());
    r.feed(L("+CREG: 1"));
    r.step(500);
    CHECK(r.m->state()==ModemState::Idle);
    CHECK(statusLine(r,0).empty());
    CHECK(r.tr.find("RAIL OFF")<0);
    CHECK_EQ(count(r,"AT+CPIN?"),1u);
}

TEST(supply_warning_is_not_a_software_restart) {
    for(auto line : {"UNDER-VOLTAGE WARNNING", "UNDER-VOLTAGE WARNING", "OVER-VOLTAGE WARNING"}) {
        Rig r(nullptr, phoneDefaults());
        CHECK(r.bootToIdle());
        r.feed(L(line));
        CHECK(r.m->state()==ModemState::Idle);
        CHECK(r.tr.find("RAIL OFF")<0);
        const auto msg = std::string(line[0]=='U'?"VBAT LOW":"VBAT HIGH");
        CHECK_EQ(statusLine(r,0),msg);
        r.feed(L(std::string(line)+" POWER DOWN"));
        CHECK(r.m->state()==ModemState::Off);
        CHECK(!r.board.rail);
        CHECK_EQ(statusLine(r,0),msg+" / POWER DOWN");
        r.step(90000);
        CHECK(!r.board.rail);
    }
}

TEST(ims_retry_survives_slow_initial_operator_lookup) {
    Rig r(nullptr, phoneDefaults());
    r.resp["AT+COPS?"] = "";
    r.resp["AT+CIREG?"] = L("+CIREG: 0,0")+L("OK");
    CHECK(r.bootToIdle());
    r.step(7200);
    CHECK_EQ(count(r,"AT+CIREG?"),0u);
    r.feed(L("+COPS: 0,0,\"Test\",7")+L("OK"));
    r.step(250);
    CHECK_EQ(count(r,"AT+CIREG?"),1u);
    r.resp["AT+CIREG?"]=L("+CIREG: 0,1")+L("OK");
    r.step(4000);
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2,1);
}

TEST(radio_change_cannot_run_during_a_call_or_retry_itself) {
    Rig r(nullptr, phoneDefaults());
    CHECK(r.bootToIdle());
    r.resp["AT+CNMP?"]=L("+CNMP: 38")+L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(100);
    r.feed(L("RING"));
    CHECK(!r.m->simService(SimAction::AutoNetwork));
    CHECK_EQ(count(r,"AT+CNMP=2"),0u);
    r.feed(L("NO CARRIER"));
    r.step(200);
    r.resp["AT+CNMP=2"]="";
    CHECK(r.m->simService(SimAction::AutoNetwork));
    r.step(10200);
    CHECK_EQ(r.uart.cmds.back(),std::string("AT+CNMP=2"));
    r.feed(L("+CME ERROR: 3"));
    r.step(10000);
    bool failed=false;
    for(const auto& e:r.events.of(ModemEvent::Type::SimService))if(e.id==8)failed=!e.flag && e.value==3;
    CHECK(failed);
    CHECK_EQ(count(r,"AT+CNMP=2"),1u);
    CHECK_EQ(count(r,"AT+CNMP?"),2u);
    CHECK_EQ(count(r,"AT+CPIN?"),1u);
    CHECK(statusLine(r,4).find("LTE only")!=std::string::npos);
}

TEST(ims_no_does_not_block_submit_dial_or_incoming) {
    Rig r(nullptr, phoneDefaults());
    r.resp["AT*IMSRCFG=\"switch\""] = L("*IMSRCFG: \"switch\",\"on\"") + L("OK");
    r.resp["AT+CIREG?"] = L("+CIREG: 0,0")+L("OK");
    r.resp["AT+CMGS=23"] = "\r\n>";
    CHECK(r.bootToIdle());
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2,0);
    CHECK(r.m->sendSms("+46708251358","hellohello",42));
    r.step(100);
    r.feed(L("+CMGS: 3")+L("OK"));
    CHECK_EQ(r.events.of(ModemEvent::Type::SmsSent).size(),1u);
    CHECK(r.m->dial("+393330000000"));
    r.step(100);
    CHECK_EQ(count(r,"ATD+393330000000;"),1u);
    r.feed(L("NO CARRIER"));
    r.step(200);
    r.feed(L("RING"));
    CHECK(r.m->state()==ModemState::Incoming);
    CHECK(r.m->answer());
    r.step(200);
    CHECK_EQ(count(r,"ATA"),1u);
    CHECK_EQ(count(r,"AT+CPIN?"),1u);
}

TEST(max_eps_loss_and_return_with_gsm_still_registered) {
    Rig r(nullptr, phoneDefaults());
    r.resp["AT+CIREG?"] = L("+CIREG: 0,1") + L("OK");
    CHECK(r.bootToIdle());
    r.step(6500);
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, 1);
    const auto queries = count(r, "AT+CIREG?");
    r.feed(L("+CEREG: 2"));
    CHECK(r.m->state()==ModemState::Idle && r.m->registered());
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, -1);
    r.step(8000);
    CHECK_EQ(count(r, "AT+CIREG?"), queries);
    r.resp["AT+CIREG?"] = L("+CIREG: 0,0") + L("OK");
    r.feed(L("+CEREG: 1"));
    r.step(5500);
    CHECK_EQ(count(r, "AT+CIREG?"), queries + 1);
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, 0);
    r.resp["AT+CIREG?"] = L("+CIREG: 0,1") + L("OK");
    r.step(5500);
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, 1);
    r.step(60000);
    CHECK_EQ(count(r, "AT+CIREG?"), queries + 2);
    CHECK_EQ(r.board.pulses, 0);
    CHECK(!r.forbiddenSeen());
}

namespace {
ModemConfig maxPowerConfig() {
    auto cfg = phoneDefaults();
    cfg.power_down_guard_ms = 2300;
    cfg.restart_off_ms = 2300;
    cfg.guard_manual_restart = true;
    return cfg;
}
}

TEST(max_off_during_cmux_uses_the_confirmed_at_path_and_shutdown_guard) {
    for (bool accepted : {false, true}) {
        Rig r(nullptr, maxPowerConfig());
        CHECK(r.bootToIdle());
        r.resp["AT+CMUX=0"] = L(accepted ? "OK" : "ERROR");
        const auto mark = r.uart.cmds.size();
        CHECK(r.m->requestMux());
        CHECK_EQ(count(r, "AT+CMUX=0"), 1u);
        r.m->powerOff();
        CHECK(r.board.rail);
        CHECK_EQ(count(r, "AT+CPOF"), 0u);
        r.serve();
        CHECK_EQ(r.uart.mux_entered, accepted ? 1 : 0);
        CHECK_EQ(r.uart.cmds.size(), mark + 2);
        CHECK_EQ(r.uart.cmds.back(), std::string("AT+CPOF"));
        CHECK(!r.m->muxReady());
        r.clock.t += r.cfg.power_down_guard_ms - 1;
        r.m->tick();
        CHECK(r.board.rail);
        ++r.clock.t;
        r.m->tick();
        CHECK(!r.board.rail && r.m->state() == ModemState::Off);
        r.step(6000);
        CHECK_EQ(count(r, "AT+CPOF"), 1u);
        CHECK_EQ(std::count(r.tr.ev.begin(), r.tr.ev.end(), "RAIL ON"), 1);
    }
}

TEST(max_off_never_sends_plain_at_after_ambiguous_cmux_transition) {
    for (bool silent : {false, true}) {
        Rig r(nullptr, maxPowerConfig());
        CHECK(r.bootToIdle());
        r.resp["AT+CMUX=0"] = silent ? std::string() : L("OK");
        r.uart.mux_ok = false;
        CHECK(r.m->requestMux());
        r.m->powerOff();
        r.serve();
        if (silent) r.step(9000);
        CHECK_EQ(r.uart.mux_entered, silent ? 0 : 1);
        CHECK_EQ(r.uart.cmds.back(), std::string("AT+CMUX=0"));
        CHECK(!r.board.rail && r.m->state() == ModemState::Off);
    }
}

TEST(max_ring_during_cmux_remains_answerable_without_a_power_request) {
    Rig r(nullptr, maxPowerConfig());
    CHECK(r.bootToIdle());
    r.resp["AT+CMUX=0"] = L("RING") + L("OK");
    r.resp["AT+CLCC"] = L("+CLCC: 1,1,4,0,0") + L("OK");
    CHECK(r.m->requestMux());
    r.serve();
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK(r.m->answer());
    r.serve();
    CHECK_EQ(count(r, "ATA"), 1u);
    CHECK_EQ(count(r, "AT+CPOF"), 0u);
    CHECK(r.board.rail && r.board.audio && r.m->state() == ModemState::Active);
}

TEST(max_manual_start_and_restart_share_the_original_cut_even_across_wrap) {
    for (const uint32_t cut : {0u, UINT32_MAX - 1000u}) {
        Rig r(nullptr, maxPowerConfig());
        r.clock.t = cut;
        r.m->start();
        CHECK(r.board.rail && r.m->state() == ModemState::Booting);
        r.m->restart();
        CHECK(!r.board.rail);
        CHECK_EQ(r.m->msUntilNextWork(), 2300u);
        r.clock.t += 700;
        r.m->start();
        CHECK_EQ(r.m->msUntilNextWork(), 1600u);
        r.clock.t += 600;
        r.m->restart();
        CHECK_EQ(r.m->msUntilNextWork(), 1000u);
        r.clock.t += 999;
        r.m->start();
        r.m->tick();
        CHECK_EQ(r.m->msUntilNextWork(), 1u);
        CHECK(!r.board.rail && !r.board.key && r.uart.cmds.empty());
        CHECK_EQ(std::count(r.tr.ev.begin(), r.tr.ev.end(), "RAIL OFF"), 1);
        ++r.clock.t;
        CHECK_EQ(r.m->msUntilNextWork(), 0u);
        r.m->tick();
        CHECK(r.board.rail && r.m->state() == ModemState::Booting);
        CHECK_EQ(std::count(r.tr.ev.begin(), r.tr.ev.end(), "RAIL ON"), 2);
        CHECK(r.uart.cmds.empty());
    }
}

TEST(max_cancelling_a_pending_start_keeps_the_cut_time_without_auto_power_on) {
    Rig r(nullptr, maxPowerConfig());
    r.m->start();
    r.m->powerOff(); // During boot, raw cut without CPOF.
    r.clock.t += 900;
    r.m->start();
    CHECK_EQ(r.m->msUntilNextWork(), 1400u);
    r.m->powerOff();
    CHECK_EQ(r.m->msUntilNextWork(), UINT32_MAX);
    r.clock.t += 500;
    r.m->start();
    CHECK_EQ(r.m->msUntilNextWork(), 900u);
    r.m->powerOff();
    r.step(3000);
    CHECK(!r.board.rail && r.m->state() == ModemState::Off);
    r.m->start();
    CHECK(r.board.rail);
    r.m->powerOff();
    r.clock.t += 0x80000010u;
    r.m->restart(); // A long off interval must not be interpreted as a future cut.
    CHECK(r.board.rail);
}

TEST(max_post_cut_delay_is_additional_to_cpof_and_accepts_a_deferred_start) {
    Rig r(nullptr, maxPowerConfig());
    CHECK(r.bootToIdle());
    r.m->powerOff();
    r.serve();
    CHECK_EQ(count(r, "AT+CPOF"), 1u);
    r.clock.t += 2299;
    r.m->tick();
    CHECK(r.board.rail);
    ++r.clock.t;
    r.m->tick();
    CHECK(!r.board.rail && r.m->state() == ModemState::Off);
    r.m->restart(); // Exercise the pending power request after shutdown.
    CHECK_EQ(r.m->msUntilNextWork(), 2300u);
    r.clock.t += 2299;
    r.m->tick();
    CHECK(!r.board.rail);
    ++r.clock.t;
    r.m->tick();
    CHECK(r.board.rail);
    CHECK_EQ(std::count(r.tr.ev.begin(), r.tr.ev.end(), "RAIL OFF"), 1);
}

TEST(default_board_manual_start_does_not_inherit_the_max_guard) {
    Rig r;
    r.m->start();
    r.m->powerOff();
    CHECK(!r.board.rail);
    r.m->start();
    CHECK(r.board.rail);
    r.m->restart();
    CHECK_EQ(r.m->msUntilNextWork(), r.cfg.restart_off_ms);
}

TEST(max_shutdown_leaves_rail_powered_after_cpof_and_ignores_trailing_data) {
    for (bool silence : {false,true}) {
        auto cfg = phoneDefaults();
        cfg.power_down_guard_ms = 2300;
        Rig r(nullptr, cfg);
        CHECK(r.bootToIdle());
        r.resp["AT+CPOF"] = silence ? std::string() : L("OK");
        r.m->powerOff();
        r.step(silence ? 9100 : 100);
        CHECK(r.board.rail);
        CHECK(r.m->msUntilNextWork() <= 2300u);
        CHECK(!r.m->dial("12345"));
        CHECK(!r.m->sendSms("12345", "test", 4));
        r.feed(L("RING") + L("RDY"));
        r.step(2000);
        CHECK(r.board.rail && r.m->state() != ModemState::Incoming);
        r.step(500);
        CHECK(r.m->state()==ModemState::Off && !r.board.rail);
        CHECK_EQ(count(r, "AT+CPOF"), 1u);
        CHECK_EQ(r.uart.cmds.back(), std::string("AT+CPOF"));
    }
}


TEST(max_call_interruption_preserves_modem_or_sim_cause_without_redial) {
    // Check both setup (no final reply yet) and a call with a live audio path.
    // These are synthetic URCs, not a diagnosis of a physical power fault.
    struct Drop { const char* line; const char* cause; };
    const Drop drops[] = {
        {"RDY", "modem reboot"},
        {"^SYSSTART", "modem reboot"},
        {"NORMAL POWER DOWN", "POWER DOWN"},
        {"POWERD DOWN", "POWER DOWN"},
        {"POWERED DOWN", "POWER DOWN"},
        {"POWER DOWN", "POWER DOWN"},
        {"UNDER-VOLTAGE WARNNING POWER DOWN", "VBAT LOW"},
        {"UNDER-VOLTAGE POWER DOWN", "VBAT LOW"},
        {"OVER-VOLTAGE WARNING POWER DOWN", "VBAT HIGH"},
        {"OVER-VOLTAGE POWER DOWN", "VBAT HIGH"},
        {"+CPIN: NOT INSERTED", "SIM lost"},
        {"+SIMCARD: REMOVED", "SIM lost"},
    };
    for (bool incoming : {false, true}) for (bool connected : {false, true}) {
        for (const auto& drop : drops) {
            Rig r(nullptr, phoneDefaults());
            r.resp["AT+CGMM"] = L("A7682E") + L("OK");
            r.resp["AT+CIREG?"] = L("+CIREG: 0,0") + L("OK");
            CHECK(r.bootToIdle());
            const std::string dial = "ATD+390000000000;";
            r.resp[incoming ? "ATA" : dial] = connected ? L("OK") : "";
            if (incoming) {
                r.feed(L("RING"));
                CHECK(r.m->answer());
            } else {
                CHECK(r.m->dial("+390000000000"));
            }
            r.step(100);
            if (connected && !incoming) r.feed(L("+CLCC: 1,0,0,0,0"));
            CHECK(r.m->state() == (connected ? ModemState::Active :
                                   incoming ? ModemState::Incoming : ModemState::Outgoing));
            const auto expected = std::string(incoming ? "ATA " : "ATD ") + drop.cause;
            for (char c : L(drop.line)) r.feed(std::string(1, c));
            CHECK_EQ(statusLine(r, 2), expected);
            CHECK(!r.board.audio);
            // A late final from the old transaction must not undo the diagnosis.
            if (!connected) r.feed(L("OK"));
            r.step(12000);
            CHECK_EQ(statusLine(r, 2), expected);
            CHECK_EQ(count(r, "AT+CEER"), 0u);
            CHECK_EQ(count(r, dial), incoming ? 0u : 1u);
            CHECK_EQ(count(r, "ATA"), incoming ? 1u : 0u);
            const auto calls = r.events.of(ModemEvent::Type::Call);
            CHECK_EQ(std::count_if(calls.begin(), calls.end(), [](const ModemEvent& e) {
                return e.call_phase == CallPhase::Ended;
            }), 1);
            CHECK(!r.board.audio);
        }
    }
}

TEST(max_call_rejection_still_reports_network_cause) {
    Rig r(nullptr, phoneDefaults());
    r.resp["AT+CGMM"] = L("A7682E") + L("OK");
    r.resp["ATD+390000000000;"] = L("+CME ERROR: 30");
    r.resp["AT+CEER"] = L("+CEER: \"31 Normal unspecified\"") + L("OK");
    CHECK(r.bootToIdle());
    CHECK(r.m->dial("+390000000000"));
    r.step(1000);
    CHECK_EQ(statusLine(r, 2), std::string("ATD CME 30 / CEER 31"));
    CHECK_EQ(count(r, "AT+CEER"), 1u);
    CHECK_EQ(count(r, "ATD+390000000000;"), 1u);
    CHECK(!r.board.audio);
}

TEST(max_automatic_identity_ims_and_network_avoid_subscriber_data) {
    Rig r(nullptr,phoneDefaults());
    r.resp["AT+CGMM"]=L("A7682E")+L("OK");
    r.resp["AT+CGMR"]=L("+CGMR: B01A7682E")+L("OK");
    r.resp["AT+SIMCOMATI"]=L("Manufacturer: SIMCOM")+L("Model: A7682E")+
          L("Revision: A011B13A7682M7_230909")+L("IMEI: 123451234512345")+L("OK");
    r.resp["AT*IMSREAD"]=L("IMS VERSION: \"20211109_SIMCOM_1103\"")+L("OK");
    r.resp["AT*IMSRCFG=\"switch\""]=L("*IMSRCFG: \"SWITCH\",\"ON\"")+L("OK");
    r.resp["AT+CIREG?"]=L("+CIREG: 2,1,5")+L("OK");
    int n = 0;
    r.hook=[&](const std::string& c)->std::optional<std::string>{
        if(c=="AT+COPS?")return L(++n==1?"+COPS: 0,2,\"310260\",7":"+COPS: 0,0,\"Test Net\",7")+L("OK");
        return {};
    };
    CHECK(r.bootToIdle());
    CHECK_EQ(count(r,"AT+COPS=3,2"),1u);
    CHECK_EQ(count(r,"AT+COPS=3,0"),1u);
    CHECK_EQ(statusLine(r,7),std::string("310260"));
    CHECK_EQ(statusLine(r,6),std::string("20211109_SIMCOM_1103"));
    CHECK_EQ(r.events.of(ModemEvent::Type::Operator).back().text,std::string("Test Net"));
    const auto v = r.events.of(ModemEvent::Type::VoiceService);
    CHECK_EQ(v.back().text,std::string("A011B13A7682M7_230909"));
    CHECK(v.back().value==1 && v.back().value2==1 && v.back().id==6);
    for(const auto& e:v) CHECK(e.text.find("123451234512345")==std::string::npos);
    CHECK(!r.m->simService(SimAction::EnableIms));
    r.feed(L("+CIREGU: 1,4"));
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().id,5u);
    r.feed(L("+CIREGU: 1"));
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().id,0u);
    CHECK_EQ(imsCapabilities("+CIREGU: 0,1"),-1);
    CHECK_EQ(imsCapabilities("+CIREG: 2,1,\"0f\""),15);
    CHECK_EQ(imsCapabilities("+CIREG: 2,1,zz"),-1);
    CHECK_EQ(imsCapabilities("+CIREG: 2,1,00"),-1);
    CHECK_EQ(imsCapabilities("+CIREG: 2,1"),-1);
}

TEST(max_short_revision_fallback_and_malformed_ims) {
    Rig r(nullptr,phoneDefaults());
    r.resp["AT+CGMM"]=L("A7682E")+L("OK");
    r.resp["AT+SIMCOMATI"]=L("IMEI: 123451234512345")+L("OK");
    r.resp["ATI"]=L("Revision: A7682M7_V1.11.1")+L("IMEI: 123451234512345")+L("OK");
    r.resp["AT*IMSREAD"]=L("IMS VERSION: 123451234512345")+L("OK");
    r.resp["AT*IMSRCFG=\"switch\""]=L("*IMSRCFG: \"SWITCH\",\"other\"")+L("OK");
    CHECK(r.bootToIdle());
    const auto v = r.events.of(ModemEvent::Type::VoiceService);
    CHECK_EQ(v.back().text,std::string("A7682M7_V1.11.1"));
    CHECK_EQ(statusLine(r,6),std::string("?"));
    CHECK(!r.m->simService(SimAction::EnableIms));
    CHECK_EQ(count(r,"AT*IMSCFG=\"switch\",on"),0u);
    r.feed(L("+CREG: 9")+L("+CEREG: 0"));
    CHECK(r.m->registered());
    r.feed(L("+CREG: 10"));
    CHECK(r.m->registered() && r.events.of(ModemEvent::Type::Registration).back().roaming);
}

TEST(max_ims_explicit_opt_in_verifies_the_readback_without_claiming_service) {
    for(bool accepted : {false,true}) for(bool changed : {false,true}) {
        Rig r(nullptr,phoneDefaults());
        r.resp["AT+CGMM"]=L("A7682E")+L("OK");
        const std::string read="AT*IMSRCFG=\"switch\"",enable="AT*IMSCFG=\"switch\",on";
        r.resp[read]=L("*IMSRCFG: \"SWITCH\",\"off\"")+L("OK");
        r.resp["AT+CIREG?"]=L("+CIREG: 0,0")+L("OK");
        r.resp[enable]=accepted?L("OK"):L("ERROR");
        CHECK(r.bootToIdle());
        CHECK(r.m->simService(SimAction::Info));
        r.step(500);
        CHECK_EQ(count(r,enable),0u);
        CHECK(!r.m->simService(SimAction::EnableIms,"1"));
        CHECK(r.m->simService(SimAction::EnableIms));
        CHECK(r.m->autoNetworkPending());
        CHECK(!r.m->simService(SimAction::EnableIms));
        if(changed) r.resp[read]=L("*IMSRCFG: \"switch\",\"on\"")+L("OK");
        r.step(500);
        CHECK_EQ(count(r,enable),1u);
        CHECK(!r.m->autoNetworkPending());
        auto v = r.events.of(ModemEvent::Type::VoiceService).back();
        CHECK(v.value==int(changed) && v.value2==0);
        bool seen=false;
        for(const auto& e:r.events.of(ModemEvent::Type::SimService))if(e.id==9){CHECK(e.flag==(accepted&&changed));seen=true;}
        CHECK(seen);
        for(const auto& c:r.uart.cmds)CHECK(c.find("FOTA")==c.npos && c!="AT+CRESET" && c.find("AT*PROD")==c.npos);
    }
}

TEST(max_sms_only_does_not_fake_a_normal_voice_domain) {
    for (bool eps : {true,false}) for (int code : {6,7}) {
        Rig r(nullptr,phoneDefaults());
        r.resp["AT+CGMM"]=L("+CGMM: \"A7682E\"")+L("OK");
        r.resp["AT+CIREG?"]=L("+CIREG: 0,0")+L("OK");
        CHECK(r.bootToIdle());
        CHECK_EQ(count(r,"AT+SIMCOMATI"),1u);
        r.feed(L("+CREG: "+std::to_string(eps?0:code)) + L("+CEREG: "+std::to_string(eps?code:0)));
        CHECK(r.m->registered());
        CHECK(!r.m->dial("+390000000000"));
        CHECK_EQ(statusLine(r, 2),std::string("LOCAL / SMS only"));
        CHECK_EQ(count(r,"ATD+390000000000;"),0u);
        if (eps) {
            // State machine only. FakeModem has no serial port or radio.
            CHECK(r.m->dial("112"));
        } else {
            r.feed(L("+CEREG: 1")+L("+CIREGU: 1,5"));
            CHECK(r.m->dial("+390000000000"));
        }
    }
}

namespace {
void voiceReplies(Rig& r) {
    r.resp["AT+CGMM"] = L("A7682E") + L("OK");
    r.resp["AT+CIREG?"] = L("+CIREG: 0,0") + L("OK");
    r.resp["AT+CIREP?"] = L("+CIREP: 0,1,0") + L("OK");
    r.resp["AT+CAVIMS?"] = L("+CAVIMS: 0") + L("OK");
    r.resp["AT+CEMODE?"] = L("+CEMODE: 2") + L("OK");
}
}

TEST(max_switches_carrier_without_detach_and_rechecks_ims_after_stale_reply) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    bool numeric = false, away = false;
    r.hook = [&](const std::string& c)->std::optional<std::string> {
        if (c=="AT+COPS=3,2") numeric = true;
        if (c=="AT+COPS=3,0") numeric = false;
        if (c!="AT+COPS?") return {};
        if (numeric) return L(away ? "+COPS: 0,2,\"00102\",7" : "+COPS: 0,2,\"00101\",7")+L("OK");
        return L(away ? "+COPS: 0,0,\"Guest\",7" : "+COPS: 0,0,\"Home\",7")+L("OK");
    };
    CHECK(r.bootToIdle());
    CHECK_EQ(statusLine(r, 7), std::string("00101"));
    // Let the first delayed read straddle a direct home -> roaming handover.
    r.resp["AT+CIREG?"] = "";
    r.step(5000);
    CHECK_EQ(r.uart.cmds.back(), std::string("AT+CIREG?"));
    away = true;
    r.feed(L("+CIREG: 2,1,1")+L("+CEREG: 5")+L("OK"));
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, -1);
    const auto reads = count(r, "AT+CIREG?");
    r.resp["AT+CIREG?"] = L("+CIREG: 2,1,5")+L("OK");
    r.step(5500);
    CHECK_EQ(count(r, "AT+CIREG?"), reads+1);
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, 1);
    CHECK_EQ(statusLine(r, 7), std::string("00102"));
    CHECK_EQ(r.events.of(ModemEvent::Type::Operator).back().text, std::string("Guest"));
    r.feed(L("+CEREG: 5"));
    r.step(120);
    CHECK_EQ(count(r, "AT+COPS?"), 4u);
    away = false;
    r.feed(L("+CEREG: 1"));
    r.step(300);
    CHECK_EQ(statusLine(r, 7), std::string("00101"));
    CHECK_EQ(r.events.of(ModemEvent::Type::Operator).back().text, std::string("Home"));
    CHECK_EQ(count(r, "AT+COPS?"), 6u);
    CHECK(!numeric);
    for (const auto& c : r.uart.cmds)
        CHECK((c.find("AT+COPS=") != 0 || c.find("AT+COPS=3,") == 0) &&
              c.find("AT+CFUN=") != 0 && c.find("AT+CGDCONT=") != 0 && c.find("AT*IMSCFG=") != 0);
}

TEST(max_refreshes_serving_network_on_cs_roaming_and_eps_return) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    CHECK(r.bootToIdle());
    const auto queries = count(r, "AT+COPS?");
    r.resp["AT+COPS?"] = L("+COPS: 0,2,\"00102\",0")+L("OK");
    r.feed(L("+CEREG: 0")+L("+CREG: 5")+L("+CREG: 5"));
    r.step(250);
    CHECK_EQ(count(r, "AT+COPS?"), queries+2);
    CHECK_EQ(statusLine(r, 7), std::string("00102"));
    r.resp["AT+COPS?"] = L("+COPS: 0,2,\"00101\",7")+L("OK");
    r.feed(L("+CEREG: 1")+L("+CREG: 1"));
    r.step(250);
    CHECK_EQ(count(r, "AT+COPS?"), queries+4);
    CHECK_EQ(statusLine(r, 7), std::string("00101"));
}

TEST(max_operator_response_during_handover_is_discarded_until_idle) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    CHECK(r.bootToIdle());
    const auto queries = count(r, "AT+COPS?");
    r.resp["AT+COPS?"] = "";
    CHECK(r.m->simService(SimAction::Info));
    r.step(100);
    CHECK_EQ(r.uart.cmds.back(), std::string("AT+COPS?"));
    r.feed(L("+COPS: 0,2,\"00101\",7")+L("+CEREG: 5")+L("RING")+L("OK"));
    CHECK(r.m->state()==ModemState::Incoming);
    CHECK(statusLine(r,7) != "00101");
    r.resp["AT+COPS?"] = L("+COPS: 0,2,\"00102\",7")+L("OK");
    r.step(120);
    CHECK(count(r,"AT+COPS?") <= queries+2);
    r.feed(L("NO CARRIER"));
    r.step(500);
    CHECK_EQ(statusLine(r,7), std::string("00102"));
    CHECK_EQ(count(r,"AT+COPS=3,2"), count(r,"AT+COPS=3,0"));
    CHECK_EQ(count(r,"AT+COPS=3,2"), 3u);
}

TEST(max_voice_reads_are_optional_and_independent_of_registration) {
    Rig other(nullptr, phoneDefaults());
    CHECK(other.bootToIdle());
    CHECK_EQ(count(other, "AT+CIREP?") + count(other, "AT+CAVIMS?") + count(other, "AT+CEMODE?"), 0u);
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    CHECK(r.bootToIdle());
    CHECK_EQ(statusLine(r, 10), std::string("VoPS 1 / IMS 0 / EPS 2"));
    CHECK_EQ(count(r, "AT+CIREP?"), 1u);
    r.resp["AT+CIREP?"] = L("+CIREP: 1,0") + L("OK");
    r.resp["AT+CAVIMS?"] = L("+CAVIMS: 1") + L("OK");
    r.resp["AT+CEMODE?"] = L("+CEMODE: 3") + L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(100);
    CHECK_EQ(statusLine(r, 10), std::string("VoPS 0 / IMS 1 / EPS 3"));
    CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, 0);
    r.resp["AT+CIREP?"] = L("+CIREP: 1,1,3") + L("OK");
    r.resp["AT+CAVIMS?"] = L("+CAVIMS: \"1\"") + L("OK");
    r.resp["AT+CEMODE?"] = L("+CEMODE: 4") + L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(100);
    CHECK_EQ(statusLine(r, 10), std::string("VoPS ? / IMS ? / EPS ?"));
    r.resp["AT+CIREP?"] = L("ERROR");
    r.resp["AT+CAVIMS?"] = L("+CME ERROR: 4");
    r.resp["AT+CEMODE?"] = L("+CEMODE: 0") + L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(100);
    CHECK_EQ(statusLine(r, 10), std::string("VoPS ? / IMS ? / EPS 0"));
    for (const auto& cmd : r.uart.cmds)
        CHECK(cmd.find("AT+CIREP=") != 0 && cmd.find("AT+CAVIMS=") != 0 && cmd.find("AT+CEMODE=") != 0);
    CHECK(r.m->dial("+390000000000"));
    r.step(100);
    CHECK_EQ(count(r, "ATD+390000000000;"), 1u);
}

TEST(max_deferred_voice_reads_never_carry_an_old_attachment) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    CHECK(r.bootToIdle());
    r.resp["AT+CEMODE?"] = "";
    CHECK(r.m->simService(SimAction::Info));
    r.step(100);
    CHECK_EQ(r.uart.cmds.back(), std::string("AT+CEMODE?"));
    r.feed(L("+CEREG: 2"));
    CHECK(statusLine(r, 10).empty());
    r.feed(L("+CEREG: 5"));
    r.resp["AT+CIREP?"] = L("ERROR");
    r.resp["AT+CAVIMS?"] = L("ERROR");
    r.resp["AT+CEMODE?"] = L("+CEMODE: 1") + L("OK");
    r.feed(L("+CEMODE: 3") + L("OK"));
    CHECK(statusLine(r, 10).empty());
    r.step(100);
    CHECK_EQ(statusLine(r, 10), std::string("VoPS ? / IMS ? / EPS 1"));
    r.feed(L("+CEREG: 1"));
    CHECK(statusLine(r, 10).empty());
    r.step(100);
    CHECK_EQ(statusLine(r, 10), std::string("VoPS ? / IMS ? / EPS 1"));
    r.feed(L("+SIMCARD: REMOVED"));
    CHECK(statusLine(r, 10).empty());
}

TEST(max_unsupported_silent_voice_read_does_not_trigger_a_reset) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    r.resp["AT+CIREP?"] = "";
    CHECK(r.bootToIdle());
    r.step(2000);
    CHECK_EQ(statusLine(r, 10), std::string("VoPS ? / IMS ? / EPS ?"));
    CHECK_EQ(count(r, "AT+CAVIMS?") + count(r, "AT+CEMODE?"), 0u);
    r.feed(L("RING"));
    CHECK(r.m->answer());
    r.step(100);
    CHECK_EQ(count(r,"ATA"),1u);
    CHECK_EQ(count(r,"AT+CPIN?"),1u);
    CHECK(r.tr.find("RAIL OFF") < 0);
}

TEST(max_eps_loss_is_observed_during_atd_without_blocking_or_redialing) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    const std::string dial = "ATD+390000000000;";
    r.resp[dial] = "";
    CHECK(r.bootToIdle());
    r.feed(L("*ATREADY: 1")); // delayed startup notification
    r.step(100);
    CHECK_EQ(count(r,"AT+CPIN?"),1u);
    CHECK(statusLine(r, 0).empty());
    CHECK(r.m->dial("+390000000000"));
    r.step(100);
    CHECK_EQ(count(r, dial), 1u);
    r.feed(L("+CEREG: 0") + L("+CEREG: 2") + L("*ATREADY: 0"));
    CHECK(r.m->state() == ModemState::Outgoing);
    CHECK_EQ(statusLine(r, 11), std::string("ATD / EPS lost / CEREG 0"));
    CHECK(statusLine(r, 10).empty());
    CHECK(statusLine(r, 0).empty());
    for (char c : L("*ATREADY: 1")) r.feed(std::string(1, c));
    CHECK_EQ(statusLine(r, 0), std::string("ATREADY / modem reboot"));
    CHECK_EQ(statusLine(r, 2), std::string("ATD modem reboot"));
    CHECK(!r.board.audio);
    r.step(3000);
    CHECK(r.m->state() == ModemState::Idle);
    CHECK_EQ(count(r, "AT+CPIN?"), 2u);
    CHECK_EQ(count(r, dial), 1u);
    CHECK_EQ(statusLine(r, 11), std::string("ATD / EPS lost / CEREG 0"));
    CHECK(r.m->dial("+390000000000"));
    CHECK(statusLine(r, 11).empty());
    CHECK(r.tr.find("RAIL OFF") < 0);
}

TEST(max_atready_during_boot_or_pre_dial_eps_loss_does_not_fake_a_call_failure) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    r.resp["AT+CGMM"] = L("A7682E") + L("OK") + L("*ATREADY: 1");
    r.resp["AT+CIREP?"] = "";
    CHECK(r.bootToIdle());
    CHECK(statusLine(r, 0).empty());
    CHECK_EQ(r.uart.cmds.back(), std::string("AT+CIREP?"));
    CHECK(r.m->dial("+390000000000"));
    r.feed(L("+CEREG: 0") + L("ERROR"));
    CHECK(statusLine(r, 11).empty());
    r.step(100);
    CHECK_EQ(count(r, "ATD+390000000000;"), 1u);
    r.feed(L("*ATREADY:1"));
    CHECK_EQ(statusLine(r, 2), std::string("ATD modem reboot"));
    CHECK(statusLine(r, 11).empty());
}

TEST(max_new_plmn_with_unchanged_eps_status_invalidates_voice_indicators) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    CHECK(r.bootToIdle());
    CHECK_EQ(statusLine(r, 7), std::string("46001"));
    CHECK_EQ(statusLine(r, 10), std::string("VoPS 1 / IMS 0 / EPS 2"));
    r.resp["AT+COPS?"] = L("+COPS: 0,2,\"22201\",7") + L("OK");
    r.resp["AT+CIREP?"] = "";
    r.resp["AT+CAVIMS?"] = L("ERROR");
    r.resp["AT+CEMODE?"] = L("ERROR");
    CHECK(r.m->simService(SimAction::Info));
    r.step(100);
    CHECK_EQ(statusLine(r, 7), std::string("22201"));
    CHECK(statusLine(r, 10).empty());
    r.feed(L("+CIREP: 1,0") + L("OK"));
    r.step(100);
    CHECK_EQ(statusLine(r, 10), std::string("VoPS 0 / IMS ? / EPS ?"));
}

TEST(max_atready_after_sms_submission_never_replays_payload) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    r.resp["AT+CMGS=23"] = "\r\n>";
    CHECK(r.bootToIdle());
    CHECK(r.m->sendSms("+46708251358", "hellohello", 42));
    r.step(50);
    r.feed(L("*ATREADY: 1") + L("RDY"));
    CHECK(statusLine(r, 10).empty());
    r.step(3000);
    CHECK(r.m->state() == ModemState::Idle);
    CHECK_EQ(count(r, "AT+CPIN?"), 2u);
    CHECK_EQ(count(r, "AT+CMGS=23"), 1u);
    const auto failed = r.events.of(ModemEvent::Type::SmsSendFailed);
    CHECK(failed.size() == 1 && failed[0].flag && failed[0].id == 42);
    CHECK(r.events.of(ModemEvent::Type::SmsSent).empty());
    CHECK_EQ(statusLine(r, 0), std::string("ATREADY / modem reboot"));
    CHECK(r.tr.find("RAIL OFF") < 0);
}

namespace {
ModemEvent lastDiag(const Rig& r, unsigned id) {
    ModemEvent last;
    for (const auto& e : r.events.of(ModemEvent::Type::Diagnostics))
        if (e.id == id) last = e;
    CHECK(last.type == ModemEvent::Type::Diagnostics);
    return last;
}
}

TEST(ims_query_mode_is_not_registration_and_urcs_omit_mode) {
    for (auto mode : {"0", "1", "2"}) {
        const auto prefix = std::string("+CIREG: ") + mode + ",";
        CHECK_EQ(imsRegistration(prefix + "0,0"), 0);
        CHECK_EQ(imsRegistration(prefix + "1"), 1);
        CHECK_EQ(imsRegistration(prefix + "1,5"), 1);
        CHECK_EQ(imsCapabilities(prefix + "1,5"), 5);
        CHECK_EQ(imsCapabilities(prefix + "0,5"), -1);
    }
    CHECK_EQ(imsRegistration("+CIREGU: 0,1"), 0);
    CHECK_EQ(imsRegistration("+CIREGU: 1,4"), 1);
    for (auto line : {"+CIREG: 1", "+CIREG: 2,1,", "+CIREG: 2,+1", "+CIREG: 2,\"1\",5",
                      "+CIREG: 2,1,nothex", "+CIREG: 2,1,123456789", "+CIREGU: 2,0,0",
                      "+CIREGU: -0", "+CIREGU: 1,2,3"})
        CHECK_EQ(imsRegistration(line), -1);
}

TEST(max_ims_notification_wins_over_stale_or_failed_pending_read) {
    for (const bool error : {false,true}) {
        Rig r(nullptr, phoneDefaults());
        voiceReplies(r);
        CHECK(r.bootToIdle());
        r.resp["AT+CIREG?"] = "";
        r.step(5200);
        CHECK_EQ(r.uart.cmds.back(), std::string("AT+CIREG?"));
        r.feed(L("+CIREGU: 0,0") + (error ? L("ERROR") : L("+CIREG: 2,1,5")+L("OK")));
        CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, 0);
        CHECK_EQ(lastDiag(r, 16).value2, 0);
        r.feed(L("+CEREG: 0") + L("+CIREGU: 1,5"));
        CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2, -1);
        CHECK_EQ(lastDiag(r, 16).value2, -1);
    }
}

TEST(max_ims_support_and_voice_do_not_infer_service_from_switch_or_vops) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    r.resp["AT+CIREG?"] = L("+CME ERROR: 4");
    CHECK(r.bootToIdle());
    CHECK_EQ(lastDiag(r, 16).value, -2);
    CHECK_EQ(lastDiag(r, 16).value2, -1);
    r.resp["AT*IMSRCFG=\"switch\""] = L("*IMSRCFG: \"switch\",\"on\"")+L("OK");
    r.resp["AT+CIREG?"] = L("+CIREG: 2,0,0")+L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(200);
    CHECK_EQ(lastDiag(r, 16).value, 1);
    CHECK_EQ(lastDiag(r, 16).value2, 0);
    r.feed(L("+CIREGU: 1,5"));
    r.step(200);
    CHECK_EQ(lastDiag(r, 16).value2, -1); // CAVIMS=0 contradicts voice.
    r.resp["AT+CIREG?"] = L("+CIREG: 2,1,5")+L("OK");
    r.resp["AT+CAVIMS?"] = L("+CAVIMS: 1")+L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(200);
    CHECK_EQ(lastDiag(r, 16).value2, 1);
    r.feed(L("+CEREG: 3,\"00C3\",\"0012ABCD\",7,0,15"));
    CHECK_EQ(lastDiag(r, 16).value2, -1);
    CHECK_EQ(statusLine(r, 17), std::string("CEREG 3 / EMM 15"));
    // A delayed reply arriving without a matching command is not an URC.
    r.feed(L("+CEREG: 1,1"));
    CHECK_EQ(r.events.of(ModemEvent::Type::Registration).back().value2, 3);
}

TEST(max_serving_cell_lives_only_on_its_attachment) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    const std::string sample = L("+CPSI: LTE,Online,001-01,0xABCD,11223344,78,EUTRAN-BAND20,6300,5,0,32,47,39,11");
    r.resp["AT+CPSI?"] = sample + L("OK");
    CHECK(r.bootToIdle());
    CHECK_EQ(count(r, "AT+CPSI?"), 1u);
    CHECK_EQ(lastDiag(r,14).text, std::string("LTE"));
    CHECK_EQ(lastDiag(r,14).value,20);
    CHECK_EQ(lastDiag(r,18).value,-93);
    CHECK_EQ(lastDiag(r,18).value2,-8);
    r.resp["AT+CPSI?"] = "";
    CHECK(r.m->simService(SimAction::Info));
    r.step(100);
    CHECK_EQ(r.uart.cmds.back(), std::string("AT+CPSI?"));
    r.resp["AT+CPSI?"] = L("ERROR");
    r.feed(sample + L("+CEREG: 0") + L("OK"));
    r.step(200);
    CHECK_EQ(lastDiag(r,14).value,-1);
    CHECK_EQ(lastDiag(r,18).value,-999);
    for (const auto& e : r.events.of(ModemEvent::Type::Diagnostics))
        CHECK(e.text.find("11223344")==e.text.npos && e.text.find("0xABCD")==e.text.npos);
}

TEST(max_incoming_during_status_read_defers_diagnostics_but_not_call_control) {
    Rig r(nullptr, phoneDefaults());
    voiceReplies(r);
    CHECK(r.bootToIdle());
    const auto queries = count(r, "AT+CIREG?");
    const auto samples = count(r, "AT+CPSI?");
    r.resp["AT+SPIC"] = "";
    CHECK(r.m->simService(SimAction::Info));
    r.step(100);
    r.feed(L("+SPIC: 3,10,3,10")+L("OK")+L("RING"));
    CHECK(r.m->state()==ModemState::Incoming);
    CHECK(r.m->answer());
    r.step(200);
    CHECK_EQ(count(r, "ATA"),1u);
    CHECK(r.m->state()==ModemState::Active);
    r.feed(L("+CNSMOD: 1"));
    CHECK_EQ(lastDiag(r,19).value,0);
    CHECK_EQ(lastDiag(r,19).value2,0);
    CHECK_EQ(count(r, "AT+CIREG?"), queries);
    CHECK_EQ(count(r, "AT+CPSI?"), samples);
    CHECK(r.m->msUntilNextWork() > 0);
    CHECK(r.m->hangUp());
    r.step(200);
    CHECK_EQ(count(r, "AT+CHUP"),1u);
    CHECK_EQ(count(r, "AT+CIREG?"), queries+1);
    CHECK_EQ(count(r, "AT+CPSI?"), samples+1);
}

TEST(no_coverage_polls_back_off_and_urcs_still_restore_service_immediately) {
    Rig r(nullptr, phoneDefaults());
    r.resp["AT+CREG?"] = L("+CREG: 1,2")+L("OK");
    r.resp["AT+CEREG?"] = L("+CEREG: 1,2")+L("OK");
    r.m->start();
    r.step(120000);
    CHECK(r.m->state()==ModemState::Registering);
    CHECK(count(r,"AT+CEREG?") >= 5u && count(r,"AT+CEREG?") <= 7u);
    CHECK_EQ(count(r,"AT+CPIN?"),1u);
    r.feed(L("+CEREG: 1"));
    CHECK(r.m->state()==ModemState::Idle);
    CHECK(r.m->registered());
}

namespace {
ModemConfig signalDefaults() {
    auto cfg = phoneDefaults();
    cfg.auto_pdp = true;
    cfg.signal_poll_ms = 1000;
    return cfg;
}
void signalReplies(Rig& r) {
    voiceReplies(r);
    r.resp["AT+CIREG?"] = L("+CIREG: 2,1,15") + L("OK");
    r.resp["AT+CGDCONT?"] = L("+CGDCONT: 1,\"IPV4V6\",\"saved.example\",\"\",0,0,,,,") + L("OK");
    r.resp["AT+CNSMOD?"] = L("+CNSMOD: 0,8") + L("OK");
}
}

TEST(max_gsm_call_uses_observed_rat_without_ims_or_a_mid_call_indication) {
    for (int mode:{1,2,3}) {
        Rig r(nullptr,signalDefaults());
        signalReplies(r);
        r.resp["AT+CEREG?"]=L("+CEREG: 1,11")+L("OK");
        r.resp["AT+COPS?"]=L("+COPS: 0,2,\"00101\",0")+L("OK");
        r.resp["AT+CNSMOD?"]=L("+CNSMOD: 1,"+std::to_string(mode))+L("OK");
        r.resp["AT+CIREG?"]=L("+CIREG: 2,0")+L("OK");
        CHECK(r.bootToIdle());
        const auto initial=count(r,"AT+CIREG?");
        r.step(6500);
        CHECK_EQ(count(r,"AT+CIREG?"),initial);

        // A status page read can return the previous LTE registration.
        r.resp["AT+CIREG?"]=L("+CIREG: 2,1,5")+L("OK");
        CHECK(r.m->simService(SimAction::Info));
        r.step(500);
        CHECK_EQ(count(r,"AT+CIREG?"),initial+1);
        r.feed(L("+CIREGU: 1,5"));
        CHECK_EQ(r.events.of(ModemEvent::Type::VoiceService).back().value2,-1);
        CHECK_EQ(lastDiag(r,16).value2,-1);
        CHECK(r.m->dial("+393330000000"));
        r.step(100);
        CHECK_EQ(count(r,"ATD+393330000000;"),1u);
        CHECK_EQ(count(r,"AT+CIREG?"),initial+1);
        r.feed(L("VOICE CALL: BEGIN"));
        CHECK(r.m->state()==ModemState::Active);
        CHECK_EQ(lastDiag(r,19).value,0);
        CHECK_EQ(lastDiag(r,19).value2,0);
    }
}

TEST(max_mux_uses_one_rat_read_for_handover_while_data_holds_the_uart) {
    Rig r(nullptr,signalDefaults());
    signalReplies(r);
    r.uart.retained=true;
    CHECK(r.bootToIdle());
    CHECK(r.m->muxReady() && r.m->holdAwake(true));
    const auto reads=count(r,"AT+CNSMOD?");
    r.resp["AT+CNSMOD?"]=L("+CNSMOD: 1,3")+L("OK");
    // The unsolicited RAT indication arrived before EPS loss cleared the cell.
    r.feed(L("+CNSMOD: 3")+L("+CEREG: 0")+L("+CEREG: 0"));
    r.step(4500);
    CHECK_EQ(count(r,"AT+CNSMOD?"),reads+1);
    CHECK_EQ(lastDiag(r,14).text,std::string("EDGE"));
    CHECK_EQ(count(r,"AT+CPSI?"),0u);
    r.resp["AT+CNSMOD?"]="";
    r.feed(L("+CEREG: 1"));
    r.step(100);
    CHECK_EQ(count(r,"AT+CNSMOD?"),reads+2);
    // A second transition before the final invalidates the first response.
    r.resp["AT+CNSMOD?"]=L("+CNSMOD: 1,2")+L("OK");
    r.feed(L("+CNSMOD: 1,8")+L("+CEREG: 0")+L("OK"));
    r.step(500);
    CHECK_EQ(count(r,"AT+CNSMOD?"),reads+3);
    CHECK_EQ(lastDiag(r,14).text,std::string("GPRS"));
}

TEST(max_packet_urc_precedes_eps_loss_and_wins_over_coarse_gsm_readback) {
    for (int mode:{2,3}) {
        Rig r(nullptr,signalDefaults());
        signalReplies(r);
        r.uart.retained=true;
        CHECK(r.bootToIdle() && r.m->muxReady() && r.m->holdAwake(true));
        r.resp["AT+CNSMOD?"]=L("+CNSMOD: 1,1")+L("OK");
        r.feed(L("+CNSMOD: "+std::to_string(mode))+L("+CEREG: 0"));
        r.step(500);
        CHECK_EQ(lastDiag(r,14).text,std::string(mode==2 ? "GPRS" : "EDGE"));
        r.feed(L("+CNSMOD: 1"));
        CHECK_EQ(lastDiag(r,14).text,std::string("GSM"));
        r.feed(L("+CNSMOD: 3")+L("+CREG: 0"));
        CHECK(lastDiag(r,14).text.empty() && !r.m->registered());
        r.feed(L("+CREG: 1"));
        r.step(500);
        CHECK_EQ(lastDiag(r,14).text,std::string("GSM"));
    }
}

TEST(max_no_service_report_clears_the_rat_before_registration_poll) {
    Rig r(nullptr,signalDefaults());
    signalReplies(r);
    CHECK(r.bootToIdle());
    r.resp["AT+CPSI?"]=L("+CPSI: NO SERVICE, Low Power Mode")+L("OK");
    r.step(2100);
    CHECK(r.m->registered() && lastDiag(r,14).text.empty());
    CHECK_EQ(lastDiag(r,18).value,-999);
}

TEST(max_retained_mux_defers_optional_cell_queries_until_explicit_refresh) {
    Rig r(nullptr, signalDefaults());
    signalReplies(r);
    r.uart.retained = true;
    CHECK(r.bootToIdle());
    r.step(3500);
    CHECK(r.m->muxReady() && r.m->registered());
    CHECK_EQ(count(r, "AT+CNSMOD=1"), 0u);
    CHECK_EQ(count(r, "AT+CPSI?"), 0u);
    CHECK_EQ(r.board.pulses, 0);
    CHECK(r.m->simService(SimAction::Info));
    r.step(2000);
    CHECK_EQ(count(r, "AT+CPSI?"), 1u);
}

TEST(max_ring_before_sleep_keeps_standby_available) {
    for (bool reenter : {false, true}) {
        auto cfg = signalDefaults();
        cfg.managed_standby = cfg.allow_sleep = true;
        Rig r(nullptr, cfg);
        signalReplies(r);
        CHECK(r.bootToIdle());
        if (reenter) {
            r.m->setStandby(true);
            r.step(6000);
            CHECK(!r.uart.dtr);
            r.m->setStandby(false);
            r.step(500);
        }
        r.m->setStandby(true);
        CHECK(!r.uart.dtr);
        r.feed(L("RING"));
        CHECK(r.m->state() == ModemState::Incoming);
        r.feed(L("NO CARRIER"));
        r.step(6000);
        CHECK_EQ(r.m->idleCallInterval(), 3000u);
        CHECK(!r.uart.dtr);
    }
}

TEST(max_ims_due_during_call_poll_uses_one_uart_window) {
    for (uint32_t interval : {30000u,60000u,90000u,300000u}) {
        auto cfg=signalDefaults();
        cfg.managed_standby=cfg.ri_sleep=cfg.allow_sleep=true;
        cfg.idle_before_sleep_ms=250;
        cfg.dtr_wake_ms=100;
        Rig r(nullptr,cfg);
        signalReplies(r);
        r.resp["AT+CIREG?"]=L("+CIREG: 2,0,0")+L("OK");
        CHECK(r.bootToIdle());
        r.step(1750);
        r.m->setStandby(true,interval);
        r.step(2000);
        CHECK(r.uart.dtr);
        const auto mark=r.tr.ev.size();
        r.step(2600);
        unsigned wakes=0;
        for(auto i=mark;i<r.tr.ev.size();++i) if(r.tr.ev[i]=="DTR LOW") ++wakes;
        const auto clcc=r.tr.find("TX AT+CLCC",mark);
        const auto sweep=r.tr.find("TX AT+CMGL=4",mark);
        const auto ims=r.tr.find("TX AT+CIREG?",mark);
        std::printf("IMS window %u: wakes %u, CLCC %ld sweep %ld IMS %ld\n",interval,wakes,clcc,sweep,ims);
        CHECK(clcc>=0 && sweep>clcc && ims>sweep);
        CHECK_EQ(wakes,1u);
        CHECK(r.uart.dtr);
    }
}

TEST(max_ims_due_does_not_spin_while_clcc_waits_for_uart) {
    for(bool incoming:{false,true}) {
        auto cfg=signalDefaults();
        cfg.managed_standby=cfg.ri_sleep=cfg.allow_sleep=true;
        cfg.idle_before_sleep_ms=250;
        cfg.dtr_wake_ms=100;
        Rig r(nullptr,cfg);
        signalReplies(r);
        r.resp["AT+CIREG?"]=L("+CIREG: 2,0,0")+L("OK");
        CHECK(r.bootToIdle());
        r.step(1750);
        r.m->setStandby(true,90000);
        r.step(2000);
        CHECK(r.uart.dtr);
        const auto mark=r.tr.ev.size();
        r.resp["AT+CLCC"]="";
        r.step(1500);
        CHECK(!r.uart.dtr);
        CHECK(r.tr.find("TX AT+CLCC",mark)>=0);
        CHECK(r.tr.find("TX AT+CIREG?",mark)<0);
        CHECK(r.m->msUntilNextWork()>100u);
        if(incoming) {
            r.feed(L("RING"));
            CHECK(r.m->state()==ModemState::Incoming);
            CHECK(r.tr.find("TX AT+CIREG?",mark)<0);
        } else {
            r.feed(L("OK"));
            r.step(100);
            CHECK(r.tr.find("TX AT+CIREG?",mark)>r.tr.find("TX AT+CMGL=4",mark));
            CHECK(r.tr.find("DTR HIGH",mark)<0);
            r.step(500);
            CHECK(r.uart.dtr);
        }
    }
}

TEST(max_locked_ri_guard_delivers_incoming_call_and_sms) {
    for (bool sms : {false, true}) {
        auto cfg = signalDefaults();
        cfg.managed_standby = cfg.ri_sleep = cfg.allow_sleep = true;
        cfg.idle_before_sleep_ms = 250;
        Rig r(nullptr, cfg);
        signalReplies(r);
        CHECK(r.bootToIdle());
        r.m->setStandby(true, 300000);
        r.step(8000);
        CHECK(r.uart.dtr);
        const auto before = count(r, "AT+CSQ") + count(r, "AT+CPSI?");
        r.m->onRingIndicator();
        r.m->setStandby(false, 300000, true);
        CHECK(!r.uart.dtr);
        if (sms) {
            r.resp["AT+CMGR=3"] = L("+CMGR: 0,,28") + L("07917283010010F5040BC87238880900F10000993092516195800AE8329BFD4697D9EC37") + L("OK");
            r.feed(L("+CMTI: \"SM\",3"));
            r.step(3000);
            CHECK_EQ(r.sms.stored.size(), 1u);
            CHECK_EQ(r.events.of(ModemEvent::Type::SmsReceived).size(), 1u);
        } else {
            r.feed(L("RING"));
            CHECK(r.m->state() == ModemState::Incoming);
        }
        CHECK_EQ(count(r, "AT+CSQ") + count(r, "AT+CPSI?"), before);
    }
}

TEST(max_locked_guard_network_deadline_preserves_ims_calls_sms) {
    for (uint32_t interval : {3000u, 30000u, 60000u, 90000u, 300000u}) {
        auto cfg = signalDefaults();
        cfg.managed_standby = cfg.ri_sleep = cfg.allow_sleep = true;
        cfg.idle_before_sleep_ms = 250;
        cfg.csq_poll_ms = 300000;
        Rig r(nullptr, cfg);
        signalReplies(r);
        CHECK(r.bootToIdle());
        r.m->setStandby(true, interval);
        r.step(8000);
        CHECK(r.uart.dtr);
        r.m->onRingIndicator();
        r.m->setStandby(false, interval, true);
        r.step(3000);
        const auto csq=count(r,"AT+CSQ"), cell=count(r,"AT+CPSI?");
        const auto reg=count(r,"AT+CREG?"), eps=count(r,"AT+CEREG?"), ims=count(r,"AT+CIREG?");
        const auto calls=count(r,"AT+CLCC");
        r.step(301000, 50);
        CHECK(!r.uart.dtr);
        CHECK(count(r,"AT+CLCC")>calls);
        CHECK(count(r,"AT+CREG?")>reg);
        CHECK(count(r,"AT+CEREG?")>eps);
        CHECK(count(r,"AT+CIREG?")>ims);
        CHECK_EQ(count(r,"AT+CSQ"),csq);
        CHECK_EQ(count(r,"AT+CPSI?"),cell);
        r.resp["AT+CMGR=3"] = L("+CMGR: 0,,28") + L("07917283010010F5040BC87238880900F10000993092516195800AE8329BFD4697D9EC37") + L("OK");
        r.feed(L("+CMTI: \"SM\",3"));
        r.step(3000);
        CHECK_EQ(r.sms.stored.size(),1u);
        CHECK(r.m->simService(SimAction::Info));
        r.step(2000);
        CHECK(count(r,"AT+CPSI?")>cell);
        r.feed(L("RING"));
        CHECK(r.m->state()==ModemState::Incoming);
    }
}

TEST(max_locked_ri_guard_suppresses_only_periodic_signal) {
    for (uint32_t interval : {3000u, 30000u, 60000u, 90000u, 300000u}) {
        auto cfg = signalDefaults();
        cfg.managed_standby = cfg.ri_sleep = cfg.allow_sleep = true;
        cfg.idle_before_sleep_ms = 250;
        cfg.signal_poll_ms = 5000;
        Rig r(nullptr, cfg);
        signalReplies(r);
        CHECK(r.bootToIdle());
        r.m->setStandby(true, interval);
        r.step(8000);
        CHECK(r.uart.dtr);
        const auto reads = [&] { return count(r, "AT+CSQ") + count(r, "AT+CPSI?"); };
        const auto before = reads();
        const auto calls = count(r, "AT+CLCC"), messages = count(r, "AT+CMGL=4");
        r.m->onRingIndicator();
        r.m->setStandby(false, interval, true);
        r.step(3000);
        CHECK(!r.uart.dtr);
        CHECK(count(r, "AT+CLCC") > calls);
        CHECK(count(r, "AT+CMGL=4") > messages);
        CHECK_EQ(reads(), before);
        r.m->setStandby(false, interval);
        r.step(1000);
        CHECK(reads() > before);
        r.feed(L("RING"));
        CHECK(r.m->state() == ModemState::Incoming);
    }
}

TEST(max_standby_lte_quiets_signal_and_checks_missed_ring) {
    auto cfg = signalDefaults();
    cfg.managed_standby = cfg.allow_sleep = true;
    Rig r(nullptr, cfg);
    signalReplies(r);
    CHECK(r.bootToIdle());
    r.m->setStandby(true);
    r.step(6000);
    CHECK(!r.uart.dtr);
    CHECK_EQ(count(r, "AT+CSCLK=0"), 1u);
    CHECK_EQ(count(r, "AT+CSCLK=1"), 0u);
    auto reads = count(r, "AT+CSQ") + count(r, "AT+CPSI?");
    auto calls = count(r, "AT+CLCC");
    r.step(60000);
    CHECK_EQ(count(r, "AT+CSQ") + count(r, "AT+CPSI?"), reads);
    CHECK_EQ(count(r, "AT+CLCC") - calls, 20u);
    r.resp["AT+CLCC"] = L("+CLCC: 1,1,4,0,0") + L("OK");
    r.step(3100);
    CHECK(r.m->state() == ModemState::Incoming);
    r.feed(L("NO CARRIER"));
    CHECK_EQ(r.m->idleCallInterval(), 3000u);
    CHECK(!r.uart.dtr);
}

TEST(max_cmux_post_ppp_reconciles_calls_and_sim_without_restarting) {
    auto cfg = phoneDefaults();
    cfg.managed_standby = true;
    Rig r(nullptr, cfg);
    CHECK(r.bootToIdle());
    r.m->setStandby(true);
    CHECK(r.m->requestMux());
    r.step(2500);
    CHECK(r.m->muxReady());
    CHECK(r.m->holdAwake(true));
    CHECK(!r.m->canParkMuxData());
    r.step(5000);
    CHECK(!r.m->holdAwake(false));
    auto calls = count(r, "AT+CLCC");
    auto scans = count(r, "AT+CMGL=4");
    r.m->reconcileAfterData();
    r.step(100);
    CHECK_EQ(count(r, "AT+CLCC"), calls + 1);
    r.step(1100);
    CHECK_EQ(count(r, "AT+CMGL=4"), scans + 1);
    CHECK(r.m->canParkMuxData());
    r.resp["AT+CLCC"] = L("+CLCC: 1,1,4,0,0") + L("OK");
    r.step(3100);
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK(!r.m->canParkMuxData());
    CHECK(r.board.rail && !r.uart.dtr && r.m->muxReady());
    CHECK_EQ(count(r, "AT+CMUX=0"), 1u);
    CHECK_EQ(count(r, "AT+CSCLK=1"), 0u);
}

TEST(max_rat_reports_only_enabled_on_supported_automatic_attach) {
    for (int scenario = 0; scenario < 5; ++scenario) {
        auto cfg = signalDefaults();
        if (scenario == 4) cfg.auto_pdp = false;
        Rig r(nullptr, cfg);
        signalReplies(r);
        if (scenario == 1) r.resp["AT+CNSMOD?"] = L("+CNSMOD: 1,8") + L("OK");
        if (scenario == 2) r.resp["AT+CNSMOD?"] = L("ERROR");
        if (scenario == 3) r.resp["AT+CNSMOD?"] = L("+CNSMOD: 0,99") + L("OK");
        r.resp["AT+CNSMOD=1"] = L("ERROR");
        CHECK(r.bootToIdle());
        CHECK_EQ(count(r, "AT+CNSMOD=1"), scenario == 0 ? 1u : 0u);
        r.resp["AT+CNSMOD?"] = L("+CNSMOD: 0,2") + L("OK");
        CHECK(r.m->simService(SimAction::Info));
        r.step(300);
        CHECK_EQ(lastDiag(r, 14).text, std::string("GPRS"));
        CHECK_EQ(count(r, "AT+CNSMOD=1"), scenario == 0 ? 1u : 0u);
        CHECK_EQ(count(r, "AT&W"), 0u);
        CHECK(r.m->registered());
    }
}

TEST(max_rat_urc_wins_over_interleaved_read_and_coarse_gsm_sample) {
    Rig r(nullptr, signalDefaults());
    signalReplies(r);
    CHECK(r.bootToIdle());
    const char* names[] = {"", "GSM", "GPRS", "EDGE", "3G", "3G", "3G", "3G", "LTE"};
    for (int i = 0; i <= 8; ++i) {
        r.feed(L("+CNSMOD: " + std::to_string(i)));
        CHECK_EQ(lastDiag(r, 14).text, std::string(names[i]));
    }
    r.resp["AT+CNSMOD?"] = L("+CNSMOD: 1,8") + L("+CNSMOD: 3") + L("OK");
    r.resp["AT+CPSI?"] = L("+CPSI: GSM,Online,001-01,0x0123,1,42,37,0,5") + L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(300);
    CHECK_EQ(lastDiag(r, 14).text, std::string("EDGE"));
    r.resp["AT+CNSMOD?"] = L("+CNSMOD: 1,1") + L("OK");
    CHECK(r.m->simService(SimAction::Info));
    r.step(300);
    CHECK_EQ(lastDiag(r, 14).text, std::string("EDGE"));
    r.feed(L("+CNSMOD: 1"));
    CHECK_EQ(lastDiag(r, 14).text, std::string("GSM"));
}

TEST(max_light_signal_refresh_is_independent_and_discards_obsolete_samples) {
    Rig r(nullptr, signalDefaults());
    signalReplies(r);
    CHECK(r.bootToIdle());
    const auto csq = count(r, "AT+CSQ"), cell = count(r, "AT+CPSI?");
    const auto reg = count(r, "AT+CEREG?"), ims = count(r, "AT+CIREG?");
    r.resp["AT+CSQ"] = L("+CSQ: 11,99") + L("OK");
    r.resp["AT+CPSI?"] = "";
    CHECK(r.m->msUntilNextWork() <= r.cfg.signal_poll_ms);
    r.step(2100);
    CHECK_EQ(count(r, "AT+CSQ"), csq + 1);
    CHECK_EQ(count(r, "AT+CPSI?"), cell + 1);
    CHECK_EQ(r.events.of(ModemEvent::Type::Signal).back().value, 11);
    CHECK_EQ(r.uart.cmds.back(), std::string("AT+CPSI?"));
    r.feed(L("+CPSI: LTE,Online,001-01,0x0010,321,78,EUTRAN-BAND20,6300,5,0,32,47,39,11") +
           L("+CNSMOD: 2") + L("OK"));
    CHECK_EQ(lastDiag(r, 14).text, std::string("GPRS"));
    CHECK_EQ(lastDiag(r, 18).value, -999);
    r.resp["AT+CSQ"] = "";
    r.step(1000);
    CHECK_EQ(r.uart.cmds.back(), std::string("AT+CSQ"));
    r.feed(L("+CSQ: 30,99") + L("+CNSMOD: 3") + L("OK"));
    CHECK_EQ(lastDiag(r, 14).text, std::string("EDGE"));
    CHECK(r.events.of(ModemEvent::Type::Signal).back().value != 30);
    CHECK_EQ(count(r, "AT+CEREG?"), reg);
    CHECK_EQ(count(r, "AT+CIREG?"), ims);
    CHECK(count(r, "AT+CLCC") >= 2u);
}

TEST(max_light_signal_refresh_never_builds_a_queue_during_call_or_data_hold) {
    Rig r(nullptr, signalDefaults());
    signalReplies(r);
    CHECK(r.bootToIdle());
    const auto csq = count(r, "AT+CSQ"), cell = count(r, "AT+CPSI?");
    CHECK(r.m->holdAwake(true));
    r.step(4100);
    CHECK_EQ(count(r, "AT+CSQ"), csq);
    r.m->holdAwake(false);
    r.feed(L("RING"));
    CHECK(r.m->answer());
    r.resp["AT+CLCC"] = L("+CLCC: 1,1,0,0,0") + L("OK");
    r.step(4100);
    CHECK(r.m->state() == ModemState::Active);
    CHECK_EQ(count(r, "ATA"), 1u);
    CHECK_EQ(count(r, "AT+CSQ"), csq);
    CHECK_EQ(count(r, "AT+CPSI?"), cell);
    CHECK(r.m->hangUp());
    r.step(300);
    CHECK_EQ(count(r, "AT+CSQ"), csq + 1);
}

int main() { return jacce_test::runAll(); }
