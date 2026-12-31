// Include the production task unchanged. Run each scenario in a fresh process
// so the task's static state and simulated hardware start from power-off.
#include "Arduino.h"

// The standalone PPP harness provides its own critical section stubs.
using portMUX_TYPE = int;
constexpr int portMUX_INITIALIZER_UNLOCKED = 0;
constexpr uint32_t FUN_PD = 1u << 7, FUN_PU = 1u << 8, FUN_IE = 1u << 9;
constexpr uint32_t MCU_SEL_M=7u<<12, MCU_SEL_S=12, PIN_FUNC_GPIO=1, SLP_SEL=2;
constexpr uint32_t SIG_GPIO_OUT_IDX=256, GPIO_FUNC8_OUT_SEL_M=511;
constexpr uint32_t GPIO_FUNC8_OUT_INV_SEL=512, GPIO_FUNC8_OEN_INV_SEL=2048;
bool padFault=false,clamped=false;
uint32_t blockedHigh=0;unsigned rejectedHigh=0;
struct SensePads {
    uint32_t dtrMux=0x1000|FUN_IE, dtrRoute=256;
    bool clamp=false;
    volatile uint32_t ri = 0x1000u | FUN_IE | FUN_PU;
    volatile uint32_t rx = 0x2000u | FUN_IE | FUN_PU;
    uint32_t enabled = 0, driven = (1u << 7) | (1u << 11);
    unsigned elapsed = 0, windows = 0;
    bool locked = false;
    uint32_t levels() const {
        return driven | (clamp ? 0u : (outputLatch & 256u)) | ((ri & FUN_PU) ? 1u << 7 : 0u) | ((rx & FUN_PU) ? 1u << 11 : 0u);
    }
} pads;
#define IO_MUX_GPIO7_REG (&pads.ri)
#define IO_MUX_GPIO11_REG (&pads.rx)
#define GPIO_ENABLE_REG pads.enabled
#define IO_MUX_GPIO8_REG pads.dtrMux
#define GPIO_FUNC8_OUT_SEL_CFG_REG pads.dtrRoute
#define GPIO_IN_REG pads.levels()
#define GPIO_OUT_REG outputLatch
#define REG_READ(reg) (reg)
void portENTER_CRITICAL(portMUX_TYPE *) {
    assert(!pads.locked);
    pads.locked = true;
    pads.elapsed = 0;
}
void esp_rom_delay_us(uint32_t us) {
    assert(pads.locked && (pads.ri & (FUN_PD | FUN_PU)) == FUN_PD &&
           (pads.rx & (FUN_PD | FUN_PU)) == FUN_PD);
    assert((!pads.elapsed && us == 80) || (pads.elapsed == 80 && us == 120));
    pads.elapsed += us;
}
void portEXIT_CRITICAL(portMUX_TYPE *) {
    assert(pads.locked && (pads.elapsed == 0 || pads.elapsed == 200));
    if (pads.elapsed) ++pads.windows;
    pads.locked = false;
}

void delay(uint32_t ms) { t+=ms; }
#include "app/Telephony.cpp"
#include "ModemTrials.h"
#include "modem/ModemText.h"
#include "hal/Xl9555.cpp"
#include "hal/FuelGauge.cpp"
#include "FakeModem.h"
#include <iostream>
using namespace jacce;
using namespace jacce::fw;
// This suite exercises the UART task. The actual NVS adapter, including
// brownouts and archive migration, is covered by the backup suite.
namespace jacce::fw::profiles {
modem::ProfileState status=modem::ProfileState::None;
bool cached=false, writable=true;
std::vector<modem::NetworkProfile> samples;
std::vector<modem::NetworkProfile> choices;
int observedMode=-1;
modem::ProfileState state() { return status; }
bool hasCache() { return cached; }
bool capture(const modem::NetworkProfile& profile) {
    samples.push_back(profile);
    return writable;
}
modem::ProfileState pending(modem::NetworkProfile&) { return modem::ProfileState::None; }
bool canRecord(const modem::SimDigest&) { return true; }
std::string savedGsm(const modem::SimDigest&) { return {}; }
void progress(modem::ProfileState) {}
void observe(const modem::NetworkProfile& p) {
    if (p.mode>=0) observedMode=p.mode;
}
void chosen(const modem::NetworkProfile& p) { choices.push_back(p); }
void incomplete(const modem::SimDigest&,uint8_t) {}
}
using fake::L;
using jacce::modem::Cmux;
using jacce::modem::ModemState;
namespace jacce::fw::pm {
bool modemHeld=false;
void hold(Hold h, bool on) { if (h==Hold::Modem) modemHeld=on; }
void keepInSleep(uint8_t, bool) {}
bool drift=false, during=false, lostWake=false;
unsigned lostAttempts=0;
uint32_t lostAt=0;
bool wakeArmed(uint8_t pin, bool high) {
    assert(pin==MODEM_RI && !high);
    return !lostWake;
}
bool riFailure=false, rearmFault=false, failedRearm=false, restored=false;
unsigned attempts=0;
uint32_t prevAttempt=0;
bool wakeAttach(uint8_t pin, bool high, void (*handler)()) {
    if (lostWake) {
        assert(modemHeld && millis()-lostAt>=1000);
        lostAt=millis();
        if (++lostAttempts<3) return false;
        lostWake=false;
    }
    if (failedRearm) {
        assert(modemHeld && millis()-prevAttempt>=1000);
        restored=true;
    }
    if (!riFailure) return true;
    assert(pin==MODEM_RI && !high && handler==phone::onRi);
    if (attempts) assert(millis()-prevAttempt>=1000);
    prevAttempt=millis();
    return ++attempts>=3;
}
void wakeDetach(uint8_t) {}
void maskFromIsr(uint8_t) {}

bool rearm(uint8_t pin,bool high) {
    assert(pin==MODEM_RI && !high);
    if (!rearmFault || failedRearm) return true;
    failedRearm=true;
    prevAttempt=millis();
    return false;
}
} // namespace jacce::fw::pm
namespace jacce::fw::phonejournal {
bool append(Kind, const JsonDocument &, const char *, bool *) {
    return true;
}
} // namespace jacce::fw::phonejournal
namespace jacce::fw::datalink {
State st = State::Down;
uint32_t resolver[2] = {};
bool stall = false;
unsigned starts=0,stops=0;
bool init(void (*notifyOwner)()) {
    assert(notifyOwner);
    return true;
}
bool stop(bool onlyIfStarting) {
    if (st == State::Down || (onlyIfStarting && st != State::Starting)) return false;
    ++stops;
    st = State::Down;
    return true;
}
void start(Writer) {
    ++starts;
    st = stall ? State::Starting : State::Up;
}
void input(const uint8_t *, size_t) {}
bool closing() {
    return false;
}
void closeDone() {}
void setModemDns(uint32_t a, uint32_t b) {
    resolver[0] = a;
    resolver[1] = b;
}
State state() {
    return st;
}
} // namespace jacce::fw::datalink
struct Done {};
hal::Xl9555 io;
fake::Rig rig;
using EventType = modem::ModemEvent::Type;
std::string mode;
bool sleepScenario = false, delivered = false, timedSleep = false;
uint32_t timedWatchdog = 0;
bool railFault = false;
unsigned sleepWaits = 0, sharedWaits = 0;
bool fullCycles = false, previousDtr = true;
unsigned wakes = 0, checks = 0, sweeps = 0, registrations = 0;
uint32_t lastCheck = 0, lastWake = 0, awakeMs = 0;
bool parkedTest=false;
bool pppStandby=false;
unsigned discCount=0;
void onUiWake() {
    std::lock_guard<std::mutex> guard(phone::mtx);
    assert(!phone::events.empty());
    const auto& e = phone::events.back();
    if ((mode == "sleep-call" || mode == "park-call" || mode == "park-up-call") && e.type == EventType::Call && e.call_phase == modem::CallPhase::Incoming)
        delivered = true;
    if ((mode == "sleep-sms" || mode == "park-sms" || mode == "park-up-sms") && e.type == EventType::SmsReceived) delivered = true;
}
int phase = 0, probes = 0, sends = 0, callAttempts = 0;
bool retryClock=false;
uint32_t rejectedAt=0;
int managedSleep = 0, modeChanges = 0;
bool recoveryTest=false, recoveryLineFree=false, recoveryReadback=false;
int consoleReads = 0;
bool plainRead = false, cancelWake = false, cancelledWake = false;
int pdpWrites = 0, cfunOff = 0, cfunOn = 0, cfunVerified = 0;
uint32_t injected = 0, dataRequest = 0;
bool usesData() {
    return parkedTest || mode.rfind("gsm-loss-cmux",0)==0 ||
           mode == "normal" || mode == "mux-powerdown" || mode == "no-ri" ||
           mode == "rat-data" || mode == "ims-data" || mode == "apn-auto-boot";
}
bool hasEvent(EventType type, uint32_t id, const char *text) {
    return std::any_of(phone::events.begin(), phone::events.end(), [&](const modem::ModemEvent &e) {
        return e.type == type && e.id == id && e.text.find(text) != std::string::npos;
    });
}
bool rejectedRAT() {
    return std::any_of(phone::events.begin(), phone::events.end(), [](const modem::ModemEvent &e) {
        return e.type == EventType::SimService && e.id == 8 && !e.flag && e.text == "LOCAL / radio busy";
    });
}
bool rejectedIms() {
    return std::any_of(phone::events.begin(), phone::events.end(), [](const modem::ModemEvent &e) {
        return e.type == EventType::SimService && e.id == 9 && !e.flag && e.text == "LOCAL / radio busy";
    });
}
bool rejectedBothApns() {
    return std::count_if(phone::events.begin(), phone::events.end(), [](const modem::ModemEvent &e) {
        return e.type == EventType::SimService && e.id == 10 && e.value == 0 && e.text == "LOCAL / radio busy";
    }) == 2;
}
void queueTools() {
    using A=modem::SimAction;
    assert(phone::simService(A::RadioMode,"13"));
    assert(phone::simService(A::ScanOperators));
    assert(phone::simService(A::SelectOperator,"001001","7"));
    assert(phone::simService(A::AtCommand,"AT+CSQ"));
}
void checkToolsBusy() {
    for (unsigned id=11;id<=14;++id) {
        assert(std::count_if(phone::events.begin(),phone::events.end(),[&](const auto& e) {
            return e.type==EventType::SimService && e.id==id && !e.flag && e.text=="LOCAL / radio busy";
        })==1);
    }
}
bool framed = false, refused = false, cancelled = false;
const std::string number = "+393331234567";
std::string emergencyFixtureNumber;

// Use the production task, its request mailbox, the UART parser and the XL9555
// driver. Only the profile store is replaced so we can inspect each publication.
struct BackupProbe {
    using Result=phone::ReadResult;
    bool enabled=false, cold=false, retry=false, started=false, cancelling=false;
    std::vector<std::string> commands;
    decltype(Preferences::values) initial;
    uint8_t volume=0xfe;

    void setup() {
        enabled=mode.rfind("backup-",0)==0;
        if (!enabled) return;
        cold=mode.rfind("backup-off",0)==0;
        phone::startAtBoot=!cold;
        profiles::cached=mode=="backup-off-cache";
        profiles::writable=mode!="backup-off-store";
        if (mode=="backup-off-incomplete") profiles::status=modem::ProfileState::Incomplete;
        if (mode=="backup-off-other") Preferences::values["jacce_sim/pdp_owner"].resize(32,7);
        rig.resp["AT+CNMP?"]=L("+CNMP: 2")+L("OK");
        rig.resp["AT*IMSRCFG=\"switch\""]=L("*IMSRCFG: \"switch\",\"on\"")+L("OK");
    }

    void post() {
        const auto before=taskNotifications;
        assert(phone::requestBackupRead() && taskNotifications>before);
        assert(!phone::requestBackupRead());
        assert(phone::pollBackupRead(volume)==Result::Pending && volume==0xfe);
        commands.clear();
        started=true;
    }

    void cancel() {
        phone::cancelBackupRead();
        phone::cancelBackupRead();
        assert(phone::pollBackupRead(volume)==Result::Error && volume==0xfe);
        assert(!phone::requestBackupRead());
        cancelling=true;
    }

    std::string reply(const std::string& command) {
        assert(!framed && (Wire.bits & 1u));
        // A cold read must not run normal SIM setup, touch SMS or change any
        // settings. Also reject accidental writes during a live snapshot.
        static const std::vector<std::string> allowed={
            "AT","AT+CGMM","AT+CLCC","AT+CPIN?","AT+CICCID","AT+CIMI","AT+CGDCONT?",
            "AT*IMSRCFG=\"switch\"","AT+CNMP?","AT+CLVL=?","AT+CLVL?","AT+COUTGAIN=?","AT+COUTGAIN?"
        };
        if (std::find(allowed.begin(),allowed.end(),command)==allowed.end()) {
            std::fprintf(stderr,"%s: unexpected backup command %s\n",mode.c_str(),command.c_str());
            assert(false);
        }
        commands.push_back(command);
        if (command=="AT" && mode=="backup-off-cold" && (!Wire.releaseAt || t-Wire.releaseAt<8000))
            return {};
        if (command=="AT+CPIN?") {
            if (mode=="backup-off-nosim" || mode=="backup-off-incomplete") return L("+CME ERROR: 10");
            if (mode=="backup-off-locked" || mode=="backup-off-cache") return L("+CPIN: SIM PIN")+L("OK");
        }
        if (command=="AT+CLCC" && mode=="backup-live-busy")
            return L("+CLCC: 1,1,0,0,0")+L("OK");
        if (command=="AT+CGDCONT?") {
            const auto context=retry ? "retry.example" : "Backup.Example";
            return L("+CGDCONT: 2,\"IPV4V6\",\"ims\"")+
                   L(std::string("+CGDCONT: 1,")+(cold?"\"IP\",\"":"\"IPV4V6\",\"")+context+"\"")+L("OK");
        }
        if (cold && command=="AT+CLVL=?") return L("ERROR");
        if (command=="AT+COUTGAIN=?")
            return mode=="backup-off-unsupported" ? L("ERROR") : L("+COUTGAIN: (0-7)")+L("OK");
        if (command=="AT+COUTGAIN?") {
            if (mode=="backup-off-malformed") return L("+COUTGAIN: 4,0")+L("OK");
            return L(retry ? "+COUTGAIN: 7" : "+COUTGAIN: 4")+L("OK");
        }
        if (command=="AT+CLVL?") return L(retry ? "+CLVL: 5" : "+CLVL: 0")+L("OK");
        if (command=="AT+CIMI" && mode=="backup-off-swap" &&
            std::count(commands.begin(),commands.end(),command)==2) return L("460010222028134")+L("OK");
        return rig.answerFor(command);
    }

    void tick(modem::Modem& m) {
        if (!started) {
            if (!cold && (t<6000 || m.state()!=ModemState::Idle || phone::configuring() || !Serial1.rx.empty()))
                return;
            assert(phone::off()==cold);
            assert(phone::pollBackupRead(volume)==Result::Error && volume==0xfe);
            initial=Preferences::values;
            post();
            if (mode=="backup-off-posted") cancel();
            return;
        }
        assert(Preferences::values==initial && !sends && !callAttempts && !pdpWrites && !cfunOff);
        if (cancelling) {
            assert(profiles::samples.empty() && phone::off()==cold && !phone::configuring());
            assert(phone::pollBackupRead(volume)==Result::Error && volume==0xfe);
            assert(Serial1.rx.empty());
            if (cold && !commands.empty()) {
                assert(Wire.railOffs==1 && !(Wire.bits&1u));
                t+=2300; // the board's minimum restart interval
            }
            cancelling=false;
            retry=true;
            post();
            return;
        }
        if (!retry && (mode=="backup-off-cancel" || mode=="backup-live-cancel") &&
            !commands.empty() && commands.back()=="AT+CGDCONT?") {
            // Cancel with an old response waiting in the RX buffer.
            assert(!Serial1.rx.empty());
            return cancel();
        }
        const auto result=phone::pollBackupRead(volume);
        if (result==Result::Pending) {
            assert(volume==0xfe && profiles::samples.empty());
            return;
        }
        const bool busy=mode=="backup-live-busy";
        const bool error=mode=="backup-off-locked" || mode=="backup-off-incomplete" ||
            mode=="backup-off-malformed" || mode=="backup-off-swap" || mode=="backup-off-other" ||
            mode=="backup-off-store";
        if (result!=(busy ? Result::Busy : error ? Result::Error : Result::Ready)) {
            std::fprintf(stderr,"%s: unexpected result %d after %zu AT commands\n",
                         mode.c_str(),int(result),commands.size());
            assert(false);
        }
        assert(!commands.empty() && commands.front()==(cold ? "AT" : "AT+CLCC"));
        assert(phone::off()==cold && bool(Wire.bits&1u)!=cold);
        assert(m.state()==(cold ? ModemState::Off : ModemState::Idle));
        assert(!m.autoNetworkPending() && !phone::configuring());
        if (cold) assert(Wire.railOffs==unsigned(mode=="backup-off-cancel" ? 2 : 1));
        if (mode=="backup-off-cold") assert(Wire.powerPulses==1);
        const bool captured=(!busy && !error && mode!="backup-off-nosim" && mode!="backup-off-cache") ||
                            mode=="backup-off-store";
        assert(profiles::samples.size()==size_t(captured));
        if (captured) {
            const auto& p=profiles::samples.front();
            assert(p.apn==(retry ? "retry.example" : "Backup.Example") && p.ipv4==cold && p.mode==2 && p.ims==1);
            const std::string identity="jacce-sim-v1\n89860318760238610932\n460010222028133";
            uint8_t owner[32];
            modem::sha256(reinterpret_cast<const uint8_t*>(identity.data()),identity.size(),owner);
            assert(!std::memcmp(owner,p.owner.bytes,sizeof owner));
            for (const char* command:{"AT+CICCID","AT+CIMI"})
                assert(std::count(commands.begin(),commands.end(),command)==2);
            assert(std::count(commands.begin(),commands.end(),"AT+CGDCONT?")==1);
        }
        assert(volume==(busy || error ? 0xfe : mode=="backup-off-unsupported" ? 255 : retry ? 5 : cold ? 3 : 0));
        volume=0xfe;
        assert(phone::pollBackupRead(volume)==Result::Error && volume==0xfe);
        throw Done{};
    }
} backupProbe;

