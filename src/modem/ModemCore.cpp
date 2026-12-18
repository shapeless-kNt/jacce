#include "ModemCore.h"

#include <algorithm>
#include <cstring>

#include "ModemText.h"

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
constexpr char kCtrlZ = 0x1A;
constexpr char kEsc = 0x1B;

bool startsWith(std::string_view s, std::string_view p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; }

bool looksLikeUrc(std::string_view l) {
    return l == "RING" || l == "NO CARRIER" || l == "BUSY" || l == "NO ANSWER" || startsWith(l, "VOICE CALL") ||
           startsWith(l, "+");
}

}

Modem::Modem(const ModemDeps& deps, const ModemConfig& cfg) : d_(deps), cfg_(cfg), concat_(cfg.concat), cb_(cfg.cb) {}

Modem::Command Modem::make(Cmd k) const {
    Command c;
    c.kind = k;
    c.timeout_ms = 9000;
    switch (k) {
        case Cmd::MarkSimCheck: case Cmd::MarkInitDone: case Cmd::MarkSweep: c.timeout_ms = 0; break;
        case Cmd::Probe: c.text = "AT"; c.timeout_ms = cfg_.probe_timeout_ms; break;
        case Cmd::EchoOff: c.text = "ATE0"; c.timeout_ms = 120000; break;
        case Cmd::Cmee: c.text = "AT+CMEE=1"; break;
        case Cmd::Cgmm: c.text = "AT+CGMM"; c.bare = true; break;
        case Cmd::CpinQuery: c.text = "AT+CPIN?"; c.prefix = "+CPIN:"; break;
        case Cmd::SimAttempts: c.text="AT+SPIC"; c.prefix="+SPIC:"; break;
        case Cmd::SimProvider: c.text="AT+CSPN?"; c.prefix="+CSPN:"; break;
        case Cmd::SimUnlock: break;
        case Cmd::Ussd: break;
        case Cmd::UssdCancel: c.text="AT+CUSD=2"; break;
        case Cmd::Ccid: c.text = "AT+CICCID"; c.prefix = "+ICCID:"; break;
        case Cmd::Cimi: c.text = "AT+CIMI"; c.bare = true; break;
        case Cmd::CmgfQuery: c.text = "AT+CMGF?"; c.prefix = "+CMGF:"; break;
        case Cmd::CmgfSet: c.text = "AT+CMGF=0"; break;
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
        case Cmd::Csclk: c.text = "AT+CSCLK=1"; break;
        case Cmd::CregSet: c.text = "AT+CREG=1"; break;
        case Cmd::CeregSet: c.text = "AT+CEREG=1"; break;
        case Cmd::CpmsQuery: c.text = "AT+CPMS?"; c.prefix = "+CPMS:"; break;
        case Cmd::ClvlRange: c.text = "AT+CLVL=?"; c.prefix = "+CLVL:"; break;
        case Cmd::CregQuery: c.text = "AT+CREG?"; c.prefix = "+CREG:"; break;
        case Cmd::CeregQuery: c.text = "AT+CEREG?"; c.prefix = "+CEREG:"; break;
        case Cmd::CopsFormat: c.text = "AT+COPS=3,0"; c.timeout_ms = 60000; break;
        case Cmd::CopsQuery: c.text = "AT+COPS?"; c.prefix = "+COPS:"; c.timeout_ms = 60000; break;
        case Cmd::Csq: c.text = "AT+CSQ"; c.prefix = "+CSQ:"; break;
        case Cmd::Cclk: c.text = "AT+CCLK?"; c.prefix = "+CCLK:"; break;
        case Cmd::Cmgl: c.text = "AT+CMGL=4"; break;
        case Cmd::Cmgr: break;
        case Cmd::Cmgd: break;
        case Cmd::Cmgs: c.timeout_ms = 40000; c.prefix = "+CMGS:"; break;
        case Cmd::Dial: c.timeout_ms = cfg_.dial_timeout_ms; break;
        case Cmd::Answer: c.text = "ATA"; c.timeout_ms = cfg_.answer_timeout_ms; break;
        case Cmd::Hangup: c.text = "AT+CHUP"; break;
        case Cmd::Vts: break;
        case Cmd::Cmut: break;
        case Cmd::Clvl: break;
        case Cmd::Clcc: c.text = "AT+CLCC"; c.prefix = "+CLCC:"; break;
        case Cmd::Cpof: c.text = "AT+CPOF"; break;
        case Cmd::CmuxEnable: c.text = "AT+CMUX=0"; break;
    }
    return c;
}

bool Modem::push(Command c, bool front) {

    if (state_ == ModemState::Off || (state_ == ModemState::Error && !simError())) return false;
    if (queue_.size() >= cfg_.queue_capacity) {
        warn(Warning::QueueFull, static_cast<int32_t>(c.kind));
        return false;
    }
    if (front) queue_.push_front(std::move(c));
    else queue_.push_back(std::move(c));
    return true;
}

