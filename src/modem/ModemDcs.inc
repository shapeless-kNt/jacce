// Included in ModemCore.cpp. Only a single-use diagnostic request can
// enter this branch. All AT traffic remains on the modem task. Never carry
// a network identifier, an AT command or a band mask in a receipt.
namespace {
constexpr char maxBands[]="0X0000000000000180,0X00000000000800D5,0X0000";
constexpr char maxDcs[]  ="0X0000000000000080,0X00000000000800D5,0X0000";

// Match the known home cell numerically, preserving a leading zero in the
// MNC. An operator name alone is not an identity. No IMSI prefix guesses.
bool dcsCell(std::string_view line,std::string& home,bool lte,bool& channel) {
    at::ServingCell cell;
    std::string_view rest;
    size_t count=0;
    at::Field f[at::kLimitFields];
    int32_t n=0;
    if (!at::parseCpsi(line,cell) || std::string_view(cell.tech)!=(lte ? "LTE" : "GSM") ||
        !at::afterPrefix(line,"+CPSI:",rest) || !at::splitFields(rest,f,count) ||
        count<6 || f[2].quoted) return false;
    const auto plmn=f[2].text;
    std::string numeric;
    if (simDigits(plmn,5,6)) numeric.assign(plmn);
    else if ((plmn.size()==6 || plmn.size()==7) && plmn[3]=='-' &&
             simDigits(plmn.substr(0,3),3,3) && simDigits(plmn.substr(4),2,3)) {
        numeric.assign(plmn.substr(0,3));
        numeric.append(plmn.substr(4));
    } else return false;
    // COPS can report only the name before the first numeric operator
    // poll. In that case use the current home LTE cell, never the name.
    if (lte && home.empty()) home=numeric;
    if (home!=numeric) return false;
    // Supported channels span E-GSM 900, including zero, and DCS 1800.
    // GSM 900 requires a directed request with the original band mask.
    if (!lte && (!at::parseIntRange(f[5],0,1023,n) ||
        (n>124 && n<512) || (n>885 && n<975))) return false;
    channel=!lte && n>=512 && n<=885;
    return true;
}

bool gsmPacketHome(std::string_view line) {
    std::string_view rest;
    at::Field f[at::kLimitFields];
    size_t count=0;
    int32_t n=0;
    if (!at::afterPrefix(line,"+CGREG:",rest) || !at::splitFields(rest,f,count) ||
        (count!=2 && count!=4 && count!=5 && count!=6) ||
        !at::parseIntRange(f[0],0,2,n) || !at::parseIntRange(f[1],1,1,n)) return false;
    return count<5 || (at::parseIntRange(f[4],0,3,n) && (n==0 || n==3));
}

bool trialOperator(std::string_view row,at::Cops& op) {
    if (at::parseCops(row,op)) return true;
    // Accept the alternate unquoted PLMN used by the network menu
    // only in numeric format. Keep names and arbitrary text out of COPS.
    tools::Operator value;
    int mode=-1;
    if (!tools::parseOperator(row,mode,value) || !simDigits(value.plmn,5,6)) return false;
    op.mode=mode;
    op.format=2;
    op.act=value.act.empty() ? -1 : value.act.front()-'0';
    std::copy(value.plmn.begin(),value.plmn.end(),op.oper);
    op.oper[value.plmn.size()]='\0';
    return true;
}
}

bool Modem::packetSampleReady() const {
    return !packet_sample_.home.empty() && trial_==GsmTrial::DcsOwned &&
        state_==ModemState::Idle && registered_ && creg_==1 && (cereg_==0 || cereg_==11) &&
        digest_valid_ && !powering_off_ && !supply_alarm_ && !snapshot_.active &&
        (radio_tech_=="GSM" || radio_tech_=="GPRS" || radio_tech_=="EDGE");
}

uint32_t Modem::trialGsmFlags() const {
    if (!(trial_flags_&PacketHome)) return trial_flags_;
    const auto now=d_.clock.nowMs();
    return packetSampleReady() && uint32_t(now-packet_sample_.last_ok)<PacketSample::valid &&
        int32_t(now-packet_sample_.end)<0 ? trial_flags_ : trial_flags_&~PacketHome;
}

