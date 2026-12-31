// Included inside jacce::modem in ModemCore.cpp. Only the modem task advances
// this transaction. No sleep, blocking read, additional UART owner or SMS retry.
namespace {
bool sameApn(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    auto fold = [](char c){ return c >= 'A' && c <= 'Z' ? c + 32 : int(c); };
    for (size_t i = 0; i < a.size(); ++i) if (fold(a[i]) != fold(b[i])) return false;
    return true;
}

bool sameSim(const SimDigest& a, const SimDigest& b) {
    return std::memcmp(a.bytes,b.bytes,sizeof a.bytes)==0;
}

bool validRadioMode(int code) { return code==2 || code==13 || code==38; }

bool validOperator(const NetworkProfile& profile) {
    const auto act=profile.operator_act;
    return act>=-1 && tools::validSelection(profile.operator_plmn,act<0 ? "" : std::to_string(act));
}

bool firstContext(const std::vector<std::string>& lines, apn::Context& first) {
    // An empty OK is legal if no profiles are defined. A malformed record
    // or a duplicate CID 1 cannot be treated as an empty profile.
    for (const auto& line : lines) {
        apn::Context ctx;
        if (!apn::parseContext(line, ctx)) {
            // Different firmware may expose service CIDs with proprietary fields.
            std::string_view rest;
            int32_t id = 0;
            if (!at::afterPrefix(line, "+CGDCONT:", rest)) return false;
            const auto comma = rest.find(',');
            if (comma == rest.npos || !at::parseIntRange(at::Field{rest.substr(0, comma)}, 2, 15, id)) return false;
            continue;
        }
        if (ctx.cid != 1) continue;
        if (first.cid == 1) return false;
        first = std::move(ctx);
    }
    return true;
}
}

void Modem::observeProfile(std::string_view apnName, bool ipv4, int ims, int mode, bool chosen) {
    if (!cfg_.auto_pdp || !a7682e_ || !digest_valid_ || pdp_.restoring) return;
    NetworkProfile value;
    value.owner=current_digest_;
    if (!apnName.empty()) {
        if (!apn::internet(apnName)) return;
        value.apn.assign(apnName);
        value.ipv4=ipv4;
    }
    if (ims==0 || ims==1) value.ims=int8_t(ims);
    if (validRadioMode(mode) && trial_==GsmTrial::None) value.mode=int8_t(mode);
    if (value.apn.empty() && value.ims<0 && value.mode<0) return;
    if (chosen) d_.sim.chosenProfile(value);
    else d_.sim.observeProfile(value);
}

// Runs once at a real power-up or SIM insertion, before automatic discovery.
// The storage adapter owns both the durable request and its acknowledgement.
bool Modem::beginProfile() {
    // Do not consume a pending import or replay a PLMN if the modem
    // still has a temporary band mask or an unverified operator choice.
    if (trial_==GsmTrial::DcsOwned) return true;
    if (profile_checked_) return false;
    profile_checked_=true;
    NetworkProfile profile;
    profile.owner=current_digest_;
    const auto state=d_.sim.pendingProfile(profile);
    if (state!=ProfileState::Waiting)
        return state==ProfileState::Failed || state==ProfileState::Applying || state==ProfileState::Unavailable;
    pdp_after_attach_=ipcp_refused_=dual_verified_=false;
    if (!sameSim(profile.owner,current_digest_)) {
        d_.sim.profileState(ProfileState::Waiting);
        return true;
    }
    // An interrupted import must not immediately reapply the failed RAT.
    // Leave its receipt intact for a subsequent explicit recovery.
    if ((gsm_.attempted && profile.mode==13) || (trial_!=GsmTrial::None && profile.mode>=0) ||
        pdp_.busy || supply_alarm_ || powering_off_ || inCall() || hold_awake_ ||
        queued(Cmd::Cmgs) || mux_active_ || queued(Cmd::CmuxEnable) ||
        (!profile.apn.empty() && !apn::internet(profile.apn)) ||
        (profile.apn.empty() && (profile.ipv4 || (profile.mode<0 && profile.ims<0 && !profile.operator_set))) ||
        (profile.operator_set && !validOperator(profile)) ||
        (profile.mode!=-1 && !validRadioMode(profile.mode)) || profile.ims < -1 || profile.ims>1) {
        d_.sim.profileState(ProfileState::Failed);
        return true;
    }
    pdp_=PdpWork{};
    pdp_.busy=pdp_.restoring=true;
    pdp_.target=std::move(profile);
    pdp_.name=pdp_.target.apn;
    pdp_.want_ipv4=pdp_.target.ipv4;
    pdp_.valid=pdp_.name.empty();
    pdp_.label=pdp_.valid ? "NO APN" : pdp_.want_ipv4 ? "IPV4 / PPP" : "IPV4V6 / SAVED";
    d_.sim.profileState(ProfileState::Applying);
    diagnostic(12,"CHECKING");
    if (pdp_.valid && pdp_.target.mode<0 && pdp_.target.ims<0) applyProfile();
    else pdpNext(!pdp_.valid ? PdpOp::Read : pdp_.target.mode>=0 ? PdpOp::ReadMode : PdpOp::ReadIms);
    return true;
}

void Modem::applyProfile() {
    if (pdp_.write_mode || pdp_.write_ims || !pdp_.valid) return pdpNext(PdpOp::LineFree);
    if (pdp_.modified) return verifyProfile();
    pdpFinish(true,pdp_.label.c_str());
}

