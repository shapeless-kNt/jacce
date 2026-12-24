#include "ModemCore.h"

#include <algorithm>
#include <cstring>

#include "ModemText.h"
#include "ApnDirectory.h"
#include "PdpContext.h"

namespace jacce::modem {

const char* stateName(ModemState s) {
    switch (s) {
        case ModemState::Off: return "off";
        case ModemState::Booting: return "booting";
        case ModemState::Registering: return "registering";
        case ModemState::Idle: return "idle";
        case ModemState::Incoming: return "incoming";
        case ModemState::Outgoing: return "outgoing";
        case ModemState::Active: return "active";
        case ModemState::NoSim: return "no_sim";
        case ModemState::Error: return "error";
    }
    return "?";
}

namespace {

constexpr size_t kLimitResponseLines = 8;
constexpr uint32_t kSmsRescanDelayMs = 750;
constexpr uint32_t kRiRescanIntervalMs = 15000;
constexpr char kCtrlZ = 0x1A;
constexpr char kEsc = 0x1B;

bool startsWith(std::string_view s, std::string_view p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; }

// Only encode an unambiguous international SMSC from this SIM. For
// unsupported or national formats, the zero-length header selects the modem
// default. Never write AT+CSCA or expose the address via status events.
int parseSmsc(std::string_view line, std::string& header) {
    header.clear();
    std::string_view rest;
    at::Field fields[at::kLimitFields];
    size_t count = 0;
    if (!at::afterPrefix(line, "+CSCA:", rest) || !at::splitFields(rest, fields, count) ||
        count == 0 || count > 2 || !fields[0].quoted) return -1;
    auto digits = fields[0].text;
    if (digits.empty()) return 0;
    const bool plus = digits.front() == '+';
    if (plus) digits.remove_prefix(1);
    if (digits.empty() || digits.size() > 20 || digits.find_first_not_of("0123456789") != std::string_view::npos)
        return -1;
    int32_t toa = 0;
    if (count != 2 || !at::parseIntRange(fields[1], 128, 255, toa)) return -1;
    if (!plus || toa != 145 || digits.size() < 4 || digits.size() > 15 || digits.front() == '0') return 1;
    header = "0091";
    header[1] = static_cast<char>('0' + 1 + (digits.size() + 1) / 2);
    for (size_t i = 0; i < digits.size(); i += 2) {
        header += i + 1 < digits.size() ? digits[i + 1] : 'F';
        header += digits[i];
    }
    return 1;
}

bool looksLikeUrc(std::string_view l) {
    return l == "RING" || l == "NO CARRIER" || l == "BUSY" || l == "NO ANSWER" || startsWith(l, "VOICE CALL") ||
           startsWith(l, "+");
}

// A76XX AT manual V2.04 §4.2.10. This is the serving radio technology,
// not a statement about packet data availability or the voice bearer.
const char* accessName(int32_t mode) {
    static constexpr const char* names[] = {"", "GSM", "GPRS", "EDGE", "3G", "3G", "3G", "3G", "LTE"};
    return mode >= 0 && mode <= 8 ? names[mode] : "";
}

std::string callerNumber(const char* number, int32_t type) {
    std::string n = displayNumber(number);
    if (n.find_first_of("*#") != std::string::npos) return {};
    if (!n.empty() && type == 145 && n.front() != '+') n.insert(0, 1, '+');
    return n.size() <= kLimitDialLength ? n : std::string{};
}

}

Modem::Modem(const ModemDeps& deps, const ModemConfig& cfg) : d_(deps), cfg_(cfg), concat_(cfg.concat), cb_(cfg.cb) {
    // Managed profiles on the MAX must never rely on RI to wake a sleeping
    // UART. Clamp even a mismatched caller configuration to continuous RX.
    if (cfg_.managed_standby) {
        cfg_.allow_sleep = false;
        cfg_.probe_after_sleep = false;
        if (!cfg_.idle_clcc_ms || cfg_.idle_clcc_ms > 3000) cfg_.idle_clcc_ms = 3000;
    }
}

#include "ModemPdp.inc"

Modem::Command Modem::make(Cmd k) const {
    Command c;
    c.kind = k;
    c.timeout_ms = 9000;
    switch (k) {
        case Cmd::MarkSimCheck: case Cmd::MarkInitDone: case Cmd::MarkSweep: case Cmd::MarkMuxReady: c.timeout_ms = 0; break;
        case Cmd::Probe: c.text = "AT"; c.timeout_ms = cfg_.probe_timeout_ms; break;
        case Cmd::EchoOff: c.text = "ATE0"; c.timeout_ms = 3000; break;
        case Cmd::Cmee: c.text = "AT+CMEE=1"; break;
        case Cmd::Cgmm: c.text = "AT+CGMM"; c.prefix = "+CGMM:"; c.bare = true; break;
        case Cmd::Catr: c.text = mux_active_ ? "AT+CATR=4" : "AT+CATR=1"; break;
        case Cmd::Cgmr: c.text = "AT+CGMR"; c.prefix = "+CGMR:"; c.bare = true; break;
        // Only the revision line is admitted. Never store SIMCOMATI / ATI
        // output as a whole (both commands may also return the IMEI).
        case Cmd::RevisionDetail: c.text = "AT+SIMCOMATI"; c.prefix = "Revision:"; c.timeout_ms = 2500; break;
        case Cmd::AtiRevision: c.text = "ATI"; c.prefix = "Revision:"; c.timeout_ms = 2500; break;
        case Cmd::ImsProfile: c.text = "AT*IMSREAD"; c.prefix = "IMS VERSION:"; c.timeout_ms = 3000; break;
        case Cmd::ImsReport: c.text = "AT+CIREG=2"; c.timeout_ms = 2500; break;
        case Cmd::ImsEnable: c.text = "AT*IMSCFG=\"switch\",on"; break;
        case Cmd::NumericFormat: c.text = "AT+COPS=3,2"; c.timeout_ms = 3000; break;
        case Cmd::NumericQuery: c.text = "AT+COPS?"; c.prefix = "+COPS:"; c.timeout_ms = 3000; break;
        case Cmd::SmsPathRead: case Cmd::SmsPathVerify: c.text = "AT+CGSMS?"; c.prefix = "+CGSMS:"; break;
        case Cmd::SmsPathTest: c.text = "AT+CGSMS=?"; c.prefix = "+CGSMS:"; break;
        case Cmd::SmsPathSet: break;
        case Cmd::ImsVerify:
        case Cmd::ImsConfig: c.text = "AT*IMSRCFG=\"switch\""; c.prefix = "*IMSRCFG:"; c.timeout_ms = 2500; break;
        case Cmd::Pdp: break; // pdpNext() supplies the command and prefix.
        case Cmd::DialIms:
        case Cmd::ImsReg: c.text = "AT+CIREG?"; c.prefix = "+CIREG:"; c.timeout_ms = 2500; break;
        case Cmd::ImsNetwork: c.text = "AT+CIREP?"; c.prefix = "+CIREP:"; c.timeout_ms = 1500; break;
        case Cmd::ImsAvailable: c.text = "AT+CAVIMS?"; c.prefix = "+CAVIMS:"; c.timeout_ms = 1500; break;
        case Cmd::EpsMode: c.text = "AT+CEMODE?"; c.prefix = "+CEMODE:"; c.timeout_ms = 1500; break;
        case Cmd::SmsReadyCheck:
        case Cmd::CpinQuery: c.text = "AT+CPIN?"; c.prefix = "+CPIN:"; break;
        case Cmd::SimAttempts: c.text="AT+SPIC"; c.prefix="+SPIC:"; break;
        case Cmd::SimProvider: c.text="AT+CSPN?"; c.prefix="+CSPN:"; break;
        case Cmd::SimUnlock: break;
        case Cmd::Ussd: break;
        case Cmd::UssdCancel: c.text="AT+CUSD=2"; break;
        case Cmd::Ccid: c.text = "AT+CICCID"; c.prefix = "+ICCID:"; break;
        case Cmd::Cimi: c.text = "AT+CIMI"; c.bare = true; break;
        case Cmd::SmsModeCheck:
        case Cmd::CmgfQuery: c.text = "AT+CMGF?"; c.prefix = "+CMGF:"; break;
        case Cmd::CmgfSet: c.text = "AT+CMGF=0"; break;
        case Cmd::CscaQuery: c.text = "AT+CSCA?"; c.prefix = "+CSCA:"; break;
        case Cmd::CnmiQuery: c.text = "AT+CNMI?"; c.prefix = "+CNMI:"; break;

        case Cmd::CnmiSet: c.text = "AT+CNMI=2,1,2,0,0"; break;
        case Cmd::ClipQuery: c.text = "AT+CLIP?"; c.prefix = "+CLIP:"; break;
        case Cmd::ClipSet: c.text = "AT+CLIP=1"; break;
        case Cmd::CtzuQuery: c.text = "AT+CTZU?"; c.prefix = "+CTZU:"; break;
        case Cmd::CtzuSet: c.text = "AT+CTZU=1"; break;
        case Cmd::CscbQuery: c.text = "AT+CSCB?"; c.prefix = "+CSCB:"; break;
        case Cmd::Ctzr: c.text = "AT+CTZR=1"; break;
        case Cmd::Csdvc: c.text = "AT+CSDVC=3"; break;
        case Cmd::Cfgri: c.text = "AT+CFGRI=1"; break;

        case Cmd::Curcd: c.text = "AT+CURCD=100,1"; break;
        case Cmd::Csclk: c.text = cfg_.allow_sleep ? "AT+CSCLK=1" : "AT+CSCLK=0"; break;
        case Cmd::HealthProbe: c.text = "AT"; c.timeout_ms = 1200; break;
        case Cmd::AutoNetwork: c.text = "AT+CNMP=2"; c.timeout_ms = 12000; break;
        case Cmd::RadioMode: c.text = "AT+CNMP?"; c.prefix = "+CNMP:"; break;
        case Cmd::AccessTech: c.text = "AT+CNSMOD?"; c.prefix = "+CNSMOD:"; break;
        case Cmd::AccessReport: c.text = "AT+CNSMOD=1"; c.timeout_ms = 1500; break;
        case Cmd::FdnRead: c.text = "AT+CLCK=\"FD\",2"; c.prefix = "+CLCK:"; break;
        case Cmd::SmsServices: c.text = "AT+CSMS?"; c.prefix = "+CSMS:"; break;
        case Cmd::SmsBearer: c.text = "AT+CGSMS?"; c.prefix = "+CGSMS:"; break;
        case Cmd::Supply: c.text = "AT+CBC"; c.prefix = "+CBC:"; break;
        case Cmd::CregSet: c.text = "AT+CREG=1"; break;
        case Cmd::CeregSet: c.text = "AT+CEREG=1"; break;
        case Cmd::CpmsQuery: c.text = "AT+CPMS?"; c.prefix = "+CPMS:"; break;
        case Cmd::ClvlRange: c.text = "AT+CLVL=?"; c.prefix = "+CLVL:"; break;
        case Cmd::CregQuery: c.text = "AT+CREG?"; c.prefix = "+CREG:"; break;
        case Cmd::CeregQuery: c.text = "AT+CEREG?"; c.prefix = "+CEREG:"; break;
        case Cmd::CopsFormat: c.text = "AT+COPS=3,0"; c.timeout_ms = 60000; break;
        case Cmd::CopsQuery: c.text = "AT+COPS?"; c.prefix = "+COPS:"; c.timeout_ms = 60000; break;
        case Cmd::Csq: c.text = "AT+CSQ"; c.prefix = "+CSQ:"; break;
        case Cmd::Cpsi: c.text = "AT+CPSI?"; c.prefix = "+CPSI:"; c.timeout_ms = 1500; break;
        case Cmd::ApnInfo: c.text = "AT+CGDCONT?"; c.prefix = "+CGDCONT:"; c.timeout_ms = 2500; break;
        case Cmd::Cclk: c.text = "AT+CCLK?"; c.prefix = "+CCLK:"; break;
        case Cmd::Cmgl: c.text = "AT+CMGL=4"; break;
        case Cmd::Cmgr: break;
        case Cmd::Cmgd: break;
        case Cmd::Cmgs: c.timeout_ms = 40000; c.prefix = "+CMGS:"; break;
        case Cmd::Dial: c.timeout_ms = cfg_.dial_timeout_ms; break;
        case Cmd::Answer: c.text = "ATA"; c.timeout_ms = cfg_.answer_timeout_ms; break;
        case Cmd::Hangup: c.text = "AT+CHUP"; break;
        case Cmd::Vts: break;
        case Cmd::Audio: case Cmd::Cmut: break;
        case Cmd::Clvl: break;
        case Cmd::Clcc: c.text = "AT+CLCC"; c.prefix = "+CLCC:"; break;
        case Cmd::AutoAnswerOff: c.text = "ATS0=000"; break;
        case Cmd::ClccReport: c.text = "AT+CLCC=1"; break;
        case Cmd::Ceer: c.text = "AT+CEER"; c.prefix = "+CEER:"; break;
        case Cmd::OutGainRange: c.text = "AT+COUTGAIN=?"; c.prefix = "+COUTGAIN:"; break;
        case Cmd::VolumeRead:
            c.text = use_outgain_ ? "AT+COUTGAIN?" : "AT+CLVL?";
            c.prefix = use_outgain_ ? "+COUTGAIN:" : "+CLVL:";
            break;
        case Cmd::WakeProbe: c.text = "AT"; c.timeout_ms = cfg_.probe_timeout_ms; break;
        case Cmd::Cpof: c.text = "AT+CPOF"; break;
        case Cmd::CmuxEnable: c.text = "AT+CMUX=0"; break;
    }
    return c;
}

bool Modem::push(Command c, bool front) {

    if (state_ == ModemState::Off || (state_ == ModemState::Error && !simError())) return false;
    // Reserve room for one call setup and one release even during a full SMS sweep.
    const bool urgent = c.kind == Cmd::DialIms || c.kind == Cmd::Hangup || c.kind == Cmd::Answer || c.kind == Cmd::Dial;
    // An in-flight RF transition always needs its matching return online.
    if (!(c.kind == Cmd::Pdp && pdp_.cycling) && queue_.size() >= cfg_.queue_capacity + (urgent ? 2 : 0)) {
        warn(Warning::QueueFull, static_cast<int32_t>(c.kind));
        return false;
    }
    if (front) queue_.push_front(std::move(c));
    else queue_.push_back(std::move(c));
    return true;
}

bool Modem::queued(Cmd k) const {
    // endCall() leaves the previous call's command pending to drain its
    // final result. It still owns the UART, but cannot duplicate a request
    // for the new call. Always check the queue for a second button press.
    if (pending_.active && pending_.cmd.kind == k &&
        !(pending_.cancelled && (k == Cmd::Answer || k == Cmd::Hangup))) return true;
    return std::any_of(queue_.begin(), queue_.end(), [k](const Command& c) { return c.kind == k; });
}

bool Modem::deferDuringCall(const Command& c) {
    switch (c.kind) {
        case Cmd::Cmgl: // A background SIM listing can wait until the voice leg ends.
        case Cmd::CopsFormat: case Cmd::CopsQuery: case Cmd::NumericFormat: case Cmd::NumericQuery:
        case Cmd::ImsReg: case Cmd::ImsConfig: case Cmd::ImsProfile: case Cmd::ImsReport:
        case Cmd::ImsNetwork: case Cmd::ImsAvailable: case Cmd::EpsMode:
        case Cmd::RadioMode: case Cmd::AccessTech: case Cmd::Supply: case Cmd::Cpsi: case Cmd::ApnInfo:
        case Cmd::AccessReport:
        case Cmd::CregQuery: case Cmd::CeregQuery: case Cmd::Csq: case Cmd::Cclk:
        case Cmd::RevisionDetail: case Cmd::AtiRevision: case Cmd::SimProvider:
        case Cmd::FdnRead: case Cmd::SmsServices: case Cmd::SmsBearer:
            return true;
        default: return false;
    }
}

void Modem::pump() {
    // Drain every indication in the current UART buffer before transmitting
    // the next command. A RING or detach can follow a final on the same read.
    if (reading_uart_) return;
    // Optional reads run one at a time behind calls, messages and SIM work.
    // An unsupported command must never cause a change to the radio profile.
    if (operator_refresh_ && state_ == ModemState::Idle && registered_ &&
        !powering_off_ && !reading_uart_ && !supply_alarm_ &&
        !pending_.active && queue_.empty() && !pdp_.busy && !hold_awake_)
        readOperator();
    const bool optional = state_ == ModemState::Idle && registered_ && !powering_off_ &&
                          !supply_alarm_ && !pending_.active && queue_.empty() && !pdp_.busy && !hold_awake_;
    if (access_report_due_ && optional) {
        if (push(make(Cmd::AccessReport))) access_report_due_ = false;
    } else if (cell_refresh_ && optional) {
        if (push(make(Cmd::Cpsi))) cell_refresh_ = false;
    } else if (voice_reads_left_ && optional) {
        const auto k = voice_reads_left_ == 3 ? Cmd::ImsNetwork :
                       voice_reads_left_ == 2 ? Cmd::ImsAvailable : Cmd::EpsMode;
        if (push(make(k))) --voice_reads_left_;
    }
    while (!draining_power_ && !pending_.active && !queue_.empty()) {
        // A diagnostic refresh may already have filled the queue when a
        // call arrives. Keep CLCC and call controls runnable in FIFO order.
        if (inCall() && deferDuringCall(queue_.front())) {
            const auto next = std::find_if_not(queue_.begin(), queue_.end(), deferDuringCall);
            if (next == queue_.end()) return;
            std::rotate(queue_.begin(), next, next + 1);
        }
        Command& head = queue_.front();
        if (head.kind == Cmd::Cmgs && !registered_) {
            cancelSms(SmsStop::NetworkLost);
            continue;
        }
        // The SIM can stay busy briefly after startup. Do not block RX or
        // urgent operations, which are inserted ahead of this queued probe.
        if (head.kind == Cmd::SmsReadyCheck) {
            if (state_ != ModemState::Idle || !registered_) {
                auto check = std::move(head);
                queue_.pop_front();
                rejectSms(check, -4, 0, false, "CMGS: interrupted during SIM busy");
                continue;
            }
            if (!due(sms_ready_at_)) return;
        }
        if (head.text.empty()) {
            const Cmd k = head.kind;
            queue_.pop_front();
            switch (k) {
                case Cmd::MarkSimCheck: simCheck(); break;
                case Cmd::MarkInitDone: initDone(); break;
                case Cmd::MarkSweep: startSweep(); break;
                case Cmd::MarkMuxReady:
                    mux_ready_ = mux_active_;
                    if (mux_ready_) requestSmsRescan();
                    break;
                default: break;
            }
            continue;
        }

        if (dtr_high_) {
            d_.uart.setDtr(false);
            dtr_high_ = false;
            waking_ = true;
            wake_at_ = now_ + cfg_.dtr_wake_ms;
            return;
        }
        if (waking_) {
            if (!due(wake_at_)) return;
            waking_ = false;
            if (cfg_.probe_after_sleep) {
                // Only a harmless AT may be retried if the first byte was lost on wake.
                send(make(Cmd::WakeProbe));
                return;
            }
        }
        Command c = std::move(head);
        queue_.pop_front();
        send(std::move(c));
    }
}

void Modem::send(Command c) {
    if (c.kind == Cmd::Pdp) {
        const auto op = PdpOp(c.arg);
        if (pdp_.repair && !pdp_.cycling && (!registered_ || cereg_ != 1 || ims_registered_ != 0 ||
            ri_scan_pending_ || queued(Cmd::Cmgr) || queued(Cmd::Cmgd) || queued(Cmd::Cmgl))) {
            pdpInterrupt();
            return;
        }
        if (!pdp_.cycling && (supply_alarm_ || inCall() || hold_awake_ || queued(Cmd::Cmgs))) {
            pdpInterrupt();
            return;
        }
        if (op == PdpOp::Write) diagnostic(15, "");
        if (op == PdpOp::Minimum) {
            // Commit only at transmission. A RING following the CLCC final
            // in the same UART read must still be able to cancel CFUN.
            pdp_.cycling = true;
            diagnostic(13, "RESTART");
            clearVoiceDiagnostics();
            ims_registered_ = ims_caps_ = -1;
            ims_reads_left_ = 0;
            voiceStatus();
            setState(ModemState::Booting);
            boot_ = BootPhase::Init;
            creg_ = cereg_ = 4;
            onRegistration();
        }
    }
    if (c.kind == Cmd::Dial && cfg_.auto_pdp && a7682e_ && !isEmergencyNumber(call_.number)) {
        const bool eps = cereg_ == 1 || cereg_ == 5;
        const bool cs = creg_ == 1 || creg_ == 5 || creg_ == 9 || creg_ == 10;
        if (state_ != ModemState::Outgoing || call_.local_hangup || call_.setup_sent) return;
        if (eps && !call_.ims_checked) {
            // A request queued on GSM may have moved to LTE while waiting.
            if (!push(make(Cmd::DialIms), true)) endCall(CallEndReason::Failed);
            return;
        }
        const bool fallback = eps && !imsVoicePossible();
        if (!registered_ || (!eps && !cs) || (fallback &&
            (!cs || radio_mode_ == "LTE only" || dial_reboot_))) {
            call_.cause = !registered_ ? "no service" : !eps ? "SMS only" :
                          ims_registered_ == 1 ? "IMS without voice" : "IMS not ready";
            endCall(CallEndReason::Failed);
            return;
        }
        // A later EPS detach can also set confirm_via_clcc on an IMS call.
        // Preserve the actual decision at ATD, excluding unknown IMS status.
        call_.fallback_at_dial = fallback && ims_registered_ >= 0;
        call_.confirm_via_clcc = fallback;
    }
    if (c.kind == Cmd::Dial || c.kind == Cmd::Answer) {
        call_.setup_sent = true;
        call_.since = now_;
        call_.absent = 0;
        diagnostic(2, c.kind == Cmd::Dial ? "ATD TX" : "ATA TX");
        // Select the modem just before ATD/ATA so early ringback and
        // progress announcements are audible even before a final result.
        // Leave the local ringtone on the codec until the user answers.
        callAudio(true);
    }
    pending_ = Pending{};
    pending_.active = true;
    std::string line = c.text;
    line += '\r';
    if (cfg_.at_trace && d_.log) {
        // Never log a phone number, DTMF digit, SIM credential, USSD request or PDU.
        d_.log->log("[modem-at] > command", std::to_string(int(c.kind)).c_str());
    }
    if (c.kind == Cmd::Cmgs) {
        diagnostic(1, "CMGS " + std::to_string(c.part) + "/" + std::to_string(c.parts) +
                      (c.arg == 304 ? " alt: wait prompt" : c.arg == 305 ? " PDU: wait prompt" : ": wait prompt"));
        pending_.awaiting_prompt = true;
        reader_.expectPrompt(true);
        pending_.deadline = now_ + cfg_.prompt_timeout_ms;
    } else {
        pending_.deadline = now_ + c.timeout_ms;
    }
    if (c.kind == Cmd::Pdp || c.kind == Cmd::ApnInfo) c.client = reader_.droppedLines();
    if (!idle_recovery_ && c.kind != Cmd::HealthProbe) {
        // A PPP connection can outlive a dead modem. Only an unconfirmed
        // outgoing fallback can qualify on a fully established multiplexer.
        const bool watchMux = mux_active_ && mux_ready_ && state_ == ModemState::Outgoing;
        idle_watch_ = c.kind == Cmd::Clcc && canWatchClccLoss() &&
                      !consecutive_timeouts_ && !pdp_.busy &&
                      (watchMux || (!mux_active_ && !hold_awake_)) &&
                      !supply_alarm_ && a7682e_ && cfg_.recovery_pulse_ms &&
                      cfg_.max_consecutive_timeouts >= 3;
        idle_silent_ = idle_watch_ && cfg_.max_consecutive_timeouts == 3 &&
                       (!early_retry_used_ || uint32_t(now_ - last_early_retry_) >= 300000u);
        if (idle_silent_ && watchMux) mux_watch_epoch_ = d_.uart.muxRxEpoch();
    }
    pending_.cmd = std::move(c);
    last_activity_ = now_;
    d_.uart.write(reinterpret_cast<const uint8_t*>(line.data()), line.size());
}

void Modem::finish(const Result& r) {
    Pending p = std::move(pending_);
    pending_ = Pending{};
    reader_.expectPrompt(false);
    last_activity_ = now_;
    if (r.final != at::Final::None) consecutive_timeouts_ = 0;
    handle(p.cmd, r, p);
    // Let tick decide whether the timeout budget is exhausted before another
    // command (potentially an SMS or a dial request) leaves the queue.
    if (r.final != at::Final::None) pump();
}

void Modem::start() {
    now_ = d_.clock.nowMs();
    if (state_ != ModemState::Off && state_ != ModemState::Error) return;
    ipcp_refused_ = false;
    if (rail_cut_ && railOffRemaining()) {
        // A second request shares the original deadline. powerOff() cancels
        // the queued start without forgetting the time of the last cut.
        boot_ = BootPhase::RestartWait;
        setState(ModemState::Off);
        return;
    }
    rail_cut_ = false;
    pulse_ms_ = live_rail_retry_ && error_ == ErrorReason::Unresponsive && !supply_alarm_
                    ? cfg_.recovery_pulse_ms : cfg_.pwrkey_pulse_ms;
    live_rail_retry_ = false;
    queue_.clear();
    pending_ = Pending{};
    reader_.reset();
    concat_ = ConcatAssembler(cfg_.concat);
    cb_ = CbAssembler(cfg_.cb);
    cbm_expect_ = -1;
    reads_.clear();
    deletes_.clear();
    ri_scan_pending_ = ri_scan_sent_ = false;
    sweep_failures_ = 0;
    registered_ = false;
    creg_ = cereg_ = 4;
    reported_creg_ = reported_cereg_ = -1;
    ims_config_ = ims_registered_ = -1;
    ims_supported_ = -1;
    access_report_due_ = cell_refresh_ = false;
    operator_refresh_ = false;
    revision_.clear();
    audioRevision_=false;
    extended_revision_ = a7682e_ = false;
    ims_caps_ = -1;
    digest_valid_ = false;
    ri_enabled_ = urc_delay_ = urc_route_ok_ = false;
    next_idle_clcc_ = now_ + idleCallInterval();
    ims_reads_left_ = 0;
    supply_alarm_ = pdp_radio_error_ = false;
    at_ready_seen_ = false;
    sms_path_tried_ = false;
    sms_selected_ = sms_original_ = -1;
    radio_mode_ = radio_tech_ = fdn_ = sms_mo_ = sms_bearer_ = supply_ = "?";
    mux_active_ = mux_ready_ = false;
    consecutive_timeouts_ = 0;
    sim_retries_ = 0;
    sim_failure_retries_ = 0;
    cpin_retry_ = false;
    powering_off_ = false;
    nosim_before_call_ = false;
    error_before_call_ = ErrorReason::None;
    csclk_ok_ = false;
    clvl_known_ = false;
    use_outgain_ = false;
    cpms_known_ = false;
    smsc_hex_.clear();
    iccid_.clear();
    imsi_.clear();
    call_ = Call{};

    d_.board.setPowerKey(false);
    d_.board.setPowerRail(true);
    d_.uart.setDtr(false);
    dtr_high_ = false;
    waking_ = false;
    boot_ = BootPhase::RailSettle;
    boot_rx_seen_ = false;
    boot_t_ = boot_start_ = d_.clock.nowMs();
    last_activity_ = now_;
    setState(ModemState::Booting);
    log("power on");
}

bool Modem::requestMux() {
    now_ = d_.clock.nowMs();
    if (mux_disabled_ || mux_active_ || state_ != ModemState::Idle || powering_off_ ||
        pending_.active || !queue_.empty() || cfg_.queue_capacity < 16) return false;
    if (!push(make(Cmd::CmuxEnable))) return false;
    pump();
    return true;
}

bool Modem::muxPending() const {
    return queued(Cmd::CmuxEnable) || queued(Cmd::MarkMuxReady);
}

void Modem::disableMuxAndRestart() {
    cfg_.cmux = false;
    mux_disabled_ = true;
    if (state_ != ModemState::Off && !powering_off_ && !inCall()) restart();
}

void Modem::diagnostic(uint32_t id, const std::string& value, int32_t first, int32_t second) {
    ModemEvent e;
    e.type = ModemEvent::Type::Diagnostics;
    e.id = id;
    e.text = value;
    e.value = first;
    e.value2 = second;
    emit(std::move(e));
}

// A new startup banner invalidates all transactions. The module already
// rebooted, so do not cut power or resend a queued number or message.
void Modem::unexpectedBoot(bool at_ready) {
    if (state_ == ModemState::Booting || state_ == ModemState::Off || powering_off_) return;
    live_rail_retry_ = false;
    if (cfg_.auto_pdp && state_ == ModemState::Outgoing && call_.setup_sent &&
        !isEmergencyNumber(call_.number)) dial_reboot_ = true;
    pdpInterrupt();
    if (!supply_alarm_) diagnostic(0, at_ready ? "ATREADY / modem reboot" : "RDY / modem reboot");
    at_ready_seen_ = at_ready;
    clearVoiceDiagnostics();
    interruptedCall("modem reboot");
    if (pending_.active) pending_.awaiting_prompt = false;
    cancelSms();
    // A banner decoded on DLCI 1 proves framing is still in use. Probe on
    // that channel and rebuild the AT session without a second power cycle.
    mux_ready_ = false;
    boot_rx_seen_ = true;
    setState(ModemState::Booting);
    queue_.clear();
    pending_ = Pending{};
    reader_.reset();
    reads_.clear();
    deletes_.clear();
    cbm_expect_ = -1;
    cb_ = CbAssembler(cfg_.cb);
    call_ = Call{};
    iccid_.clear();
    imsi_.clear();
    ims_registered_ = ims_config_ = reported_creg_ = reported_cereg_ = -1;
    ims_supported_ = -1;
    access_report_due_ = cell_refresh_ = false;
    ims_reads_left_ = 0;
    revision_.clear();
    audioRevision_=false;
    extended_revision_ = a7682e_ = false;
    ims_caps_ = -1;
    sms_path_tried_ = false;
    sms_selected_ = sms_original_ = -1;
    radio_mode_ = radio_tech_ = fdn_ = sms_mo_ = sms_bearer_ = supply_ = "?";
    creg_ = cereg_ = 4;
    registered_ = digest_valid_ = cpms_known_ = csclk_ok_ = cpin_retry_ = false;
    ri_enabled_ = urc_delay_ = urc_route_ok_ = clvl_known_ = use_outgain_ = false;
    sim_retries_ = sim_failure_retries_ = consecutive_timeouts_ = 0;
    d_.uart.setDtr(false);
    dtr_high_ = waking_ = false;
    boot_ = BootPhase::Poll;
    boot_start_ = now_;
    next_probe_ = now_ + 300;
}

void Modem::healthCheck(bool registrationPoll) {
    // Network errors, missing call list replies and temporary registration
    // loss are not evidence of a dead UART. Only retry a harmless AT probe.
    d_.uart.setDtr(false);
    dtr_high_ = waking_ = false;
    auto probe = make(Cmd::HealthProbe);
    probe.arg = registrationPoll;
    send(std::move(probe));
}

uint32_t Modem::railOffRemaining() const {
    const uint32_t elapsed = now_ - boot_t_;
    return elapsed < cfg_.restart_off_ms ? cfg_.restart_off_ms - elapsed : 0u;
}

void Modem::hardOff() {
    live_rail_retry_ = false;
    pdpInterrupt();
    clearVoiceDiagnostics();
    draining_power_ = false;
    if (inCall()) endCall(CallEndReason::LocalHangup);
    mux_ready_ = mux_active_ = false;
    cpin_retry_ = false;
    cancelSms();
    if (call_.audio) callAudio(false);
    queue_.clear();
    pending_ = Pending{};
    reader_.reset();
    d_.board.setPowerKey(false);
    d_.board.setPowerRail(false);
    if (cfg_.guard_manual_restart && !rail_cut_) {
        // Time from completion of the board operation, including I2C latency.
        // Keep this phase timestamp until the rail is enabled again.
        boot_t_ = d_.clock.nowMs();
        rail_cut_ = true;
    }
    d_.uart.setDtr(false);
    dtr_high_ = false;
    waking_ = false;
    boot_ = BootPhase::None;
    powering_off_ = false;
    registered_ = false;
    call_ = Call{};
}

void Modem::powerOff() {
    now_ = d_.clock.nowMs();
    if (state_ == ModemState::Off) {
        boot_ = BootPhase::None;
        return;
    }
    if (powering_off_) return;

    const bool responsive = state_ != ModemState::Booting && (state_ != ModemState::Error || simError());
    if (!responsive) {
        hardOff();
        setState(ModemState::Off);
        return;
    }

    cancelSms(SmsStop::PowerOff);
    queue_.clear();
    powering_off_ = true;
    push(make(Cmd::Cpof), true);
    pump();
}

void Modem::restart() {
    now_ = d_.clock.nowMs();
    if (rail_cut_) {
        start();
        return;
    }
    hardOff();
    setState(ModemState::Off);
    boot_ = BootPhase::RestartWait;
    if (!rail_cut_) boot_t_ = d_.clock.nowMs();
    log("restart");
}

void Modem::fail(ErrorReason e) {
    pdpInterrupt();
    clearVoiceDiagnostics();
    interruptedCall(e == ErrorReason::Unresponsive ? "UART lost" : "modem error");
    cancelSms();
    registered_=false;
    queue_.clear();
    if (call_.audio) callAudio(false);
    call_ = Call{};
    nosim_before_call_ = false;
    error_before_call_ = ErrorReason::None;
    setState(ModemState::Error, e);
}

bool Modem::simError() const {
    return state_ == ModemState::Error && (error_ == ErrorReason::SimPinRequired ||
                                           error_ == ErrorReason::SimPukRequired || error_ == ErrorReason::SimFailure);
}

bool Modem::recoverable() const {
    return state_ == ModemState::Error && (error_ == ErrorReason::BootTimeout || error_ == ErrorReason::InitFailed ||
                                           error_ == ErrorReason::Unresponsive);
}

void Modem::onBytes(const uint8_t* data, size_t len) {
    now_ = d_.clock.nowMs();
    if (state_ == ModemState::Off || draining_power_) return;
    // A partial line can already be the beginning of RING. A zero from a
    // released level shifter is not proof of life.
    if (len && (idle_silent_ || (state_ == ModemState::Booting && !boot_rx_seen_)) &&
        std::any_of(data, data + len, [](uint8_t b) { return b != 0; })) {
        idle_silent_ = false;
        if (state_ == ModemState::Booting) boot_rx_seen_ = true;
    }
    reading_uart_ = true;
    if(audio_&&pending_.active&&pending_.cmd.kind==Cmd::Audio&&(audio_->op==NativeAudio::Read||audio_->op==NativeAudio::FileRead)){
        // Binary payloads may contain CR, LF, NUL, OK and arbitrary URC text.
        for(size_t i=0;i<len;i++){
            if(audioLF_){audioLF_=false;if(data[i]=='\n')continue;audioBad_=true;}
            if(audioLeft_){
                if(audio_->used<audio_->want)audio_->bytes[audio_->used++]=data[i];
                else audioBad_=true;
                --audioLeft_;
            }else reader_.push(data+i,1,*this);
        }
    }else reader_.push(data, len, *this);
    reading_uart_ = false;
    // The warm AT result can share a single UART read with RING. Do not
    // enter SIM initialization until any following MT indication has won.
    if (idle_probe_ok_) {
        idle_probe_ok_ = false;
        if (idle_recovery_ && state_ == ModemState::Booting) beginInit();
    }
    pump();
}

void Modem::onRingIndicator() {
    now_ = d_.clock.nowMs();
    if (pdp_.repair && !pdp_.cycling) pdpInterrupt();
    last_activity_ = now_;
    if (static_cast<uint32_t>(now_ - ri_window_start_) >= cfg_.ri_window_ms) {
        ri_window_start_ = now_;
        ri_count_ = 0;
    }
    if (++ri_count_ == cfg_.ri_storm_threshold) warn(Warning::RiStorm, ri_count_);
    // Let RING, CLCC or CMTI explain the edge first. A burst of unexplained
    // edges gets one bounded fallback, without postponing the first read.
    if (!powering_off_ && state_ == ModemState::Idle && !ri_scan_pending_ &&
        ri_count_ <= cfg_.ri_storm_threshold && !queued(Cmd::Cmgl)) {
        const uint32_t elapsed = now_ - last_ri_scan_;
        const uint32_t delay = ri_scan_sent_ && elapsed < kRiRescanIntervalMs
            ? std::max(kSmsRescanDelayMs, kRiRescanIntervalMs - elapsed) : kSmsRescanDelayMs;
        ri_scan_at_ = now_ + delay;
        ri_scan_pending_ = true;
    }
    // RI can also mean SMS or another URC. Wake the UART promptly and obtain
    // a real call list instead of guessing that a call is ringing.
    if (!powering_off_ && (state_ == ModemState::Idle || state_ == ModemState::Registering) &&
        !queued(Cmd::Clcc) && (dtr_high_ || ri_count_ <= cfg_.ri_storm_threshold)) {
        if (push(make(Cmd::Clcc), true)) pump();
    }
}

bool Modem::due(uint32_t at) const { return static_cast<int32_t>(now_ - at) >= 0; }

bool Modem::canWatchClccLoss() const {
    if (state_ == ModemState::Idle) return registered_;
    // EPS may already have disappeared while the MAX is switching to GSM.
    // Restrict the extra case to a submitted, still unconfirmed CSFB dial.
    // A missing ATD final already used one timeout and cannot arm this path.
    return cfg_.auto_pdp && state_ == ModemState::Outgoing &&
           call_.phase == CallPhase::Dialing && call_.setup_sent &&
           call_.ims_checked && call_.fallback_at_dial &&
           !call_.local_hangup && !call_.active_seen && !isEmergencyNumber(call_.number);
}

uint32_t Modem::retryAt() const {
    // An established DLCI may still have a nominal PPP hold. Any incoming
    // transport traffic, even an undecodable fragment, vetoes an early exit.
    const bool idleLost = idle_recovery_ && idle_silent_ &&
        (mux_active_ ? mux_ready_ && d_.uart.muxRxEpoch() == mux_watch_epoch_ : !hold_awake_);
    if (((registration_retry_ && !mux_active_) || idleLost) && live_rail_retry_ && !supply_alarm_ &&
        !powering_off_ && error_backoff_ms_ > cfg_.reg_poll_ms &&
        (!early_retry_used_ || uint32_t(now_ - last_early_retry_) >= 300000u))
        return error_retry_at_ - error_backoff_ms_ + cfg_.reg_poll_ms;
    return error_retry_at_;
}

void Modem::tick() {
    now_ = d_.clock.nowMs();
    if (draining_power_) {
        if (due(power_cut_at_)) {
            hardOff();
            setState(ModemState::Off);
        }
        return;
    }
    // The operation that triggered wakeup may have been cancelled.
    if (waking_ && queue_.empty() && due(wake_at_)) waking_ = false;

    if (recoverable() && due(retryAt())) {
        if (idle_recovery_ && !due(error_retry_at_) && !d_.board.maySenseModem()) {
            idle_silent_ = false;
            return;
        }
        if (mux_active_ && idle_recovery_ && !due(error_retry_at_)) {
            // Confirm once more after the grace period. Return to the RX
            // loop before detaching, so a late frame can cancel the retry.
            if (!mux_release_checked_) {
                mux_release_checked_ = d_.board.modemInputsReleased();
                if (!mux_release_checked_) idle_silent_ = false;
                return;
            }
            if (!d_.uart.leaveMuxAfterLoss()) {
                idle_silent_ = false;
                return;
            }
            mux_active_ = mux_ready_ = hold_awake_ = false;
        }
        if (live_rail_retry_ && !supply_alarm_ && !mux_active_ && !powering_off_) {
            if (!due(error_retry_at_)) {
                early_retry_used_ = true;
                last_early_retry_ = now_;
            }
            // fail() already retired the old call and SMS. Keep EN asserted,
            // probe in plain AT mode, and pulse once only if there is silence.
            // start() consumes this retry. A failed boot uses normal backoff.
            const bool watch = idle_recovery_ && !due(error_retry_at_);
            diagnostic(0, watch ? "CLCC / RI RX released / warm probe" :
                       error_ == ErrorReason::Unresponsive ? "UART lost / warm probe" : "CMGF / warm probe");
            start();
            idle_silent_ = idle_recovery_ = watch;
            return;
        }
        log("retry after error");
        restart();
        return;
    }

    switch (boot_) {
        case BootPhase::RestartWait:
            if (rail_cut_ ? !railOffRemaining() : due(boot_t_ + cfg_.restart_off_ms)) {
                boot_ = BootPhase::None;
                start();
            }
            return;
        case BootPhase::RailSettle:
            if (due(boot_t_ + cfg_.rail_settle_ms)) {
                boot_ = BootPhase::FirstProbe;
                Command c = make(Cmd::Probe);
                c.timeout_ms = cfg_.first_probe_timeout_ms;
                push(c);
            }
            break;
        case BootPhase::KeyRelease:
            if (due(boot_t_ + cfg_.pwrkey_release_ms)) {
                // A valid DLCI 1 frame proves the modem is already running,
                // even if it carried only a URC and the first OK was lost.
                if (d_.uart.retainedMux()) {
                    boot_ = BootPhase::Poll;
                    next_probe_ = now_;
                    return;
                }
                if (idle_recovery_) {
                    if (!idle_silent_ || supply_alarm_ || powering_off_ || hold_awake_ ||
                        mux_active_ || !d_.board.maySenseModem() ||
                        (!idle_key_checked_ && !d_.board.modemInputsReleased())) {
                        boot_ = BootPhase::Poll;
                        next_probe_ = now_;
                        return;
                    }
                    if (!idle_key_checked_) {
                        // Return through the normal RX path once. A byte
                        // arriving during the last sample can still veto.
                        idle_key_checked_ = true;
                        return;
                    }
                }
                idle_recovery_ = false;
                d_.board.setPowerKey(true);
                boot_ = BootPhase::KeyPulse;
                // XL9555 writes and readback can wait on the shared I2C bus.
                // Count the full low pulse from the end of the assertion.
                boot_t_ = d_.clock.nowMs();
            }
            break;
        case BootPhase::KeyPulse:
            if (due(boot_t_ + pulse_ms_)) {
                d_.board.setPowerKey(false);
                boot_ = BootPhase::Poll;
                next_probe_ = now_;
            }
            break;
        case BootPhase::Poll:
            if (due(boot_start_ + cfg_.boot_timeout_ms)) {
                // A cold MAX that stayed silent for the full boot window
                // has already waited 30 s. Allow one shorter wait after the
                // cut, preserving the electrical guard and normal backoff.
                const bool retrySoon = cfg_.guard_manual_restart && cfg_.recovery_pulse_ms &&
                    cfg_.boot_timeout_ms >= 30000u && !error_backoff_ms_ && !boot_rx_seen_ &&
                    !mux_active_ && !supply_alarm_ && !powering_off_ &&
                    (!early_retry_used_ || uint32_t(now_ - last_early_retry_) >= 300000u);
                hardOff();
                setState(ModemState::Error, ErrorReason::BootTimeout);
                const uint32_t firstWait = std::max<uint32_t>(3000, cfg_.restart_off_ms);
                if (retrySoon && error_backoff_ms_ > firstWait) {
                    early_retry_used_ = true;
                    last_early_retry_ = d_.clock.nowMs();
                    error_retry_at_ = last_early_retry_ + firstWait;
                }
                return;
            }
            if (!pending_.active && queue_.empty() && due(next_probe_)) push(make(Cmd::Probe));
            break;
        default:
            break;
    }

    if (pending_.active && due(pending_.deadline)) {
        if (pending_.awaiting_prompt) {
            pending_.cancelled = true;
            escapeSmsPrompt();
        } else {
            const Cmd k = pending_.cmd.kind;
            // Keep the entire CLCC deadline and the independent AT probes.
            // Observe both lines at each expiry, not just at the last one.
            if (idle_watch_ && (!canWatchClccLoss() || pdp_.busy ||
                (!mux_active_ && hold_awake_) || pending_.cancelled))
                idle_watch_ = idle_silent_ = false;
            if (idle_watch_ && idle_silent_ && (powering_off_ || supply_alarm_ ||
                (mux_active_ && (!mux_ready_ || d_.uart.muxRxEpoch() != mux_watch_epoch_)) ||
                (k != Cmd::Clcc && k != Cmd::HealthProbe) || !d_.board.modemInputsReleased()))
                idle_silent_ = false;
            const bool regPoll = state_ == ModemState::Registering && !pdp_.busy &&
                (k == Cmd::CregQuery || k == Cmd::CeregQuery ||
                 (k == Cmd::HealthProbe && pending_.cmd.arg != 0));
            if (k != Cmd::Probe && k != Cmd::Audio) {
                ++consecutive_timeouts_;
                warn(Warning::CommandTimeout, static_cast<int32_t>(k));
            }
            finish(Result{});
            if (draining_power_) return;
            // A silent MAX can leave RI asserted with no subsequent banner.
            // After a full CLCC or registration deadline, spend the remaining budget
            // on harmless AT probes. Don't send queued user traffic into it.
            const bool silentMux = mux_active_ && idle_watch_ && idle_silent_;
            if (a7682e_ && cfg_.recovery_pulse_ms && (!mux_active_ || silentMux) && !powering_off_ &&
                !supply_alarm_ && !pdp_.busy && !pending_.active &&
                (state_ == ModemState::Idle || state_ == ModemState::Registering || inCall()) &&
                (regPoll || k == Cmd::Clcc || k == Cmd::HealthProbe) &&
                consecutive_timeouts_ < cfg_.max_consecutive_timeouts) {
                healthCheck(regPoll);
                return;
            }
            if (!pdp_.cycling && consecutive_timeouts_ >= cfg_.max_consecutive_timeouts && state_ != ModemState::Error &&
                state_ != ModemState::Off) {
                log("modem unresponsive");
                if (powering_off_) {
                    hardOff();
                    setState(ModemState::Off);
                } else if (k == Cmd::HealthProbe || state_ == ModemState::Booting) {
                    live_rail_retry_ = cfg_.recovery_pulse_ms && a7682e_ &&
                                       k == Cmd::HealthProbe && (!mux_active_ || silentMux) && !supply_alarm_;
                    if (live_rail_retry_ && cfg_.auto_pdp && state_ == ModemState::Outgoing &&
                        call_.setup_sent && !call_.local_hangup && !isEmergencyNumber(call_.number)) {
                        // Apply the same per-SIM fallback guard as a modem reboot.
                        // An explicit new call over registered IMS remains possible.
                        dial_reboot_ = true;
                        diagnostic(11, call_.eps_lost ? "ATD / EPS lost / UART lost" : "ATD / UART lost");
                    }
                    if (!supply_alarm_) diagnostic(0, "UART / AT timeout");
                    // A fragment straddling this timeout vetoes early power
                    // recovery, but its completed line can still be a call.
                    const bool idleLost = idle_watch_ && live_rail_retry_ &&
                                          canWatchClccLoss() && !powering_off_;
                    const bool silent = idle_silent_;
                    fail(ErrorReason::Unresponsive);
                    idle_recovery_ = idleLost && error_backoff_ms_ == cfg_.error_retry_ms;
                    idle_silent_ = idle_recovery_ && silent;
                    registration_retry_ = regPoll && live_rail_retry_ &&
                                          error_backoff_ms_ == cfg_.error_retry_ms;
                } else {
                    healthCheck();
                }
                return;
            }
        }
    }

    if (powering_off_) {
        pump();
        return;
    }
    if (cpin_retry_ && due(cpin_retry_at_)) {
        cpin_retry_ = false;
        push(make(Cmd::CpinQuery));
    }

    switch (state_) {
        case ModemState::Registering:
            if (due(next_reg_poll_) && !queued(Cmd::CregQuery)) {
                push(make(Cmd::CregQuery));
                if (!queued(Cmd::CeregQuery)) push(make(Cmd::CeregQuery));
                next_reg_poll_ = now_ + reg_poll_delay_ms_;
                // Registration URCs are immediate. Back off only the passive
                // read fallback while coverage is absent, never the first poll.
                if (reg_poll_delay_ms_ < 60000u)
                    reg_poll_delay_ms_ = std::min<uint32_t>(reg_poll_delay_ms_ * 2u, 60000u);
            }
            break;
        case ModemState::Idle:
            if ((!urc_route_ok_ || cfg_.idle_clcc_ms) && due(next_idle_clcc_)) {
                // A failed enqueue must not cost another full polling interval.
                const bool admitted = queued(Cmd::Clcc) || push(make(Cmd::Clcc), cfg_.managed_standby);
                next_idle_clcc_ = now_ + (admitted ? idleCallInterval() : 100u);
            }
            if (ims_reads_left_ && due(next_ims_read_)) {
                if (queued(Cmd::ImsReg)) next_ims_read_ = now_ + 750;
                else if (ims_registered_ == 1 || (ims_registered_ < 0 && ims_reads_left_ != 6))
                    ims_reads_left_ = 0;
                else if (pending_.active || !queue_.empty()) next_ims_read_ = now_ + 750;
                else {
                    if (!queued(Cmd::ImsReg)) push(make(Cmd::ImsReg));
                    --ims_reads_left_;
                    // Bound the delayed IMS checks at 5, 20, 60, 90 and 120 s.
                    next_ims_read_ = now_ + (ims_reads_left_ == 5 ? 5000u : ims_reads_left_ == 4 ? 15000u :
                                            ims_reads_left_ == 3 ? 40000u : 30000u);
                }
            }
            if (due(next_csq_) && !queued(Cmd::Csq)) {
                if (standby_ && registered_ && urc_route_ok_) {
                    // Preserve registration reconciliation. Skip signal, serving
                    // cell and IMS diagnostics until the next active refresh.
                    for (Cmd k : {Cmd::CregQuery, Cmd::CeregQuery})
                        if (!queued(k)) push(make(k));
                } else refreshNetwork();
                next_csq_ = now_ + cfg_.csq_poll_ms;
            }
            if ((due(next_sweep_) || (ri_scan_pending_ && due(ri_scan_at_))) && !queued(Cmd::Cmgl)) {
                startSweep();
            }
            // CLCC, IMS, SMS and all other queued work take precedence.
            // Never queue a second query or catch up on missed intervals.
            if (canSampleSignal() && due(next_signal_)) {
                const bool lte = radio_tech_ == "LTE";
                auto read = make(lte && sample_lte_ ? Cmd::Cpsi : Cmd::Csq);
                read.timeout_ms = 1500;
                if (push(std::move(read))) sample_lte_ = lte && !sample_lte_;
                next_signal_ = now_ + cfg_.signal_poll_ms;
            }
            break;
        case ModemState::Incoming:
        case ModemState::Outgoing:
        case ModemState::Active:
            if (due(next_clcc_) && !queued(Cmd::Clcc)) {
                push(make(Cmd::Clcc));
                next_clcc_ = now_ + cfg_.clcc_poll_ms;
            }
            break;
        case ModemState::NoSim:
            if (due(next_nosim_poll_) && !queued(Cmd::CpinQuery)) {
                push(make(Cmd::CpinQuery));
                next_nosim_poll_ = now_ + cfg_.nosim_poll_ms;
            }
            break;
        default:
            break;
    }

    if (cb_.pending() > 0) {
        std::vector<CbMessage> ready;
        cb_.expire(now_, ready);
        for (const CbMessage& m : ready) emitCb(m);
    }

    if (concat_.pending() > 0 && state_ != ModemState::Off && state_ != ModemState::Error) {
        std::vector<AssembledSms> ready;
        concat_.expire(now_, ready);
        for (const AssembledSms& m : ready) storeAndDelete(m, false, std::string());
    }

    pump();
    maybeSleep();
}

bool Modem::holdAwake(bool hold) {
    now_ = d_.clock.nowMs();
    hold_awake_ = hold;
    if (!hold) {
        last_activity_ = now_;
        return false;
    }
    if (dtr_high_) {
        d_.uart.setDtr(false);
        dtr_high_ = false;
        waking_ = true;
        wake_at_ = now_ + cfg_.dtr_wake_ms;
    }
    if (waking_ && !due(wake_at_)) return false;
    waking_ = false;
    return true;
}

bool Modem::standbySleepReady() const {
    return cfg_.allow_sleep && csclk_ok_ && !hold_awake_ && !mux_active_;
}

uint32_t Modem::idleCallInterval() const {
    return cfg_.idle_clcc_ms ? cfg_.idle_clcc_ms : cfg_.clcc_poll_ms;
}

void Modem::reconcileAfterData() {
    if (!mux_ready_ || powering_off_) return;
    if (state_ == ModemState::Idle) next_idle_clcc_ = d_.clock.nowMs();
    requestSmsRescan();
}

void Modem::setStandby(bool enabled) {
    if (!cfg_.managed_standby || standby_ == enabled) return;
    standby_ = enabled;
    // Only the optional serving-cell read changes. Never defer CLCC, a SIM
    // sweep or the unsolicited receive path when the screen goes dark.
    if (!enabled) next_signal_ = d_.clock.nowMs();
}

bool Modem::canSampleSignal() const {
    return !standby_ && cfg_.signal_poll_ms && cfg_.auto_pdp && a7682e_ &&
           state_ == ModemState::Idle && registered_ && !powering_off_ && !supply_alarm_ &&
           !pending_.active && queue_.empty() && !pdp_.busy && !hold_awake_ && !mux_active_ &&
           !dtr_high_ && !waking_ && !consecutive_timeouts_ && !operator_refresh_ &&
           !access_report_due_ && !cell_refresh_ && !voice_reads_left_;
}

void Modem::maybeSleep() {
    if (!standbySleepReady() || dtr_high_ || pending_.active || !queue_.empty() || waking_) return;
    if (state_ != ModemState::Idle && state_ != ModemState::NoSim) return;
    if (static_cast<uint32_t>(now_ - last_activity_) < cfg_.idle_before_sleep_ms) return;
    d_.uart.setDtr(true);
    dtr_high_ = true;
}

uint32_t Modem::msUntilNextWork() {
    now_ = d_.clock.nowMs();
    if (draining_power_) return due(power_cut_at_) ? 0u : power_cut_at_ - now_;
    if (state_ == ModemState::Off && boot_ != BootPhase::RestartWait) return UINT32_MAX;
    if (rail_cut_ && boot_ == BootPhase::RestartWait) return railOffRemaining();
    if (state_ == ModemState::Error && !simError()) {
        if (!recoverable()) return UINT32_MAX;
        const int32_t d = static_cast<int32_t>(retryAt() - now_);
        return d <= 0 ? 0 : static_cast<uint32_t>(d);
    }
    uint32_t best = UINT32_MAX;
    const auto until = [&](uint32_t at) {
        const int32_t d = static_cast<int32_t>(at - now_);
        const uint32_t v = d <= 0 ? 0 : static_cast<uint32_t>(d);
        if (v < best) best = v;
    };
    if (boot_ == BootPhase::RestartWait) until(boot_t_ + cfg_.restart_off_ms);
    if (state_ == ModemState::Booting) until(now_ + 10);
    if (pending_.active) until(pending_.deadline);
    if (waking_) until(wake_at_);
    if (!pending_.active && !queue_.empty() && !waking_ &&
        (!inCall() || !std::all_of(queue_.begin(), queue_.end(), deferDuringCall)))
        until(queue_.front().kind == Cmd::SmsReadyCheck ? sms_ready_at_ : now_);
    if (cpin_retry_) until(cpin_retry_at_);
    switch (state_) {
        case ModemState::Registering: until(next_reg_poll_); break;
        case ModemState::Idle:
            until(next_csq_);
            if (canSampleSignal()) until(next_signal_);
            if (!queued(Cmd::Cmgl)) {
                until(next_sweep_);
                if (ri_scan_pending_) until(ri_scan_at_);
            }
            if (!urc_route_ok_ || cfg_.idle_clcc_ms) until(next_idle_clcc_);
            if (ims_reads_left_) until(next_ims_read_);
            break;
        case ModemState::Incoming: case ModemState::Outgoing: case ModemState::Active: until(next_clcc_); break;
        case ModemState::NoSim: until(next_nosim_poll_); break;
        default: break;
    }
    uint32_t c;
    if (concat_.nextDeadline(c)) until(c);
    if (cb_.nextDeadline(c)) until(c);
    if (!dtr_high_ && standbySleepReady() && !waking_ && !pending_.active && queue_.empty() && (state_ == ModemState::Idle || state_ == ModemState::NoSim))
        until(last_activity_ + cfg_.idle_before_sleep_ms);
    return best;
}

void Modem::onLine(std::string_view line) {
    // A previous line of the same UART read may have powered the module off.
    if (state_ == ModemState::Off || draining_power_) return;
    last_activity_ = now_;
    if (cfg_.at_trace && d_.log)
        d_.log->log("[modem-at] < result", line == "OK" ? "OK" : line == "ERROR" ? "ERROR" : "[private]");

    if(audio_){
        if(pending_.active&&pending_.cmd.kind==Cmd::Audio&&(audio_->op==NativeAudio::Read||audio_->op==NativeAudio::FileRead)&&startsWith(line,"+CFTRANTX: DATA,")){
            uint32_t count=0;
            if(!NativeAudio::number(line.substr(sizeof("+CFTRANTX: DATA,")-1),count)||!count||count>4096)audioBad_=true;
            else {audioLeft_=count;audioLF_=true;if(count>unsigned(audio_->want-audio_->used))audioBad_=true;}
            return;
        }
        if(startsWith(line,"+CLCC:")&&call_.session){
            at::Clcc x;
            if(!at::parseClcc(line,x)||x.stat!=0||x.mpty||x.mode||x.dir!=int(call_.incoming)||
               (call_.id&&call_.id!=x.id)||(x.number[0]&&!call_.number.empty()&&callerNumber(x.number,x.type)!=call_.number)){
                call_.ambiguous=true;audio_->interrupted=true;
            }
        }
        if((line=="RING"||startsWith(line,"+CCWA:"))&&call_.session)call_.ambiguous=true;
        if(audioStarted_&&(line=="RING"||startsWith(line,"+CCWA:")||line=="NO CARRIER"||
           line=="+CREC: file full"||line=="+CREC: crec stop"))audio_->interrupted=true;
    }
    const bool ready = line == "*ATREADY: 1" || line == "*ATREADY:1";
    const bool banner = line == "RDY" || line == "SYSSTART" || line == "^SYSSTART";
    // A boot banner, or a late reply in the release interval, proves that
    // PWRKEY is unnecessary. Still require an AT result before init.
    if (state_ == ModemState::Booting &&
        (boot_ == BootPhase::RailSettle || boot_ == BootPhase::FirstProbe || boot_ == BootPhase::KeyRelease) &&
        (ready || banner || (boot_ == BootPhase::KeyRelease && (line == "OK" || line == "ERROR")))) {
        if (ready) at_ready_seen_ = true;
        next_probe_ = boot_ == BootPhase::RailSettle ? boot_t_ + cfg_.rail_settle_ms : now_ + cfg_.probe_interval_ms;
        boot_ = BootPhase::Poll;
        return;
    }
    if (banner) {
        unexpectedBoot();
        return;
    }
    if (ready) {
        // The first UART-ready indication can trail init. Ignore it during
        // startup, but never replay a call or SMS interrupted by a reboot.
        const bool initial = !at_ready_seen_ && uint32_t(now_ - boot_start_) < 10000u &&
                             !call_.setup_sent && !(pending_.active && pending_.cmd.kind == Cmd::Cmgs);
        at_ready_seen_ = true;
        if (a7682e_ && !initial) unexpectedBoot(true);
        return;
    }
    // A76XX releases use both WARNING and WARNNING. Never copy raw serial
    // data into diagnostics, and never change voltage thresholds.
    if (startsWith(line, "UNDER-VOLTAGE WARN") || startsWith(line, "OVER-VOLTAGE WARN") ||
        line == "UNDER-VOLTAGE POWER DOWN" || line == "OVER-VOLTAGE POWER DOWN") {
        const bool down = line.find("POWER DOWN") != line.npos;
        supply_alarm_ = true;
        diagnostic(0, std::string(line.front() == 'U' ? "VBAT LOW" : "VBAT HIGH") + (down ? " / POWER DOWN" : ""));
        if (down && !powering_off_) {
            interruptedCall(line.front() == 'U' ? "VBAT LOW" : "VBAT HIGH");
            hardOff();
            setState(ModemState::Off);
        }
        return;
    }
    if (line == "NORMAL POWER DOWN" || line == "POWER DOWN" ||
        line == "POWERD DOWN" || line == "POWERED DOWN") {
        if (!powering_off_) {
            live_rail_retry_ = false;
            if (!supply_alarm_) diagnostic(0, "POWER DOWN");
            interruptedCall("POWER DOWN");
            fail(ErrorReason::Unresponsive);
            pending_ = Pending{};
            reader_.reset();
        }
        return;
    }
    if (cbm_expect_ >= 0) {
        const int32_t len = cbm_expect_;
        cbm_expect_ = -1;
        if (at::isHexString(line)) {
            handleCbm(len, line);
            return;
        }
        warn(Warning::CbmUndecodable, static_cast<int32_t>(CbError::BadHex));
    }
    if (pending_.active) {
        Pending& p = pending_;
        if (p.cmd.kind == Cmd::Cmgs || p.cmd.kind == Cmd::SmsModeCheck ||
            p.cmd.kind == Cmd::SmsPathRead || p.cmd.kind == Cmd::SmsPathTest ||
            p.cmd.kind == Cmd::SmsReadyCheck || (p.cmd.kind == Cmd::CmgfSet && p.cmd.arg != 0)) {
            // Padded references must also inhibit a second submission.
            while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
            while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.remove_suffix(1);
            if (startsWith(line, "+CMGS")) p.sms_reference_seen = true;
        }
        if (line == p.cmd.text) return;
        if (p.cmd.kind == Cmd::Pdp && p.cmd.prefix && !startsWith(line, p.cmd.prefix)) {
            const std::string_view prefix = p.cmd.prefix;
            if (line.find(prefix.substr(0, prefix.size()-1)) != line.npos) p.cancelled = true;
        }
        int32_t code;
        const bool call_cmd = p.cmd.kind == Cmd::Dial || p.cmd.kind == Cmd::Answer;
        const at::Final f = at::classifyFinal(line, call_cmd, code);
        if (f != at::Final::None) {
            finish(Result{f, code});
            return;
        }
        if(p.cmd.kind==Cmd::Audio&&audio_&&(audio_->op==NativeAudio::Files||audio_->op==NativeAudio::Dirs)&&
           !p.lines.empty()&&!looksLikeUrc(line)&&NativeAudio::safeName(line)){
            if(p.lines.size()<=128)p.lines.emplace_back(line);
            else p.cancelled=true;
            return;
        }
        if (p.expect_pdu) {
            // A notification can split a header and its payload. A new
            // message header, however, replaces the incomplete record.
            if (looksLikeUrc(line) && !startsWith(line, "+CMGR:") && !startsWith(line, "+CMGL:") &&
                !startsWith(line, "+CMT:") && !startsWith(line, "+CDS:")) {
                handleUrc(line);
                return;
            }
            p.expect_pdu = false;
            if (at::isHexString(line) && line.size() <= 2 * kLimitPduBytes) {
                if (!p.sms.empty()) p.sms.back().pdu.assign(line.data(), line.size());
                return;
            }
            if (!p.sms.empty()) p.sms.pop_back();
        }
        if (p.cmd.kind == Cmd::Cmgr || p.cmd.kind == Cmd::Cmgl) {
            at::SmsHeader h;
            const bool hdr = p.cmd.kind == Cmd::Cmgr ? at::parseCmgrHeader(line, h) : at::parseCmglHeader(line, h);
            if (hdr) {
                if (p.sms.size() < cfg_.sweep_max_entries) {
                    p.sms.push_back(SmsEntry{h, std::string()});
                    p.expect_pdu = true;
                } else {
                    if (p.lines.empty()) p.lines.push_back("+TRUNCATED");
                }
                return;
            }
        }
        if (p.cmd.kind == Cmd::Cmgs && startsWith(line, "+CMGS") && !p.submitted) return;
        if ((p.cmd.kind == Cmd::Clcc || (p.cmd.kind == Cmd::Pdp && p.cmd.arg == int32_t(PdpOp::LineFree))) &&
            startsWith(line, "+CLCC:") && !inCall() && !p.sim_invalidated) {
            // +CLCC=1 URCs may coincide with a poll. A valid incoming row
            // must still ring even if that poll's final OK is delayed or lost.
            at::Clcc info;
            if (at::parseClcc(line, info) && info.dir == 1 && info.stat == 4) applyCallInfo(info);
        }
        if ((p.cmd.prefix && startsWith(line, p.cmd.prefix)) ||
            (p.cmd.kind == Cmd::Ccid && startsWith(line, "+CICCID:"))) {
            // CNSMOD? has two fields. A single-field URC must take
            // precedence even when interleaved with that very query.
            int32_t mode;
            if (p.cmd.kind == Cmd::AccessTech && line.find(',') == std::string_view::npos &&
                at::parseSingleInt(line, "+CNSMOD:", mode)) {
                handleUrc(line);
                return;
            }
            // A registration URC can share a prefix with an in-flight read.
            // Apply the transition even if the command later fails or times out.
            const bool pdpHome = p.cmd.kind == Cmd::Pdp && p.cmd.arg == int32_t(PdpOp::HomeReg);
            if (p.cmd.kind == Cmd::CregQuery || p.cmd.kind == Cmd::CeregQuery || pdpHome) {
                at::Reg reg;
                const bool valid = p.cmd.kind == Cmd::CregQuery ? at::parseCreg(line, reg) : at::parseCereg(line, reg);
                if (valid && reg.unsolicited) {
                    p.lines.clear();  // A preceding query row is now obsolete.
                    // A standing home-network check must be a solicited
                    // reply on a stable attachment before selecting an APN.
                    if (pdpHome) p.cancelled = true;
                    handleUrc(line);
                    return;
                }
            }
            // PDP lists may contain all 15 CIDs. Never infer absence of CID 1 from a truncated list.
            if (p.cmd.kind == Cmd::Pdp || p.cmd.kind == Cmd::ApnInfo) {
                if (p.lines.size() < 15) p.lines.emplace_back(line);
                else p.cancelled = true;
            } else if (p.lines.size() < kLimitResponseLines) p.lines.emplace_back(line);
            return;
        }
        if (p.cmd.bare && !looksLikeUrc(line) && at::isBareInfo(line)) {
            if (p.lines.size() < kLimitResponseLines) p.lines.emplace_back(line);
            return;
        }
    }
    handleUrc(line);
}

void Modem::onPrompt() {
    if (!pending_.active || pending_.cmd.kind != Cmd::Cmgs || !pending_.awaiting_prompt) return;
    if (!registered_) {
        cancelSms(SmsStop::NetworkLost);
        return;
    }
    pending_.awaiting_prompt = false;
    pending_.submitted = true;
    diagnostic(1, "CMGS " + std::to_string(pending_.cmd.part) + "/" +
                  std::to_string(pending_.cmd.parts) + ": submit, wait result");
    pending_.deadline = now_ + pending_.cmd.timeout_ms;
    std::string out = pending_.cmd.payload;
    out += kCtrlZ;
    d_.uart.write(reinterpret_cast<const uint8_t*>(out.data()), out.size());
}

void Modem::handleUrc(std::string_view line) {
    int32_t secs;

    const auto raw = line;
    while (!line.empty() && line.back() == ' ') line.remove_suffix(1);
    while (!line.empty() && line.front() == ' ') line.remove_prefix(1);
    // A late reference during the SIM settling interval cannot be matched
    // safely to a request. Discard its pending probe and the unsent parts.
    if (startsWith(line, "+CMGS") && !queue_.empty() && queue_.front().kind == Cmd::SmsReadyCheck) {
        auto check = std::move(queue_.front());
        queue_.pop_front();
        rejectSms(check, -3, 0, true, "CMGS: unexpected reference");
        return;
    }
    std::string_view ring;
    if (line == "RING" || (at::afterPrefix(line, "+CRING:", ring) && ring == "VOICE")) {
        if (canTakeIncoming()) startIncoming();
        if (state_ == ModemState::Incoming) call_.absent = 0;
        return;
    }
    if (startsWith(line, "+CLCC:")) {
        at::Clcc info;
        if (at::parseClcc(line, info)) applyCallInfo(info);
        return;
    }
    if (startsWith(line, "+CLIP:")) {
        at::Clip c;
        if (!at::parseClip(line, c)) return;
        if (canTakeIncoming()) startIncoming();
        if (state_ != ModemState::Incoming) return;
        if (c.validity > 0) call_.withheld = true;
        const std::string n = call_.withheld ? std::string{} : callerNumber(c.number, c.type);
        if (n != call_.number) {
            call_.number = n;
            setCallPhase(CallPhase::Incoming);
        }
        return;
    }
    if (line == "NO CARRIER" || line == "BUSY" || line == "NO ANSWER" ||
        line == "NO DIALTONE" || line == "NO DIAL TONE") {
        if (!inCall() || (state_ == ModemState::Outgoing && !call_.setup_sent)) return;
        // Packet data can disconnect between RING/CLIP and the first CLCC
        // row. The incoming voice leg has no index yet in that interval.
        if (line == "NO CARRIER" && mux_active_ && (call_.incoming || call_.id) && !call_.local_hangup) {
            if (!queued(Cmd::Clcc)) push(make(Cmd::Clcc), true);
            return;
        }
        if (line == "NO CARRIER") call_.cause = "NO CARRIER";
        else if (line == "BUSY") call_.cause = "BUSY";
        else if (line == "NO ANSWER") call_.cause = "NO ANSWER";
        else call_.cause = "NO DIALTONE";
        CallEndReason why = CallEndReason::Remote;
        if (state_ == ModemState::Incoming) why = CallEndReason::Missed;
        else if (state_ == ModemState::Outgoing && line == "BUSY") why = CallEndReason::Busy;
        else if (state_ == ModemState::Outgoing && line == "NO ANSWER") why = CallEndReason::NoAnswer;
        else if (state_ == ModemState::Outgoing) why = CallEndReason::Failed;
        endCall(why);
        return;
    }
    switch (at::parseVoiceCall(line, secs)) {
        case at::VoiceCall::Begin:
            if (state_ == ModemState::Outgoing && call_.confirm_via_clcc && call_.setup_sent) {
                // B15 can report BEGIN immediately on a failed fallback.
                // Keep ringback available, but wait for an active voice leg.
                if (!call_.local_hangup && !queued(Cmd::Clcc)) push(make(Cmd::Clcc), true);
                return;
            }
            if (state_ == ModemState::Outgoing || state_ == ModemState::Incoming) activateCall();
            return;
        case at::VoiceCall::End:
            if (state_ == ModemState::Outgoing && !call_.setup_sent) return;
            if (inCall()) call_.cause = "VOICE END";
            if (inCall()) endCall(state_ == ModemState::Incoming ? CallEndReason::Missed : CallEndReason::Remote, secs);
            return;
        case at::VoiceCall::None:
            break;
    }

    line = raw;
    if (startsWith(line, "+CMTI:")) {
        at::Cmti m;
        if (!at::parseCmti(line, m) || m.index < 1) return;
        if (powering_off_ || state_ == ModemState::Booting || state_ == ModemState::NoSim ||
            state_ == ModemState::Off || state_ == ModemState::Error) return;
        if (cpms_known_ && std::strcmp(m.mem, mem1_) != 0) {

            warn(Warning::SmsStorageMismatch, m.index);
            if (!queued(Cmd::Cmgl) && !inCall()) startSweep();
            return;
        }
        ri_scan_pending_ = false;
        const uint16_t idx = static_cast<uint16_t>(m.index);
        if (std::find(reads_.begin(), reads_.end(), idx) != reads_.end() || concat_.holdsIndex(idx)) return;
        Command c = make(Cmd::Cmgr);
        c.text = "AT+CMGR=" + std::to_string(idx);
        c.arg = idx;
        if (push(c)) reads_.push_back(idx);
        else requestSmsRescan();
        return;
    }

    if (startsWith(line, "+CBM:")) {
        int32_t len;
        if (at::parseCbmHeader(line, len)) cbm_expect_ = len;
        else warn(Warning::CbmUndecodable, -1);
        return;
    }

    // During RF minimum the modem may report temporary SIM loss. A fresh
    // CPIN and SIM identity check follow CFUN=1 before we accept service.
    if (pdp_.cycling && line == "+SIMCARD: REMOVED") pdp_.sim_removed = true;
    if (pdp_.cycling && (startsWith(line, "+CPIN:") || startsWith(line, "+SIMCARD:") ||
                         startsWith(line, "+CREG:") || startsWith(line, "+CEREG:") ||
                         startsWith(line, "+CIREGU:"))) return;
    if (startsWith(line, "+CIREGU:")) {
        const int reg = imsRegistration(line);
        if (reg >= 0 && state_ != ModemState::NoSim && state_ != ModemState::Error && !powering_off_ &&
            !(a7682e_ && reg == 1 && reported_cereg_ >= 0 && cereg_ != 1 && cereg_ != 5)) {
            // A valid indication belongs to the current attachment even if
            // it precedes the query row, or the pending final is an ERROR.
            if (pending_.active &&
                (pending_.cmd.kind == Cmd::DialIms || pending_.cmd.kind == Cmd::ImsReg))
                pending_.ims_superseded = true;
            const auto previous = ims_registered_;
            ims_registered_ = reg;
            ims_caps_ = imsCapabilities(line);
            if (previous != ims_registered_) requestVoiceDiagnostics();
            voiceStatus();
        }
        return;
    }
    if (a7682e_ && startsWith(line, "+CNSMOD:")) {
        // A single-field RAT indication differs from the two-field readback.
        // Never infer the call bearer from combined CS/EPS registration.
        int32_t mode;
        if (registered_ && !pdp_.cycling && !powering_off_ && line.find(',') == std::string_view::npos &&
            at::parseSingleInt(line, "+CNSMOD:", mode) && mode >= 0 && mode <= 8) {
            at::ServingCell cell;
            if (pending_.active && (pending_.cmd.kind == Cmd::AccessTech ||
                pending_.cmd.kind == Cmd::Cpsi || pending_.cmd.kind == Cmd::Csq))
                pending_.sim_invalidated = true;
            cell.tech = accessName(mode);
            sample_lte_ = false;
            reportCell(cell);
            if (state_ == ModemState::Active && call_.phase == CallPhase::Active) {
                if (mode >= 1 && mode <= 3) diagnostic(19, "", 0, call_.eps_lost ? 1 : 0);
                else if (mode == 8 && (cereg_ == 1 || cereg_ == 5) && ims_registered_ == 1 &&
                         ims_caps_ >= 0 && (ims_caps_ & 1) && !call_.eps_lost)
                    diagnostic(19, "", 2); // LTE + IMS observed, not direct bearer confirmation.
                else diagnostic(19, "", -1);
            }
        }
        return;
    }
    if (startsWith(line, "+CREG:") || startsWith(line, "+CEREG:")) {
        if (state_ == ModemState::NoSim || state_ == ModemState::Error || powering_off_) return;
        at::Reg r;
        const bool cs = startsWith(line, "+CREG:");
        if ((cs ? at::parseCreg(line, r) : at::parseCereg(line, r)) && r.unsolicited)
            registrationReport(cs, r);
        return;
    }
    if (startsWith(line, "+CTZV:")) {
        at::Ctzv z;
        if (!at::parseCtzv(line, z)) return;
        if (z.has_time) {
            z.utc.tz_quarters = z.tz_quarters;
            clockEvent(z.utc, true, TimeSource::Ctzv);
        }
        else if (!queued(Cmd::Cclk)) push(make(Cmd::Cclk));
        return;
    }
    if(startsWith(line,"+CUSD:")){
        if (state_ == ModemState::NoSim || simError() || powering_off_) return;
        ModemEvent e;e.type=ModemEvent::Type::SimService;e.id=4;int mode=0;std::string value;
        if(parseUssd(line,mode,value)){e.flag=mode==0||mode==1;e.value=mode;e.text=sanitizeForDisplay(value,400);emit(e);}
        return;
    }

    if (startsWith(line, "+CPIN:")) {
        at::PinState st;
        if (!at::parseCpin(line, st) || powering_off_) return;
        if (st == at::PinState::Ready && (state_ == ModemState::NoSim || simError()) &&
            !queued(Cmd::CpinQuery) && !queued(Cmd::SimUnlock)) {
            cpin_retry_ = false;
            push(make(Cmd::CpinQuery));
        } else if (line == "+CPIN: NOT INSERTED" || line == "+CPIN: SIM NOT INSERTED") {
            simRemoved();
        }
        return;
    }
    if (line == "+SIMCARD: NOT AVAILABLE" || line == "+SIMCARD: REMOVED") simRemoved();

}

#include "NativeAudio.inc"
void Modem::handle(const Command& c, const Result& r, Pending& p) {
    if(c.kind==Cmd::Audio){
        if(audio_&&!r.ok()&&r.final!=at::Final::None)audio_->refused=true;
        audioResult(r.ok()&&!p.cancelled,p);return;
    }
    if (p.sms_invalidated || p.sim_invalidated) return;
    if (powering_off_ && c.kind != Cmd::Cpof && c.kind != Cmd::CmuxEnable &&
        c.kind != Cmd::Cmgs) return;
    switch (c.kind) {
        case Cmd::Pdp:
            if (pdp_.busy) pdpResult(PdpOp(c.arg), r, p);
            return;
        case Cmd::HealthProbe:
            if (r.final != at::Final::None) {
                if (!supply_alarm_) diagnostic(0, "UART probe / AT OK");
                if (!queued(Cmd::Clcc) && !queued(Cmd::Answer) && !queued(Cmd::Hangup))
                    push(make(Cmd::Clcc), true);
            }
            return;
        case Cmd::WakeProbe:
            if (!r.ok()) {
                csclk_ok_ = false;
                next_idle_clcc_ = now_;
                diagnostic(0, "Wake AT failed / sleep disabled");
                if (r.final == at::Final::None && c.arg && !queue_.empty() &&
                    consecutive_timeouts_ < cfg_.max_consecutive_timeouts) {
                    healthCheck();
                    return;
                }
            }
            if (r.final == at::Final::None && c.arg == 0 && !queue_.empty()) {
                Command retry = make(Cmd::WakeProbe);
                retry.arg = 1;
                send(std::move(retry));
            }
            return;
        case Cmd::Probe:
            if (state_ == ModemState::Off) return;

            if (r.final != at::Final::None) {
                if (boot_ == BootPhase::FirstProbe || boot_ == BootPhase::Poll) {
                    if (idle_recovery_ && reading_uart_) idle_probe_ok_ = true;
                    else beginInit();
                }
                return;
            }
            if (boot_ == BootPhase::FirstProbe) {

                d_.board.setPowerKey(false);
                boot_ = BootPhase::KeyRelease;
                boot_t_ = d_.clock.nowMs();
            } else if (boot_ == BootPhase::Poll) {
                next_probe_ = now_ + cfg_.probe_interval_ms;
            }
            return;
        case Cmd::EchoOff:
            if (idle_recovery_ && boot_ == BootPhase::Init) beginInit(true);
            return;
        case Cmd::Cmee:
            return;
        case Cmd::CmuxEnable: {
            const bool entered = r.ok() && d_.uart.enterMux();
            if (powering_off_) {
                // powerOff() already queued CPOF. After OK the transport
                // holds it until DLCI 1 opens. A refusal leaves plain AT.
                // Never send raw AT if the framing is unknown or unavailable.
                if (r.final == at::Final::None || (r.ok() && !entered)) {
                    diagnostic(0, "CPOF / CMUX unavailable");
                    hardOff();
                    setState(ModemState::Off);
                } else {
                    mux_active_ = entered;
                }
                return;
            }
            if (!r.ok()) {
                warn(Warning::CmuxRefused, r.code);
                if (boot_ == BootPhase::Init) push(make(Cmd::Catr), true);
                return;
            }
            if (!entered) {
                fail(ErrorReason::InitFailed);
                return;
            }
            mux_active_ = true;
            if (boot_ == BootPhase::Init) {
                push(make(Cmd::Catr), true);
            } else {
                // A virtual AT port can have its own echo, PDU mode and URC settings.
                // Insert in reverse order before any work that arrived during CMUX setup.
                for (Cmd k : {Cmd::MarkMuxReady, Cmd::Clcc, Cmd::CeregSet, Cmd::CregSet,
                              Cmd::ClccReport, Cmd::AutoAnswerOff, Cmd::ClipSet, Cmd::CnmiSet, Cmd::CmgfSet,
                              Cmd::Catr, Cmd::Cmee, Cmd::EchoOff}) {
                    if (!push(make(k), true)) {
                        fail(ErrorReason::InitFailed);
                        return;
                    }
                }
            }
            return;
        }
        case Cmd::Catr:
            if (r.ok()) {
                urc_route_ok_ = true;
            } else if (mux_active_ && !c.arg && !powering_off_) {
                Command fallback = make(Cmd::Catr);
                fallback.arg = 1;
                fallback.text = "AT+CATR=0";
                push(std::move(fallback), true);
            } else {
                // Older revisions can lack CATR. Keep the AT UART awake and
                // reconcile the call list if incoming indications are lost.
                urc_route_ok_ = false;
                csclk_ok_ = false;
                next_idle_clcc_ = now_ + cfg_.clcc_poll_ms;
                log("URC routing unavailable; polling call status");
            }
            return;
        case Cmd::RevisionDetail: case Cmd::AtiRevision: case Cmd::ImsProfile: {
            std::string_view value;
            bool valid = r.ok() && p.lines.size() == 1 && at::afterPrefix(p.lines.front(), c.prefix, value);
            if (valid && value.size() >= 2 && value.front() == '"' && value.back() == '"') {
                value.remove_prefix(1);
                value.remove_suffix(1);
            }
            valid = valid && !value.empty() && value.size() <= 64 &&
                value.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-") == value.npos;
            if (c.kind == Cmd::ImsProfile) {
                diagnostic(6, valid && value.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_") != value.npos ?
                          std::string(value) : "?");
            } else if (valid && value.find("A7682") != value.npos) {
                extended_revision_ = true;
                revision_ = std::string(value);
                voiceStatus();
            } else if (c.kind == Cmd::RevisionDetail && !extended_revision_ && !queued(Cmd::AtiRevision)) {
                push(make(Cmd::AtiRevision), true);
            }
            return;
        }
        case Cmd::ImsReport: return;
        case Cmd::ImsEnable: {
            // A final OK does not prove that the profile changed. Even after
            // an error, report the actual switch and registration separately.
            auto verify = make(Cmd::ImsVerify);
            verify.arg = r.ok() ? 1 : 0;
            if (!push(std::move(verify), true)) {
                ModemEvent ev;
                ev.type = ModemEvent::Type::SimService;
                ev.id = 9;
                emit(ev);
            }
            return;
        }
        case Cmd::Cgmr: {
            if (r.ok() && !p.lines.empty()) {
                std::string_view rev = p.lines.front(), body;
                if (at::afterPrefix(rev, "+CGMR:", body)) rev = body;
                if (at::afterPrefix(rev, "Revision:", body)) rev = body;
                audioRevision_=rev=="A011B15A7682M7";
                if (!extended_revision_ && at::isBareInfo(rev) && rev.find("IMEI") == rev.npos &&
                    rev.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz") != rev.npos)
                    revision_ = sanitizeForDisplay(rev, 64);
            }
            voiceStatus();
            return;
        }
        case Cmd::ImsVerify: case Cmd::ImsConfig:
            ims_config_ = r.ok() && p.lines.size() == 1 ? imsSwitch(p.lines.back()) : -1;
            if (c.kind == Cmd::ImsVerify) {
                ModemEvent e;
                e.type = ModemEvent::Type::SimService;
                e.id = 9;
                e.flag = c.arg == 1 && ims_config_ == 1;
                emit(e);
                ims_registered_ = ims_caps_ = -1;
                if (!queued(Cmd::ImsReg)) push(make(Cmd::ImsReg), true);
                ims_reads_left_ = 5;
                next_ims_read_ = now_ + 5000;
            }
            voiceStatus();
            return;
        case Cmd::DialIms:
        case Cmd::ImsReg: {
            if (p.cancelled) return;
            if (!p.ims_superseded && !p.ims_attachment_changed) {
                const auto previous = ims_registered_;
                ims_registered_ = r.ok() && p.lines.size() == 1 ? imsRegistration(p.lines.back()) : -1;
                ims_caps_ = ims_registered_ == 1 ? imsCapabilities(p.lines.back()) : -1;
                if (ims_supported_ < 0 && r.final == at::Final::CmeError && r.code == 4) ims_supported_ = -2;
                if (previous != ims_registered_) requestVoiceDiagnostics();
                voiceStatus();
            }
            if (c.kind == Cmd::DialIms && state_ == ModemState::Outgoing && !call_.setup_sent &&
                !call_.local_hangup && !isEmergencyNumber(call_.number)) {
                if (p.ims_attachment_changed || r.final == at::Final::None) {
                    call_.cause = p.ims_attachment_changed ? "network changed" : "IMS timeout";
                    endCall(CallEndReason::Failed);
                } else {
                    call_.ims_checked = true;
                    Command dial = make(Cmd::Dial);
                    dial.text = "ATD" + call_.number + ";";
                    if (!push(std::move(dial), true)) endCall(CallEndReason::Failed);
                }
            }
            return;
        }
        case Cmd::ImsNetwork: case Cmd::ImsAvailable: case Cmd::EpsMode: {
            // TS 27.007 §§8.64, 8.68, 10.1.28. CIREP field 0 is the
            // reporting flag. Neither CAVIMS nor CEMODE asserts registration.
            std::string_view rest;
            at::Field fields[at::kLimitFields];
            size_t n = 0;
            int32_t value = 0, unused = 0;
            bool valid = r.ok() && p.lines.size() == 1 &&
                         at::afterPrefix(p.lines.front(), c.prefix, rest) && at::splitFields(rest, fields, n);
            if (c.kind == Cmd::ImsNetwork) {
                valid = valid && (n == 2 || n == 3) && at::parseIntRange(fields[0], 0, 1, unused) &&
                        at::parseIntRange(fields[1], 0, 1, value) &&
                        (n == 2 || at::parseIntRange(fields[2], 0, 1, unused));
                vops_ = valid ? char('0' + value) : '?';
            } else {
                valid = valid && n == 1 && at::parseIntRange(fields[0], 0, c.kind == Cmd::EpsMode ? 3 : 1, value);
                if (c.kind == Cmd::ImsAvailable) ims_available_ = valid ? char('0' + value) : '?';
            }
            // No final response: stop this optional group before a string of
            // unsupported reads can consume the UART health timeout budget.
            if (r.final == at::Final::None) voice_reads_left_ = 0;
            if (c.kind == Cmd::EpsMode || r.final == at::Final::None) {
                eps_mode_ = c.kind == Cmd::EpsMode && valid ? char('0' + value) : '?';
                diagnostic(10, std::string("VoPS ") + vops_ + " / IMS " + ims_available_ + " / EPS " + eps_mode_);
                voiceAvailability();
            }
            return;
        }
        case Cmd::Cgmm:
            if (r.ok() && !p.lines.empty()) {
                ModemEvent e;
                e.type = ModemEvent::Type::ModemInfo;
                std::string_view model = p.lines.front(), name;
                if (at::afterPrefix(model, "+CGMM:", name)) model = name;
                if (model.size() > 2 && model.front() == '"' && model.back() == '"') {
                    model.remove_prefix(1);
                    model.remove_suffix(1);
                }
                a7682e_ = model == "A7682E" || model == "SIMCOM_A7682E" ||
                           model == "SIMCOM A7682E" || model == "SIMCOM SIM A7682E";
                if (a7682e_ && !queued(Cmd::RevisionDetail)) push(make(Cmd::RevisionDetail), true);
                e.text = sanitizeForDisplay(model, 64);
                emit(e);
            }
            return;
        case Cmd::CpinQuery:
            cpinResult(r, p);
            return;
        case Cmd::SimAttempts: {
            ModemEvent e;e.type=ModemEvent::Type::SimService;e.id=c.arg == 7 ? 7 : 0;e.value=e.value2=-1;
            int pin=-1,puk=-1;e.flag=r.ok()&&!p.lines.empty()&&parseAttempts(p.lines[0],pin,puk);
            e.value=pin;e.value2=puk;emit(e);return;
        }
        case Cmd::SimProvider: {
            ModemEvent e;e.type=ModemEvent::Type::SimService;e.id=1;e.flag=r.ok()&&!p.lines.empty();
            if(e.flag){auto& l=p.lines[0];auto a=l.find('"'),b=l.find_last_of('"');if(a!=std::string::npos&&b>a)e.text=sanitizeForDisplay(l.substr(a+1,b-a-1),64);}
            emit(e);return;
        }
        case Cmd::SimUnlock: {
            ModemEvent e;e.type=ModemEvent::Type::SimService;e.id=2;e.flag=r.ok();e.value=r.code;emit(e);

            if (simError()) {
                cpin_retry_ = false;
                sim_retries_ = sim_failure_retries_ = 0;
                push(make(Cmd::CpinQuery), true);
                if (!r.ok() && !queued(Cmd::SimAttempts)) {
                    Command retryCount = make(Cmd::SimAttempts);
                    retryCount.arg = 7;
                    push(std::move(retryCount), true);
                }
            }
            return;
        }
        case Cmd::Ussd: case Cmd::UssdCancel: {
            ModemEvent e;e.type=ModemEvent::Type::SimService;e.id=c.kind==Cmd::Ussd?3:5;e.flag=r.ok();e.value=r.code;emit(e);return;
        }
        case Cmd::Ccid: {
            char buf[24];
            iccid_.clear();
            if (r.ok() && !p.lines.empty() && at::parseIccid(p.lines.front(), buf, sizeof buf)) iccid_ = buf;
            return;
        }
        case Cmd::Cimi: {
            char buf[16];
            imsi_.clear();
            if (r.ok() && !p.lines.empty() && at::parseImsi(p.lines.front(), buf, sizeof buf)) imsi_ = buf;
            return;
        }
        case Cmd::CscaQuery: {
            smsc_hex_.clear();
            ModemEvent e;
            e.type = ModemEvent::Type::SimService;
            e.id = 6;
            e.value = r.ok() && p.lines.size() == 1 ? parseSmsc(p.lines.front(), smsc_hex_) : -1;
            e.flag = e.value == 1;
            emit(e);
            return;
        }
        case Cmd::SmsReadyCheck: {
            at::PinState pin = at::PinState::Other;
            // Do not run SIM initialization or submit any unlock credentials.
            if ((r.final == at::Final::CmeError && r.code == 10) ||
                (!p.lines.empty() && (p.lines.back() == "+CPIN: NOT INSERTED" ||
                                      p.lines.back() == "+CPIN: SIM NOT INSERTED"))) {
                simRemoved();
                return;
            }
            if (!r.ok() || p.sms_reference_seen || p.lines.size() != 1 ||
                !at::parseCpin(p.lines.front(), pin) || pin != at::PinState::Ready ||
                state_ != ModemState::Idle || !registered_) {
                rejectSms(c, c.arg == 314 ? 314 : -5, c.arg == 314 ? 0 : 14, p.sms_reference_seen,
                          c.arg == 314 ? "CMGS: CMS 314, SIM busy" : "CMGS: CME 14, SIM busy");
            }
            return;
        }
        case Cmd::SmsModeCheck: {
            int32_t mode = -1;
            // ERROR does not identify a cause. Repair only if this exact AT
            // channel explicitly reports text mode after a pre-prompt error.
            if (r.ok() && !p.sms_reference_seen && p.lines.size() == 1 &&
                at::parseSingleInt(p.lines.front(), "+CMGF:", mode) && mode == 1 &&
                state_ == ModemState::Idle && registered_) {
                auto set = make(Cmd::CmgfSet);
                set.arg = c.arg;
                set.client = c.client;
                set.part = c.part;
                if (push(std::move(set), true)) return;
            }
            rejectSms(c, -1, 0, p.sms_reference_seen, "CMGS: ERROR before data");
            return;
        }
        case Cmd::CmgfQuery: {
            int32_t v = -1;
            if (!(r.ok() && !p.lines.empty() && at::parseSingleInt(p.lines.front(), "+CMGF:", v) && v == 0))
                push(make(Cmd::CmgfSet), true);
            return;
        }
        case Cmd::CmgfSet:
            if (c.arg != 0) {
                // A failed mode repair must not reboot the phone or release
                // a queued PDU to a command port still in text mode.
                if (!r.ok() || p.sms_reference_seen || state_ != ModemState::Idle || !registered_)
                    rejectSms(c, c.arg, 0, p.sms_reference_seen,
                              c.arg == 305 ? "CMGF=0 failed after CMS 305" : "CMGF=0 failed after ERROR");
                return;
            }
            if (!r.ok()) {
                log("AT+CMGF=0 refused");
                // A definite mode refusal proves the AT channel is alive.
                // Keep the SMS interlock and backoff, but spare a live rail.
                live_rail_retry_ = cfg_.recovery_pulse_ms && a7682e_ && !mux_active_ &&
                                   !supply_alarm_ && r.final != at::Final::None;
                fail(ErrorReason::InitFailed);
            }
            return;
        case Cmd::CnmiQuery: {
            int32_t v[5] = {-1, -1, -1, -1, -1};
            const bool same = r.ok() && !p.lines.empty() && at::parseCnmi(p.lines.front(), v) && v[0] == 2 &&
                              v[1] == 1 && v[2] == 2 && v[3] == 0 && v[4] == 0;
            if (!same) push(make(Cmd::CnmiSet), true);
            return;
        }
        case Cmd::ClipQuery: {
            int32_t v = -1;
            if (!(r.ok() && !p.lines.empty() && at::parseSingleInt(p.lines.front(), "+CLIP:", v) && v == 1))
                push(make(Cmd::ClipSet), true);
            return;
        }
        case Cmd::CtzuQuery: {
            int32_t v = -1;
            if (!(r.ok() && !p.lines.empty() && at::parseSingleInt(p.lines.front(), "+CTZU:", v) && v == 1))
                push(make(Cmd::CtzuSet), true);
            return;
        }
        case Cmd::CscbQuery: {
            at::Cscb b;
            if (r.ok() && !p.lines.empty() && at::parseCscb(p.lines.front(), b)) {
                ModemEvent e;
                e.type = ModemEvent::Type::CellBroadcastConfig;
                e.value = b.mode;
                e.text = sanitizeForDisplay(b.mids, 64);
                e.number = sanitizeForDisplay(b.dcss, 32);
                emit(e);
            }
            return;
        }
        case Cmd::AccessReport:
            // NO_SAVE. Unsupported firmware can still use the ordinary reads.
            return;
        case Cmd::CnmiSet:
        case Cmd::ClipSet:
        case Cmd::AutoAnswerOff:
        case Cmd::ClccReport:
        case Cmd::CtzuSet:
        case Cmd::Ctzr:
        case Cmd::CregSet:
        case Cmd::CeregSet:
        case Cmd::CopsFormat:
            if (!r.ok()) log("init command refused (non-fatal)");
            return;
        case Cmd::Audio: return;
        case Cmd::Csdvc:
            if (!r.ok()) diagnostic(3, "CSDVC=3 unconfirmed");
            return;
        case Cmd::Cfgri:
            ri_enabled_ = r.ok();
            return;
        case Cmd::Curcd:
            urc_delay_ = r.ok();
            if (cfg_.allow_sleep && ri_enabled_ && urc_delay_ && urc_route_ok_) push(make(Cmd::Csclk), true);
            else csclk_ok_ = false;
            log(r.ok() ? "URC delay 100 ms set" : "URC delay refused (URCs may follow RI at once)");
            return;
        case Cmd::Csclk:
            if (cfg_.managed_standby && !r.ok()) diagnostic(0, "CSCLK off unconfirmed / DTR low");
            csclk_ok_ = cfg_.allow_sleep && urc_route_ok_ && ri_enabled_ && urc_delay_ && r.ok();
            return;
        case Cmd::CpmsQuery: {
            at::Cpms m;
            if (r.ok() && !p.lines.empty() && at::parseCpms(p.lines.front(), m)) {
                std::memcpy(mem1_, m.mem1, sizeof mem1_);
                cpms_known_ = true;
            }
            return;
        }
        case Cmd::ClvlRange:
        case Cmd::OutGainRange: {
            int32_t lo, hi;
            clvl_known_ = r.ok() && !p.lines.empty() && at::parseRange(p.lines.front(), c.prefix, lo, hi) && hi > lo;
            if (clvl_known_) {
                clvl_lo_ = lo;
                clvl_hi_ = hi;
                use_outgain_ = c.kind == Cmd::OutGainRange;
            } else if (c.kind == Cmd::ClvlRange) {
                // Some A76xx firmware revisions expose COUTGAIN instead of CLVL.
                push(make(Cmd::OutGainRange), true);
            }
            return;
        }
        case Cmd::VolumeRead: {
            int32_t v;
            if (!p.cancelled && inCall() && clvl_known_ && r.ok() && !p.lines.empty() &&
                at::parseSingleInt(p.lines.front(), c.prefix, v) && v >= clvl_lo_ && v <= clvl_hi_) {
                const int32_t span = clvl_hi_ - clvl_lo_;
                warn(Warning::VolumeApplied, ((v - clvl_lo_) * 5 + span / 2) / span);
            }
            return;
        }
        case Cmd::CregQuery:
        case Cmd::CeregQuery: {
            at::Reg reg;
            const bool creg = c.kind == Cmd::CregQuery;
            if (r.ok() && p.lines.size() == 1 &&
                (creg ? at::parseCreg(p.lines.back(), reg) : at::parseCereg(p.lines.back(), reg)) && !reg.unsolicited)
                registrationReport(creg, reg);
            return;
        }
        case Cmd::AutoNetwork: {
            ModemEvent result;
            result.type = ModemEvent::Type::SimService;
            result.id = 8;
            result.flag = r.ok();
            result.value = r.code;
            emit(result);
            // The operator search may take a while. Re-read the active
            // preference even after an error instead of assuming success.
            radio_mode_ = "?";
            refreshNetwork();
            readRadio();
            return;
        }
        case Cmd::SmsPathRead: case Cmd::SmsPathTest: case Cmd::SmsPathSet: case Cmd::SmsPathVerify:
            checkSmsPath(c, r, p);
            return;
        case Cmd::RadioMode: case Cmd::AccessTech: case Cmd::Supply:
        case Cmd::FdnRead: case Cmd::SmsServices: case Cmd::SmsBearer: {
            std::string_view rest;
            at::Field fields[at::kLimitFields];
            size_t n = 0;
            if (r.ok() && !p.lines.empty() && at::afterPrefix(p.lines.back(), c.prefix, rest)) {
                if (!at::splitFields(rest, fields, n)) n = 0;
            }
            int32_t code = 0;
            auto in = [&](size_t i, int max) {
                return i < n && at::parseIntRange(fields[i], 0, max, code);
            };
            if (c.kind == Cmd::RadioMode) {
                radio_mode_ = n == 1 && in(0, 38) ? (code == 2 ? "AUTO" : code == 13 ? "GSM only" :
                              code == 38 ? "LTE only" : "?") : "?";
            } else if (c.kind == Cmd::AccessTech) {
                int32_t report;
                if (registered_ && n == 2 && at::parseIntRange(fields[0], 0, 1, report) && in(1, 8)) {
                    // Only the automatic attach read can opt in. Keep an
                    // explicit SIM status refresh strictly read-only.
                    if (c.arg && cfg_.auto_pdp && a7682e_ && report == 0 && !mux_active_)
                        access_report_due_ = true;
                    if (code == 1 && (radio_tech_ == "GPRS" || radio_tech_ == "EDGE")) return;
                    radio_tech_ = code == 0 ? "-" : accessName(code);
                    diagnostic(14, radio_tech_ == "-" ? "" : radio_tech_, -1);
                    diagnostic(18, "", -999, -999);
                }
            } else if (c.kind == Cmd::Supply) {
                supply_ = "?";
                if (n == 1) {
                    auto v = fields[0].text;
                    if (!v.empty() && v.back() == 'V') v.remove_suffix(1);
                    if (v.size() >= 3 && v.size() <= 5 && v[1] == '.' && v[0] >= '0' && v[0] <= '9' &&
                        v.substr(2).find_first_not_of("0123456789") == v.npos) supply_ = std::string(v) + "V";
                }
            } else if (c.kind == Cmd::FdnRead) {
                fdn_ = in(0, 1) ? std::to_string(code) : "?";
            } else if (c.kind == Cmd::SmsServices) {
                sms_mo_ = n == 4 && in(2, 1) ? std::to_string(code) : "?";
            } else {
                sms_bearer_ = n == 1 && in(0, 3) ? std::to_string(code) : "?";
            }
            if (c.kind == Cmd::Supply)
                diagnostic(4, radio_tech_ + " / " + radio_mode_ + " / " + supply_);
            if (c.kind == Cmd::SmsBearer)
                diagnostic(5, "FDN=" + fdn_ + " MO=" + sms_mo_ + " SMS=" + sms_bearer_);
            return;
        }
        case Cmd::NumericFormat: return;
        case Cmd::NumericQuery: {
            at::Cops o;
            const bool ok = r.ok() && p.lines.size() == 1 && at::parseCops(p.lines.front(), o) &&
                            o.format == 2 && simDigits(o.oper, 5, 6);
            if (ok && voice_plmn_ != o.oper) {
                if (!voice_plmn_.empty()) {
                    clearVoiceDiagnostics();
                    ims_registered_ = ims_caps_ = -1;
                    voiceStatus();
                    if (registered_ && !queued(Cmd::ImsReg)) {
                        ims_reads_left_ = 6;
                        next_ims_read_ = now_ + 5000;
                    }
                }
                voice_plmn_ = o.oper;
                requestVoiceDiagnostics();
            }
            diagnostic(7, ok ? o.oper : "?");
            return;
        }
        case Cmd::CopsQuery: {
            at::Cops o;
            if (r.ok() && !p.lines.empty() && at::parseCops(p.lines.front(), o) && o.oper[0]) {
                ModemEvent e;
                e.type = ModemEvent::Type::Operator;
                e.text = sanitizeForDisplay(o.oper, 32);
                e.value = o.act;
                emit(e);
            }
            return;
        }
        case Cmd::Csq: {
            int32_t rssi, ber;
            if (r.ok() && !p.lines.empty() && at::parseCsq(p.lines.front(), rssi, ber)) {
                ModemEvent e;
                e.type = ModemEvent::Type::Signal;
                e.value = rssi;
                e.value2 = rssi == 99 ? 0 : -113 + 2 * rssi;
                emit(e);
            }
            return;
        }
        case Cmd::Cpsi: {
            at::ServingCell cell;
            if (r.ok() && p.lines.size() == 1 && at::parseCpsi(p.lines.front(), cell) && registered_) {
                // CPSI groups packet-capable 2G cells under GSM.
                if (std::string_view(cell.tech) == "GSM" &&
                    (radio_tech_ == "GPRS" || radio_tech_ == "EDGE")) return;
                reportCell(cell);
            } else if (registered_ && radio_tech_ == "LTE") {
                // Discard the previous RSRP if its refresh failed. A fresh
                // CSQ may still be available as a fallback for the icon.
                diagnostic(18, "", -999, -999);
            }
            return;
        }
        case Cmd::ApnInfo: {
            // Read-only display path, independent of APN selection and RF restart.
            apn::Context ctx;
            const bool valid = r.ok() && !p.cancelled && reader_.droppedLines() == c.client &&
                               firstContext(p.lines, ctx) && ctx.cid == 1 && apn::internet(ctx.name);
            diagnostic(15, valid ? ctx.name : "");
            return;
        }
        case Cmd::Cclk: {
            at::DateTime dt;
            if (r.ok() && !p.lines.empty() && at::parseCclk(p.lines.front(), dt)) clockEvent(dt, false, TimeSource::Cclk);
            return;
        }
        case Cmd::Cmgr: {
            const uint16_t idx = static_cast<uint16_t>(c.arg);
            reads_.erase(std::remove(reads_.begin(), reads_.end(), idx), reads_.end());
            if (!r.ok() || p.sms.empty() || p.sms.front().pdu.empty()) {
                warn(Warning::SmsReadFailed, r.code);
                requestSmsRescan();
                return;
            }
            for (const SmsEntry& e : p.sms)
                if (!e.pdu.empty() && (e.hdr.stat == 0 || e.hdr.stat == 1)) handleSms(idx, e, true);
            return;
        }
        case Cmd::Cmgl: {
            if (!r.ok()) {
                warn(Warning::SmsReadFailed, r.code);
                // A SIM can still be busy when recovering a missed CMTI.
                // Bound retries even when the SIM permanently rejects CMGL.
                constexpr uint32_t delays[] = {3000, 15000, 60000};
                if (sweep_failures_ < 3)
                    next_sweep_ = now_ + std::min(delays[sweep_failures_++], cfg_.sms_sweep_ms);
                return;
            }
            sweep_failures_ = 0;
            for (const SmsEntry& e : p.sms) {
                if (e.pdu.empty() || e.hdr.index < 1) continue;
                if (e.hdr.stat != 0 && e.hdr.stat != 1) continue;
                const uint16_t idx = static_cast<uint16_t>(e.hdr.index);
                handleSms(idx, e);
            }
            if (!p.lines.empty()) next_sweep_ = now_ + 5000;
            return;
        }
        case Cmd::Cmgd:
            deletes_.erase(std::remove(deletes_.begin(), deletes_.end(), static_cast<uint16_t>(c.arg)), deletes_.end());
            if (!r.ok()) warn(Warning::SmsDeleteFailed, c.arg);
            return;
        case Cmd::Cmgs: {
            int32_t mr = -1;
            const bool ok = r.ok() && p.submitted && !p.cancelled && p.lines.size() == 1 &&
                            at::parseCmgs(p.lines.front(), mr);
            if (!ok) {
                if (recoverRejectedSms(c, r, p)) return;
                int32_t reason = -1;
                std::string stage;
                const char* phase = p.submitted ? " after data" : " before data";
                if (p.cancelled) {
                    reason = -2;
                    stage = "CMGS: no prompt, ESC";
                } else if (p.submitted && (r.final == at::Final::None || r.ok())) {
                    reason = -3;
                    stage = r.ok() ? "CMGS: no valid reference" : "CMGS: final timeout";
                } else if (r.final == at::Final::CmsError && r.code >= 0) {
                    reason = r.code;
                    stage = "CMGS: CMS " + std::to_string(reason) + phase;
                } else if (r.final == at::Final::CmeError && r.code >= 0) {
                    reason = -5;
                    stage = "CMGS: CME " + std::to_string(r.code) + phase;
                } else {
                    stage = std::string(r.ok() ? "CMGS: early OK" : "CMGS: ERROR") + phase;
                }
                const bool uncertain = p.submitted && (p.sms_reference_seen || reason == -3 ||
                                                        reason == 332 || reason == 500);
                rejectSms(c, reason, reason == -5 ? r.code : 0, uncertain, stage);
                if (reason == 332 && p.submitted && !p.sms_reference_seen && !p.cancelled && a7682e_)
                    smsPathTimeout();
            } else {
                const auto stage = "CMGS " + std::to_string(c.part) + "/" + std::to_string(c.parts) +
                                   (c.arg == 304 ? ": accepted (alt)" : c.arg == 305 ? ": accepted (PDU)" : ": accepted");
                diagnostic(1, stage);
                if (c.part == c.parts) {
                    ModemEvent e;
                    e.type = ModemEvent::Type::SmsSent;
                    e.id = c.client;
                    e.value = c.parts;
                    e.value2 = mr;
                    e.text = stage;
                    emit(e);
                }
            }
            return;
        }
        case Cmd::Dial:
        case Cmd::Answer:
            if (p.cancelled || call_.local_hangup || !inCall()) return;
            if (state_ == ModemState::Active) {
                // Some modems report BEGIN before the command's final result.
                // A late error still requires reconciliation, never another ATD.
                if (!r.ok() && !queued(Cmd::Clcc)) push(make(Cmd::Clcc), true);
                return;
            }
            if (state_ != (c.kind == Cmd::Dial ? ModemState::Outgoing : ModemState::Incoming)) return;
            if (r.ok()) {
                if (c.kind == Cmd::Answer) activateCall();
                else {
                    if (call_.phase == CallPhase::Dialing) {
                        // TS 27.007 §10.1.28 describes the configured UE mode,
                        // not whether the current cell can complete fallback.
                        // In either case only a matching CLCC can confirm it.
                        const bool ps = eps_mode_ == '0' || eps_mode_ == '3';
                        diagnostic(2, !call_.confirm_via_clcc ? "ATD OK" :
                                      ps ? "ATD OK / PS mode / wait CLCC" : "ATD OK / wait CLCC");
                    }
                    callAudio(true);
                }
                return;
            }
            if (mux_active_ && c.kind == Cmd::Answer && r.final == at::Final::NoCarrier) {
                // PPP may have closed while ATA was pending. A matching
                // active CLCC row confirms the answer. Never send ATA twice.
                diagnostic(2, "ATA / verify voice after data close");
                if (!queued(Cmd::Clcc)) push(make(Cmd::Clcc), true);
                return;
            }
            if (r.final == at::Final::None) {
                // A missing final result does not prove that the call has ended.
                // Ask for its state without ever originating a second call.
                call_.cause = "timeout";
                diagnostic(2, c.kind == Cmd::Dial ? "ATD timeout" : "ATA timeout");
                if (!queued(Cmd::Clcc)) push(make(Cmd::Clcc), true);
                return;
            }
            switch (r.final) {
                case at::Final::CmeError: call_.cause = "CME"; break;
                case at::Final::NoCarrier: call_.cause = "NO CARRIER"; break;
                case at::Final::Busy: call_.cause = "BUSY"; break;
                case at::Final::NoAnswer: call_.cause = "NO ANSWER"; break;
                default: call_.cause = "ERROR"; break;
            }
            if (r.final == at::Final::Busy) endCall(CallEndReason::Busy);
            else if (r.final == at::Final::NoAnswer) endCall(CallEndReason::NoAnswer);
            else if (r.final == at::Final::NoCarrier && c.kind == Cmd::Answer) endCall(CallEndReason::Missed);
            else endCall(CallEndReason::Failed, -1, r.final == at::Final::CmeError ? r.code : -1);
            return;
        case Cmd::Hangup:
            if (p.cancelled || !inCall()) return;
            if (r.ok()) {
                endCall(state_ == ModemState::Incoming ? CallEndReason::Rejected : CallEndReason::LocalHangup);
            } else {
                // Never hide a potentially live microphone after an unsuccessful CHUP.
                call_.local_hangup = false;
                diagnostic(2, r.final == at::Final::None ? "CHUP timeout" : "CHUP ERROR");
                warn(Warning::HangupFailed, r.code);
                if (!queued(Cmd::Clcc)) push(make(Cmd::Clcc), true);
            }
            return;
        case Cmd::Clcc:
            if (!p.cancelled) clccResult(p, r.ok());
            return;
        case Cmd::Ceer:
            if (!inCall() && r.ok() && !p.lines.empty()) {
                std::string_view report;
                if (at::afterPrefix(p.lines.front(), "+CEER:", report)) {
                    // Copy only the numeric cause to the diagnostic channel.
                    // A late CEER must not overwrite progress of a later call.
                    auto cause = report;
                    if (!cause.empty() && cause.front() == '"') cause.remove_prefix(1);
                    const size_t digits = std::min(cause.size(), cause.find_first_not_of("0123456789"));
                    if (!c.payload.empty() && digits > 0 && digits <= 4 &&
                        (digits == cause.size() || cause[digits] == ' ' || cause[digits] == '"'))
                        diagnostic(2, c.payload + " / CEER " + std::string(cause.substr(0, digits)));
                    ModemEvent e;
                    e.type = ModemEvent::Type::Warning;
                    e.warning = Warning::CallError;
                    e.value = -1;
                    e.text = sanitizeForDisplay(report, 80);
                    emit(e);
                }
            }
            return;
        case Cmd::Vts:
            if (!p.cancelled && !r.ok()) warn(Warning::DtmfFailed, r.code);
            return;
        case Cmd::Cmut:
            if (r.ok()) mic_maybe_muted_ = c.arg != 0;
            if (!p.cancelled) warn(r.ok() ? Warning::MuteApplied : Warning::MuteFailed, c.arg);
            return;
        case Cmd::Clvl:
            if (!p.cancelled) warn(r.ok() ? Warning::VolumeApplied : Warning::VolumeUnsupported, c.arg);
            return;
        case Cmd::Cpof:
            // An OK means the command was accepted. MAX has no STATUS GPIO
            // on the MCU. Keep the SGM6609 enabled for the shutdown interval.
            if (cfg_.power_down_guard_ms) {
                if (!r.ok()) diagnostic(0, "CPOF / unconfirmed");
                draining_power_ = true;
                power_cut_at_ = now_ + cfg_.power_down_guard_ms;
                return;
            }
            hardOff();
            setState(ModemState::Off);
            log("power off");
            return;
        case Cmd::MarkSimCheck:
        case Cmd::MarkInitDone:
        case Cmd::MarkMuxReady:
        case Cmd::MarkSweep:
            return;
    }
}

void Modem::beginInit(bool echoSent) {
    // The host may have rebooted while the modem stayed in framed mode.
    // Select the URC port before queuing any initialization commands.
    if (d_.uart.retainedMux()) mux_active_ = true;
    boot_ = BootPhase::Init;
    if (!echoSent || !idle_recovery_) consecutive_timeouts_ = 0;
    if (!echoSent) {
        push(make(Cmd::EchoOff));
        // A RING just after the warm AT result can span UART reads.
        // Leave the normal ATE0 in flight and defer the rest of init
        // until its final result, or until a late call has ended.
        if (idle_recovery_) return;
    }
    idle_silent_ = idle_recovery_ = false;
    push(make(Cmd::Cmee));
    if (!cfg_.allow_sleep) push(make(Cmd::Csclk));
    if (cfg_.cmux && !mux_active_) push(make(Cmd::CmuxEnable));
    else push(make(Cmd::Catr));
    push(make(Cmd::Cgmr));
    push(make(Cmd::Cgmm));
    push(make(Cmd::CpinQuery));
}

void Modem::cpinResult(const Result& r, const Pending& p) {
    at::PinState st = at::PinState::Other;
    const bool have = r.ok() && !p.lines.empty() && at::parseCpin(p.lines.front(), st);
    const bool booting = state_ == ModemState::Booting;
    if (r.final == at::Final::CmeError && (r.code == 11 || r.code == 12)) {
        fail(r.code == 11 ? ErrorReason::SimPinRequired : ErrorReason::SimPukRequired);
        return;
    }
    if (have && st == at::PinState::Ready) {
        cpin_retry_ = false;
        sim_retries_ = 0;
        sim_failure_retries_ = 0;
        if (booting || state_ == ModemState::NoSim || simError()) {
            if (!booting) setState(ModemState::Booting);
            pushSimInit();
        }
        return;
    }
    if (have && st == at::PinState::Other && (p.lines.front() == "+CPIN: NOT INSERTED" ||
                                              p.lines.front() == "+CPIN: SIM NOT INSERTED")) {
        simRemoved();
        return;
    }
    if (have) {
        switch (st) {
            case at::PinState::SimPin:
                fail(ErrorReason::SimPinRequired);
                return;
            case at::PinState::SimPuk:
                fail(ErrorReason::SimPukRequired);
                return;
            case at::PinState::NotReady:
                break;
            default:
                fail(ErrorReason::SimFailure);
                return;
        }
    }

    if (r.final == at::Final::CmeError && r.code == 10) {
        simRemoved();
        return;
    }
    if (state_ == ModemState::NoSim) return;

    const bool settling = (booting || simError()) && r.final == at::Final::CmeError && r.code == 13;
    if (settling) {
        if (++sim_failure_retries_ > cfg_.sim_failure_boot_retries) {
            fail(ErrorReason::SimFailure);
            return;
        }
        cpin_retry_ = true;
        cpin_retry_at_ = now_ + cfg_.sim_busy_retry_ms;
        return;
    }
    if (r.final == at::Final::CmeError && r.code != 14 && r.code != -1) {
        fail(ErrorReason::SimFailure);
        return;
    }
    if (++sim_retries_ > cfg_.sim_busy_retries) {
        fail(ErrorReason::SimFailure);
        return;
    }
    cpin_retry_ = true;
    cpin_retry_at_ = now_ + cfg_.sim_busy_retry_ms;
}

void Modem::simRemoved() {
    if (powering_off_ || state_ == ModemState::Off || recoverable()) return;
    pdpInterrupt();
    pdp_seen_ = pdp_radio_error_ = dial_reboot_ = false;
    clearVoiceDiagnostics();
    interruptedCall("SIM lost", CallEndReason::Remote);
    cancelSms();
    // Discard the result of the previous SIM's AT operation, while still consuming its final.
    if (pending_.active && pending_.cmd.kind != Cmd::CmuxEnable) pending_.sim_invalidated = true;
    queue_.clear();
    cpin_retry_ = false;
    sim_retries_ = sim_failure_retries_ = 0;
    registered_ = digest_valid_ = cpms_known_ = false;
    ims_reads_left_ = 0;
    sms_path_tried_ = false;
    sms_selected_ = sms_original_ = -1;
    radio_mode_ = radio_tech_ = fdn_ = sms_mo_ = sms_bearer_ = supply_ = "?";
    iccid_.clear();
    imsi_.clear();
    creg_ = cereg_ = 4;
    reported_creg_ = reported_cereg_ = -1;
    ims_registered_ = ims_config_ = -1;
    ims_caps_ = ims_supported_ = -1;
    access_report_due_ = cell_refresh_ = false;
    boot_ = BootPhase::None;
    setState(ModemState::NoSim);
    next_nosim_poll_ = now_ + cfg_.nosim_poll_ms;
    onRegistration();
    voiceStatus();
}

void Modem::pushSimInit() {
    push(make(Cmd::Ccid));
    push(make(Cmd::Cimi));
    push(make(Cmd::MarkSimCheck));
    push(make(Cmd::CmgfQuery));
    push(make(Cmd::CscaQuery));
    push(make(Cmd::CnmiQuery));
    push(make(Cmd::ClipQuery));
    push(make(Cmd::AutoAnswerOff));
    push(make(Cmd::ClccReport));
    push(make(Cmd::CtzuQuery));
    push(make(Cmd::CscbQuery));
    push(make(Cmd::Ctzr));
    push(make(Cmd::Csdvc));
    push(make(Cmd::Cfgri));
    push(make(Cmd::Curcd));
    push(make(Cmd::CregSet));
    push(make(Cmd::CeregSet));
    push(make(Cmd::CpmsQuery));
    push(make(Cmd::ClvlRange));
    if (!push(make(Cmd::MarkInitDone))) fail(ErrorReason::InitFailed);
    push(make(Cmd::Clcc));
}

void Modem::simCheck() {
    ModemEvent e;
    e.type = ModemEvent::Type::SimChecked;
    if (iccid_.empty() && imsi_.empty()) {
        pdpInterrupt();
        digest_valid_ = false;
        warn(Warning::SimIdentityUnavailable);
        return;
    }

    std::string in = "jacce-sim-v1\n" + iccid_ + "\n" + imsi_;
    sha256(reinterpret_cast<const uint8_t*>(in.data()), in.size(), current_digest_.bytes);
    digest_valid_ = true;
    SimDigest stored;
    if (!d_.sim.load(stored)) {
        e.sim_first_seen = true;
        d_.sim.save(current_digest_);
    } else if (std::memcmp(stored.bytes, current_digest_.bytes, sizeof stored.bytes) != 0) {
        e.sim_changed = true;
    }
    emit(e);
    sim_changed_ = e.sim_changed;
    if (pdp_.await_identity) {
        if (pdp_.sim_removed || std::memcmp(pdp_seen_sim_.bytes, current_digest_.bytes, sizeof current_digest_.bytes)) {
            pdpInterrupt();
        } else {
            pdpFinish(!pdp_radio_error_ && pdp_.valid, pdp_.label.c_str());
        }
    }
}

void Modem::acknowledgeSimChange() {
    if (digest_valid_) d_.sim.save(current_digest_);
}

void Modem::initDone() {
    if (state_ != ModemState::Booting) return;
    boot_ = BootPhase::None;
    error_backoff_ms_ = 0;
    mux_ready_ = mux_active_;
    setState(ModemState::Registering);
    next_reg_poll_ = now_;
    log("init done");
    // A missing network must not leave the UI stuck on "CHECKING".
    if (cfg_.auto_pdp && a7682e_ && !queued(Cmd::ImsReg)) push(make(Cmd::ImsReg));
    if (digest_valid_ && cfg_.auto_pdp && a7682e_ &&
        (!pdp_seen_ || std::memcmp(pdp_seen_sim_.bytes, current_digest_.bytes, sizeof current_digest_.bytes))) {
        dial_reboot_ = pdp_retried_ = pdp_after_attach_ = false;
        pdp_seen_sim_ = current_digest_;
        pdp_seen_ = true;
        beginPdp(false, {}, sim_changed_);
    }
}

void Modem::refreshNetwork() {
    if (powering_off_ || simError() || state_ == ModemState::NoSim) return;
    if (a7682e_ && registered_) cell_refresh_ = true;
    for (Cmd k : {Cmd::CregQuery, Cmd::CeregQuery, Cmd::Csq, Cmd::ImsConfig, Cmd::ImsReg}) {
        if (!queued(k)) push(make(k));
    }
    requestVoiceDiagnostics();
}

void Modem::requestVoiceDiagnostics() {
    if (!a7682e_ || (cereg_ != 1 && cereg_ != 5) || powering_off_) return;
    voice_reads_left_ = 3;
    vops_ = ims_available_ = '?';
}

void Modem::clearVoiceDiagnostics() {
    if (!a7682e_) return;
    voice_reads_left_ = 0;
    voice_plmn_.clear();
    vops_ = ims_available_ = eps_mode_ = '?';
    const auto probe = [](const Command& c) {
        return c.kind == Cmd::ImsNetwork || c.kind == Cmd::ImsAvailable || c.kind == Cmd::EpsMode;
    };
    // Drain any in-flight reply but never show its data on a new attachment.
    if (pending_.active && probe(pending_.cmd)) pending_.sim_invalidated = true;
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(), probe), queue_.end());
    diagnostic(10, "");
}