// Model a registration poll with no response in GSM-only mode.
// The module retains CNMP across its own loss of power. Only recovering the
// UART and PWRKEY, without a verified mode correction, would repeat the fault.
struct GsmLoss {
    bool enabled=false, explicitMode=false, trial=false, swap=false, queuedScan=false, waitingScan=false;
    bool mux=false, muxReply=false;
    bool requested=false, gsmRead=false, modelRead=false, simRead=false, lineFree=false;
    bool modeChecked=false, autoRead=false, bandsRead=false, cancelled=false, restoring=false;
    enum class Follow { Off, Select, Restore } follow=Follow::Off;
    bool directed=false, released=false, followDetached=false, searched=false;
    uint32_t gsmAt=0, failedAt=0, awakeAt=0, autoAt=0;
    unsigned probes=0, selectWrites=0, autoWrites=0, bandWrites=0;
    static constexpr char original[]="0X0000000000000180,0X00000000000800D5,0X0000";
    static constexpr char dcs[]="0X0000000000000080,0X00000000000800D5,0X0000";

    void setup() {
        enabled=mode.rfind("gsm-loss-",0)==0;
        if (!enabled) return;
        mux=mode.rfind("gsm-loss-cmux",0)==0;
        muxReply=mode=="gsm-loss-cmux-live";
        trial=mode.rfind("gsm-loss-trial",0)==0;
        explicitMode=mode=="gsm-loss-select" || trial || mux;
        swap=mode=="gsm-loss-swap" || mode=="gsm-loss-trial-swap";
        if (trial) {
            rig.resp["AT+CGMR"]=L("A011B15A7682M7")+L("OK");
            rig.resp["AT+CNSMOD?"]=L("+CNSMOD: 1,8")+L("OK");
            rig.resp["AT+COPS?"]=L("+COPS: 0,2,\"22201\",7")+L("OK");
            rig.resp["AT+CPSI?"]=L("+CPSI: LTE,Online,222-01,0x0010,321,78,EUTRAN-BAND20,6300,5,0,32,47,39,11")+L("OK");
            rig.resp["AT+CNBP?"]=L(std::string("+CNBP: ")+original)+L("OK");
        }
        rig.resp["AT+CNMP?"]=L(explicitMode ? "+CNMP: 2" : "+CNMP: 13")+L("OK");
        if (!explicitMode) noCoverage();
    }

    void noCoverage() {
        rig.resp["AT+CREG?"]=L("+CREG: 1,0")+L("OK");
        rig.resp["AT+CEREG?"]=L("+CEREG: 1,0")+L("OK");
    }

    // Keep the same modem, SIM, NVS and task across both trials. The
    // directed one is allowed to change COPS only, never CNMP or CNBP.
    bool followCommand(const std::string& p,std::string& reply) {
        assert(p.rfind("AT+CNMP=",0)!=0 && p.rfind("AT+CNBP=",0)!=0);
        assert(p.rfind("AT+CGATT=",0)!=0 && p.rfind("AT+CGDCONT=",0)!=0);
        if (p=="AT+COPS=2") {
            assert(follow==Follow::Select && !followDetached && !directed);
            assert(phone::rollbackPending() && !phone::txWindow.network());
            followDetached=true;
            noCoverage();
            rig.resp["AT+COPS?"]=L("+COPS: 2")+L("OK");
            rig.resp["AT+CGATT?"]=L("+CGATT: 0")+L("OK");
            rig.resp["AT+CGACT?"]=L("+CGACT: 1,0")+L("+CGACT: 8,0")+L("OK");
            reply=L("OK")+L("+CREG: 0")+L("+CEREG: 0");
            return true;
        }
        if (p=="AT+COPS=?") {
            assert(follow==Follow::Select && followDetached && !searched && !directed && !released);
            searched=true;
            reply=L("+COPS: (1,\"Other\",\"B\",\"00101\",0),(1,\"Home\",\"A\",\"22201\",7),")+
                  L("+CEREG: 0")+L("(1,\"Home\",\"A\",\"22201\",3),,(0-4),(0-2)")+L("OK");
            return true;
        }
        if (p.rfind("AT+COPS=1",0)==0) {
            assert(p=="AT+COPS=1,2,\"22201\",3" && follow==Follow::Select && !directed);
            assert(followDetached && searched && !released);
            assert(phone::rollbackPending() && !phone::txWindow.network());
            directed=true;
            rig.resp["AT+CREG?"]=L("+CREG: 1,1")+L("OK");
            rig.resp["AT+CNSMOD?"]=L("+CNSMOD: 1,1")+L("OK");
            rig.resp["AT+COPS?"]=L("+COPS: 1,2,\"22201\",0")+L("OK");
            rig.resp["AT+CPSI?"]=L("+CPSI: GSM,Online,222-01,0x0123,1,42,37,0,5")+L("OK");
            rig.resp["AT+CEREG?"]=L("+CEREG: 1,0")+L("OK");
            rig.resp["AT+CGREG?"]=L("+CGREG: 1,1")+L("OK");
            if (mode=="gsm-loss-trial-manual-cancel") modem::ModemRegression{*phone::theModem}.cancelTrialGsm();
            reply=L("OK")+L("+CEREG: 0")+L("+CREG: 1");
            return true;
        }
        if (p=="AT+COPS=0") {
            assert(follow==Follow::Restore && directed && !released && phone::rollbackPending());
            released=true;
            rig.resp["AT+CNSMOD?"]=L("+CNSMOD: 1,8")+L("OK");
            rig.resp["AT+COPS?"]=L("+COPS: 0,2,\"22201\",7")+L("OK");
            rig.resp["AT+CPSI?"]=L("+CPSI: LTE,Online,222-01,0x0010,321,78,EUTRAN-BAND20,6300,5,0,32,47,39,11")+L("OK");
            rig.resp["AT+CEREG?"]=L("+CEREG: 1,1")+L("OK");
            modem::ModemRegression{*phone::theModem}.cancelTrialGsm(); // A second cancellation cannot suppress rollback.
            reply=L("OK")+L("+CEREG: 1")+L("+CREG: 1");
            return true;
        }
        return false;
    }

    void followTick() {
        if (!phone::requests.empty() || phone::configuring() || !phone::toolLinkIdle()) return;
        assert(profiles::choices.empty() && bandWrites==2 && selectWrites==1 && autoWrites==1);
        const auto flags=modem::ModemRegression{*phone::theModem}.trialGsmFlags();
        const bool ok=follow==Follow::Restore || mode!="gsm-loss-trial-manual-cancel";
        assert(std::count_if(phone::events.begin(),phone::events.end(),[ok](const auto& e) {
            return e.type==EventType::SimService && e.id==11 && e.flag==ok && e.value==(ok ? 2 : -1);
        })==1);
        if (follow==Follow::Select) {
            assert(directed && !released && phone::rollbackPending());
            assert((flags&0x147u)==0x107u && (flags&(7u<<25))==(7u<<25));
            assert((flags&(1u<<22)) && bool(flags&(1u<<23))==ok);
            assert(bool(flags&(1u<<24))==ok); // synthetic CGREG reports home
            phone::events.clear();
            follow=Follow::Restore;
            assert(phone::simService(modem::SimAction::RadioMode,"2"));
            return;
        }
        assert(released && !phone::rollbackPending());
        throw Done{};
    }

    bool handle(const std::string& p,std::string& reply) {
        assert(p!="AT+CPOF");
        if (follow==Follow::Off) assert(p!="AT+COPS=?" && p!="AT+COPS=2");
        if (failedAt && !awakeAt) {
            if (mux && framed) {
                if (muxReply && probes==2) {
                    assert(p.rfind("AT+CNMP=",0)!=0);
                    return false;
                }
                // Registration is stale but the two sense lines are still
                // driven. Probe only DLCI 1; never press the key on live EN.
                assert(p=="AT" && probes<2 && !Wire.railOffs && !Wire.powerPulses);
                assert(t-failedAt>=9000+1200*probes);
                ++probes;
                if (muxReply && probes==2) {
                    rig.resp["AT+CREG?"]=L("+CREG: 1,1")+L("OK");
                    reply=L("OK")+L("+CREG: 1");
                }
                return true;
            }
            if (mux) assert(!muxReply && Wire.railOffAt && t-Wire.railOffAt>=2300);
            if (!Wire.releaseAt || t-Wire.releaseAt<7000) {
                // A late final from a DCS command cannot establish that the
                // UART survived. The two probes require distinct prefixes.
                if (trial && probes<2) {
                    assert(p==(probes ? "AT+CNMP?" : "AT+CSQ"));
                    assert(t-failedAt>=4000+1200*probes);
                } else assert(p=="AT");
                assert(!framed);
                ++probes;
                return true;
            }
            assert(p=="AT" && probes>=3 && Wire.pressAt-failedAt>=(trial ? 6400u : 11400u) &&
                   Wire.releaseAt-Wire.pressAt==(mux ? 50u : 200u));
            awakeAt=t;
            pads.driven=phone::MaxModemInputs::mask;
            if (swap) {
                rig.resp["AT+CICCID"]=L("+ICCID: 89860318760238610958")+L("OK");
                rig.resp["AT+CIMI"]=L("460010222028158")+L("OK");
            }
        }
        if (trial && p=="AT+CNMP=?") {
            reply=L("+CNMP: (2,13,38)")+L("OK");
            return true;
        }
        if (follow!=Follow::Off) return followCommand(p,reply);
        if (p.rfind("AT+CNBP=",0)==0) {
            assert(trial && requested && (!cancelled || restoring) && phone::rollbackPending());
            const auto* bands=awakeAt || restoring ? original : dcs;
            assert(p==std::string("AT+CNBP=")+bands);
            assert(awakeAt || restoring ? !swap && (autoRead || restoring) && bandWrites==1 :
                                          !selectWrites && !bandWrites);
            ++bandWrites;
            rig.resp["AT+CNBP?"]=L(std::string("+CNBP: ")+bands)+L("OK");
            if (mode=="gsm-loss-trial-armed") {
                // First cancel a trial with the band write in flight, then
                // cancel again during rollback. Recovery must still finish.
                modem::ModemRegression{*phone::theModem}.cancelTrialGsm();
                cancelled=true;
            }
            reply=L("OK");
            return true;
        }
        if (restoring && p=="AT+CNBP?" && bandWrites==2) bandsRead=true;
        if (awakeAt) {
            if (p=="AT+CNBP?" && bandWrites==2) bandsRead=true;
            if (p=="AT+CGMM") modelRead=true;
            if (p=="AT+CIMI") simRead=true;
            if (p=="AT+CLCC") lineFree=true;
            if (p=="AT+CNMP?") {
                if (autoWrites) autoRead=true;
                else modeChecked=true;
            }
            if (p=="AT+CNMP=2") {
                assert(!swap && !autoWrites && modelRead && simRead && lineFree && modeChecked);
                assert(phone::rollbackPending()==trial);
                ++autoWrites;
                autoAt=t;
                assert(autoAt-awakeAt<5000);
                rig.resp["AT+CNMP?"]=L("+CNMP: 2")+L("OK");
                rig.resp["AT+CREG?"]=L("+CREG: 1,1")+L("OK");
                rig.resp["AT+CEREG?"]=L("+CEREG: 1,1")+L("OK");
                reply=L("OK");
                return true;
            }
            assert(p.rfind("AT+CNMP=",0)!=0);
            return false;
        }
        if (p=="AT+CNMP=13") {
            assert(explicitMode && requested && !selectWrites);
            assert(phone::rollbackPending()==trial);
            assert(bandWrites==unsigned(trial) && !cancelled);
            assert(trial ? !phone::txWindow.network() : phone::txWindow.limitMs==45000u);
            ++selectWrites;
            noCoverage();
            rig.resp["AT+CNMP?"]=L("+CNMP: 13")+L("OK");
            reply=L("OK")+L("+CREG: 0")+L("+CEREG: 0");
            return true;
        }
        assert(p.rfind("AT+CNMP=",0)!=0);
        if (p=="AT+CNMP?" && (!explicitMode || selectWrites) && !gsmRead) {
            gsmRead=true;
            gsmAt=t;
        }
        if (mode=="gsm-loss-trial-cancel" && requested && p=="AT+CNBP?") {
            assert(!gsmRead && !cancelled);
            modem::ModemRegression{*phone::theModem}.cancelTrialGsm();
            cancelled=true;
        }
        if (mode=="gsm-loss-trial-full" && requested && p=="AT+CPSI?") {
            // Exhaust the available entries immediately before arming.
            test::bounded=true;
            test::pages=1;
        }
        // Simulate UART silence between the CNMP and CNBP readbacks.
        // For UI mode changes, omit the first registration response.
        if (gsmRead && p==(trial ? "AT+CNBP?" : "AT+CREG?") && (explicitMode || t-gsmAt>=8000)) {
            if (!trial) assert(phone::theModem->state()==ModemState::Registering);
            assert(framed==mux && datalink::state()==datalink::State::Down);
            if (trial) assert(profiles::choices.empty() && profiles::observedMode!=13);
            else if (explicitMode) assert(profiles::choices.size()==1 && profiles::choices[0].mode==13);
            failedAt=t;
            profiles::observedMode=-1;
            if (!mux) {
                pads.driven=0;
                ++phone::rxLineErrors;
                reply.assign(1,'\0');
            }
            return true;
        }
        return false;
    }

