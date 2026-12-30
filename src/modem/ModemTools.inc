// Included in ModemCore.cpp. Interactive tools share the existing UART
// owner, wake logic, deadlines, emergency queue and unsolicited indications.
// One explicit request may wait for a warm start. Never write a persistent
// RAT preference before verifying this modem, this SIM and the current value.
void Modem::cancelRecoveryMode() {
    if (!recovery_mode_) return;
    recovery_mode_=0;
    ModemEvent e;
    e.type=ModemEvent::Type::SimService;
    e.id=11;
    e.value=-1;
    e.text="Interrupted";
    emit(std::move(e));
}

// Only called after a new, complete identity check for the same SIM.
// Do not use the UI request slot or send an unsolicited completion event.
void Modem::recoverGsm() {
    gsm_.pending=false;
    const bool trial=trial_==GsmTrial::Owned || trial_==GsmTrial::DcsOwned;
    if (!a7682e_ || supply_alarm_ || powering_off_ || pdp_.busy || snapshot_.active ||
        (!trial && !d_.sim.canRecordProfile(current_digest_))) return;
    gsm_.attempted=true;
    if (gsm_.manual && !trial) {
        // A warm restart can retain COPS. Release this selection at init
        // and keep the original per-SIM preference out of the retry loop.
        gsm_.suspend_manual=true;
        scan_detached_=true;
    }
    if (!gsm_.forced && !trial) return;
    pdp_=PdpWork{};
    pdp_.trial=trial;
    pdp_.busy=pdp_.setting_mode=pdp_.valid=pdp_.gsm_rollback=true;
    pdp_.target.owner=current_digest_;
    pdp_.target.mode=2;
    pdpNext(PdpOp::ReadMode);
}

void Modem::startRecoveryMode() {
    if (!a7682e_ || supply_alarm_ || powering_off_ || !digest_valid_ || pdp_.busy ||
        due(recovery_until_) || (pdp_seen_ && !sameSim(pdp_seen_sim_,current_digest_)) ||
        !d_.sim.canRecordProfile(current_digest_)) return cancelRecoveryMode();
    pdp_=PdpWork{};
    pdp_.busy=pdp_.setting_mode=pdp_.valid=true;
    pdp_.target.owner=current_digest_;
    pdp_.target.mode=int8_t(recovery_mode_);
    recovery_mode_=0;
    pdpNext(PdpOp::ReadMode);
}

bool Modem::trialGsm(bool manual) {
    now_=d_.clock.nowMs();
    return state_==ModemState::Idle && registered_ && creg_==1 && cereg_==1 &&
        a7682e_ && qualifiedAudio_ && radio_tech_=="LTE" && !powering_off_ && !recovery_mode_ &&
        !pdp_.busy && !queued(Cmd::Tool) && !queued(Cmd::RadioMode) &&
        radio_mode_=="AUTO" && trial_==GsmTrial::None &&
        startTool(SimAction::RadioMode,manual ? "2" : "13",{},true,manual);
}

void Modem::cancelTrialGsm() {
    // Let the already sent AT command drain. Never cancel the rollback.
    if (pdp_.startingTrial()) pdpInterrupt();
}