void Modem::verifyProfile() {
    // Verify again after all writes, CFUN recovery and the SIM digest check.
    if (pdp_.target.mode>=0) return pdpNext(PdpOp::VerifyMode);
    if (pdp_.target.ims>=0) return pdpNext(PdpOp::VerifyIms);
    pdpNext(PdpOp::VerifyProfile);
}

void Modem::noteIpcpLoop() {
    // Called only for a burst of FCS-verified IPCP refusals before IP-up.
    // A timeout, poor signal, IPv6CP or an ordinary disconnect is not proof.
    if (!repair_used_ && dual_verified_ && digest_valid_ && registered_ && cereg_ == 1 &&
        state_ == ModemState::Idle && mux_ready_ && !pdp_.busy && !powering_off_) {
        ipcp_refused_ = true;
        ipcp_refused_at_ = d_.clock.nowMs();
    }
}

bool Modem::tryPppRecovery(bool wanted) {
    if (!wanted && pdp_.repair && !pdp_.cycling && !pdp_.await_identity) pdpInterrupt();
    if (!ipcp_refused_) return false;
    const uint32_t elapsed = d_.clock.nowMs() - ipcp_refused_at_;
    if (!wanted || elapsed > 45000 || !dual_verified_ || repair_used_ || !digest_valid_ ||
        !registered_ || cereg_ != 1 || state_ != ModemState::Idle || powering_off_ ||
        ims_registered_ == 1 || sim_changed_ || supply_alarm_ || pdp_radio_error_ ||
        std::memcmp(pdp_seen_sim_.bytes, current_digest_.bytes, sizeof current_digest_.bytes)) {
        ipcp_refused_ = false;
        return false;
    }
    // Allow normal IMS registration, PPP teardown and the post-data
    // SMS sweep to finish. Never modify a live or unknown IMS attachment.
    if (elapsed < 10000 || ims_registered_ != 0 || !canParkMuxData() || ri_scan_pending_ ||
        !reads_.empty() || !deletes_.empty() || concat_.pending() || dtr_high_ || waking_) return false;
    ipcp_refused_ = false;
    repair_used_ = true;
    if (!beginPdp(true, {}, false, true)) return false;
    pdp_.repair = true;
    return true;
}

bool Modem::beginPdp(bool requested, std::string_view manual, bool changed, bool ipv4) {
    if (!cfg_.auto_pdp || !a7682e_ || !digest_valid_ || pdp_.busy || queued(Cmd::Tool) || supply_alarm_ ||
        powering_off_ || inCall() || hold_awake_ || queued(Cmd::Cmgs) ||
        (!manual.empty() && !apn::internet(manual)) || !d_.sim.canRecordProfile(current_digest_)) return false;
    SimDigest last;
    ipcp_refused_ = false;
    dual_verified_ = false;
    pdp_ = PdpWork{};
    pdp_after_attach_ = false;
    pdp_.busy = true;
    pdp_.requested = requested;
    const bool saved = d_.sim.loadPdpOwner(last);
    pdp_.other_sim = saved ? std::memcmp(last.bytes, current_digest_.bytes, sizeof last.bytes) != 0 : changed;
    pdp_.known_owner = saved && !pdp_.other_sim;
    pdp_.want_ipv4 = ipv4;
    if (!manual.empty()) pdp_.name.assign(manual);
    diagnostic(12, "CHECKING");
    pdpNext(PdpOp::Read);
    return pdp_.busy;
}

bool Modem::replaySafe() const {
    return state_==ModemState::Registering && !registered_ && !inCall() &&
        creg_!=2 && cereg_!=2 && gsm_.manual && !gsm_.forced && !gsm_.suspend_manual &&
        !gsm_.pending && !gsm_.attempted && trial_==GsmTrial::None &&
        digest_valid_ && sameSim(manual_operator_owner_,current_digest_) &&
        !hold_awake_ && !mux_active_ && !powering_off_ && !supply_alarm_ &&
        !recovery_mode_ && !snapshot_.active && !profile_reads_ && !audioStarted_ &&
        !ri_scan_pending_ && !queued(Cmd::CmuxEnable) && !queued(Cmd::Cmgs) &&
        !queued(Cmd::Cmgr) && !queued(Cmd::Cmgd) && !queued(Cmd::Tool) &&
        !queued(Cmd::Ussd) && !queued(Cmd::AutoNetwork) && !queued(Cmd::SimUnlock);
}

void Modem::checkStalledReplay() {
    // Allow normal registration polling and incoming activity during the
    // grace period. Consume this opportunity once, even on a failed check.
    if (replay_check_!=ReplayCheck::Grace) return;
    if (!replaySafe() || pdp_.busy || due(replay_at_+30000u)) {
        replay_check_=ReplayCheck::None;
        return;
    }
    if (!due(replay_at_+15000u) || pending_.active || !queue_.empty()) return;
    replay_check_=ReplayCheck::Verify;
    pdp_=PdpWork{};
    pdp_.busy=pdp_.selecting=pdp_.release_operator=pdp_.stalled_replay=true;
    pdp_.target.owner=current_digest_;
    pdp_.target.operator_set=true;
    pdpNext(PdpOp::ReplayCard);
}

