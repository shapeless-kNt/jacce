#pragma once
#include "voice/VoiceTypes.h"
#include "voice/MemoTypes.h"

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>
#include "reticulum/LXMFManager.h"
#include "protocol/OutgoingContract.h"
#include "config/PropagationSettings.h"
#include "protocol/RrcTypes.h"
#include "storage/RrcRecord.h"

class ProtocolBackend {
public:
    enum class AnnounceResult : uint8_t { Sent, Deferred, Failed };

    virtual ~ProtocolBackend() = default;

    virtual const char* backendName() const = 0;

    virtual void loop() = 0;

    virtual bool pollRadioBeforeBlockingWork() { return true; }
    virtual bool persistData() = 0;

    // Owner task only. The pointers refer to already formatted public
    // fields. Copy them immediately, before the next backend operation.
    struct IdentityDisplay {
        const char *label, *hex, *destination, *publicKey;
    };
    virtual bool readIdentityDisplay(uint32_t& cursor, IdentityDisplay& out) const = 0;
    virtual String identityHash() const = 0;
    virtual String identityHashHex() const = 0;
    virtual String destinationHashHex() const = 0;
    virtual String destinationHashStr() const = 0;

    virtual bool isTransportActive() const = 0;
    virtual size_t pathCount() const = 0;
    virtual size_t linkCount() const = 0;

    virtual AnnounceResult announce(const uint8_t* appData, size_t len) = 0;
    virtual unsigned long lastAnnounceTime() const = 0;
    virtual uint32_t announceFilterCount() const = 0;

    virtual void configureVoice(const handheld::voice::Settings&) {}
    virtual handheld::voice::Status voiceStatus() const { return {}; }
    virtual handheld::voice::Code voiceCommand(const handheld::voice::Command&) { return handheld::voice::Code::Off; }
    virtual bool voiceDrained() const { return true; }
    virtual void voiceStop() {}
    virtual handheld::memo::Status memoStatus() const { return {}; }
    virtual handheld::memo::Code memoCommand(const handheld::memo::Command&) { return handheld::memo::Code::Invalid; }
    virtual void configurePropagation(const handheld::propagation::Settings&) {}
    virtual size_t propagationNodes(handheld::propagation::NodeView*, size_t) const { return 0; }
    virtual handheld::propagation::SyncView propagationStatus() const { return {}; }
    virtual bool propagationSync() { return false; }

    virtual handheld::rrc::Status rrcStatus() const { return {}; }
    virtual void rrcStopAdmissions() {}
    virtual bool rrcDrained() const { return true; }
    virtual size_t rrcHubs(handheld::rrc::HubView*, size_t) const { return 0; }
    virtual size_t rrcRooms(handheld::rrc::RoomView*, size_t) const { return 0; }
    virtual uint32_t rrcReplyRevision() const { return 0; }
    virtual size_t rrcReplies(uint32_t, handheld::rrc::ReplyView*, size_t) const { return 0; }
    virtual size_t rrcChannels(handheld::rrc::RoomView*, size_t, size_t = 0) const { return 0; }
    virtual size_t rrcPeople(const char*, handheld::rrc::PersonView*, size_t) const { return 0; }
    virtual size_t rrcDirectory(handheld::rrc::DirectoryView*, size_t, size_t = 0) const { return 0; }
    virtual handheld::rrc::Code rrcCommand(const handheld::rrc::Command&, const uint8_t*, size_t) { return handheld::rrc::Code::Offline; }
    virtual bool rrcContext(const uint8_t[16], const char*, const uint8_t*, handheld::storage::rrc::Context&) const { return false; }

    virtual handheld::outgoing::Submission lxmfSubmit(const uint8_t dest[16],
        const uint8_t* title, size_t titleLength, const uint8_t* content,
        size_t contentLength, bool preferLink = false) = 0;
    virtual handheld::outgoing::Poll lxmfPoll(handheld::outgoing::Ticket,
        handheld::outgoing::InitialResult&) const = 0;
    virtual bool lxmfAcknowledge(handheld::outgoing::Ticket) = 0;
    virtual bool lxmfCancel(handheld::outgoing::Ticket) = 0;
    virtual bool lxmfStatus(const handheld::storage::RecordKey&,
        handheld::outgoing::StatusView&) const = 0;
    virtual uint32_t lxmfStatusRevision() const = 0;
    virtual void lxmfStopAdmissions() = 0;
    virtual bool lxmfDrained() const = 0;
    virtual handheld::storage::Error lxmfDrainError() const = 0;
    virtual bool lxmfBeginRecordDelete(const handheld::storage::RecordKey&) {return false;}
    virtual void lxmfFinishRecordDelete(const handheld::storage::RecordKey&,const handheld::storage::Result&) {}
    virtual bool lxmfBeginPeerDelete(const uint8_t peer[16]) = 0;
    virtual void lxmfFinishPeerDelete(const uint8_t peer[16],
        const handheld::storage::Result&) = 0;
    virtual int lxmfQueuedCount() const = 0;
    virtual void setMessageCallback(LXMFManager::MessageCallback cb) = 0;
    virtual void setStatusCallback(LXMFManager::StatusCallback cb) = 0;

    virtual String publicKeyHex() const = 0;

    virtual bool protocolReady() const = 0;

    virtual uint8_t activeResourceTransfers() const = 0;
    virtual const char* deliveryBackendDetail() const = 0;
};
