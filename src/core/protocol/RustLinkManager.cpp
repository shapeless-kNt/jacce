#include "protocol/RustLinkManager.h"
#include "protocol/RustClock.h"
#include "protocol/RustEntropy.h"
#include "protocol/RustKeyMap.h"
#include "protocol/RustInterfacePump.h"
#include "protocol/RustLinkTiming.h"
#include "protocol/RustLxmfEngine.h"
#include "protocol/RustResourceEngine.h"
#include "protocol/RustWire.h"
#include <Arduino.h>
#include <string.h>
#include <math.h>

static_assert(RustLinkManager::MAX_LINKS <= RustIncomingDelivery::NoLink,
              "Receipt link-slot sentinel must not overlap a Link owner slot");

namespace {

constexpr uint32_t KEEPALIVE_MS = 360000;
constexpr uint32_t KEEPALIVE_MIN_MS = 5000;
constexpr uint32_t ESTABLISHMENT_TIMEOUT_PER_HOP_MS = 6000;
constexpr uint32_t STALE_GRACE_MS = 5000;
constexpr double KEEPALIVE_PER_RTT = 360.0 / 1.75;
constexpr double RTT_MAX_SECS = 720.0;

double boundedRtt(double value) {
    if (isnan(value) || value < 0.0) return 0.0;
    return value > RTT_MAX_SECS ? RTT_MAX_SECS : value;
}
constexpr uint32_t KEEPALIVE_QUEUE_WAIT_MS = 120000;

void secureZero(uint8_t* p, size_t n) {
    volatile uint8_t* v = p;
    while (n--) *v++ = 0;
}

size_t packF64(double value, uint8_t* out) {
    out[0] = 0xCB;
    uint64_t bits;
    memcpy(&bits, &value, 8);
    for (int i = 0; i < 8; i++) out[1 + i] = (uint8_t)(bits >> (56 - 8 * i));
    return 9;
}

bool unpackF64(const uint8_t* data, size_t len, double* out) {
    if (len != 9 || data[0] != 0xCB) return false;
    uint64_t bits = 0;
    for (int i = 0; i < 8; i++) bits = (bits << 8) | data[1 + i];
    memcpy(out, &bits, 8);
    return true;
}
}

void RustLinkManager::begin(const Deps& deps) { _d = deps; }

RustLinkManager::Link* RustLinkManager::findByDest(const uint8_t dest[16], Owner owner) {
    for (auto& l : _links) {
        if (l.owner == owner && l.state != State::Free && l.state != State::Closed &&
            memcmp(l.peerDest, dest, 16) == 0)
            return &l;
    }
    return nullptr;
}

RustLinkManager::Link* RustLinkManager::findByLinkId(const uint8_t linkId[16]) {
    for (auto& l : _links) {
        if (!l.stamping && l.state != State::Free && l.state != State::Closed &&
            memcmp(l.linkId, linkId, 16) == 0)
            return &l;
    }
    return nullptr;
}

RustLinkManager::Link* RustLinkManager::allocLink(bool reclaimHalfOpen) {
    for (auto& l : _links) {
        auto& generation = _generations[&l - _links];
        if ((l.state == State::Free || l.state == State::Closed) && generation != UINT32_MAX) {
            ++generation; return &l;
        }
    }
    if (!reclaimHalfOpen) return nullptr;

    Link* oldest = nullptr;
    for (auto& l : _links) {
        if (l.state != State::RespPending || _generations[&l - _links] == UINT32_MAX) continue;
        if (!oldest || (long)(oldest->requestMs - l.requestMs) > 0) oldest = &l;
    }
    if (oldest) {
        Serial.println("[RUST-LINK] slot pressure: evicting oldest half-open responder");
        closeLink(*oldest);
        ++_generations[oldest - _links];
        return oldest;
    }
    return nullptr;
}

void RustLinkManager::closeLink(Link& l) {
    const auto oldHandle = handle(l);
    const bool notifyVoice = l.owner == Owner::Voice && l.state != State::Free && l.state != State::Closed;
    const bool notifyRrc = l.owner == Owner::Rrc && l.state != State::Free && l.state != State::Closed;
    if (l.owner == Owner::Delivery && _d.lxmf) _d.lxmf->incoming().dropLink(uint8_t(&l - _links), _generations[&l - _links]);
    if (_stampOwner.slot == oldHandle.slot && _stampOwner.generation == oldHandle.generation) {
        _stampSearch.clear();
        _stampOwner = {};
    }
    if (!l.stamping && l.state != State::Free && l.state != State::Closed) {
        rs_handheld_rns_link_unregister(_d.ctx, l.linkId);
    }
    l.stamping = false;
    secureZero(l.sessionKey, sizeof(l.sessionKey));
    secureZero(l.ephPriv, sizeof(l.ephPriv));
    secureZero(l.signingSeed, sizeof(l.signingSeed));
    l.identified = false;
    l.haveKey = false;
    l.keepalivePending = false;
    l.keepaliveInterfaceGeneration = 0;
    l.state = State::Closed;
    if (_request.sink && _request.slot == size_t(&l - _links)) failRequest(RequestError::LinkClosed);
    if (_rrcTx.link.slot == oldHandle.slot && _rrcTx.link.generation == oldHandle.generation) _rrcTx = {};
    if (_voiceTx.link.slot == oldHandle.slot && _voiceTx.link.generation == oldHandle.generation) _voiceTx = {};
    if (notifyVoice && _voiceSink) _voiceSink->onVoiceClosed(oldHandle);
    if (notifyRrc && _rrcSink) _rrcSink->onRrcClosed(oldHandle);
}

void RustLinkManager::failSetup(Link& l) {

    rs_handheld_route_t failedRoute = {};
    failedRoute.kind = RS_HANDHELD_ROUTE_DIRECT;
    failedRoute.interface_id = l.iface;
    failedRoute.header_type = l.hasNextHop ? 1 : 0;
    failedRoute.hops = l.hops;
    if (l.hasNextHop) memcpy(failedRoute.next_hop, l.nextHop, 16);
    closeLink(l);
    if (l.owner == Owner::Delivery && _d.lxmf) _d.lxmf->onLinkSetupFailure(l.peerDest, failedRoute);
}

void RustLinkManager::closeInterface(uint8_t iface) {
    for (auto& link : _links)
        if (link.iface == iface && link.state != State::Free && link.state != State::Closed)
            closeLink(link);
}

void RustLinkManager::endAll() {

    _request = {};
    _rrcTx = {};
    _rrcSink = nullptr;
    _voiceTx = {};
    _voiceSink = nullptr;
    for (auto& l : _links) closeLink(l);
}

bool RustLinkManager::receiptBinding(uint8_t iface, const uint8_t linkId[16], uint8_t& slot,
                                    uint32_t& generation) const {
    for (uint8_t index = 0; index < MAX_LINKS; ++index) {
        const auto& link = _links[index];
        if (!receiptLive(index, _generations[index], iface) || memcmp(link.linkId, linkId, 16)) continue;
        slot = index; generation = _generations[index]; return true;
    }
    return false;
}

bool RustLinkManager::receiptLive(uint8_t slot, uint32_t generation, uint8_t iface) const {
    if (slot >= MAX_LINKS || !generation || _generations[slot] != generation) return false;
    const auto& link = _links[slot];
    return link.haveKey && link.iface == iface && link.state != State::Free && link.state != State::Closed;
}

const uint8_t* RustLinkManager::receiptPeer(uint8_t slot, uint32_t generation) const {
    if (slot >= MAX_LINKS || !receiptLive(slot, generation, _links[slot].iface) || !_links[slot].initiator) return nullptr;
    return _links[slot].peerDest;
}

