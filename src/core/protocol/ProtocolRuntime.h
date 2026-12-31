#pragma once

#include "protocol/ProtocolBackend.h"
#include "protocol/DestinationStamp.h"
#include "protocol/RustAnnouncePolicy.h"
#include "protocol/RustClock.h"
#include "protocol/RustInterfacePump.h"
#include "protocol/RustKeyMap.h"
#include "protocol/RustLxmfEngine.h"
#include "runtime/ResourceBudget.h"
#include "protocol/RustRatchetStore.h"
#include "protocol/RustLinkManager.h"
#include "protocol/RustResourceEngine.h"
#include "protocol/PropagationNodes.h"
#include "protocol/RrcRuntimeEngine.h"
#include "protocol/RustVoiceEngine.h"
#include "voice/VoiceWorker.h"
#include "voice/MemoController.h"
#include "ratspeak_protocol.h"

class FlashStore;
class SDStore;
class IdentityManager;
class MessageStore;
class AnnounceManager;

class ProtocolRuntime : public ProtocolBackend, public RustPumpSink {
public:
    ~ProtocolRuntime() override;

    bool begin(FlashStore* flash, SDStore* sd, IdentityManager* idMgr, MessageStore* store,
               AnnounceManager* announceMgr, int32_t profile, uint32_t nodeHeapCaps);
    void end();

    void stopReceive();
    void pollReceive();

    bool stampBusy() const { return _enginesUp && (_lxmf.stampBusy() || _links.stampBusy()); }
    bool incomingPending() const { return _enginesUp && _lxmf.incoming().pendingRows() != 0; }
    bool receiveDrained() const { return _lxmf.incoming().drained() && _lxmf.drained() && _rrc.drained() && _voice.drained() && _memos.drained(); }

    void beginMaintenance(LoRaInterface& radio);
    void pollMaintenance();
    bool maintenanceDrained() const;
    bool maintenanceFailed() const;
    void replaceLoRaNetwork();

    RustInterfacePump& pump() { return _pump; }

    rs_handheld_rns_t* context() { return _ctx; }
    bool lifecycleReady() const { return _identityLoaded && _nodeOpen; }
    bool transportStats(rs_handheld_transport_stats_t& out) const;
    static const char* versionString() { return rs_handheld_rns_version(); }

    void setAnnounceManager(AnnounceManager* m) { _announceMgr = m; }

    void seedAnnounceAppData(const uint8_t* appData, size_t len);
    const uint8_t* localDestHash() const { return _destHash; }
    const RustInterfacePump::Counters& pumpCounters() const { return _pump.counters(); }

    const char* backendName() const override { return "rust"; }

    void loop() override;
    bool pollRadioBeforeBlockingWork() override;

    bool persistData() override;

    bool readIdentityDisplay(uint32_t& cursor, IdentityDisplay& out) const override {
        if (cursor == _displayRevision) return false;
        out = {_identityHashStr.c_str(), _identityLoaded ? _identityHashHex.c_str() : "",
               _destHashHex.c_str(), _publicKeyHex.c_str()};
        cursor = _displayRevision;
        return true;
    }
    String identityHash() const override { return _identityHashStr; }
    String identityHashHex() const override { return _identityLoaded ? _identityHashHex : String(); }
    String destinationHashHex() const override { return _destHashHex; }
    String destinationHashStr() const override { return _destHashStr; }

    bool isTransportActive() const override { return _nodeOpen; }
    size_t pathCount() const override;
    size_t linkCount() const override;