void Modem::stopPacketSample() {
    packet_sample_.home.clear();
    trial_flags_&=~PacketHome;
}

void Modem::checkPacketLine(std::string_view line) {
    // Revoke on the indication itself, even before a pending query's OK.
    // Only a solicited, complete result can set the bit again.
    if (startsWith(line,"+CGREG:") && !gsmPacketHome(line)) {
        trial_flags_&=~PacketHome;
        at::Field fields[at::kLimitFields];
        size_t count=0;
        int32_t n=0;
        std::string_view rest;
        if (at::afterPrefix(line,"+CGREG:",rest) && at::splitFields(rest,fields,count) && count &&
            (at::parseIntRange(fields[0],5,5,n) || (count>=2 && at::parseIntRange(fields[1],5,5,n))))
            stopPacketSample();
    }
    if (startsWith(line,"+COPS:")) {
        at::Cops op;
        if (!trialOperator(line,op) || op.mode!=1 ||
            (op.format==2 && packet_sample_.home!=op.oper) ||
            (op.act!=-1 && op.act!=0 && op.act!=3)) stopPacketSample();
    } else if (startsWith(line,"+CPSI:")) {
        bool channel=false;
        if (!dcsCell(line,packet_sample_.home,false,channel)) stopPacketSample();
    }
}

void Modem::samplePacket(std::string_view row) {
    auto& s=packet_sample_;
    trial_flags_&=~PacketHome;
    if (s.home.empty()) return;
    s.next=now_+PacketSample::interval;
    if (packetSampleReady() && !due(s.end) && uint32_t(now_-s.cell_at)<PacketSample::interval &&
        gsmPacketHome(row)) {
        s.last_ok=s.cell_at;
        trial_flags_|=PacketHome;
    }
}

void Modem::pollPacketSample() {
    auto& s=packet_sample_;
    if (due(s.end)) return stopPacketSample();
    if (!packetSampleReady() || uint32_t(now_-s.last_ok)>=PacketSample::valid)
        trial_flags_&=~PacketHome;
    if (!due(s.next) || pending_.active || !queue_.empty()) return;
    s.next=now_+PacketSample::interval;
    if (!packetSampleReady() || pdp_.busy || (mux_active_ && !mux_ready_) ||
        (!mux_active_ && hold_awake_) || ri_scan_pending_ || consecutive_timeouts_) return;
    // Recheck the serving PLMN and RAT before each packet query. Never
    // touch COPS, CGATT or PDP settings to collect a sample.
    auto cell=make(Cmd::Cpsi);
    cell.arg=1;
    push(std::move(cell));
}

void Modem::dcsGuard(DcsOp op) {
    pdp_.dcs=op;
    pdpNext(PdpOp::LineFree);
}

bool Modem::dcsIdle() const {
    return !registered_ && creg_==0 && (cereg_==0 || cereg_==11);
}