bool RustLinkManager::frameToDest(uint8_t ifaceId, const uint8_t dest[16], uint8_t headerType,
                                  const uint8_t nextHop[16], uint8_t packetType, uint8_t destType,
                                  uint8_t context, const uint8_t* payload, size_t len,
                                  uint8_t* outHash) {
    uint8_t raw[640];
    size_t rawLen = 0;
    const uint8_t* transportId = headerType == 1 ? nextHop : nullptr;
    if (rs_handheld_rns_packet_build(headerType, packetType, destType, context, transportId, dest,
                                     payload, len, raw, sizeof(raw), &rawLen) != RS_HANDHELD_OK)
        return false;
    if (rawLen && outHash) rs_handheld_rns_packet_hash(raw, rawLen, headerType, outHash);
    return rawLen && _d.pump && _d.pump->sendTo(ifaceId, raw, rawLen);
}

bool RustLinkManager::sendLinkFrame(Link& l, uint8_t context, const uint8_t* payload, size_t len,
                                    uint8_t* outHash) {

    return frameToDest(l.iface, l.linkId, 0, nullptr, RustWire::PT_DATA, RustWire::DT_LINK, context,
                payload, len, outHash);
}

bool RustLinkManager::linkEstablishing(const uint8_t dest[16]) const {
    for (const auto& link : _links)
        if (link.owner == Owner::Delivery && link.initiator && link.state == State::InitRequested && !memcmp(link.peerDest, dest, 16)) return true;
    return false;
}

bool RustLinkManager::linkOnRoute(const uint8_t dest[16], const rs_handheld_route_t& route) const {
    if (route.kind != RS_HANDHELD_ROUTE_DIRECT) return false;
    for (const auto& link : _links)
        if (link.owner == Owner::Delivery && link.initiator && link.state == State::Active && link.haveKey && !memcmp(link.peerDest, dest, 16))
            return link.iface == route.interface_id && link.hasNextHop == (route.header_type == 1) &&
                (!link.hasNextHop || !memcmp(link.nextHop, route.next_hop, 16));
    return false;
}

bool RustLinkManager::ensureLink(const uint8_t dest[16], const uint8_t pubkey[64],
                                 const rs_handheld_route_t& route) {
    return ensureOwnedLink(dest, pubkey, route, Owner::Delivery);
}

bool RustLinkManager::ensureOwnedLink(const uint8_t dest[16], const uint8_t pubkey[64],
                                     const rs_handheld_route_t& route, Owner owner) {
    if (route.kind != RS_HANDHELD_ROUTE_DIRECT) return false;
    Link* l = findByDest(dest, owner);
    if (l && l->initiator && (l->iface != route.interface_id ||
            l->hasNextHop != (route.header_type == 1) ||
            (l->hasNextHop && memcmp(l->nextHop, route.next_hop, 16)))) {

        if (_request.sink || (_d.resources && _d.resources->activeTransfers())) return false;
        closeLink(*l); l = nullptr;
    }
    if (l && l->state == State::Active) return true;
    if (l && l->state == State::InitRequested) {
        if (l->stamping || uint32_t(uint32_t(millis()) - l->requestMs) < l->establishmentTimeoutMs)
            return false;
        failSetup(*l);
        return false;
    }
    if (l && l->state == State::Stale) {
        closeLink(*l);
        l = nullptr;
    }
    if (!l) l = allocLink(owner != Owner::Voice);
    startOwnedLink(l, dest, pubkey, route, owner);
    return false; // Pending until the peer proves the link.
}

bool RustLinkManager::startOwnedLink(Link* l, const uint8_t dest[16], const uint8_t pubkey[64],
                                    const rs_handheld_route_t& route, Owner owner) {
    if (!l) return false;

    *l = Link{};
    l->owner = owner;
    l->state = State::InitRequested;
    l->initiator = true;
    l->stamping = true;
    memcpy(l->peerDest, dest, 16);
    memcpy(l->pubkey, pubkey, 64);
    RustEntropy::fill(l->ephPriv, sizeof l->ephPriv);
    RustEntropy::fill(l->signingSeed, sizeof l->signingSeed);
    l->iface = route.interface_id;
    l->interfaceGeneration = _d.pump ? _d.pump->interfaceGeneration(l->iface) : 0;
    l->hops = route.hops;
    l->hasNextHop = route.header_type == 1;
    if (l->hasNextHop) memcpy(l->nextHop, route.next_hop, 16);
    const uint32_t firstHopBitrate = _d.pump ? _d.pump->interfaceBitrate(l->iface) : 0;
    l->establishmentTimeoutMs =
        RustLinkTiming::establishmentTimeoutMs(l->hops, firstHopBitrate) +
        (_d.pump ? _d.pump->interfaceTxWaitMs(l->iface, 2) : 0);
    l->requestMs = millis();
    l->lastInboundMs = l->requestMs;
    return true;
}

// One bounded job owns a slot generation. Registration and the establishment
// timeout start only when the protocol core has checked the final key pair.
void RustLinkManager::pollStamps() {
    constexpr uint32_t SliceMs = 8, LimitMs = 60000;
    if (!stampBusy() || !_d.pump || !_d.pump->pollRadioBeforeBlockingWork()) return;
    uint8_t req[RS_HANDHELD_LINK_REQUEST_LEN];
    size_t len = 0;
    if (!_stampOwner.valid()) {
        Link* next = nullptr;
        for (auto& link : _links) {
            if (!link.stamping || link.state != State::InitRequested) continue;
            if (!next || link.owner == Owner::Voice) next = &link;
        }
        if (!next) return;
        if (rs_handheld_rns_link_request_build(next->ephPriv, next->signingSeed, 1, 500, req, sizeof req, &len) !=
            RS_HANDHELD_OK || len < 64) { closeLink(*next); return; }
        _stampOwner = handle(*next);
        _stampStartMs = uint32_t(millis());
        _stampSearch.begin(next->peerDest, req + 32, next->ephPriv);
        return;
    }
    Link& link = _links[_stampOwner.slot];
    if (!link.stamping || _generations[_stampOwner.slot] != _stampOwner.generation) {
        _stampSearch.clear();
        _stampOwner = {};
        return;
    }
    if (!link.interfaceGeneration || _d.pump->interfaceGeneration(link.iface) != link.interfaceGeneration) {
        closeLink(link);
        return;
    }
    const uint32_t began = uint32_t(millis());
    while (!_stampSearch.step() && uint32_t(millis()) - began < SliceMs) {}
    if (!_stampSearch.found()) {
        if (uint32_t(millis()) - _stampStartMs >= LimitMs) failSetup(link);
        return;
    }
    memcpy(link.ephPriv, _stampSearch.privateKey(), sizeof link.ephPriv);
    const bool ready = rs_handheld_rns_link_request_build(link.ephPriv, link.signingSeed, 1, 500, req,
            sizeof req, &len) == RS_HANDHELD_OK && len >= 64 && !memcmp(req, _stampSearch.publicKey(), 32) &&
        rs_handheld_rns_link_id(link.peerDest, req, len, link.linkId) == RS_HANDHELD_OK;
    _stampSearch.clear();
    _stampOwner = {};
    if (!ready || rs_handheld_rns_link_register(_d.ctx, link.linkId) != RS_HANDHELD_OK) {
        closeLink(link);
        return;
    }
    link.stamping = false;
    link.requestMs = link.lastInboundMs = uint32_t(millis());
    if (!frameToDest(link.iface, link.peerDest, link.hasNextHop ? 1 : 0, link.nextHop, RustWire::PT_LINKREQUEST,
                     RustWire::DT_SINGLE, RustWire::CTX_NONE, req, len)) closeLink(link);
}

