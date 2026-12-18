#pragma once
#include "SimServices.h"

#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ModemAtParse.h"
#include "ModemCbs.h"
#include "ModemConcat.h"
#include "ModemEvents.h"
#include "ModemLineReader.h"
#include "ModemPdu.h"
#include "ModemPlatform.h"

namespace jacce::modem {

struct ModemConfig {

    uint32_t rail_settle_ms = 1500;
    uint32_t first_probe_timeout_ms = 1500;
    uint32_t pwrkey_release_ms = 100;
    uint32_t pwrkey_pulse_ms = 1100;
    uint32_t probe_interval_ms = 200;
    uint32_t probe_timeout_ms = 1000;
    uint32_t boot_timeout_ms = 30000;
    uint32_t restart_off_ms = 2000;

    uint32_t error_retry_ms = 30000;
    uint32_t error_retry_max_ms = 10u * 60u * 1000u;

    uint32_t dtr_wake_ms = 100;
    uint32_t idle_before_sleep_ms = 2000;

    uint32_t reg_poll_ms = 3000;
    uint32_t csq_poll_ms = 5u * 60u * 1000u;
    uint32_t sms_sweep_ms = 10u * 60u * 1000u;
    uint32_t clcc_poll_ms = 2000;
    uint32_t clcc_grace_ms = 3000;
    uint32_t nosim_poll_ms = 10000;
    uint32_t sim_busy_retry_ms = 1000;
    uint8_t sim_busy_retries = 10;

    uint8_t sim_failure_boot_retries = 30;

    uint32_t prompt_timeout_ms = 5000;
    uint32_t dial_timeout_ms = 30000;
    uint32_t answer_timeout_ms = 20000;
    uint8_t max_consecutive_timeouts = 3;
    size_t queue_capacity = 32;
    size_t sweep_max_entries = 64;
    uint8_t sms_max_parts = 8;
    ConcatAssembler::Config concat;

    CbConfig cb;

    std::vector<std::pair<uint16_t, uint16_t>> cb_warning_ids = {{4352, 6399}, {6400, 6400}};

    int min_plausible_year = 2025;

    uint32_t ri_window_ms = 60000;
    uint16_t ri_storm_threshold = 30;
    bool at_trace = false;

    bool cmux = false;
};

struct ModemDeps {
    ModemTransport& uart;
    ModemClock& clock;
    ModemBoard& board;
    SmsStore& sms;
    SimIdentityStore& sim;
    ModemEventSink& events;
    ModemLogger* log = nullptr;
};

class Modem : private ModemLineReader::Sink {
public:
    explicit Modem(const ModemDeps& deps, const ModemConfig& cfg = ModemConfig{});

    void start();
    void powerOff();
    void restart();

    void onBytes(const uint8_t* data, size_t len);
    void onRingIndicator();
    void tick();

    bool dial(std::string_view number);
    static bool isEmergencyNumber(std::string_view validated_number);
    bool answer();
    bool hangUp();
    bool sendDtmf(char digit);
    bool setMute(bool mute);
    bool setVolume(uint8_t level);
    bool sendSms(std::string_view number, std::string_view utf8_text, uint32_t client_id);
    bool simService(SimAction action,std::string_view code={},std::string_view next={});
    void acknowledgeSimChange();

    bool holdAwake(bool hold);

    ModemState state() const { return state_; }
    ErrorReason error() const { return error_; }
    bool dtrHigh() const { return dtr_high_; }
    bool registered() const { return registered_; }
    uint32_t msUntilNextWork();
    uint32_t droppedLines() const { return reader_.droppedLines(); }

private:
    enum class Cmd : uint8_t {

        MarkSimCheck, MarkInitDone, MarkSweep,
        Probe, EchoOff, Cmee, Cgmm, CpinQuery, Ccid, Cimi, SimAttempts, SimProvider, SimUnlock, Ussd, UssdCancel,
        CmgfQuery, CmgfSet, CnmiQuery, CnmiSet, ClipQuery, ClipSet, CtzuQuery, CtzuSet, CscbQuery,
        Ctzr, Csdvc, Cfgri, Curcd, Csclk, CregSet, CeregSet, CpmsQuery, ClvlRange,
        CregQuery, CeregQuery, CopsFormat, CopsQuery, Csq, Cclk,
        Cmgl, Cmgr, Cmgd, Cmgs,
        Dial, Answer, Hangup, Vts, Cmut, Clvl, Clcc, Cpof,
        CmuxEnable,
    };
    struct Command {
        Cmd kind = Cmd::Probe;
        std::string text;
        uint32_t timeout_ms = 9000;
        int32_t arg = 0;
        uint32_t client = 0;
        uint8_t part = 0, parts = 0;
        std::string payload;
        const char* prefix = nullptr;
        bool bare = false;
    };
    struct SmsEntry {
        at::SmsHeader hdr;
        std::string pdu;
    };
    struct Pending {
        bool active = false;
        Command cmd;
        uint32_t deadline = 0;
        bool awaiting_prompt = false;
        bool cancelled = false;
        bool expect_pdu = false;
        std::vector<std::string> lines;
        std::vector<SmsEntry> sms;
    };
    struct Result {
        at::Final final = at::Final::None;
        int32_t code = -1;
        bool ok() const { return final == at::Final::Ok; }
    };
    enum class BootPhase : uint8_t { None, RailSettle, FirstProbe, KeyRelease, KeyPulse, Poll, Init, RestartWait };

