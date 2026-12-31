#pragma once
#include "ui/UtilityJobs.h"
#include "power/EnergyPolicy.h"

#include <map>
#include <memory>
#include <set>
#include <string>

#include "Backend.h"
#include "ui/WifiSignal.h"
#include "SessionPasscode.h"
#include "usbnet/Volumes.h"
#include <atomic>
#include "net/DataPolicy.h"
#include "net/LinkPolicy.h"
#include "net/TrafficMonth.h"
#include "app/RrcBridge.h"
#include "app/CallVolume.h"
#include "app/PhoneJournal.h"
#include "app/SmsIndex.h"
#include "modem/ModemEvents.h"
#include "modem/SimServices.h"
#include "app/RrcProvision.h"
#include "voice/MemoUi.h"

namespace jacce::fw {

class FirmwareBackend final : public ui::Backend {
public:
    void load(model::Model& m) override;
    void poll(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out) override;
    int64_t now() override;
    bool setClock(int64_t epoch) override;

    ui::PasscodeState passcodeState() const override { return passcode_state_.load(); }
    bool enrollPasscode(const std::string& pin) override;
    bool changePasscode(const std::string& current, const std::string& next) override;
    uint32_t passcodeWaitMs() const override;
    bool unlock(const std::string& pin) override;
    bool requestPasscode(ui::PasscodeAction action,const std::string& current,const std::string& next={}) override;
    ui::PasscodeResult takePasscodeResult() override;
    bool finalizeBackup();
    ui::BackupResult requestBackup(bool restore,const std::string& current,
                                   const std::string& archivePin) override;
    ui::BackupResult backupResult() const override;
    void cancelBackupRead() override;
    void locked() override;
    void btSession(bool) override;
    void btBackground() override;
    bool btRetry() override;
    bt::Snapshot btSnapshot() const override;
    bt::Phase btPhase() const override;
    void btConnect(const std::string&) override;
    void btConfirm(bool) override;
    void btForget(const std::string&) override;
    void btDisconnect() override;
    bool btSend(const std::string&) override;
    std::vector<std::string> btFiles() override;
    bool btSendFile(const std::string&) override;
    bool btSaveFile() override;
    void btDiscardFile() override;
    bool heldKey(char) const override;
    void gameSound(uint8_t) override;
    void gameMusic(uint8_t) override;
    bool simService(modem::SimAction,const std::string&,const std::string&) override;
    bool retryModem() override;
    games::HighScores highScores(unsigned) override;
    bool saveHighScores(unsigned,const games::HighScores&) override;
    void resetSteps() override;
    void sendFallAlert() override;
    void setLightingAwake(bool awake) override;
    const ui::wallpaper::Pixels* lockWallpaper() const override { return wallpaper_.get(); }
    bool importLockWallpaper() override;
    void clearLockWallpaper() override { wallpaper_.reset(); }

    uint32_t openConversation(model::Kind kind, const std::string& address, const std::string& title) override;
    bool sendMessage(uint32_t conv, const std::string& text) override;
    void markRead(uint32_t conv) override;
    bool markVisible(model::Conversation& conv, uint32_t first, uint32_t last) override;
    bool smsUnreadTarget(uint32_t conv, uint32_t id, int64_t time) const override;
    void retrySmsHistory() override;
    bool messageHistory(uint32_t conv, HistoryAction action, uint32_t msg = 0) override;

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

    void saveSettings(const model::Settings& s) override;
    void saveContact(const model::Contact& c) override;