void RustLinkManager::onLrProof(Link& l, const rs_handheld_local_frame_t& f) {
    uint8_t responderPub[32];
    int32_t valid = 0;
    if (rs_handheld_rns_link_proof_validate(l.pubkey, l.linkId, f.payload, f.payload_len,
                                            responderPub, &valid) != RS_HANDHELD_OK ||
        !valid) {
        Serial.println("[RUST-LINK] LRPROOF invalid");
        return;
    }
    if (rs_handheld_rns_link_derive(l.ephPriv, responderPub, l.linkId, l.sessionKey) !=
        RS_HANDHELD_OK) {
        return;
    }
    l.haveKey = true;
    secureZero(l.ephPriv, sizeof(l.ephPriv));

    l.rttSecs = boundedRtt(uint32_t(uint32_t(millis()) - l.requestMs) / 1000.0);
    uint8_t rttMp[9];
    packF64(l.rttSecs, rttMp);
    uint8_t iv[16], enc[64];
    RustEntropy::fill(iv, sizeof(iv));
    size_t encLen = 0;
    if (rs_handheld_rns_link_encrypt(l.sessionKey, rttMp, sizeof(rttMp), iv, enc, sizeof(enc),
                                     &encLen) != RS_HANDHELD_OK) {
        return;
    }
    if (!sendLinkFrame(l, RustWire::CTX_LRRTT, enc, encLen)) { closeLink(l); return; }
    l.state = State::Active;
    l.lastInboundMs = millis();
    updateKeepalive(l, l.rttSecs);
    Serial.println("[RUST-LINK] initiator link ACTIVE (LRRTT sent)");
    if (l.owner == Owner::Voice && _voiceSink) {
        const auto h = handle(l);
        _voiceSink->onVoiceLink(h, false, l.iface, l.hops);
        if (voiceActive(h)) _voiceSink->onVoiceIdentity(h, l.pubkey);
    }
}

void RustLinkManager::updateKeepalive(Link& l, double rttSecs) {

    l.rttSecs = boundedRtt(rttSecs);
    l.staleGraceMs = uint32_t(l.rttSecs * 4000.0) + STALE_GRACE_MS;
    double ka = l.rttSecs * KEEPALIVE_PER_RTT * 1000.0;
    if (ka < (double)KEEPALIVE_MIN_MS) ka = (double)KEEPALIVE_MIN_MS;
    if (ka > (double)KEEPALIVE_MS) ka = (double)KEEPALIVE_MS;
    l.keepaliveMs = (uint32_t)ka;
    l.staleTimeMs = l.keepaliveMs * 2;
}

void RustLinkManager::sendTeardown(Link& l) {

    if (!l.haveKey) return;
    uint8_t iv[16], enc[80];
    RustEntropy::fill(iv, sizeof(iv));
    size_t encLen = 0;
    if (rs_handheld_rns_link_encrypt(l.sessionKey, l.linkId, 16, iv, enc, sizeof(enc), &encLen) ==
        RS_HANDHELD_OK) {
        sendLinkFrame(l, RustWire::CTX_LINKCLOSE, enc, encLen);
    }
}

void RustLinkManager::queueKeepalive(Link& l) {
    if (l.keepalivePending) return;
    l.keepalivePending = true;
    l.keepaliveAttempted = true;
    l.keepaliveBornMs = _d.clock ? _d.clock->nowMs() : uint64_t(millis());
    l.keepaliveInterfaceGeneration = _d.pump ? _d.pump->interfaceGeneration(l.iface) : 0;
}

void RustLinkManager::retryKeepalive(Link& l) {
    if (!l.keepalivePending || !l.haveKey) return;
    const uint64_t now = _d.clock ? _d.clock->nowMs() : uint64_t(millis());
    const uint32_t waitMs = l.owner == Owner::Rrc && l.rrcWatchdog.stale()
        ? handheld::rrc::LinkWatchdog::AdmissionMs : KEEPALIVE_QUEUE_WAIT_MS;
    if (now < l.keepaliveBornMs || now - l.keepaliveBornMs >= waitMs) {
        l.keepalivePending = false;
        Serial.println("[RUST-LINK] pending keepalive expired before admission");
        return;
    }
    if (!_d.pump) return;
    const uint32_t generation = _d.pump->interfaceGeneration(l.iface);
    if ((l.keepaliveInterfaceGeneration && generation != l.keepaliveInterfaceGeneration) ||
        (l.owner == Owner::Rrc && generation != l.interfaceGeneration)) {
        l.keepalivePending = false;
        Serial.println("[RUST-LINK] pending keepalive lost its interface");
        return;
    }
    if (!generation) return;
    l.keepaliveInterfaceGeneration = generation;
    const uint8_t payload = l.initiator ? 0xFF : 0xFE;
    uint8_t raw[20]; size_t length = 0;
    if (rs_handheld_rns_packet_build(0, RustWire::PT_DATA, RustWire::DT_LINK,
        RustWire::CTX_KEEPALIVE, nullptr, l.linkId, &payload, 1, raw, sizeof(raw),
        &length) != RS_HANDHELD_OK || !length) return;
    handheld::TxLease lease;
    if (!_d.pump->captureLeaseAt(l.iface, raw, length, l.keepaliveBornMs, waitMs, lease) ||
        lease.generation != generation) return;
    const uint32_t ownerGeneration = _generations[&l - _links];
    const uint64_t born = l.keepaliveBornMs;
    const bool admitted = _d.pump->sendLeased(raw, length, lease);
    if (_generations[&l - _links] != ownerGeneration || !l.keepalivePending ||
        l.keepaliveBornMs != born || l.state == State::Free || l.state == State::Closed ||
        !admitted) return;
    l.keepalivePending = false;
    if (l.initiator) {
        l.lastKeepaliveSentMs = millis();
        if (l.owner == Owner::Rrc && l.rrcWatchdog.admitted(l.lastKeepaliveSentMs))
            Serial.println("[RUST-LINK] RRC final keepalive admitted");
    }
}

void RustLinkManager::pollRrcKeepalive(Link& l, uint32_t now) {
    using Action = handheld::rrc::LinkWatchdog::Action;
    const auto action = l.rrcWatchdog.poll(now, l.lastInboundMs, l.keepaliveMs, l.staleGraceMs);
    if (l.state == State::Active && l.rrcWatchdog.stale()) {
        l.state = State::Stale;
        Serial.println("[RUST-LINK] RRC link stale");
    }
    if (action == Action::Wait) return;
    if (action == Action::Close) {
        sendTeardown(l);
        Serial.println("[RUST-LINK] RRC link stale; closing");
        closeLink(l);
        return;
    }
    if (action == Action::Probe || action == Action::FinalProbe) {
        // A pending offer has not been admitted. Replace it with one new
        // bounded offer on this link, never a second queued transmission.
        l.keepalivePending = false;
        queueKeepalive(l);
    }
    retryKeepalive(l);
}