bool Modem::startTool(SimAction action, std::string_view code, std::string_view next,
                      bool trial,bool manual) {
    if (trial_!=GsmTrial::None && (action!=SimAction::RadioMode || code!="2")) return false;
    const auto audioStatus=audio_ ? audio_->status.load() : NativeAudio::Free;
    if (!a7682e_ || !digest_valid_ || supply_alarm_ || snapshot_.active || audioStarted_ ||
        queued(Cmd::HealthProbe) ||
        audioStatus==NativeAudio::Busy || audioStatus==NativeAudio::Request ||
        (state_!=ModemState::Idle && state_!=ModemState::Registering) ||
        (mux_active_ && !mux_ready_) || queued(Cmd::CmuxEnable) || queued(Cmd::Cmgs) ||
        queued(Cmd::AutoNetwork) || queued(Cmd::ImsEnable) || queued(Cmd::ImsVerify) ||
        queued(Cmd::SimUnlock) || queued(Cmd::Ussd) || profile_reads_ ||
        (pending_.active && pending_.cmd.kind==Cmd::Pdp)) return false;
    if (action==SimAction::RadioMode || action==SimAction::SelectOperator) {
        const bool radio=action==SimAction::RadioMode;
        if (radio ? (!next.empty() || (code!="2" && code!="13" && code!="38"))
                  : !tools::validSelection(code,next)) return false;
        if (radio && trial_!=GsmTrial::None) {
            if ((trial_!=GsmTrial::Owned && trial_!=GsmTrial::DcsOwned) || code!="2") return false;
            trial=true;
        }
        if (!cfg_.auto_pdp || ((!trial || manual || code!="2") && !d_.sim.canRecordProfile(current_digest_)) ||
            queue_.size()>=cfg_.queue_capacity) return false;
        pdp_=PdpWork{};
        pdp_.busy=true;
        auto& target=pdp_.target;
        target.owner=current_digest_;
        if (radio) {
            pdp_.trial=trial;
            pdp_.manual_trial=trial && manual;
            pdp_.setting_mode=pdp_.valid=true;
            pdp_.write_mode=!trial;
            target.mode=code=="2" ? 2 : code=="13" ? 13 : 38;
            if (pdp_.startingTrial()) {
                trial_flags_=manual ? uint32_t(ManualPath) : 0u;
                trial_cme_=-1;
            }
        } else {
            pdp_.selecting=target.operator_set=true;
            target.operator_plmn.assign(code);
            target.operator_act=next.empty() ? -1 : next.front()-'0';
        }
        pdpNext(trial ? PdpOp::ReadMode : PdpOp::LineFree);
    } else if (action==SimAction::ScanOperators) {
        if (!code.empty() || !next.empty() || queue_.size()>=cfg_.queue_capacity) return false;
        scan_=ScanWork{};
        scan_.owner=current_digest_;
        scan_.started=now_;
        // Keep the UART awake through long periods without any RX or TX.
        // CSCLK is volatile. Only undo a DTR mode enabled by this driver.
        scanNext(csclk_ok_ ? ScanOp::Wake : ScanOp::Current);
    } else {
        if (!next.empty() || !tools::validAt(code)) return false;
        auto cmd=make(Cmd::Tool);
        cmd.arg=14;
        cmd.text=code;
        cmd.timeout_ms=20000;
        if (!push(std::move(cmd),true)) return false;
    }
    pump();
    return true;
}

// COPS may acknowledge a change before COPS? reflects the new mode.
// Wait only between reads. Urgent work inserted ahead of one of these
// reads and all UART receive processing remain runnable throughout.
uint32_t Modem::operatorReadyAt(const Command& c) const {
    if (c.kind==Cmd::Tool && (scan_.step==ScanOp::Detached || scan_.step==ScanOp::Verify))
        return scan_.settled;
    if (c.kind==Cmd::Pdp && (PdpOp(c.arg)==PdpOp::SelectCheck || PdpOp(c.arg)==PdpOp::Dcs))
        return pdp_.verify_at;
    return now_;
}

// Read the current selection before a detached search.
// Change only the volatile operator selection.
// The saved profile, preferred RAT, APN, IMS and RF level are untouched.
void Modem::scanNext(ScanOp step) {
    auto& w=scan_;
    w.step=step;
    auto c=make(Cmd::Tool);
    c.arg=12;
    c.timeout_ms=4000;
    switch (step) {
        case ScanOp::None: return;
        case ScanOp::Wake: c.text="AT+CSCLK=0"; c.timeout_ms=9000; break;
        case ScanOp::Sleep: c.text="AT+CSCLK=1"; c.timeout_ms=9000; break;
        case ScanOp::Current: case ScanOp::ReadNumeric:
        case ScanOp::Detached: case ScanOp::Verify:
            c.text="AT+COPS?"; c.prefix="+COPS:"; break;
        case ScanOp::Numeric: c.text="AT+COPS=3,2"; break;
        case ScanOp::LineFree: c.text="AT+CLCC"; c.prefix="+CLCC:"; break;
        case ScanOp::Detach: log("scan detach"); c.text="AT+COPS=2"; c.timeout_ms=65000; break;
        case ScanOp::CheckCS: c.text="AT+CREG?"; c.prefix="+CREG:"; break;
        case ScanOp::CheckEPS: c.text="AT+CEREG?"; c.prefix="+CEREG:"; break;
        case ScanOp::Contexts: c.text="AT+CGACT?"; c.prefix="+CGACT:"; break;
        case ScanOp::Search: log("scan search"); c.text="AT+COPS=?"; c.timeout_ms=65000; break;
        case ScanOp::Rejoin:
            log("scan rejoin");
            c.text="AT+COPS=0";
            if (w.mode==1) {
                c.text="AT+COPS=1,2,\""+w.plmn+"\"";
                if (w.act>=0) c.text+=","+std::to_string(w.act);
            }
            c.timeout_ms=65000;
            break;
        case ScanOp::RestoreFormat: c.text="AT+COPS=3,"+std::to_string(w.format); break;
    }
    if (!push(std::move(c),true)) {
        w.error="Network restore failed";
        scanFinish();
    }
}