    bool espNowStart(const std::string&) override;
    void espNowStop() override;
    espchat::Snapshot espNowSnapshot()const override;
    bool espNowSend(const std::string&) override;
    ui::usbconfig::Session usb_config_;
    bool rrc_name_migrate_=false;
    uint32_t rrc_name_at_=0;std::string rrc_name_tried_,rrc_name_source_;uint8_t rrc_name_attempts_=0,rrc_name_limit_=0;
    RrcProvision rrc_provision_;
    bool usbChoose(model::UsbMode mode,const std::string& password={},bool justUnlocked=false) override;
    bool serialReady() const;
    void closeSerial();
    drives::RecentUnlock usb_unlock_;
    uint32_t usb_sample_at_=0;
    bool usbSetAccess(model::UsbAuth method,const std::string& password) override;
    uint32_t usb_attempt_at_=0;
    drives::HostConnection usb_host_;
    bool usbConfigStart() override;
    void usbConfigStop() override;
    ui::usbconfig::Phase usbConfigTick() override;
    const ui::usbconfig::Session* usbConfigData()const override{return &usb_config_;}
    bool usbConfigApply() override;
    void rrcConnect(const std::string& hub) override;
    void rrcSaveHub(const std::string& hub, bool saved) override;
    void rrcNickname(const std::string& nick) override;
    void rrcDirectory() override;
    void rrcJoin(const std::string& room, bool join) override;
    void rrcOpenRoom(const std::string& room) override;
    bool rrcLatest() override;
    void rrcPage(bool older) override;
    void rrcRead(const std::string& room, uint32_t line_id) override;
    void rrcClearHistory(const std::string& room) override;
    void rrcSend(const std::string& text) override;
    uint32_t rrcCostMs(unsigned) override;
    bool rrcAuthor(uint32_t id, std::function<void(std::string,std::string)> done) override;
    bool rrcResolve(const std::string& hub,const std::string& nick,std::function<void(std::string)> done) override;
    bool rrcQueuedText(const std::string& hub, const std::string& room, const std::string& text,
                       std::function<void()> refused) override;

    void wifiScan() override;
    BasebandState basebandState() const override;
    std::string basebandTarget() const override;
    bool basebandDownload(bool local=false) override;
    uint32_t modemAbilities(bool) const override;
    ui::tasks::Work taskWork(const char*,unsigned) override;
    size_t feedBytes() override;
    bool releaseFeed() override;
    bool basebandService(bool staged = false) override;
    UsbShare usbShareStatus() const override;
    bool usbShare(uint8_t mode) override;
    void restart() override;
    void powerOff() override;
    void alert(ui::Alert a) override;
    void alertRoom(const std::string&,const std::string&) override;
    bool silenceAlert() override;
    bool alertActive() const override;
    std::string radioLogo() override;
    bool saveRadioLogo(const std::string&) override;
    bool ircCycle(unsigned,const std::string&) override;
    bool ircReconnect(unsigned) override;
    irc::StartError ircStartError() const override { return irc_error_; }
    bool ircText(const std::string&,unsigned,std::string&) override;
    bool ircSettings(unsigned slot,std::string& data,bool save) override;
    bool ircStart(const irc::Config&) override;
    void ircStop(unsigned = jacce::irc::networks) override;
    bool ircRead(irc::Event&) override;
    bool ircSend(unsigned, const std::string&) override;
    bool sshStart(ssh::Config&) override;
    void sshStop() override;
    void sshRelease() override;
    bool sshSend(const std::string&) override;
    ssh::Snapshot sshSnapshot() override;
    void loadAlarms() override;
    bool persistAlarms(const alarm::Book&) override;
    void alarmAudio(bool) override;
    void previewAlert(const notify::Profile&,ui::Alert) override;
    bool pageCache(const char*,std::string&,bool) override;
    void logLine(unsigned,const std::string&) override;
    std::string logPage(unsigned,unsigned) override;
    std::string utilityLoad(const std::string&) override;
    bool utilitySave(const std::string&,const std::string&) override;
    bool userList(const std::string&,unsigned,std::vector<utility::Entry>&) override;
    bool userRead(const std::string&,uint32_t,unsigned,std::string&) override;
    bool userWrite(const std::string&,const std::string&) override;
    bool userArchive(const std::string&,std::vector<utility::ZipEntry>&) override;
    bool userArchiveRead(const std::string&,const std::string&,std::string&) override;
    bool userMkdir(const std::string&) override;
    bool userPaste(const std::vector<std::string>&,const std::string&,bool) override;
    bool userCopy(const std::string&,const std::string&) override;
    bool userMove(const std::string&,const std::string&) override;
    bool userDelete(const std::string&) override;
    void navigation(bool) override;
    jacce::motion::Fix navigationFix() override;
    bool utilityJob(unsigned,const std::string&) override;
    utility::Error utilityError(unsigned) override;
    note::State noteState() override;
    void noteControl(int seconds) override;
    utility::VoiceSpace voiceSpace() override;
    bool recordTo(const std::string&,unsigned) override;
    calls::Status callStatus() override;
    bool callPolicy(calls::Policy&,bool) override;
    bool recordCall(uint32_t,bool) override;
    bool callArchive(calls::Action,const std::vector<std::string>&) override;
    calls::ModemDrive modemDrive() override;
    bool modemFiles(const std::string&,bool=false) override;
    std::vector<calls::Item> callItems() override;
    bool modemNote(const std::string&,unsigned) override;
    calls::Policy recording_policy_;
    bool recording_loaded_=false;
    bool call_note_=false,call_held_=false;
    unsigned voice_dest_=0;
    utility::Error voiceAvailability() override;
    utility::SaveLocation utilitySaveLocation() override;
    bool utilityWaitingNetwork(unsigned) override;
    bool recording() override;
    void utilityStop(unsigned) override;
    int utilityStatus(unsigned) override;
    utility::StreamInfo streamInfo() override;
    utility::DataUsage mobileTraffic() override;
    bool resetMobileTrafficTrip() override;
    std::string utilityResult(unsigned) override;
    bool saveNotifications(const notify::Profiles&) override;
    std::vector<std::string> ringtoneFiles() override;
    bool firstUnlockSlow() const override {return !warm_unlock_.load();}
    void setFrontlight(uint8_t level) override;