void Modem::readOperator() {
    // COPS mode 3 changes the response format only. Always restore the name
    // format. No operator selection and no IMSI-derived carrier assumptions.
    if (queued(Cmd::CopsQuery) || queued(Cmd::NumericQuery)) return;
    if (queue_.size() + (a7682e_ ? 4u : 2u) > cfg_.queue_capacity) return;
    const bool refresh = operator_refresh_;
    operator_refresh_ = false;
    if (a7682e_) {
        push(make(Cmd::NumericFormat));
        push(make(Cmd::NumericQuery));
    }
    auto fmt = make(Cmd::CopsFormat);
    auto name = make(Cmd::CopsQuery);
    if (refresh || a7682e_) fmt.timeout_ms = name.timeout_ms = 3000;
    push(std::move(fmt));
    push(std::move(name));
}

void Modem::readRadio() {
    // Query only on explicit status refresh. Do not select a RAT, write
    // an SMSC, change IMS profiles or use a PIN/PIN2 for this operation.
    for (Cmd k : {Cmd::AccessTech, Cmd::RadioMode, Cmd::Supply, Cmd::FdnRead, Cmd::SmsServices, Cmd::SmsBearer})
        if (!queued(k)) push(make(k));
}

bool Modem::imsVoicePossible() const {
    // TS 27.007 §8.71: registration can be for SMS alone. Bit 0 of
    // ext_info advertises MMTEL voice. The field is optional. A missing
    // field or a zero placeholder is reported as unknown by imsCapabilities.
    return ims_registered_ == 1 && (ims_caps_ < 0 || (ims_caps_ & 1));
}