void RustLinkManager::onLinkRequest(const rs_handheld_local_frame_t& f, uint8_t ifaceId) {
    if (!_d.ourDestHash) return;

    const uint8_t hops = f.hops < 255 ? f.hops + 1 : 255;
    const bool voice = _d.ourVoiceHash && !memcmp(f.destination_hash, _d.ourVoiceHash, 16);
    if (!voice && memcmp(f.destination_hash, _d.ourDestHash, 16)) return;
    if (voice) {
        if (!_voiceSink || !_d.pump || !_d.pump->interfaceGeneration(ifaceId) ||
            !_voiceSink->admitVoice(ifaceId, hops)) return;
        for (const auto& link : _links)
            if (link.owner == Owner::Voice && link.state != State::Free && link.state != State::Closed) return;
    }

    uint8_t initX[32];
    if (rs_handheld_rns_link_request_parse(f.payload, f.payload_len, initX, nullptr, nullptr,
                                           nullptr) != RS_HANDHELD_OK) {
        return;
    }
    uint8_t linkId[16];
    if (rs_handheld_rns_link_id(f.destination_hash, f.payload, f.payload_len, linkId) != RS_HANDHELD_OK) {
        return;
    }
    if (findByLinkId(linkId)) return;
    Link* l = allocLink(!voice);
    if (!l) return;
    *l = Link{};
    l->owner = voice ? Owner::Voice : Owner::Delivery;
    uint8_t respX[32];
    RustEntropy::fill(respX, sizeof(respX));
    uint8_t proof[RS_HANDHELD_LINK_PROOF_LEN];
    size_t proofLen = 0;
    if (rs_handheld_rns_link_proof_build(_d.ctx, respX, linkId, 1, 500, proof, sizeof(proof),
                                         &proofLen) != RS_HANDHELD_OK) {
        secureZero(respX, sizeof(respX));
        return;
    }
    if (rs_handheld_rns_link_derive(respX, initX, linkId, l->sessionKey) != RS_HANDHELD_OK) {
        secureZero(respX, sizeof(respX));
        secureZero(l->sessionKey, sizeof(l->sessionKey));
        return;
    }
    secureZero(respX, sizeof(respX));
    l->state = State::RespPending;
    l->initiator = false;
    l->iface = ifaceId;
    l->interfaceGeneration = _d.pump ? _d.pump->interfaceGeneration(ifaceId) : 0;
    l->haveKey = true;
    memcpy(l->linkId, linkId, 16);
    l->hops = hops;
    l->requestMs = millis();
    l->lastInboundMs = l->requestMs;
    memcpy(l->peerDest, f.destination_hash, 16);
    if (rs_handheld_rns_link_register(_d.ctx, linkId) != RS_HANDHELD_OK) {
        closeLink(*l);
        return;
    }

    if (!frameToDest(l->iface, linkId, 0, nullptr, RustWire::PT_PROOF, RustWire::DT_LINK,
                     RustWire::CTX_LRPROOF, proof, proofLen)) { closeLink(*l); return; }
    Serial.println("[RUST-LINK] responder LRPROOF sent; awaiting LRRTT");
}

void RustLinkManager::onLinkData(Link& l, const rs_handheld_local_frame_t& f) {
    if (!l.haveKey) return;

    if (f.context == RustWire::CTX_KEEPALIVE && l.initiator && f.payload_len == 1 &&
        f.payload[0] == 0xFF) {
        return;
    }
    const auto generation = _generations[&l - _links];
    const auto credit = [this, &l, generation] {
        if (_generations[&l - _links] != generation || l.state == State::Free || l.state == State::Closed) return;
        l.lastInboundMs = uint32_t(millis());
        if (l.initiator) l.keepalivePending = false;
        if (l.owner == Owner::Rrc) {
            if (l.rrcWatchdog.stale()) Serial.println("[RUST-LINK] RRC link recovered");
            l.rrcWatchdog.received();
        }
        if (l.state == State::Stale) l.state = State::Active;
    };

    if (f.context == RustWire::CTX_LRRTT) {
        if (l.initiator || (l.state != State::RespPending && l.state != State::Active && l.state != State::Stale) ||
            (l.owner == Owner::Voice && l.state != State::RespPending)) return;
        uint8_t pt[32]; size_t ptLen = 0; double received = 0;
        if (rs_handheld_rns_link_decrypt(l.sessionKey, f.payload, f.payload_len, pt, sizeof(pt), &ptLen) != RS_HANDHELD_OK ||
            !unpackF64(pt, ptLen, &received)) return;
        if (l.owner == Owner::Voice && (!isfinite(received) || received < 0)) return;
        double measured = l.state == State::RespPending
            ? uint32_t(uint32_t(millis()) - l.requestMs) / 1000.0 : l.rttSecs;

        if (received > measured) measured = received;
        updateKeepalive(l, measured);
        credit();
        l.state = State::Active;
        Serial.println("[RUST-LINK] responder link ACTIVE (LRRTT received)");
        if (l.owner == Owner::Voice && _voiceSink) {
            const auto h = handle(l);
            _voiceSink->onVoiceLink(h, true, l.iface, l.hops);
            if (voiceIdentified(h)) _voiceSink->onVoiceIdentity(h, l.pubkey);
        }
        return;
    }
    if (f.context == RustWire::CTX_KEEPALIVE) {

        if ((l.state != State::Active && l.state != State::Stale) || f.payload_len != 1 ||
            f.payload[0] != (l.initiator ? 0xFE : 0xFF)) return;
        credit();

        if (!l.initiator) { queueKeepalive(l); retryKeepalive(l); }
        return;
    }
    if (f.context == RustWire::CTX_LINKCLOSE) {

        uint8_t pt[32];
        size_t ptLen = 0;
        if (rs_handheld_rns_link_decrypt(l.sessionKey, f.payload, f.payload_len, pt, sizeof(pt),
                                         &ptLen) == RS_HANDHELD_OK &&
            ptLen == 16 && memcmp(pt, l.linkId, 16) == 0) {
            Serial.println("[RUST-LINK] peer closed link");
            closeLink(l);
        }
        return;
    }

    const bool established = l.state == State::Active || l.state == State::Stale;
    if (!established && l.state != State::RespPending) return;
    if (l.owner == Owner::Voice) {
        if (!_voiceSink) return;
        if (f.context == RustWire::CTX_LINKIDENTIFY && !l.initiator && !l.identified) {
            uint8_t plaintext[128], publicKey[64]; size_t length = 0;
            if (rs_handheld_rns_link_decrypt(l.sessionKey, f.payload, f.payload_len,
                    plaintext, sizeof plaintext, &length) == RS_HANDHELD_OK &&
                rs_handheld_rns_link_verify_identification(l.linkId, plaintext, length, publicKey) == RS_HANDHELD_OK) {
                credit();
                memcpy(l.pubkey, publicKey, sizeof l.pubkey);
                l.identified = true;

                if (established) _voiceSink->onVoiceIdentity(handle(l), l.pubkey);
            }
        } else if (established && f.context == RustWire::CTX_NONE && (l.initiator || l.identified)) {
            uint8_t plaintext[RS_HANDHELD_LINK_MDU]; size_t length = 0;
            if (rs_handheld_rns_link_decrypt(l.sessionKey, f.payload, f.payload_len,
                    plaintext, sizeof plaintext, &length) == RS_HANDHELD_OK) {
                credit();
                _voiceSink->onVoicePacket(handle(l), plaintext, length);
            }
        }
        return;
    }
    if (f.context == RustWire::CTX_RESOURCE_ADV || f.context == RustWire::CTX_RESOURCE_REQ ||
        f.context == RustWire::CTX_RESOURCE_ICL || f.context == RustWire::CTX_RESOURCE_RCL ||
        f.context == RustWire::CTX_RESOURCE_PRF || f.context == RustWire::CTX_RESOURCE) {
        if (l.owner == Owner::Rrc) {
            if (_d.resources && _rrcSink && l.identified && rrcActive(handle(l))) {
                if(f.context==RustWire::CTX_RESOURCE_ADV || f.context==RustWire::CTX_RESOURCE_ICL ||
                   f.context==RustWire::CTX_RESOURCE) {
                    if(_d.resources->onLinkFrame(l.peerDest,l.linkId,l.sessionKey,l.iface,f,true)) credit();
                }
                return;
            }
            if (f.context == RustWire::CTX_RESOURCE_ADV) {
                uint8_t adv[RS_HANDHELD_LINK_MDU], hash[32], raw[128]; size_t n = 0, rn = 0;
                if (rs_handheld_rns_link_decrypt(l.sessionKey, f.payload, f.payload_len,
                    adv, sizeof adv, &n) == RS_HANDHELD_OK &&
                    rs_handheld_rns_resource_advertisement_hash(adv, n, hash) == RS_HANDHELD_OK &&
                    buildLinkPacket(l, RustWire::CTX_RESOURCE_RCL, hash, sizeof hash, raw, sizeof raw, rn) && _d.pump)
                    _d.pump->sendTo(l.iface, raw, rn);
            }
            return;
        }
        if (_d.resources && _d.resources->onLinkFrame(l.peerDest, l.linkId, l.sessionKey, l.iface, f)) credit();
        return;
    }
    if (f.context == RustWire::CTX_LINKIDENTIFY && !l.initiator) {
        uint8_t plaintext[128], publicKey[64]; size_t length = 0;
        if (rs_handheld_rns_link_decrypt(l.sessionKey, f.payload, f.payload_len,
            plaintext, sizeof plaintext, &length) == RS_HANDHELD_OK &&
            rs_handheld_rns_link_verify_identification(l.linkId, plaintext, length, publicKey) == RS_HANDHELD_OK) credit();
        return;
    }
    if (l.owner == Owner::Delivery && f.context == RustWire::CTX_RESPONSE && l.initiator) {
        uint8_t pt[RS_HANDHELD_LINK_MDU]; size_t length = 0;
        if (rs_handheld_rns_link_decrypt(l.sessionKey, f.payload, f.payload_len,
                pt, sizeof pt, &length) == RS_HANDHELD_OK &&
            completeResponse(l.iface, l.linkId, pt, length)) credit();
        return;
    }
    if (l.owner == Owner::Rrc) {
        if (f.context == RustWire::CTX_NONE && l.identified && _rrcSink) {
            uint8_t plaintext[RS_HANDHELD_LINK_MDU]; size_t length = 0;
            if (rs_handheld_rns_link_decrypt(l.sessionKey, f.payload, f.payload_len,
                plaintext, sizeof plaintext, &length) == RS_HANDHELD_OK) {
                credit();
                _rrcSink->onRrcPacket(handle(l), plaintext, length, f.packet_hash);
            }
        }
        return;
    }
    if (f.context == RustWire::CTX_NONE) {

        uint8_t pt[RS_HANDHELD_LINK_MDU + 32];
        size_t ptLen = 0;
        if (rs_handheld_rns_link_decrypt(l.sessionKey, f.payload, f.payload_len, pt, sizeof(pt),
                                         &ptLen) == RS_HANDHELD_OK &&
            _d.lxmf) {
            credit();
            RustIncomingDelivery::ReceiptSeed seed;
            uint8_t raw[128]; size_t rawLen = 0;
            if (!l.initiator) {
                uint8_t proof[RS_HANDHELD_PROOF_MAX]; size_t proofLen = 0;
                if (rs_handheld_rns_proof_build(_d.ctx, f.packet_hash, 0, proof,
                    sizeof(proof), &proofLen) != RS_HANDHELD_OK ||
                    rs_handheld_rns_packet_build(0, RustWire::PT_PROOF, RustWire::DT_LINK,
                    RustWire::CTX_NONE, nullptr, l.linkId, proof, proofLen, raw, sizeof(raw),
                    &rawLen) != RS_HANDHELD_OK || !rawLen) return;
            }

            if (!_d.lxmf->incoming().captureSeed(seed,
                l.initiator ? RustIncomingDelivery::Kind::NoProof : RustIncomingDelivery::Kind::LinkPacket,
                l.iface, raw, rawLen, l.linkId)) return;
            _d.lxmf->onDirectPayload(pt, ptLen, seed);
        }
    }
}