    void consoleData(bool up);

private:
    bool backupAvailable(bool reading=false) const;
    void pollFieldCheck(model::Model&,uint32_t);
    void pollBackup();
    enum class BackupRead : uint8_t { Idle, Deriving, Cancelled, Reading };
    BackupRead backup_read_=BackupRead::Idle;
    uint32_t backup_read_at_=0;

    struct PasscodeRecord {
        uint8_t magic[4] = {'B','P','C',1};
        uint8_t salt[16]{};
        uint8_t hash[32]{};
        uint32_t attempts = 0;
    } passcode_record_;
    std::atomic<ui::PasscodeState> passcode_state_{ui::PasscodeState::Unavailable};
    std::atomic<uint32_t> passcode_attempt_at_{0}, passcode_attempt_count_{0};
    std::atomic<ui::PasscodeResult> auth_result_{ui::PasscodeResult::Idle};
    security::SessionPasscode session_passcode_;
    std::atomic<bool> warm_unlock_{false};
    uint32_t bt_incoming_=0;
    bool alarm_owns_=false,alarm_file_=false,alarm_fallback_=false,alarm_haptic_=false;
    uint32_t alarm_retry_=0,alarm_vib_at_=0,alarm_file_started_=0;
    bool alert_active_=false,ringing_=false,ring_silenced_=false;
    bool alert_audio_=false,alert_vibration_=false;
    uint32_t alert_since_=0,vib_at_=0,alert_duration_=0,ring_started_=0;
    unsigned vib_index_=0;
    notify::Profile active_profile_;
    notify::Vibration vibration_;
    ui::Alert active_alert_=ui::Alert::Lxmf;
    void startAlert(const notify::Profile&,ui::Alert,bool repeat=false);
    void pollAlert(uint32_t);
    net::TrafficMonth trafficMonth_;
    utility::DataUsage usage_{};bool usageDirty_=false;uint32_t usageSavedAt_=0;
    void updateUsage(uint32_t,bool force=false);
    bool saveUsage();
    bool checkpointForBackup(bool finalPass=false);
    void restoreCheckpoint();
    void refreshCheckpoint();
    bool keepCheckpoint_=false, checkpointFailed_=false;
    uint32_t checkpointAt_=0;
    uint8_t checkpointDigest_[32]{};
    model::LockPreview previewAfterUnlock_=model::LockPreview::Hidden;
    void stopAlert(bool silenceRing);
    void loadNotifications();
    void cachePasscode(const std::string& pin);
    void loadPasscode();
    bool writePasscode(const PasscodeRecord& record);
    bool replacePasscode(const std::string& pin);
    std::string fall_sms_number_,fall_sms_text_;
    uint32_t fall_sms_at_=0, fall_sms_client_=0;
    uint32_t usb_cable_check_=0;
    UsbShare usb_previous_=UsbShare::Off;
    void pollFallSms(model::Model& m,uint32_t now_ms,std::vector<ui::Change>& out);
    std::string emergency_number_;
    void startEmergency(const std::string& number,bool service);
    bool emergency_service_ = false;
    bool emergency_pending_ = false, emergency_queued_ = false;
    uint32_t emergency_requested_at_ = 0;
    bool emergency_window_ = false;
    void pollEmergency(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out);
    bool desiredModem(const model::Settings& s) const;
    model::Conversation* find(uint32_t conv);
    model::Conversation& lxmfConversation(const std::string& hex, const std::string& title);
    void pollMesh(model::Model& m, std::vector<ui::Change>& out);
    void pollConversationList(model::Model& m, std::vector<ui::Change>& out);
    void pollHistory(std::vector<ui::Change>& out);
    void pollPhone(model::Model& m, std::vector<ui::Change>& out);
    bool toolAllowed(bool recover=false) const;
    void pollTool(model::Model& m,uint32_t now,std::vector<ui::Change>& out);
    void finishTool(model::Status& st,bool ok,std::string result);
    modem::SimAction active_tool_=modem::SimAction::Info;
    bool tool_posted_=false;
    std::string tool_code_,tool_next_;
    void pollBattery(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out);
    void pollGnss(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out);
    power::EnergyPolicy applyEnergyPolicy(model::Model& m, uint32_t now_ms);
    void logPower(const model::Model& m, uint32_t now_ms, bool attached, bool standby);
    uint32_t gnss_at_ = 0,sim_req_at_=0,ussd_req_at_=0;
    void pollMemo(model::Model& m, std::vector<ui::Change>& out);
    ssh::Config ssh_pending_;
    irc::StartError irc_error_=irc::StartError::None;
    irc::Config irc_pending_;
    uint32_t irc_requested_=0;
    bool irc_waiting_=false;
    unsigned irc_failed_=0,irc_open_=0;
    model::Uplink irc_route_=model::Uplink::None;
    bool ssh_waiting_=false;
    ssh::Phase ssh_pending_result_=ssh::Phase::Idle;
    uint32_t ssh_requested_=0;
    model::Uplink ssh_route_=model::Uplink::None;
    struct RequestState {
        std::string pending;
        uint32_t requested=0;
        utility::Error error=utility::Error::None;
        model::Uplink route=model::Uplink::None;
    } requests_[utility::jobCount];
    bool networkPending()const;
    void stopMedia();
    utility::SaveLocation utility_location_=utility::SaveLocation::Flash;
    void pollUtilityNetwork(model::Uplink,uint32_t);
    void pollData(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out, power::EnergyPolicy policy);
    void loadSettings(model::Model& m);
    bool readSettings(model::Settings& st,bool boot);
    void loadPhoneHistory();
    using SmsIndex = sms::Index<phonejournal::Locator>;
    SmsIndex sms_index_;
    struct SmsView {
        uint32_t conv = 0, anchor = 0;
        SmsIndex::Position position = SmsIndex::Position::Open;
        SmsIndex::Page page;
        std::vector<model::Message> rows;
        bool pending = false;
    } sms_view_;
    std::vector<model::Message> sms_volatile_;
    std::vector<uint64_t> sms_arrivals_;
    phonejournal::ScanCursor sms_scan_;
    uint8_t sms_source_ = 0;
    bool sms_dirty_ = false, sms_sd_ = false;
    uint32_t sms_read_error_at_ = 0;
    void pollSmsHistory(std::vector<ui::Change>& out);
    void indexSms(const JsonDocument&, phonejournal::Locator, bool outgoing);
    bool readSms(const SmsIndex::Record&, model::Message&);
    void queueSmsPage(model::Conversation&, SmsIndex::Position, uint32_t anchor = 0);
    bool smsHistory(model::Conversation&, HistoryAction, uint32_t msg);
    void receiveSms(const modem::ModemEvent&, std::vector<ui::Change>&);
    void trackSms(model::Conversation&, model::Message, phonejournal::Locator = {});
    void persistSms(model::Conversation&, model::Message&);
    void persistCall(const model::CallLogEntry&);
    void loadPhoneContacts();
    bool memoOffers(handheld::memo::Ui::Choice c) const;
    model::Conversation& smsConversation(const std::string& number, bool sender_id = false);