void Modem::reportCell(const at::ServingCell& cell) {
    radio_tech_ = *cell.tech ? cell.tech : "?";
    diagnostic(14, cell.tech, cell.lte_band);
    diagnostic(18, "", cell.rsrp, cell.rsrq_x2);
}

void Modem::voiceAvailability() {
    if (ims_config_ >= 0 || ims_registered_ >= 0) ims_supported_ = 1;
    int available = -1;
    if (cereg_ == 1 || cereg_ == 5) {
        const bool capsVoice = ims_caps_ >= 0 && (ims_caps_ & 1);
        const bool noVoice = ims_caps_ >= 0 && !capsVoice;
        if (ims_registered_ == 0) available = 0;
        else if (ims_registered_ == 1) {
            // A switch and VoPS are not registration or a proven voice
            // service. Contradictory samples are deliberately inconclusive.
            const bool positive = capsVoice || ims_available_ == '1';
            const bool negative = noVoice || ims_available_ == '0';
            if (negative && !positive) available = 0;
            if (positive && !negative && ims_config_ != 0 && vops_ != '0' && !voice_reads_left_) available = 1;
        }
    }
    diagnostic(16, "", ims_supported_, available);
}

void Modem::voiceStatus() {
    // The modem can lose voice capability after ATD but before BEGIN.
    // Keep an already issued call alive, without inferring an active leg.
    if (state_ == ModemState::Outgoing && call_.setup_sent && call_.ims_checked &&
        !imsVoicePossible()) call_.confirm_via_clcc = true;
    if (cfg_.auto_pdp && a7682e_ && !pdp_.cycling && !pdp_radio_error_)
        diagnostic(13, ims_registered_ == 1 ? "IMS YES" : ims_registered_ == 0 ? "IMS NO" : "IMS ?");
    ModemEvent e;
    e.type = ModemEvent::Type::VoiceService;
    e.value = ims_config_;
    e.value2 = ims_registered_;
    e.id = ims_registered_ == 1 && ims_caps_ >= 0 ? uint32_t(1 + ims_caps_) : 0;
    e.text = revision_;
    emit(e);
    voiceAvailability();
}

