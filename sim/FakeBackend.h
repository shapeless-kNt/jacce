#include "../src/modem/CellularTools.h"
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Backend.h"
#include "modem/PdpContext.h"
#include "net/DataPolicy.h"
#include "net/LinkPolicy.h"

class FakeBackend final : public jacce::ui::Backend {
public:
    std::string lastIrcLine;
    bool ircSimulated=false,classicIrc=false;
    unsigned ircTarget=0;
    std::vector<jacce::irc::Event> ircEvents;
    bool ircRead(jacce::irc::Event& e) override {
        if(ircEvents.empty()) return false;
        e=std::move(ircEvents.front());
        ircEvents.erase(ircEvents.begin());
        return true;
    }
    std::string savedIrc[2];
    bool ircSettings(unsigned slot,std::string& data,bool save) override {
        if(slot>=2) return false;
        if(save) savedIrc[slot]=data; else data=savedIrc[slot];
        return !data.empty();
    }
    bool ircStart(const jacce::irc::Config& c) override {
        classicIrc=c.host=="irc.ircnet.com" && c.nick=="fox" && c.channel=="#ex" &&
                   !c.tls && !c.capabilities() && c.port==6667;
        return ircSimulated=(classicIrc || (c.host=="two.example" && c.tls && c.port==6697)) && c.valid();
    }
    void ircStop(unsigned id = jacce::irc::networks) override { if(id==jacce::irc::networks) ircSimulated=false; }
    bool ircSend(unsigned id, const std::string& line) override {
        if(!ircSimulated) return false;
        ircTarget=id; lastIrcLine=line;
        return true;
    }
    struct Boot {
        bool storage_ok = true;
        bool lora_ok = true;
        bool modem_ok = true;
    };
    struct Config {
        std::string pin = "";
        uint8_t font_pack=0;
        uint8_t font_size=1;
        jacce::i18n::Language language=jacce::i18n::Language::English;
        uint32_t auth_delay_ms=0;
        bool seed = true;
        bool cellular = false;
        bool emergency_call = false;
    };

    FakeBackend(const Config& cfg, const Boot& boot) : cfg_(cfg), boot_(boot) {}

    bool inject(const std::string& name, const std::string& arg);
    static const char* injectHelp();

    unsigned chargeChoices=0, serialChoices=0, storageChoices=0;
    uint32_t lastUnlockSession=0;
    std::string fakeUsbPassword;
    bool usbSetAccess(jacce::model::UsbAuth,const std::string& value) override {
        fakeUsbPassword=value;return true;
    }
    bool usbChoose(jacce::model::UsbMode mode,const std::string& password={},bool justUnlocked=false) override {
        using namespace jacce::model;
        auto& st=m_->status;
        if(!st.usb_session)return false;
        if(mode==UsbMode::ChargeOnly)++chargeChoices;
        else if(mode==UsbMode::SerialPort)++serialChoices;
        else {
            if(!st.usb_storage_available)return false;
            if(m_->settings.usb_auth==UsbAuth::Passcode &&
               (cfg_.pin.empty() || (!(justUnlocked && lastUnlockSession==st.usb_session) && !unlock(password))))return false;
            if(m_->settings.usb_auth==UsbAuth::Password &&
               (fakeUsbPassword.empty() || password!=fakeUsbPassword))return false;
            ++storageChoices;
        }
        lastUnlockSession=0;
        st.usb_mode=mode;
        return true;
    }
    jacce::ui::usbconfig::Session fakeUsb;
    bool usbConfigStart()override{
        if(!m_->status.usb_session || m_->status.usb_mode!=jacce::model::UsbMode::SerialPort)return false;
        fakeUsb.start(now_ms_);return true;
    }
    void usbConfigStop()override{fakeUsb.stop();}
    jacce::ui::usbconfig::Phase usbConfigTick()override{fakeUsb.tick(now_ms_);return fakeUsb.phase;}
    const jacce::ui::usbconfig::Session* usbConfigData()const override{return &fakeUsb;}
    void feedUsb(const std::string& data){for(char c:data)fakeUsb.feed(c,m_->settings);}
    bool usbConfigApply()override{
        using P=jacce::ui::usbconfig::Phase;fakeUsb.tick(now_ms_);if(fakeUsb.phase!=P::Review)return false;
        auto proposed=m_->settings;std::string hub;if(!fakeUsb.validate(proposed,hub))return false;
        m_->settings=std::move(proposed);saveSettings(m_->settings);if(!hub.empty()){rrcSaveHub(hub,true);rrcConnect(hub);}fakeUsb.stop(P::Applied);return true;
    }
    jacce::espchat::Snapshot fakeEsp;
    bool espNowStart(const std::string& key)override{
        std::array<uint8_t,16> k{};if(!m_->settings.wifiOn()||!jacce::espchat::key(key,k))return false;
        fakeEsp.active=true;fakeEsp.channel=1;++fakeEsp.revision;return true;
    }
    void espNowStop()override{fakeEsp.active=false;fakeEsp.lines.clear();++fakeEsp.revision;}
    jacce::espchat::Snapshot espNowSnapshot()const override{return fakeEsp;}
    bool espNowSend(const std::string& v)override{if(!fakeEsp.active||v.empty()||v.size()>jacce::espchat::LimitText)return false;fakeEsp.lines.push_back({m_->settings.nameFor(m_->settings.espnow_name),v,true});++fakeEsp.revision;return true;}