    void tick(modem::Modem& m) {
        assert(Wire.powerPulses<=1 && !pdpWrites);
        if (mux && Wire.railOffs) {
            // Both AT probes failed. Only the normal timed restart may
            // detach the multiplexer while the modem pins are driven.
            assert(!muxReply && Wire.railOffs==1 && !framed);
            assert(Wire.railOffAt-failedAt>=41000);
            if (m.state()==ModemState::Off) {
                assert(probes==2 && !(Wire.bits&1u) && !Wire.powerPulses);
                return;
            }
            assert((Wire.bits&1u) && Wire.railOnAt-Wire.railOffAt>=2300);
        } else {
            assert(!Wire.railOffs && (Wire.bits&1u));
            if (mux) assert(!Wire.powerPulses);
        }
        if (mux && !requested) {
            if (!phase && t>6000 && m.registered() && !phone::configuring()) {
                dataRequest=t;
                assert(phone::dataUp());
                ++phase;
            } else if (phase==1 && datalink::state()==datalink::State::Up) {
                assert(framed && m.muxReady() && phone::dataDown());
                ++phase;
            }
            if (phase<2 || datalink::state()!=datalink::State::Down || !phone::toolLinkIdle()) return;
        }
        if (muxReply && failedAt && t-failedAt>15000) {
            assert(probes==2 && m.registered() && m.muxReady() && framed && !autoWrites);
            assert(profiles::choices.size()==1 && profiles::choices[0].mode==13);
            throw Done{};
        }
        if (explicitMode && !requested && t>6000 && m.registered() && !phone::configuring()) {
            requested=true;
            assert(trial ? modem::ModemRegression{m}.trialGsm() : phone::simService(modem::SimAction::RadioMode,"13"));
            if (mode=="gsm-loss-trial-queued") {
                modem::ModemRegression{*phone::theModem}.cancelTrialGsm();
                cancelled=true;
            }
        }
        if (mode=="gsm-loss-trial-armed" && cancelled && phone::requests.empty() && !phone::configuring()) {
            assert(!selectWrites && !autoWrites && profiles::choices.empty());
            if (!restoring) {
                assert(bandWrites==1 && phone::rollbackPending());
                assert(phone::simService(modem::SimAction::RadioMode,"2"));
                restoring=true;
                return;
            }
            assert(bandsRead && bandWrites==2 && !phone::rollbackPending());
            assert(std::count_if(phone::events.begin(),phone::events.end(),[](const auto& e) {
                return e.type==EventType::SimService && e.id==11 && e.flag && e.value==2;
            })==1);
            throw Done{};
        }
        if ((cancelled || test::bounded) && !restoring && phone::requests.empty() && !phone::configuring()) {
            assert(!phone::rollbackPending() && !bandWrites && !selectWrites && !autoWrites);
            assert(profiles::choices.empty() && m.registered());
            assert(std::count_if(phone::events.begin(),phone::events.end(),[](const auto& e) {
                return e.type==EventType::SimService && e.id==11 && !e.flag;
            })==1);
            throw Done{};
        }
        if (failedAt && !explicitMode && !swap && !queuedScan && t-failedAt>=1000) {
            // The scan request arrives after CREG has already lost the
            // transport. It must not be sent on the next boot.
            queuedScan=true;
            assert(phone::simService(modem::SimAction::ScanOperators));
        }
        if (queuedScan && t-failedAt<8000 && phone::requests.empty() &&
            phone::configuring() && !phone::networkCommandPending())
            waitingScan=true;
        if (!awakeAt) return;
        assert(Wire.powerPulses==1 && selectWrites==unsigned(explicitMode));
        if (follow!=Follow::Off) return followTick();
        if (swap) {
            if (t-awakeAt<10000) return;
            assert(simRead && !autoWrites && profiles::choices.empty());
            assert(phone::rollbackPending()==trial && bandWrites==unsigned(trial));
            assert(std::any_of(phone::events.begin(),phone::events.end(),[](const auto& e) {
                return e.type==EventType::SimChecked && e.sim_changed;
            }));
            throw Done{};
        }
        if (!autoRead || !m.registered() || phone::configuring() || (trial && !bandsRead)) return;
        // A verified automatic rollback is an observation, not an
        // instruction to replace a user choice in a pending restore.
        assert(autoWrites==1 && (trial ? profiles::observedMode!=13 : profiles::observedMode==2));
        assert(!phone::rollbackPending());
        assert(profiles::choices.size()==unsigned(explicitMode && !trial));
        if (explicitMode && !trial) assert(profiles::choices.front().mode==13);
        if (trial) {
            assert(bandWrites==2 && bandsRead);
            assert(std::none_of(phone::events.begin(),phone::events.end(),[](const auto& e) {
                return e.type==EventType::SimService && e.id==11 && e.flag && e.value==13;
            }));
            if (mode.rfind("gsm-loss-trial-manual",0)==0) {
                if (!phone::toolLinkIdle() || t-autoAt<10000) return;
                assert(!(modem::ModemRegression{*phone::theModem}.trialGsmFlags()&(3u<<22)));
                phone::events.clear();
                follow=Follow::Select;
                assert(modem::ModemRegression{m}.trialGsm(true));
                return;
            }
        }
        if (queuedScan) assert(waitingScan && std::count_if(phone::events.begin(),phone::events.end(),[](const auto& e) {
            return e.type==EventType::SimService && e.id==12 && !e.flag;
        })==1);
        std::printf("GSM loss: automatic mode restored %u ms after AT resumed\n",autoAt-awakeAt);
        throw Done{};
    }
} gsmLoss;

// Exercise the real asynchronous AT task with a detached radio, including
// the interval when no serving operator or EPS data context exists.
struct ScanFixture {
    bool detached=false;
    bool lost=false;
    unsigned searches=0,restores=0,clockStops=0,clockStarts=0,markers=0;
    uint32_t heldAt=0;
    std::string held;
    void start() {
        rig.resp["AT+COPS?"]=L("+COPS: 0,2,\"22201\",7")+L("OK");
        rig.resp["AT+CLCC"]=L("OK");
        rig.resp["AT+COPS=?"]=L("+COPS: (1,\"Carrier\",\"Op\",\"001001\",7),,(0-4),(0-2)")+L("OK");
        assert(phone::simService(modem::SimAction::ScanOperators));
    }
    bool handle(const std::string& p,std::string& reply) {
        if (lost) {
            if (markers<2) {
                assert(p==(!markers ? "AT+CSQ" : "AT+CNMP?"));
                ++markers;
                return true;
            }
            // Both probe deadlines and a final unframed AT must elapse
            // before a key pulse. Model the subsequent eight-second boot.
            assert(p=="AT" && !framed && Wire.powerPulses<=1);
            if (!Wire.releaseAt || t-Wire.releaseAt<8000) return true;
            assert(Wire.releaseAt-Wire.pressAt==200);
            pads.driven=phone::MaxModemInputs::mask;
            lost=detached=false;
            clockStarts=1; // The scan's sleep policy ended with the session.
            return false;
        }
        if (p=="AT+CSCLK=0") {
            assert(managedSleep && !clockStops++ && !searches && !detached);
            reply=L("OK");
        } else if (p=="AT+CSCLK=1" && clockStops && !clockStarts) {
            ++clockStarts;
            reply=L("OK");
        } else if (p=="AT+COPS=2") {
            assert(!detached && !searches);
            assert(clockStops==1 && !clockStarts);
            detached=true;
            reply=L("OK");
        } else if (detached) {
            if (p=="AT+COPS?") reply=L("+COPS: 2")+L("OK");
            else if (p=="AT+CREG?") reply=L("+CREG: 1,0")+L("OK");
            else if (p=="AT+CEREG?") reply=L("+CEREG: 1,11")+L("OK");
            else if (p=="AT+CGACT?") reply=L("+CGACT: 1,0")+L("OK");
            else if (p=="AT+COPS=?") {
                assert(!searches++);
                reply=rig.resp.at(p);
            } else if (mode=="park-late" && (p=="AT+CSQ" || p=="AT+CNMP?")) {
                assert(!restores);
                if (!markers++) {
                    // A late final from the old scan cannot satisfy a new probe.
                    assert(p=="AT+CSQ" && t-heldAt>=65000);
                    held.swap(reply);
                } else {
                    assert(markers==2 && p=="AT+CNMP?" && t-heldAt>=74000);
                    reply=L("+CNMP: 2")+L("OK");
                }
            } else if (p=="AT+COPS=0") {
                assert(searches==1 && !restores++);
                if (mode=="park-late") assert(markers==2);
                if (mode=="scan-rejoin") {
                    reply=L("ERROR");
                    return true;
                }
                detached=false;
                reply=L("OK")+L("+CREG: 1")+L("+CEREG: 1");
            } else return false;
        } else return false;
        if ((mode=="park-scan" && (p=="AT+COPS=2" || p=="AT+COPS=?" || p=="AT+COPS=0")) ||
            ((mode.rfind("scan-",0)==0 || mode=="park-late" || mode=="park-loss") && p=="AT+COPS=?")) {
            assert(held.empty());
            heldAt=t;
            held.swap(reply);
        }
        return true;
    }
} scanFixture;

