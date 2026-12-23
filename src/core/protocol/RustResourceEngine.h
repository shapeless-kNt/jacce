#pragma once

#include <stdint.h>
#include <functional>
#include "ratspeak_protocol.h"
#include "protocol/OutgoingContract.h"
#include "transport/TxLease.h"
#include "runtime/ResourceBudget.h"

class RustClock;
class RustInterfacePump;
class RustLxmfEngine;
class RustLinkManager;

class RustResourceEngine {
public:
    struct Deps {
        rs_handheld_rns_t* ctx = nullptr;
        RustClock* clock = nullptr;
        RustInterfacePump* pump = nullptr;
        RustLxmfEngine* lxmf = nullptr;
        RustLinkManager* links = nullptr;
    };
    using Outcome = handheld::outgoing::ResourceOutcome;

    using OutcomeCb = std::function<void(handheld::outgoing::Ticket, Outcome)>;

    void begin(const Deps& deps) { _d = deps; }
    void setOutcomeCallback(OutcomeCb cb) { _outcome = cb; }

    bool startSend(handheld::outgoing::Ticket ticket, const uint8_t peerDest[16], const uint8_t linkId[16], const uint8_t key[64],
                   uint8_t ifaceId, const uint8_t* data, size_t len);
    bool sending() const { return _out.active; }
    bool receiving() const { return _in.active; }
    uint8_t activeTransfers() const { return (uint8_t)((_out.active ? 1 : 0) + (_in.active ? 1 : 0)); }

    bool onLinkFrame(const uint8_t peerDest[16], const uint8_t linkId[16], const uint8_t key[64],
                     uint8_t ifaceId, const rs_handheld_local_frame_t& f,bool rrc=false);
    void dropPeer(const uint8_t peerDest[16]);
    void cancelSend(handheld::outgoing::Ticket);
    void loop();
    void endAll();

private:
    friend class RustLxmfEngine;
    friend class RustPropagationInbox;

    uint8_t _codec[RS_HANDHELD_RESOURCE_DATA_MAX + 16] = {};
    static_assert(sizeof(_codec) <= handheld::ResourceBudget::DirectCodecScratch,
                  "Review shared codec staging budget");
    struct Out {
        uint64_t linkBinding = 0;
        handheld::outgoing::Ticket ticket;
        bool active = false;
        uint8_t peerDest[16] = {};
        uint8_t linkId[16] = {};
        uint8_t key[64] = {};
        uint8_t resourceHash[32] = {};
        uint8_t iface = UINT8_MAX;
        uint32_t numParts = 0;
        unsigned long startMs = 0;
        unsigned long lastActivityMs = 0;

        uint8_t adv[RS_HANDHELD_RESOURCE_ADV_MAX] = {};
        size_t advLen = 0;
        unsigned long lastAdvMs = 0;
        uint8_t advRetriesLeft = 0;
        bool reqReceived = false;
        uint8_t pendingParts = 0;
    };
    struct In {
        bool active = false;
        uint8_t peerDest[16] = {};
        uint8_t linkId[16] = {};
        uint8_t key[64] = {};
        uint8_t resourceHash[32] = {};
        uint8_t iface = UINT8_MAX;
        uint32_t numParts = 0;
        unsigned long lastReqMs = 0;
        unsigned long lastPartMs = 0;
        uint32_t partsRemaining = 0;
        unsigned long startMs = 0;
        uint8_t reqRetriesLeft = 0;
        bool requestPending = false;
        bool cancelPending = false;
        bool awaitingSource = false;
        bool response = false,rrc=false;
        uint8_t requestId[16]{};
        unsigned long sourcePollMs = 0;
        handheld::TxReceipt receipt;
    };

    bool frameLinkEncrypted(uint8_t ifaceId, const uint8_t linkId[16], const uint8_t key[64],
                            uint8_t packetType, uint8_t context, const uint8_t* plaintext,
                            size_t len, bool retain = false, handheld::TxReceipt reservation = {});
    bool frameRawPart(uint8_t ifaceId, const uint8_t linkId[16], const uint8_t* part, size_t len);

    bool buildRawProof(const uint8_t linkId[16], const uint8_t* proof, size_t len,
                       uint8_t raw[128], size_t& rawLen);
    void sendRequest();
    void servePendingParts();
    void acceptAssembled();
    void cancelOutbound();
    void closeInbound(bool cancel, bool keepReceipt = false);
    uint32_t waitMs(uint8_t iface, uint32_t packets, uint32_t minimum) const;
    void closeOutbound(Outcome, bool notify = true);

    Deps _d;
    Out _out;
    In _in;
    OutcomeCb _outcome;
};