    AnnounceResult announce(const uint8_t* appData, size_t len) override;
    unsigned long lastAnnounceTime() const override { return _lastAnnounceMs; }
    uint32_t announceFilterCount() const override;
    void configureVoice(const handheld::voice::Settings&) override;
    handheld::voice::Status voiceStatus() const override { return _voice.status(); }
    handheld::voice::Code voiceCommand(const handheld::voice::Command&) override { return handheld::voice::Code::Off; }
    bool voiceDrained() const override { return _voice.drained() && _memos.drained(); }
    void voiceStop() override { _voice.stop(); _memos.stop(); }
    handheld::memo::Status memoStatus() const override { return _memos.status(); }
    handheld::memo::Code memoCommand(const handheld::memo::Command&) override;
    void configurePropagation(const handheld::propagation::Settings&) override;
    size_t propagationNodes(handheld::propagation::NodeView*, size_t) const override;
    handheld::propagation::SyncView propagationStatus() const override;
    bool propagationSync() override;
    bool rrcAllowsOfflineWait(uint32_t ms) const { return _rrc.allowsOfflineWait(ms); }
    void setRrcRetryFloor(uint32_t ms) { _rrc.setRetryFloor(ms); }
    handheld::rrc::Status rrcStatus() const override { return _rrc.status(); }
    void rrcStopAdmissions() override { _rrc.stop(); }
    bool rrcDrained() const override { return _rrc.drained(); }
    size_t rrcHubs(handheld::rrc::HubView* out, size_t capacity) const override { return _rrc.hubs(out, capacity); }
    size_t rrcRooms(handheld::rrc::RoomView* out, size_t capacity) const override { return _rrc.rooms(out, capacity); }
    uint32_t rrcReplyRevision() const override { return _rrc.replyRevision(); }
    size_t rrcReplies(uint32_t after, handheld::rrc::ReplyView* out, size_t capacity) const override {
        return _rrc.replies(after, out, capacity);
    }
    size_t rrcChannels(handheld::rrc::RoomView* out, size_t capacity, size_t offset = 0) const override { return _rrc.channels(out, capacity, offset); }
    size_t rrcPeople(const char* room, handheld::rrc::PersonView* out, size_t capacity) const override { return _rrc.people(room, out, capacity); }
    size_t rrcDirectory(handheld::rrc::DirectoryView* out, size_t capacity, size_t offset = 0) const override { return _rrc.directory(out, capacity, offset); }
    handheld::rrc::Code rrcCommand(const handheld::rrc::Command& command, const uint8_t* text, size_t length) override { return _rrc.command(command, text, length); }
    bool rrcContext(const uint8_t hub[16], const char* room, const uint8_t* participant, handheld::storage::rrc::Context& out) const override { return _rrc.context(hub, room, participant, out); }

    handheld::outgoing::Submission lxmfSubmit(const uint8_t dest[16],
        const uint8_t* title, size_t titleLength, const uint8_t* content,
        size_t contentLength, bool preferLink = false) override;
    handheld::outgoing::Poll lxmfPoll(handheld::outgoing::Ticket,
        handheld::outgoing::InitialResult&) const override;
    bool lxmfAcknowledge(handheld::outgoing::Ticket) override;
    bool lxmfCancel(handheld::outgoing::Ticket) override;
    bool lxmfStatus(const handheld::storage::RecordKey&,
        handheld::outgoing::StatusView&) const override;
    uint32_t lxmfStatusRevision() const override;
    void lxmfStopAdmissions() override;
    bool lxmfDrained() const override;
    handheld::storage::Error lxmfDrainError() const override;
    bool lxmfBeginRecordDelete(const handheld::storage::RecordKey&) override;
    void lxmfFinishRecordDelete(const handheld::storage::RecordKey&,const handheld::storage::Result&) override;
    bool lxmfBeginPeerDelete(const uint8_t peer[16]) override;
    void lxmfFinishPeerDelete(const uint8_t peer[16], const handheld::storage::Result&) override;
    int lxmfQueuedCount() const override { return _enginesUp ? _lxmf.queuedCount() : 0; }
    void setMessageCallback(LXMFManager::MessageCallback cb) override { _onMessage = cb; }
    void setStatusCallback(LXMFManager::StatusCallback cb) override { _statusCb = cb; }

    String publicKeyHex() const override { return _publicKeyHex; }

    bool protocolReady() const override { return _enginesUp; }

    uint8_t activeResourceTransfers() const override {
        return _enginesUp ? _resources.activeTransfers() : 0;
    }
    const char* deliveryBackendDetail() const override {
        return _enginesUp ? "opportunistic+link+resource"
                          : (lifecycleReady() ? "transport-only" : "not started");
    }

    void onAnnounceEvent(const rs_handheld_announce_event_t& ev, uint8_t ifaceId) override;
    void onPropagationAnnounce(const rs_handheld_announce_event_t&, uint8_t) override;
    void onVoiceAnnounce(const rs_handheld_announce_event_t&, uint8_t) override;
    void onRrcAnnounce(const rs_handheld_announce_event_t&, uint8_t) override;
    void onLocalFrame(const rs_handheld_local_frame_t& f, uint8_t ifaceId) override;
    void onOwnPathRequest(uint8_t ifaceId, const uint8_t tag[16], size_t tagLen) override;
    void onEndpointPathRequest(uint8_t ifaceId, const uint8_t tag[16], size_t tagLen, uint32_t endpoint) override;

private:
    bool loadOrCreateIdentity(IdentityManager* idMgr);
    bool openTransport(int32_t profile, uint32_t nodeHeapCaps);
    void seedDedup(MessageStore* store);
    bool startEngines(FlashStore* flash, SDStore* sd, MessageStore* store,
                      AnnounceManager* announceMgr);