void Modem::scanRestore(const char* error) {
    auto& w=scan_;
    if (error) w.error=error;
    if (w.detached) return scanNext(ScanOp::Rejoin);
    if (w.format_changed) return scanNext(ScanOp::RestoreFormat);
    scanFinish();
}

void Modem::scanFinish() {
    if (scan_.restore_sleep && !powering_off_ && !supply_alarm_ && digest_valid_ &&
        sameSim(scan_.owner,current_digest_)) {
        scan_.restore_sleep=false;
        return scanNext(ScanOp::Sleep);
    }
    auto w=std::move(scan_);
    scan_=ScanWork{};
    log(w.error ? "scan failed" : "scan done");
    if (!w.reported) {
        ModemEvent e;
        e.type=ModemEvent::Type::SimService;
        e.id=12;
        // A verified list still belongs to this SIM when COPS was refused.
        // Keep a failed restoration distinct from an unusable scan.
        e.value=w.rejoin_failed && !w.rows.empty() && !powering_off_ && !supply_alarm_ &&
                digest_valid_ && sameSim(w.owner,current_digest_) ? 1 : 0;
        e.flag=!w.error || e.value;
        if (e.flag) e.text=std::move(w.rows);
        else e.text=w.error;
        emit(std::move(e));
    }
    if (w.step>=ScanOp::Detach && !supply_alarm_ && !powering_off_ && digest_valid_ &&
        (state_==ModemState::Idle || state_==ModemState::Registering)) {
        refreshNetwork();
        operator_refresh_=true;
    }
}

