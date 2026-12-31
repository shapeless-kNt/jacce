#pragma once
#include "Backup.h"
#include "TaskMemory.h"
#include "CallRecording.h"
#include "VoiceSpace.h"
#include "UtilityCore.h"
#include "DataUsage.h"
#include "FavoriteRecord.h"
#include "ZipCore.h"
#include "../motion/MotionPolicy.h"
#include <map>
#include <functional>

#include <cstdint>
#include <string>
#include <vector>

#include "Model.h"
#include "UsbConfiguration.h"
#include "EspNowChat.h"
#include "Notifications.h"
#include "AlarmClock.h"
#include "SshClient.h"
#include "Irc.h"
#include "../games/HighScores.h"
#include "Bluetooth.h"
#include "Wallpaper.h"

namespace jacce::ui {

struct Change {
    enum What : uint8_t {
        Motion,
        Status,
        Mesh,
        Conversations,
        Message,
        Call,
        CallLog,
        Settings,
        Warning,
        Memo,
        Rrc,
        RrcLines,
        CellSignal,
        WifiSignal,
    };
    What what;
    uint32_t conv = 0;
    uint32_t msg = 0;
    bool incoming = false;
    std::string room;
};

enum class PasscodeState : uint8_t { Missing, Enrolled, Unavailable };
enum class PasscodeAction : uint8_t { Enroll, Unlock, Change };
enum class PasscodeResult : uint8_t { Idle, Pending, Accepted, Rejected };

using Alert=notify::Event;

class Backend {
public:
    virtual ~Backend() = default;

    virtual void load(model::Model& m) = 0;

    virtual void poll(model::Model& m, uint32_t now_ms, std::vector<Change>& out) = 0;

    virtual int64_t now() = 0;
    virtual bool setClock(int64_t epoch) = 0;

    alarm::Book alarmBook;
    virtual void loadAlarms(){}
    virtual bool persistAlarms(const alarm::Book&){return true;}
    virtual void alarmAudio(bool){}
    bool saveAlarm(unsigned n,alarm::Entry e){auto next=alarmBook;if(!next.save(n,e,now())||!persistAlarms(next))return false;alarmBook=next;alarm_snooze_mask_&=~(1u<<n);return true;}
    bool eraseAlarm(unsigned n){auto next=alarmBook;if(!next.erase(n)||!persistAlarms(next))return false;alarmBook=next;alarm_snooze_mask_&=~(1u<<n);return true;}
    bool dismissAlarm(bool snooze){
        auto next=alarmBook;const int n=next.active;
        if(!next.dismiss(now(),snooze))return false;
        alarm_dirty_=!persistAlarms(next);
        alarmBook=next;
        if(snooze){alarm_snooze_mask_|=1u<<n;alarm_snooze_mono_[n]=alarm_tick_ms_+alarm::snoozeSeconds*1000u;}
        else alarm_snooze_mask_&=~(1u<<n);
        alarmAudio(false);return true;
    }
    void alarmTick(uint32_t ms){
        alarm_tick_ms_=ms;uint8_t due=0;
        for(unsigned i=0;i<alarm::slots;i++)if((alarm_snooze_mask_&(1u<<i))&&int32_t(ms-alarm_snooze_mono_[i])>=0)due|=1u<<i;
        if(alarmBook.poll(now(),alarm_snooze_mask_,due)){
            alarm_dirty_=true;alarm_snooze_mask_&=~(1u<<alarmBook.active);
        }
        if(alarm_dirty_&&(!alarm_save_retry_||int32_t(ms-alarm_save_retry_)>=0)){alarm_save_retry_=ms+5000;if(persistAlarms(alarmBook))alarm_dirty_=false;}
        alarmAudio(alarmBook.ring());
    }
    bool alarmSavePending()const{return alarm_dirty_;}
    void alarmTimezoneChanged(){if(alarmBook.timezoneChanged(now()))alarm_dirty_=true;}
    virtual std::string radioLogo() { return {}; }
    virtual bool saveRadioLogo(const std::string&) { return false; }
    virtual bool ircCycle(unsigned,const std::string&) { return false; }
    virtual bool ircReconnect(unsigned) { return false; }
    virtual irc::StartError ircStartError() const { return irc::StartError::Offline; }
    virtual bool ircText(const std::string&,unsigned,std::string&){return false;}
    virtual bool ircSettings(unsigned, std::string&, bool){return false;}
    virtual bool ircStart(const irc::Config&){return false;}
    virtual void ircStop(unsigned = jacce::irc::networks){}
    virtual bool ircRead(irc::Event&){return false;}
    virtual bool ircSend(unsigned, const std::string&){return false;}
    virtual bool sshStart(ssh::Config&){return false;}
    virtual void sshStop(){}
    virtual void sshRelease(){}
    virtual bool sshSend(const std::string&){return false;}
    virtual ssh::Snapshot sshSnapshot(){return {};}

