#pragma once

#include <stdint.h>

#include "protocol/RustKeyMap.h"
#include "protocol/RustRatchetStore.h"
#include "ratspeak_protocol.h"

class RustAnnouncePolicy {
public:
    static bool accept(rs_handheld_rns_t* ctx, RustKeyMap& keymap, RustRatchetStore& ratchets,
                       const rs_handheld_announce_event_t& event, uint64_t wallSecs,
                       uint64_t uptimeMs) {
        if (!keymap.learn(event.destination_hash, event.public_key, uptimeMs)) return false;
        keymap.learnCost(event, wallSecs, uptimeMs);
        if (event.has_ratchet) {
            ratchets.rememberPeer(ctx, event.destination_hash, event.ratchet, wallSecs, uptimeMs);
        }
        return true;
    }
};