void Modem::scanResult(Pending& p,const Result& r) {
    auto& w=scan_;
    if (p.sim_invalidated || !digest_valid_ || !sameSim(w.owner,current_digest_) ||
        powering_off_ || supply_alarm_) {
        w.error=supply_alarm_ ? "Voltage alarm" : powering_off_ ? "Power off requested" : "SIM removed";
        return scanFinish();
    }
    if (w.reported && w.step<ScanOp::Rejoin) return scanRestore();
    const bool intact=!p.cancelled && reader_.droppedLines()==p.cmd.client;
    const bool ok=r.ok() && intact;
    const bool one=ok && p.lines.size()==1;
    at::Cops op;
    const auto read=[&] { return one && at::parseCops(p.lines.front(),op); };
    const auto invalid="Network status unknown";
    const auto detached="Detach failed";
    switch (w.step) {
        case ScanOp::None: return;
        case ScanOp::Wake:
            if (!ok) return scanRestore(invalid);
            return scanNext(ScanOp::Current);
        case ScanOp::Sleep:
            csclk_ok_=ok;
            if (!ok) {
                diagnostic(0,"CSCLK unconfirmed / DTR low");
                retrySleep_=cfg_.managed_standby;
                sleepRejectedAt_=now_;
            }
            return scanFinish();
        case ScanOp::Current: case ScanOp::ReadNumeric: {
            if (!read()) return scanRestore(invalid);
            if (w.step==ScanOp::Current) {
                w.mode=op.mode;
                w.format=op.format;
                if (!w.mode) return scanNext(ScanOp::LineFree);
                // Mode 4 may already represent a fallback carrier. It
                // cannot tell us which PLMN was originally requested.
                if (w.mode!=1 || w.format<0) return scanRestore(invalid);
                if (w.format!=2) return scanNext(ScanOp::Numeric);
            }
            if (op.mode!=1 || op.format!=2 || !simDigits(op.oper,5,6) ||
                (op.act!=-1 && op.act!=0 && op.act!=3 && op.act!=7)) return scanRestore(invalid);
            w.plmn=op.oper;
            w.act=op.act;
            return scanNext(ScanOp::LineFree);
        }
        case ScanOp::Numeric:
            if (!ok) return scanRestore(invalid);
            return scanNext(ScanOp::ReadNumeric);
        case ScanOp::LineFree:
            if (!ok || !p.lines.empty() || queued(Cmd::Cmgs) || queued(Cmd::Cmgr) || queued(Cmd::Cmgd))
                return scanRestore(invalid);
            return scanNext(ScanOp::Detach);
        case ScanOp::Detach:
            // A timeout may mask a successful detach. Always verify the
            // original mode on the way out, even after an unsuccessful scan.
            if (!ok) return scanRestore(detached);
            w.settled=now_+1000;
            w.verify_until=now_+5000;
            return scanNext(ScanOp::Detached);
        case ScanOp::Detached:
            if (!read() || op.mode!=2) {
                if (!due(w.verify_until) && intact && (r.ok() || r.code==30)) {
                    w.settled=now_+1500;
                    return scanNext(ScanOp::Detached);
                }
                return scanRestore(detached);
            }
            return scanNext(ScanOp::CheckCS);
        case ScanOp::CheckCS: case ScanOp::CheckEPS: {
            at::Reg reg;
            const bool cs=w.step==ScanOp::CheckCS;
            if (!one || !(cs ? at::parseCreg(p.lines.front(),reg) : at::parseCereg(p.lines.front(),reg)) ||
                reg.unsolicited || (reg.stat!=0 && (cs || reg.stat!=11))) return scanRestore(detached);
            registrationReport(cs,reg);
            return scanNext(cs ? ScanOp::CheckEPS : ScanOp::Contexts);
        }
        case ScanOp::Contexts:
            if (!ok || registered_) return scanRestore(detached);
            for (const auto& line:p.lines) {
                std::string_view text;
                at::Field fields[at::kLimitFields];
                size_t n=0;
                int32_t cid=0,active=-1;
                if (!at::afterPrefix(line,p.cmd.prefix,text) || !at::splitFields(text,fields,n) ||
                    n!=2 || !at::parseIntRange(fields[0],0,15,cid) || !at::parseIntRange(fields[1],0,0,active))
                    return scanRestore(detached);
            }
            return scanNext(ScanOp::Search);
        case ScanOp::Search: {
            if (!intact) return scanRestore("Incomplete response");
            if (!r.ok()) return scanRestore(r.final==at::Final::None ? "Timeout" : "Operator scan failed");
            std::vector<tools::Operator> rows;
            if (!tools::parseScan(p.cmd.payload,rows)) return scanRestore("Invalid operator list");
            w.rows=std::move(p.cmd.payload);
            return scanRestore();
        }
        case ScanOp::Rejoin:
            // The readback, not the command's final alone, confirms mode.
            w.settled=now_;
            w.verify_until=now_+26000;
            return scanNext(ScanOp::Verify);
        case ScanOp::Verify: {
            const bool known=read();
            const bool same=known && op.mode==w.mode && (!w.mode ||
                (op.format==2 && w.plmn==op.oper && (w.act<0 || op.act==w.act ||
                 ((w.act==0 || w.act==3) && (op.act==0 || op.act==3)))));
            if (!same && !due(w.verify_until) && uint32_t(now_-w.started)<247000u &&
                (known || (r.final==at::Final::CmeError && r.code==30))) {
                w.settled=now_+1500;
                return scanNext(ScanOp::Verify);
            }
            if (!same) {
                w.error="Network restore failed";
                w.rejoin_failed=true;
            }
            else scan_detached_=false;
            w.detached=false;
            if (w.format>=0 && (!known || op.format!=w.format)) w.format_changed=true;
            return scanRestore();
        }
        case ScanOp::RestoreFormat:
            if (!ok) w.error="Network restore failed";
            return scanFinish();
    }
}