    virtual PasscodeState passcodeState() const = 0;
    virtual bool enrollPasscode(const std::string& pin) = 0;
    virtual bool changePasscode(const std::string& current, const std::string& next) = 0;
    virtual uint32_t passcodeWaitMs() const = 0;
    virtual bool unlock(const std::string& pin) = 0;

    // Verify the current device code again at the hardware boundary. A
    // restore may need a different code to authenticate the selected file.
    virtual BackupResult requestBackup(bool restore, const std::string& current,
                                       const std::string& archivePin) = 0;
    virtual BackupResult backupResult() const = 0;
    // Cancel only the pre-backup modem check. Ignore restores and an
    // operation that has already started its final shutdown.
    virtual void cancelBackupRead() {}

    virtual bool requestPasscode(PasscodeAction action,const std::string& current,const std::string& next={}) {
        if (auth_result_!=PasscodeResult::Idle) return false;
        const bool ok=action==PasscodeAction::Enroll ? enrollPasscode(current) :
                      action==PasscodeAction::Unlock ? unlock(current) : changePasscode(current,next);
        auth_result_=ok?PasscodeResult::Accepted:PasscodeResult::Rejected;
        return true;
    }
    virtual PasscodeResult takePasscodeResult() {
        auto result=auth_result_; auth_result_=PasscodeResult::Idle; return result;
    }
    virtual void setLightingAwake(bool awake) = 0;
    virtual void locked() = 0;

    virtual const wallpaper::Pixels* lockWallpaper() const { return nullptr; }
    virtual bool importLockWallpaper() { return false; }
    virtual void clearLockWallpaper() {}

    virtual bool espNowStart(const std::string&){return false;}
    virtual void espNowStop(){}
    virtual espchat::Snapshot espNowSnapshot()const{return {};}
    virtual bool espNowSend(const std::string&){return false;}
    // Check credentials and transfer safety again at the hardware boundary.
    // Do not store either passphrase in the model or the settings export.
    // Only the PIN check for this exact USB session can satisfy Passcode.
    // A separate USB password must still be checked after unlocking.
    virtual bool usbChoose(model::UsbMode, const std::string& = {}, bool = false) { return false; }
    virtual bool usbSetAccess(model::UsbAuth, const std::string&) { return false; }
    virtual bool usbConfigStart(){return false;}
    virtual void usbConfigStop(){}
    virtual usbconfig::Phase usbConfigTick(){return usbconfig::Phase::Idle;}
    virtual const usbconfig::Session* usbConfigData()const{return nullptr;}
    virtual bool usbConfigApply(){return false;}
    virtual void btSession(bool) {}
    virtual void btBackground() {btSession(false);}
    virtual bool btRetry(){return false;}
    virtual bt::Snapshot btSnapshot() const {return {};}
    virtual bt::Phase btPhase() const{return btSnapshot().phase;}
    virtual void btConnect(const std::string&) {}
    virtual void btConfirm(bool) {}
    virtual void btForget(const std::string&) {}
    virtual void btDisconnect() {}
    virtual bool btSend(const std::string&) {return false;}
    virtual std::vector<std::string> btFiles(){return {};}
    virtual bool btSendFile(const std::string&){return false;}
    virtual bool btSaveFile(){return false;}
    virtual void btDiscardFile(){}
    virtual bool heldKey(char) const {return false;}
    virtual void gameSound(uint8_t) {}
    virtual void gameMusic(uint8_t) {}
    enum class BasebandState : uint8_t {
        Idle, Downloading, Ready, Manifest, Clock, Network, Storage, Digest, Memory, Tethering
    };
    virtual BasebandState basebandState() const { return BasebandState::Idle; }
    virtual std::string basebandTarget() const { return {}; }
    virtual bool basebandDownload(bool = false) { return false; }
    virtual uint32_t modemAbilities(bool) const { return 0; }
    virtual tasks::Work taskWork(const char*,unsigned) { return {}; }
    virtual size_t feedBytes(){return 0;}
    virtual bool releaseFeed(){return false;}
    virtual bool basebandService(bool = false) { return false; }
    virtual bool retryModem(){return false;}
    virtual bool simService(modem::SimAction,const std::string& ={},const std::string& ={}){return false;}
    virtual games::HighScores highScores(unsigned game) {return game<3?scores_[game]:games::HighScores{};}
    virtual bool saveHighScores(unsigned game,const games::HighScores& scores) {
        if (game >= 3 || !scores.valid()) return false;
        scores_[game] = scores;
        return true;
    }
    virtual void resetSteps() {}
    virtual void sendFallAlert() {}