void Modem::pdpNext(PdpOp op) {
#if !defined(ESP_PLATFORM)
    if (op==PdpOp::ReadMode && pdp_.trial && !pdp_.startingTrial()) stopPacketSample();
#endif
    Command c = make(Cmd::Pdp);
    c.arg = int32_t(op);
    c.timeout_ms = 3000;
    switch (op) {
        case PdpOp::Dcs: return pdpInterrupt(); // use dcsNext with an explicit subcommand
        case PdpOp::Read: case PdpOp::Verify: case PdpOp::Detached: case PdpOp::VerifyProfile:
            c.text = "AT+CGDCONT?"; c.prefix = "+CGDCONT:"; c.timeout_ms = 6000; break;
        case PdpOp::Dynamic:
            // Optional TS 27.007 query. Accept ERROR for unsupported commands.
            c.text = "AT+CGCONTRDP=1"; c.prefix = "+CGCONTRDP:"; break;
        case PdpOp::Mnc: c.text = "AT+CRSM=176,28589,0,0,4"; c.prefix = "+CRSM:"; break;
        case PdpOp::HomeReg: c.text = "AT+CEREG?"; c.prefix = "+CEREG:"; break;
        case PdpOp::Format: c.text = "AT+COPS=3,2"; break;
        case PdpOp::Operator: c.text = "AT+COPS?"; c.prefix = "+COPS:"; break;
        case PdpOp::RestoreFormat: c.text = "AT+COPS=3,0"; break;
        case PdpOp::Provider: c.text = "AT+CSPN?"; c.prefix = "+CSPN:"; break;
        case PdpOp::LineFree: c.text = "AT+CLCC"; c.prefix = "+CLCC:"; break;
        case PdpOp::CheckIms: c.text = "AT+CIREG?"; c.prefix = "+CIREG:"; break;
        case PdpOp::ReplayCard: c.text="AT+CICCID"; c.prefix="+ICCID:"; break;
        case PdpOp::ReplaySubscriber: c.text="AT+CIMI"; c.bare=true; break;
        case PdpOp::ReplayCs: c.text="AT+CREG?"; c.prefix="+CREG:"; break;
        case PdpOp::ReplayEps: c.text="AT+CEREG?"; c.prefix="+CEREG:"; break;
        case PdpOp::ReadMode: case PdpOp::VerifyMode: case PdpOp::CheckOperatorMode: case PdpOp::ReplayMode:
            c.text="AT+CNMP?"; c.prefix="+CNMP:"; break;
        case PdpOp::TrialRestored: case PdpOp::TrialAttached:
            c.text="AT+CGATT?"; c.prefix="+CGATT:"; c.timeout_ms=9000; break;
        case PdpOp::TrialAttach:
            c.text="AT+CGATT=1"; c.timeout_ms=9000; break;
        case PdpOp::ReadIms: case PdpOp::VerifyIms:
            c.text="AT*IMSRCFG=\"switch\""; c.prefix="*IMSRCFG:"; break;
        case PdpOp::WriteMode:
            c.text="AT+CNMP="+std::to_string(pdp_.target.mode); c.timeout_ms=12000; break;
        case PdpOp::SelectNetwork: {
            const auto& t=pdp_.target;
            if (!t.operator_set || !validOperator(t)) return pdpInterrupt();
            if (t.operator_plmn.empty()) c.text="AT+COPS=0";
            else {
                c.text="AT+COPS=1,2,\""+t.operator_plmn+"\"";
                if (t.operator_act>=0) c.text+=","+std::to_string(t.operator_act);
            }
            // A user-selected GSM registration can outlive a full search.
            // Retain the shorter watched deadline for automatic boot replay.
            const bool gsm=!pdp_.restoring && !pdp_.release_operator &&
                (t.operator_act==0 || t.operator_act==3);
            c.timeout_ms=gsm ? 120000 : 65000;
            break;
        }
        case PdpOp::SelectFormat: c.text="AT+COPS=3,2"; break;
        case PdpOp::SelectCheck: c.text="AT+COPS?"; c.prefix="+COPS:"; c.timeout_ms=4000; break;
        case PdpOp::SelectRestore: c.text="AT+COPS=3,0"; break;
        case PdpOp::WriteIms: c.text=make(Cmd::ImsEnable).text; c.timeout_ms=9000; break;
        case PdpOp::Write:
            c.text = pdp_.want_ipv4 ? "AT+CGDCONT=1,\"IP\",\"" + pdp_.name + "\""
                                     : "AT+CGDCONT=1,\"IPV4V6\",\"" + pdp_.name + "\"";
            c.timeout_ms = 12000;
            break;
        case PdpOp::Minimum: c.text = "AT+CFUN=0"; c.timeout_ms = 20000; break;
        case PdpOp::Online: c.text = "AT+CFUN=1"; c.timeout_ms = 20000; break;
        case PdpOp::Function: c.text = "AT+CFUN?"; c.prefix = "+CFUN:"; break;
    }
    if (!push(std::move(c), true)) pdpInterrupt();
}

void Modem::pdpInterrupt() {
    replay_check_=ReplayCheck::None;
    interruptTool();
    if (snapshot_.active) return cancelBackupSnapshot();
    // A SIM swap, shutdown or startup banner can discard the verification
    // command after a persistent mode/switch change has left the UART.
    if (profile_reads_) {
        d_.sim.profileIncomplete(current_digest_,profile_reads_);
        profile_reads_=0;
    }
    if (!pdp_.busy) return;
    if (pending_.active && pending_.cmd.kind==Cmd::Pdp) pending_.sim_invalidated=true;
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(),
                [](const Command& c){ return c.kind == Cmd::Pdp; }), queue_.end());
    pdpFinish(false, "INTERRUPTED");
}

