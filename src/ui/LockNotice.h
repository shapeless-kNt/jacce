#pragma once

#include "Model.h"

namespace jacce::ui::locknotice {

enum class Type : uint8_t { None, Sms, Lxmf, Room, Missed };

// Keep identifiers, never a pointer into backend-owned vectors, a copy of
// the preview, or a request to open whichever message happens to be newest.
struct Target {
    Type type = Type::None;
    uint32_t conv = 0, msg = 0;
    int64_t time = 0;
    bool lxmf_preview = false;
    std::string room, hub;
};

inline bool enabled(const model::Model& m) {
    return m.settings.lock_preview == model::LockPreview::Count ||
           m.settings.lock_preview == model::LockPreview::Full;
}

inline bool incoming(const model::Message& msg) {
    return msg.id && !msg.direct_read && !msg.outgoing && msg.state == model::Delivery::Received &&
           (!msg.lxmf_counter || msg.lxmf_unread);
}

inline const model::Message* unread(const model::Conversation& conv, const Target& target) {
    if (conv.id != target.conv || (conv.kind == model::Kind::Sms) != (target.type == Type::Sms)) return nullptr;
    unsigned remaining = conv.unread;
    for (auto it = conv.messages.rbegin(); it != conv.messages.rend() && remaining; ++it) {
        if (!incoming(*it)) continue;
        if (it->id == target.msg && it->time == target.time) return &*it;
        --remaining;
    }
    return nullptr;
}

struct Notice {
    Target target;
    uint32_t count = 0;
    const model::Conversation* conversation = nullptr;
    const model::Message* message = nullptr;
};

inline Notice current(const model::Model& m) {
    Notice result;
    if (!enabled(m)) return result;
    auto& t = result.target;
    const bool showPhone = m.features.cellular && m.settings.lteMode() != model::LteMode::Data;
    for (const auto& c : m.conversations) {
        if (!c.id || !c.unread || (c.kind == model::Kind::Sms && !showPhone)) continue;
        result.count += c.unread;
        // A list preview can be outgoing even if earlier messages await
        // reading. Keep a conversation target but never preview that reply.
        if (t.type == Type::None) {
            t.type = c.kind == model::Kind::Sms ? Type::Sms : Type::Lxmf;
            t.conv = c.id;
        }
        for (auto it = c.messages.rbegin(); it != c.messages.rend(); ++it) {
            if (!incoming(*it)) continue;
            if (!result.message || it->time > t.time || (it->time == t.time && it->id > t.msg)) {
                t.type = c.kind == model::Kind::Sms ? Type::Sms : Type::Lxmf;
                t.conv = c.id;
                t.msg = it->id;
                t.time = it->time;
                t.lxmf_preview = c.kind == model::Kind::Lxmf && it->lxmf_preview;
                result.conversation = &c;
                result.message = &*it;
            }
            break;
        }
    }
    for (const auto& room : m.rrc.rooms) {
        if (room.muted || !room.unread || room.name.empty()) continue;
        result.count += room.unread;
        if (t.type == Type::None) {
            t.type = Type::Room;
            t.room = room.name;
            t.hub = m.rrc.hub;
        }
    }
    if (showPhone && !result.count && (result.count = m.missedCalls())) t.type = Type::Missed;
    return result;
}

} // namespace jacce::ui::locknotice