    AnnounceResult buildAnnouncePacket(const uint8_t* appData, size_t len, uint8_t context,
                                      uint8_t* raw, size_t capacity, size_t& rawLen);
    AnnounceResult emitAnnounce(const uint8_t* appData, size_t len, uint8_t targets = UINT8_MAX);
    void pollDestinationStamp();
    void pollPathResponses();
    void promotePathResponse(uint8_t ifaceId, uint64_t now);
    void pollPropagation();

    void restorePropagationNodes();
    bool flushPropagationNodes(bool force);

    void restoreRrcHubs();
    bool flushRrcHubs(bool force);

    rs_handheld_rns_t* _ctx = nullptr;
    uint8_t* _nodeBuf = nullptr;
    size_t _nodeBufLen = 0;
    int32_t _profile = RS_HANDHELD_PROFILE_SMALL;
    uint32_t _displayRevision = 1;
    bool _identityLoaded = false;
    bool _nodeOpen = false;
    bool _enginesUp = false;
    enum AnnounceTiming : uint8_t { NormalPending = 2 };
    uint8_t _announceTiming = 0;
    handheld::announce::DestinationStamp _stamp;
    handheld::announce::StampFollowUp _stampFollowUp;
    uint64_t _stampSaveAt = 0;
    LoRaInterface* _maintenanceRadio = nullptr;

    uint8_t _identityHash[16] = {};
    uint8_t _destHash[16] = {};
    uint8_t _publicKey[64] = {};
    String _identityHashStr = "unknown";
    String _identityHashHex;
    String _destHashHex = "unknown";
    String _destHashStr = "unknown";
    String _publicKeyHex;
    unsigned long _lastAnnounceMs = 0;

    static constexpr uint32_t PATH_REQUEST_GRACE_MS = 400;
    static constexpr uint32_t PATH_RESPONSE_INTERVAL_MS = 5000;
    static constexpr uint32_t PATH_RESPONSE_MAX_AGE_MS = 30000;
    static constexpr uint32_t PATH_RESPONSE_RETRY_MS = 50;
    static constexpr size_t PATH_RESPONSE_INTERFACES = RustInterfacePump::WIFI_AP_IFACE_ID + 1;
    struct PathResponse {
        uint8_t raw[500] = {};
        handheld::TxLease lease;
        uint64_t bornMs = 0;
        uint64_t readyMs = 0;
        uint64_t packetBornMs = 0;
        uint64_t lastSentMs = 0;
        uint32_t generation = 0;
        uint16_t rawLen = 0;
        uint8_t tag[16] = {};
        uint8_t tagLen = 0;
        uint8_t endpoint = 0;
        bool pending = false;
        bool hasLastSent = false;
        bool replay = false;

        uint64_t followupBornMs = 0;
        uint8_t followupTag[16] = {};
        uint8_t followupTagLen = 0;
        uint8_t followupEndpoint = 0;
    } _pathResponses[PATH_RESPONSE_INTERFACES];
    static_assert(sizeof(_pathResponses) <= handheld::ResourceBudget::PathResponses,
                  "Review per-interface path-response retention budget");
    uint32_t _normalAnnouncePendingUntil = 0;
    size_t _normalAnnouncePendingLen = 0;

    static constexpr size_t APP_DATA_MAX = 256;
    uint8_t _lastAppData[APP_DATA_MAX] = {};
    size_t _lastAppDataLen = 0;

    RustClock _clock;
    RustInterfacePump _pump;
    RustKeyMap _keymap;
    RustRatchetStore _ratchets;
    RustLinkManager _links;
    RustResourceEngine _resources;
    RustLxmfEngine _lxmf;
    handheld::rrc::RuntimeEngine _rrc;
    handheld::rrc::Resume _rrcResume;
    RustVoiceEngine _voice;
    handheld::voice::VoiceWorker _voiceAudio;
    handheld::memo::Controller _memos;
    uint8_t _voiceHash[16]{};
    uint64_t _nextVoiceAnnounce=0;
    bool _voiceEnabled=false;
    handheld::propagation::Nodes _propagationNodes;
    uint64_t _nextPropagationPoll = 0;
    FlashStore* _propagationFlash = nullptr;
    uint32_t _propagationSaved = 0;
    uint64_t _propagationSaveAt = 0;
    static constexpr const char* PATH_PROPAGATION_NODES = "/transport/prop_nodes.bin";
    uint32_t _rrcHubsSaved = 0;
    uint64_t _rrcHubsSaveAt = 0;
    static constexpr const char* PATH_RRC_HUBS = "/transport/rrc_hubs.bin";
    static_assert(sizeof(handheld::propagation::Nodes) <= handheld::ResourceBudget::PropagationNodes,
                  "Review propagation candidate retention");
    AnnounceManager* _announceMgr = nullptr;
    LXMFManager::MessageCallback _onMessage;
    LXMFManager::StatusCallback _statusCb;
};