void RustLinkManager::onLocalFrame(const rs_handheld_local_frame_t& f, uint8_t ifaceId) {

    if (f.packet_type == RustWire::PT_LINKREQUEST) {
        onLinkRequest(f, ifaceId);
        return;
    }

    if (f.packet_type == RustWire::PT_PROOF && f.context == RustWire::CTX_LINKPROOF) {
        auto* l=findByLinkId(f.destination_hash);
        if(l && l->owner==Owner::Rrc && l->iface==ifaceId && _rrcSink && _d.pump &&
           _d.pump->interfaceGeneration(ifaceId)==l->interfaceGeneration && rrcIdentified(handle(*l)))
            _rrcSink->onRrcProof(handle(*l),f.payload,f.payload_len,l->pubkey);
        return;
    }
    if (f.packet_type == RustWire::PT_PROOF && f.context == RustWire::CTX_LRPROOF) {
        Link* l = findByLinkId(f.destination_hash);
        if (l && l->iface == ifaceId && (l->owner == Owner::Delivery ||
            (_d.pump && _d.pump->interfaceGeneration(ifaceId) == l->interfaceGeneration)) && l->initiator && l->state == State::InitRequested)
            onLrProof(*l, f);
        return;
    }

    if (f.packet_type == RustWire::PT_PROOF && f.context == RustWire::CTX_RESOURCE_PRF) {
        Link* l = findByLinkId(f.destination_hash);
        if (l && l->iface == ifaceId && (l->owner == Owner::Delivery ||
            (_d.pump && _d.pump->interfaceGeneration(ifaceId) == l->interfaceGeneration))) onLinkData(*l, f);
        return;
    }

    if (f.packet_type == RustWire::PT_DATA) {
        Link* l = findByLinkId(f.destination_hash);
        if (l && l->iface == ifaceId && (l->owner == Owner::Delivery ||
            (_d.pump && _d.pump->interfaceGeneration(ifaceId) == l->interfaceGeneration))) onLinkData(*l, f);
    }
}

bool RustLinkManager::sendLinkData(const uint8_t dest[16], const uint8_t* plaintext, size_t len,
                                   uint8_t* outHash) {
    uint8_t raw[500]; size_t rawLength = 0;
    if (!buildLinkDataPacket(dest, plaintext, len, raw, sizeof(raw), rawLength)) return false;
    if (outHash) rs_handheld_rns_packet_hash(raw, rawLength, 0, outHash);
    return _d.pump && _d.pump->sendTo(activeLinkIface(dest), raw, rawLength);
}

bool RustLinkManager::buildLinkDataPacket(const uint8_t dest[16], const uint8_t* plaintext, size_t len,
    uint8_t* raw, size_t capacity, size_t& rawLength) {
    return buildLinkPacket(dest, RustWire::CTX_NONE, plaintext, len, raw, capacity, rawLength);
}

bool RustLinkManager::buildLinkPacket(const uint8_t dest[16], uint8_t context,
    const uint8_t* plaintext, size_t len, uint8_t* raw, size_t capacity, size_t& rawLength) {
    rawLength = 0;
    Link* l = findByDest(dest);
    return l && buildLinkPacket(*l, context, plaintext, len, raw, capacity, rawLength);
}

bool RustLinkManager::buildLinkPacket(Link& link, uint8_t context,
    const uint8_t* plaintext, size_t len, uint8_t* raw, size_t capacity, size_t& rawLength) {
    rawLength = 0;
    Link* l = &link;
    if (l->state != State::Active || !l->haveKey) return false;
    uint8_t iv[16];
    RustEntropy::fill(iv, sizeof(iv));
    uint8_t enc[RS_HANDHELD_LINK_MDU + 64];
    size_t encLen = 0;
    if (rs_handheld_rns_link_encrypt(l->sessionKey, plaintext, len, iv, enc, sizeof(enc), &encLen) !=
        RS_HANDHELD_OK) {
        return false;
    }
    return rs_handheld_rns_packet_build(0, RustWire::PT_DATA, RustWire::DT_LINK, context,
        nullptr, l->linkId, enc, encLen, raw, capacity, &rawLength) == RS_HANDHELD_OK && rawLength;
}