void Modem::registrationReport(bool cs, const at::Reg& reg) {
    if (reg.stat == 3 && ((cs ? creg_ : cereg_) != 3 || reg.reject_cause >= 0)) {
        std::string cause = cs ? "CREG 3" : "CEREG 3";
        if (reg.reject_cause >= 0)
            cause += std::string(reg.cause_type == 0 ? " / EMM " : " / OEM ") + std::to_string(reg.reject_cause);
        diagnostic(17, cause);
    }
    (cs ? creg_ : cereg_) = reg.stat;
    onRegistration();
}

void Modem::onRegistration() {
    const bool reg = creg_ == 1 || creg_ == 5 || creg_ == 9 || creg_ == 10 ||
                     cereg_ == 1 || cereg_ == 5 || creg_ == 6 || creg_ == 7 ||
                     cereg_ == 6 || cereg_ == 7;
    const bool roaming = creg_ == 5 || creg_ == 10 || cereg_ == 5 || creg_ == 7 || cereg_ == 7;
    // A GSM registration can keep the state Idle across an EPS detach /
    // reattach. A previous IMS result then belongs to a different bearer.
    const auto eps = [](int v) { return v == 1 || v == 5; };
    // CS can keep us registered across an EPS detach. A serving-network
    // change then bypasses the usual Registering -> Idle initialization.
    const auto csArea = [](int v) {
        return (v == 1 || v == 6 || v == 9) ? 1 : (v == 5 || v == 7 || v == 10) ? 2 : 0;
    };
    const bool csChanged = !eps(cereg_) && csArea(creg_) && csArea(reported_creg_) &&
                           csArea(creg_) != csArea(reported_creg_);
    // At initial attach, CREG may already have queued the first operator read.
    const bool epsChanged = eps(cereg_) && reported_cereg_ != cereg_ &&
                            (eps(reported_cereg_) || !queued(Cmd::NumericQuery) ||
                             (pending_.active && pending_.cmd.kind == Cmd::NumericQuery));
    if (a7682e_ && (reg != registered_ || csChanged ||
                     (reported_cereg_ != cereg_ && (eps(cereg_) || eps(reported_cereg_))))) {
        // A late sample belongs to the previous RAT, even if CS kept us Idle.
        if (pending_.active && (pending_.cmd.kind == Cmd::Cpsi || pending_.cmd.kind == Cmd::AccessTech ||
                                pending_.cmd.kind == Cmd::Csq))
            pending_.sim_invalidated = true;
        // As with periodic samples, keep optional serving-cell traffic out
        // of a resumed CMUX session. Explicit diagnostics remain available.
        cell_refresh_ = reg && !mux_active_;
        if (!reg) access_report_due_ = false;
        sample_lte_ = false;
        reportCell({});
    }
    if (a7682e_ && registered_ && (!reg || csChanged || epsChanged)) {
        // Drain the old query, including the format restoration. Coalesce
        // changes until the command channel is idle on the new network.
        if (pending_.active && (pending_.cmd.kind == Cmd::NumericQuery ||
                                pending_.cmd.kind == Cmd::CopsQuery))
            pending_.sim_invalidated = true;
        operator_refresh_ = true;
        diagnostic(7, "");
        ModemEvent op;
        op.type = ModemEvent::Type::Operator;
        emit(op);
    }
    if (a7682e_ && reported_cereg_ != cereg_ && (eps(reported_cereg_) || eps(cereg_))) {
        if (eps(reported_cereg_)) {
            clearVoiceDiagnostics();
            if (!eps(cereg_) && state_ == ModemState::Outgoing && call_.setup_sent &&
                !call_.incoming && !call_.eps_lost && !call_.local_hangup) {
                call_.eps_lost = true;
                diagnostic(11, "ATD / EPS lost / CEREG " + std::to_string(cereg_));
            }
        }
        if (eps(cereg_)) requestVoiceDiagnostics();
    }
    // A direct home/roaming transition also invalidates a pending IMS read.
    if (reported_cereg_ >= 0 && reported_cereg_ != cereg_ && (eps(cereg_) || eps(reported_cereg_))) {
        if (pending_.active && (pending_.cmd.kind == Cmd::DialIms || pending_.cmd.kind == Cmd::ImsReg))
            pending_.ims_attachment_changed = true;
        if (state_ == ModemState::Outgoing && !call_.setup_sent) call_.ims_checked = false;
        if (eps(reported_cereg_) && ims_registered_ != -1) {
            ims_registered_ = ims_caps_ = -1;
            voiceStatus();
        }
        if (!eps(cereg_)) {
            ims_reads_left_ = 0;
        } else if ((state_ == ModemState::Idle || inCall()) &&
                   (!queued(Cmd::ImsReg) || (pending_.active && pending_.cmd.kind == Cmd::ImsReg &&
                                             pending_.ims_attachment_changed))) {
            // Initial CREG and CEREG can be consecutive. The queued IMS
            // read covers both domains, even on a modem without CIREG.
            // One fresh query, then the usual bounded retries only if
            // supported. Ignore stale IMS state from the previous attachment.
            ims_reads_left_ = 6;
            next_ims_read_ = now_ + 5000;
        }
    }
    if (reg != registered_ || creg_ != reported_creg_ || cereg_ != reported_cereg_) {
        reported_creg_ = creg_;
        reported_cereg_ = cereg_;
        if (!reg && ims_registered_ == 1) {
            ims_registered_ = -1;
            voiceStatus();
        }
        registered_ = reg;
        if (!reg) cancelSms(SmsStop::NetworkLost);
        ModemEvent e;
        e.type = ModemEvent::Type::Registration;
        e.registered = reg;
        e.roaming = roaming;
        e.value = creg_;
        e.value2 = cereg_;
        emit(e);
    }
    if (pdp_after_attach_ && eps(cereg_) && digest_valid_ && !pdp_.busy &&
        (state_ == ModemState::Registering || state_ == ModemState::Idle)) {
        pdp_after_attach_ = false;
        pdp_retried_ = true;
        if (!mux_active_ && !queued(Cmd::CmuxEnable) && !queued(Cmd::Ussd) &&
            !queued(Cmd::SimAttempts) && !queued(Cmd::AutoNetwork) && !queued(Cmd::ImsEnable))
            beginPdp(false, {}, sim_changed_);
    }
    if (reg && state_ == ModemState::Registering) {
        setState(ModemState::Idle);
        readOperator();
        if (a7682e_) {
            if (!queued(Cmd::ImsProfile)) push(make(Cmd::ImsProfile));
            if (!queued(Cmd::ImsReport)) push(make(Cmd::ImsReport));
            if (!queued(Cmd::SimProvider)) push(make(Cmd::SimProvider));
            for (Cmd k : {Cmd::AccessTech, Cmd::RadioMode, Cmd::Supply, Cmd::SmsBearer}) {
                if (queued(k)) continue;
                auto read = make(k);
                if (k == Cmd::AccessTech) read.arg = 1;
                push(std::move(read));
            }
        }
        push(make(Cmd::Csq));
        push(make(Cmd::Cclk));
        push(make(Cmd::MarkSweep));
        if (!queued(Cmd::ImsConfig)) push(make(Cmd::ImsConfig));
        if (!queued(Cmd::ImsReg)) push(make(Cmd::ImsReg));
        // LTE attachment can precede IMS registration by several seconds.
        ims_reads_left_ = 5;
        next_ims_read_ = now_ + 5000;
        next_csq_ = now_ + cfg_.csq_poll_ms;
        next_signal_ = now_ + cfg_.signal_poll_ms;
    } else if (!reg && state_ == ModemState::Idle) {
        setState(ModemState::Registering);
        next_reg_poll_ = now_ + cfg_.reg_poll_ms;
    }
}