struct Peer : Cmux::Sink {
    Cmux parser{[](const uint8_t *d, size_t n) { Serial1.rx.insert(Serial1.rx.end(), d, d + n); }, *this};
    std::string partial[3];
    int expected = 0;
    void onCmuxControl(uint8_t dlci, uint8_t type) override {
        if (parkedTest && type == Cmux::kDisc) {
            assert(dlci==2 && !discCount && datalink::state()==datalink::State::Down);
            if (mode=="park-scan" || mode=="park-late") {
                assert(hasEvent(EventType::SimService,12,mode=="park-scan" ? "+COPS:" : "Timeout"));
                expected=2;
            }
            ++discCount;
            if (mode=="park-timeout") return;
            uint8_t frame[] = {0xf9, uint8_t(dlci << 2 | 1), uint8_t(Cmux::kUa | Cmux::kPf), 1, 0, 0xf9};
            frame[4] = Cmux::fcs(frame + 1,3);
            Serial1.rx.insert(Serial1.rx.end(),frame,frame+6);
            return;
        }
        assert(type == Cmux::kSabm);
        assert(dlci == expected);
        if (dlci == 0 && ++probes == 1)
            return; // lose the first SABM, require retry
        if ((mode == "fail-control" && dlci == 0) || (mode == "fail-at" && dlci == 1) ||
            (mode == "fail-data" && dlci == 2))
            return;
        if (dlci == 1 && (mode == "cancel" || mode == "rat-data" || mode == "ims-data")) {
            assert(phone::dataDown());
            cancelled = true;
        }
        ++expected;
        uint8_t frame[] = {0xf9, uint8_t(dlci << 2 | 1), uint8_t(Cmux::kUa | Cmux::kPf), 1, 0, 0xf9};
        frame[4] = Cmux::fcs(frame + 1, 3);
        Serial1.rx.insert(Serial1.rx.end(), frame, frame + 6);
    }
    void send(std::string text, uint8_t dlci = 1) {
        if (text.empty())
            return;
        if (framed)
            parser.send(dlci, reinterpret_cast<const uint8_t *>(text.data()), text.size());
        else
            Serial1.rx.insert(Serial1.rx.end(), text.begin(), text.end());
    }
    void onCmuxData(uint8_t dlci, const uint8_t *d, size_t n) override {
        assert(dlci == 1 || dlci == 2);
        if (framed)
            assert(expected > dlci);
        for (size_t i = 0; i < n; ++i) {
            char c = d[i];
            std::string &p = partial[dlci];
            if (c != '\r' && c != '\x1A') {
                p += c;
                continue;
            }
            // Managed sleep is armed at boot, but AT traffic requires DTR low.
            assert(!phone::dtrOutputHigh());
            if (!emergencyFixtureNumber.empty() && p.rfind("ATD",0)==0) {
                // Synthetic UART only. End every attempt locally and fail on
                // an unexpected route, changed number or duplicate attempt.
                assert(mode!="sos-lost-network" && mode!="sos-wrong-network" && mode!="sos-cancelled");
                assert(p=="ATD"+emergencyFixtureNumber+";" && !callAttempts);
                ++callAttempts;
                send(L("+CME ERROR: 3"));
                p.clear();
                continue;
            }
            std::string reply;
            if (gsmLoss.enabled && dlci==1 && gsmLoss.handle(p,reply)) {
                send(reply);
                p.clear();
                continue;
            }
            if (recoveryTest && dlci==1) {
                if (p=="AT+CLCC" && phase>=2) recoveryLineFree=true;
                if (p=="AT+CNMP=38" || p=="AT+CNMP=2") {
                    assert(!modeChanges++ && phase==2 && recoveryLineFree);
                    assert(p==(mode=="recover-register" ? "AT+CNMP=2" : "AT+CNMP=38"));
                    rig.resp["AT+CNMP?"]=L(mode=="recover-register" ? "+CNMP: 2" : "+CNMP: 38")+L("OK");
                    rig.resp["AT+CREG?"]=L("+CREG: 1,1")+L("OK");
                    rig.resp["AT+CEREG?"]=L("+CEREG: 1,1")+L("OK");
                    send(L("OK"));
                    p.clear();
                    continue;
                }
                if (p=="AT+CNMP?" && modeChanges) recoveryReadback=true;
                if (mode=="recover-lost" && phase==1) {
                    // A non-responsive registration poll followed by two
                    // failed health probes, while the power latch stays on.
                    p.clear();
                    continue;
                }
            }
            if ((mode=="cellular-tools" || mode=="park-scan" || mode=="park-late" ||
                 mode=="park-loss" || mode.rfind("scan-",0)==0) &&
                dlci==1 && scanFixture.handle(p,reply)) {
                send(reply);
                p.clear();
                continue;
            }
            if (backupProbe.started) {
                assert(dlci==1);
                send(backupProbe.reply(p));
                p.clear();
                continue;
            }
            if (p == "AT+CSCLK=1") {
                ++managedSleep;
                if (retryClock) {
                    if (managedSleep==1) rejectedAt=t;
                    else assert(managedSleep==2 && t-rejectedAt>=15000);
                    rig.resp[p] = L(managedSleep==1 ? "ERROR" : "OK");
                }
            }
            if (pppStandby && phase>=2 && phase<=3 && p=="AT+CLCC") {
                if (checks) assert(t-lastCheck>=3000 && t-lastCheck<=3010);
                ++checks;
                lastCheck = t;
            }
            if (fullCycles && phase == 2) {
                if (p == "AT+CLCC") {
                    if (checks) {
                        assert(t-lastCheck >= timedWatchdog);
                        assert(t-lastCheck <= timedWatchdog+50);
                    }
                    ++checks;
                    lastCheck = t;
                } else if (p == "AT+CMGL=4") ++sweeps;
                else if (p == "AT+CREG?" || p == "AT+CEREG?") ++registrations;
                else { std::fprintf(stderr,"unexpected idle AT %s\n",p.c_str()); assert(false); }
            }
            if (p == "AT+CIMI" && cfunVerified) {
                // CFUN=1 alone cannot confirm the write while the SIM identity
                // is still unknown. No result or PPP before this reply.
                assert(phone::theModem->autoNetworkPending() && !framed);
                assert(!hasEvent(EventType::SimService, 10, ""));
            }
            assert(p != "AT+CSCLK=0");
            if (p == "AT*IMSCFG=\"switch\",on") {
                assert(dlci == 1 && mode == "ims-data" && phase == 13 && !modeChanges);
                ++modeChanges;
            } else if (p == "AT*IMSRCFG=\"switch\"" && mode == "ims-data") {
                send(L(modeChanges ? "*IMSRCFG: \"switch\",\"on\"" :
                                     "*IMSRCFG: \"switch\",\"off\"") + L("OK"));
            } else if (p == "AT+CNMP=2") {
                assert(dlci == 1 && mode == "rat-data" && phase == 13 && !modeChanges);
                ++modeChanges; // Hold response while the UI also asks for PPP.
            } else if (p == "AT+CNMP?" && mode == "rat-data")
                send(L(modeChanges ? "+CNMP: 2" : "+CNMP: 38") + L("OK"));
            else if (dlci == 2 && mode == "apn-read") {
                assert(p == "AT+CGDCONT?" && !consoleReads);
                ++consoleReads;
                send(rig.answerFor(p), 2);
            } else if (dlci == 2 && mode == "apn-ppp-retry") {
                if (p == "AT+CGCONTRDP") {
                    if (phase == 1) {
                        send(L("+CGCONTRDP: 8,6,\"ims\",\"10.0.0.1\",,\"192.0.2.1\"") +
                             L("+CGCONTRDP: 1,5,\"web.example\",\"" + std::string(220, '0') +
                               "\", ,\"10.20.30.40\", \"10.20.30.41\"") + L("OK"), 2);
                    } else assert(phase == 3); // Next probe times out.
                } else {
                    assert(p == "ATD*99#");
                    datalink::stall = phase == 1;
                    send(L("CONNECT 115200"), 2);
                }
            } else if (dlci == 2 && mode == "apn-cancel") {
                if (phase==1) {
                    assert(p=="AT+CGCONTRDP" && phone::dataDown());
                    injected=t;
                    ++phase;
                } else if (phase==3 && p=="ATD*99#") {
                    assert(phone::dataDown());
                    injected=t;
                    ++phase;
                } else {
                    assert(phase==3 || phase==6);
                    assert(p=="AT+CGCONTRDP" || p=="ATD*99#");
                    send(p=="ATD*99#" ? L("CONNECT") : L("OK"),2);
                }
            } else if (dlci == 2 && mode == "apn-dns-ring") {
                assert(p == "AT+CGCONTRDP" && phase == 1);
                send(L("RING") + L("+CLIP: \"" + number + "\",145"));
                send(L("OK"), 2);
                ++phase;
            } else if (dlci == 2) {
                assert(usesData());
                assert(!phone::theModem->autoNetworkPending());
                assert(p == "AT+CGCONTRDP" || p == "ATD*99#");
                send(p == "ATD*99#" ? L("CONNECT") : L("OK"), 2);
            } else if (plainRead && phase == 2 && p == "AT+CGDCONT?") {
                assert(!framed && !consoleReads);
                ++consoleReads;
                send(rig.answerFor(p));
            } else if (mode == "apn-auto-boot" && !phase && p == "AT+CGDCONT?") {
                assert(!framed && phone::theModem->autoNetworkPending());
                assert(phone::dataUp());
                dataRequest = t;
                ++phase; // Hold the response as the UI tries to bring up PPP.
            } else if (p.find("AT+CGDCONT=") == 0) {
                assert(mode == "apn-manual" && phase == 1 && dlci == 1 && !pdpWrites);
                assert(p == "AT+CGDCONT=1,\"IPV4V6\",\"data.example\"");
                ++pdpWrites;
                rig.resp["AT+CGDCONT?"] = L("+CGDCONT: 1,\"IPV4V6\",\"data.example\"") + L("OK");
                send(L("OK"));
            } else if (p == "AT+CFUN=0" || p == "AT+CFUN=1" || p == "AT+CFUN?") {
                assert((mode == "apn-manual" || mode == "apn-recheck") && phase == 1 && dlci == 1);
                assert(phone::theModem->autoNetworkPending() && !framed);
                if (p == "AT+CFUN=0") {
                    assert(!cfunOff && !cfunOn && !cfunVerified);
                    ++cfunOff;
                } else if (p == "AT+CFUN=1") {
                    assert(cfunOff == 1 && !cfunOn && !cfunVerified);
                    ++cfunOn;
                } else {
                    assert(cfunOff == 1 && cfunOn == 1 && !cfunVerified);
                    ++cfunVerified;
                    send(L("+CFUN: 1"));
                }
                send(L("OK"));
            } else if (c == '\x1A') {
                ++sends;
                assert(p.size() >= 200);
                if (mode == "tx-cms332") {
                    Wire.mv = 3759;
                    send(L("+CMS ERROR: 332"));
                } else send(L("+CMGS: 77") + L("OK"));
            } else if (p.find("AT+CMGS=") == 0)
                send("\r\n>");
            else if (p == "AT+CMUX=0") {
                assert(!framed);
                assert(dataRequest && !phone::theModem->autoNetworkPending());
                // Only selected scenarios request data immediately after SMS.
                if (parkedTest || gsmLoss.mux) assert(!sends && phase==1 && t-dataRequest<2900);
                else if (mode.find("apn-") != 0) assert(t - dataRequest >= 2900);
                if (mode == "refused") {
                    send(L("ERROR"));
                    refused = true;
                } else {
                    send(L("OK"));
                    framed = true;
                }
            } else if (p == "AT" && (mode == "cold-start" || mode == "release-retry" || mode == "slow-key") &&
                       (!Wire.releaseAt || t - Wire.releaseAt < 8000)) {
                // Allow one PWRKEY pulse and a full cold boot window.
                assert(Wire.powerPulses <= 1);
                assert(t >= 1500);
            } else if (p == "ATA" || p == "ATD" + number + ";") {
                if (mode == "audio-retry" || mode == "audio-fault") {
                    assert(!(Wire.bits & (1u << XL9555_AUDIO_SEL)));
                    assert(Wire.failedAmpWrites == 3);
                } else {
                    assert(Wire.bits & (1u << XL9555_AUDIO_SEL));
                    assert(Wire.bits & (1u << XL9555_AMP_EN));
                }
                ++callAttempts;
                if (mode == "tx-reset" || (mode == "tx-reset-guard" && phase == 1)) {
                    Wire.mv = 3661;
                    send(L("RDY"));
                } else {
                    if (mode == "ims-csfb")
                        rig.resp["AT+CLCC"] = L("+CLCC: 1,0,0,0,0") + L("OK");
                    send(mode == "call-error" ? L("+CME ERROR: 3") : L("OK") + L("VOICE CALL: BEGIN"));
                }
            } else if (p == "AT+CHUP")
                send(L("OK") + L("NO CARRIER"));
            else if (p == "AT+CLCC" &&
                     (phone::theModem->state() == ModemState::Incoming || (mode == "no-ri" && phase == 1)))
                send(L("+CLCC: 1,1,4,0,0,\"" + number + "\",145") + L("OK"));
            else if (p == "AT+CLCC" && phone::theModem->state() == ModemState::Active)
                send(L("+CLCC: 1,1,0,0,0,\"" + number + "\",145") + L("OK"));
            else
                send(rig.answerFor(p));
            p.clear();
        }
    }
} peer;
// The task yields here. Feed wire replies, advance the fake clock and
// introduce phone events only when their preconditions are satisfied.
void simulatedWait(int, uint32_t delayMs) {
    if (mode.rfind("off-idle-",0)==0) {
        const auto start=UINT32_MAX-90000u;
        const auto elapsed=uint32_t(t-start);
        auto before=taskNotifications;
        if(phase==0){
            assert(phone::off() && delayMs==60000 && stackChecks==0);
            t+=delayMs;
            ++phase;
        }else if(phase==1){
            assert(phone::off() && stackChecks==1);
            if(mode=="off-idle-low"){
                assert(delayMs==60000);
                stackRoom=9999;
                t+=delayMs;
            }else{
                assert(delayMs==portMAX_DELAY);
                assert(!power::deadlines.due[power::DuePhone-power::DueUi].load());
                t+=241137;
                phone::wakeAudio();
                assert(taskNotifications>before);
            }
            ++phase;
        }else if(phase==2){
            assert(phone::off() && stackChecks==2 && delayMs==portMAX_DELAY);
            assert(!Wire.portWrites && Serial1.tx.empty());
            if(mode=="off-idle-low")throw Done{};
            t+=7341;
            if(mode=="off-idle-power")assert(phone::setPower(true));
            else phone::setStandby(false,90000);
            assert(taskNotifications>before);
            injected=t;
            ++phase;
        }else if(mode=="off-idle-power"){
            assert(delayMs!=portMAX_DELAY && elapsed<320000);
            if(phone::theModem->state()!=ModemState::Off){
                assert(!phone::off() && t-injected<10000);
                throw Done{};
            }
            t+=delayMs;
        }else{
            assert(phone::off() && delayMs==60000-7341 && stackChecks==2);
            throw Done{};
        }
        return;
    }
    if (mode == "offline-minute") {
        assert(phone::off() && !Wire.portWrites && Serial1.tx.empty());
        assert(stackChecks == t/60000 && delayMs == 60000 - t%60000);
        if (t == 180000) {
            assert(phase == 4 && stackChecks == 3);
            throw Done{};
        }
        assert(phase++ < 4);
        if (t == 60000) {
            t += 59137;
            auto before = taskNotifications;
            phone::wakeAudio();
            assert(taskNotifications > before);
        } else t += delayMs;
        return;
    }
    const uint32_t limit=mode=="park-scan" || mode=="park-late" || mode=="park-loss" ? 210000 :
        fullCycles ? 2*timedWatchdog+40000 :
        gsmLoss.enabled || recoveryTest || mode.rfind("scan-",0)==0 ? 120000 :
        mode=="call-error" || mode=="apn-ppp-retry" ? 80000 : 40000;
    assert(t<limit);
    auto &m = *phone::theModem;
    if (!sleepScenario) assert(!m.dtrHigh());
    if (mode.rfind("cut-",0)==0 && m.state()==ModemState::Off && phase) {
        if (phase==1) {
            if (mode=="cut-direction") {
                assert(phone::off() && !Wire.powerPulses && Wire.railOffs==1);
                assert(Wire.config==0xf800 && !(Wire.bits&1u));
                throw Done{};
            }
            assert(!phone::off() && !Wire.powerPulses);
            injected=t;
            if (mode=="cut-cancel") {
                assert(Wire.rejectedCuts==3 && (Wire.bits&1u));
                assert(phone::setPower(true));
                phase=4;
                return;
            }
            if (mode=="cut-stuck") {
                assert(Wire.railOffs==1 && !(Wire.bits&1u));
                Wire.forcedHigh=0;
            } else assert(Wire.rejectedCuts==3 && (Wire.bits&1u));
            ++phase;
        }
        if (phase==2 && !phone::off()) {
            assert(delayMs>0 && t-injected<8500);
            t+=delayMs;
            return;
        }
        if (phase==2) {
            const unsigned expected=mode=="cut-repeat"?7000:1000;
            assert(t-injected>=expected && t-injected<expected+100);
            assert(!(Wire.bits&1u) && !(Wire.config&1u) && !Wire.powerPulses && Wire.railOffs==1);
            std::printf("EN off confirmed after %u ms, rejected cuts %u\n",t-injected,Wire.rejectedCuts);
            injected=t;
            assert(phone::setPower(true));
            ++phase;
            return;
        }
        assert(t-injected<2400 && bool(Wire.bits&1u)==(phase==4));
    }
    if (mode.rfind("quietboot-",0)==0) {
        assert(m.state()==ModemState::Off && Serial1.tx.empty() && !Wire.powerPulses);
        if (!phone::off()) {
            assert(mode=="quietboot-nack" && phase==0 && delayMs==1000);
            assert(Wire.rejectedCuts==1 && Wire.bits==0x06b3);
            ++phase;t+=delayMs;
            return;
        }
        assert(delayMs==60000-t && Wire.bits==0x06b2 && Wire.config==0xf800);
        assert(Wire.railOffs==unsigned(mode!="quietboot-clean"));
        assert(Wire.portWrites==Wire.railOffs+Wire.rejectedCuts);
        assert(phase==int(mode=="quietboot-nack"));
        assert(!(io.outputs()&1u));
        for(unsigned i=0;i<5;++i){
            const auto prior=Wire.portWrites;
            assert(io.confirmModemOff(true) && prior==Wire.portWrites);
        }
        throw Done{};
    }
    if (mode == "offline-wake") {
        if (phase == 0) {
            assert(m.state() == ModemState::Off && delayMs == 60000);
            t += 27341;
            auto before = taskNotifications;
            assert(phone::setPower(true));
            assert(taskNotifications > before);
            injected = t;
            ++phase;
            return; // notification interrupts the wait
        }
        assert(t - injected < 10000);
        if (m.state() != ModemState::Off) {
            assert(!phone::off());
            throw Done{};
        }
    }
    if (mode == "missing-xl") {
        assert(hasEvent(EventType::Diagnostics, 3, "XL9555 missing / ES8311 --"));
        assert(m.state() == ModemState::Off && Wire.bits == 0 && Serial1.tx.empty());
        assert(!phone::off() && !Wire.portWrites && delayMs==1000);
        throw Done{};
    }
    if (m.state()==ModemState::Off || (scanFixture.lost && !phone::theUart->multiplexed()))
        framed = false;
    auto tx = std::move(Serial1.tx);
    Serial1.tx.clear();
    if (!tx.empty()) {
        if (framed)
            peer.parser.feed(tx.data(), tx.size());
        else
            peer.onCmuxData(1, tx.data(), tx.size());
    }
    assert(peer.parser.badFrames() == 0);
    if (backupProbe.enabled) {
        t+=Serial1.rx.empty() ? std::max(1u,std::min(delayMs,50u)) : 1;
        return backupProbe.tick(m);
    }
    if (pppStandby && phase>=2) {
        assert(m.muxReady() && pm::modemHeld && !m.dtrHigh() && !phone::parkedUiIdle());
        assert(!Wire.railOffs && !discCount && delayMs>0 && delayMs<=1000);
        if (phase<=3) assert(datalink::state()==datalink::State::Up);
        if (!Serial1.rx.empty()) ++t;
        else if (phase==2 && t-injected>8000 && delayMs>500) {
            assert(checks>=2 && sleepWaits>=4);
            t+=17;
            peer.send("data",2);
            injected=t;
            ++phase;
        } else if (phase==3 && delayMs>500) {
            assert(t-injected>=1000);
            t+=11;
            phone::onRi();
            if (mode=="park-up-call") peer.send(L("RING")+L("+CLIP: \"" + number + "\",145"));
            else peer.send(L("+CMTI: \"SM\",3"));
            injected=t;
            ++phase;
        } else if (phase==4 && delivered) {
            assert(t-injected<1000);
            std::printf("PPP standby: %u long waits, %u CLCC, delivery %u ms\n",sleepWaits,checks,t-injected);
            throw Done{};
        } else {
            if (phase==2 && delayMs>500) ++sleepWaits;
            if (phase==3 && t-injected<1000) assert(delayMs<=250);
            t+=delayMs;
        }
        return;
    }
    if (fullCycles && phase == 2) {
        assert(delayMs > 0 && delayMs <= 1000);
        if (previousDtr != m.dtrHigh()) {
            previousDtr = m.dtrHigh();
            if (!previousDtr) { ++wakes; lastWake = t; }
            else awakeMs += t-lastWake;
        }
        if (m.dtrHigh()) {
            assert(phone::modemMaySleep() && Serial1.rx.empty());
            if (t-injected >= 2*timedWatchdog+2000 && delayMs>400) {
                std::printf("Full LTE %u ms, %u wakes, %u CLCC, %u CMGL, %u reg, DTR low %u ms, waits %u\n",
                    timedWatchdog,wakes,checks,sweeps,registrations,awakeMs,sleepWaits);
                assert(wakes==2 && checks==2 && sweeps==2 && awakeMs>0);
                const auto dtr=phone::dtrTimes();
                assert(dtr.high <= t && dtr.high >= t-injected-awakeMs);
                assert(dtr.after20 >= 2*(timedWatchdog-21000));
                assert(dtr.after20 <= dtr.high-40000);
                std::printf("DTR guarded %u ms, beyond 20s %u ms\n",dtr.high,dtr.after20);
                if (timedWatchdog==300000) assert(registrations==4);
                t+=137;
                const auto prior=riNotifications;
                phone::onRi();
                assert(riNotifications==prior+1);
                injected=t;
                ++phase;
                return;
            }
            ++sleepWaits;
            if ((t+delayMs)%1000==0) ++sharedWaits;
        }
        t+=Serial1.rx.empty()?delayMs:1;
    } else if (timedSleep && phase == 2 && Serial1.rx.empty()) {
        // Do not turn a 1 s wait into twenty artificial polls. Inject the
        // physical RI event partway through a real requested idle wait.
        if (railFault && !sleepWaits) Wire.failNextConfig = true;
        if (Wire.failedConfigAt && !Wire.recoveredConfigAt) assert(delayMs <= 250);
        assert(delayMs > 0 && delayMs <= 1000 && phone::modemMaySleep() && m.dtrHigh());
        if (t - injected >= 8500 && delayMs > 400) {
            if (!railFault && !pm::riFailure) {
                assert(phone::directUiIdle());
                simulatedLowPin=MODEM_RI;
                assert(!phone::directUiIdle());
                simulatedLowPin=-1;
                phone::wakeUi=nullptr;
                assert(!phone::directUiIdle());
                phone::wakeUi=onUiWake;
                assert(phone::directUiIdle());
            }
            t += 137;
            const auto prior = riNotifications;
            phone::onRi();
            assert(riNotifications == prior+1);
            assert(!phone::directUiIdle());
            injected = t;
            ++phase;
            return;
        }
        t += delayMs;
        ++sleepWaits;
        if (t % 1000 == 0) ++sharedWaits;
    } else {
        t += Serial1.rx.empty() ? std::max(1u, std::min(delayMs, 50u)) : 1;
    }
    const auto st = m.state();
    const bool awake = st == ModemState::Idle && !m.muxPending();
    if (gsmLoss.enabled) return gsmLoss.tick(m);
    if (recoveryTest) {
        using A=modem::SimAction;
        assert(!Wire.railOffs && !Wire.powerPulses && (Wire.bits&1u));
        if (!phase && (mode=="recover-boot" ? st==ModemState::Booting :
            st==ModemState::Registering && t>6500 && !phone::configuring())) {
            if (mode=="recover-lost") {
                phase=1;
                return;
            }
            if (mode=="recover-warning") peer.send(L("OVER-VOLTAGE WARNING"));
            assert(phone::simService(A::RecoverNetwork,mode=="recover-register" ? "2" : "38"));
            phase=2;
        } else if (phase==1 && st==ModemState::Error) {
            assert(!modeChanges);
            assert(phone::simService(A::RecoverNetwork,"38"));
            phase=2;
        } else if (phase==2 && hasEvent(EventType::SimService,11,"")) {
            const auto& choices=profiles::choices;
            if (mode=="recover-warning") {
                assert(m.supplyAlarm() && hasEvent(EventType::SimService,11,"Voltage alarm"));
                assert(!modeChanges && choices.empty());
                throw Done{};
            }
            const int target=mode=="recover-register" ? 2 : 38;
            assert(modeChanges==1 && recoveryReadback && !pdpWrites);
            assert(choices.size()==1 && choices[0].mode==target);
            assert(std::count_if(phone::events.begin(),phone::events.end(),[&](const auto& e) {
                return e.type==EventType::SimService && e.id==11 && e.flag && e.value==target;
            })==1);
            if (awake && m.registered() && !phone::configuring()) throw Done{};
        }
        return;
    }
    if (!emergencyFixtureNumber.empty()) {
        const bool noSim=mode=="sos-no-sim";
        const bool ordinary=mode=="sos-long-number";
        const bool refused=mode=="sos-lost-network" || mode=="sos-wrong-network" || mode=="sos-cancelled";
        if (!phase && t>6500 && (noSim ? st==ModemState::NoSim : awake) &&
            !phone::configuring() && Serial1.rx.empty()) {
            if (mode=="sos-local" || mode=="sos-lost-network")
                assert(hasEvent(EventType::Diagnostics,7,"22201"));
            if (mode=="sos-global") queueTools();
            if (ordinary) assert(phone::dial(emergencyFixtureNumber));
            else {
                assert(!phone::dial(emergencyFixtureNumber));
                assert(phone::dialEmergency(emergencyFixtureNumber));
            }
            // A detach that arrives between UI confirmation and task dispatch
            // must invalidate a local code, with no ordinary dial fallback.
            if (mode=="sos-lost-network") {
                assert(phone::dataDown());
                peer.send(L("+CREG: 0")+L("+CEREG: 0"));
            }
            if (mode=="sos-cancelled") assert(phone::hangUp());
            injected=t;
            ++phase;
        } else if (phase && t-injected>6000) {
            const auto failures=std::count_if(phone::events.begin(),phone::events.end(),[](const auto& e) {
                return e.type==EventType::Warning && e.warning==modem::Warning::DialRefused && e.value==1;
            });
            assert(failures==int(refused) && callAttempts==int(!refused));
            if (!refused) {
                assert(std::count_if(phone::events.begin(),phone::events.end(),[](const auto& e) {
                    return e.type==EventType::Call && e.call_phase==modem::CallPhase::Dialing &&
                           e.number==emergencyFixtureNumber;
                })==1);
                assert(st==(noSim ? ModemState::NoSim : ModemState::Idle));
            }
            if (mode=="sos-global") checkToolsBusy();
            assert(!Wire.railOffs && !Wire.powerPulses && phone::requests.empty());
            throw Done{};
        }
        return;
    }
    if (!scanFixture.held.empty()) {
        assert(!m.dtrHigh() && pm::modemHeld && !Wire.railOffs && !Wire.powerPulses);
        assert(phone::configuring() && !phone::modemMaySleep() && !phone::parkedUiIdle());
        assert(phone::networkCommandPending());
        assert(!phone::retryPower() && !discCount);
        const auto elapsed=t-scanFixture.heldAt;
        if (elapsed>1000) Wire.mv=3750;
        if (mode=="scan-pins" && elapsed>=3000) Wire.forcedHigh=1u<<XL9555_MODEM_PWRKEY;
        if (mode=="scan-shutdown" && phase==1 && elapsed>=2000) {
            assert(phone::setPower(false));
            ++phase;
        } else if (mode=="scan-warning" && elapsed>=10000) {
            peer.send(L("OVER-VOLTAGE WARNING")+scanFixture.held);
            scanFixture.held.clear();
        } else if (mode=="scan-supply" && elapsed>=10000) {
            peer.send(L("UNDER-VOLTAGE WARNNING / POWER DOWN"));
            scanFixture.held.clear();
        } else if (mode=="scan-reboot" && elapsed>=23000) {
            peer.send(L("RDY"));
            scanFixture.held.clear();
            scanFixture.detached=false;
        } else if ((mode=="park-loss" || mode=="scan-loss") && elapsed>=23000) {
            // Simulate an extinguished module with EN still asserted.
            pads.driven=0;
            Serial1.rx.push_back(0);
            ++phone::rxLineErrors;
            scanFixture.held.clear();
            scanFixture.lost=true;
            injected=t;
        } else if ((mode=="scan-rejoin" || mode=="scan-pins") && elapsed>=34000) {
            if (mode=="scan-pins") {
                assert(hasEvent(EventType::Diagnostics,9,"IO? / IO fault"));
                Wire.forcedHigh=0;
            }
            peer.send(scanFixture.held);
            scanFixture.held.clear();
        } else if ((mode=="park-scan" || mode=="scan-shutdown") && elapsed>=61000) {
            peer.send(scanFixture.held);
            scanFixture.held.clear();
        }
    }
    if ((mode=="scan-loss" || mode=="park-loss") && scanFixture.searches) {
        assert(!Wire.railOffs && !discCount && (Wire.bits&1u));
        if (!scanFixture.lost && awake && !phone::configuring()) {
            assert(m.registered() && !framed && scanFixture.markers==2 && !scanFixture.restores);
            assert(scanFixture.searches==1 && t-injected<26000 && Wire.powerPulses==1);
            assert(pads.windows>=6 && Wire.pressAt-injected>=10000);
            assert(std::count_if(phone::events.begin(),phone::events.end(),[](const auto& e) {
                return e.type==EventType::SimService && e.id==12 && !e.flag;
            })==1);
            throw Done{};
        }
        return;
    }
    if (mode.rfind("scan-",0)==0) {
        if (!phase && awake && t>6000 && phone::toolLinkIdle() && !phone::configuring()) {
            if (mode=="scan-pins") Wire.forcedLow=1u<<XL9555_MODEM_EN;
            scanFixture.start();
            ++phase;
        } else if (mode=="scan-pins" && phase==1) {
            if (hasEvent(EventType::SimService,12,"XL9555 EN/KEY unconfirmed")) {
                assert(!scanFixture.clockStops && !scanFixture.searches && !Wire.railOffs && !Wire.powerPulses);
                Wire.forcedLow=0;
                Wire.failNextConfig=true; // One transient I2C error must recover.
                scanFixture.start();
                ++phase;
            }
        } else if (mode=="scan-rejoin" || mode=="scan-pins") {
            if (hasEvent(EventType::SimService,12,"+COPS:")) {
                assert(scanFixture.clockStops==1 && scanFixture.clockStarts==1);
                assert(scanFixture.searches==1 && scanFixture.restores==1);
                assert(bool(mode=="scan-rejoin")==scanFixture.detached);
                assert(!Wire.railOffs && !Wire.powerPulses && (Wire.bits&1u));
                assert(std::count_if(phone::events.begin(),phone::events.end(),[](const auto& e) {
                    return e.type==EventType::SimService && e.id==12 && e.flag &&
                           e.value==int(mode=="scan-rejoin") && e.text.find("001001")!=std::string::npos;
                })==1);
                throw Done{};
            }
        } else if (mode=="scan-reboot") {
            assert(!Wire.railOffs && !Wire.powerPulses);
            if (awake && !phone::configuring() && hasEvent(EventType::SimService,12,"Modem restarted")) {
                assert(m.registered() && scanFixture.searches==1 && !scanFixture.restores);
                throw Done{};
            }
        } else if (mode=="scan-shutdown") {
            if (phase==2 && phone::off()) {
                assert(hasEvent(EventType::SimService,12,"Power off requested"));
                assert(t-scanFixture.heldAt>=61000+2300 && !phone::networkCommandPending());
                assert(Wire.railOffs==1 && scanFixture.searches==1 && !scanFixture.restores);
                throw Done{};
            }
        } else if (mode=="scan-warning") {
            if (phase==1 && hasEvent(EventType::SimService,12,"Voltage alarm")) {
                assert(m.supplyAlarm() && hasEvent(EventType::Diagnostics,0,"VBAT HIGH"));
                assert(!phone::off() && !phone::retryPower() && !Wire.railOffs);
                assert(phone::simService(modem::SimAction::ScanOperators));
                ++phase;
            } else if (phase==2 && !phone::configuring()) {
                assert(std::count_if(phone::events.begin(),phone::events.end(),[](const auto& e) {
                    return e.type==EventType::SimService && e.id==12 && !e.flag && e.text=="Voltage alarm";
                })==2);
                assert(scanFixture.searches==1 && !scanFixture.restores && !Wire.railOffs);
                throw Done{};
            }
        } else if (phase==1 && phone::off()) {
            assert(st==ModemState::Off && m.supplyAlarm() && Wire.railOffs==1);
            assert(hasEvent(EventType::SimService,12,"Voltage alarm"));
            assert(hasEvent(EventType::Diagnostics,0,"VBAT LOW / POWER DOWN"));
            assert(hasEvent(EventType::Diagnostics,9,"COPS 4031/min 3750 mV / EN1 KEY0"));
            assert(scanFixture.searches==1 && !scanFixture.restores);
            injected=t;
            ++phase;
        } else if (phase==2 && t-injected>3000) {
            assert(phone::off() && !Wire.powerPulses && !(Wire.bits&1u));
            Wire.gauge=false;
            assert(!phone::retryPower());
            Wire.gauge=true;
            Wire.mv=3499;
            assert(!phone::retryPower());
            Wire.mv=4401;
            assert(!phone::retryPower());
            Wire.mv=4020;
            Wire.flags=0;
            assert(!phone::retryPower());
            Wire.flags=8;
            assert(phone::retryPower() && !phone::retryPower());
            Wire.forcedHigh=1u<<XL9555_MODEM_PWRKEY;
            ++phase;
        } else if (phase==3 && hasEvent(EventType::Diagnostics,3,"Power retry refused")) {
            assert(phone::off() && !Wire.powerPulses && !(Wire.bits&1u));
            Wire.forcedHigh=0;
            // COPS=2 is volatile. A cold modem starts without the detached state.
            scanFixture.detached=false;
            assert(phone::retryPower());
            ++phase;
        } else if (phase==4 && awake && !phone::configuring()) {
            assert(!m.supplyAlarm() && Wire.railOffs==1 && (Wire.bits&1u));
            assert(scanFixture.searches==1 && !phone::retryPower());
            throw Done{};
        }
        return;
    }
    if (st == ModemState::Booting) assert(m.autoNetworkPending());
    if (mode.rfind("cut-",0)==0) {
        if (!phase && awake && t>6000) {
            if (mode=="cut-direction") Wire.config |= 1u;
            else if (mode=="cut-stuck") Wire.forcedHigh=1;
            else Wire.failCuts=mode=="cut-repeat"?5:3;
            assert(phone::setPower(false));
            ++phase;
        } else if (phase==4 && st!=ModemState::Off) {
            assert(!Wire.railOffs && !Wire.powerPulses && (Wire.bits&1u));
            throw Done{};
        } else if (phase==3 && st!=ModemState::Off) {
            assert(t-injected>=2300 && (Wire.bits&1u) && !Wire.powerPulses);
            throw Done{};
        }
        return;
    }
    if (parkedTest) {
        if (phase < 2) assert(!phone::parkedUiIdle());
        if (!phase && awake && t>6000) {
            dataRequest=t;
            assert(phone::dataUp());
            ++phase;
        } else if (phase==1 && datalink::state()==datalink::State::Up) {
            assert(framed && m.muxReady());
            if (!pppStandby) assert(phone::dataDown());
            if (mode!="park-tools" && mode!="park-loss") phone::setStandby(true,90000);
            injected=t;
            ++phase;
        } else if ((mode=="park-scan" || mode=="park-late" || mode=="park-loss") && phase>=2) {
            assert(framed && m.muxReady() && !Wire.railOffs && !Wire.powerPulses);
            if (phase==2 && datalink::state()==datalink::State::Down && phone::toolLinkIdle() &&
                !phone::configuring() && !phone::dataStarting()) {
                scanFixture.start();
                ++phase;
            } else if (phase==3 && hasEvent(EventType::SimService,12,mode=="park-scan" ? "+COPS:" : "Timeout")) {
                assert(datalink::state()==datalink::State::Down && t-injected>=(mode=="park-scan" ? 183000u : 74000u));
                assert(scanFixture.clockStops==1 && scanFixture.clockStarts==1);
                assert(scanFixture.searches==1 && scanFixture.restores==1 && !scanFixture.detached);
                assert(hasEvent(EventType::Diagnostics,9,"COPS 4031/min 3750 mV / EN1 KEY0"));
                phone::setStandby(false,90000);
                assert(phone::dataUp());
                ++phase;
            } else if (phase==4 && datalink::state()==datalink::State::Up) throw Done{};
        } else if (mode=="park-tools" && phase>=2) {
            assert(framed && m.muxReady() && !Wire.railOffs && t-injected<15000);
            if (phase==2 && datalink::state()==datalink::State::Down && phone::toolLinkIdle() &&
                !phone::configuring() && !phone::dataStarting()) {
                rig.resp["AT+CLAC"]=L("+CSQ")+L("OK");
                assert(phone::simService(modem::SimAction::AtCommand,"AT+CLAC"));
                ++phase;
            } else if (phase==3 && hasEvent(EventType::SimService,14,"+CSQ\nOK")) {
                assert(datalink::state()==datalink::State::Down);
                assert(phone::dataUp());
                ++phase;
            } else if (phase==4 && datalink::state()==datalink::State::Up) throw Done{};
        } else if (phase==2) {
            assert(m.muxReady() && pm::modemHeld && !m.dtrHigh());
            assert(phone::standbyPath()==power::ModemPath::Mux);
            if (!discCount || mode=="park-timeout") {
                assert(!phone::parkedUiIdle());
                if (mode=="park-timeout" && t-injected>14500) {
                    assert(discCount==1);
                    throw Done{};
                }
            } else if (phone::parkedUiIdle()) {
                assert(t-injected>=10000 && !phone::theUart->dataOpen());
                phone::onRi();
                assert(!phone::parkedUiIdle());
                injected=t;
                ++phase;
            }
        } else if (phase==3 && mode=="park-ri") {
            assert(pm::modemHeld && !m.dtrHigh() && !Wire.railOffs);
            if (t-injected<3000) assert(!phone::parkedUiIdle());
            else if (phone::parkedUiIdle()) {
                assert(t-injected<5000);
                std::printf("CMUX idle UI after RI %u ms\n", t-injected);
                throw Done{};
            }
        } else if (phase==3 && t-injected>=150) {
            assert(!phone::parkedUiIdle());
            if (mode=="park-call") peer.send(L("RING")+L("+CLIP: \"" + number + "\",145"));
            else peer.send(L("+CMTI: \"SM\",3"));
            ++phase;
        } else if (phase==4 && delivered) {
            assert(m.muxReady() && pm::modemHeld && !m.dtrHigh() && t-injected<3000 && !Wire.railOffs);
            std::printf("CMUX parked delivery %u ms, UART held\n",t-injected);
            throw Done{};
        }
        return;
    }
    if (sleepScenario) {
        if (retryClock && phase==1 && managedSleep==1)
            assert(!m.dtrHigh() && phone::standbyPath()==power::ModemPath::Unconfirmed);
        if (!phase && awake && t > 6000) {
            phone::setStandby(true, timedSleep ? timedWatchdog : mode == "sleep-sms" ? 300000 : 90000);
            ++phase;
        } else if (phase == 1 && phone::modemMaySleep() && (!timedSleep || t>=10237)) {
            // The first mandatory CLCC at 9 s precedes the long watchdog.
            // Start the full-length waits after that reconciliation.
            assert(m.dtrHigh());
            injected = t;
            ++phase;
            if (pm::drift) {
                pm::lostWake=true;
                pm::lostAt=t;
                assert(!phone::modemMaySleep() && m.dtrHigh());
                phase=13;
                return;
            }
            if(padFault) {
                pads.clamp=true;
                assert(!phone::modemMaySleep() && (outputLatch&256u));
                phase=10;
                return;
            }
            if (plainRead) assert(phone::pdp(""));
            if (cancelWake) assert(phone::dataUp());
        } else if (mode=="sleep-tools" && phase>=2) {
            assert(!Wire.railOffs && !Wire.powerPulses && t-injected<5000);
            if (phase==2 && phone::toolLinkIdle() && !phone::configuring()) {
                assert(m.dtrHigh());
                rig.resp["AT+CLAC"]=L("+CNMP")+L("OK");
                assert(phone::simService(modem::SimAction::AtCommand,"AT+CLAC"));
                ++phase;
            } else if (phase==3 && hasEvent(EventType::SimService,14,"+CNMP\nOK")) throw Done{};
        } else if (phase==13) {
            assert(!Wire.railOffs && t-injected<10000);
            if (pm::lostWake) {
                assert(pm::modemHeld && !m.dtrHigh() && !phone::modemMaySleep());
                assert(phone::standbyPath()==power::ModemPath::NoRi);
                if (pm::during && t-injected>=500) {
                    if (mode=="sleep-call") peer.send(L("RING")+L("+CLIP: \"" + number + "\",145"));
                    else peer.send(L("+CMTI: \"SM\",3"));
                    phase=14;
                    injected=t;
                }
            } else if (phone::modemMaySleep()) {
                assert(pm::lostAttempts==3 && t-injected>=3000);
                assert(phone::standbyPath()==power::ModemPath::Direct);
                std::printf("RI wake restored after %u ms, %u attempts\n",t-injected,pm::lostAttempts);
                injected=t;
                phase=2;
            }
        } else if (phase==14) {
            assert(!Wire.railOffs && !phone::ringEdges() && t-injected<2500);
            assert(pm::lostWake && pm::modemHeld && !m.dtrHigh() && !phone::modemMaySleep());
            if (delivered) {
                std::printf("UART delivery without RI in %u ms\n", t-injected);
                throw Done{};
            }
        } else if (phase==10 && !m.dtrHigh()) {
            assert(!phone::modemMaySleep() && pm::modemHeld);
            assert(phone::standbyPath()==power::ModemPath::DtrFault);
            pads.clamp=clamped;
            blockedHigh=phone::dtrTimes().high;
            injected=t;
            phase=clamped?12:11;
        } else if(phase==12) {
            assert(!phone::modemMaySleep() && pm::modemHeld);
            assert(phone::standbyPath()==power::ModemPath::DtrFault);
            assert(blockedHigh==phone::dtrTimes().high);
            if(m.dtrHigh())++rejectedHigh;
            if(t-injected>=10500) {
                assert(rejectedHigh==3 && !m.dtrHigh());
                std::printf("DTR clamped for %u ms, %u retries, injecting RI\n",t-injected,rejectedHigh);
                phone::onRi();
                injected=t;
                phase=3;
            }
        } else if(phase==11 && m.dtrHigh()) {
            assert(t-injected>=900 && t-injected<5000 && phone::modemMaySleep());
            assert(phone::standbyPath()==power::ModemPath::Direct);
            std::printf("DTR pad recovered after %u ms\n",t-injected);
            injected=t;
            phase=2;
        } else if (phase == 2 && cancelWake && !cancelledWake && m.muxPending()) {
            assert(!framed && !m.dtrHigh());
            assert(phone::dataDown());
            cancelledWake = true;
        } else if (phase == 2 && !timedSleep && t - injected > 5000) {
            assert(phone::modemMaySleep() && m.dtrHigh());
            assert(phone::standbyPath()==power::ModemPath::Direct);
            if (retryClock) {
                assert(managedSleep==2 && !Wire.railOffs);
                std::printf("CSCLK retry before RI %u ms since rejection\n", t-rejectedAt);
            }
            if (cancelWake || plainRead) {
                assert(!framed && !m.muxPending() && !m.muxReady() && !Wire.railOffs);
                assert(!pdpWrites && datalink::state()==datalink::State::Down);
                assert(consoleReads == int(plainRead) && cancelledWake == cancelWake);
                std::printf("plain UART restored before RI, query %d cancellation %d\n",consoleReads,int(cancelledWake));
            }
            phone::onRi();
            injected = t;
            ++phase;
        } else if (phase == 3 && t - injected >= 150) {
            assert(!m.dtrHigh() && !phone::modemMaySleep());
            if (mode == "sleep-call") peer.send(L("RING") + L("+CLIP: \"" + number + "\",145"));
            else peer.send(L("+CMTI: \"SM\",3"));
            ++phase;
        } else if (phase == 4 && delivered) {
            if (pm::rearmFault) {
                assert(pm::failedRearm);
                if (!pm::restored) {assert(pm::modemHeld && t-injected<2500);return;}
            }
            assert(phone::ringEdges() == 1 && t - injected < 3000);
            if (timedSleep) {
                std::printf("LTE idle %u waits, %u on grid, delivery %u ms\n", sleepWaits, sharedWaits, t-injected);
                assert(sleepWaits >= 8 && (fullCycles || sleepWaits <= 14));
                assert(sharedWaits >= 5);
                if (pm::riFailure) assert(pm::attempts==3);
                if (railFault) {
                    assert(Wire.failedConfigAt && Wire.recoveredConfigAt > Wire.failedConfigAt);
                    assert(Wire.recoveredConfigAt - Wire.failedConfigAt <= 250);
                    assert(!Wire.railOffs && !Wire.powerPulses);
                    std::printf("XL9555 retry %u ms\n", Wire.recoveredConfigAt - Wire.failedConfigAt);
                }
            }
            throw Done{};
        }
        return;
    }
    if (mode=="tools-call" || mode=="tools-power" || mode=="tools-sms") {
        if (!phase && awake && t>6000 && phone::toolLinkIdle() && !phone::configuring()) {
            queueTools();
            if (mode=="tools-call") assert(phone::dial(number));
            else if (mode=="tools-sms") assert(phone::sendSms(number,std::string(135,'x'),21));
            else assert(phone::setPower(false));
            ++phase;
        } else if (phase && ((mode=="tools-call" && st==ModemState::Active) ||
                              (mode=="tools-sms" && sends) ||
                              (mode=="tools-power" && st==ModemState::Off))) {
            checkToolsBusy();
            assert(profiles::choices.empty());
            throw Done{};
        }
        return;
    }
    if (mode=="cellular-tools") {
        if (!awake || t<6000 || !Serial1.rx.empty() || !phone::toolLinkIdle() || phone::configuring()) return;
        using A=modem::SimAction;
        static const std::string listing=[] {
            std::string s="+COPS: ";
            for (int i=0;i<60;++i)
                s+="(1,\"Carrier "+std::to_string(i)+"\",\"Op\",\""+std::to_string(310000+i)+"\",7),";
            return s+"(2,\"Carrier\",\"Op\",\"001001\",7),,(0-4),(0-2)";
        }();
        if (!phase) {
            scanFixture.start();
            rig.resp["AT+COPS=?"]=L(listing)+L("OK");
            ++phase;
        } else {
            std::vector<modem::ModemEvent> events;
            phone::drain(events);
            for (const auto& e:events) if (e.type==EventType::SimService && e.id>=11) {
                if (!e.flag) std::cerr << "tool error " << e.id << " " << e.text << '\n';
                assert(e.flag);
                switch (phase) {
                    case 1:
                        assert(e.id==12 && e.text==listing && listing.size()>1500);
                        rig.resp["AT+CLAC"]=L("+CSQ")+L("+COPS")+L("+CNMP")+L("OK");
                        assert(phone::simService(A::AtCommand,"AT+CLAC"));
                        break;
                    case 2:
                        assert(e.id==14 && e.text=="+CSQ\n+COPS\n+CNMP\nOK");
                        rig.resp["AT+CNMP=38"]=L("OK");
                        rig.resp["AT+CNMP?"]=L("+CNMP: 38")+L("OK");
                        assert(phone::simService(A::RadioMode,"38"));
                        break;
                    case 3:
                        assert(e.id==11 && e.value==38 && profiles::choices.back().mode==38);
                        rig.resp["AT+COPS=1,2,\"001001\",7"]=L("OK");
                        rig.resp["AT+COPS?"]=L("+COPS: 1,2,\"001001\",7")+L("OK");
                        assert(phone::simService(A::SelectOperator,"001001","7"));
                        break;
                    case 4:
                        assert(e.id==13 && e.value==1 && e.value2==7 && e.text=="001001");
                        assert(profiles::choices.back().operator_set && profiles::choices.back().operator_plmn=="001001");
                        rig.resp["AT+COPS=0"]=L("OK");
                        rig.resp["AT+COPS?"]=L("+COPS: 0,2,\"001001\",7")+L("OK");
                        assert(phone::simService(A::SelectOperator));
                        break;
                    case 5:
                        assert(e.id==13 && e.value==0 && e.text.empty());
                        assert(profiles::choices.back().operator_set && profiles::choices.back().operator_plmn.empty());
                        assert(!Wire.railOffs && !Wire.powerPulses && !pdpWrites);
                        throw Done{};
                    default: assert(false);
                }
                ++phase;
            }
        }
        return;
    }
    if (mode == "apn-recheck" || mode == "apn-manual") {
        if (!phase && awake && t > 5500 && Serial1.rx.empty()) {
            assert(hasEvent(EventType::Diagnostics, 12, "IPV4V6 / SAVED"));
            if (mode == "apn-manual") assert(phone::simService(modem::SimAction::SetApn, "data.example"));
            else assert(phone::simService(modem::SimAction::AutoApn));
            ++phase;
        } else if (phase && cfunVerified && awake && !m.autoNetworkPending()) {
            assert(!Wire.railOffs && !Wire.powerPulses && pdpWrites == int(mode == "apn-manual"));
            assert(std::count_if(phone::events.begin(), phone::events.end(), [](const auto &e) {
                return e.type == EventType::SimService && e.id == 10 && e.value == 1;
            }) == 1);
            throw Done{};
        }
        return;
    }
    if (mode == "sms-only") {
        if (!phase && awake && t > 5500) {
            assert(m.smsOnlyRegistration() && m.registered());
            assert(phone::dial(number));
            ++phase;
        } else if (phase && awake && t > 6000) {
            assert(!callAttempts && !Wire.railOffs);
            assert(hasEvent(EventType::Diagnostics, 2, "LOCAL / SMS only"));
            assert(!hasEvent(EventType::Diagnostics, 2, "AT queue full"));
            assert(std::count_if(phone::events.begin(), phone::events.end(), [](const auto& e) {
                return e.type == EventType::Warning && e.warning == modem::Warning::DialRefused &&
                       e.text == "LOCAL / SMS only";
            }) == 1);
            throw Done{};
        }
        return;
    }
    if (mode == "ims-no-call" || mode == "ims-csfb" || mode == "tx-reset-guard") {
        if (!phase && awake && t > 5500) {
            assert(phone::dial(number));
            ++phase;
        } else if (mode == "ims-no-call" && phase && awake && t > 7500) {
            assert(!callAttempts && !Wire.railOffs && !Wire.powerPulses);
            assert(hasEvent(EventType::Diagnostics, 2, "IMS not ready"));
            throw Done{};
        } else if (mode == "ims-csfb" && phase && st == ModemState::Active) {
            assert(callAttempts == 1 && !Wire.railOffs && !Wire.powerPulses);
            throw Done{};
        } else if (mode == "tx-reset-guard") {
            if (phase == 1 && awake && t > 15500) {
                assert(callAttempts == 1 && hasEvent(EventType::Diagnostics, 0, "RDY / modem reboot"));
                assert(phone::dial(number));
                ++phase;
            } else if (phase == 2 && awake && t > 17500) {
                assert(callAttempts == 1 && !Wire.railOffs && !Wire.powerPulses);
                assert(hasEvent(EventType::Diagnostics, 2, "IMS not ready"));
                rig.resp["AT+CIREG?"] = L("+CIREG: 2,1") + L("OK");
                assert(phone::dial(number));
                ++phase;
            } else if (phase == 3 && st == ModemState::Active) {
                assert(callAttempts == 2 && !Wire.railOffs && !Wire.powerPulses);
                throw Done{};
            }
        }
        return;
    }
    if (mode == "apn-ppp-retry") {
        if (!phase && awake && t > 5500) {
            assert(phone::dataUp());
            dataRequest = t;
            ++phase;
        } else if (phase == 1 && datalink::state() == datalink::State::Starting) {
            assert(datalink::resolver[0] == 0x281e140a && datalink::resolver[1] == 0x291e140a);
            injected = t;
            ++phase;
        } else if (phase == 2 && datalink::state() == datalink::State::Down) {
            assert(t - injected >= 44950 && m.muxReady() && awake);
            assert(phone::dataUp());
            ++phase;
        } else if (phase == 3 && datalink::state() == datalink::State::Up) {
            assert(!datalink::resolver[0] && !datalink::resolver[1] && !Wire.railOffs);
            throw Done{};
        }
        return;
    }
    if (mode == "apn-cancel") {
        using Data=phone::Uart::Data;
        const auto step=phone::theUart->data();
        if(!phase && awake && t>5500) {
            dataRequest=t;
            assert(phone::dataUp());++phase;
        } else if(phase==2 && t-injected>100) {
            assert(step==Data::Dns && !datalink::starts);
            peer.send(L("OK"),2);
            assert(phone::dataUp());
            ++phase;
        } else if(phase==4 && t-injected>100) {
            assert(step==Data::Dialing && !datalink::starts);
            peer.send(L("CONNECT"),2);
            ++phase;
        } else if(phase==5 && step==Data::Idle) {
            assert(datalink::state()==datalink::State::Down && datalink::starts==1 && datalink::stops==1);
            assert(phone::dataUp());++phase;
        } else if(phase==6 && datalink::state()==datalink::State::Up) {
            assert(datalink::starts==2 && datalink::stops==1 && !Wire.railOffs);
            throw Done{};
        }
        return;
    }
    if (mode == "apn-dns-ring") {
        if (!phase && awake && t > 5500) {
            assert(phone::dataUp());
            dataRequest = t;
            ++phase;
        } else if (phase == 2 && st == ModemState::Incoming && Serial1.rx.empty()) {
            assert(!phone::dataStarting() && datalink::state() == datalink::State::Down);
            assert(phone::theUart->data() == phone::Uart::Data::Idle);
            throw Done{};
        }
        return;
    }
    if (mode == "apn-read") {
        if (!phase && awake && t > 5500) {
            // An existing mux must continue to use its data channel.
            assert(m.requestMux());
            assert(phone::pdp(""));
            dataRequest = t;
            ++phase;
        } else if (phase && consoleReads == 1 && Serial1.rx.empty() &&
                   phone::theUart->data() == phone::Uart::Data::Idle) {
            assert(framed && datalink::state() == datalink::State::Down);
            throw Done{};
        }
        return;
    }
    if (mode == "apn-auto-boot") {
        if (phase == 1) {
            assert(!framed && m.autoNetworkPending());
            if (t - dataRequest > 200) {
                assert(phone::dataStarting() && datalink::state() == datalink::State::Down);
                peer.send(rig.answerFor("AT+CGDCONT?"));
                ++phase;
            }
        } else if (phase == 2 && datalink::state() == datalink::State::Up) {
            assert(!m.autoNetworkPending() && framed && !Wire.railOffs);
            throw Done{};
        }
        return;
    }
    if (phase == 1 && mode == "tx-cms332") {
        if (t - injected < 8000) return;
        assert(sends == 1 && !Wire.railOffs && !Wire.powerPulses && awake);
        assert(hasEvent(EventType::SmsSendFailed, 37, "332"));
        assert(hasEvent(EventType::Diagnostics, 9, "SMS 4031/min 3759 mV / EN1 KEY0"));
        throw Done{};
    }
    if (phase == 1 && mode == "tx-reset") {
        if (t - injected < 10000) return;
        assert(callAttempts == 1 && !Wire.railOffs && !Wire.powerPulses && awake);
        assert(hasEvent(EventType::Diagnostics, 0, "RDY / modem reboot"));
        assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 3661 mV / EN1 KEY0"));
        assert(!(Wire.bits & (1u << XL9555_AMP_EN)));
        throw Done{};
    }
    if (phase == 1 && (mode == "tx-config" || mode == "tx-en" || mode == "tx-no-bat" ||
                       mode == "tx-gauge-fail" || mode == "tx-no-i2c")) {
        if (st != ModemState::Active) return;
        assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 4031 mV / EN1 KEY0"));
        if (mode == "tx-config") Wire.config = Wire.bits = 0xffff;
        if (mode == "tx-en") Wire.bits &= ~1u;
        if (mode == "tx-no-bat") Wire.flags = 0;
        if (mode == "tx-gauge-fail") Wire.gauge = false;
        if (mode == "tx-no-i2c") Wire.ack = false;
        if (mode != "tx-no-bat") Wire.mv = 3864;
        injected = t;
        phase = 17;
        return;
    }
    if (phase == 17) {
        if (t - injected < 1300) return;
        assert(st == ModemState::Active && callAttempts == 1 && !Wire.railOffs && !Wire.powerPulses);
        assert((Wire.bits & 0x541) == 0x441 && Wire.config == 0xf800);
        if (mode == "tx-config") {
            assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 3864 mV / EN1 KEY0 / IO restored"));
            assert(!((Wire.bits ^ io.outputs()) & 0x7ff));
        }
        if (mode == "tx-en")
            assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 3864 mV / EN1 KEY0 / EN restored"));
        if (mode == "tx-no-bat") assert(hasEvent(EventType::Diagnostics, 9, "ATD BAT_DET=0 / EN1 KEY0"));
        if (mode == "tx-gauge-fail")
            assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 4031 mV / EN1 KEY0 / BQ?"));
        if (mode == "tx-no-i2c") assert(hasEvent(EventType::Diagnostics, 9, "IO?"));
        Wire.gauge = Wire.ack = true;
        assert(phone::hangUp());
        phase = 16;
        return;
    }
    if (phase == 1 && mode == "power-health") {
        assert(!(Wire.bits & (1 << XL9555_MODEM_PWRKEY)));
        assert(hasEvent(EventType::Diagnostics, 0, "held PWRKEY released"));
        assert(hasEvent(EventType::Diagnostics, 3, "UART RX ovf 2 line 1 TX short 0"));
        if (hasEvent(EventType::SmsSent, 15, "")) {
            assert(sends == 1 && !Wire.railOffs);
            throw Done{};
        }
        return;
    }
    if (phase == 1 && mode == "registration-race") {
        assert(!sends && !Wire.railOffs);
        assert(hasEvent(EventType::Diagnostics, 1, "LOCAL / not registered"));
        assert(hasEvent(EventType::SmsSendFailed, 72, "LOCAL / not registered"));
        throw Done{};
    }
    if (phase == 1 && mode == "call-race") {
        assert(!callAttempts && !Wire.railOffs && st == ModemState::Incoming);
        assert(hasEvent(EventType::Diagnostics, 2, "LOCAL / call in progress"));
        throw Done{};
    }
    if (phase == 1 && mode == "call-error") {
        if (t > 70000) {
            assert(callAttempts == 1 && !Wire.railOffs && awake);
            throw Done{};
        }
        return;
    }
    if (phase == 1 && (mode == "audio-retry" || mode == "audio-fault")) {
        if (t - injected < 1000) return;
        assert(callAttempts == 1);
        assert(st == ModemState::Active && !Wire.railOffs);
        if (mode == "audio-retry") {
            assert(hasEvent(EventType::Diagnostics, 3, "XL9555 audio recovered"));
            assert(Wire.bits & (1u << XL9555_AUDIO_SEL));
            assert(Wire.bits & (1u << XL9555_AMP_EN));
            // An alert ending must not interrupt the modem.
            phone::speaker(io, false);
            assert(Wire.bits & (1u << XL9555_AUDIO_SEL));
            assert(Wire.bits & (1u << XL9555_AMP_EN));
        } else {
            assert(hasEvent(EventType::Diagnostics, 3, "XL9555 audio failed"));
            assert(Wire.failedAmpWrites == 9);
            assert(!(Wire.bits & (1u << XL9555_AUDIO_SEL)));
            Wire.failAmpMutes = 0;
        }
        assert(phone::hangUp());
        phase = 16;
        return;
    }
    if (phase == 16 && awake) {
        assert(!(Wire.bits & (1u << XL9555_AUDIO_SEL)));
        assert(bool(Wire.bits & (1u << XL9555_AMP_EN)) == (mode == "audio-fault"));
        assert(callAttempts == 1 && !Wire.railOffs);
        throw Done{};
    }
    if (phase == 0 && awake && t > 5500) {
        assert(!framed && managedSleep && !phone::modemMaySleep());
        if (mode == "cold-start" || mode == "release-retry" || mode == "slow-key") {
            assert(Wire.powerPulses == 1 && !Wire.railOffs);
            // The 43 ms I2C delay in slow-key exhausts the modem work slice.
            // Its one-tick pause follows the actual key assertion.
            const uint32_t pulseMs = mode == "slow-key" ? 51u : 50u;
            assert(Wire.pressAt >= 3100 && Wire.releaseAt - Wire.pressAt == pulseMs);
            if (mode == "release-retry") assert(Wire.failedKeyWrites == 3);
            assert(t - Wire.releaseAt >= 8000);
            assert(!(Wire.bits & (1u << XL9555_MODEM_PWRKEY)));
            throw Done{};
        }
        assert(Wire.powerPulses == 0);
        assert(hasEvent(EventType::Diagnostics, 3, "XL9555 OK / ES8311 ACK"));
        assert(Wire.bits & (1 << XL9555_MODEM_EN));
        assert(!(Wire.bits & (1 << XL9555_MODEM_PWRKEY)));
        injected = t;
        if (mode == "tx-cms332") {
            assert(phone::sendSms(number, std::string(135, 'x'), 37));
        } else if (mode.find("tx-") == 0) {
            assert(phone::dial(number));
        } else if (mode == "audio-retry" || mode == "audio-fault") {
            phone::speaker(io, true);
            Wire.failAmpMutes = mode == "audio-retry" ? 3 : 100;
            assert(phone::dial(number));
        } else if (mode == "power-health") {
            Wire.bits |= 1u << XL9555_MODEM_PWRKEY;
            phone::rxOverruns = 2;
            phone::rxLineErrors = 1;
            assert(phone::sendSms(number, std::string(135, 'a'), 15));
        } else if (mode == "registration-race") {
            peer.send(L("+CREG: 0") + L("+CEREG: 0"));
            assert(phone::sendSms(number, "dummy", 72));
        } else if (mode == "call-error") {
            assert(phone::dial(number));
        } else if (mode != "no-ri") {
            if (mode == "call-race") {
                assert(phone::dataDown());
                assert(phone::dial(number));
            } else
                phone::onRi();
            peer.send(L("RING") + L("+CLIP: \"" + number + "\",145"));
        }
        ++phase;
    } else if (phase == 1 && st == ModemState::Incoming) {
        assert(t - injected < 3300);
        queueTools();
        assert(phone::simService(modem::SimAction::AutoNetwork));
        assert(phone::simService(modem::SimAction::EnableIms));
        assert(phone::simService(modem::SimAction::SetApn, "web.example"));
        assert(phone::simService(modem::SimAction::AutoApn));
        assert(phone::answer());
        ++phase;
    } else if (phase == 2 && st == ModemState::Active) {
        checkToolsBusy();
        assert(rejectedRAT());
        assert(rejectedIms());
        assert(rejectedBothApns());
        assert(hasEvent(EventType::Diagnostics, 9, "ATA 4031/min 4031 mV / EN1 KEY0"));
        assert(Wire.bits & (1 << XL9555_AUDIO_SEL));
        assert(Wire.bits & (1 << XL9555_AMP_EN));
        assert(phone::hangUp());
        ++phase;
    } else if (phase == 3 && awake) {
        assert(!(Wire.bits & (1 << XL9555_AMP_EN)));
        assert(phone::sendSms(number, std::string(135, 'x'), 1));
        ++phase;
    } else if (phase == 4 && sends == 1 && awake) {
        dataRequest = t;
        assert(phone::dataUp());
        ++phase;
    } else if (phase == 5 && awake &&
               ((usesData() && datalink::state() == datalink::State::Up) ||
                (mode == "fail-data" && phone::theUart->dataUnavailable()) ||
                ((mode == "fail-at" || mode == "fail-control") && probes >= 2 && !framed) ||
                (refused && !phone::dataStarting()) ||
                (cancelled && m.muxReady() && !phone::dataStarting()))) {
        assert(m.muxReady() == framed);
        if (mode == "rat-data" || mode == "ims-data") {
            assert(cancelled && datalink::state() == datalink::State::Down);
            if (mode == "ims-data") rig.resp["AT+CIREG?"] = L("+CIREG: 2,0") + L("OK");
            assert(phone::simService(modem::SimAction::Info));
            injected = t;
            phase = 12;
            return;
        }
        if (usesData()) {
            phone::events.erase(
                std::remove_if(phone::events.begin(), phone::events.end(),
                               [](const auto &e) { return e.type == EventType::SimService && e.id>=8; }),
                phone::events.end());
            queueTools();
            assert(phone::simService(modem::SimAction::AutoNetwork));
            assert(phone::simService(modem::SimAction::EnableIms));
            assert(phone::simService(modem::SimAction::SetApn, "web.example"));
            assert(phone::simService(modem::SimAction::AutoApn));
        }
        assert(phone::dial(number));
        ++phase;
    } else if (phase == 6 && st == ModemState::Active) {
        assert(Wire.bits & (1 << XL9555_AUDIO_SEL));
        assert(phone::hangUp());
        ++phase;
    } else if (phase == 7 && awake) {
        assert(phone::sendSms(number, std::string(135, 'y'), 2));
        ++phase;
    } else if (phase == 8 && sends == 2 && awake && Serial1.rx.empty()) {
        unsigned successes = 0;
        for (const auto &e : phone::events)
            if (e.type == modem::ModemEvent::Type::SmsSent)
                ++successes;
        assert(successes == 2);
        assert(callAttempts == 2);
        assert(refused ? probes == 0 : probes >= 2);
        if (usesData())
            assert(datalink::state() == datalink::State::Up);
        else
            assert(datalink::state() == datalink::State::Down);
        phone::onRi();
        peer.send(L("RING") + L("+CLIP: \"" + number + "\",145"));
        ++phase;
    } else if (phase == 9 && st == ModemState::Incoming) {
        assert(phone::answer());
        ++phase;
    } else if (phase == 10 && st == ModemState::Active) {
        assert(Wire.bits & (1 << XL9555_AUDIO_SEL));
        assert(Wire.bits & (1 << XL9555_AMP_EN));
        assert(phone::hangUp());
        ++phase;
    } else if (phase == 11 && awake) {
        assert(callAttempts == 3);
        assert(Wire.railOffs == ((mode == "fail-control" || mode == "fail-at") ? 1u : 0u));
        if (usesData()) {
            assert(rejectedRAT() && rejectedIms() && rejectedBothApns());
            checkToolsBusy();
        }
        assert(!(Wire.bits & (1 << XL9555_AMP_EN)));
        if (mode != "mux-powerdown") throw Done{};
        assert(framed);
        // Power cut in the middle of one borrowed CMUX data frame.
        peer.send(L("UNDER-VOLTAGE WARNNING / POWER DOWN") + L("RDY") + L("RING"));
        peer.send(L("RING"));
        phase = 15;
    } else if (phase == 15 && Serial1.rx.empty()) {
        assert(st == ModemState::Off && Wire.railOffs == 1);
        assert(hasEvent(EventType::Diagnostics, 0, "VBAT LOW / POWER DOWN"));
        throw Done{};
    } else if (phase == 12 && t - injected > 500 && Serial1.rx.empty() && awake) {
        assert(phone::simService(mode == "ims-data" ? modem::SimAction::EnableIms : modem::SimAction::AutoNetwork));
        assert(phone::dataUp());
        injected = t;
        ++phase;
    } else if (phase == 13) {
        assert(modeChanges == 1 && m.autoNetworkPending());
        assert(phone::dataStarting() && datalink::state() == datalink::State::Down);
        if (t - injected > 5000) {
            peer.send(L("OK"));
            ++phase;
        }
    } else if (phase == 14 && datalink::state() == datalink::State::Up) {
        assert(modeChanges == 1 && !m.autoNetworkPending() && !Wire.railOffs);
        assert(std::any_of(phone::events.begin(), phone::events.end(), [](const auto &e) {
            return e.type == EventType::SimService && e.id == (mode == "ims-data" ? 9u : 8u) && e.flag;
        }));
        throw Done{};
    }
}
int main(int argc, char **argv) {
    assert(argc == 2);
    mode = argv[1];
    if (mode.rfind("mute-",0)==0) {
        constexpr unsigned amp = 1u << XL9555_AMP_EN, sel = 1u << XL9555_AUDIO_SEL;
        phone::Uart uart;
        phone::Board board(io,uart);
        t = UINT32_MAX-499;
        if (mode=="mute-hangup") {
            board.setCallAudio(true);
            assert((Wire.bits & (amp|sel))==(amp|sel));
            Wire.failAmpMutes = 9;
            board.setCallAudio(false);
            for (int i=0;i<2;++i) {
                t += 100;
                board.retryAudio();
            }
            assert(!board.audioRetryPending() && phone::mutePending);
            assert(Wire.failedAmpWrites==9 && (Wire.bits & (amp|sel))==(amp|sel));
            Wire.forcedHigh = amp;
            t += 799;
            phone::serviceMute(io);
            assert((Wire.bits & (amp|sel))==(amp|sel));
            ++t;
            phone::serviceMute(io);
            assert(phone::mutePending && (Wire.bits & sel) && !(Wire.bits & amp));
            Wire.forcedHigh = 0;
            t += 2000;
            phone::serviceMute(io);
            assert(!phone::mutePending && !(Wire.bits & (amp|sel)) && !Wire.powerPulses);
            std::puts("simulated board PASS mute-hangup");
            return 0;
        }
        phone::speaker(io,true);
        assert((Wire.bits & amp) && !(Wire.bits & sel));
        if (mode=="mute-pin") Wire.forcedHigh = amp;
        else Wire.failAmpMutes = 3;
        phone::speaker(io,false);
        assert(phone::mutePending && !(io.outputs() & amp));
        const auto attempts = Wire.portWrites;
        t += 999;
        phone::serviceMute(io);
        assert(Wire.portWrites==attempts);
        if (mode=="mute-call" || mode=="mute-local") {
            if (mode=="mute-call") board.setCallAudio(true);
            else phone::speaker(io,true);
            assert(!phone::mutePending && (Wire.bits & amp));
            assert(bool(Wire.bits & sel)==(mode=="mute-call"));
            const auto prior = Wire.portWrites;
            t += 60000;
            phone::serviceMute(io);
            assert(Wire.portWrites==prior && (Wire.bits & amp));
            if (mode=="mute-call") board.setCallAudio(false);
            else phone::speaker(io,false);
        } else {
            if (mode=="mute-pin") Wire.forcedHigh = 0;
            if (mode=="mute-repeat") Wire.failAmpMutes = 3;
            ++t;
            phone::serviceMute(io);
            if (mode=="mute-repeat") {
                assert(phone::mutePending && Wire.failedAmpWrites==6);
                t += 1999;
                phone::serviceMute(io);
                assert(Wire.bits & amp);
                ++t;
                phone::serviceMute(io);
            }
        }
        assert(!phone::mutePending && !(Wire.bits & (amp|sel)));
        const auto finalWrites = Wire.portWrites;
        t += 60000;
        phone::serviceMute(io);
        assert(Wire.portWrites==finalWrites && !Wire.powerPulses);
        std::printf("simulated board PASS %s\n",mode.c_str());
        return 0;
    }
    if (mode == "pad-check") {
        phone::task=&io;
        phone::setStandby(true,90000);
        const auto initial=taskNotifications;
        phone::setStandby(true,0);
        for(unsigned k=0;k<2000;++k)phone::setStandby(true,k%2 ? UINT32_MAX : 3000);
        assert(taskNotifications==initial+1 && phone::watchdogMs.load()==3000);
        phone::setStandby(true,300000);
        phone::setStandby(false,3000);
        assert(taskNotifications==initial+3 && !phone::standbyRequested.load());
        pads.enabled=256;
        for(bool high:{false,true}) {
            digitalWrite(8,high);
            assert(phone::dtrLevelMatches(high) && !phone::dtrLevelMatches(!high));
            for(unsigned bit:{1u,9u,12u,13u,14u}) {
                pads.dtrMux^=1u<<bit;
                assert(!phone::dtrLevelMatches(high));
                pads.dtrMux^=1u<<bit;
            }
            for(unsigned bit=0;bit<12;++bit) {
                pads.dtrRoute^=1u<<bit;
                assert(phone::dtrLevelMatches(high)==(bit==10));
                pads.dtrRoute^=1u<<bit;
            }
            pads.enabled=0;assert(!phone::dtrLevelMatches(high));pads.enabled=256;
        }
        std::puts("simulated board PASS pad-check");
        return 0;
    }
    if (mode == "gauge") {
        hal::GaugeReading r;
        hal::FuelGauge fg;
        t = UINT32_MAX-250;
        Wire.flags = 9;
        assert(fg.read(r) && Wire.gaugeReads == 4);
        assert(r.soc_pct == 45 && r.voltage_mv == 4031 && r.current_ma == -17 && r.avg_current_ma == -9);
        assert(r.temp_dc == 250 && r.full_mah == 4000 && r.design_mah == 4200 && r.remaining_mah == 1800);
        assert(r.present && r.discharging && !r.full);
        uint16_t mv = 0;
        bool present = false;
        Wire.mv = 3851;
        t += 499;
        assert(hal::FuelGauge{}.batteryVoltage(mv,present) && mv == 4031 && present && Wire.gaugeReads == 4);
        ++t;
        assert(fg.batteryVoltage(mv,present) && mv == 3851 && Wire.gaugeReads == 5);
        assert(fg.timeToEmpty() == 12000);
        Wire.mv = 3777;
        t += 490;
        Wire.shortCmd = 0x3c;
        assert(fg.read(r, hal::FuelGauge::Mode::Display) && r.voltage_mv == 3777);
        assert(Wire.gaugeReads == 9 && r.temp_dc == 250 && r.current_ma == -17);
        assert(r.design_mah == 0 && r.full_mah == 4000 && r.remaining_mah == 1800);
        Wire.mv = 3666;
        t += 10;
        assert(fg.batteryVoltage(mv,present) && mv == 3777 && Wire.gaugeReads == 9);
        const auto start = Wire.gaugeReads;
        for (int i=0; i<100; ++i) {
            t += 10000;
            Wire.mv = 3600+i;
            Wire.flags = uint16_t(9 | (1u << (i % 16)));
            assert(fg.read(r, hal::FuelGauge::Mode::Display) && r.voltage_mv == Wire.mv);
            assert(r.sleepFlag == (i % 16 == 12));
            assert(r.soc_pct == 45 && r.present && r.avg_current_ma == -9 && r.design_mah == 0);
        }
        Wire.flags = 9;
        assert(Wire.gaugeReads-start == 300);
        assert(!fg.read(r) && fg.failedCmd() == 0x3c && r.voltage_mv == 3699);
        Wire.shortCmd = -1;
        Wire.flags = 0;
        Wire.mv = 3449;
        assert(fg.read(r) && !r.present && r.voltage_mv == 3449);
        Wire.mv = 4099;
        for (int cmd : {6,16,44,60}) {
            t += 1000;
            Wire.shortCmd = cmd;
            assert(!fg.read(r) && r.voltage_mv == 3449 && fg.failedCmd() == cmd);
            assert(!std::strcmp(fg.failedStep(),"read"));
        }
        Wire.shortCmd = 0x16;
        assert(fg.timeToEmpty() == UINT16_MAX);
        Wire.shortCmd = 0x08;
        assert(!fg.batteryVoltage(mv,present));
        Wire.gauge = false;
        assert(!fg.read(r) && !std::strcmp(fg.failedStep(),"write"));
        Wire.gauge = true;
        Wire.shortCmd = -1;
        assert(fg.read(r) && r.voltage_mv == 4099);
        uint16_t runtime=0;
        Wire.flags=8;
        const auto regular=hal::FuelGauge::Mode::Display;
        const auto before=Wire.gaugeReads;
        for(unsigned i=0;i<100;++i){
            t+=10000;
            assert(fg.read(r,regular,&runtime) && runtime==12000);
            assert(r.avg_current_ma==-9 && r.remaining_mah==1800 && r.current_ma==-17);
        }
        assert(Wire.gaugeReads-before==300 && Wire.bursts==100);
        for(unsigned v:{0u,6000u,65535u}){
            Wire.mv=v;
            assert(fg.read(r,regular,&runtime) && runtime==UINT16_MAX);
        }
        Wire.mv=3900;
        Wire.flags=0;
        assert(fg.read(r,regular,&runtime) && runtime==UINT16_MAX);
        Wire.flags=8;
        for(int ma:{0,25}){
            Wire.current=ma;
            assert(fg.read(r,regular,&runtime) && runtime==UINT16_MAX);
        }
        assert(Wire.bursts==100);
        Wire.current=-12; Wire.shortBurst=true;
        const auto cutoff=Wire.gaugeReads;
        assert(fg.read(r,regular,&runtime) && runtime==UINT16_MAX && r.current_ma==-12);
        assert(Wire.gaugeReads==cutoff+4 && Wire.bursts==101);
        Wire.mv=3722;
        Wire.shortCmd=0x10;
        assert(!fg.read(r,regular,&runtime) && runtime==UINT16_MAX && r.voltage_mv==3900);
        Wire.shortBurst=false;
        Wire.shortCmd=0x2c;
        runtime=42;
        assert(!fg.read(r,regular,&runtime) && runtime==UINT16_MAX && r.voltage_mv==3900);
        Wire.shortCmd=-1;
        assert(fg.read(r,hal::FuelGauge::Mode::Fresh,&runtime) && runtime==12000 && r.design_mah==4200);
        std::puts("simulated board PASS gauge");
        return 0;
    }
    fullCycles = mode.rfind("cycles-",0)==0;
    if (fullCycles) mode="timed-"+mode.substr(7);
    timedSleep = mode.rfind("timed-",0) == 0;
    if (timedSleep) {
        const auto suffix = mode.find_last_of('-');
        timedWatchdog = std::stoul(mode.substr(suffix+1));
        railFault = mode == "timed-fault-90000";
        pm::riFailure = mode == "timed-attach-90000";
        mode = (railFault || pm::riFailure) ? "sleep-call" : "sleep" + mode.substr(5,suffix-5);
    }
    clamped=mode=="clamp-call" || mode=="clamp-sms";
    if(clamped)mode="pad"+mode.substr(5);
    padFault=mode=="pad-call" || mode=="pad-sms";
    if(padFault) mode="sleep"+mode.substr(3);
    pm::during = mode=="during-call" || mode=="during-sms";
    if (pm::during) mode="drift"+mode.substr(6);
    pm::drift = mode=="drift-call" || mode=="drift-sms";
    if (pm::drift) mode="sleep"+mode.substr(5);
    pm::rearmFault = mode=="rearm-call" || mode=="rearm-sms";
    if (pm::rearmFault) mode="sleep"+mode.substr(5);
    plainRead = mode == "plain-read-call" || mode == "plain-read-sms";
    cancelWake = mode == "cancel-wake-call" || mode == "cancel-wake-sms";
    if (mode == "cancel-read-call" || mode == "cancel-read-sms") plainRead = cancelWake = true;
    if (plainRead || cancelWake) mode = mode.find("call")!=std::string::npos ? "sleep-call" : "sleep-sms";
    retryClock = mode=="retry-clock-call" || mode=="retry-clock-sms";
    if (retryClock) mode = mode=="retry-clock-call" ? "sleep-call":"sleep-sms";
    sleepScenario = mode == "sleep-call" || mode == "sleep-sms" || mode=="sleep-tools";
    parkedTest = mode.rfind("park-",0)==0;
    pppStandby = mode.rfind("park-up-",0)==0;
    if (sleepScenario || parkedTest) {
        pads.enabled |= 1u << MODEM_DTR;
        phone::wakeUi = onUiWake;
        rig.resp["AT+CMGR=3"] = L("+CMGR: 0,,28") +
            L("07917283010010F5040BC87238880900F10000993092516195800AE8329BFD4697D9EC37") + L("OK");
    }
    std::cout.setf(std::ios::unitbuf);
    rig.board.rail = true;
    rig.resp["AT+CGMM"] = L("A7682E") + L("OK");
    gsmLoss.setup();
    recoveryTest=mode.rfind("recover-",0)==0;
    if (recoveryTest) {
        rig.resp["AT+CNMP?"]=L("+CNMP: 13")+L("OK");
        rig.resp["AT+CREG?"]=L("+CREG: 1,0")+L("OK");
        rig.resp["AT+CEREG?"]=L("+CEREG: 1,0")+L("OK");
    }
    const bool imsOff = mode == "ims-no-call" || mode == "ims-csfb" || mode == "tx-reset-guard" ||
                        mode == "apn-recheck" || mode == "apn-manual";
    rig.resp["AT+CIREG?"] = L(imsOff ? "+CIREG: 2,0" : "+CIREG: 2,1") + L("OK");
    if (mode == "ims-csfb" || mode == "tx-reset-guard") rig.resp["AT+CNMP?"] = L("+CNMP: 2") + L("OK");
    if (mode == "ims-no-call") rig.resp["AT+CREG?"] = L("+CREG: 0,2") + L("OK");
    if (mode == "sms-only") {
        rig.resp["AT+CREG?"] = L("+CREG: 1,0") + L("OK");
        rig.resp["AT+CEREG?"] = L("+CEREG: 1,6") + L("OK");
        rig.resp["AT+CIREG?"] = L("+CIREG: 2,0,0") + L("OK");
    }
    rig.resp["AT+CGDCONT?"] = L("+CGDCONT: 1,\"IPV4V6\",\"web.example\"") + L("OK");
    phone::task = &io;
    if (mode=="sos-global") emergencyFixtureNumber="911";
    if (mode=="sos-default" || mode=="sos-cancelled") emergencyFixtureNumber="112";
    if (mode=="sos-no-sim") {
        emergencyFixtureNumber="08";
        rig.resp["AT+CPIN?"]=L("+CME ERROR: 10");
    }
    if (mode=="sos-local" || mode=="sos-lost-network" || mode=="sos-wrong-network") {
        emergencyFixtureNumber="113";
        if (mode!="sos-wrong-network")
            rig.resp["AT+COPS?"]=L("+COPS: 0,2,\"22201\",7")+L("OK");
    }
    if (mode=="sos-long-number") emergencyFixtureNumber="911123456";
    Wire.ack = mode != "missing-xl";
    phone::startAtBoot = Wire.ack && mode != "offline-wake" && mode != "offline-minute";
    backupProbe.setup();
    if (mode.rfind("off-idle-",0)==0) {
        phone::startAtBoot=false;
        t=UINT32_MAX-90000u;
        if(mode=="off-idle-low")stackRoom=2047;
        phone::setStandby(true,90000);
    }
    if (mode.rfind("quietboot-",0)==0) {
        phone::startAtBoot=false;
        Wire.bits=mode=="quietboot-clean"?0x06b2:0x06b3;
        if(mode=="quietboot-input") Wire.config |= 1u;
        if(mode=="quietboot-nack") Wire.failCuts=1;
    }
    if (mode == "release-retry") Wire.failKeyReleases = 3;
    if (mode == "slow-key") Wire.pressLatency = 43;
    try {
        if (mode=="gsm-receipt") {
            modem::SimDigest a,b;
            for (size_t i=0;i<sizeof a.bytes;++i) a.bytes[i]=uint8_t(i+1);
            b=a;
            ++b.bytes[sizeof b.bytes-1];
            phone::NvsSimStore store;
            using State=modem::GsmTrial;
            assert(!phone::rollbackPending() && test::storage.empty());
            test::failWrite=true;
            assert(!store.setGsmTrial(a,true) && !phone::rollbackPending());
            assert(store.setGsmTrial(a,true) && phone::rollbackPending());
            auto& local=test::storage["jacce_bb"];
            const test::Blob legacy(a.bytes,a.bytes+sizeof a.bytes);
            assert(local.at("gsm_trial").second==legacy);
            assert(store.gsmTrial(a)==State::Owned && store.gsmTrial(b)==State::Other);
            assert(!store.setGsmTrial(b,true) && !store.setGsmTrial(b,false));
            assert(!store.setDcsTrial(a,true) && !store.setDcsTrial(a,false));
            test::failWrite=true;
            assert(!store.setGsmTrial(a,false) && store.gsmTrial(a)==State::Owned);
            assert(store.setGsmTrial(a,false) && !phone::rollbackPending());
            test::failOpen=true;
            assert(phone::rollbackPending());
            // Exhausted NVS and failed reads must never admit a trial.
            test::bounded=true;
            test::pages=1;
            assert(!store.setDcsTrial(a,true) && local.empty());
            test::bounded=false;
            for (bool arm : {true,false}) {
                test::failOpen=true;
                assert(!store.setDcsTrial(a,arm));
                test::failReadAt=1;
                assert(!store.setDcsTrial(a,arm));
                test::failWrite=true;
                assert(!store.setDcsTrial(a,arm));
                assert(store.gsmTrial(a)==(arm ? State::None : State::DcsOwned));
                // A failed commit or readback may still leave a durable
                // change. Restart with fresh handles and verify both outcomes.
                for (bool commit : {true,false}) {
                    if (commit) test::failCommit=true;
                    else test::failReadAt=2;
                    assert(!store.setDcsTrial(a,arm));
                    phone::NvsSimStore reboot;
                    assert(reboot.gsmTrial(a)==(arm ? State::DcsOwned : State::None));
                    assert(reboot.setDcsTrial(a,!arm));
                }
                assert(store.setDcsTrial(a,arm) && phone::rollbackPending()==arm);
                if (!arm) break;
                const auto& tagged=local.at("gsm_trial").second;
                assert(local.size()==1 && tagged.size()==1+legacy.size() && tagged[0]==0xd1 &&
                       std::equal(legacy.begin(),legacy.end(),tagged.begin()+1));
                assert(store.gsmTrial(a)==State::DcsOwned && store.gsmTrial(b)==State::Other);
                assert(!store.setGsmTrial(a,true) && !store.setGsmTrial(a,false));
                assert(!store.setDcsTrial(b,true) && !store.setDcsTrial(b,false));
                assert(!store.setDcsTrial(a,true));
            }
            for (size_t n: {0u,1u,31u,33u,34u,64u}) {
                local["gsm_trial"]={NVS_TYPE_BLOB,test::Blob(n,0xff)};
                assert(store.gsmTrial(a)==State::Error && phone::rollbackPending());
                assert(!store.setGsmTrial(a,true) && !store.setGsmTrial(a,false));
                assert(!store.setDcsTrial(a,true) && !store.setDcsTrial(a,false));
            }
            throw Done{};
        }
        if (mode == "status-backlog") {
            phone::Sink sink;
            modem::ModemEvent e;
            e.type = EventType::SmsReceived;
            for (size_t i = 0; i < phone::kLimitEvents; ++i) {
                e.id = i;
                sink.onModemEvent(e);
            }
            e.type = EventType::Diagnostics;
            e.id = 18;
            sink.onModemEvent(e);
            assert(phone::events.size() == phone::kLimitEvents);
            for (size_t i = 0; i < phone::kLimitEvents; ++i)
                assert(phone::events[i].type == EventType::SmsReceived && phone::events[i].id == i);
            phone::events.pop_back();
            sink.onModemEvent(e);
            e.type = EventType::Call;
            e.call_phase = modem::CallPhase::Incoming;
            sink.onModemEvent(e);
            assert(phone::events.back().type == EventType::Call);
            for (size_t i = 0; i < phone::kLimitEvents - 1; ++i)
                assert(phone::events[i].type == EventType::SmsReceived && phone::events[i].id == i);
            throw Done{};
        }
        if (mode == "warm-boot") {
            // P00 and P10 are expander outputs. Host GPIO8 is a separate net.
            static_assert(XL9555_MODEM_EN == 0 && XL9555_MODEM_PWRKEY == 8 && MODEM_DTR == 8);
            assert(!phone::wantedAtBoot(false));
            Preferences::values["jacce_ui/modem"] = {1};
            assert(phone::wantedAtBoot(false) && !phone::wantedAtBoot(true));
            Preferences::values["jacce_ui/silence"] = {1};
            assert(!phone::wantedAtBoot(false));
            for (unsigned flags=0;flags<8;++flags) {
                Preferences::values["jacce_ui/modem"] = {uint8_t(flags&1)};
                Preferences::values["jacce_ui/silence"] = {uint8_t((flags>>1)&1)};
                Preferences::values["jacce_ui/ltevoice"] = {uint8_t(flags>>2)};
                for (unsigned data=0;data<256;++data) {
                    Preferences::values["jacce_ui/ltedata"] = {uint8_t(data)};
                    assert(!phone::wantedAtBoot(true));
                    assert(phone::wantedAtBoot(false) ==
                           ((flags&1) && !(flags&2) && ((flags&4) || data%3)));
                }
            }
            for (bool motion : {false,true}) for (auto scenario : {"normal", "held", "off", "reset", "low", "disabled"}) {
                Wire = FakeWire{};
                Wire.bits = 0x02bb;
                const std::string test = scenario;
                if (test == "held") Wire.bits |= 0x0100;
                if (test == "reset") Wire.config = Wire.bits = 0xffff;
                if (test == "off") Wire.bits &= ~1u;
                if (test == "low") Wire.forcedLow = 1;
                const bool keep = test == "normal" || test == "held";
                assert(hal::expanderSafeDefaults(io, test != "disabled", motion));
                assert(Wire.bits == (0x0292 | unsigned(keep) | (motion ? 8 : 0)));
                assert(!(Wire.bits & (1u << XL9555_GPS_EN)));
                assert(bool(Wire.bits & (1u << XL9555_IMU_1V8_EN)) == motion);
                assert(io.outputs() == Wire.bits && !Wire.powerPulses);
                assert(!keep || !Wire.railOffs);
                assert(io.set(XL9555_AUDIO_SEL, true));
                assert((Wire.bits & 0x101) == unsigned(keep));
            }
            for (auto pin : {XL9555_GPS_EN, XL9555_IMU_1V8_EN}) {
                Wire = FakeWire{};
                assert(hal::expanderSafeDefaults(io, false, true));
                assert(io.set(XL9555_GPS_EN, true));
                Wire.ack = false;
                assert(!io.set(pin, false));
                Wire.ack = true;
                assert((Wire.bits & 12) == 12);
                assert(io.set(XL9555_AMP_EN, false));
                assert((Wire.bits & 12u) == (12u ^ (1u << pin)));
            }
            // Run the production Board adapter with the real expander code.
            Wire = FakeWire{};
            assert(hal::expanderSafeDefaults(io, false, false));
            phone::Uart uart;
            phone::Board board(io, uart);
            board.setPowerRail(true);
            board.checkPhonePower();
            const uint32_t ri = pads.ri, rx = pads.rx;
            for (auto driven : {0u, 1u << 7, 1u << 11, (1u << 7) | (1u << 11)}) {
                pads.driven = driven;
                assert(board.modemInputsReleased() == (driven == 0));
                assert(!pads.locked && pads.ri == ri && pads.rx == rx);
            }
            pads.driven = 0;
            pads.enabled = 1u << 11;
            assert(!board.modemInputsReleased());
            pads.enabled = 0;
            Serial1.rx.push_back('R');
            assert(!board.modemInputsReleased() && Serial1.rx.front() == 'R');
            assert(pads.windows == 4 && !Wire.powerPulses && !Wire.railOffs);
            throw Done{};
        }
        if (mode=="sos-mailbox") {
            using Op=phone::Request::Op;
            for (const auto* invalid:{"","+112","1 12","11-2","112;"," 911","08\r","9990","911123456"})
                assert(!phone::dialEmergency(invalid));
            assert(!phone::dialEmergency(std::string("112\0",4)));
            assert(!phone::dial("1 12") && !phone::dial("9-11"));
            assert(phone::requests.empty());
            for (const auto* code:{"112","911","000","08","110","999","118","119","113","115"}) {
                assert(phone::dialEmergency(code));
                assert(phone::requests.back().op==Op::DialEmergency && phone::requests.back().a==code);
            }
            phone::requests.clear();
            while (phone::requests.size()<phone::kLimitRequests-3) assert(phone::setMute(false));
            assert(!phone::dial("112123456"));
            assert(phone::dialEmergency("911") && phone::requests.back().op==Op::DialEmergency);
            assert(phone::answer() && phone::hangUp() && !phone::dialEmergency("112"));
            throw Done{};
        }
        if (mode == "pdp-owner") {
            phone::NvsSimStore store;
            modem::SimDigest a{}, b{}, out{};
            a.bytes[0] = 9;
            b.bytes[0] = 17;
            assert(store.save(a) && !store.loadPdpOwner(out));
            assert(store.savePdpOwner(b) && store.load(out) && out.bytes[0] == 9);
            assert(store.save(a) && store.loadPdpOwner(out) && out.bytes[0] == 17);
            Preferences::values.at("jacce_sim/pdp_owner").pop_back();
            assert(!store.loadPdpOwner(out) && store.load(out) && out.bytes[0] == 9);
            assert(!phone::pdp("web.example"));
            assert(!phone::simService(modem::SimAction::AutoApn, "web.example"));
            assert(!phone::simService(modem::SimAction::SetApn, "web.example", "extra"));
            assert(!phone::simService(modem::SimAction::SetApn, std::string(63, 'a')));
            assert(!phone::simService(modem::SimAction::SetApn, "ims"));
            assert(!phone::simService(modem::SimAction::SetApn, "web\rATD"));
            assert(!phone::simService(modem::SimAction::RadioMode,"3"));
            assert(!phone::simService(modem::SimAction::RadioMode,"13","1"));
            assert(!phone::simService(modem::SimAction::RecoverNetwork,"13"));
            assert(!phone::simService(modem::SimAction::RecoverNetwork,"38","2"));
            assert(!phone::simService(modem::SimAction::RecoverNetwork,""));
            assert(!phone::simService(modem::SimAction::ScanOperators,"AT+COPS=?"));
            assert(!phone::simService(modem::SimAction::SelectOperator,"","0"));
            assert(!phone::simService(modem::SimAction::SelectOperator,"00101","1"));
            assert(!phone::simService(modem::SimAction::SelectOperator,"0010A","7"));
            assert(!phone::simService(modem::SimAction::AtCommand,"AT+CSQ\rATD"));
            assert(!phone::simService(modem::SimAction::AtCommand,"AT+CSQ","AT"));
            assert(phone::requests.empty());
            throw Done{};
        }
        phone::taskMain(&io);
    } catch (const Done &) {
        std::cout << "simulated board PASS " << mode << " " << t << "ms\n";
        return 0;
    }
    return 1;
}