    void load(jacce::model::Model& m) override;
    void poll(jacce::model::Model& m, uint32_t now_ms, std::vector<jacce::ui::Change>& out) override;
    int64_t now() override;
    bool setClock(int64_t epoch) override;
    // Let the wall clock advance without emitting a manual change event.
    void advanceClock(uint32_t seconds) { clock_offset_ += seconds; }
    jacce::ui::PasscodeState passcodeState() const override { return cfg_.pin.empty() ? jacce::ui::PasscodeState::Missing : jacce::ui::PasscodeState::Enrolled; }
    bool enrollPasscode(const std::string& pin) override;
    bool changePasscode(const std::string& current, const std::string& next) override;
    uint32_t passcodeWaitMs() const override { return 0; }
    bool unlock(const std::string& pin) override;
    jacce::ui::BackupResult requestBackup(bool restore, const std::string& current,
                                          const std::string& archivePin) override;
    jacce::ui::BackupResult backupResult() const override { return backupResult_; }
    void cancelBackupRead() override;
    bool requestPasscode(jacce::ui::PasscodeAction action,const std::string& current,const std::string& next={}) override;
    jacce::ui::PasscodeResult takePasscodeResult() override;
    void locked() override;
    void resetSteps() override {if(m_){m_->motion.steps=0;pending_.push_back({jacce::ui::Change::Motion});}}
    void sendFallAlert() override {++fallAlerts_;if(m_)m_->motion.result="Mock queued";}
    void mockMotion(bool fall){if(m_){if(fall)++m_->motion.fall_event;else ++m_->motion.wake_event;pending_.push_back({jacce::ui::Change::Motion});}}
    unsigned fallAlerts()const{return fallAlerts_;}
    void btSession(bool on) override {
        if (on && bt_.phase == jacce::bt::Phase::Connected) return;
        const auto incoming = bt_.incoming;
        bt_={};bt_.incoming=incoming;bt_.revision=++btRevision_;
        if(on){bt_.phase=jacce::bt::Phase::Discovering;bt_.nearby={{"01:02:03:04:05:06","Bench peer",-48,false}};}
    }
    void btBackground() override {if(bt_.phase!=jacce::bt::Phase::Connected)btSession(false);}
    bool btReceive(const std::string& msg) {
        if(bt_.phase!=jacce::bt::Phase::Connected||msg.empty())return false;
        if(bt_.lines.size()>=24)bt_.lines.erase(bt_.lines.begin());
        bt_.lines.push_back({msg,false,++bt_.incoming});bt_.revision=++btRevision_;
        pending_.push_back({jacce::ui::Change::Conversations});
        return true;
    }
    jacce::bt::Snapshot btSnapshot() const override{return bt_;}
    void btConnect(const std::string&) override {bt_.phase=jacce::bt::Phase::Pairing;bt_.compare=543210;bt_.revision=++btRevision_;}
    void btConfirm(bool yes) override {if(!yes){btSession(true);return;}bt_.phase=jacce::bt::Phase::Connected;bt_.compare=-1;bt_.maxText=120;bt_.peer="Bench peer";bt_.revision=++btRevision_;}
    void btDisconnect() override {btSession(false);btSession(true);}
    bool btSend(const std::string& msg) override {if(bt_.phase!=jacce::bt::Phase::Connected||msg.empty())return false;if(bt_.lines.size()>=24)bt_.lines.erase(bt_.lines.begin());bt_.lines.push_back({msg,true});bt_.revision=++btRevision_;return true;}
    bool allowModemRetry=false;
    unsigned retryCount=0;
    bool retryModem() override {
        using M=jacce::model::ModemState;
        if (!m_ || !allowModemRetry || !m_->settings.modemOn() || m_->status.modem!=M::Off) return false;
        ++retryCount;
        m_->status.modem=M::Booting;
        pending_.push_back({jacce::ui::Change::Status});
        return true;
    }
    bool simService(jacce::modem::SimAction a,const std::string& code,const std::string& extra) override {
      if(!m_)return false;auto& st=m_->status;
      if(a==jacce::modem::SimAction::Info){
        st.sim_provider="Bench SIM";st.sim_pin_left=3;st.sim_puk_left=10;st.sim_result=1;
        if(st.modem==jacce::model::ModemState::Idle || st.modem==jacce::model::ModemState::Registering){
          if(st.modem_model.empty())st.modem_model="A7682E";
          if(st.modem_model=="A7682E" && st.pdp1.empty()){
            st.pdp1="IPV4V6 / NETWORK";
            st.radio_ims=st.ims_registered==1?"IMS YES":st.ims_registered==0?"IMS NO":"IMS ?";
          }
        }
      }
      else if(a==jacce::modem::SimAction::SetApn || a==jacce::modem::SimAction::AutoApn){
        using namespace jacce::model;
        const bool manual=a==jacce::modem::SimAction::SetApn;
        if(!extra.empty() || (manual ? !jacce::modem::apn::internet(code) : !code.empty()) ||
           st.modem_model!="A7682E" || (st.modem!=ModemState::Idle && st.modem!=ModemState::Registering) ||
           !m_->settings.modemOn() || st.gauge_mv==0 || st.sim_busy || st.ussd_busy || st.ussd_mode==1 || st.sim_lock ||
           st.data==DataLink::Starting || st.data==DataLink::Up || m_->call.state!=CallState::Idle ||
           m_->call.preparing || st.apn_request==Status::ApnRequest::Requested ||
           st.pdp1=="CHECKING" || st.radio_ims=="RESTART" || (manual && st.pdp1=="PROTECTED"))return false;
        if(st.pdp1=="PROTECTED"){
          st.apn_request=Status::ApnRequest::Failed;
          st.apn_error="PROTECTED";
        }else{
          st.apn_request=Status::ApnRequest::Confirmed;
          st.apn_error.clear();
          const bool saved=st.pdp1=="IPV4V6 / MANUAL" || st.pdp1=="IPV4V6 / SAVED";
          st.pdp1=manual?"IPV4V6 / MANUAL":saved?"IPV4V6 / SAVED":"IPV4V6 / SIM";
        }
        st.radio_ims=st.ims_registered==1?"IMS YES":st.ims_registered==0?"IMS NO":"IMS ?";
      }
      else if(a==jacce::modem::SimAction::EnableIms && st.ims_switch==0 && st.ims_registered!=1 && code.empty()){
        st.ims_switch=1;st.ims_request=jacce::model::Status::ImsRequest::Confirmed;
      }
      else if(a>=jacce::modem::SimAction::RadioMode){
        using A=jacce::modem::SimAction;
        if(!m_->settings.modemOn() || st.tool_busy || m_->call.state!=jacce::model::CallState::Idle) return false;
        if(a==A::RecoverNetwork){
          if(!st.radio_unresponsive || st.modem_voltage_alarm || st.sim_lock ||
             (code!="2" && code!="38") || !extra.empty()) return false;
          st.radio_unresponsive=false;
          st.modem=jacce::model::ModemState::Idle;
          a=A::RadioMode;
        }
        st.scan_rejoin_failed=false;
        if(a==A::RadioMode){
          if(code!="2" && code!="38" && code!="13") return false;
          st.radio_selection=code=="2"?2:code=="38"?38:13;
          st.radio_mode=code=="2"?"LTE / AUTO / 3.749V":code=="38"?"LTE / LTE only / 3.749V":"GSM / GSM only / ?";
        }else if(a==A::SelectOperator){
          if(!jacce::modem::tools::validSelection(code,extra))return false;
          st.operator_known=true;st.operator_manual=!code.empty();st.operator_plmn=code;
          st.operator_act=extra.empty()?-1:extra[0]-'0';
        }else if(a==A::AtCommand && !jacce::modem::tools::validAt(code)) return false;
        st.tool_id=1+int(a);st.tool_busy=false;st.tool_ok=true;
        st.tool_text=a==A::AtCommand ? code=="AT+CSQ"?"+CSQ: 21,99":"Demo modem" :
            a==A::ScanOperators ? R"(+COPS: (2,"Demo","D","00101",7),(1,"Guest","G","001001",0),(3,"Blocked","B","00199",7),,(0-4),(0-2))" : "";
      }
      else if(a==jacce::modem::SimAction::AutoNetwork && st.forcedRadioMode() && code.empty()){
        st.auto_network=jacce::model::Status::AutoNetwork::Accepted;
        st.radio_mode="LTE / AUTO / 3.749V";
      }
      else if(a==jacce::modem::SimAction::Ussd&&jacce::modem::validUssd(code)){st.ussd_mode=1;st.ussd_text="Bench USSD reply";}
      else if(a==jacce::modem::SimAction::Cancel){st.ussd_mode=2;}
      else return false;pending_.push_back({jacce::ui::Change::Status});return true;
    }
    uint32_t knownAbilities=0, supportedAbilities=0;
    uint32_t modemAbilities(bool known) const override {return known ? knownAbilities : supportedAbilities;}
    bool fixtureSd=true;
    jacce::calls::ModemDrive fixtureDrive;
    std::string removedModemFile;
    jacce::calls::ModemDrive modemDrive()override{return fixtureDrive;}
    bool modemFiles(const std::string& name,bool erase)override{
        if(name.empty()){
            fixtureDrive.files={"fixture.wav"};fixtureDrive.folders={"Audio"};fixtureDrive.sizes={42};
            fixtureDrive.state=jacce::calls::ModemDrive::Ready;
        }else if(name=="Audio/"){
            fixtureDrive.files={"clip.amr"};fixtureDrive.folders.clear();fixtureDrive.sizes={1024};
            fixtureDrive.state=jacce::calls::ModemDrive::Ready;
        }else if(erase){
            removedModemFile=name;
            fixtureDrive.files.clear();
            fixtureDrive.state=jacce::calls::ModemDrive::Deleted;
        }
        return true;
    }
    bool rejectSms=false;
    jacce::utility::DataUsage dataUsage{};
    jacce::utility::StreamInfo streamFixture{};
    int jobState[8]{};
    std::string jobData[8];
    std::string utilityResult(unsigned mode) override{return jobData[mode];}
    bool utilityJob(unsigned mode,const std::string& host) override{
        if(mode==6||mode==7){
            if(!jacce::utility::validHost(host))return false;
            jobState[mode]=2;
            jobData[mode]="192.0.2.8   IPv4\n";
            jobData[mode]+=mode==6?
                "01  192.0.2.8  4.2 ms OK\n02  192.0.2.8  3.8 ms OK\n03  192.0.2.8  5.0 ms OK\n04  192.0.2.8  4.1 ms OK\n05  192.0.2.8  3.9 ms OK\nRX/TX 5/5   loss 0%\nmin/avg/max  3.8/4.2/5.0 ms\n":
                "01  198.51.100.1  1.8 ms\n02  203.0.113.4  2.5 ms\n03   *\n04  192.0.2.8  4.2 ms OK\n";
            return true;
        }
        if(mode==0){jobState[0]=1;playingPath=host;position={0,6000,false};return true;}
        if(mode==3){jobState[3]=1;jobData[3]="<rss><channel><item><title>News item</title><link>https://example.net/story</link></item></channel></rss>";return true;}
        if(mode!=1)return false;jobState[1]=1;streamFixture={};streamFixture.title="Bench track";streamFixture.station="Bench radio";streamFixture.bitrate="64";streamFixture.bytes=1024;return true;
    }
    jacce::calls::Policy testPolicy;
    jacce::calls::Status testRecorder;
    jacce::calls::Status callStatus()override{return testRecorder;}
    bool callPolicy(jacce::calls::Policy& p,bool write)override{
        if(write)testPolicy=p;else p=testPolicy;return true;
    }
    bool recordCall(uint32_t token,bool consent)override{
        if(!token||!consent||token!=testRecorder.leg||!testPolicy.mode)return false;
        testRecorder.phase=jacce::calls::Phase::Recording;jobState[2]=1;return true;
    }
    void utilityStop(unsigned mode) override{
        if(mode==2&&testRecorder.phase==jacce::calls::Phase::Recording)testRecorder.phase=jacce::calls::Phase::Saved;
        jobState[mode]=0;
    }
    int utilityStatus(unsigned mode) override{return jobState[mode];}
    jacce::utility::StreamInfo streamInfo() override{return streamFixture;}
    jacce::utility::DataUsage mobileTraffic() override{return dataUsage;}
    bool resetMobileTrafficTrip() override{dataUsage.trip={};return true;}
    bool fixtureIntOnly=false;
    unsigned lastDestination=99;
    jacce::utility::VoiceSpace voiceSpace()override{if(fixtureIntOnly)return {1920000,0};return fixtureSd?jacce::utility::VoiceSpace{1920000,9600000}:jacce::utility::VoiceSpace{};}
    std::string playingPath,recordedPath,deletedPath;
    jacce::note::State position{};
    jacce::note::State noteState()override{return position;}
    void noteControl(int delta)override{
        if(!delta)position.paused=!position.paused;
        else position.frame=jacce::note::jump(position.frame,delta,position.count);
    }
    bool userList(const std::string& path,unsigned offset,std::vector<jacce::utility::Entry>& out)override{
        if(fixtureSd&&path=="/"&&!offset){
            out={{"Voice",0,true},{"speech.amr",1024,false,1720000000},{"unknown.bin",64,false},{"test.txt",10,false}};
            return true;
        }
        if(!fixtureSd||path!="/Voice"||offset)return false;
        if(deletedPath!="/Voice/demo.au")out.push_back({"demo.au",960024,false});
        out.push_back({"old.wav",1920044,false});return true;
    }
    std::string movedFrom,movedTo,created;
    bool userMove(const std::string& a,const std::string& b)override{movedFrom=a;movedTo=b;return true;}
    bool userMkdir(const std::string& dir)override{created=dir;return true;}
    std::vector<std::string> pasted;
    std::string pasteDir;
    bool pasteMove=false;
    bool userPaste(const std::vector<std::string>& paths,const std::string& dir,bool cut)override{
        pasted=paths;pasteDir=dir;pasteMove=cut;
        jobState[4]=2;jobData[4]=std::to_string(paths.size());return true;
    }
    bool userDelete(const std::string& path)override{deletedPath=path;return true;}