void Modem::requestSmsRescan() {
    // Registration and call release already arrange their own sweep. Advance
    // only a later deadline, including across a millisecond counter wrap.
    if (powering_off_ || state_ != ModemState::Idle || queued(Cmd::Cmgl)) return;
    const uint32_t now = d_.clock.nowMs();
    if (int32_t(next_sweep_ - now) > int32_t(kSmsRescanDelayMs))
        next_sweep_ = now + kSmsRescanDelayMs;
}

void Modem::startSweep() {
    if (state_ != ModemState::Idle || queued(Cmd::Cmgl)) return;
    if (ri_scan_pending_) {
        last_ri_scan_ = now_;
        ri_scan_sent_ = true;
        ri_scan_pending_ = false;
    }
    // A full queue must not turn a missed CMTI into a ten-minute delay.
    next_sweep_ = now_ + (push(make(Cmd::Cmgl)) ? cfg_.sms_sweep_ms : kSmsRescanDelayMs);
}

void Modem::handleSms(uint16_t index, const SmsEntry& e, bool direct) {
    const uint64_t hash = fnv1a64(reinterpret_cast<const uint8_t*>(e.pdu.data()), e.pdu.size());
    if (concat_.holdsIndex(index)) return;

    if (std::find(deletes_.begin(), deletes_.end(), index) != deletes_.end()) return;
    SmsPdu pdu;
    const PduError err = decodePdu(e.pdu, e.hdr.length, pdu);
    // A damaged or partial UART read is not a durable copy of this SIM slot.
    // Retry on a subsequent sweep, without deleting the original.
    if (err == PduError::LengthMismatch || err == PduError::Truncated || err == PduError::BadHex ||
        err == PduError::TooLong || err == PduError::BadSmscLength) {
        warn(Warning::SmsReadFailed, index);
        if (direct) requestSmsRescan();
        return;
    }
    if (err != PduError::None || pdu.type != SmsPdu::Type::Deliver) {
        warn(Warning::SmsUndecodable, static_cast<int32_t>(err));
        AssembledSms m;
        m.sim_indices.push_back(index);
        m.dedup_key = hash;
        storeAndDelete(m, true, e.pdu);
        return;
    }
    std::vector<AssembledSms> ready;
    concat_.add(pdu, index, hash, now_, ready);
    for (const AssembledSms& m : ready) storeAndDelete(m, false, std::string());
}

