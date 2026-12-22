// Included inside jacce::modem in ModemCore.cpp. Only the modem task advances
// this transaction. No sleep, blocking read, additional UART owner or SMS retry.
namespace {
bool sameApn(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    auto fold = [](char c){ return c >= 'A' && c <= 'Z' ? c + 32 : int(c); };
    for (size_t i = 0; i < a.size(); ++i) if (fold(a[i]) != fold(b[i])) return false;
    return true;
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
    if (!cfg_.auto_pdp || !a7682e_ || !digest_valid_ || pdp_.busy || supply_alarm_ ||
        powering_off_ || inCall() || hold_awake_ || queued(Cmd::Cmgs) ||
        (!manual.empty() && !apn::internet(manual))) return false;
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

void Modem::pdpNext(PdpOp op) {
    Command c = make(Cmd::Pdp);
    c.arg = int32_t(op);
    c.timeout_ms = 3000;
    switch (op) {
        case PdpOp::Read: case PdpOp::Verify: case PdpOp::Detached:
            c.text = "AT+CGDCONT?"; c.prefix = "+CGDCONT:"; c.timeout_ms = 6000; break;
        case PdpOp::Dynamic:
            // Optional TS 27.007 query. ERROR on some A76XX releases is normal.
            c.text = "AT+CGCONTRDP=1"; c.prefix = "+CGCONTRDP:"; break;
        case PdpOp::Mnc: c.text = "AT+CRSM=176,28589,0,0,4"; c.prefix = "+CRSM:"; break;
        case PdpOp::HomeReg: c.text = "AT+CEREG?"; c.prefix = "+CEREG:"; break;
        case PdpOp::Format: c.text = "AT+COPS=3,2"; break;
        case PdpOp::Operator: c.text = "AT+COPS?"; c.prefix = "+COPS:"; break;
        case PdpOp::RestoreFormat: c.text = "AT+COPS=3,0"; break;
        case PdpOp::Provider: c.text = "AT+CSPN?"; c.prefix = "+CSPN:"; break;
        case PdpOp::LineFree: c.text = "AT+CLCC"; c.prefix = "+CLCC:"; break;
        case PdpOp::CheckIms: c.text = "AT+CIREG?"; c.prefix = "+CIREG:"; break;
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
    if (!pdp_.busy) return;
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(),
                [](const Command& c){ return c.kind == Cmd::Pdp; }), queue_.end());
    pdpFinish(false, "INTERRUPTED");
}

void Modem::pdpFinish(bool ok, const char* label) {
    const bool requested = pdp_.requested;
    // Some releases expose the default APN only after the first EPS attach.
    // Retry discovery once, never a failed write or a failed RF transition.
    if (!requested && !pdp_retried_ && std::strcmp(label, "APN REQUIRED") == 0 &&
        cereg_ != 1 && cereg_ != 5) pdp_after_attach_ = true;
    if (ok) {
        // A successful selection has either matched the existing CID 1 or
        // passed the write/readback and identity checks. No IMS/service CID.
        const auto& apnName = pdp_.name.empty() ? pdp_.saved : pdp_.name;
        if (!requested && !pdp_.want_ipv4 && apn::internet(apnName)) {
            verified_apn_ = apnName;
            dual_verified_ = true;
        }
        if (apn::internet(apnName)) diagnostic(15, apnName);
        SimDigest last;
        if (!d_.sim.loadPdpOwner(last) || std::memcmp(last.bytes, current_digest_.bytes, sizeof last.bytes))
            d_.sim.savePdpOwner(current_digest_);
        if (requested) {
            SimDigest previous;
            const bool enabled = d_.sim.loadPppPreference(previous) &&
                !std::memcmp(previous.bytes, current_digest_.bytes, sizeof previous.bytes);
            if (enabled != pdp_.want_ipv4 &&
                !d_.sim.savePppPreference(pdp_.want_ipv4 ? current_digest_ : SimDigest{})) {
                ok = false;
                label = "PREFERENCE ERROR";
            }
        }
    }
    diagnostic(12, label);
    pdp_ = PdpWork{};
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
    const bool single = ok && p.lines.size() == 1;
    if (!w.cycling && (inCall() || hold_awake_ || supply_alarm_ || queued(Cmd::Cmgs))) {
        pdpInterrupt();
        return;
    }
    if (w.cycling && (w.sim_removed || supply_alarm_) && op != PdpOp::Online && op != PdpOp::Function) {
        w.label = "INTERRUPTED";
        w.valid = false;
        return pdpNext(PdpOp::Online);
    }
    switch (op) {
        case PdpOp::Read: {
            apn::Context ctx;
            if (!ok || !firstContext(p.lines, ctx)) return pdpFinish(false, "READ ERROR");
            if (ctx.cid == 1 && !ctx.simple && !ctx.mayBeDynamic)
                return pdpFinish(false, "PROTECTED");
            w.check_offline = ctx.mayBeDynamic;
            w.dual = ctx.type == "IPV4V6";
            w.saved = ctx.name;
            w.was_ipv4 = ctx.type == "IP";
            if (w.repair && (!w.dual || !sameApn(w.saved, verified_apn_)))
                return pdpFinish(false, "PROTECTED");
            // Only preserve IPv4 when both the APN owner and the explicit
            // opt-in match this SIM. Never downgrade a dual profile at boot.
            if (!w.requested && w.known_owner && w.was_ipv4 && apn::internet(w.saved)) {
                SimDigest owner;
                if (d_.sim.loadPppPreference(owner) &&
                    !std::memcmp(owner.bytes, current_digest_.bytes, sizeof owner.bytes))
                    return pdpFinish(true, "IPV4 / PPP");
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
            if (w.valid || w.check_offline) return pdpNext(PdpOp::Minimum);
            return pdpNext(PdpOp::Write);
        case PdpOp::Write:
            if (ok) return pdpNext(PdpOp::Verify);
            w.label = "WRITE ERROR";
            if (w.cycling) return pdpNext(PdpOp::Online);
            return pdpFinish(false, "WRITE ERROR");
        case PdpOp::Verify: {
            apn::Context ctx;
            w.valid = ok && firstContext(p.lines, ctx) && ctx.cid == 1 &&
                      ctx.type == (w.want_ipv4 ? "IP" : "IPV4V6") && sameApn(ctx.name, w.name) &&
                      (ctx.simple || (!w.cycling && ctx.mayBeDynamic));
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
            if (!ok || !firstContext(p.lines, ctx) || ctx.cid != 1 || !ctx.simple ||
                (w.want_ipv4 && (ctx.type != "IPV4V6" || ctx.name.empty())) ||
                (!ctx.name.empty() && !sameApn(ctx.name, w.saved)) || supply_alarm_) {
                w.label = "PROTECTED";
                return pdpNext(PdpOp::Online);
            }
            return pdpNext(PdpOp::Write);
        }
        case PdpOp::Online:
            return pdpNext(PdpOp::Function);
        case PdpOp::Function: {
            int32_t level = -1;
            if (single && at::parseSingleInt(p.lines.front(), "+CFUN:", level) && level == 1)
                return pdpRestarted(true);
            if (!w.online_retry) {
                w.online_retry = true;
                return pdpNext(PdpOp::Online);
            }
            return pdpRestarted(false);
        }
    }
}