    virtual uint32_t openConversation(model::Kind kind, const std::string& address, const std::string& title) = 0;
    virtual bool sendMessage(uint32_t conv, const std::string& text) = 0;
    virtual void markRead(uint32_t conv) = 0;
    // In-memory threads can have gaps when opened from a specific notification.
    // Commit the displayed rows only, preserving earlier and later unread rows.
    virtual bool markVisible(model::Conversation& conv, uint32_t first, uint32_t last) {
        size_t begin = conv.messages.size(), end = begin;
        for (size_t i = 0; i < conv.messages.size(); ++i) {
            if (conv.messages[i].id == first) begin = i;
            if (conv.messages[i].id == last) end = i;
        }
        if (begin > end || end == conv.messages.size()) return false;
        unsigned seen = 0;
        for (size_t i = begin; i <= end; ++i) {
            auto& msg = conv.messages[i];
            if (msg.outgoing || msg.direct_read || !msg.sms_durable || msg.sms_unavailable ||
                msg.lxmf_preview || msg.lxmf_unavailable || msg.lxmf_more) continue;
            msg.direct_read = true;
            ++seen;
        }
        if (seen >= conv.unread) markRead(conv.id);
        else conv.unread -= seen;
        return seen != 0;
    }
    virtual bool smsUnreadTarget(uint32_t, uint32_t, int64_t) const { return false; }
    virtual void retrySmsHistory() {}
    enum class HistoryAction { Older, Newer, Latest, Retry, Full, Back, Close, Open };
    virtual bool messageHistory(uint32_t, HistoryAction, uint32_t = 0) { return false; }

    virtual void dial(const std::string& number) = 0;
    virtual void emergencyContactCall() = 0;
    virtual void emergencyCall(const std::string& number="112") = 0;
    virtual void answer() = 0;
    virtual void hangUp() = 0;
    virtual void dtmf(char digit) = 0;
    virtual void setMute(bool mute) = 0;
    virtual void setVolume(uint8_t step) = 0;
    virtual void setMasterVolume(uint8_t percent) = 0;
    virtual void markCallSeen(size_t index) = 0;

    virtual void startMemo(uint32_t conv) = 0;
    virtual void stopMemo(bool send) = 0;
    virtual void playMemo(uint32_t conv, uint32_t msg) = 0;

    virtual void acknowledgeWarning(uint32_t id) = 0;

    virtual void announce() = 0;
    virtual void syncPropagation() = 0;

    virtual void rrcConnect(const std::string& hub) = 0;
    virtual void rrcSaveHub(const std::string& hub, bool saved) = 0;
    virtual void rrcNickname(const std::string& nick) = 0;
    virtual void rrcDirectory() = 0;
    virtual void rrcJoin(const std::string& room, bool join) = 0;

    virtual void rrcOpenRoom(const std::string& room) = 0;
    virtual bool rrcLatest() = 0;
    virtual void rrcPage(bool older) = 0;
    virtual void rrcRead(const std::string& room, uint32_t line_id) = 0;

    virtual void rrcClearHistory(const std::string& room) = 0;
    virtual void rrcSend(const std::string& text) = 0;
    virtual uint32_t rrcCostMs(unsigned) {return 0;}
    virtual bool rrcAuthor(uint32_t id, std::function<void(std::string,std::string)> done) = 0;
    virtual bool rrcResolve(const std::string& hub,const std::string& nick,std::function<void(std::string)> done) = 0;
    // False leaves ownership with the caller. A submitted room message may
    // still be refused before it has a history record, but never retried here.
    virtual bool rrcQueuedText(const std::string& hub, const std::string& room, const std::string& text,
                               std::function<void()> refused = {}) = 0;

    virtual void wifiScan() = 0;

