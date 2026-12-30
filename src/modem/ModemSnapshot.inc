// Included in ModemCore.cpp. The same UART pump handles normal operation and
// this read-only transaction. Cold probes bypass every SIM/network initializer.
bool Modem::requestBackupSnapshot() {
    if (snapshot_.active) return false;
    const bool cold=state_==ModemState::Off;
    const auto audioStatus=audio_ ? audio_->status.load() : NativeAudio::Free;
    const bool locked=state_==ModemState::Error &&
        (error_==ErrorReason::SimPinRequired || error_==ErrorReason::SimPukRequired);
    if ((!cold && state_!=ModemState::Idle && state_!=ModemState::Registering &&
         state_!=ModemState::NoSim && !locked) || powering_off_ || draining_power_ ||
        (boot_!=BootPhase::None && !locked) || pdp_.busy || profile_reads_ || audioStarted_ ||
        audioStatus==NativeAudio::Busy || audioStatus==NativeAudio::Request ||
        ((hold_awake_ || mux_active_) && !mux_ready_) ||
        supply_alarm_ || muxPending() || (pending_.active && pending_.cmd.snapshot) ||
        queued(Cmd::Tool) || queued(Cmd::AutoNetwork) || queued(Cmd::ImsEnable) || queued(Cmd::SimUnlock) ||
        queued(Cmd::Cmgs) || queued(Cmd::Ussd) || queued(Cmd::Dial) || queued(Cmd::DialIms)) {
        d_.sim.backupSnapshot(SnapshotState::Busy,{},255);
        return true;
    }
    if (!cfg_.auto_pdp || (!cold && !a7682e_)) {
        d_.sim.backupSnapshot(SnapshotState::Failed,{},255);
        return true;
    }
    now_=d_.clock.nowMs();
    snapshot_.active=pdp_.busy=true;
    snapshot_.cold=cold;
    if (cold) start();
    else snapshotNext(Cmd::Clcc);
    return true;
}

void Modem::cancelBackupSnapshot() {
    if (snapshot_.active) finishSnapshot(SnapshotState::Busy);
}

void Modem::finishSnapshot(SnapshotState state) {
    if (!snapshot_.active) return;
    const bool sampled=state==SnapshotState::Ready || state==SnapshotState::NoSim ||
                       state==SnapshotState::Locked;
    if (sampled && reading_uart_) {
        // A SIM-removal or incoming call may trail the last OK in this burst.
        snapshot_.state=state;
        snapshot_.done=true;
        return;
    }
    auto sample=std::move(snapshot_);
    snapshot_=BackupRead{};
    pdp_.busy=false;
    queue_.erase(std::remove_if(queue_.begin(),queue_.end(),
                 [](const Command& c){ return c.snapshot; }),queue_.end());
    // On a live modem, drain any in-flight final through handle(). Never
    // discard unrelated requests or let the final answer a subsequent AT.
    if (sample.cold) {
        hardOff();
        setState(ModemState::Off);
    }
    if (state!=SnapshotState::Ready) sample.profile=NetworkProfile{};
    d_.sim.backupSnapshot(state,sample.profile,sampled ? sample.volume : 255);
}

void Modem::snapshotNext(Cmd command) {
    Command c=make(command);
    c.snapshot=true;
    if (command==Cmd::VolumeRead && snapshot_.outgain) {
        c.text="AT+COUTGAIN?";
        c.prefix="+COUTGAIN:";
    } else if (command==Cmd::VolumeRead) {
        c.text="AT+CLVL?";
        c.prefix="+CLVL:";
    }
    if (command==Cmd::ApnInfo) c.timeout_ms=6000;
    if (!push(std::move(c),true)) finishSnapshot(SnapshotState::Busy);
}