    bool recordTo(const std::string& path,unsigned n)override{
        recordedPath=path;jobData[2]="G.711u HW";lastDestination=n;jobState[0]=jobState[1]=0;jobState[2]=1;return true;
    }
    jacce::utility::Error voiceAvailability() override{
        if(!m_||!m_->settings.mic)return jacce::utility::Error::MicrophoneOff;
        return fixtureSd||fixtureIntOnly?jacce::utility::Error::None:jacce::utility::Error::NoSd;
    }
    bool mockPowerOff()const{return powerOffCount_>0;}

    void setLightingAwake(bool awake) override { lighting_awake_=awake; }
    const jacce::ui::wallpaper::Pixels* lockWallpaper() const override { return has_wallpaper_ ? &wallpaper_ : nullptr; }
    bool importLockWallpaper() override {
        if (!boot_.storage_ok) return false;
        wallpaper_.fill(255); wallpaper_[4]=wallpaper_[5]=wallpaper_[6]=0;
        has_wallpaper_=true; return true;
    }
    void clearLockWallpaper() override { has_wallpaper_=false; }
    void setTestWallpaper(const jacce::ui::wallpaper::Pixels& pixels) { wallpaper_=pixels; has_wallpaper_=true; }
    const jacce::model::Settings& savedSettings() const { return applied_; }
    bool lightingAwake() const { return lighting_awake_; }
    uint8_t effectiveFrontlight() const { return lighting_awake_ && m_ ? m_->settings.frontlight : 0; }
    bool effectiveKeyboardLight() const { return lighting_awake_ && m_ && m_->settings.kbd_backlight; }
    uint32_t openConversation(jacce::model::Kind kind, const std::string& address, const std::string& title) override;
    bool sendMessage(uint32_t conv, const std::string& text) override;
    void markRead(uint32_t conv) override;
    void dial(const std::string& number) override;
    void emergencyCall(const std::string& number="112") override;
    void emergencyContactCall() override;
    void answer() override;
    void hangUp() override;
    void dtmf(char digit) override;
    void setMute(bool mute) override;
    void setVolume(uint8_t step) override;
    void setMasterVolume(uint8_t percent) override;
    void markCallSeen(size_t index) override;
    void acknowledgeWarning(uint32_t id) override;
    void startMemo(uint32_t conv) override;
    void stopMemo(bool send) override;
    void playMemo(uint32_t conv, uint32_t msg) override;
    void announce() override;
    void syncPropagation() override;
    void saveSettings(const jacce::model::Settings& s) override;
    void saveContact(const jacce::model::Contact& c) override;
    void rrcConnect(const std::string& hub) override;
    void rrcSaveHub(const std::string& hub, bool saved) override;
    void rrcNickname(const std::string& nick) override;
    void rrcDirectory() override;
    void rrcJoin(const std::string& room, bool join) override;
    void rrcOpenRoom(const std::string& room) override;
    bool rrcLatest() override;
    void rrcPage(bool older) override;
    void rrcRead(const std::string& room, uint32_t line_id) override;
    void receiveRoomLine(const std::string& name, const std::string& text);
    bool failRoomHistory = false;
    uint32_t roomDelay = 0;
    std::string lastRoomCommand;
    bool denyRoomCommand = false;
    bool refuseRoomPost = false;
    uint32_t refuseRoomPostAfter = 0;
    void rrcClearHistory(const std::string& room) override;
    void rrcSend(const std::string& text) override;
    bool rrcAuthor(uint32_t id, std::function<void(std::string,std::string)> done) override;
    bool rrcResolve(const std::string& hub,const std::string& nick,std::function<void(std::string)> done) override;
    bool rrcQueuedText(const std::string& hub, const std::string& room, const std::string& text,
                       std::function<void()> refused) override;
    void rrcSendTo(const std::string& text,const std::string& room);
    void wifiScan() override;
    void restart() override;
    void powerOff() override;
    bool takeRestart() {
        const bool r = restart_;
        restart_ = false;
        return r;
    }
    void alert(jacce::ui::Alert a) override;
    unsigned phoneAlerts() const { return phone_alerts_; }
    bool alertActive() const override {return ringing_;}
    bool silenceAlert() override {bool was=ringing_;ringing_=false;return was;}
    void setFrontlight(uint8_t level) override;

private:
    // Volatile simulator fixture only. Never write demo credentials to disk.
    struct BackupFixture {
        std::string code;
        jacce::model::Settings settings;
        std::vector<jacce::model::Contact> contacts;
        std::vector<jacce::model::Conversation> conversations;
        std::vector<jacce::model::CallLogEntry> calls;
        jacce::model::Rrc rrc;
        decltype(alarmBook) alarms;
    };
    std::shared_ptr<BackupFixture> backup_;
    uint32_t backupGeneration_ = 0;
    jacce::ui::BackupResult backupResult_ = jacce::ui::BackupResult::Idle;