bool Modem::queued(Cmd k) const {
    if (pending_.active && pending_.cmd.kind == k) return true;
    return std::any_of(queue_.begin(), queue_.end(), [k](const Command& c) { return c.kind == k; });
}

void Modem::pump() {
    while (!pending_.active && !queue_.empty()) {
        Command& head = queue_.front();
        if (head.text.empty()) {
            const Cmd k = head.kind;
            queue_.pop_front();
            switch (k) {
                case Cmd::MarkSimCheck: simCheck(); break;
                case Cmd::MarkInitDone: initDone(); break;
                case Cmd::MarkSweep: startSweep(); break;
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
        }
        Command c = std::move(head);
        queue_.pop_front();
        send(std::move(c));
    }
}

void Modem::send(Command c) {
    pending_ = Pending{};
    pending_.active = true;
    std::string line = c.text;
    line += '\r';
    if (cfg_.at_trace && d_.log && c.kind!=Cmd::SimUnlock && c.kind!=Cmd::Ussd) d_.log->log("[modem-at] >", c.text.c_str());
    if (c.kind == Cmd::Cmgs) {
        pending_.awaiting_prompt = true;
        reader_.expectPrompt(true);
        pending_.deadline = now_ + cfg_.prompt_timeout_ms;
    } else {
        pending_.deadline = now_ + c.timeout_ms;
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
    pump();
}

void Modem::start() {
    now_ = d_.clock.nowMs();
    if (state_ != ModemState::Off && state_ != ModemState::Error) return;
    queue_.clear();
    pending_ = Pending{};
    reader_.reset();
    concat_ = ConcatAssembler(cfg_.concat);
    cb_ = CbAssembler(cfg_.cb);
    cbm_expect_ = -1;
    reads_.clear();
    deletes_.clear();
    registered_ = false;
    creg_ = cereg_ = 4;
    consecutive_timeouts_ = 0;
    sim_retries_ = 0;
    sim_failure_retries_ = 0;
    cpin_retry_ = false;
    powering_off_ = false;
    nosim_before_call_ = false;
    error_before_call_ = ErrorReason::None;
    csclk_ok_ = false;
    clvl_known_ = false;
    cpms_known_ = false;
    iccid_.clear();
    imsi_.clear();
    call_ = Call{};

    d_.board.setPowerKey(false);
    d_.board.setPowerRail(true);
    d_.uart.setDtr(false);
    dtr_high_ = false;
    waking_ = false;
    boot_ = BootPhase::RailSettle;
    boot_t_ = boot_start_ = now_;
    last_activity_ = now_;
    setState(ModemState::Booting);
    log("power on");
}

void Modem::hardOff() {
    if (call_.audio) callAudio(false);
    queue_.clear();
    pending_ = Pending{};
    reader_.reset();
    d_.board.setPowerKey(false);
    d_.board.setPowerRail(false);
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
    if (state_ == ModemState::Off) return;

    const bool responsive = state_ != ModemState::Booting && (state_ != ModemState::Error || simError());
    if (!responsive) {
        hardOff();
        setState(ModemState::Off);
        return;
    }

    for (const Command& c : queue_) {
        if (c.kind == Cmd::Cmgs && c.part == 1) {
            ModemEvent e;
            e.type = ModemEvent::Type::SmsSendFailed;
            e.id = c.client;
            e.value = -1;
            emit(e);
        }
    }
    queue_.clear();
    powering_off_ = true;
    push(make(Cmd::Cpof), true);
    pump();
}

void Modem::restart() {
    now_ = d_.clock.nowMs();
    hardOff();
    setState(ModemState::Off);
    boot_ = BootPhase::RestartWait;
    boot_t_ = now_;
    log("restart");
}

void Modem::fail(ErrorReason e) {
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
    if (state_ == ModemState::Off) return;
    reader_.push(data, len, *this);
    pump();
}

void Modem::onRingIndicator() {
    now_ = d_.clock.nowMs();
    last_activity_ = now_;
    if (static_cast<uint32_t>(now_ - ri_window_start_) >= cfg_.ri_window_ms) {
        ri_window_start_ = now_;
        ri_count_ = 0;
    }
    if (++ri_count_ == cfg_.ri_storm_threshold) warn(Warning::RiStorm, ri_count_);
}

bool Modem::due(uint32_t at) const { return static_cast<int32_t>(now_ - at) >= 0; }

void Modem::tick() {
    now_ = d_.clock.nowMs();

    if (recoverable() && due(error_retry_at_)) {
        log("retry after error");
        restart();
        return;
    }

    switch (boot_) {
        case BootPhase::RestartWait:
            if (due(boot_t_ + cfg_.restart_off_ms)) {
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
                d_.board.setPowerKey(true);
                boot_ = BootPhase::KeyPulse;
                boot_t_ = now_;
            }
            break;
        case BootPhase::KeyPulse:
            if (due(boot_t_ + cfg_.pwrkey_pulse_ms)) {
                d_.board.setPowerKey(false);
                boot_ = BootPhase::Poll;
                next_probe_ = now_;
            }
            break;
        case BootPhase::Poll:
            if (due(boot_start_ + cfg_.boot_timeout_ms)) {
                hardOff();
                setState(ModemState::Error, ErrorReason::BootTimeout);
                return;
            }
            if (!pending_.active && queue_.empty() && due(next_probe_)) push(make(Cmd::Probe));
            break;
        default:
            break;
    }

    if (pending_.active && due(pending_.deadline)) {
        if (pending_.awaiting_prompt) {

            const uint8_t esc = kEsc;
            d_.uart.write(&esc, 1);
            pending_.awaiting_prompt = false;
            pending_.cancelled = true;
            reader_.expectPrompt(false);
            pending_.deadline = now_ + 2000;
        } else {
            const Cmd k = pending_.cmd.kind;
            if (k != Cmd::Probe) {
                ++consecutive_timeouts_;
                warn(Warning::CommandTimeout, static_cast<int32_t>(k));
            }
            finish(Result{});
            if (consecutive_timeouts_ >= cfg_.max_consecutive_timeouts && state_ != ModemState::Error &&
                state_ != ModemState::Off) {
                log("modem unresponsive");
                fail(ErrorReason::Unresponsive);
            }
        }
    }

    if (cpin_retry_ && due(cpin_retry_at_)) {
        cpin_retry_ = false;
        push(make(Cmd::CpinQuery));
    }

    switch (state_) {
        case ModemState::Registering:
            if (due(next_reg_poll_) && !queued(Cmd::CregQuery)) {
                push(make(Cmd::CregQuery));
                push(make(Cmd::CeregQuery));
                next_reg_poll_ = now_ + cfg_.reg_poll_ms;
            }
            break;
        case ModemState::Idle:
            if (due(next_csq_) && !queued(Cmd::Csq)) {
                push(make(Cmd::Csq));
                next_csq_ = now_ + cfg_.csq_poll_ms;
            }
            if (due(next_sweep_) && !queued(Cmd::Cmgl)) {
                startSweep();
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

void Modem::maybeSleep() {
    if (dtr_high_ || hold_awake_ || !csclk_ok_ || pending_.active || !queue_.empty() || waking_) return;
    if (state_ != ModemState::Idle && state_ != ModemState::NoSim) return;
    if (static_cast<uint32_t>(now_ - last_activity_) < cfg_.idle_before_sleep_ms) return;
    d_.uart.setDtr(true);
    dtr_high_ = true;
}

uint32_t Modem::msUntilNextWork() {
    now_ = d_.clock.nowMs();
    if (state_ == ModemState::Off && boot_ != BootPhase::RestartWait) return UINT32_MAX;
    if (state_ == ModemState::Error && !simError()) {
        if (!recoverable()) return UINT32_MAX;
        const int32_t d = static_cast<int32_t>(error_retry_at_ - now_);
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
    if (!pending_.active && !queue_.empty() && !waking_) until(now_);
    if (cpin_retry_) until(cpin_retry_at_);
    switch (state_) {
        case ModemState::Registering: until(next_reg_poll_); break;
        case ModemState::Idle: until(next_csq_); until(next_sweep_); break;
        case ModemState::Incoming: case ModemState::Outgoing: case ModemState::Active: until(next_clcc_); break;
        case ModemState::NoSim: until(next_nosim_poll_); break;
        default: break;
    }
    uint32_t c;
    if (concat_.nextDeadline(c)) until(c);
    if (cb_.nextDeadline(c)) until(c);
    if (!dtr_high_ && !hold_awake_ && csclk_ok_ && (state_ == ModemState::Idle || state_ == ModemState::NoSim))
        until(last_activity_ + cfg_.idle_before_sleep_ms);
    return best;
}

void Modem::onLine(std::string_view line) {
    last_activity_ = now_;
    if (cfg_.at_trace && d_.log && !(pending_.active&&(pending_.cmd.kind==Cmd::SimUnlock||pending_.cmd.kind==Cmd::Ussd)) && !startsWith(line,"+CUSD:")) {
        const std::string s(line);
        d_.log->log("[modem-at] <", s.c_str());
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
        if (line == p.cmd.text) return;
        int32_t code;
        const bool call_cmd = p.cmd.kind == Cmd::Dial || p.cmd.kind == Cmd::Answer;
        const at::Final f = at::classifyFinal(line, call_cmd, code);
        if (f != at::Final::None) {
            finish(Result{f, code});
            return;
        }
        if (p.expect_pdu) {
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
                    p.lines.push_back("+TRUNCATED");
                }
                return;
            }
        }
        if (p.cmd.prefix && startsWith(line, p.cmd.prefix)) {
            if (p.lines.size() < kLimitResponseLines) p.lines.emplace_back(line);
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
    pending_.awaiting_prompt = false;
    pending_.deadline = now_ + pending_.cmd.timeout_ms;
    std::string out = pending_.cmd.payload;
    out += kCtrlZ;
    d_.uart.write(reinterpret_cast<const uint8_t*>(out.data()), out.size());
}

void Modem::handleUrc(std::string_view line) {
    int32_t secs;

    if (line == "RING") {
        if (state_ == ModemState::Idle || state_ == ModemState::Registering) startIncoming();
        return;
    }
    if (startsWith(line, "+CLIP:")) {
        at::Clip c;
        if (!at::parseClip(line, c)) return;
        if (state_ == ModemState::Idle || state_ == ModemState::Registering) startIncoming();
        if (state_ != ModemState::Incoming) return;
        const std::string n = displayNumber(c.number);
        if (n != call_.number) {
            call_.number = n;
            setCallPhase(CallPhase::Incoming);
        }
        return;
    }
    if (line == "NO CARRIER" || line == "BUSY" || line == "NO ANSWER") {
        if (!inCall()) return;
        CallEndReason why = CallEndReason::Remote;
        if (state_ == ModemState::Incoming) why = CallEndReason::Missed;
        else if (state_ == ModemState::Outgoing && line == "BUSY") why = CallEndReason::Busy;
        else if (state_ == ModemState::Outgoing && line == "NO ANSWER") why = CallEndReason::NoAnswer;
        endCall(why);
        return;
    }
    switch (at::parseVoiceCall(line, secs)) {
        case at::VoiceCall::Begin:
            if (state_ == ModemState::Outgoing || state_ == ModemState::Incoming) {
                callAudio(true);
                setState(ModemState::Active);
                call_.active_since = now_;
                call_.active_seen = true;
                setCallPhase(CallPhase::Active);
            }
            return;
        case at::VoiceCall::End:
            if (inCall()) endCall(state_ == ModemState::Incoming ? CallEndReason::Missed : CallEndReason::Remote, secs);
            return;
        case at::VoiceCall::None:
            break;
    }

    if (startsWith(line, "+CMTI:")) {
        at::Cmti m;
        if (!at::parseCmti(line, m) || m.index < 1) return;
        if (state_ == ModemState::Booting) return;
        if (cpms_known_ && std::strcmp(m.mem, mem1_) != 0) {

            warn(Warning::SmsStorageMismatch, m.index);
            if (!queued(Cmd::Cmgl) && !inCall()) startSweep();
            return;
        }
        const uint16_t idx = static_cast<uint16_t>(m.index);
        if (std::find(reads_.begin(), reads_.end(), idx) != reads_.end() || concat_.holdsIndex(idx)) return;
        Command c = make(Cmd::Cmgr);
        c.text = "AT+CMGR=" + std::to_string(idx);
        c.arg = idx;
        if (push(c)) reads_.push_back(idx);
        return;
    }

    if (startsWith(line, "+CBM:")) {
        int32_t len;
        if (at::parseCbmHeader(line, len)) cbm_expect_ = len;
        else warn(Warning::CbmUndecodable, -1);
        return;
    }

    if (startsWith(line, "+CREG:") || startsWith(line, "+CEREG:")) {
        at::Reg r;
        if (startsWith(line, "+CREG:") ? at::parseCreg(line, r) : at::parseCereg(line, r)) {
            (startsWith(line, "+CREG:") ? creg_ : cereg_) = r.stat;
            onRegistration();
        }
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
        ModemEvent e;e.type=ModemEvent::Type::SimService;e.id=4;int mode=0;std::string value;
        if(parseUssd(line,mode,value)){e.flag=mode==0||mode==1;e.value=mode;e.text=sanitizeForDisplay(value,400);emit(e);}
        return;
    }

    if (startsWith(line, "+CPIN:")) {
        at::PinState st;
        if (at::parseCpin(line, st) && st == at::PinState::Ready && state_ == ModemState::NoSim &&
            !queued(Cmd::CpinQuery))
            push(make(Cmd::CpinQuery));
        return;
    }
    if (line == "+SIMCARD: NOT AVAILABLE") {
        if (state_ != ModemState::Off && state_ != ModemState::Booting && state_ != ModemState::Error) {
            if (inCall()) endCall(CallEndReason::Remote);
            setState(ModemState::NoSim);
            next_nosim_poll_ = now_ + cfg_.nosim_poll_ms;
        }
        return;
    }

}

void Modem::handle(const Command& c, const Result& r, Pending& p) {
    switch (c.kind) {
        case Cmd::Probe:
            if (state_ == ModemState::Off) return;

            if (r.final != at::Final::None) {
                if (boot_ == BootPhase::FirstProbe || boot_ == BootPhase::Poll) beginInit();
                return;
            }
            if (boot_ == BootPhase::FirstProbe) {

                d_.board.setPowerKey(false);
                boot_ = BootPhase::KeyRelease;
                boot_t_ = now_;
            } else if (boot_ == BootPhase::Poll) {
                next_probe_ = now_ + cfg_.probe_interval_ms;
            }
            return;
        case Cmd::EchoOff:
        case Cmd::Cmee:
            return;
        case Cmd::CmuxEnable:
            if (!r.ok()) {
                warn(Warning::CmuxRefused, r.code);
                return;
            }
            if (!d_.uart.enterMux()) fail(ErrorReason::InitFailed);
            return;
        case Cmd::Cgmm:
            if (r.ok() && !p.lines.empty()) {
                ModemEvent e;
                e.type = ModemEvent::Type::ModemInfo;
                e.text = sanitizeForDisplay(p.lines.front(), 64);
                emit(e);
            }
            return;
        case Cmd::CpinQuery:
            cpinResult(r, p);
            return;
        case Cmd::SimAttempts: {
            ModemEvent e;e.type=ModemEvent::Type::SimService;e.id=0;e.value=e.value2=-1;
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

            if(simError()) {push(make(Cmd::CpinQuery),true);}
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
        case Cmd::CmgfQuery: {
            int32_t v = -1;
            if (!(r.ok() && !p.lines.empty() && at::parseSingleInt(p.lines.front(), "+CMGF:", v) && v == 0))
                push(make(Cmd::CmgfSet), true);
            return;
        }
        case Cmd::CmgfSet:
            if (!r.ok()) {
                log("AT+CMGF=0 refused");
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
        case Cmd::CnmiSet:
        case Cmd::ClipSet:
        case Cmd::CtzuSet:
        case Cmd::Ctzr:
        case Cmd::Csdvc:
        case Cmd::Cfgri:
        case Cmd::CregSet:
        case Cmd::CeregSet:
        case Cmd::CopsFormat:
            if (!r.ok()) log("init command refused (non-fatal)");
            return;
        case Cmd::Curcd:
            log(r.ok() ? "URC delay 100 ms set" : "URC delay refused (URCs may follow RI at once)");
            return;
        case Cmd::Csclk:
            csclk_ok_ = r.ok();
            return;
        case Cmd::CpmsQuery: {
            at::Cpms m;
            if (r.ok() && !p.lines.empty() && at::parseCpms(p.lines.front(), m)) {
                std::memcpy(mem1_, m.mem1, sizeof mem1_);
                cpms_known_ = true;
            }
            return;
        }
        case Cmd::ClvlRange: {
            int32_t lo, hi;
            clvl_known_ = r.ok() && !p.lines.empty() && at::parseRange(p.lines.front(), "+CLVL:", lo, hi);
            if (clvl_known_) clvl_lo_ = lo, clvl_hi_ = hi;
            return;
        }
        case Cmd::CregQuery:
        case Cmd::CeregQuery: {
            at::Reg reg;
            const bool creg = c.kind == Cmd::CregQuery;
            if (r.ok() && !p.lines.empty() && (creg ? at::parseCreg(p.lines.front(), reg) : at::parseCereg(p.lines.front(), reg))) {
                (creg ? creg_ : cereg_) = reg.stat;
                onRegistration();
            }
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
        case Cmd::Cclk: {
            at::DateTime dt;
            if (r.ok() && !p.lines.empty() && at::parseCclk(p.lines.front(), dt)) clockEvent(dt, false, TimeSource::Cclk);
            return;
        }
        case Cmd::Cmgr: {
            const uint16_t idx = static_cast<uint16_t>(c.arg);
            reads_.erase(std::remove(reads_.begin(), reads_.end(), idx), reads_.end());
            if (!r.ok()) {
                warn(Warning::SmsReadFailed, r.code);
                return;
            }
            for (const SmsEntry& e : p.sms)
                if (!e.pdu.empty() && (e.hdr.stat == 0 || e.hdr.stat == 1)) handleSms(idx, e);
            return;
        }
        case Cmd::Cmgl: {
            if (!r.ok()) {
                warn(Warning::SmsReadFailed, r.code);
                return;
            }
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
            bool ok = r.ok() && !p.cancelled;
            if (ok) {
                ok = false;
                for (const std::string& l : p.lines)
                    if (at::parseCmgs(l, mr)) ok = true;
            }
            if (!ok) {

                queue_.erase(std::remove_if(queue_.begin(), queue_.end(),
                                            [&](const Command& q) { return q.kind == Cmd::Cmgs && q.client == c.client; }),
                             queue_.end());
                ModemEvent e;
                e.type = ModemEvent::Type::SmsSendFailed;
                e.id = c.client;
                e.value = r.final == at::Final::CmsError ? r.code : -1;
                emit(e);
            } else if (c.part == c.parts) {
                ModemEvent e;
                e.type = ModemEvent::Type::SmsSent;
                e.id = c.client;
                e.value = c.parts;
                e.value2 = mr;
                emit(e);
            }
            return;
        }
        case Cmd::Dial:
            if (state_ != ModemState::Outgoing) return;
            if (r.ok()) {
                callAudio(true);
                return;
            }
            switch (r.final) {
                case at::Final::Busy: endCall(CallEndReason::Busy); break;
                case at::Final::NoAnswer: endCall(CallEndReason::NoAnswer); break;
                case at::Final::NoCarrier: endCall(CallEndReason::Remote); break;
                default: endCall(CallEndReason::Failed); break;
            }
            return;
        case Cmd::Answer:
            if (state_ != ModemState::Incoming) return;
            if (r.ok()) {
                setState(ModemState::Active);
                call_.active_since = now_;
                call_.active_seen = true;
                setCallPhase(CallPhase::Active);
            } else {
                endCall(r.final == at::Final::NoCarrier ? CallEndReason::Missed : CallEndReason::Failed);
            }
            return;
        case Cmd::Hangup:
            if (inCall()) endCall(state_ == ModemState::Incoming ? CallEndReason::Rejected : CallEndReason::LocalHangup);
            return;
        case Cmd::Clcc:
            if (r.ok()) clccResult(p);
            return;
        case Cmd::Vts:
        case Cmd::Cmut:
        case Cmd::Clvl:
            return;
        case Cmd::Cpof:
            hardOff();
            setState(ModemState::Off);
            log("power off");
            return;
        case Cmd::MarkSimCheck:
        case Cmd::MarkInitDone:
        case Cmd::MarkSweep:
            return;
    }
}

void Modem::beginInit() {
    boot_ = BootPhase::Init;
    consecutive_timeouts_ = 0;
    push(make(Cmd::EchoOff));
    push(make(Cmd::Cmee));
    if (cfg_.cmux) push(make(Cmd::CmuxEnable));
    push(make(Cmd::Cgmm));
    push(make(Cmd::CpinQuery));
}

void Modem::cpinResult(const Result& r, const Pending& p) {
    at::PinState st = at::PinState::Other;
    const bool have = r.ok() && !p.lines.empty() && at::parseCpin(p.lines.front(), st);
    const bool booting = state_ == ModemState::Booting;
    if (have && st == at::PinState::Ready) {
        sim_retries_ = 0;
        sim_failure_retries_ = 0;
        if (booting || state_ == ModemState::NoSim || simError()) {
            if (!booting) setState(ModemState::Booting);
            pushSimInit();
        }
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
        sim_retries_ = 0;
        sim_failure_retries_ = 0;
        if (inCall()) endCall(CallEndReason::Remote);
        setState(ModemState::NoSim);
        next_nosim_poll_ = now_ + cfg_.nosim_poll_ms;
        return;
    }
    if (state_ == ModemState::NoSim) return;

    const bool settling = booting && r.final == at::Final::CmeError && r.code == 13;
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

void Modem::pushSimInit() {
    push(make(Cmd::Ccid));
    push(make(Cmd::Cimi));
    push(make(Cmd::MarkSimCheck));
    push(make(Cmd::CmgfQuery));
    push(make(Cmd::CnmiQuery));
    push(make(Cmd::ClipQuery));
    push(make(Cmd::CtzuQuery));
    push(make(Cmd::CscbQuery));
    push(make(Cmd::Ctzr));
    push(make(Cmd::Csdvc));
    push(make(Cmd::Cfgri));
    push(make(Cmd::Curcd));
    push(make(Cmd::Csclk));
    push(make(Cmd::CregSet));
    push(make(Cmd::CeregSet));
    push(make(Cmd::CpmsQuery));
    push(make(Cmd::ClvlRange));
    push(make(Cmd::MarkInitDone));
}

void Modem::simCheck() {
    ModemEvent e;
    e.type = ModemEvent::Type::SimChecked;
    if (iccid_.empty() && imsi_.empty()) {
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
}

void Modem::acknowledgeSimChange() {
    if (digest_valid_) d_.sim.save(current_digest_);
}

void Modem::initDone() {
    if (state_ != ModemState::Booting) return;
    boot_ = BootPhase::None;
    error_backoff_ms_ = 0;
    setState(ModemState::Registering);
    next_reg_poll_ = now_;
    log("init done");
}

void Modem::onRegistration() {
    const bool reg = creg_ == 1 || creg_ == 5 || cereg_ == 1 || cereg_ == 5 || creg_ == 6 || creg_ == 7 ||
                     cereg_ == 6 || cereg_ == 7;
    const bool roaming = creg_ == 5 || cereg_ == 5 || creg_ == 7 || cereg_ == 7;
    if (reg != registered_) {
        registered_ = reg;
        ModemEvent e;
        e.type = ModemEvent::Type::Registration;
        e.registered = reg;
        e.roaming = roaming;
        e.value = creg_;
        e.value2 = cereg_;
        emit(e);
    }
    if (reg && state_ == ModemState::Registering) {
        setState(ModemState::Idle);
        push(make(Cmd::CopsFormat));
        push(make(Cmd::CopsQuery));
        push(make(Cmd::Csq));
        push(make(Cmd::Cclk));
        push(make(Cmd::MarkSweep));
        next_csq_ = now_ + cfg_.csq_poll_ms;
    } else if (!reg && state_ == ModemState::Idle) {
        setState(ModemState::Registering);
        next_reg_poll_ = now_ + cfg_.reg_poll_ms;
    }
}

void Modem::startSweep() {
    next_sweep_ = now_ + cfg_.sms_sweep_ms;
    if (state_ != ModemState::Idle || queued(Cmd::Cmgl)) return;
    push(make(Cmd::Cmgl));
}

void Modem::handleSms(uint16_t index, const SmsEntry& e) {
    const uint64_t hash = fnv1a64(reinterpret_cast<const uint8_t*>(e.pdu.data()), e.pdu.size());
    if (concat_.holdsIndex(index)) return;

    if (std::find(deletes_.begin(), deletes_.end(), index) != deletes_.end()) return;
    SmsPdu pdu;
    const PduError err = decodePdu(e.pdu, e.hdr.length, pdu);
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
    if (durable) for (uint16_t idx : m.sim_indices) {
        if (std::find(deletes_.begin(), deletes_.end(), idx) != deletes_.end()) continue;
        Command c = make(Cmd::Cmgd);
        c.text = "AT+CMGD=" + std::to_string(idx);
        c.arg = idx;
        if (push(c)) deletes_.push_back(idx);
    }
    ModemEvent e;
    e.type = ModemEvent::Type::SmsReceived;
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

bool Modem::sendSms(std::string_view number, std::string_view text, uint32_t client_id) {
    now_ = d_.clock.nowMs();
    if (state_ != ModemState::Idle && !inCall()) return false;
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
    for (size_t i = 0; i < parts.size(); ++i) {
        Command c = make(Cmd::Cmgs);
        c.text = "AT+CMGS=" + std::to_string(parts[i].tpdu_len);
        c.payload = std::move(parts[i].hex);
        c.client = client_id;
        c.part = static_cast<uint8_t>(i + 1);
        c.parts = static_cast<uint8_t>(parts.size());
        push(std::move(c));
    }
    pump();
    return true;
}

bool Modem::inCall() const {
    return state_ == ModemState::Incoming || state_ == ModemState::Outgoing || state_ == ModemState::Active;
}

void Modem::startIncoming() {
    call_ = Call{};
    call_.since = now_;
    setState(ModemState::Incoming);
    next_clcc_ = now_ + cfg_.clcc_poll_ms;
    setCallPhase(CallPhase::Incoming);
}

void Modem::setCallPhase(CallPhase ph) {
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

void Modem::endCall(CallEndReason why, int32_t seconds) {
    if (!inCall()) return;
    if (call_.audio) callAudio(false);
    if (seconds < 0) seconds = call_.active_seen ? static_cast<int32_t>((now_ - call_.active_since) / 1000) : 0;
    ModemEvent e;
    e.type = ModemEvent::Type::Call;
    e.call_phase = CallPhase::Ended;
    e.end_reason = why;
    e.number = call_.number;
    e.value = seconds;
    call_ = Call{};

    queue_.erase(std::remove_if(queue_.begin(), queue_.end(), [](const Command& c) {
                     return c.kind == Cmd::Clcc || c.kind == Cmd::Vts || c.kind == Cmd::Cmut || c.kind == Cmd::Dial ||
                            c.kind == Cmd::Answer || c.kind == Cmd::Hangup;
                 }),
                 queue_.end());
    if (error_before_call_ != ErrorReason::None) {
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
    next_sweep_ = now_;
}

bool Modem::isEmergencyNumber(std::string_view n) { return n == "112"; }

bool Modem::simService(SimAction action,std::string_view code,std::string_view next){
    now_=d_.clock.nowMs();
    if(inCall()||powering_off_||state_==ModemState::Off||state_==ModemState::Booting||state_==ModemState::NoSim||(state_==ModemState::Error&&!simError()))return false;
    if(action==SimAction::Info){
        if(queued(Cmd::SimAttempts)||queued(Cmd::SimProvider)||queued(Cmd::SimUnlock))return false;
        if(!push(make(Cmd::SimAttempts)))return false;
        if(!simError())push(make(Cmd::SimProvider));
    }else if(action==SimAction::Pin||action==SimAction::Puk){
        const bool puk=action==SimAction::Puk;
        if(!simError()||error_!=(puk?ErrorReason::SimPukRequired:ErrorReason::SimPinRequired)||
           !simDigits(code,puk?8:4,8)||(puk&&!simDigits(next,4,8))||queued(Cmd::SimUnlock)||queued(Cmd::CpinQuery))return false;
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

bool Modem::dial(std::string_view number) {
    now_ = d_.clock.nowMs();
    std::string n;
    if (!validateDialNumber(number, n) || n.find_first_of("*#") != std::string::npos) return false;

    const bool emergency = isEmergencyNumber(n);
    if (state_ != ModemState::Idle &&
        !(emergency && (state_ == ModemState::Registering || state_ == ModemState::NoSim || simError())))
        return false;
    nosim_before_call_ = state_ == ModemState::NoSim;
    const ErrorReason from_error = simError() ? error_ : ErrorReason::None;
    Command c = make(Cmd::Dial);
    c.text = "ATD" + n + ";";
    if (!push(c)) return false;
    error_before_call_ = from_error;
    call_ = Call{};
    call_.number = n;
    call_.since = now_;
    setState(ModemState::Outgoing);
    next_clcc_ = now_ + cfg_.clcc_poll_ms;
    setCallPhase(CallPhase::Dialing);
    pump();
    return true;
}

bool Modem::answer() {
    now_ = d_.clock.nowMs();
    if (state_ != ModemState::Incoming || queued(Cmd::Answer)) return false;
    callAudio(true);
    if (!push(make(Cmd::Answer), true)) return false;
    pump();
    return true;
}

bool Modem::hangUp() {
    now_ = d_.clock.nowMs();
    if (!inCall() || queued(Cmd::Hangup)) return false;
    call_.local_hangup = true;
    const bool dial_not_sent = std::any_of(queue_.begin(), queue_.end(), [](const Command& c) { return c.kind == Cmd::Dial; });
    if (dial_not_sent) {
        endCall(CallEndReason::LocalHangup);
        return true;
    }
    if (!push(make(Cmd::Hangup), true)) return false;
    pump();
    return true;
}

bool Modem::sendDtmf(char digit) {
    now_ = d_.clock.nowMs();
    if (state_ != ModemState::Active || !validDtmf(digit)) return false;
    Command c = make(Cmd::Vts);
    c.text = std::string("AT+VTS=") + digit;
    if (!push(c)) return false;
    pump();
    return true;
}

bool Modem::setMute(bool mute) {
    now_ = d_.clock.nowMs();
    if (state_ != ModemState::Active) return false;
    Command c = make(Cmd::Cmut);
    c.text = mute ? "AT+CMUT=1" : "AT+CMUT=0";
    if (!push(c)) return false;
    pump();
    return true;
}

bool Modem::setVolume(uint8_t level) {
    now_ = d_.clock.nowMs();
    if (state_ == ModemState::Off || state_ == ModemState::Booting || state_ == ModemState::Error) return false;
    if (!clvl_known_) {
        warn(Warning::VolumeUnsupported);
        return false;
    }
    const int32_t v = std::min<int32_t>(std::max<int32_t>(level, clvl_lo_), clvl_hi_);
    Command c = make(Cmd::Clvl);
    c.text = "AT+CLVL=" + std::to_string(v);
    if (!push(c)) return false;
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

void Modem::clccResult(const Pending& p) {
    if (!inCall()) return;
    const at::Clcc* voice = nullptr;
    at::Clcc parsed[kLimitResponseLines];
    size_t n = 0;
    for (const std::string& l : p.lines)
        if (n < kLimitResponseLines && at::parseClcc(l, parsed[n]) && parsed[n].mode == 0) ++n;
    if (n > 0) voice = &parsed[0];
    if (!voice) {

        if (static_cast<uint32_t>(now_ - call_.since) >= cfg_.clcc_grace_ms)
            endCall(state_ == ModemState::Incoming ? CallEndReason::Missed : CallEndReason::Remote);
        return;
    }
    if (call_.number.empty() && voice->number[0]) call_.number = displayNumber(voice->number);
    switch (voice->stat) {
        case 0:
            if (state_ != ModemState::Active) {
                callAudio(true);
                setState(ModemState::Active);
                call_.active_since = now_;
                call_.active_seen = true;
                setCallPhase(CallPhase::Active);
            }
            break;
        case 1:
            if (call_.phase != CallPhase::Held) setCallPhase(CallPhase::Held);
            break;
        case 3:
            if (state_ == ModemState::Outgoing && call_.phase != CallPhase::Alerting) setCallPhase(CallPhase::Alerting);
            break;
        default:
            break;
    }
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
    if (recoverable()) {
        error_backoff_ms_ = error_backoff_ms_ ? std::min(error_backoff_ms_ * 2, cfg_.error_retry_max_ms)
                                              : cfg_.error_retry_ms;
        error_retry_at_ = now_ + error_backoff_ms_;
    }
    ModemEvent e;
    e.type = ModemEvent::Type::State;
    e.state = s;
    e.error = err;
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
