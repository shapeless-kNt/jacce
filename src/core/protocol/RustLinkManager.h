#pragma once

#include <stdint.h>
#include "ratspeak_protocol.h"
#include "protocol/RrcLinkWatchdog.h"
#include "protocol/LinkKeyStamp.h"
#include "transport/TxLease.h"

class RustClock;
class RustKeyMap;
class RustInterfacePump;
class RustLxmfEngine;
class RustResourceEngine;

class RustLinkManager {
public:
    static constexpr size_t MAX_LINKS = 4;

    struct Deps {
        rs_handheld_rns_t* ctx = nullptr;
        RustClock* clock = nullptr;
        RustKeyMap* keymap = nullptr;
        RustInterfacePump* pump = nullptr;
        RustLxmfEngine* lxmf = nullptr;
        RustResourceEngine* resources = nullptr;
        const uint8_t* ourDestHash = nullptr;
        const uint8_t* ourVoiceHash = nullptr;
    };

    enum class State : uint8_t { Free, InitRequested, Active, RespPending, Stale, Closed };

    struct Handle {
        uint32_t generation = 0;
        uint8_t slot = UINT8_MAX;
        bool valid() const { return generation && slot < MAX_LINKS; }
    };
    struct RrcSink {
        virtual ~RrcSink() = default;
        virtual void onRrcPacket(Handle, const uint8_t* data, size_t length,
                                 const uint8_t packetHash[32]) = 0;
        virtual void onRrcProof(Handle,const uint8_t*,size_t,const uint8_t[64]) {}
        virtual bool onRrcResource(Handle,const uint8_t*,size_t,bool) {return false;}
        virtual void onRrcClosed(Handle) = 0;

        virtual void onRrcTransmit(Handle, uint32_t token, bool started) = 0;
    };
    bool rrcResource(uint8_t iface,const uint8_t* linkId,const uint8_t* data,size_t size,bool deliver);
    void setRrcSink(RrcSink* sink) { _rrcSink = sink; }
    bool openRrc(const uint8_t dest[16], const uint8_t pubkey[64],
                  const rs_handheld_route_t&, Handle&);
    Handle prepareRrcIp(Handle current, const uint8_t pubkey[64], const rs_handheld_route_t&);
    bool rrcActive(Handle) const;
    bool rrcIdentified(Handle) const;
    bool identifyRrc(Handle, uint64_t bornMs, uint32_t waitMs);
    bool sendRrc(Handle, const uint8_t*, size_t, uint32_t token, uint64_t bornMs, uint32_t waitMs, uint8_t* hash=nullptr);
    double rrcRtt(Handle) const;
    bool proveRrc(Handle, const uint8_t packetHash[32]);
    void closeRrc(Handle);
    static constexpr uint8_t RrcReceiptSlot = 66;
    bool rrcReceipt(handheld::TxReceipt, handheld::TxReceiptEvent);

    struct VoiceSink {
        virtual ~VoiceSink() = default;
        virtual bool voiceMediaEligible(Handle, uint32_t) const { return true; }
        virtual bool admitVoice(uint8_t iface, uint8_t hops) const = 0;
        virtual void onVoiceLink(Handle, bool incoming, uint8_t iface, uint8_t hops) = 0;
        virtual void onVoiceIdentity(Handle, const uint8_t publicKey[64]) = 0;
        virtual void onVoicePacket(Handle, const uint8_t*, size_t) = 0;
        virtual void onVoiceClosed(Handle) = 0;
        virtual void onVoiceTransmit(Handle, uint32_t token, bool started) = 0;
    };
    void setVoiceSink(VoiceSink* sink) { _voiceSink = sink; }
    bool openVoice(const uint8_t dest[16], const uint8_t pubkey[64], const rs_handheld_route_t&, Handle&);
    bool voiceActive(Handle) const;
    bool voiceIdentified(Handle) const;
    bool identifyVoice(Handle, uint64_t bornMs, uint32_t waitMs);
    bool sendVoice(Handle, const uint8_t*, size_t, uint32_t token, uint64_t bornMs, uint32_t waitMs);