void Modem::pdpFinish(bool ok, const char* label) {
    const bool requested = pdp_.requested;
    const bool restoring = pdp_.restoring;
    if ((restoring || pdp_.selecting || pdp_.setting_mode) &&
        (!digest_valid_ || !sameSim(pdp_.target.owner,current_digest_))) ok=false;
    // Both an explicit end and recovery at boot must pass the same
    // readback. A failed verification leaves the receipt for the next boot.
    if (pdp_.trial && ok && !pdp_.startingTrial()) {
        const bool dcs=trial_==GsmTrial::DcsOwned;
        const bool cleared=dcs ? d_.sim.setDcsTrial(current_digest_,false) :
                            trial_==GsmTrial::Owned && d_.sim.setGsmTrial(current_digest_,false);
        if (cleared) {
            trial_=GsmTrial::None;
            if (dcs && pdp_.gsm_rollback) {
                // This SIM was already configured before the trial. A
                // successful modem restart has just verified its operator,
                // bands and mode. Do not start a second PLMN replay or APN
                // discovery in initDone, or consume a queued import.
                gsm_.suspend_manual=true;
                profile_checked_=true;
                pdp_seen_sim_=current_digest_;
                pdp_seen_=true;
            }
        }
        else { ok=false; label="RESTORE PENDING"; }
    }
    if (!ok && pdp_.trial)
        trial_flags_|=pdp_.startingTrial() ? DcsFailure : DcsRestoreFailure;
#if !defined(ESP_PLATFORM)
    if (!ok && pdp_.trial) stopPacketSample();
#endif
    if (pdp_.gsm_rollback) {
        if (ok) {
            gsm_.forced=false;
            if (!pdp_.trial) d_.sim.observeProfile(pdp_.target);
            log("GSM rollback / AUTO verified");
        } else {
            if (pdp_.modified && !pdp_.trial) d_.sim.profileIncomplete(pdp_.target.owner,4);
            log("GSM rollback / not confirmed");
        }
        pdp_=PdpWork{};
        return;
    }
    if (ok && pdp_.selecting) {
        scan_detached_=false;
        if (pdp_.target.operator_plmn.empty()) manual_operator_owner_={};
    }
    if (pdp_.release_operator) {
        if (pdp_.stalled_replay) {
            replay_check_=ReplayCheck::None;
            pdp_=PdpWork{};
            // Deliberately leave the original profile and its result alone.
            // This boot has already consumed its only PLMN replay.
            if (ok) {
                gsm_.manual=false;
                gsm_.suspend_manual=true;
                operator_refresh_=true;
                next_reg_poll_=now_;
                log("GSM replay stalled / AUTO operator verified");
            }
            return;
        }
        pdp_=PdpWork{};
        if (!ok) diagnostic(12,"NETWORK ERROR");
        else if (!beginProfile()) beginPdp(false,{},sim_changed_);
        return;
    }
    // COPS is volatile. Apply it last, after any RF restart, and include
    // readback in the same acknowledgement as the rest of the profile.
    if (ok && restoring && pdp_.target.operator_set && !pdp_.selecting) {
        pdp_.selecting=true;
        return pdpNext(pdp_.target.operator_plmn.empty() ? PdpOp::LineFree : PdpOp::CheckOperatorMode);
    }
    if (!restoring && (pdp_.selecting || pdp_.setting_mode)) {
        const auto& t=pdp_.target;
        if (!pdp_.trial) {
            if (ok) d_.sim.chosenProfile(t);
            else if (pdp_.modified || pdp_.selection_sent)
                d_.sim.profileIncomplete(t.owner,pdp_.setting_mode ? 4 : 8);
        }
        ModemEvent e;
        e.type=ModemEvent::Type::SimService;
        e.id=pdp_.setting_mode ? 11 : 13;
        e.flag=ok;
        e.value=!ok ? -1 : pdp_.setting_mode ? int(t.mode) : int(!t.operator_plmn.empty());
        e.value2=t.operator_act;
        if (!ok) e.text=label;
        else if (pdp_.selecting) e.text=t.operator_plmn;
        pdp_=PdpWork{};
        emit(std::move(e));
        if (state_==ModemState::Idle || state_==ModemState::Registering) {
            operator_refresh_=true;
            refreshNetwork();
            readRadio();
        }
        return;
    }
    // Some releases expose the default APN only after the first EPS attach.
    // Retry discovery once, never a failed write or a failed RF transition.
    if (!requested && !restoring && !pdp_retried_ && std::strcmp(label, "APN REQUIRED") == 0 &&
        cereg_ != 1 && cereg_ != 5) pdp_after_attach_ = true;
    if (ok && (!restoring || !pdp_.name.empty())) {
        // A successful selection has either matched the existing CID 1 or
        // passed the write/readback and identity checks. No IMS/service CID.
        const auto& apnName = pdp_.name.empty() ? pdp_.saved : pdp_.name;
        if (!requested && !restoring && !pdp_.want_ipv4 && apn::internet(apnName)) {
            verified_apn_ = apnName;
            dual_verified_ = true;
        }
        if (apn::internet(apnName)) diagnostic(15, apnName);
        SimDigest last;
        const bool bound=(d_.sim.loadPdpOwner(last) && sameSim(last,current_digest_)) ||
                         d_.sim.savePdpOwner(current_digest_);
        if (!bound && restoring) { ok=false; label="PREFERENCE ERROR"; }
        if (requested || restoring) {
            SimDigest previous;
            const bool enabled = d_.sim.loadPppPreference(previous) &&
                !std::memcmp(previous.bytes, current_digest_.bytes, sizeof previous.bytes);
            if (enabled != pdp_.want_ipv4 &&
                !d_.sim.savePppPreference(pdp_.want_ipv4 ? current_digest_ : SimDigest{})) {
                ok = false;
                label = "PREFERENCE ERROR";
            }
        }
        if (ok && !restoring)
            observeProfile(pdp_.saved,pdp_.want_ipv4,-1,-1,requested && !pdp_.repair);
        // The modem may have committed the APN even if the separate NVS
        // ownership write failed. Keep the actual value but inhibit backup.
        if (!bound && !restoring) d_.sim.profileIncomplete(current_digest_,1);
    }
    if (restoring) {
        d_.sim.profileState(!ok ? ProfileState::Failed :
                            pdp_.mismatch ? ProfileState::Mismatch : ProfileState::Applied);
        if (ok) d_.sim.observeProfile(pdp_.target);
    } else if (!ok && (pdp_.modified || std::strcmp(label,"READ ERROR")==0 ||
               std::strcmp(label,"PREFERENCE ERROR")==0 ||
               (pdp_.known_owner && std::strcmp(label,"PROTECTED")==0))) {
        d_.sim.profileIncomplete(pdp_seen_sim_,1);
    }
    const bool discover=ok && restoring && pdp_.name.empty() && pdp_.target.operator_set;
    diagnostic(12, label);
    pdp_ = PdpWork{};
    if (discover) beginPdp(false,{},sim_changed_);
    if (requested) {
        ModemEvent e;
        e.type = ModemEvent::Type::SimService;
        e.id = 10;
        e.flag = ok;
        e.value = ok ? 1 : 0;
        emit(e);
    }
    if (requested && (state_ == ModemState::Idle || state_ == ModemState::Registering)) {
        if (!queued(Cmd::ImsReg)) push(make(Cmd::ImsReg));
    }
}