void Modem::interruptTool(const char* reason,bool forCall) {
    if (!queued(Cmd::Tool)) return;
    if (scan_.step!=ScanOp::None) {
        if (!scan_.reported) {
            scan_.reported=true;
            ModemEvent e;
            e.type=ModemEvent::Type::SimService;
            e.id=12;
            e.flag=false;
            e.text=reason;
            emit(std::move(e));
        }
        if (forCall) {
            // Let the pending record drain. Cleanup is deferred behind
            // call controls and resumes only when the line is free.
            if ((pending_.active && pending_.cmd.kind==Cmd::Tool) || scan_.step>=ScanOp::Rejoin) return;
            queue_.erase(std::remove_if(queue_.begin(),queue_.end(),
                [](const Command& cmd) { return cmd.kind==Cmd::Tool; }),queue_.end());
            return scanRestore();
        }
        scan_=ScanWork{};
    }
    // Keep ownership of any in-flight response until its terminal record.
    // Discard the result, report cancellation once and never replay a write.
    auto cancel=[&](Command& cmd) {
        if (cmd.kind!=Cmd::Tool || !cmd.arg) return;
        if (cmd.arg==12) { cmd.arg=0; return; }
        ModemEvent e;
        e.type=ModemEvent::Type::SimService;
        e.id=cmd.arg;
        e.flag=false;
        e.text=reason;
        cmd.arg=0;
        cmd.payload.clear();
        emit(std::move(e));
    };
    if (pending_.active) cancel(pending_.cmd);
    for (auto& cmd:queue_) cancel(cmd);
    queue_.erase(std::remove_if(queue_.begin(),queue_.end(),
        [](const Command& cmd) { return cmd.kind==Cmd::Tool; }),queue_.end());
}

void Modem::toolLine(std::string_view line, bool final) {
    auto& p=pending_;
    const std::string_view cmd=p.cmd.text;
    const bool scan=cmd=="AT+COPS=?";
    if (final && scan) return;
    if (!final) {
        // A solicited row can have the same prefix as a live indication.
        // Split those by grammar, not arrival order. Never let a diagnostic
        // query change the driver's cached registration or consume a ring.
        auto clean=line;
        while (!clean.empty() && (clean.front()==' ' || clean.front()=='\t')) clean.remove_prefix(1);
        if (scan && (startsWith(clean,"*") || startsWith(clean,"^") ||
                     clean=="SMS DONE" || clean=="PB DONE" || clean=="Call Ready"))
            return handleUrc(clean);
        if (looksLikeUrc(clean)) {
            auto name=cmd.substr(2);
            name=name.substr(0,name.find_first_of("=?"));
            const bool match=!name.empty() && startsWith(clean,name) &&
                clean.size()>name.size() && clean[name.size()]==':';
            const bool listed=cmd=="AT+CLAC" && clean.size()>1 &&
                clean.find_first_not_of("+ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")==clean.npos;
            if (!match && !listed) return handleUrc(clean);
            at::Reg reg;
            if ((name=="+CREG" && at::parseCreg(clean,reg) && reg.unsolicited) ||
                (name=="+CEREG" && at::parseCereg(clean,reg) && reg.unsolicited) ||
                ((name=="+CGREG" || name=="+CNSMOD") && clean.find(',')==clean.npos) ||
                (name=="+CLIP" && clean.find('"')!=clean.npos) ||
                clean=="+CPIN: NOT INSERTED" || clean=="+CPIN: SIM NOT INSERTED" ||
                name=="+SIMCARD" || name=="+CRING" || name=="+CMTI" || name=="+CBM")
                return handleUrc(clean);
            if (name=="+CLCC") handleUrc(clean);
        }
    }
    if (!p.cmd.arg || p.cancelled) return;
    auto& out=p.cmd.payload;
    if (out.size()+line.size()+size_t(!out.empty())>ModemLineReader::kLimitExtended) {
        p.cancelled=true;
        return;
    }
    if (!out.empty()) out+='\n';
    for (unsigned char c:line) {
        if ((c<32 && c!='\t') || c==127) { p.cancelled=true; return; }
        out+=char(c);
    }
}

void Modem::toolResult(Pending& p, const Result& r) {
    if (!p.cmd.arg) return;
    if (p.cmd.arg==12) return scanResult(p,r);
    ModemEvent e;
    e.type=ModemEvent::Type::SimService;
    e.id=p.cmd.arg;
    e.flag=false;
    e.value=r.code;
    if (p.sim_invalidated || inCall() || powering_off_ || supply_alarm_ || !digest_valid_)
        e.text=supply_alarm_ ? "Voltage alarm" : "Interrupted";
    else if (r.final==at::Final::None) e.text="Timeout";
    else if (p.cancelled || reader_.droppedLines()!=p.cmd.client) e.text="Incomplete response";
    else {
        e.flag=r.ok();
        e.text=std::move(p.cmd.payload);
    }
    emit(std::move(e));
}