    void cancelVoiceMedia(Handle);
    void closeVoice(Handle);
    static constexpr uint8_t VoiceReceiptSlot = 67;
    bool voiceReceipt(handheld::TxReceipt, handheld::TxReceiptEvent);

    ~RustLinkManager() { endAll(); }

    void begin(const Deps& deps);
    void loop();
    bool stampBusy() const {
        for (const auto& link : _links) if (link.stamping) return true;
        return false;
    }

    bool ensureLink(const uint8_t dest[16], const uint8_t pubkey[64],
                    const rs_handheld_route_t& route);

    bool sendLinkData(const uint8_t dest[16], const uint8_t* plaintext, size_t len,
                      uint8_t* outHash = nullptr);

    bool buildLinkDataPacket(const uint8_t dest[16], const uint8_t* plaintext, size_t len,
                             uint8_t* raw, size_t capacity, size_t& rawLength);

    const uint8_t* activeLinkKey(const uint8_t dest[16]) const;

    const uint8_t* activeLinkId(const uint8_t dest[16]) const;
    uint8_t activeLinkIface(const uint8_t dest[16]) const;
    bool linkActive(const uint8_t dest[16]) const;

    bool linkEstablishing(const uint8_t dest[16]) const;
    bool linkOnRoute(const uint8_t dest[16], const rs_handheld_route_t&) const;

    enum class RequestError : uint8_t { Timeout, LinkClosed, Unsupported, Invalid };
    struct RequestSink {
        virtual ~RequestSink() = default;

        virtual void onLinkResponse(const uint8_t* value, size_t length) = 0;
        virtual void onLinkRequestFailed(RequestError) = 0;
    };

    bool startGet(const uint8_t dest[16], uint8_t operation, const uint8_t* transientId,
                  uint16_t limitBytes, RequestSink& sink, uint32_t timeoutMs);

    static constexpr uint8_t RequestReceiptSlot = 64, IdentifyReceiptSlot = 65;
    bool requestReceipt(handheld::TxReceipt, handheld::TxReceiptEvent);
    bool requestPending() const { return _request.sink != nullptr; }
    void cancelRequest(RequestSink& sink);
    bool responseId(uint8_t iface, const uint8_t linkId[16], uint8_t out[16]) const;
    bool completeResponse(uint8_t iface, const uint8_t linkId[16], const uint8_t* data, size_t length);
    void failResponse(uint8_t iface, const uint8_t linkId[16], const uint8_t requestId[16], RequestError error);
    bool receiptBinding(uint8_t iface, const uint8_t linkId[16], uint8_t& slot, uint32_t& generation) const;
    bool receiptLive(uint8_t slot, uint32_t generation, uint8_t iface) const;
    const uint8_t* receiptPeer(uint8_t slot, uint32_t generation) const;

    void onLocalFrame(const rs_handheld_local_frame_t& f, uint8_t ifaceId);

    size_t activeCount() const;
    void endAll();
    void closeInterface(uint8_t iface);

private:
    enum class Owner : uint8_t { Delivery, Rrc, Voice };
    struct Link {
        State state = State::Free;
        Owner owner = Owner::Delivery;
        uint8_t peerDest[16] = {};
        uint8_t linkId[16] = {};
        uint8_t pubkey[64] = {};
        uint8_t ephPriv[32] = {};
        uint8_t signingSeed[32] = {};
        uint8_t sessionKey[64] = {};
        bool haveKey = false;
        bool initiator = false;
        bool stamping = false;
        bool identified = false;
        uint8_t iface = UINT8_MAX;
        uint32_t interfaceGeneration = 0;
        uint8_t hops = 1;
        bool hasNextHop = false;
        uint8_t nextHop[16] = {};
        uint32_t requestMs = 0;
        uint32_t establishmentTimeoutMs = 12000;

        uint32_t lastInboundMs = 0;
        uint32_t lastKeepaliveSentMs = 0;