void Modem::pdpSelect(std::string name, const char* label) {
    if (!apn::internet(name)) return pdpFinish(false, "APN REQUIRED");
    pdp_.name = std::move(name);
    pdp_.label = label;
    if ((pdp_.want_ipv4 ? pdp_.was_ipv4 : pdp_.dual) && sameApn(pdp_.name, pdp_.saved)) {
        // Never cycle on every boot. A user-confirmed recheck can explicitly
        // re-attach once if the verified profile already matches but IMS is down.
        if (!pdp_.requested || pdp_.want_ipv4 || ims_registered_ == 1)
            return pdpFinish(true, pdp_.label.c_str());
        pdp_.valid = true;
    }
    pdpNext(pdp_.repair ? PdpOp::CheckIms : PdpOp::LineFree);
}

void Modem::pdpRestarted(bool online) {
    pdp_radio_error_ = !online || !pdp_.off_ok;
    diagnostic(13, pdp_radio_error_ ? "RADIO ERROR" : "CHECKING");
    if (!pdp_.valid && startsWith(pdp_.label, "IPV4")) pdp_.label = "INTERRUPTED";
    pdp_.cycling = false;
    pdp_.await_identity = true;
    // Start from CPIN, not from stale CREG, CIREG or SIM storage state.
    // The same SIM cannot cause another automatic CFUN through pushSimInit().
    queue_.clear();
    reads_.clear();
    deletes_.clear();
    cpms_known_ = digest_valid_ = cpin_retry_ = false;
    sim_retries_ = sim_failure_retries_ = consecutive_timeouts_ = 0;
    iccid_.clear();
    imsi_.clear();
    smsc_hex_.clear();
    ims_registered_ = ims_caps_ = -1;
    creg_ = cereg_ = 4;
    registered_ = false;
    if (!online) {
        pdpFinish(false, pdp_.label.c_str());
        fail(ErrorReason::Unresponsive);
        return;
    }
    push(make(Cmd::CpinQuery));
}