bool RustLinkManager::identify(Link& link) {
    if (link.state != State::Active || !link.initiator || !_d.pump) return false;
    if (link.identified) return true;
    uint8_t plaintext[128], raw[500]; size_t length = 0;
    if (rs_handheld_rns_link_identify(_d.ctx, link.linkId, plaintext) != RS_HANDHELD_OK ||
        !buildLinkPacket(link.peerDest, RustWire::CTX_LINKIDENTIFY, plaintext, sizeof plaintext,
                         raw, sizeof raw, length)) return false;
    const auto generation = _generations[&link - _links];
    handheld::TxLease lease;
    if (!_d.pump->captureLeaseAt(link.iface, raw, length, _request.bornMs, _request.waitMs, lease)) return false;
    lease.setReceipt({_request.sequence, IdentifyReceiptSlot});
    const auto offer = _d.pump->offerReceipt(raw, length, lease);
    return (offer == handheld::TxOffer::Started || offer == handheld::TxOffer::Queued) &&
        generation == _generations[&link - _links] && link.state == State::Active;
}

bool RustLinkManager::startGet(const uint8_t dest[16], uint8_t operation, const uint8_t* transientId,
                              uint16_t limitBytes, RequestSink& sink, uint32_t timeoutMs) {
    if (_request.sink || _requestSequence == UINT32_MAX || !timeoutMs || !_d.pump) return false;
    Link* link = findByDest(dest);
    if (!link || link->state != State::Active || !link->initiator) return false;
    uint8_t plaintext[96], raw[500], hash[32]; size_t length = 0, rawLength = 0;
    const uint64_t now = _d.clock ? _d.clock->nowMs() : uint64_t(millis());
    const auto epoch = RustClock::epochSecs();
    if (rs_handheld_lxmf_get_request(epoch ? double(epoch) : double(now) / 1000.0, operation,
        transientId, limitBytes, plaintext, sizeof plaintext, &length) != RS_HANDHELD_OK ||
        !buildLinkPacket(dest, RustWire::CTX_REQUEST, plaintext, length, raw, sizeof raw, rawLength) ||
        rs_handheld_rns_packet_hash(raw, rawLength, 0, hash) != RS_HANDHELD_OK) return false;
    handheld::TxLease lease;
    if (!_d.pump->captureLeaseAt(link->iface, raw, rawLength, now, timeoutMs, lease)) return false;
    const auto sequence = ++_requestSequence;
    _request = {};
    _request.sink = &sink; _request.sequence = sequence;
    _request.bornMs = now; _request.waitMs = timeoutMs;
    _request.slot = uint8_t(link - _links); _request.iface = link->iface;
    _request.linkGeneration = _generations[_request.slot];
    _request.interfaceGeneration = _d.pump->interfaceGeneration(link->iface);
    memcpy(_request.id, hash, 16);
    if (!identify(*link) || _request.sequence != sequence) {
        if (_request.sequence == sequence) _request = {};
        return false;
    }
    lease.setReceipt({sequence, RequestReceiptSlot});
    const auto offer = _d.pump->offerReceipt(raw, rawLength, lease);
    const bool admitted = offer == handheld::TxOffer::Started || offer == handheld::TxOffer::Queued;
    if (!admitted && _request.sequence == sequence) _request = {};
    return admitted;
}

bool RustLinkManager::requestLive() const {
    if (!_request.sink || !_d.pump || !receiptLive(_request.slot, _request.linkGeneration, _request.iface) ||
        !_request.interfaceGeneration || _d.pump->interfaceGeneration(_request.iface) != _request.interfaceGeneration)
        return false;
    const auto now = _d.clock ? _d.clock->nowMs() : uint64_t(millis());
    return now >= _request.bornMs && now - _request.bornMs < _request.waitMs;
}

bool RustLinkManager::requestReceipt(handheld::TxReceipt receipt, handheld::TxReceiptEvent event) {
    const bool identify = receipt.slot == IdentifyReceiptSlot;
    if ((!identify && receipt.slot != RequestReceiptSlot) || !_request.sink || receipt.generation != _request.sequence)
        return false;
    if (event == handheld::TxReceiptEvent::Validate) return !_request.started && requestLive() &&
        (!identify || !_links[_request.slot].identified);
    if (event == handheld::TxReceiptEvent::Started) {
        if (identify) _links[_request.slot].identified = true;
        else _request.started = true;
    } else failRequest(RequestError::Timeout);
    return true;
}

void RustLinkManager::cancelRequest(RequestSink& sink) {
    if (_request.sink == &sink) _request = {};
}

void RustLinkManager::failRequest(RequestError error) {
    auto* sink = _request.sink;
    _request = {};
    if (sink) sink->onLinkRequestFailed(error);
}

bool RustLinkManager::responseId(uint8_t iface, const uint8_t linkId[16], uint8_t out[16]) const {
    if (!_request.started || !requestLive() || _request.iface != iface || memcmp(_links[_request.slot].linkId, linkId, 16)) return false;
    memcpy(out, _request.id, 16);
    return true;
}

bool RustLinkManager::completeResponse(uint8_t iface, const uint8_t linkId[16], const uint8_t* data, size_t length) {
    uint8_t expected[16]; size_t offset = 0, valueLength = 0;
    if (!responseId(iface, linkId, expected) ||
        rs_handheld_lxmf_response_view(data, length, expected, &offset, &valueLength) != RS_HANDHELD_OK) return false;
    auto* sink = _request.sink;
    _request = {};
    sink->onLinkResponse(data + offset, valueLength);
    return true;
}

void RustLinkManager::failResponse(uint8_t iface, const uint8_t linkId[16], const uint8_t requestId[16], RequestError error) {
    uint8_t expected[16];
    if (responseId(iface, linkId, expected) && !memcmp(expected, requestId, 16)) failRequest(error);
}

const uint8_t* RustLinkManager::activeLinkKey(const uint8_t dest[16]) const {
    for (const auto& l : _links) {
        if (l.owner == Owner::Delivery && l.state == State::Active && l.haveKey && memcmp(l.peerDest, dest, 16) == 0)
            return l.sessionKey;
    }
    return nullptr;
}

const uint8_t* RustLinkManager::activeLinkId(const uint8_t dest[16]) const {
    for (const auto& l : _links) {
        if (l.owner == Owner::Delivery && l.state == State::Active && memcmp(l.peerDest, dest, 16) == 0) return l.linkId;
    }
    return nullptr;
}

uint8_t RustLinkManager::activeLinkIface(const uint8_t dest[16]) const {
    for (const auto& l : _links) {
        if (l.owner == Owner::Delivery && l.state == State::Active && memcmp(l.peerDest, dest, 16) == 0) return l.iface;
    }
    return UINT8_MAX;
}

bool RustLinkManager::linkActive(const uint8_t dest[16]) const {
    return activeLinkId(dest) != nullptr;
}

size_t RustLinkManager::activeCount() const {
    size_t n = 0;
    for (const auto& l : _links)
        if (l.state == State::Active) n++;
    return n;
}