void Modem::storeAndDelete(const AssembledSms& m, bool undecodable, const std::string& raw) {
    StoredSms s;
    s.sender = m.sender_alnum ? sanitizeForDisplay(m.sender, 64) : m.sender;
    s.sender_alnum = m.sender_alnum;
    s.text = m.text;
    s.sent_utc = m.scts.valid ? m.scts.utc : 0;
    s.tz_quarters = static_cast<int16_t>(m.scts.valid ? m.scts.tz_quarters : 0);
    s.parts_total = m.parts_total;
    s.parts_present = m.parts_present;
    s.incomplete = m.incomplete;
    s.binary = m.binary;
    s.undecodable = undecodable;
    s.flash = m.flash;
    s.data = m.data;
    if (undecodable) s.raw_pdu_hex = raw;
    s.dedup_key = m.dedup_key;

    const bool durable = d_.sms.store(s);
    if (!durable) {

        ModemEvent e;
        e.type = ModemEvent::Type::SmsStoreFailed;
        e.value = m.sim_indices.empty() ? 0 : m.sim_indices.front();
        emit(e);
        log("sms store failed; kept on SIM");
    }
    if (durable && d_.sms.releaseStoredSlots()) for (uint16_t idx : m.sim_indices) {
        if (std::find(deletes_.begin(), deletes_.end(), idx) != deletes_.end()) continue;
        Command c = make(Cmd::Cmgd);
        c.text = "AT+CMGD=" + std::to_string(idx);
        c.arg = idx;
        if (push(c)) deletes_.push_back(idx);
    }
    ModemEvent e;
    e.type = ModemEvent::Type::SmsReceived;
    e.id = m.sim_indices.empty() ? 0 : m.sim_indices.front();
    e.sms_durable = durable;
    e.sms_dedup_key = s.dedup_key;
    e.number = s.sender_alnum ? s.sender : displayNumber(s.sender);
    e.sender_alnum = s.sender_alnum;
    e.text = sanitizeForDisplay(s.text);
    e.utc = s.sent_utc;
    e.tz_quarters = s.tz_quarters;
    e.value = s.parts_present;
    e.value2 = s.parts_total;
    e.flag = s.incomplete;
    if (s.undecodable) e.warning = Warning::SmsUndecodable;
    emit(e);
}