        uint64_t keepaliveBornMs = 0;
        uint32_t keepaliveInterfaceGeneration = 0;
        bool keepalivePending = false;
        bool keepaliveAttempted = false;
        uint32_t staleSinceMs = 0;
        uint32_t keepaliveMs = 360000;
        uint32_t staleTimeMs = 720000;
        double rttSecs = 0;
        uint32_t staleGraceMs = 5000;
        handheld::rrc::LinkWatchdog rrcWatchdog;
    };

    Link* findByDest(const uint8_t dest[16], Owner owner = Owner::Delivery);
    bool ensureOwnedLink(const uint8_t[16], const uint8_t[64], const rs_handheld_route_t&, Owner);
    bool startOwnedLink(Link*, const uint8_t[16], const uint8_t[64], const rs_handheld_route_t&, Owner);
    Handle handle(const Link& l) const { return {_generations[&l - _links], uint8_t(&l - _links)}; }
    Link* rrcLink(Handle);
    const Link* rrcLink(Handle) const;
    bool offerRrc(Handle, bool identify, const uint8_t*, size_t, uint32_t token, uint64_t, uint32_t,uint8_t* hash=nullptr);
    bool rrcTxLive() const;
    Link* voiceLink(Handle);
    const Link* voiceLink(Handle) const;
    bool voiceTxLive() const;
    bool offerVoice(Handle, bool identify, const uint8_t*, size_t, uint32_t, uint64_t, uint32_t);
    Link* findByLinkId(const uint8_t linkId[16]);
    Link* allocLink(bool reclaimHalfOpen = true);
    void closeLink(Link& l);
    void failSetup(Link& l);
    void pollStamps();
    bool sendLinkFrame(Link& l, uint8_t context, const uint8_t* payload, size_t len,
                       uint8_t* outHash = nullptr);
    bool frameToDest(uint8_t ifaceId, const uint8_t dest[16], uint8_t headerType,
                     const uint8_t nextHop[16],
                     uint8_t packetType, uint8_t destType, uint8_t context, const uint8_t* payload,
                     size_t len, uint8_t* outHash = nullptr);
    void onLrProof(Link& l, const rs_handheld_local_frame_t& f);
    void onLinkRequest(const rs_handheld_local_frame_t& f, uint8_t ifaceId);
    void onLinkData(Link& l, const rs_handheld_local_frame_t& f);
    void updateKeepalive(Link& l, double rttSecs);
    void queueKeepalive(Link& l);
    void retryKeepalive(Link& l);
    void pollRrcKeepalive(Link& l, uint32_t now);
    void sendTeardown(Link& l);
    bool identify(Link&);
    bool requestLive() const;
    void failRequest(RequestError);
    bool buildLinkPacket(const uint8_t dest[16], uint8_t context, const uint8_t* plaintext,
                         size_t len, uint8_t* raw, size_t capacity, size_t& rawLength);
    bool buildLinkPacket(Link&, uint8_t context, const uint8_t* plaintext,
                         size_t len, uint8_t* raw, size_t capacity, size_t& rawLength);

    struct RrcTx {
        Handle link;
        uint64_t bornMs = 0;
        uint32_t waitMs = 0, sequence = 0, token = 0;
        bool identify = false;
    };
    RrcTx _rrcTx;
    uint32_t _rrcSequence = 0;
    RrcSink* _rrcSink = nullptr;
    RrcTx _voiceTx;
    uint32_t _voiceSequence = 0;
    VoiceSink* _voiceSink = nullptr;

    struct Request {
        RequestSink* sink = nullptr;
        uint64_t bornMs = 0;
        uint32_t waitMs = 0, sequence = 0, linkGeneration = 0, interfaceGeneration = 0;
        uint8_t id[16]{};
        uint8_t slot = UINT8_MAX, iface = UINT8_MAX;
        bool started = false;
    };
    Request _request;
    uint32_t _requestSequence = 0;

    Deps _d;
    Link _links[MAX_LINKS];
    uint32_t _generations[MAX_LINKS] = {};
    handheld::linkstamp::Search _stampSearch;
    Handle _stampOwner;
    uint32_t _stampStartMs = 0;
};