    void onLine(std::string_view line) override;
    void onPrompt() override;

    bool push(Command c, bool front = false);
    bool queued(Cmd k) const;
    void pump();
    void send(Command c);
    void finish(const Result& r);
    void handle(const Command& c, const Result& r, Pending& p);
    Command make(Cmd k) const;

    void beginInit();
    void pushSimInit();
    void simCheck();
    void initDone();
    void onRegistration();
    void startSweep();
    void handleUrc(std::string_view line);
    void handleSms(uint16_t index, const SmsEntry& e);
    void storeAndDelete(const AssembledSms& m, bool undecodable, const std::string& raw);
    void cpinResult(const Result& r, const Pending& p);
    void clccResult(const Pending& p);
    void handleCbm(int32_t length, std::string_view hex);
    void emitCb(const CbMessage& m);

    bool inCall() const;
    void startIncoming();
    void setCallPhase(CallPhase ph);
    void endCall(CallEndReason why, int32_t seconds = -1);
    void callAudio(bool on);

    void setState(ModemState s, ErrorReason e = ErrorReason::None);
    void fail(ErrorReason e);
    void emit(ModemEvent e);
    void warn(Warning w, int32_t value = 0);
    void log(const char* msg);
    void hardOff();
    bool simError() const;
    bool recoverable() const;
    void maybeSleep();
    bool due(uint32_t at) const;
    void clockEvent(const at::DateTime& d, bool is_utc, TimeSource src);

    ModemDeps d_;
    ModemConfig cfg_;
    ModemLineReader reader_;
    ConcatAssembler concat_;
    CbAssembler cb_;
    int32_t cbm_expect_ = -1;
    std::deque<Command> queue_;
    Pending pending_;
    uint32_t now_ = 0;

    ModemState state_ = ModemState::Off;
    ErrorReason error_ = ErrorReason::None;
    BootPhase boot_ = BootPhase::None;
    uint32_t boot_t_ = 0, boot_start_ = 0, next_probe_ = 0;
    uint8_t consecutive_timeouts_ = 0;
    uint8_t sim_retries_ = 0;
    uint8_t sim_failure_retries_ = 0;
    bool nosim_before_call_ = false;
    ErrorReason error_before_call_ = ErrorReason::None;
    uint32_t error_retry_at_ = 0, error_backoff_ms_ = 0;
    uint32_t cpin_retry_at_ = 0;
    bool cpin_retry_ = false;
    bool powering_off_ = false;

    bool dtr_high_ = false;
    bool waking_ = false;
    uint32_t wake_at_ = 0;
    uint32_t last_activity_ = 0;
    bool csclk_ok_ = false;
    bool hold_awake_ = false;
    uint32_t ri_window_start_ = 0;
    uint16_t ri_count_ = 0;

    int32_t creg_ = 4, cereg_ = 4;
    bool registered_ = false;
    uint32_t next_reg_poll_ = 0, next_csq_ = 0, next_sweep_ = 0, next_nosim_poll_ = 0, next_clcc_ = 0;

    std::string iccid_, imsi_;
    SimDigest current_digest_;
    bool digest_valid_ = false;
    char mem1_[4] = {};
    bool cpms_known_ = false;

    bool clvl_known_ = false;
    int32_t clvl_lo_ = 0, clvl_hi_ = 0;

    struct Call {
        std::string number;
        CallPhase phase = CallPhase::Ended;
        uint32_t since = 0;
        uint32_t active_since = 0;
        bool active_seen = false;
        bool audio = false;
        bool local_hangup = false;
    } call_;

    uint8_t next_ref_ = 1;
    std::vector<uint16_t> reads_;
    std::vector<uint16_t> deletes_;
};

}