void Modem::snapshotResult(const Command& c,const Result& r,const Pending& p) {
    auto& s=snapshot_;
    if (!s.active) return; // A cancelled query's final has now drained.
    const auto fail=[this] { finishSnapshot(SnapshotState::Failed); };
    if (p.cancelled || p.sim_invalidated || reader_.droppedLines()!=c.client ||
        r.final==at::Final::None || supply_alarm_) return fail();
    const bool single=r.ok() && p.lines.size()==1;
    const auto unsupported=p.lines.empty() && (r.final==at::Final::Error ||
        (r.final==at::Final::CmeError && r.code==4));
    const auto integer=[&](int32_t& v) {
        std::string_view text;
        return single && at::afterPrefix(p.lines.front(),c.prefix,text) && at::parseInt(text,v);
    };
    const auto complete=[&] {
        if (s.state!=SnapshotState::Ready) return finishSnapshot(s.state);
        s.verifying=true;
        snapshotNext(Cmd::Ccid);
    };
    switch (c.kind) {
        case Cmd::Cgmm: {
            if (!single) return fail();
            std::string_view model=p.lines.front(), value;
            if (at::afterPrefix(model,"+CGMM:",value)) model=value;
            if (model.size()>2 && model.front()=='"' && model.back()=='"')
                model=model.substr(1,model.size()-2);
            if (model!="A7682E" && model!="SIMCOM_A7682E" &&
                model!="SIMCOM A7682E" && model!="SIMCOM SIM A7682E") return fail();
            return snapshotNext(Cmd::Clcc);
        }
        case Cmd::Clcc:
            if (!r.ok()) return fail();
            if (!p.lines.empty()) return finishSnapshot(SnapshotState::Busy);
            return snapshotNext(Cmd::CpinQuery);
        case Cmd::CpinQuery: {
            at::PinState pin=at::PinState::Other;
            const int error=r.final==at::Final::CmeError && p.lines.empty() ? r.code : -1;
            const bool missing=error==10 || (single && (p.lines.front()=="+CPIN: NOT INSERTED" ||
                                                        p.lines.front()=="+CPIN: SIM NOT INSERTED"));
            const bool parsed=single && at::parseCpin(p.lines.front(),pin);
            // CPIN may report SIM busy while a cold modem is settling.
            if (s.cold && (error==14 || pin==at::PinState::NotReady || (missing && s.retries<2)) &&
                s.retries<cfg_.sim_busy_retries) {
                ++s.retries;
                s.retry_at=now_+cfg_.sim_busy_retry_ms;
                if (!s.retry_at) s.retry_at=1;
                return;
            }
            if (missing) s.state=SnapshotState::NoSim;
            else if (error==11 || error==12 || pin==at::PinState::SimPin || pin==at::PinState::SimPuk ||
                     pin==at::PinState::PhSimPin || pin==at::PinState::PhNetPin) s.state=SnapshotState::Locked;
            else if (!parsed || pin!=at::PinState::Ready) return fail();
            return snapshotNext(s.state==SnapshotState::Ready ? Cmd::Ccid : Cmd::ClvlRange);
        }
        case Cmd::Ccid: {
            char id[24];
            if (!single || !at::parseIccid(p.lines.front(),id,sizeof id)) return fail();
            s.iccid=id;
            return snapshotNext(Cmd::Cimi);
        }
        case Cmd::Cimi: {
            char id[16];
            if (!single || !at::parseImsi(p.lines.front(),id,sizeof id)) return fail();
            const std::string input="jacce-sim-v1\n"+s.iccid+"\n"+id;
            SimDigest digest;
            sha256(reinterpret_cast<const uint8_t*>(input.data()),input.size(),digest.bytes);
            if (!s.cold && (!digest_valid_ || !sameSim(current_digest_,digest))) return fail();
            if (s.verifying) {
                if (!sameSim(s.profile.owner,digest)) return fail();
                return finishSnapshot(SnapshotState::Ready);
            }
            s.profile.owner=digest;
            return snapshotNext(Cmd::ApnInfo);
        }
        case Cmd::ApnInfo: {
            apn::Context ctx;
            if (!r.ok() || !firstContext(p.lines,ctx)) return fail();
            if (ctx.cid==1 && !ctx.name.empty()) {
                SimDigest owner;
                if ((!ctx.simple && !ctx.mayBeDynamic) || !apn::internet(ctx.name) ||
                    (d_.sim.loadPdpOwner(owner) && !sameSim(owner,s.profile.owner))) return fail();
                s.profile.apn=std::move(ctx.name);
                s.profile.ipv4=ctx.type=="IP";
            }
            return snapshotNext(Cmd::ImsConfig);
        }
        case Cmd::ImsConfig:
            if (!unsupported) {
                if (!single || (s.profile.ims=int8_t(imsSwitch(p.lines.front())))<0) return fail();
            }
            return snapshotNext(Cmd::RadioMode);
        case Cmd::RadioMode: {
            int32_t mode;
            if (!unsupported) {
                if (!integer(mode) || !validRadioMode(mode)) return fail();
                s.profile.mode=int8_t(mode);
            }
            return snapshotNext(Cmd::ClvlRange);
        }
        case Cmd::ClvlRange: case Cmd::OutGainRange:
            if (unsupported) {
                if (c.kind==Cmd::ClvlRange) return snapshotNext(Cmd::OutGainRange);
                return complete();
            }
            if (!single || !at::parseRange(p.lines.front(),c.prefix,s.lo,s.hi) || s.hi<=s.lo) return fail();
            s.outgain=c.kind==Cmd::OutGainRange;
            return snapshotNext(Cmd::VolumeRead);
        case Cmd::VolumeRead: {
            if (unsupported) {
                // Some revisions advertise CLVL's range but provide a
                // readable idle level only on the separate COUTGAIN scale.
                if (!s.outgain) return snapshotNext(Cmd::OutGainRange);
                return complete();
            }
            int32_t value;
            if (!integer(value) || value<s.lo || value>s.hi) return fail();
            const int32_t span=s.hi-s.lo;
            s.volume=uint8_t(((value-s.lo)*5+span/2)/span);
            return complete();
        }
        default: return fail();
    }
}