void Modem::dcsNext(DcsOp op,uint32_t delay) {
    using D=DcsOp;
    auto& w=pdp_;
    const bool starting=op==D::InitialBands || op==D::InitialOperator || op==D::InitialCell;
    if (!w.trial || trial_!=(starting ? GsmTrial::None : GsmTrial::DcsOwned) ||
        !digest_valid_ || !sameSim(w.target.owner,current_digest_) ||
        (w.startingTrial() && (creg_==5 || cereg_==5)) ||
        (op==D::SetBands && (creg_!=1 || cereg_!=1 || !registered_ || radio_tech_!="LTE")))
        return pdpInterrupt();
    auto c=make(Cmd::Pdp);
    c.arg=int32_t(PdpOp::Dcs);
    c.timeout_ms=4000;
    w.dcs=op;
    w.verify_at=now_+delay;
    switch (op) {
        case D::None: return pdpInterrupt();
        case D::InitialBands: case D::CheckBands: case D::CheckModeBands:
        case D::Bands: case D::RestoreBands: case D::FinalBands:
            c.text="AT+CNBP?"; c.prefix="+CNBP:"; break;
        case D::InitialOperator: case D::Detached: case D::Selected:
        case D::RestoreOperator: case D::CheckAuto: case D::FinalOperator:
            c.text="AT+COPS?"; c.prefix="+COPS:"; break;
        case D::InitialCell: case D::Cell:
            c.text="AT+CPSI?"; c.prefix="+CPSI:"; c.timeout_ms=9000; break;
        case D::SetBands: case D::SetOriginal:
            c.text="AT+CNBP=";
            c.text+=op==D::SetBands ? maxDcs : maxBands;
            c.timeout_ms=12000; break;
        case D::Detach:
            if (!w.manual_trial) return pdpInterrupt();
            c.text="AT+COPS=2"; c.timeout_ms=65000; break;
        case D::Cs:
            // Let the CNMP transition settle before querying both domains.
            if (!w.manual_trial) w.verify_at=now_+1500;
            c.text="AT+CREG?"; c.prefix="+CREG:"; break;
        case D::Eps: c.text="AT+CEREG?"; c.prefix="+CEREG:"; break;
        case D::PacketState:
            c.text="AT+CGATT?"; c.prefix="+CGATT:"; c.timeout_ms=9000; break;
        case D::Contexts: c.text="AT+CGACT?"; c.prefix="+CGACT:"; break;
        case D::Search:
            if (!w.manual_trial || !dcsIdle()) return pdpInterrupt();
            c.trial_scan=true;
            c.text="AT+COPS=?"; c.timeout_ms=65000; break;
        case D::Select:
            if (!simDigits(w.home,5,6) || !dcsIdle() ||
                (w.manual_trial && w.trial_act!=0 && w.trial_act!=3)) return pdpInterrupt();
            c.text="AT+COPS=1,2,\""+w.home+(w.trial_act==3 ? "\",3" : "\",0");
            c.timeout_ms=120000;
            break;
        case D::Numeric: c.text="AT+COPS=3,2"; break;
        case D::Mode: case D::FinalMode:
            c.text="AT+CNMP?"; c.prefix="+CNMP:"; break;
        case D::Name: case D::RestoreName: case D::FinalName: c.text="AT+COPS=3,0"; break;
        case D::Packet: c.text="AT+CGREG?"; c.prefix="+CGREG:"; break;
        case D::Join: c.text="AT+COPS=0"; c.timeout_ms=65000; break;
    }
    if (!push(std::move(c),true)) pdpInterrupt();
}