    jacce::bt::Snapshot bt_{};uint32_t btRevision_=0;unsigned powerOffCount_=0;
    bool lighting_awake_=false;
    bool has_wallpaper_=false;
    jacce::ui::wallpaper::Pixels wallpaper_{};
    using Change = jacce::ui::Change;
    struct Timer {
        uint32_t at;
        uint64_t seq;
        std::function<void()> fn;
    };

    void after(uint32_t ms, std::function<void()> fn);
    void emit(Change::What what, uint32_t conv = 0, uint32_t msg = 0, bool incoming = false);
    void receive(uint32_t conv, const std::string& text, jacce::model::Via via);
    void setState(uint32_t conv, uint32_t msg, jacce::model::Delivery d, jacce::model::Via via);
    jacce::model::Message* message(uint32_t conv, uint32_t msg);
    void deliverOutgoing(uint32_t conv, uint32_t msg);
    std::string nameForNumber(const std::string& number) const;
    void startCall(const std::string& number);
    void endCall(bool missed);
    void modemOn();
    void pollData(uint32_t now_ms);
    void pollWifi(bool allowed);
    void dataDown();

    void rrcLoad();
    bool rrcInject(const std::string& name);
    void rrcPhase(jacce::model::RrcPhase p, const char* notice);
    void rrcAdd(const std::string& room, jacce::model::RrcLine line, bool incoming);
    void rrcShowRoom();
    jacce::model::RrcRoom* rrcRoom(const std::string& name);
    void flushQueued();

