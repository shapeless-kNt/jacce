#pragma once
#include "NativeAudio.h"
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
    // Nonzero opts into plain UART recovery without first cutting EN.
    // Only available on supported modems after a separate AT health timeout.
    uint32_t recovery_pulse_ms = 0;
    uint32_t probe_interval_ms = 200;
    uint32_t probe_timeout_ms = 1000;
    uint32_t boot_timeout_ms = 30000;
    uint32_t restart_off_ms = 2000;
    uint32_t power_down_guard_ms = 0;

    uint32_t error_retry_ms = 30000;
    uint32_t error_retry_max_ms = 10u * 60u * 1000u;

    uint32_t dtr_wake_ms = 100;
    bool probe_after_sleep = false;
    bool allow_sleep = true;
    bool managed_standby = false;
    bool ri_sleep = false; // Board explicitly supports GPIO wake and delayed UART reports.
    uint32_t idle_clcc_ms = 0;
    uint32_t idle_before_sleep_ms = 2000;

    uint32_t reg_poll_ms = 3000;
    uint32_t csq_poll_ms = 5u * 60u * 1000u;
    // Optional signal read, independent of the full refresh.
    uint32_t signal_poll_ms = 0;
    uint32_t sms_sweep_ms = 10u * 60u * 1000u;
    uint32_t clcc_poll_ms = 2000;
    uint32_t clcc_grace_ms = 3000;
    uint32_t nosim_poll_ms = 10000;
    uint32_t sim_busy_retry_ms = 1000;
    uint8_t sim_busy_retries = 10;

    uint8_t sim_failure_boot_retries = 30;

    // Check for command rejection before sending any SMS body.
    bool recover_sms_before_prompt = false;
    // CGSMS can persist across SIM changes. Require explicit
    // selection and preserve the configured value on timeout.
    bool adapt_sms_bearer = false;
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
    bool auto_pdp = false;
    // Apply restart_off_ms to every start after a rail cut, including manual power-on.
    bool guard_manual_restart = false;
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
    // A delayed hardware cut starts the board's minimum off time anew.
    void delayedRailCut() {
        if (cfg_.guard_manual_restart && state_ == ModemState::Off) {
            rail_cut_ = true;
            boot_t_ = d_.clock.nowMs();
        }
    }
    void restart();

    void onBytes(const uint8_t* data, size_t len);
    void onRingIndicator();
    // Modem task only. Coalesce recovery reads without sending synchronously.
    void requestSmsRescan();
    void reconcileAfterData();
    void noteIpcpLoop();
    bool tryPppRecovery(bool wanted);
    static constexpr uint32_t normalizedWatchdog(uint32_t ms) {
        return ms == 30000 || ms == 60000 || ms == 90000 || ms == 300000 ? ms : 3000;
    }
    void setStandby(bool enabled, uint32_t watchdogMs = 3000, bool quietSignal = false);
    bool standbySleepReady() const;
    uint32_t idleCallInterval() const;
    void tick();
    void serviceAudio(NativeAudio&);

    bool dial(std::string_view number);
    bool dialEmergency(std::string_view number);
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
    bool requestMux();
    void cancelUnsentMux();
    bool readPlainContexts();
    // UART owner only. The board must permit powering the radio before
    // calling from Off. A temporary power-up returns to Off before delivery.
    bool requestBackupSnapshot();
    bool backupSnapshotPending() const { return snapshot_.active; }
    void cancelBackupSnapshot();
    bool muxReady() const { return mux_ready_; }
    bool muxCommandsIdle() const {
        return mux_ready_ && urc_route_ok_ && state_ == ModemState::Idle && !powering_off_ &&
               !pdp_.busy && !pending_.active && queue_.empty() && !consecutive_timeouts_;
    }
    bool canParkMuxData() const { return !hold_awake_ && muxCommandsIdle(); }
    bool canBatchPpp() const {
        return hold_awake_ && sms_notify_ok_ && !supply_alarm_ && !ri_scan_pending_ && muxCommandsIdle();
    }
    bool muxPending() const;
    bool autoNetworkPending() const {
        return (cfg_.auto_pdp && state_ == ModemState::Booting) || pdp_.busy || recovery_mode_ ||
               queued(Cmd::Tool) || queued(Cmd::AutoNetwork) || queued(Cmd::ImsEnable) || queued(Cmd::ImsVerify) ||
               (cfg_.auto_pdp && !inCall() &&
                (queued(Cmd::ApnInfo) || queued(Cmd::ImsConfig) || queued(Cmd::RadioMode)));
    }
    void disableMuxAndRestart();

    ModemState state() const { return state_; }
    ErrorReason error() const { return error_; }
    bool dtrHigh() const { return dtr_high_; }
    // Persistent configuration, independent of temporary DTR changes.
    bool sleepConfigured() const {
        return cfg_.allow_sleep && csclk_ok_ && urc_route_ok_ && sms_notify_ok_ && !mux_active_;
    }
    bool registered() const { return registered_; }
    bool supplyAlarm() const { return supply_alarm_; }
    // A cancelled tool still owns the UART until its final or deadline.
    bool networkCommandPending() const {
        return pending_.active && (pending_.cmd.kind==Cmd::Tool ||
               (pending_.cmd.kind==Cmd::Pdp && pending_.cmd.text.compare(0,8,"AT+COPS=")==0));
    }
    bool smsOnlyRegistration() const;
    uint32_t msUntilNextWork();
    uint32_t droppedLines() const { return reader_.droppedLines(); }

