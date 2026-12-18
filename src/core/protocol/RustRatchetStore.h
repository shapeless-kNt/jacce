#pragma once

#include <stddef.h>
#include <stdint.h>
#include "ratspeak_protocol.h"

class FlashStore;

class RustRatchetStore {
public:
    enum class AnnounceMode : uint8_t {
        Deferred,
        BaseKey,
        Ratcheted,
    };

    void begin(FlashStore* flash, rs_handheld_rns_t* ctx, const uint8_t identityHash[16],
               uint64_t wallSecs, uint64_t uptimeMs);

    AnnounceMode prepareAnnounce(rs_handheld_rns_t* ctx, uint64_t wallSecs, uint64_t uptimeMs,
                                 uint64_t& outWireValue, uint8_t outPub[32]);

    bool rememberPeer(rs_handheld_rns_t* ctx, const uint8_t destinationHash[16],
                      const uint8_t ratchet[32], uint64_t wallSecs, uint64_t uptimeMs);

    bool flushPeers(rs_handheld_rns_t* ctx, uint32_t nowMs, bool force);

    bool ringReady() const { return (_flags & HAVE_PUB) != 0; }

private:
    static constexpr uint8_t HAVE_PUB = 1;
    static constexpr uint8_t PEERS_DIRTY = 2;
    enum class PreparedKind : uint8_t { Ring = 4, AnnounceState = 8, Peers = 16 };

    bool restoreRing(rs_handheld_rns_t* ctx);
    bool restoreAnnounceState(rs_handheld_rns_t* ctx);
    bool restorePeers(rs_handheld_rns_t* ctx, uint64_t wallSecs, uint64_t uptimeMs);
    bool writePreparedAndCommit(rs_handheld_rns_t* ctx, const char* path, size_t len,
                                PreparedKind kind, uint64_t& outWireValue,
                                uint8_t outPub[32]);
    bool quarantine(const char* path, const char* label, PreparedKind kind);
    static void secureZero(uint8_t* data, size_t len);
    static uint64_t fingerprint(const uint8_t* data, size_t len);

    FlashStore* _flash = nullptr;

    char _ringPath[64] = {};
    char _announceStatePath[64] = {};
    uint8_t _persistedPub[32] = {};

    uint8_t _blob[RS_HANDHELD_RATCHET_RING_BLOB_MAX] = {};

    uint8_t _flags = 0;
    uint32_t _lastPeerSaveMs = 0;

    static constexpr uint32_t PEER_SAVE_INTERVAL_MS = 60000;

    static constexpr const char* PATH_PEERS = "/transport/peer_ratchets.bin";
};