void Modem::dcsResult(const Result& r,const Pending& p) {
    using D=DcsOp;
    auto& w=pdp_;
    const bool intact=!p.cancelled && reader_.droppedLines()==p.cmd.client;
    const bool ok=r.ok() && intact;
    const bool single=ok && p.lines.size()==1;
    const std::string_view row=single ? std::string_view(p.lines.front()) : std::string_view{};
    std::string_view mask;
    if (single) at::afterPrefix(row,"+CNBP:",mask);
    at::Cops op;
    const bool cops=single && trialOperator(row,op);
    const bool noService=intact && r.final==at::Final::CmeError && r.code==30;
    int32_t n=0;
    bool channel=false;
    if ((w.dcs==D::Detach || w.dcs==D::Search || w.dcs==D::Select || w.dcs==D::Selected) &&
        intact && r.final==at::Final::CmeError)
        trial_cme_=r.code;
    if (w.dcs==D::Select && intact)
        trial_flags_|=r.final==at::Final::None ? HomeTimeout : ok ? HomeAccepted : HomeRejected;
    const auto failed=[this,&w](){
        if (w.dcs==DcsOp::Selected || w.dcs==DcsOp::Cell) trial_flags_|=HomeGsmUnconfirmed;
        pdpFinish(false,"VERIFY ERROR");
    };
    if (!digest_valid_ || !sameSim(w.target.owner,current_digest_) || !intact ||
        (r.final==at::Final::None && w.dcs!=D::Packet) || powering_off_ || supply_alarm_) return failed();
    switch (w.dcs) {
        case D::None: return failed();
        case D::InitialBands:
            if (mask!=maxBands) return failed();
            trial_flags_|=OriginalBands;
            return dcsNext(D::InitialOperator);
        case D::InitialOperator:
            if (!cops || op.mode!=0 || op.act!=7 || !*op.oper) return failed();
            if (op.format==2 && simDigits(op.oper,5,6)) w.home=op.oper;
            else if (op.format==0) w.home=voice_plmn_valid_ ? voice_plmn_ : "";
            else return failed();
            return dcsNext(D::InitialCell);
        case D::InitialCell:
            if (!dcsCell(row,w.home,true,channel) || creg_!=1 || cereg_!=1 ||
                !registered_ || radio_tech_!="LTE" || trial_!=GsmTrial::None) return failed();
            trial_flags_|=HomeVerified;
            // Commit before any persistent or volatile change, even before
            // the first line check. Recovery always starts with fresh CNMP.
            if (!d_.sim.setDcsTrial(current_digest_,true)) {
                trial_=d_.sim.gsmTrial(current_digest_);
                return failed();
            }
            trial_=GsmTrial::DcsOwned;
            trial_flags_|=DcsArmed;
            return dcsGuard(w.manual_trial ? D::Detach : D::SetBands);
        case D::SetBands:
            if (!ok) return failed();
            return dcsNext(D::CheckBands,4000);
        case D::CheckBands:
            if (mask!=maxDcs) return failed();
            trial_flags_|=DcsVerified;
            w.dcs=D::None;
            w.write_mode=true;
            return pdpNext(PdpOp::LineFree);
        case D::CheckModeBands:
            if (mask!=maxDcs) return failed();
            // CNMP=13 can leave the modem detached. COPS?
            // reports selection policy, not attachment. Prove inactivity
            // without deregistering or interrupting an ongoing search.
            return dcsGuard(D::Cs);
        case D::Detach:
            if (!ok) return failed();
            w.verify_until=now_+6000;
            return dcsNext(D::Detached,2000);
        case D::Detached:
            if (cops && op.mode==2) {
                trial_flags_|=ScanDetached;
                return dcsNext(D::Cs);
            }
            if ((cops || noService) && !due(w.verify_until)) return dcsNext(D::Detached,1500);
            return failed();
        case D::Cs: case D::Eps: {
            const bool cs=w.dcs==D::Cs;
            at::Reg reg;
            if (!(cs ? at::parseCreg(row,reg) : at::parseCereg(row,reg)) ||
                reg.unsolicited || (reg.stat!=0 && (cs || reg.stat!=11))) return failed();
            registrationReport(cs,reg);
            trial_flags_|=cs ? CsIdle : EpsIdle;
            if (cs) return dcsNext(D::Eps);
            if (!dcsIdle()) return failed();
            return dcsNext(D::PacketState);
        }
        case D::PacketState:
            if (!dcsIdle() || !at::parseSingleInt(row,"+CGATT:",n) || n!=0) return failed();
            trial_flags_|=PacketIdle;
            return dcsNext(D::Contexts);
        case D::Contexts:
            if (!ok || !dcsIdle()) return failed();
            for (const auto& line:p.lines) {
                at::Field f[at::kLimitFields]; size_t count=0;
                std::string_view rest;
                if (!at::afterPrefix(line,"+CGACT:",rest) || !at::splitFields(rest,f,count) ||
                    count!=2 || !at::parseIntRange(f[0],0,15,n) || !at::parseIntRange(f[1],0,0,n))
                    return failed();
            }
            trial_flags_|=OperatorDetached;
            return dcsGuard(w.manual_trial ? D::Search : D::Select);
        case D::Search: {
            // Share the menu's bounded wire parser, but keep the result
            // inside this transaction. Never rejoin LTE before selection.
            std::vector<tools::Operator> rows;
            if (!ok || !p.cmd.trial_scan || !tools::parseScan(p.cmd.payload,rows)) return failed();
            trial_flags_|=ScanValid;
            if (!dcsIdle()) return failed();
            // Compare in RAM only. A remembered selection can differ from
            // the serving LTE network. It never authorizes roaming.
            const auto saved=d_.sim.savedGsm(current_digest_);
            if (!saved.empty()) trial_flags_|=saved==w.home ? SavedHome : SavedOther;
            for (const auto& cell:rows) {
                if (cell.status!=1 || cell.plmn.empty() || (cell.act!="0" && cell.act!="3")) continue;
                if (cell.plmn==saved) trial_flags_|=SavedAvailable;
                if (cell.plmn!=w.home) trial_flags_|=OtherGsm;
            }
            for (const auto& cell:rows) {
                // Only "available" is consistent with deregistration.
                // Unknown, current, forbidden and foreign rows are excluded.
                if (cell.status!=1 || cell.plmn!=w.home || (cell.act!="0" && cell.act!="3")) continue;
                w.trial_act=cell.act=="3" ? 3 : 0;
                if (w.trial_act==3) trial_flags_|=ScanEgprs;
                return dcsGuard(D::Select);
            }
            trial_flags_|=ScanNoHome;
            return failed();
        }
        case D::Select:
            if (!ok) return failed();
            return dcsNext(D::Numeric);
        case D::Numeric:
            if (!ok) return failed();
            w.verify_until=now_+24000;
            return dcsNext(D::Selected);
        case D::Selected:
            if (cops && op.mode==1 && op.format==2 && w.home==op.oper && (op.act==0 || op.act==3)) {
                trial_flags_|=HomeSelected;
                return dcsNext(D::Cell);
            }
            if ((cops || noService) && !due(w.verify_until)) return dcsNext(D::Selected,1500);
            return failed();
        case D::Cell:
            if (!dcsCell(row,w.home,false,channel)) {
                if ((ok || noService) && !due(w.verify_until)) return dcsNext(D::Cell,1500);
                return failed();
            }
            if (channel) trial_flags_|=DcsChannel;
            else if (!w.manual_trial) return failed();
            // A serving cell is already known here even when the optional
            // CNSMOD indication has not arrived yet. Keep packet detail.
            if (registered_ && creg_==1 && (cereg_==0 || cereg_==11) &&
                radio_tech_!="GPRS" && radio_tech_!="EDGE" && radio_tech_!="GSM")
                reportCell(at::ServingCell{"GSM"});
            packet_sample_.home=w.home;
            packet_sample_.cell_at=now_;
            packet_sample_.next=now_+PacketSample::interval;
            packet_sample_.end=now_+165000u;
            return dcsNext(D::Mode);
        case D::Mode:
            if (!at::parseSingleInt(row,"+CNMP:",n) || n!=w.target.mode) return failed();
            return dcsNext(D::Bands);
        case D::Bands:
            if (mask!=(w.manual_trial ? maxBands : maxDcs)) return failed();
            return dcsNext(D::Name);
        case D::Name:
            if (!ok) return failed();
            return dcsNext(D::Packet);
        case D::Packet:
            // Circuit service and packet registration are independent.
            // An unsupported query cannot invalidate verified GSM.
            if (creg_==5 || cereg_==5) return failed();
            samplePacket(row);
            if (w.manual_trial) trial_flags_|=ManualGsm;
            return pdpFinish(true,"GSM");
        case D::RestoreName:
            if (!ok && !noService) return failed();
            w.retry_name=!ok;
            return dcsNext(D::RestoreOperator);
        case D::RestoreOperator:
            // Release the directed choice before enabling GSM 900 again.
            if (cops && op.mode==0) return dcsNext(D::RestoreBands);
            if (!cops && !noService) return failed();
            return dcsGuard(D::Join);
        case D::Join:
            w.verify_until=now_+24000;
            return dcsNext(D::CheckAuto,1000);
        case D::CheckAuto:
            if (cops && op.mode==0) return dcsNext(D::RestoreBands);
            if ((cops || noService) && !due(w.verify_until)) return dcsNext(D::CheckAuto,1500);
            return failed();
        case D::RestoreBands:
            if (mask==maxDcs) return dcsGuard(D::SetOriginal);
            if (mask!=maxBands) return failed();
            return dcsNext(D::FinalMode);
        case D::SetOriginal:
            return dcsNext(D::FinalBands,4000);
        case D::FinalBands:
            if (mask!=maxBands) return failed();
            return dcsNext(D::FinalMode);
        case D::FinalMode:
            if (!at::parseSingleInt(row,"+CNMP:",n) || n!=2) return failed();
            return dcsNext(w.retry_name ? D::FinalName : D::FinalOperator);
        case D::FinalName:
            if (!ok) return failed();
            return dcsNext(D::FinalOperator);
        case D::FinalOperator:
            if (!cops || op.mode!=0) return failed();
            gsm_.manual=false;
            trial_flags_|=BandsRestored|OperatorRestored;
            return pdpFinish(true,"AUTO");
    }
}