// +CMS 332 is a network timeout. The old message may have reached the SMSC.
// Never queue another CMGS or write the SMSC. Read the carrier preference
// without changing it in production. Persistence varies by modem firmware.
void Modem::smsPathTimeout() {
    if (powering_off_ || supply_alarm_ || hold_awake_ || state_ != ModemState::Idle ||
        !registered_ || queued(Cmd::Cmgs) || queued(Cmd::SmsPathRead) || queued(Cmd::SmsPathSet)) {
        diagnostic(8, "332 / unchanged");
        return;
    }
    if (!cfg_.adapt_sms_bearer) {
        diagnostic(8, "332 / CGSMS unchanged");
        if (!queued(Cmd::SmsBearer)) push(make(Cmd::SmsBearer));
        if (!queued(Cmd::CscaQuery)) push(make(Cmd::CscaQuery));
        refreshNetwork();
        return;
    }
    if (sms_path_tried_ && sms_selected_ < 0) return;
    diagnostic(8, "332 / checking CGSMS");
    if (!push(make(Cmd::SmsPathRead), true)) diagnostic(8, "332 / busy");
    refreshNetwork();
    if (!queued(Cmd::CscaQuery)) push(make(Cmd::CscaQuery));
}

void Modem::checkSmsPath(const Command& c, const Result& r, Pending& p) {
    std::string_view body;
    const bool answer = r.ok() && p.lines.size() == 1 && c.prefix &&
                        at::afterPrefix(p.lines.front(), c.prefix, body);
    if (c.kind == Cmd::SmsPathSet) {
        auto check = make(Cmd::SmsPathVerify);
        check.arg = c.arg;
        if (r.final != at::Final::None && push(std::move(check), true)) return;
        diagnostic(8, "332 / CGSMS unconfirmed");
        return;
    }
    if (c.kind == Cmd::SmsPathVerify) {
        if (answer && body == std::to_string(c.arg)) {
            sms_bearer_ = std::string(body);
            sms_selected_ = c.arg == sms_original_ ? -1 : c.arg;
            diagnostic(5, "FDN=" + fdn_ + " MO=" + sms_mo_ + " SMS=" + sms_bearer_);
            diagnostic(8, std::string(sms_selected_ < 0 ? "332 / restored CGSMS " : "332 / next SMS CGSMS ") + sms_bearer_);
        } else diagnostic(8, "332 / CGSMS unconfirmed");
        return;
    }
    if (!answer || p.sms_reference_seen || !a7682e_ || supply_alarm_ || hold_awake_ || !registered_ ||
        state_ != ModemState::Idle || queued(Cmd::Cmgs) || !digest_valid_) {
        diagnostic(8, "332 / unchanged");
        return;
    }
    if (c.kind == Cmd::SmsPathRead) {
        if ((body == "2" || body == "3") && (!sms_path_tried_ || body == std::to_string(sms_selected_))) {
            auto test = make(Cmd::SmsPathTest);
            test.arg = body[0] - '0';
            if (push(std::move(test), true)) return;
        }
    } else if (c.kind == Cmd::SmsPathTest) {
        // Require an explicit capability response for both preferences.
        std::string caps;
        for (char ch : body) if (ch != ' ' && ch != '\t') caps += ch;
        if (caps == "(0-3)" || caps == "(0,1,2,3)" || caps == "(2,3)" || caps == "(2-3)") {
            const int to = sms_path_tried_ ? sms_original_ : 5 - c.arg;
            if (to == 2 || to == 3) {
                if (!sms_path_tried_) sms_original_ = c.arg;
                sms_path_tried_ = true;
                sms_selected_ = -1;
                auto set = make(Cmd::SmsPathSet);
                set.text = "AT+CGSMS=" + std::to_string(to);
                set.arg = to;
                if (push(std::move(set), true)) return;
            }
        }
    }
    diagnostic(8, "332 / unchanged");
}

void Modem::rejectSms(const Command& c, int32_t reason, int32_t cme, bool uncertain, const std::string& stage) {
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(), [&](const Command& q) {
        return q.kind == Cmd::Cmgs && q.client == c.client;
    }), queue_.end());
    ModemEvent e;
    e.type = ModemEvent::Type::SmsSendFailed;
    e.id = c.client;
    e.value = reason;
    e.value2 = cme;
    e.text = stage;
    e.flag = uncertain || c.part > 1;
    diagnostic(1, stage);
    emit(e);
}

bool Modem::recoverRejectedSms(const Command& c, const Result& r, const Pending& p) {
    // SIMCom A76XX, CMS 304 = invalid PDU parameter, CMS 305 = invalid
    // text parameter. No retry on network errors, timeout, cancellation,
    // a reference of any kind or a command already using the alternate form.
    if (p.cancelled || p.sms_reference_seen || !p.lines.empty() || c.arg != 0 ||
        state_ != ModemState::Idle || !registered_ || powering_off_) return false;
    const bool cms = r.final == at::Final::CmsError;
    if (!p.submitted && queue_.size() + 2 <= cfg_.queue_capacity) {
        const bool busy = cfg_.recover_sms_before_prompt &&
            ((cms && r.code == 314) || (r.final == at::Final::CmeError && r.code == 14));
        const bool checkMode = cfg_.recover_sms_before_prompt && r.final == at::Final::Error;
        if (busy || checkMode || (cms && r.code == 305)) {
            auto guard = make(busy ? Cmd::SmsReadyCheck : checkMode ? Cmd::SmsModeCheck : Cmd::CmgfSet);
            guard.arg = checkMode ? -1 : r.code;
            guard.client = c.client;
            guard.part = c.part;
            Command retry = c;
            retry.arg = guard.arg; // Never recover the same segment twice.
            if (!push(std::move(retry), true) || !push(std::move(guard), true)) return false;
            if (busy) sms_ready_at_ = now_ + cfg_.sim_busy_retry_ms;
            diagnostic(1, busy ? "CMGS: SIM busy, check ready" :
                          checkMode ? "CMGS: ERROR, check mode" : "CMGS: CMS 305, restore PDU");
            return true;
        }
    }
    if (!cms || r.code != 304 || queue_.size() >= cfg_.queue_capacity) return false;
    const auto convert = [this](Command& cmd) {
        SubmitPart part;
        if (!alternateSubmit(cmd.payload, smsc_hex_, part)) return false;
        cmd.payload = std::move(part.hex);
        cmd.text = "AT+CMGS=" + std::to_string(part.tpdu_len);
        cmd.arg = 304;
        return true;
    };
    Command retry = c;
    if (!convert(retry)) return false;
    // Keep the remaining unsent segments of this one request consistent.
    // Previously accepted segments are never enqueued again.
    for (auto& q : queue_) {
        if (q.kind != Cmd::Cmgs || q.client != c.client) continue;
        if (q.part <= c.part || !convert(q)) return false;
    }
    if (!push(std::move(retry), true)) return false;
    diagnostic(1, "CMGS: CMS 304, alternate PDU");
    return true;
}

void Modem::escapeSmsPrompt() {
    reader_.expectPrompt(false);
    pending_.awaiting_prompt = false;
    pending_.deadline = now_ + 2000; // drain ESC final before another command
    const uint8_t esc = kEsc;
    d_.uart.write(&esc, 1);
}

void Modem::cancelSms(SmsStop reason) {
    const bool lost = reason == SmsStop::NetworkLost;
    // A detach invalidates outgoing work, not the SIM storage or the
    // received parts of a message that can finish after reattachment.
    if (!lost) {
        smsc_hex_.clear();
        reads_.clear();
        deletes_.clear();
        concat_ = ConcatAssembler(cfg_.concat);
    }
    const auto smsCmd = [lost](const Command& c) {
        if (c.kind == Cmd::Cmgs || c.kind == Cmd::SmsModeCheck || c.kind == Cmd::SmsReadyCheck ||
            (c.kind == Cmd::CmgfSet && c.arg != 0)) return true;
        return !lost && (c.kind == Cmd::Cmgr || c.kind == Cmd::Cmgl || c.kind == Cmd::Cmgd ||
                         c.kind == Cmd::CscaQuery || c.kind == Cmd::MarkSweep);
    };
    const auto interrupted = [this, lost](const Command& c, bool submitted) {
        ModemEvent e;
        e.type = ModemEvent::Type::SmsSendFailed;
        e.id = c.client;
        e.value = submitted ? -3 : -4;
        e.flag = submitted || c.part > 1;
        e.text = submitted ? "CMGS: interrupted after data" :
                 lost ? "CMGS: network lost before data" : "CMGS: interrupted before data";
        diagnostic(1, e.text);
        emit(e);
    };
    auto& p = pending_;
    const bool sending = p.active && p.cmd.kind == Cmd::Cmgs;
    // Ctrl-Z on the last segment commits the whole request. Its final
    // response remains authoritative even if registration drops in between.
    if (p.active && smsCmd(p.cmd) && !p.sms_invalidated &&
        !(reason != SmsStop::Reset && sending && p.submitted && p.cmd.part == p.cmd.parts)) {
        p.sms_invalidated = true;
        if (sending) {
            interrupted(p.cmd, p.submitted);
            if (p.awaiting_prompt) escapeSmsPrompt();
        }
    }
    // Parts are enqueued together. Report each abandoned request just once,
    // including the case where a different command interrupts two parts.
    const Command* last = sending ? &p.cmd : nullptr;
    for (const auto& c : queue_) {
        if (c.kind != Cmd::Cmgs) continue;
        if (!last || c.client != last->client) interrupted(c, false);
        last = &c;
    }
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(), smsCmd), queue_.end());
}

bool Modem::sendSms(std::string_view number, std::string_view text, uint32_t client_id) {
    now_ = d_.clock.nowMs();
    if (pdp_.busy || powering_off_ || !registered_ || (state_ != ModemState::Idle && !inCall())) return false;
    const auto sameRequest = [client_id](const Command& c) {
        return c.kind == Cmd::Cmgs && c.client == client_id;
    };
    if ((pending_.active && sameRequest(pending_.cmd)) || std::any_of(queue_.begin(), queue_.end(), sameRequest))
        return false;
    std::string n;
    if (!validateDialNumber(number, n) || n.find_first_of("*#") != std::string::npos) return false;
    std::vector<SubmitPart> parts;
    SubmitOptions opt;
    opt.max_parts = cfg_.sms_max_parts;
    opt.concat_ref = next_ref_;
    if (encodeSubmit(n, text, opt, parts) != EncodeError::None) return false;
    if (queue_.size() + parts.size() > cfg_.queue_capacity) {
        warn(Warning::QueueFull, static_cast<int32_t>(Cmd::Cmgs));
        return false;
    }
    if (parts.size() > 1) ++next_ref_;
    // Prioritize an explicit send over a trailing SIM cleanup backlog.
    // Never cut ahead of a call, another SMS, or AT port initialization.
    const size_t oldCount = queue_.size();
    size_t before = oldCount;
    while (before && queue_[before - 1].kind == Cmd::Cmgd) --before;
    for (size_t i = 0; i < parts.size(); ++i) {
        Command c = make(Cmd::Cmgs);
        c.text = "AT+CMGS=" + std::to_string(parts[i].tpdu_len);
        c.payload = std::move(parts[i].hex);
        // TS 27.005 §3.3.1: 00 selects the current modem/SIM SMSC. The
        // cached +CSCA address is not an authoritative routing override.
        c.client = client_id;
        c.part = static_cast<uint8_t>(i + 1);
        c.parts = static_cast<uint8_t>(parts.size());
        if (!push(std::move(c))) {
            while (queue_.size() > oldCount) queue_.pop_back();
            return false;
        }
    }
    if (before < oldCount)
        std::rotate(queue_.begin() + before, queue_.begin() + oldCount, queue_.end());
    diagnostic(1, "CMGS: queued");
    pump();
    return true;
}

bool Modem::inCall() const {
    return state_ == ModemState::Incoming || state_ == ModemState::Outgoing || state_ == ModemState::Active;
}

bool Modem::canTakeIncoming() const {
    if (state_ == ModemState::Idle || state_ == ModemState::Registering) return true;
    if (!idle_recovery_ || supply_alarm_ || powering_off_ || (mux_active_ && !mux_ready_)) return false;
    if (state_ == ModemState::Error) return live_rail_retry_ && error_ == ErrorReason::Unresponsive;
    return state_ == ModemState::Booting &&
           (boot_ == BootPhase::RailSettle || boot_ == BootPhase::FirstProbe ||
            boot_ == BootPhase::KeyRelease || boot_ == BootPhase::Poll ||
            (boot_ == BootPhase::Init && pending_.active && pending_.cmd.kind == Cmd::EchoOff));
}