    virtual bool pageCache(const char*,std::string&,bool){return false;}
    virtual void logLine(unsigned,const std::string&){}
    virtual std::string logPage(unsigned,unsigned){return {};}
    virtual std::string utilityLoad(const std::string& key){return utility_data_[key];}
    virtual bool utilitySave(const std::string& key,const std::string& data){if(key=="stream"?!utility::validFavorites(data):data.size()>3900)return false;utility_data_[key]=data;return true;}
    virtual bool userList(const std::string&,unsigned,std::vector<utility::Entry>&){return false;}
    virtual bool userRead(const std::string&,uint32_t,unsigned,std::string&){return false;}
    virtual bool userWrite(const std::string&,const std::string&){return false;}
    virtual bool userArchive(const std::string&,std::vector<utility::ZipEntry>&){return false;}
    virtual bool userArchiveRead(const std::string&,const std::string&,std::string&){return false;}
    virtual bool userMkdir(const std::string&){return false;}
    virtual bool userPaste(const std::vector<std::string>&,const std::string&,bool){return false;}
    virtual bool userCopy(const std::string&,const std::string&){return false;}
    virtual bool userMove(const std::string&,const std::string&){return false;}
    virtual bool userDelete(const std::string&){return false;}
    virtual void navigation(bool){}
    virtual jacce::motion::Fix navigationFix(){return {};}
    virtual bool utilityJob(unsigned,const std::string&){return false;}
    virtual utility::Error utilityError(unsigned){return utility::Error::None;}
    virtual note::State noteState(){return {};}
    virtual void noteControl(int){}
    virtual utility::VoiceSpace voiceSpace(){return {};}
    virtual calls::Status callStatus(){return {};}
    virtual bool callPolicy(calls::Policy&,bool){return false;}
    virtual bool recordCall(uint32_t,bool){return false;}
    virtual bool callArchive(calls::Action,const std::vector<std::string>&){return false;}
    virtual calls::ModemDrive modemDrive(){return {};}
    virtual bool modemFiles(const std::string&,bool=false){return false;}
    virtual std::vector<calls::Item> callItems(){return {};}
    virtual bool modemNote(const std::string&,unsigned){return false;}
    virtual bool recordTo(const std::string& path,unsigned){return utilityJob(2,path);}
    virtual utility::Error voiceAvailability(){return utility::Error::None;}
    virtual utility::SaveLocation utilitySaveLocation(){return utility::SaveLocation::Flash;}
    virtual bool utilityWaitingNetwork(unsigned){return false;}
    virtual bool recording(){return false;}
    virtual void utilityStop(unsigned){}
    virtual int utilityStatus(unsigned){return 0;}
    virtual utility::StreamInfo streamInfo(){return {};}
    virtual utility::DataUsage mobileTraffic(){return {};}
    virtual bool resetMobileTrafficTrip(){return false;}
    virtual std::string utilityResult(unsigned){return {};}

    virtual void saveSettings(const model::Settings& s) = 0;
    virtual void saveContact(const model::Contact& c) = 0;

    enum class UsbShare : uint8_t { Off, Starting, Waiting, Sharing, Stopped, Failed };
    virtual UsbShare usbShareStatus() const { return UsbShare::Off; }
    virtual bool usbShare(uint8_t){return false;}
    virtual void restart() = 0;
    virtual void powerOff() = 0;

    virtual void alert(Alert a) = 0;
    virtual void alertRoom(const std::string&,const std::string&){alert(Alert::Rrc);}
    virtual bool silenceAlert(){return false;}
    virtual bool alertActive() const{return false;}
    virtual void previewAlert(const notify::Profile&,Alert){}
    notify::Profiles& notificationProfiles(){return notification_profiles_;}
    virtual bool saveNotifications(const notify::Profiles&){return true;}
    virtual std::vector<std::string> ringtoneFiles(){return {};}
    virtual bool firstUnlockSlow() const{return true;}
    virtual void setFrontlight(uint8_t level) = 0;
private:
    bool alarm_dirty_=false;
    uint8_t alarm_snooze_mask_=0;
    uint32_t alarm_tick_ms_=0,alarm_save_retry_=0,alarm_snooze_mono_[alarm::slots]{};
    std::map<std::string,std::string> utility_data_;
    notify::Profiles notification_profiles_;
    games::HighScores scores_[3]{};
    PasscodeResult auth_result_=PasscodeResult::Idle;
};

}