private:
    friend struct ModemRegression;
    enum class Cmd : uint8_t {

        MarkSimCheck, MarkInitDone, MarkSweep,
        Probe, EchoOff, Cmee, Cgmm, CpinQuery, Ccid, Cimi, SimAttempts, SimProvider, SimUnlock, Ussd, UssdCancel,
        CmgfQuery, CmgfSet, CnmiQuery, CnmiSet, ClipQuery, ClipSet, CtzuQuery, CtzuSet, CscbQuery,
        Ctzr, Csdvc, Cfgri, Curcd, Csclk, CregSet, CeregSet, CpmsQuery, ClvlRange,
        CregQuery, CeregQuery, CopsFormat, CopsQuery, Csq, Cclk,
        Cmgl, Cmgr, Cmgd, Cmgs, CscaQuery, SmsModeCheck, SmsReadyCheck,
        Dial, Answer, Hangup, Vts, Cmut, Clvl, Clcc, Cpof,
        AutoAnswerOff, ClccReport, Ceer, OutGainRange, VolumeRead, WakeProbe,
        CmuxEnable, Catr, MarkMuxReady, Cgmr, ImsConfig, ImsReg,
        RevisionDetail, AtiRevision, ImsProfile, ImsReport, ImsEnable, ImsVerify, NumericFormat, NumericQuery,
        SmsPathRead, SmsPathTest, SmsPathSet, SmsPathVerify,
        HealthProbe, AutoNetwork, RadioMode, AccessTech, FdnRead, SmsServices, SmsBearer, Supply,
        ImsNetwork, ImsAvailable, EpsMode, Pdp, DialIms, Cpsi, ApnInfo, AccessReport, Audio, RingRead, RingOff,
        Tool, Capability, TrialPacket,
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
        bool snapshot = false;
        bool trial_scan = false;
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
        bool submitted = false;
        bool sms_reference_seen = false;
        bool sms_invalidated = false;
        bool sim_invalidated = false;
        bool ims_superseded = false;
        bool ims_attachment_changed = false;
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

    NativeAudio* audio_=nullptr;
    uint32_t audioToken_=0,serialLeg_=0,checkedToken_=0,checkedAt_=0,audioLeft_=0;
    bool audioLF_=false,audioBad_=false,qualifiedAudio_=false,audioChecked_=false,audioStarted_=false;
    uint32_t capabilities_=0,probed_=0;
    uint8_t probeStep_=0,probeFiles_=0;
    void resetCapabilities();
    void probeCapabilities();
    void capabilityResult(const Pending&,const Result&);
    void audioResult(bool ok,const Pending& p);
    void onLine(std::string_view line) override;
    void onPrompt() override;

    bool push(Command c, bool front = false);
    bool queued(Cmd k) const;
    static bool deferDuringCall(const Command& c);
    void pump();
    void send(Command c);
    void finish(const Result& r);
    void handle(const Command& c, const Result& r, Pending& p);
    Command make(Cmd k) const;

    struct BackupRead {
        bool active=false, cold=false, verifying=false, done=false, outgain=false;
        uint8_t volume=255, retries=0;
        int32_t lo=0, hi=0;
        uint32_t retry_at=0;
        SnapshotState state=SnapshotState::Ready;
        NetworkProfile profile;
        std::string iccid;
    } snapshot_;
    void snapshotNext(Cmd command);
    void snapshotResult(const Command& command,const Result& result,const Pending& pending);
    void finishSnapshot(SnapshotState state);

    enum class PdpOp : uint8_t {
        Read, Dynamic, Mnc, HomeReg, Format, Operator, RestoreFormat, Provider, LineFree,
        Write, Verify, Minimum, Detached, Online, Function, CheckIms,
        ReadMode, ReadIms, WriteMode, WriteIms, VerifyMode, VerifyIms, VerifyProfile,
        SelectNetwork, SelectFormat, SelectCheck, SelectRestore, CheckOperatorMode,
        TrialRestored, TrialAttach, TrialAttached, Dcs,
        ReplayCard, ReplaySubscriber, ReplayMode, ReplayCs, ReplayEps
    };
    enum class DcsOp : uint8_t {
        None, InitialBands, InitialOperator, InitialCell, SetBands, CheckBands,
        CheckModeBands, Detach, Detached, Cs, Eps, PacketState, Contexts, Search, Select, Numeric, Selected,
        Cell, Mode, Bands, Name, Packet, RestoreName, RestoreOperator, Join, CheckAuto,
        RestoreBands, SetOriginal, FinalBands, FinalMode, FinalName, FinalOperator
    };
    // Keep the GSM guard across modem restarts for the same SIM.
    // Clear it before applying a different subscriber's preferences.
    struct GsmGuard {
        bool forced=false, manual=false;
        bool pending=false, attempted=false, suspend_manual=false;
    } gsm_;
    // Automatic release requires a timed-out startup replay, a responsive modem
    // and confirmed deregistration. Explicit user selections are excluded.
    enum class ReplayCheck : uint8_t { None, Probe, Grace, Verify };
    ReplayCheck replay_check_=ReplayCheck::None;
    uint32_t replay_at_=0;
    bool replaySafe() const;
    void checkStalledReplay();
    GsmTrial trial_=GsmTrial::None;
    uint32_t radio_timeouts_=0;
    // Cumulative, including across module restarts. These observations
    // never authorize a command. All decisions use fresh readbacks.
    enum TrialFlag : uint32_t {
        // The bits shared with the single-band test are mutually exclusive.
        // The diagnostic consumer checks ManualPath before decoding them.
        SavedHome=8, SavedOther=16, SavedAvailable=128, OtherGsm=512,
        ScanDetached=1, ScanSent=2, ScanValid=4, GsmSent=8, GsmConfirmed=16,
        AutoConfirmed=32, AttachSent=64, ScanNoHome=64, Attached=128, ScanEgprs=256, AttachError=512,
        OriginalBands=1024, HomeVerified=2048, DcsVerified=4096, OperatorDetached=8192,
        HomeSent=16384, HomeSelected=32768, DcsChannel=65536, OperatorRestored=131072,
        BandsRestored=262144, DcsFailure=524288, DcsRestoreFailure=1048576, DcsArmed=2097152,
        ManualPath=1u<<22, ManualGsm=1u<<23, PacketHome=1u<<24,
        CsIdle=1u<<25, EpsIdle=1u<<26, PacketIdle=1u<<27, HomeRejected=1u<<28,
        HomeTimeout=1u<<29, HomeGsmUnconfirmed=1u<<30, HomeAccepted=1u<<31
    };
    uint32_t trial_flags_=0;
    int trial_cme_=-1;
    // PacketHome requires current registration on the selected network.
    struct PacketSample {
        std::string home;
        uint32_t cell_at=0, next=0, last_ok=0, end=0;
        static constexpr uint32_t interval=6000, valid=12000;
    } packet_sample_;
    bool packetSampleReady() const;
    void stopPacketSample();
    void pollPacketSample();
    void checkPacketLine(std::string_view line);
    void samplePacket(std::string_view row);
    struct PdpWork {
        GsmGuard before_radio;
        bool busy = false, requested = false, other_sim = false, dual = false;
        bool want_ipv4 = false, was_ipv4 = false, known_owner = false;
        bool check_offline = false, cycling = false, valid = false, off_ok = false;
        bool online_retry = false, sim_removed = false, await_identity = false;
        bool repair = false;
        bool restoring = false, missing = false, write_mode = false, write_ims = false;
        bool modified = false, mismatch = false;
        bool setting_mode = false, selecting = false, selection_verified = false;
        bool selection_sent = false, release_operator = false;
        bool replay_auto=false, stalled_replay=false;
        bool gsm_rollback = false, trial = false, manual_trial = false;
        bool startingTrial() const { return trial && (manual_trial || target.mode==13); }
        bool attach_needed = false;
        DcsOp dcs=DcsOp::None;
        int8_t trial_act=-1;
        bool retry_name=false;
        uint32_t verify_at = 0, verify_until = 0;
        NetworkProfile target;
        std::string saved, home, name, label;
    } pdp_;
    bool pdp_seen_ = false, pdp_radio_error_ = false, sim_changed_ = false;
    bool profile_checked_ = false;
    uint8_t profile_reads_ = 0;
    SimDigest pdp_seen_sim_;
    SimDigest manual_operator_owner_;
    bool ipcp_refused_ = false, repair_used_ = false, dual_verified_ = false;
    uint32_t ipcp_refused_at_ = 0;
    std::string verified_apn_;
    bool dial_reboot_ = false, pdp_after_attach_ = false, pdp_retried_ = false;
    bool beginPdp(bool requested, std::string_view manual, bool changed, bool ipv4 = false);
    bool beginProfile();
    void applyProfile();
    void verifyProfile();
    void observeProfile(std::string_view apn={}, bool ipv4=false, int ims=-1, int mode=-1, bool chosen=false);
    void pdpNext(PdpOp op);
    void dcsNext(DcsOp op,uint32_t delay=0);
    bool dcsIdle() const;
    void dcsGuard(DcsOp op);
    void dcsResult(const Result& r,const Pending& p);
    bool startTool(SimAction action, std::string_view code, std::string_view next,
                   bool trial=false,bool manual=false);
    void recoverGsm();
    uint8_t recovery_mode_=0;
    uint32_t recovery_until_=0;
    void startRecoveryMode();
    void cancelRecoveryMode();
    void toolLine(std::string_view line, bool final);
    void toolResult(Pending& p, const Result& r);
    void interruptTool(const char* reason="UART lost", bool forCall=false);
    enum class ScanOp : uint8_t {
        None, Wake, Current, Numeric, ReadNumeric, LineFree, Detach, Detached,
        CheckCS, CheckEPS, Contexts, Search, Rejoin, Verify, RestoreFormat, Sleep
    };
    struct ScanWork {
        ScanOp step=ScanOp::None;
        SimDigest owner;
        uint32_t started=0, settled=0, verify_until=0;
        uint32_t sample_at=0;
        uint8_t released=0;
        int mode=-1, format=-1, act=-1;
        bool format_changed=false, detached=false, reported=false, restore_sleep=false, rejoin_failed=false;
        std::string plmn, rows;
        const char* error=nullptr;
    } scan_;
    bool scan_detached_=false;
    uint32_t operatorReadyAt(const Command& c) const;
    void scanNext(ScanOp step);
    void scanResult(Pending& p,const Result& r);
    void scanRestore(const char* error=nullptr);
    void scanFinish();
    void pdpResult(PdpOp op, const Result& r, const Pending& p);
    void pdpSelect(std::string name, const char* label);
    void pdpFinish(bool ok, const char* label);
    void pdpInterrupt();
    void pdpRestarted(bool online);
    void beginInit(bool echoSent = false);
    void pushSimInit();
    void simCheck();
    void initDone();
    void onRegistration();
    void registrationReport(bool cs, const at::Reg& reg);
    void refreshNetwork(bool sampleSignal = true);
    void voiceStatus();
    bool csVoiceRegistered() const;
    bool imsAttachmentPossible() const;
    void voiceAvailability();
    void reportCell(const at::ServingCell& cell);
    bool canSampleSignal() const;
    bool imsVoicePossible() const;
    void clearVoiceDiagnostics();
    bool emergencyAllowed(std::string_view number) const;
    void requestVoiceDiagnostics();
    void readOperator();
    void smsPathTimeout();
    void checkSmsPath(const Command& c, const Result& r, Pending& p);
    void interruptedCall(const char* cause, CallEndReason why = CallEndReason::Failed);
    void diagnostic(uint32_t id, const std::string& value, int32_t first = 0, int32_t second = 0);
    void readRadio();
    void unexpectedBoot(bool at_ready = false);
    void healthCheck(bool registrationPoll = false);
    bool canWatchClccLoss() const;
    bool watchingNetworkSelection() const;
    uint32_t retryAt() const;
    void simRemoved();
    void startSweep();
    enum class SmsStop { Reset, PowerOff, NetworkLost };
    void cancelSms(SmsStop reason = SmsStop::Reset);
    void escapeSmsPrompt();
    bool recoverRejectedSms(const Command& c, const Result& r, const Pending& p);
    void rejectSms(const Command& c, int32_t reason, int32_t cme, bool uncertain, const std::string& stage);
    void handleUrc(std::string_view line);
    void handleSms(uint16_t index, const SmsEntry& e, bool direct = false);
    void storeAndDelete(const AssembledSms& m, bool undecodable, const std::string& raw);
    void cpinResult(const Result& r, const Pending& p);
    void clccResult(const Pending& p, bool complete);
    bool applyCallInfo(const at::Clcc& info);
    void activateCall();
    void handleCbm(int32_t length, std::string_view hex);
    void emitCb(const CbMessage& m);

    bool inCall() const;
    bool canTakeIncoming() const;
    void startIncoming();
    void setCallPhase(CallPhase ph);
    void endCall(CallEndReason why, int32_t seconds = -1, int32_t cme = -1, bool lost = false);
    void callAudio(bool on);

    void setState(ModemState s, ErrorReason e = ErrorReason::None);
    void fail(ErrorReason e);
    void emit(ModemEvent e);
    void warn(Warning w, int32_t value = 0);
    void log(const char* msg);
    void hardOff();
    uint32_t railOffRemaining() const;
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
    bool reading_uart_ = false;
    uint32_t now_ = 0;

    ModemState state_ = ModemState::Off;
    ErrorReason error_ = ErrorReason::None;
    BootPhase boot_ = BootPhase::None;
    uint32_t boot_t_ = 0, boot_start_ = 0, next_probe_ = 0;
    bool rail_cut_ = false;
    bool boot_rx_seen_ = false;
    uint32_t pulse_ms_ = 0;
    uint8_t consecutive_timeouts_ = 0;
    uint8_t sim_retries_ = 0;
    uint8_t sim_failure_retries_ = 0;
    bool nosim_before_call_ = false;
    bool nosim_confirmed_ = false;
    ErrorReason error_before_call_ = ErrorReason::None;
    uint32_t error_retry_at_ = 0, error_backoff_ms_ = 0;
    bool live_rail_retry_ = false;
    bool registration_retry_ = false, early_retry_used_ = false;
    uint32_t last_early_retry_ = 0;
    bool idle_watch_ = false, idle_silent_ = false;
    uint32_t mux_watch_epoch_ = 0;
    bool mux_release_checked_ = false;
    bool idle_recovery_ = false, idle_probe_ok_ = false, idle_key_checked_ = false;
    uint32_t cpin_retry_at_ = 0;
    bool cpin_retry_ = false;
    bool powering_off_ = false, draining_power_ = false;
    uint32_t power_cut_at_ = 0;

    bool dtr_high_ = false;
    bool waking_ = false;
    uint32_t wake_at_ = 0;
    uint32_t last_activity_ = 0;
    uint32_t next_idle_clcc_ = 0, next_ims_read_ = 0;
    uint8_t ims_reads_left_ = 0;
    bool supply_alarm_ = false;
    bool at_ready_seen_ = false;
    uint8_t voice_reads_left_ = 0;
    bool operator_refresh_ = false;
    bool cell_refresh_ = false;
    bool access_report_due_ = false;
    bool sample_lte_ = false;
    uint8_t early_packet_ = 0;
    uint32_t packet_at_ = 0;
    uint32_t next_signal_ = 0;
    int8_t ims_supported_ = -1;
    std::string voice_plmn_;
    bool voice_plmn_valid_ = false;
    char vops_ = '?', ims_available_ = '?', eps_mode_ = '?';
    std::string radio_mode_, radio_tech_, fdn_, sms_mo_, sms_bearer_, supply_;
    bool urc_route_ok_ = false;
    bool sms_notify_ok_ = false, csclk_ok_ = false, ri_enabled_ = false, urc_delay_ = false;
    bool mux_active_ = false, mux_ready_ = false, mux_disabled_ = false;
    int32_t reported_creg_ = -1, reported_cereg_ = -1;
    int32_t ims_config_ = -1, ims_registered_ = -1;
    std::string revision_;
    bool a7682e_ = false, extended_revision_ = false;
    bool sms_path_tried_ = false;
    int8_t ims_caps_ = -1;
    int8_t sms_original_ = -1, sms_selected_ = -1;
    bool standby_ = false, quiet_signal_ = false;
    bool retrySleep_ = false;
    uint32_t sleepRejectedAt_ = 0;
    uint32_t standbyWatchdogMs_ = 3000;
    bool hold_awake_ = false;
    uint32_t ri_window_start_ = 0;
    uint16_t ri_count_ = 0;
    bool ri_scan_pending_ = false, ri_scan_sent_ = false;
    uint8_t sweep_failures_ = 0;
    uint32_t ri_scan_at_ = 0, last_ri_scan_ = 0;

    int32_t creg_ = 4, cereg_ = 4;
    bool registered_ = false;
    uint32_t reg_poll_delay_ms_ = 0;
    uint32_t next_reg_poll_ = 0, next_csq_ = 0, next_sweep_ = 0, next_nosim_poll_ = 0, next_clcc_ = 0;

    std::string iccid_, imsi_;
    SimDigest current_digest_;
    bool digest_valid_ = false;
    char mem1_[4] = {};
    bool cpms_known_ = false;

    bool clvl_known_ = false;
    bool use_outgain_ = false;
    bool mic_maybe_muted_ = false;
    int32_t clvl_lo_ = 0, clvl_hi_ = 0;

    struct Call {
        uint32_t session=0;
        bool ambiguous=false;
        std::string number;
        CallPhase phase = CallPhase::Ended;
        uint32_t since = 0;
        uint32_t active_since = 0;
        bool active_seen = false;
        bool audio = false;
        bool local_hangup = false;
        bool incoming = false;
        bool resume_init = false, echo_sent = false;
        bool setup_sent = false;
        bool eps_lost = false;
        bool ims_checked = false;
        bool fallback_at_dial = false;
        bool confirm_via_clcc = false;
        bool withheld = false;
        uint8_t absent = 0;
        uint32_t absent_since = 0;
        const char* cause = nullptr;
        int32_t id = 0;
    } call_;

    std::string smsc_hex_;
    uint32_t sms_ready_at_ = 0;
    uint8_t next_ref_ = 1;
    std::vector<uint16_t> reads_;
    std::vector<uint16_t> deletes_;
};

}