    std::unique_ptr<ui::wallpaper::Pixels> wallpaper_;
    model::Model* model_ = nullptr;
    bool lighting_awake_ = false;
    uint32_t next_conv_id_ = 1;
    uint32_t next_msg_id_ = 1;

    uint32_t open_conv_ = 0;
    model::Message latest_preview_;
    uint32_t history_status_revision_ = UINT32_MAX;
    uint32_t list_scan_revision_ = UINT32_MAX, list_scan_total_ = 0;
    bool list_scanning_ = false, seek_unread_ = false;
    uint32_t read_pending_ = 0;
    uint32_t list_revision_ = UINT32_MAX, history_revision_ = UINT32_MAX, node_revision_ = UINT32_MAX;
    uint32_t incoming_revision_ = UINT32_MAX;
    uint32_t paths_ = UINT32_MAX;
    bool lora_ = false, sd_ = false;

    int64_t clock_offset_s_ = 0;
    bool clock_set_ = false;
    struct PendingSms { uint32_t client_id, conv, msg; };
    std::vector<PendingSms> pending_sms_;
    // Admission precedes the LXMF storage acknowledgement. Restart has
    // priority over queued sends, so wait for all their completions.
    uint16_t pending_lxmf_=0;
    uint32_t next_sms_client_ = 1;
    bool call_incoming_ = false;
    CallVolume call_volume_;
    bool normalCallVolume() const;
    bool syncCallVolume();
    bool quiet_incoming_ = false;
    std::string quiet_number_;
    uint32_t emergency_at_ = 0;
    bool rejecting_ = false;

    enum class MemoGoal : uint8_t { None, Record, Send, Discard, ConfirmDiscard };
    handheld::memo::Ui memo_ui_;
    MemoGoal memo_goal_ = MemoGoal::None;
    uint32_t memo_conv_ = 0;
    bool memo_begun_ = false;
    bool battery_read_ = false;
    bool charger_present_ = true, on_usb_ = true, usb_resample_ = true;
    uint32_t battery_failures_ = 0;
    bool applied_modem_power_ = true;
    uint32_t next_contact_id_ = 1;

    std::string nameFor(const std::string& hex);
    std::map<std::string, std::string> peer_names_;
    std::set<std::string> names_asked_;
    bool names_changed_ = false;
    std::string ntp_server_;
    model::Uplink ntp_link_=model::Uplink::None;
    uint32_t ntp_retry_=0;
    bool ntp_started_ = false;
    uint32_t battery_at_ = 0;

    net::DataPolicy data_;
    net::HubFailover hub_failover_;
    uint16_t sync_min_ = 0;
    uint8_t sync_status_ = 0;
    ui::wifiSignal::Filter wifi_signal_;
    size_t wifi_nets_ = SIZE_MAX;
    bool wifi_nets_dirty_ = true;
    RrcBridge rrc_;
};

}