    uint32_t auth_requested_at_=0;
    bool auth_delayed_=false;
    bool ringing_=false;
    unsigned phone_alerts_ = 0;
    unsigned fallAlerts_=0;
    Config cfg_;
    Boot boot_;
    jacce::model::Model* m_ = nullptr;
    jacce::model::Settings applied_;
    std::vector<Timer> timers_;
    uint64_t timer_seq_ = 0;
    std::vector<Change> pending_;
    int64_t clock_offset_ = 0;
    uint32_t now_ms_ = 0;
    uint32_t next_msg_ = 1000;
    uint32_t next_conv_ = 100;
    uint32_t call_gen_ = 0;
    bool call_answered_ = false;
    int64_t call_started_ = 0;
    jacce::model::CallDir call_dir_ = jacce::model::CallDir::Outgoing;
    uint32_t last_drain_ms_ = 0;
    uint32_t last_announce_ms_ = 0;
    int rot_ = 0;
    bool tray_out_ = false;
    bool pn_delivered_ = false;
    bool started_ = false;
    bool restart_ = false;
    uint32_t memo_started_ms_ = 0;
    uint32_t memo_gen_ = 0;
    jacce::net::DataPolicy data_;
    uint32_t data_gen_ = 0;
    jacce::net::IPv4Config wifi_ip_config_;
    std::string ntp_host_sim_;
    uint32_t ntp_gen_=0;
    uint32_t wifi_gen_ = 0, hub_gen_ = 0;
    struct RrcRoomLines {
        std::string room;
        std::vector<jacce::model::RrcLine> lines;
    };
    std::vector<RrcRoomLines> rrc_lines_;
    uint32_t rrc_gen_ = 0;
    uint32_t rrc_next_line_ = 1, rrc_request_ = 0;
    size_t rrc_start_ = 0;
    int rrc_rot_ = 0;
};