void RustLinkManager::loop() {
    if (_request.sink && !requestLive()) failRequest(RequestError::Timeout);
    if (_rrcTx.sequence && !rrcTxLive()) rrcReceipt({_rrcTx.sequence, RrcReceiptSlot}, handheld::TxReceiptEvent::Dropped);
    if (_voiceTx.sequence && !voiceTxLive()) voiceReceipt({_voiceTx.sequence, VoiceReceiptSlot}, handheld::TxReceiptEvent::Dropped);
    uint32_t now = uint32_t(millis());
    for (auto& l : _links) {
        if (l.owner != Owner::Delivery && l.state != State::Free && l.state != State::Closed &&
            (!_d.pump || !l.interfaceGeneration || _d.pump->interfaceGeneration(l.iface) != l.interfaceGeneration)) {
            closeLink(l); continue;
        }
        if (l.owner == Owner::Rrc && l.initiator && (l.state == State::Active || l.state == State::Stale)) {
            pollRrcKeepalive(l, uint32_t(millis()));
            continue;
        }
        if (l.state == State::Active || l.state == State::Stale || l.state == State::RespPending)
            retryKeepalive(l);
        if (l.state == State::Active) {

            if (now - l.lastInboundMs >= l.keepaliveMs) {

                const uint64_t clockNow = _d.clock ? _d.clock->nowMs() : uint64_t(now);
                if (l.initiator && !l.keepalivePending &&
                    now - l.lastKeepaliveSentMs >= l.keepaliveMs &&
                    (!l.keepaliveAttempted || (clockNow >= l.keepaliveBornMs &&
                     clockNow - l.keepaliveBornMs >= l.keepaliveMs))) {
                    queueKeepalive(l);
                    retryKeepalive(l);
                }
                if (now - l.lastInboundMs >= l.staleTimeMs) {
                    l.state = State::Stale;
                    l.staleSinceMs = now;
                    Serial.println("[RUST-LINK] link stale");
                }
            }
        } else if (l.state == State::Stale) {

            if (uint32_t(now - l.staleSinceMs) >= l.staleGraceMs) {
                sendTeardown(l);
                Serial.println("[RUST-LINK] link stale; closing");
                closeLink(l);
            }
        } else if (l.state == State::RespPending) {

            uint32_t timeout = l.owner == Owner::Voice ? 30000 :
                ESTABLISHMENT_TIMEOUT_PER_HOP_MS * (l.hops < 1 ? 1 : l.hops) + KEEPALIVE_MS;
            if (now - l.requestMs > timeout) {
                Serial.println("[RUST-LINK] responder link never activated; closing");
                closeLink(l);
            }
        } else if (l.state == State::InitRequested && !l.stamping) {
            if (now - l.requestMs > l.establishmentTimeoutMs) {
                Serial.println("[RUST-LINK] link establishment timed out");
                failSetup(l);
            }
        }
    }
    pollStamps();
}

const RustLinkManager::Link* RustLinkManager::rrcLink(Handle h) const {
    if (!h.valid() || _generations[h.slot] != h.generation) return nullptr;
    const auto& l = _links[h.slot];
    if (l.owner != Owner::Rrc || !l.initiator || l.state == State::Closed || l.state == State::Free ||
        !_d.pump || !l.interfaceGeneration || _d.pump->interfaceGeneration(l.iface) != l.interfaceGeneration)
        return nullptr;
    return &l;
}

RustLinkManager::Link* RustLinkManager::rrcLink(Handle h) {
    return const_cast<Link*>(static_cast<const RustLinkManager*>(this)->rrcLink(h));
}

bool RustLinkManager::openRrc(const uint8_t dest[16], const uint8_t pubkey[64],
                             const rs_handheld_route_t& route, Handle& out) {
    out = {};
    if (!_rrcSink) return false;

    for (const auto& l : _links)
        if (l.owner == Owner::Rrc && l.state != State::Free && l.state != State::Closed &&
            memcmp(l.peerDest, dest, 16)) return false;
    ensureOwnedLink(dest, pubkey, route, Owner::Rrc);
    auto* l = findByDest(dest, Owner::Rrc);
    if (!l) return false;
    out = handle(*l);
    return rrcActive(out);
}

RustLinkManager::Handle RustLinkManager::prepareRrcIp(Handle current, const uint8_t pubkey[64],
                                                     const rs_handheld_route_t& route) {
    const auto* old = rrcLink(current);
    if (!old || !rrcIdentified(current) || !_rrcSink || _rrcTx.sequence ||
        old->iface != RustInterfacePump::LORA_IFACE_ID || memcmp(old->pubkey, pubkey, 64) ||
        route.kind != RS_HANDHELD_ROUTE_DIRECT || route.interface_id < RustInterfacePump::TCP_IFACE_BASE ||
        route.interface_id > RustInterfacePump::WIFI_AP_IFACE_ID || !_d.pump->interfaceGeneration(route.interface_id) ||
        _request.sink || (_d.resources && _d.resources->activeTransfers())) return {};

    // Keep a free slot for incoming traffic and never evict a pending responder.
    size_t available = 0;
    for (const auto& link : _links) {
        if (link.state == State::Closed || link.state == State::Free) {
            if (_generations[&link - _links] != UINT32_MAX) ++available;
        } else if (link.owner == Owner::Voice || (link.owner == Owner::Rrc && &link != old)) return {};
    }
    if (available < 2) return {};
    auto* candidate = allocLink(false);
    if (!startOwnedLink(candidate, old->peerDest, old->pubkey, route, Owner::Rrc)) return {};
    return handle(*candidate);
}

bool RustLinkManager::rrcActive(Handle h) const {
    const auto* l = rrcLink(h);
    return l && l->state == State::Active && l->haveKey;
}

bool RustLinkManager::rrcIdentified(Handle h) const {
    const auto* l = rrcLink(h);
    return rrcActive(h) && l->identified;
}

bool RustLinkManager::offerRrc(Handle h, bool identify, const uint8_t* plaintext, size_t length,
                              uint32_t token, uint64_t born, uint32_t wait,uint8_t* hash) {
    auto* l = rrcLink(h);
    if (!l || !rrcActive(h) || _rrcTx.sequence || _rrcSequence == UINT32_MAX || !wait ||
        (!identify && !l->identified)) return false;
    uint8_t raw[500]; size_t rawLength = 0;
    if (!buildLinkPacket(*l, identify ? RustWire::CTX_LINKIDENTIFY : RustWire::CTX_NONE,
        plaintext, length, raw, sizeof raw, rawLength)) return false;
    handheld::TxLease lease;
    if (!_d.pump->captureLeaseAt(l->iface, raw, rawLength, born, wait, lease)) return false;
    if(hash && rs_handheld_rns_packet_hash(raw,rawLength,0,hash)!=RS_HANDHELD_OK) return false;
    const auto sequence = ++_rrcSequence;
    _rrcTx = {h, born, wait, sequence, token, identify};
    lease.setReceipt({sequence, RrcReceiptSlot});
    const auto offered = _d.pump->offerReceipt(raw, rawLength, lease);
    const bool accepted = offered == handheld::TxOffer::Started || offered == handheld::TxOffer::Queued;
    if (!accepted && _rrcTx.sequence == sequence) _rrcTx = {};
    return accepted;
}

bool RustLinkManager::identifyRrc(Handle h, uint64_t born, uint32_t wait) {
    if (rrcIdentified(h)) return true;
    auto* l = rrcLink(h);
    if (!l || !rrcActive(h)) return false;
    uint8_t plaintext[128];
    if (rs_handheld_rns_link_identify(_d.ctx, l->linkId, plaintext) != RS_HANDHELD_OK) return false;
    return offerRrc(h, true, plaintext, sizeof plaintext, 0, born, wait);
}

bool RustLinkManager::sendRrc(Handle h, const uint8_t* plaintext, size_t length,
                             uint32_t token, uint64_t born, uint32_t wait,uint8_t* hash) {
    return offerRrc(h, false, plaintext, length, token, born, wait,hash);
}

double RustLinkManager::rrcRtt(Handle h) const {
    const auto* l=rrcLink(h);
    return l?l->rttSecs:0;
}

bool RustLinkManager::rrcTxLive() const {
    if (!_rrcTx.sequence || !rrcActive(_rrcTx.link)) return false;
    const uint64_t now = _d.clock ? _d.clock->nowMs() : uint64_t(millis());
    return now >= _rrcTx.bornMs && now - _rrcTx.bornMs < _rrcTx.waitMs;
}