void Modem::pdpResult(PdpOp op, const Result& r, const Pending& p) {
    auto& w = pdp_;
    const bool ok = r.ok() && !p.cancelled && reader_.droppedLines() == p.cmd.client;
    // A refusal preserves the current GSM protection.
    // Without a final response, the applied selection remains unknown.
    if ((op==PdpOp::WriteMode || op==PdpOp::SelectNetwork) && r.final!=at::Final::None && !r.ok())
        gsm_=w.before_radio;
    const bool single = ok && p.lines.size() == 1;
    const auto integer=[&](int32_t& v) {
        std::string_view text;
        return single && at::afterPrefix(p.lines.front(),p.cmd.prefix,text) && at::parseInt(text,v);
    };
    const bool explicitChange=!w.restoring && (w.setting_mode || w.selecting);
    if (!w.cycling && (inCall() || (hold_awake_ && !explicitChange) || supply_alarm_ || queued(Cmd::Cmgs))) {
        pdpInterrupt();
        return;
    }
    if (w.cycling && (w.sim_removed || supply_alarm_) && op != PdpOp::Online && op != PdpOp::Function) {
        w.label = "INTERRUPTED";
        w.valid = false;
        return pdpNext(PdpOp::Online);
    }
    switch (op) {
        case PdpOp::Dcs: return dcsResult(r,p);
        case PdpOp::Read: {
            apn::Context ctx;
            if (!ok || !firstContext(p.lines, ctx)) return pdpFinish(false, "READ ERROR");
            capabilities_|=NativeAudio::Apn;
            if (ctx.cid == 1 && !ctx.simple && !ctx.mayBeDynamic)
                return pdpFinish(false, "PROTECTED");
            w.check_offline = ctx.mayBeDynamic;
            w.dual = ctx.type == "IPV4V6";
            w.saved = ctx.name;
            w.was_ipv4 = ctx.type == "IP";
            if (w.restoring) {
                w.missing=ctx.cid!=1;
                w.valid=w.saved==w.name && (w.want_ipv4 ? w.was_ipv4 : w.dual);
                // A live address alone cannot distinguish a static profile
                // from an assigned address. Only write after an offline check.
                w.check_offline=true;
                if (w.target.mode>=0) return pdpNext(PdpOp::ReadMode);
                if (w.target.ims>=0) return pdpNext(PdpOp::ReadIms);
                return applyProfile();
            }
            if (w.repair && (!w.dual || !sameApn(w.saved, verified_apn_)))
                return pdpFinish(false, "PROTECTED");
            // Only preserve IPv4 when both the APN owner and the explicit
            // opt-in match this SIM. Never downgrade a dual profile at boot.
            if (!w.requested && w.known_owner && w.was_ipv4 && apn::internet(w.saved)) {
                SimDigest owner;
                if (d_.sim.loadPppPreference(owner) &&
                    !std::memcmp(owner.bytes, current_digest_.bytes, sizeof owner.bytes)) {
                    w.want_ipv4=true;
                    return pdpFinish(true, "IPV4 / PPP");
                }
            }
            if (w.want_ipv4) {
                // A manual family change never borrows a different SIM's APN.
                if (!w.known_owner || !apn::internet(w.saved) || (!w.dual && !w.was_ipv4))
                    return pdpFinish(false, "PROTECTED");
                w.check_offline = true;
                return pdpSelect(w.saved, "IPV4 / PPP");
            }
            if (w.requested && w.known_owner && w.was_ipv4) w.check_offline = true;
            if (!w.name.empty()) return pdpSelect(w.name, "IPV4V6 / MANUAL");
            if (!w.other_sim && !w.saved.empty())
                return pdpSelect(w.saved, "IPV4V6 / SAVED");
            return pdpNext(PdpOp::Dynamic);
        }
        case PdpOp::Dynamic: {
            int id;
            std::string name;
            if (p.cancelled || reader_.droppedLines() != p.cmd.client)
                return pdpFinish(false, "READ ERROR");
            if (!p.lines.empty()) {
                if (!single || !apn::parseDynamic(p.lines.front(), id, name))
                    return pdpFinish(false, "PROTECTED");
                if (id == 1) {
                    if (!apn::internet(name)) return pdpFinish(false, "PROTECTED");
                    if (!w.other_sim || !sameApn(name, w.saved))
                        return pdpSelect(std::move(name), "IPV4V6 / NETWORK");
                }
            }
            if (imsi_.size() < 6) return pdpFinish(false, "APN REQUIRED");
            return pdpNext(PdpOp::Mnc);
        }
        case PdpOp::Mnc: {
            int digits = 0;
            if (single && apn::parseMncLength(p.lines.front(), digits)) {
                w.home = imsi_.substr(0, 3 + digits);
                return pdpNext(PdpOp::Provider);
            }
            if (r.final == at::Final::None) return pdpFinish(false, "APN REQUIRED");
            return pdpNext(PdpOp::HomeReg);
        }
        case PdpOp::HomeReg: {
            at::Reg reg;
            if (!single || !at::parseCereg(p.lines.front(), reg) || reg.unsolicited || reg.stat != 1)
                return pdpFinish(false, "APN REQUIRED");
            return pdpNext(PdpOp::Format);
        }
        case PdpOp::Format:
            return pdpNext(ok ? PdpOp::Operator : PdpOp::RestoreFormat);
        case PdpOp::Operator: {
            // The serving network is only allowed to resolve MNC length
            // when its entire numeric PLMN equals the prefix of this SIM.
            at::Cops opInfo;
            if (single && at::parseCops(p.lines.front(), opInfo) && opInfo.format == 2 &&
                simDigits(opInfo.oper, 5, 6) && startsWith(imsi_, opInfo.oper) &&
                creg_ != 5 && cereg_ != 5 && creg_ != 7 && cereg_ != 7 && creg_ != 10)
                w.home = opInfo.oper;
            return pdpNext(PdpOp::RestoreFormat);
        }
        case PdpOp::RestoreFormat:
            if (w.home.empty()) return pdpFinish(false, "APN REQUIRED");
            return pdpNext(PdpOp::Provider);
        case PdpOp::Provider: {
            std::string_view spn, rest;
            if (!ok || p.lines.size() > 1) return pdpFinish(false, "APN REQUIRED");
            if (single) {
                at::Field fields[at::kLimitFields];
                size_t n = 0;
                if (!at::afterPrefix(p.lines.front(), "+CSPN:", rest) ||
                    !at::splitFields(rest, fields, n) || n < 1 || n > 2 || !fields[0].quoted)
                    return pdpFinish(false, "APN REQUIRED");
                spn = fields[0].text;
            }
            return pdpSelect(apn::lookup(w.home, spn), "IPV4V6 / SIM");
        }
        case PdpOp::CheckIms:
            if (!single || imsRegistration(p.lines.front()) != 0 || ims_registered_ != 0 ||
                cereg_ != 1 || !registered_) return pdpInterrupt();
            return pdpNext(PdpOp::LineFree);
        case PdpOp::LineFree:
            if (!ok || !p.lines.empty() || queued(Cmd::Cmgr) || queued(Cmd::Cmgd))
                return pdpFinish(false, "INTERRUPTED");
            if (w.trial && trial_!=GsmTrial::Owned && trial_!=GsmTrial::DcsOwned)
                return pdpFinish(false,"INTERRUPTED");
            if (w.dcs!=DcsOp::None) return dcsNext(w.dcs);
            if (w.trial && w.attach_needed) return pdpNext(PdpOp::TrialAttach);
            if (w.selecting) return pdpNext(PdpOp::SelectNetwork);
            if (w.write_mode) return pdpNext(PdpOp::WriteMode);
            if (w.write_ims) return pdpNext(PdpOp::WriteIms);
            if (w.valid || w.check_offline) return pdpNext(PdpOp::Minimum);
            return pdpNext(PdpOp::Write);
        case PdpOp::SelectNetwork:
            if (!ok) {
                // A definite refusal did not confirm a new choice. Silence
                // may hide a successful change and must inhibit backup.
                if (r.final!=at::Final::None && !r.ok()) w.selection_sent=false;
                return pdpFinish(false,"NETWORK ERROR");
            }
            return pdpNext(PdpOp::SelectFormat);
        case PdpOp::SelectFormat:
            w.verify_at=now_;
            w.verify_until=now_+26000;
            return pdpNext(ok ? PdpOp::SelectCheck : PdpOp::SelectRestore);
        case PdpOp::SelectCheck: {
            int mode=-1;
            tools::Operator actual;
            if (single && tools::parseOperator(p.lines.front(),mode,actual)) {
                const auto& t=w.target;
                // GSM and EDGE are the same 2G family. The serving cell
                // can switch between those without changing the selection.
                // A modem may acknowledge a GSM selection while still
                // serving LTE. Missing AcT cannot confirm a requested RAT.
                const bool act=t.operator_act<0 ||
                    actual.act==std::to_string(t.operator_act) ||
                    ((t.operator_act==0 || t.operator_act==3) && (actual.act=="0" || actual.act=="3"));
                w.selection_verified=t.operator_plmn.empty() ? mode==0 :
                    mode==1 && t.operator_plmn==actual.plmn && act;
            }
            if (!w.selection_verified && !due(w.verify_until) &&
                (mode>=0 || (r.final==at::Final::CmeError && r.code==30))) {
                w.verify_at=now_+1500;
                return pdpNext(PdpOp::SelectCheck);
            }
            return pdpNext(PdpOp::SelectRestore);
        }
        case PdpOp::SelectRestore:
            operator_refresh_=true;
            return pdpFinish(ok && w.selection_verified,
                ok && w.selection_verified ? w.label.c_str() : "VERIFY ERROR");
        case PdpOp::Write:
            if (ok) return pdpNext(PdpOp::Verify);
            w.label = "WRITE ERROR";
            if (w.cycling) return pdpNext(PdpOp::Online);
            return pdpFinish(false, "WRITE ERROR");
        case PdpOp::Verify: {
            apn::Context ctx;
            w.valid = ok && firstContext(p.lines, ctx) && ctx.cid == 1 &&
                      ctx.type == (w.want_ipv4 ? "IP" : "IPV4V6") &&
                      (w.restoring ? ctx.name==w.name : sameApn(ctx.name, w.name)) &&
                      (ctx.simple || (!w.cycling && ctx.mayBeDynamic));
            if (w.valid) w.saved=ctx.name;
            if (!w.valid) w.label = "VERIFY ERROR";
            if (w.cycling) return pdpNext(PdpOp::Online);
            if (!w.valid) return pdpFinish(false, "VERIFY ERROR");
            return pdpNext(PdpOp::Minimum);
        }
        case PdpOp::Minimum:
            w.off_ok = ok;
            // Do not assume that a missing final means the radio is still on.
            if (ok && w.check_offline && !w.valid) return pdpNext(PdpOp::Detached);
            return pdpNext(PdpOp::Online);
        case PdpOp::Detached: {
            apn::Context ctx;
            const bool read=ok && firstContext(p.lines,ctx);
            const bool compatible=w.restoring ?
                (w.missing ? ctx.cid!=1 : ctx.cid==1 && ctx.simple && ctx.name==w.saved &&
                    ctx.type==(w.was_ipv4 ? "IP" : "IPV4V6")) :
                (ctx.cid==1 && ctx.simple && (!w.want_ipv4 || (ctx.type=="IPV4V6" && !ctx.name.empty())) &&
                 (ctx.name.empty() || sameApn(ctx.name,w.saved)));
            if (!read || !compatible || supply_alarm_) {
                w.label = "PROTECTED";
                return pdpNext(PdpOp::Online);
            }
            return pdpNext(PdpOp::Write);
        }
        case PdpOp::Online:
            return pdpNext(PdpOp::Function);
        case PdpOp::Function: {
            int32_t level = -1;
            if (integer(level) && level == 1)
                return pdpRestarted(true);
            if (!w.online_retry) {
                w.online_retry = true;
                return pdpNext(PdpOp::Online);
            }
            return pdpRestarted(false);
        }
        case PdpOp::ReplayCard: case PdpOp::ReplaySubscriber: {
            // A hot swap need not produce a SIMCARD indication. Compare
            // both current identifiers without updating any SIM state.
            const bool card=op==PdpOp::ReplayCard;
            char current[24];
            if (!single || !(card ? at::parseIccid(p.lines.front(),current,sizeof current)
                                  : at::parseImsi(p.lines.front(),current,sizeof current)) ||
                (card ? iccid_ : imsi_)!=current) return pdpInterrupt();
            return pdpNext(card ? PdpOp::ReplaySubscriber : PdpOp::ReplayMode);
        }
        case PdpOp::ReplayMode: {
            int32_t mode=-1;
            if (!integer(mode) || mode!=2) return pdpInterrupt();
            return pdpNext(PdpOp::ReplayCs);
        }
        case PdpOp::ReplayCs: case PdpOp::ReplayEps: {
            at::Reg reg;
            const bool cs=op==PdpOp::ReplayCs;
            if (!single || !(cs ? at::parseCreg(p.lines.front(),reg) : at::parseCereg(p.lines.front(),reg)) ||
                reg.unsolicited || (reg.stat!=0 && (cs || reg.stat!=11))) return pdpInterrupt();
            registrationReport(cs,reg);
            return pdpNext(cs ? PdpOp::ReplayEps : PdpOp::LineFree);
        }
        case PdpOp::CheckOperatorMode: {
            // A saved PLMN must not silently override an explicit RAT in
            // either direction. A compatible future boot may reuse it.
            int32_t mode=-1;
            if (!integer(mode) || !validRadioMode(mode)) return pdpFinish(false,"READ ERROR");
            gsm_.forced=mode==13;
            const auto act=w.target.operator_act;
            const bool gsm=act==0 || act==3;
            w.replay_auto=w.restoring && mode==2 && gsm && !w.trial && !w.release_operator;
            if (!(gsm && (mode==38 || gsm_.suspend_manual)) && !(mode==13 && act==7))
                return pdpNext(PdpOp::LineFree);
            w.mismatch=true;
            return pdpFinish(true,mode==38 ? "LTE only" : act==7 ? "GSM only" : "GSM suspended");
        }
        case PdpOp::TrialAttach: {
            // A final result alone cannot confirm the state. If there was
            // no final, leave recovery to the normal bounded UART probes.
            if (!ok) {
                trial_flags_|=AttachError;
                if (r.final==at::Final::None || p.cancelled || reader_.droppedLines()!=p.cmd.client)
                    return pdpFinish(false,"NETWORK ERROR");
            }
            return pdpNext(PdpOp::TrialAttached);
        }
        case PdpOp::TrialRestored: case PdpOp::TrialAttached: {
            int32_t state=-1;
            if (integer(state)) {
                if (state==1) {
                    trial_flags_|=Attached;
                    return pdpFinish(true,w.label.c_str());
                }
                if (state==0 && op==PdpOp::TrialRestored) {
                    w.attach_needed=true;
                    return pdpNext(PdpOp::LineFree);
                }
            }
            trial_flags_|=AttachError;
            return pdpFinish(false,"RESTORE PENDING");
        }
        case PdpOp::ReadMode: case PdpOp::VerifyMode: {
            int32_t mode=-1;
            if (!integer(mode) || !validRadioMode(mode))
                return pdpFinish(false,"READ ERROR");
            if (w.setting_mode) log(mode==2 ? "CNMP 2" : mode==13 ? "CNMP 13" : "CNMP 38");
            // A stale cached preference cannot authorize a persistent
            // write. Also never treat an already automatic modem as ours.
            if (w.trial && op==PdpOp::ReadMode) {
                if (!digest_valid_ || !sameSim(w.target.owner,current_digest_))
                    return pdpFinish(false,"SIM CHANGED");
                if (w.startingTrial()) {
                    if (mode!=2) return pdpFinish(false,"MODE CHANGED");
                    if (!registered_ || cereg_!=1) return pdpFinish(false,"NETWORK ERROR");
                    return dcsNext(DcsOp::InitialBands);
                } else if (mode!=2 && mode!=13) return pdpFinish(false,"MODE CHANGED");
            } else if (w.gsm_rollback && op==PdpOp::ReadMode && mode!=13)
                return pdpFinish(false,"MODE CHANGED");
            if (mode!=w.target.mode) {
                if (op==PdpOp::VerifyMode) return pdpFinish(false,"VERIFY ERROR");
                w.write_mode=true;
            } else if (w.trial) {
                if (mode==13) {
                    trial_flags_|=GsmConfirmed;
                    return dcsNext(DcsOp::CheckModeBands);
                }
                trial_flags_|=AutoConfirmed;
                if (trial_==GsmTrial::DcsOwned) return dcsNext(DcsOp::RestoreName);
                return pdpNext(PdpOp::TrialRestored);
            }
            if (op==PdpOp::ReadMode) {
                if (w.target.ims>=0) return pdpNext(PdpOp::ReadIms);
                return applyProfile();
            }
            if (w.target.ims>=0) return pdpNext(PdpOp::VerifyIms);
            if (w.name.empty()) return pdpFinish(true,w.label.c_str());
            return pdpNext(PdpOp::VerifyProfile);
        }
        case PdpOp::ReadIms: case PdpOp::VerifyIms: {
            const int ims=single ? imsSwitch(p.lines.front()) : -1;
            if (ims<0) return pdpFinish(false,"READ ERROR");
            if (ims!=w.target.ims) {
                if (op==PdpOp::VerifyIms) return pdpFinish(false,"VERIFY ERROR");
                if (w.target.ims==1) w.write_ims=true;
                else { w.mismatch=true; w.target.ims=int8_t(ims); }
            }
            if (op==PdpOp::ReadIms) return applyProfile();
            if (w.name.empty()) return pdpFinish(true,w.label.c_str());
            return pdpNext(PdpOp::VerifyProfile);
        }
        case PdpOp::WriteMode: case PdpOp::WriteIms:
            if (!ok) {
                if (w.setting_mode && r.final!=at::Final::None && !r.ok()) w.modified=false;
                return pdpFinish(false,"WRITE ERROR");
            }
            if (op==PdpOp::WriteMode) w.write_mode=false;
            else w.write_ims=false;
            return applyProfile();
        case PdpOp::VerifyProfile: {
            apn::Context ctx;
            if (!ok || !firstContext(p.lines,ctx) || ctx.cid!=1 || ctx.name!=(w.restoring ? w.name : w.saved) ||
                ctx.type!=(w.want_ipv4 ? "IP" : "IPV4V6") || (!ctx.simple && !ctx.mayBeDynamic))
                return pdpFinish(false,"VERIFY ERROR");
            return pdpFinish(true,w.label.c_str());
        }
    }
}