void Modem::startIncoming() {
    ri_scan_pending_ = false;
    if (pdp_.busy && !pdp_.cycling) pdpInterrupt();
    if (powering_off_) return;
    call_ = Call{};
    // A validated incoming call during the last AT check breaks the
    // previous silence. Leave the probe pending to drain its final result.
    if (state_ == ModemState::Idle && pending_.active && pending_.cmd.kind == Cmd::HealthProbe)
        consecutive_timeouts_ = 0;
    if (idle_recovery_) {
        // Late MT indication wins. Drain any outstanding harmless AT first,
        // so its OK cannot be confused with the user's answer.
        call_.echo_sent = boot_ == BootPhase::Init;
        boot_ = BootPhase::None;
        consecutive_timeouts_ = 0;
        live_rail_retry_ = false;
        call_.resume_init = true;
    }
    call_.incoming = true;
    call_.since = now_;
    diagnostic(11, "");
    diagnostic(2, "MT ringing");
    setState(ModemState::Incoming);
    next_clcc_ = now_ + cfg_.clcc_poll_ms;
    setCallPhase(CallPhase::Incoming);
    if (dtr_high_ && !queued(Cmd::Clcc)) push(make(Cmd::Clcc), true);
}

void Modem::activateCall() {
    if (!inCall() || !call_.setup_sent || call_.local_hangup || call_.phase == CallPhase::Active) return;
    callAudio(true);
    setState(ModemState::Active);
    const bool first = !call_.active_seen;
    if (first) call_.active_since = now_;
    call_.absent = 0;
    call_.cause = nullptr;
    call_.active_seen = true;
    diagnostic(2, call_.incoming ? "ATA active" : "ATD active");
    setCallPhase(CallPhase::Active);
    if (first && clvl_known_) push(make(Cmd::VolumeRead));
    if (first && mic_maybe_muted_) setMute(false);
}

void Modem::setCallPhase(CallPhase ph) {
    if(ph==CallPhase::Active&&call_.phase!=ph){
        call_.session=++serialLeg_;
        if(!call_.session)call_.session=++serialLeg_;
        call_.ambiguous=false;
    }
    call_.phase = ph;
    ModemEvent e;
    e.type = ModemEvent::Type::Call;
    e.call_phase = ph;
    e.number = call_.number;
    emit(e);
}

void Modem::callAudio(bool on) {
    if (call_.audio == on) return;
    call_.audio = on;
    d_.board.setCallAudio(on);
}

void Modem::interruptedCall(const char* cause, CallEndReason why) {
    if (!inCall()) return;
    call_.cause = cause;
    endCall(why, -1, -1, true);
}

void Modem::endCall(CallEndReason why, int32_t seconds, int32_t cme, bool lost) {
    if (!inCall()) return;
    if (call_.local_hangup)
        why = state_ == ModemState::Incoming ? CallEndReason::Rejected : CallEndReason::LocalHangup;
    else if (why == CallEndReason::Remote && state_ == ModemState::Outgoing)
        why = CallEndReason::Failed;
    if (call_.audio) callAudio(false);
    if (seconds < 0) seconds = call_.active_seen ? static_cast<int32_t>((now_ - call_.active_since) / 1000) : 0;
    ModemEvent e;
    e.type = ModemEvent::Type::Call;
    e.call_phase = CallPhase::Ended;
    e.end_reason = why;
    e.number = call_.number;
    e.value = seconds;
    const bool local = !call_.incoming && !call_.setup_sent;
    std::string stage;
    if (why == CallEndReason::LocalHangup || why == CallEndReason::Rejected) {
        stage = call_.local_hangup ? "CHUP" : "Local end";
    } else {
        stage = call_.incoming ? (call_.setup_sent ? "ATA " : "MT ") : local ? "LOCAL / " : "ATD ";
        stage += call_.cause ? call_.cause : (why == CallEndReason::Failed ? "failed" : "end");
        if (cme >= 0 && cme <= 9999) stage += " " + std::to_string(cme);
    }
    diagnostic(2, stage);
    const bool resumeInit = call_.resume_init && !lost && !powering_off_;
    const bool echoSent = call_.echo_sent;
    call_ = Call{};

    const auto callCommand = [](const Command& c) {
        return c.kind == Cmd::Clcc || c.kind == Cmd::Vts || c.kind == Cmd::Cmut || c.kind == Cmd::DialIms || c.kind == Cmd::Dial ||
               c.kind == Cmd::Answer || c.kind == Cmd::Hangup || c.kind == Cmd::Clvl || c.kind == Cmd::VolumeRead;
    };
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(), callCommand), queue_.end());
    // Drain any final response without applying it to the next call.
    if (pending_.active && callCommand(pending_.cmd)) pending_.cancelled = true;
    if (resumeInit) {
        // Refresh SIM and radio state only after the call has ended.
        setState(ModemState::Booting);
        beginInit(echoSent);
    } else if (error_before_call_ != ErrorReason::None) {
        const ErrorReason was = error_before_call_;
        error_before_call_ = ErrorReason::None;
        setState(ModemState::Error, was);
    } else if (nosim_before_call_) {
        nosim_before_call_ = false;
        setState(ModemState::NoSim);
        next_nosim_poll_ = now_ + cfg_.nosim_poll_ms;
    } else {
        setState(registered_ ? ModemState::Idle : ModemState::Registering);
    }
    emit(e);
    if (!powering_off_ && (why == CallEndReason::Failed || why == CallEndReason::Busy ||
                           why == CallEndReason::NoAnswer)) {
        warn(Warning::CallError, cme);
        if (!lost && !local && !queued(Cmd::Ceer)) {
            auto ceer = make(Cmd::Ceer);
            ceer.payload = std::move(stage);
            push(std::move(ceer), true);
        }
    }
    // A listing deferred behind this call will already see the current SIM.
    if (!queued(Cmd::Cmgl)) next_sweep_ = now_;
}

bool Modem::isEmergencyNumber(std::string_view n) { return n == "112"; }

bool Modem::simService(SimAction action,std::string_view code,std::string_view next){
    now_=d_.clock.nowMs();
    if(inCall()||powering_off_||state_==ModemState::Off||state_==ModemState::Booting||state_==ModemState::NoSim||(state_==ModemState::Error&&!simError()))return false;
    if (pdp_.busy) return false;
    if (action == SimAction::AutoApn || action == SimAction::SetApn || action == SimAction::PppIpv4) {
        if (!next.empty() || (action == SimAction::SetApn ? !apn::internet(code) : !code.empty()) ||
            (state_ != ModemState::Idle && state_ != ModemState::Registering) ||
            pending_.active || !queue_.empty() ||
            !beginPdp(true, code, sim_changed_, action == SimAction::PppIpv4)) return false;
    } else if (action == SimAction::EnableIms) {
        // User-confirmed opt-in only, never on a diagnostic read, unknown
        // switch state, a busy modem, an active call or a different model.
        if (!a7682e_ || ims_config_ != 0 || ims_registered_ == 1 || !code.empty() || !next.empty() ||
            state_ != ModemState::Idle || !registered_ || supply_alarm_ || pending_.active ||
            !queue_.empty() || dtr_high_ || waking_ || hold_awake_ || !push(make(Cmd::ImsEnable))) return false;
    } else if (action == SimAction::AutoNetwork) {
        // CNMP is persistent. Require express UI confirmation, a previously
        // observed restriction and a free command channel. Never queue a
        // profile change across a call, another transaction or a SIM swap.
        if (!code.empty() || !next.empty() || (radio_mode_ != "LTE only" && radio_mode_ != "GSM only") ||
            (state_ != ModemState::Idle && state_ != ModemState::Registering) ||
            pending_.active || !queue_.empty() || dtr_high_ || waking_ || hold_awake_) return false;
        if (!push(make(Cmd::AutoNetwork))) return false;
    } else if(action==SimAction::Info){
        if(queued(Cmd::SimAttempts)||queued(Cmd::SimProvider)||queued(Cmd::SimUnlock))return false;
        if(!push(make(Cmd::SimAttempts)))return false;
        if (!simError()) {
            push(make(Cmd::SimProvider));
            if (!queued(Cmd::CscaQuery) && !queued(Cmd::Cmgs)) push(make(Cmd::CscaQuery));
            refreshNetwork();
            readRadio();
            if (a7682e_) {
                readOperator();
                if (cfg_.auto_pdp && digest_valid_ && !queued(Cmd::ApnInfo)) push(make(Cmd::ApnInfo));
                if (!queued(Cmd::RevisionDetail)) push(make(Cmd::RevisionDetail));
                if (!queued(Cmd::ImsProfile)) push(make(Cmd::ImsProfile));
            }
        }
    }else if(action==SimAction::Pin||action==SimAction::Puk){
        const bool puk=action==SimAction::Puk;
        if(!simError()||error_!=(puk?ErrorReason::SimPukRequired:ErrorReason::SimPinRequired)||
           !simDigits(code,puk?8:4,8)||(puk&&!simDigits(next,4,8))||cpin_retry_||queued(Cmd::SimUnlock)||queued(Cmd::CpinQuery))return false;
        auto c=make(Cmd::SimUnlock);c.text="AT+CPIN=\""+std::string(code)+"\"";
        if(puk)c.text+=",\""+std::string(next)+"\"";
        if(!push(std::move(c)))return false;
    }else if(action==SimAction::Ussd){
        if(state_!=ModemState::Idle||!registered_||!validUssd(code)||queued(Cmd::Ussd))return false;
        auto c=make(Cmd::Ussd);c.text="AT+CUSD=1,\""+std::string(code)+"\"";if(!push(std::move(c)))return false;
    }else if(action==SimAction::Cancel){
        if(state_!=ModemState::Idle||queued(Cmd::UssdCancel))return false;
        if(!push(make(Cmd::UssdCancel)))return false;
    }else return false;
    pump();return true;
}

bool Modem::smsOnlyRegistration() const {
    return (creg_ == 6 || creg_ == 7 || cereg_ == 6 || cereg_ == 7) &&
           creg_ != 1 && creg_ != 5 && creg_ != 9 && creg_ != 10 &&
           cereg_ != 1 && cereg_ != 5 && ims_registered_ != 1;
}

bool Modem::dial(std::string_view number) {
    now_ = d_.clock.nowMs();
    std::string n;
    if (!validateDialNumber(number, n) || n.find_first_of("*#") != std::string::npos) return false;

    if (powering_off_) return false;
    const bool emergency = isEmergencyNumber(n);
    if (pdp_.busy && !emergency) return false;
    if (pdp_.busy && !pdp_.cycling && emergency) pdpInterrupt();
    // 6/7 = SMS-only. Keep emergency calls and any possible voice
    // domain available, including IMS on otherwise SMS-only CS.
    if (!emergency && smsOnlyRegistration()) {
        diagnostic(2, "LOCAL / SMS only");
        return false;
    }
    if (state_ != ModemState::Idle &&
        !(emergency && (state_ == ModemState::Registering || state_ == ModemState::NoSim || simError())))
        return false;
    nosim_before_call_ = state_ == ModemState::NoSim;
    const ErrorReason from_error = simError() ? error_ : ErrorReason::None;
    const bool checkIms = !emergency && cfg_.auto_pdp && a7682e_ && (cereg_ == 1 || cereg_ == 5);
    Command c = make(checkIms ? Cmd::DialIms : Cmd::Dial);
    if (!checkIms) c.text = "ATD" + n + ";";
    if (!push(c, true)) return false;
    error_before_call_ = from_error;
    call_ = Call{};
    call_.number = n;
    call_.since = now_;
    diagnostic(11, "");
    diagnostic(2, "ATD queued");
    setState(ModemState::Outgoing);
    next_clcc_ = now_ + cfg_.clcc_poll_ms;
    setCallPhase(CallPhase::Dialing);
    pump();
    return true;
}

bool Modem::answer() {
    now_ = d_.clock.nowMs();
    if (powering_off_ || state_ != ModemState::Incoming || call_.local_hangup || queued(Cmd::Answer)) return false;
    if (!push(make(Cmd::Answer), true)) {
        warn(Warning::CallError, -1);
        return false;
    }
    pump();
    return true;
}

bool Modem::hangUp() {
    now_ = d_.clock.nowMs();
    if (powering_off_ || !inCall() || queued(Cmd::Hangup)) return false;
    if (state_ == ModemState::Outgoing && !call_.setup_sent) {
        endCall(CallEndReason::LocalHangup);
        return true;
    }
    // A user cancellation while waking must never be followed by a queued ATA.
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(), [](const Command& c) {
        return c.kind == Cmd::Answer || c.kind == Cmd::Vts;
    }), queue_.end());
    if (!push(make(Cmd::Hangup), true)) {
        warn(Warning::HangupFailed, -1);
        return false;
    }
    call_.local_hangup = true;
    pump();
    return true;
}

bool Modem::sendDtmf(char digit) {
    now_ = d_.clock.nowMs();
    if (state_ != ModemState::Active || call_.local_hangup || !validDtmf(digit)) return false;
    Command c = make(Cmd::Vts);
    c.text = std::string("AT+VTS=") + digit;
    if (!push(c)) {
        warn(Warning::DtmfFailed, -1);
        return false;
    }
    pump();
    return true;
}

bool Modem::setMute(bool mute) {
    now_ = d_.clock.nowMs();
    if (state_ != ModemState::Active || call_.local_hangup) return false;
    Command c = make(Cmd::Cmut);
    c.text = mute ? "AT+CMUT=1" : "AT+CMUT=0";
    c.arg = mute ? 1 : 0;
    if (!push(c)) {
        warn(Warning::MuteFailed, c.arg);
        return false;
    }
    pump();
    return true;
}

bool Modem::setVolume(uint8_t level) {
    now_ = d_.clock.nowMs();
    if (powering_off_ || state_ == ModemState::Off || state_ == ModemState::Booting || state_ == ModemState::Error) return false;
    if (!clvl_known_) {
        warn(Warning::VolumeUnsupported, level);
        return false;
    }
    Command c = make(Cmd::Clvl);
    c.arg = std::min<int32_t>(level, 5);
    const int32_t v = clvl_lo_ + (c.arg * (clvl_hi_ - clvl_lo_) + 2) / 5;
    c.text = (use_outgain_ ? "AT+COUTGAIN=" : "AT+CLVL=") + std::to_string(v);
    if (!push(c)) {
        warn(Warning::VolumeUnsupported, level);
        return false;
    }
    pump();
    return true;
}

void Modem::handleCbm(int32_t length, std::string_view hex) {
    CbPage page;
    const CbError err = decodeCbPage(hex, length, page);
    if (err != CbError::None) {
        warn(Warning::CbmUndecodable, static_cast<int32_t>(err));
        return;
    }
    std::vector<CbMessage> ready;
    cb_.add(page, now_, ready);
    for (const CbMessage& m : ready) emitCb(m);
}

void Modem::emitCb(const CbMessage& m) {
    ModemEvent e;
    e.type = ModemEvent::Type::CellBroadcast;
    e.cb_message_id = m.message_id;
    e.cb_serial = m.serial;
    e.cb_dcs = m.dcs;
    e.cb_pages_present = m.pages_present;
    e.cb_pages_total = m.pages_total;
    e.cb_binary = m.binary;
    e.language = m.language;
    e.text = sanitizeForDisplay(m.text);
    e.flag = m.incomplete;
    for (const auto& r : cfg_.cb_warning_ids)
        if (m.message_id >= r.first && m.message_id <= r.second) e.cb_public_warning = true;
    if (e.cb_public_warning) {
        const WarningInfo wi = classifyMessageId(m.message_id);
        e.cb_warning_class = uint8_t(wi.cls);
        e.cb_additional_language = wi.additional_language;

        if (wi.cls == WarningClass::GeoFenceTrigger || wi.cls == WarningClass::EtwsTest) e.cb_public_warning = false;
    }
    emit(e);
}

bool Modem::applyCallInfo(const at::Clcc& v) {
    if (v.mode != 0 || powering_off_) return false;
    if (!inCall() && v.dir == 1 && v.stat == 4 && canTakeIncoming()) startIncoming();
    if (!inCall() || (v.dir == 1) != call_.incoming) return false;
    if ((!call_.incoming && !call_.setup_sent) || v.stat == 5) return false;
    if (call_.confirm_via_clcc && !call_.id && v.stat == 0 && v.number[0] &&
        !call_.number.empty() && callerNumber(v.number, v.type) != call_.number) return false;
    // A setup rejected before alerting may report a release as its first
    // CLCC row. Without an assigned index require an exact peer match.
    if (!call_.id && v.stat == 6 &&
        (call_.number.empty() || !v.number[0] || callerNumber(v.number, v.type) != call_.number)) return false;
    if (call_.id && v.id != call_.id) {
        // The leg can be re-indexed during a bearer change. Require the same
        // peer and direction. Never adopt a waiting call or another leg's release.
        if (v.stat > 3 || !v.number[0] || call_.number.empty() ||
            callerNumber(v.number, v.type) != call_.number) return false;
    }
    call_.id = v.id;
    call_.absent = 0;
    // A validated voice leg can arrive as a URC during the last AT probe.
    // Its missing final must not retire a call that just resumed.
    if (v.stat < 5 && pending_.active && pending_.cmd.kind == Cmd::HealthProbe)
        consecutive_timeouts_ = 0;
    if (v.validity > 0) {
        call_.withheld = true;
        if (!call_.number.empty()) {
            call_.number.clear();
            if (state_ == ModemState::Incoming) setCallPhase(CallPhase::Incoming);
        }
    }
    if (call_.number.empty() && !call_.withheld && v.number[0]) {
        call_.number = callerNumber(v.number, v.type);
        if (!call_.number.empty() && state_ == ModemState::Incoming) setCallPhase(CallPhase::Incoming);
    }
    switch (v.stat) {
        case 0:
            activateCall();
            break;
        case 1:
            if (call_.active_seen && call_.phase != CallPhase::Held) setCallPhase(CallPhase::Held);
            break;
        case 3:
            if (state_ == ModemState::Outgoing && call_.phase != CallPhase::Alerting) {
                callAudio(true);
                diagnostic(2, "ATD alerting");
                setCallPhase(CallPhase::Alerting);
            }
            break;
        case 6:
            call_.cause = "CLCC release";
            endCall(state_ == ModemState::Incoming ? CallEndReason::Missed : CallEndReason::Remote);
            break;
        default:
            break;
    }
    return true;
}

void Modem::clccResult(const Pending& p, bool complete) {
    bool malformed = false;
    bool matched = false;
    for (const std::string& line : p.lines) {
        at::Clcc voice;
        if (!at::parseClcc(line, voice)) malformed = true;
        // An automatic +CLCC notification can follow an older row in
        // the same reply. Consume status transitions in wire order.
        else if (applyCallInfo(voice)) matched = true;
        else if (voice.mode == 9 && call_.id == voice.id) malformed = true;
    }
    if (matched || !inCall() || (state_ == ModemState::Outgoing && !call_.setup_sent)) return;
    if (!complete || malformed) {
        call_.absent = 0;
        return;
    }
    // CS fallback can temporarily produce an empty call table. Rely on
    // explicit release indications immediately, but never a single gap.
    if (!call_.absent) call_.absent_since = now_;
    if (call_.absent < 2) ++call_.absent;
    const uint32_t grace = state_ == ModemState::Outgoing ?
        std::max(cfg_.dial_timeout_ms, cfg_.clcc_grace_ms) : cfg_.clcc_grace_ms;
    if (call_.absent < 2 || static_cast<uint32_t>(now_ - call_.since) < grace) return;
    // Allow a bounded handover gap even on a long-running call while the
    // modem searches for service. A confirmed release still wins immediately.
    constexpr uint32_t handoverGraceMs = 10000;
    if (call_.active_seen && !registered_ &&
        static_cast<uint32_t>(now_ - call_.absent_since) < handoverGraceMs) return;
    if (!call_.cause) call_.cause = "CLCC empty";
    endCall(state_ == ModemState::Incoming ? CallEndReason::Missed : CallEndReason::Remote);
}

void Modem::clockEvent(const at::DateTime& dt, bool is_utc, TimeSource src) {
    const int year = 2000 + dt.yy;
    if (year < cfg_.min_plausible_year) {
        warn(Warning::ClockImplausible, year);
        return;
    }
    int64_t t = unixFromCivil(year, dt.mon, dt.day, dt.hh, dt.mm, dt.ss);
    if (!is_utc) t -= static_cast<int64_t>(dt.tz_quarters) * 15 * 60;
    ModemEvent e;
    e.type = ModemEvent::Type::NetworkTime;
    e.utc = t;
    e.tz_quarters = static_cast<int16_t>(dt.tz_quarters);
    e.time_source = src;
    emit(e);
}

void Modem::setState(ModemState s, ErrorReason err) {
    if (s == state_ && err == error_) return;
    state_ = s;
    error_ = err;
    if (s == ModemState::Registering) reg_poll_delay_ms_ = cfg_.reg_poll_ms;
    registration_retry_ = false;
    idle_watch_ = idle_silent_ = idle_recovery_ = idle_key_checked_ = false;
    mux_release_checked_ = false;
    if (recoverable()) {
        error_backoff_ms_ = error_backoff_ms_ ? std::min(error_backoff_ms_ * 2, cfg_.error_retry_max_ms)
                                              : cfg_.error_retry_ms;
        error_retry_at_ = now_ + error_backoff_ms_;
    }
    ModemEvent e;
    e.type = ModemEvent::Type::State;
    e.state = s;
    e.error = err;
    e.flag = s == ModemState::Booting && pdp_.busy && pdp_.cycling;
    emit(e);
    if (d_.log) d_.log->log("[modem]", stateName(s));
}

void Modem::emit(ModemEvent e) { d_.events.onModemEvent(e); }

void Modem::warn(Warning w, int32_t value) {
    ModemEvent e;
    e.type = ModemEvent::Type::Warning;
    e.warning = w;
    e.value = value;
    emit(e);
}

void Modem::log(const char* msg) {
    if (d_.log) d_.log->log("[modem]", msg);
}

}
