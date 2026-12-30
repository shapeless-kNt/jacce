// Included in FirmwareBackend.cpp. The phone task owns all modem commands.
// The USB probe can report this bounded test but can never start it.
namespace field {
static uint32_t session;
static int selected=0;
static bool powerRequested, pending;
static unsigned minMv;
static uint32_t firstFlags;
static int firstCme=-1;
static Lines startup;
static int access(const model::Status& s) {
    if(!ui::cellular::serving(s))return 0;
    if(s.radio_tech=="LTE")return 4;
    if(s.radio_tech=="GSM" || s.radio_tech=="GPRS" || s.radio_tech=="EDGE")return 2;
    return 0;
}
static void report(const model::Status& s){
    if(run.step==Step::Off || (session && session!=s.usb_session))return;
    const auto fault=ui::tasks::firstFailure();
    Serial.printf("JACCE5 START %u %u %u %u %u %u\n",startup.flags,startup.samples,
                  unsigned(startup.recorded),unsigned(startup.at),unsigned(startup.longest),
                  unsigned(phone::radioTimeouts()));
    Serial.printf("JACCE5 ALLOC %u %u %u %u %u %u\n",unsigned(fault.size),unsigned(fault.caps),
                  unsigned(fault.ms),unsigned(fault.stage),unsigned(fault.before),unsigned(fault.after));
    Serial.printf("JACCE5 RADIO %u %u %u %u %u %u %u %u %u\n",
        startupError,trialError,unsigned(phone::trialGsmFlags()),unsigned(trialAt),
        lines.flags,lines.samples,unsigned(lines.recorded),unsigned(lines.at),unsigned(lines.longest));
    Serial.printf("JACCE5 LINK %u %u %u %u %u %u\n",unsigned(run.manual),unsigned(firstFlags),
        unsigned(run.packetDemand()),unsigned(run.reading),unsigned(run.served),
        s.radio_tech=="GSM" ? 1u : s.radio_tech=="GPRS" ? 2u : s.radio_tech=="EDGE" ? 3u : 0u);
    Serial.printf("JACCE5 CME %d %d\n",firstCme,phone::trialCme());
    Serial.printf("JACCE5 FIELD %u %u %u %d %d %d %d %d %u %u %u %u %u %u %u %u %u %u %u %u\n",
        unsigned(run.step),unsigned(powerRequested),unsigned(s.modem),ui::cellular::technology(s),
        access(s),int(s.creg),int(s.cereg),int(s.gauge_mv),minMv,unsigned(s.modem_voltage_alarm),
        unsigned(run.trial),unsigned(selected),unsigned(run.stable),run.lost,run.attempts,
        unsigned(run.restored),unsigned(pending),unsigned(run.interrupted),run.feed,
        unsigned(std::time(nullptr)>=1735689600));
    for(unsigned n=0;n<3;++n){
        const auto& r=results[n];
        if(r.code)Serial.printf("JACCE5 FEED %u %d %u %u %u %u\n",
            n+1,r.code,unsigned(r.bytes),r.items,r.summaries,r.stack);
    }
}
}