bool RustLinkManager::rrcReceipt(handheld::TxReceipt receipt, handheld::TxReceiptEvent event) {
    if (receipt.slot != RrcReceiptSlot || !_rrcTx.sequence || receipt.generation != _rrcTx.sequence) return false;
    if (event == handheld::TxReceiptEvent::Validate) return rrcTxLive();
    const auto tx = _rrcTx;
    const bool started = event == handheld::TxReceiptEvent::Started && rrcTxLive();
    _rrcTx = {};
    if (tx.identify) {
        if (started) _links[tx.link.slot].identified = true;
    } else if (_rrcSink) _rrcSink->onRrcTransmit(tx.link, tx.token, started);
    return true;
}

bool RustLinkManager::rrcResource(uint8_t iface,const uint8_t* linkId,const uint8_t* data,size_t size,bool deliver) {
    if(!_rrcSink) return false;
    for(auto& l:_links) if(l.owner==Owner::Rrc && l.iface==iface && l.identified &&
        !memcmp(linkId,l.linkId,16) && rrcActive(handle(l)))
        return _rrcSink->onRrcResource(handle(l),data,size,deliver);
    return false;
}

bool RustLinkManager::proveRrc(Handle h, const uint8_t packetHash[32]) {
    auto* l = rrcLink(h);
    if (!l || !rrcActive(h) || !l->identified) return false;
    uint8_t proof[RS_HANDHELD_PROOF_MAX]; size_t length = 0;
    if (rs_handheld_rns_link_packet_proof(l->signingSeed, packetHash, proof, sizeof proof, &length) != RS_HANDHELD_OK)
        return false;
    return frameToDest(l->iface, l->linkId, 0, nullptr, RustWire::PT_PROOF,
                       RustWire::DT_LINK, RustWire::CTX_LINKPROOF, proof, length);
}

void RustLinkManager::closeRrc(Handle h) {

    if (!h.valid() || _generations[h.slot] != h.generation) return;
    auto& l = _links[h.slot];
    if (l.owner != Owner::Rrc || l.state == State::Closed || l.state == State::Free) return;
    if (rrcActive(h)) sendTeardown(l);
    closeLink(l);
}

const RustLinkManager::Link* RustLinkManager::voiceLink(Handle h) const {
    if (!h.valid() || _generations[h.slot] != h.generation) return nullptr;
    const auto& l = _links[h.slot];
    if (l.owner != Owner::Voice || l.state == State::Closed || l.state == State::Free ||
        !_d.pump || !l.interfaceGeneration || _d.pump->interfaceGeneration(l.iface) != l.interfaceGeneration)
        return nullptr;
    return &l;
}
RustLinkManager::Link* RustLinkManager::voiceLink(Handle h) {
    return const_cast<Link*>(static_cast<const RustLinkManager*>(this)->voiceLink(h));
}
bool RustLinkManager::voiceActive(Handle h) const {
    const auto* l = voiceLink(h);
    return l && l->state == State::Active && l->haveKey;
}
bool RustLinkManager::voiceIdentified(Handle h) const {
    const auto* l = voiceLink(h);
    return voiceActive(h) && l->identified;
}
bool RustLinkManager::openVoice(const uint8_t dest[16], const uint8_t pubkey[64],
                               const rs_handheld_route_t& route, Handle& out) {
    out = {};
    if (!_voiceSink || !_d.pump || !_d.pump->interfaceGeneration(route.interface_id)) return false;
    uint8_t derived[16];
    if (rs_handheld_voice_destination(pubkey, derived) != RS_HANDHELD_OK || memcmp(derived, dest, 16)) return false;
    for (const auto& l : _links)
        if (l.owner == Owner::Voice && l.state != State::Free && l.state != State::Closed &&
            (!l.initiator || memcmp(l.peerDest, dest, 16))) return false;
    ensureOwnedLink(dest, pubkey, route, Owner::Voice);
    auto* l = findByDest(dest, Owner::Voice);
    if (!l) return false;
    out = handle(*l);
    return voiceActive(out);
}
bool RustLinkManager::offerVoice(Handle h, bool identify, const uint8_t* plaintext, size_t length,
                                uint32_t token, uint64_t born, uint32_t wait) {
    auto* l = voiceLink(h);
    if (!l || !voiceActive(h) || _voiceTx.sequence || _voiceSequence == UINT32_MAX || !wait ||
        (identify && !l->initiator) || (!identify && l->initiator && !l->identified)) return false;
    uint8_t raw[500]; size_t rawLength = 0;
    if (!buildLinkPacket(*l, identify ? RustWire::CTX_LINKIDENTIFY : RustWire::CTX_NONE,
                        plaintext, length, raw, sizeof raw, rawLength)) return false;
    handheld::TxLease lease;
    if (!_d.pump->captureLeaseAt(l->iface, raw, rawLength, born, wait, lease)) return false;
    const auto sequence = ++_voiceSequence;
    _voiceTx = {h, born, wait, sequence, token, identify};
    lease.setReceipt({sequence, VoiceReceiptSlot});
    const auto offered = _d.pump->offerReceipt(raw, rawLength, lease);
    const bool accepted = offered == handheld::TxOffer::Started || offered == handheld::TxOffer::Queued;
    if (!accepted && _voiceTx.sequence == sequence) _voiceTx = {};
    return accepted;
}
bool RustLinkManager::identifyVoice(Handle h, uint64_t born, uint32_t wait) {
    if (voiceIdentified(h)) return true;
    auto* l = voiceLink(h);
    if (!l || !voiceActive(h) || !l->initiator) return false;
    uint8_t plaintext[128];
    if (rs_handheld_rns_link_identify(_d.ctx, l->linkId, plaintext) != RS_HANDHELD_OK) return false;
    return offerVoice(h, true, plaintext, sizeof plaintext, 0, born, wait);
}
bool RustLinkManager::sendVoice(Handle h, const uint8_t* plaintext, size_t length,
                               uint32_t token, uint64_t born, uint32_t wait) {
    return offerVoice(h, false, plaintext, length, token, born, wait);
}
bool RustLinkManager::voiceTxLive() const {
    if (!_voiceTx.sequence || !voiceActive(_voiceTx.link)) return false;
    if ((_voiceTx.token & 0x80000000u) && (!_voiceSink || !_voiceSink->voiceMediaEligible(_voiceTx.link,_voiceTx.token))) return false;
    const uint64_t now = _d.clock ? _d.clock->nowMs() : uint64_t(millis());
    return now >= _voiceTx.bornMs && now - _voiceTx.bornMs < _voiceTx.waitMs;
}
bool RustLinkManager::voiceReceipt(handheld::TxReceipt receipt, handheld::TxReceiptEvent event) {
    if (receipt.slot != VoiceReceiptSlot || !_voiceTx.sequence || receipt.generation != _voiceTx.sequence) return false;
    if (event == handheld::TxReceiptEvent::Validate) return voiceTxLive();
    const auto tx = _voiceTx;
    const bool started = event == handheld::TxReceiptEvent::Started && voiceTxLive();
    _voiceTx = {};
    if (tx.identify) { if (started) _links[tx.link.slot].identified = true; }
    else if (_voiceSink) _voiceSink->onVoiceTransmit(tx.link, tx.token, started);
    return true;
}
void RustLinkManager::cancelVoiceMedia(Handle h) {
    if (_voiceTx.link.slot == h.slot && _voiceTx.link.generation == h.generation && (_voiceTx.token & 0x80000000u))
        voiceReceipt({_voiceTx.sequence, VoiceReceiptSlot}, handheld::TxReceiptEvent::Dropped);
}
void RustLinkManager::closeVoice(Handle h) {
    if (!h.valid() || _generations[h.slot] != h.generation) return;
    auto& l = _links[h.slot];
    if (l.owner != Owner::Voice || l.state == State::Closed || l.state == State::Free) return;
    if (voiceActive(h)) sendTeardown(l);
    closeLink(l);
}