void FirmwareBackend::pollFieldCheck(model::Model& m,uint32_t now){
    using namespace field;
    using M=model::ModemState;
    auto& st=m.status;
    const bool starting=!run.trial && run.feed==1 && run.step==Step::Attach &&
        (st.modem==M::Booting || st.modem==M::Registering);
    if(starting || run.step==Step::Switch || run.step==Step::Measure){
        const auto pins=jacceRails();
        auto& current=starting ? startup : lines;
        current.sample(now,pins&(1u<<XL9555_MODEM_EN),pins&(1u<<XL9555_MODEM_PWRKEY),
            gpio_get_level(gpio_num_t(MODEM_UART_RX)),gpio_get_level(gpio_num_t(MODEM_RI)));
    }
    Inputs i;
    i.usb=st.usb_session && st.usb_mode==model::UsbMode::SerialPort &&
        (!session || session==st.usb_session) && !usbserial::session.waitingForHost() &&
        usb_config_.phase==ui::usbconfig::Phase::Idle;
    const bool clear=m.call.state==model::CallState::Idle && !m.call.preparing &&
        !quiet_incoming_ && !emergency_pending_ && !emergency_queued_ && !emergency_window_ &&
        pending_sms_.empty() && fall_sms_number_.empty() && !fall_sms_client_ &&
        !alarmBook.ring() && !st.sim_busy && !st.tool_busy && !st.ussd_busy && st.ussd_mode!=1 &&
        !st.sim_lock && !st.usb_storage && !usbnet::mode() && !st.modem_voltage_alarm &&
        !m.settings.radio_silence && phone::running() && !backup::pending() &&
        backup_read_==BackupRead::Idle && baseband::ota::state()!=baseband::ota::State::Downloading;
    i.safe=clear && (run.step==Step::Host || m.settings.modemOn()) &&
        st.gauge_mv!=0 && (st.gauge_mv<0 || st.gauge_mv>=3700);
    i.ready=st.gauge_mv>=3800 && st.gauge_mv<=4400;
    auto* ppp=datalink::pppNetif();
    i.route=ppp && st.uplink==model::Uplink::Lte && datalink::state()==datalink::State::Up &&
        esp_netif_get_default_netif()==ppp;
    i.timed=std::time(nullptr)>=1735689600;
    i.serving=st.onNetwork() && (st.creg==1 || st.creg==5);
    i.online=st.onNetwork() && st.cereg==1;
    i.autoLte=i.online && access(st)==4 && ui::cellular::technology(st)==2;
    i.free=!networkPending() && !utilityworker::active() && !ssh_waiting_ && !sshworker::active() &&
        !irc_waiting_ && !ircworker::active() && !pending_lxmf_ && !m.rrc.sending &&
        !jacceMemoForeground() && !(mesh::running() && mesh::client().status().propagation.busy);
    i.idle=phone::toolLinkIdle() && !phone::dataStarting() && !datalink::closing() &&
        datalink::state()!=datalink::State::Up && datalink::state()!=datalink::State::Starting &&
        !phone::configuring() && !phone::networkCommandPending() && st.pdp1!="CHECKING" &&
        profiles::state()!=modem::ProfileState::Applying;
    i.failed=st.modem==M::Booting || st.modem==M::Error || st.modem==M::Off;
    // Both paths need a live GSM cell. Manual selection retains CNMP=2.
    constexpr uint32_t verifiedDcs=16u|4096u|32768u|65536u;
    constexpr uint32_t verifiedManual=(1u<<22)|(1u<<23);
    constexpr uint32_t restoredDcs=(1u<<21)|(1u<<17)|(1u<<18)|32u;
    const auto flags=phone::trialGsmFlags();
    const auto verified=run.manual ? verifiedManual : verifiedDcs;
    i.gsm=access(st)==2 && st.cereg!=1 && st.cereg!=5 &&
        ui::cellular::technology(st)==(run.manual ? 2 : 13) && (flags&verified)==verified;
    // CS and packet-domain roaming can differ. The diagnostic download
    // requires an affirmative home CGREG in addition to the voice cell.
    i.homeGsm=i.gsm && st.creg==1 && (flags&(1u<<24));
    i.retryManual=st.creg==1 && !st.operator_manual && (flags&restoredDcs)==restoredDcs &&
        !(flags&(1u<<20));
    constexpr uint32_t scanMiss=(1u<<22)|1u|2u|4u|64u;
    i.rescan=(flags&scanMiss)==scanMiss && !(flags&16384u) && !trialError &&
        !phone::radioTimeouts() && !lines.recorded;
    if(run.step==Step::Drain){
        // Use the capability profile only for this exact short build ID
        // until the idle poll reports supported CNMP modes.
        // Never override a negative capability response.
        constexpr auto bit=modem::NativeAudio::Gsm;
        const bool qualified=st.baseband=="A011B15A7682M7" && !(modemAbilities(true)&bit);
        i.ready=i.ready && st.modem_model=="A7682E" && !st.operator_manual &&
            (qualified || (modemAbilities(false)&bit));
    }
    if(run.isolate() && st.gauge_mv>0 && (!minMv || unsigned(st.gauge_mv)<minMv))
        minMv=unsigned(st.gauge_mv);
    if(run.trial){
        if(run.step==Step::Switch && run.ack>0){
            if(run.manual && (flags&verifiedManual)!=verifiedManual)run.ack=-1;
            else selected=run.ack;
        }
        // Leave the normal modem restart policy in charge. Only if it has
        // settled fully OFF may a single guarded retry recover the receipt.
        static bool retried;
        static uint32_t lastRetry;
        if(!retried && run.step==Step::Restore && now-run.at>=10000u && clear &&
           i.ready && i.usb && m.settings.modemOn() && st.modem==M::Off &&
           phone::off() && now-lastRetry>=3000){
            lastRetry=now;
            if(phone::trialGsmPending())retried=phone::retryPower();
        }
        // Only check the journal when a readback could complete the test.
        if(pending && (i.autoLte || (flags&restoredDcs)==restoredDcs) &&
           (run.step==Step::Verify || run.step==Step::Restore)){
            static uint32_t last;
            if(now-last>=1500){last=now;pending=phone::trialGsmPending();}
        }
        i.autoLte=i.autoLte && !pending;
        if(pending)i.rescan=false;
    }
    i.restoreReady=clear && i.ready && (st.modem==M::Idle || st.modem==M::Registering);
    const auto index=run.feed;
    if(run.step==Step::Feed || run.reading){
        auto& r=results[index-1];
        if(!r.code)r.code=utilityworker::publicFeedResult(r.bytes,r.items,r.summaries,r.stack);
        i.result=r.code;
    }
    const auto before=run.step;
    switch(run.poll(now,i)){
    case Action::Power:
        session=st.usb_session;
        if(!m.settings.modemOn() && phone::off())profiles::deferGsmForCheck(true);
        // Restore the existing service choices. Leave airplane mode, APN,
        // data preference, voice policy and startup preferences untouched.
        m.settings.modem_power=true;
        m.settings.normalizeLte();
        powerRequested=m.settings.modemOn();
        break;
    case Action::Fetch:{
        char name[8]{};
        if(esp_netif_get_netif_impl_name(ppp,name)!=ESP_OK ||
           !utilityworker::startPublicFeed(index,name))results[index-1].code=-10;
        break;
    }
    case Action::Cancel:
        utilityworker::cancelPublicFeed();
        results[index-1].code=-2;
        break;
    case Action::Trial:
        trialAt=now;
        if(run.manual){firstFlags=flags;firstCme=phone::trialCme();lines={};selected=0;}
        if(phone::trialGsmPending() || !phone::trialGsm(run.manual))run.ack=-1;
        else pending=true;
        break;
    case Action::Restore:
        pending=phone::trialGsmPending();
        if(!pending || !phone::simService(modem::SimAction::RadioMode,"2"))run.ack=-1;
        break;
    default:break;
    }
    if(before==Step::Switch && run.step==Step::Restore && !run.ack)phone::cancelTrialGsm();
    if(before==Step::Attach && run.step!=Step::Attach)profiles::deferGsmForCheck(false);
    if(before!=run.step && (run.step==Step::Attach || run.step==Step::End))data_.afterTelephony();
}
