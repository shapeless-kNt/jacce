#include "app/RrcBridge.h"

#include <Arduino.h>
#include <Preferences.h>

#include <algorithm>
#include <cstring>

#include "Text.h"
#include "app/Mesh.h"
#include "protocol/RrcReadCursor.h"
#include "protocol/RrcTypes.h"
#include "protocol/RrcHubText.h"
#include "runtime/ServiceClient.h"
#include "storage/Hex.h"
#include "storage/RrcRecord.h"

namespace jacce::fw {
namespace {

namespace core = handheld::rrc;
using handheld::Outcome;
using handheld::Result;

constexpr const char* kNs = "jacce_rrc";
constexpr uint32_t kHubsEveryMs = 5000;
constexpr uint8_t kMaxAttempts = 3;

bool due(uint32_t now, uint32_t deadline) { return !deadline || int32_t(now - deadline) >= 0; }

std::string hex16(const uint8_t id[16]) {
    char out[33];
    handheld::storage::encodeHex(id, 16, out);
    return out;
}

bool parse16(const std::string& hex, uint8_t out[16]) {
    return hex.size() == 32 && handheld::storage::decodeHex(hex.data(), 32, out, 16);
}

std::string clean(const char* s, size_t max) { return text::sanitizeUntrusted(std::string(s, strnlen(s, max)), max); }

const char* routeName(core::HubRoute r) {
    switch (r) {
    case core::HubRoute::LoRa: return "LoRa";
    case core::HubRoute::Tcp: return "TCP";
    case core::HubRoute::LocalWifi: return "LAN";
    case core::HubRoute::AccessPoint: return "AP";
    default: return "";
    }
}

model::Delivery lineState(uint8_t status) {
    using S = handheld::storage::rrc::Status;
    switch (S(status)) {
    case S::Received: return model::Delivery::Received;
    case S::Pending: return model::Delivery::Sending;
    case S::Unconfirmed:
    case S::Transmitted: return model::Delivery::Sent;
    case S::Confirmed: return model::Delivery::Delivered;
    case S::Failed: return model::Delivery::Failed;
    }
    return model::Delivery::Sent;
}

handheld::ServiceClient& client() { return mesh::client(); }

void signalRrc(std::vector<ui::Change>& out) {
    out.push_back({ui::Change::Rrc});
}

}

void RrcBridge::begin() {
    Preferences p;
    if (p.begin(kNs, false)) {
        if (p.isKey("hub")) p.remove("hub");
        p.end();
    }
}

// ServiceClient copies the room and body synchronously. Keep the explicit
// byte count for the body, even when it contains a zero byte.
void RrcBridge::command(uint8_t action, const char* room, std::string_view body, bool track_send,
                        std::function<void()> refused) {
    if (!mesh::running()) return;
    const auto& s = client().status().rrc;
    core::Command c;
    c.action = core::Action(action);
    c.generation = s.generation;
    std::memcpy(c.hub, s.hub, 16);
    std::strncpy(c.room, room, sizeof c.room - 1);
    const uint32_t id = client().rrcCommand(
        c, reinterpret_cast<const uint8_t*>(body.data()), body.size(),
        [this, track_send, refused = std::move(refused)](const Result& r) {
            if (r.outcome == Outcome::Ok) return;
            // A generation change may also mark an accepted result stale.
            // Only recover text the service explicitly refused before saving.
            if (refused && (r.next != uint32_t(core::Code::Ok) || r.txSuppressed ||
                r.outcome == Outcome::NotReady || r.outcome == Outcome::Invalid)) refused();
            if (track_send && r.revision && r.revision != send_id_) return;
            error_ = core::codeName(core::Code(r.next));
            if (error_.empty()) error_ = "Hub action failed";
            if (track_send) send_done_ = true;
        },
        true);
    if (!id) {
        error_ = "Busy; try again";
        if (track_send) send_done_ = true;
    } else if (track_send) {
        send_id_ = id;
    }
}

void RrcBridge::connect(const std::string& hub, std::function<void(bool)> done) {
    if (hub.empty()) {
        command(uint8_t(core::Action::Disconnect), "", "");
        return;
    }
    uint8_t addr[16];
    if (!parse16(hub, addr) || !mesh::running()) { if(done)done(false); return; }
    core::Command c;
    c.action = core::Action::Connect;
    c.generation = client().status().rrc.generation;
    std::memcpy(c.hub, addr, 16);
    const auto request = client().rrcCommand(c, nullptr, 0, [this,done](const Result& r) {
        if (done) done(r.outcome == Outcome::Ok);
        else if (r.outcome != Outcome::Ok) error_ = core::codeName(core::Code(r.next));
    }, true);
    if (!request) {
        if (done) done(false);
        else error_ = "Busy; try again";
    }
}

void RrcBridge::saveHub(const std::string& hub, bool saved,std::function<void(bool)> done) {
    uint8_t addr[16];
    if (!parse16(hub, addr) || !mesh::running()) {if(done)done(false);return;}
    core::Command c;
    c.action = saved ? core::Action::SaveHub : core::Action::ForgetHub;
    c.generation = client().status().rrc.generation;
    std::memcpy(c.hub, addr, 16);
    auto request=client().rrcCommand(c, nullptr, 0, [this,done](const Result& r) {
        if (r.outcome != Outcome::Ok) error_ = core::codeName(core::Code(r.next));
        hubs_wanted_ = true;if(done)done(r.outcome==Outcome::Ok);
    }, true);if(!request&&done)done(false);
}

void RrcBridge::nickname(const std::string& nick) { command(uint8_t(core::Action::Nickname), "", nick); }
void RrcBridge::directory() { command(uint8_t(core::Action::Directory), "", ""); }
void RrcBridge::join(const std::string& room, bool j) {
    command(uint8_t(j ? core::Action::Join : core::Action::Leave), room.c_str(), "");
    rooms_wanted_ = true;
}

void RrcBridge::openRoom(const std::string& room) {
    if (room.empty() && room_.empty()) return;
    room_ = room;
    room_changed_ = true;
}

bool RrcBridge::latest() {
    if (!mesh::running() || !watching_ || !client().rrcHistory() || room_changed_ || page_pending_) return false;
    read_latest_ = page_pending_ = client().historyWindow().newest();
    return page_pending_;
}

void RrcBridge::page(bool older) {
    if (!mesh::running() || !watching_ || !client().rrcHistory() || room_changed_ || page_pending_) return;
    auto& h = client().historyWindow();
    page_pending_ = older ? h.older() : h.newer();
}

void RrcBridge::read(const std::string& room, uint32_t line_id) {
    if (room.empty() || room_changed_ || room != room_ || !watching_) return;
    displayed_ = line_id;
}

void RrcBridge::clearHistory(const std::string& room) {
    if (room.empty()) return;
    command(uint8_t(core::Action::ClearHistory), room.c_str(), "");
    rooms_wanted_ = true;
    Serial.println("[rrc] clear history asked");
}

void RrcBridge::commandFailed(const char* reason) {
    command_pending_ = false;
    command_error_ = reason && *reason ? reason : "Hub action failed";
    private_target_.clear();
    private_text_.clear();
}

void RrcBridge::queueReply(model::RrcLine line) {
    replies_.push_back(std::move(line));
}

// Read the source from the original record. Nicknames and their short
// identity suffixes are display strings, never destination addresses.
bool RrcBridge::author(uint32_t id, std::function<void(std::string,std::string)> done) {
    auto& c = client();
    if (!id || room_.empty() || c.historyWindow().loading() ||
        c.status().generation != identity_ || c.status().rrc.generation != generation_) return false;
    core::Conversation binding{};
    std::memcpy(binding.hub, c.status().rrc.hub, 16);
    std::strncpy(binding.room, room_.c_str(), sizeof binding.room - 1);
    return c.requestRrcDetail(binding, c.historyWindow().peer(), id,
        [this,id,view=view_,owner=identity_,gen=generation_,done=std::move(done)](
            const Result& result,const core::MessageDetail* rows,size_t count) {
            const auto& status=client().status();
            if(view!=view_ || owner!=status.generation || gen!=status.rrc.generation ||
               result.outcome!=Outcome::Ok || count!=1 || rows[0].counter!=id) return done({},{});
            const auto* source=rows[0].source;
            if(std::all_of(source,source+16,[](uint8_t b){return b==0;})) return done({},{});
            uint8_t address[16]{};
            const bool valid=!core::hubText::source(source,status.rrc.hub) &&
                rs_handheld_lxmf_destination_for_identity(source,address)==RS_HANDHELD_OK;
            done(hex16(source),valid?hex16(address):std::string{});
        }) != 0;
}

bool RrcBridge::resolve(const std::string& hub,const std::string& nick,std::function<void(std::string)> done) {
    if(!mesh::running() || !done || nick.empty() || nick.size()>32) return false;
    const auto& state=client().status();
    if(hub!=hex16(state.rrc.hub) || identity_!=state.generation || generation_!=state.rrc.generation) return false;
    return client().requestRrcPeople("",[hub,nick,gen=generation_,owner=identity_,done=std::move(done)](
            const Result& result,const core::PersonView* people,size_t count) {
        const auto& current=client().status();
        uint8_t target[16]{};
        if(result.outcome==Outcome::Ok && current.generation==owner && result.revision==gen &&
           current.rrc.generation==gen && hub==hex16(current.rrc.hub) &&
           core::uniqueRecipient(nick,people,count,target)) done(hex16(target));
        else done({});
    });
}

bool RrcBridge::queuedText(const std::string& hub, const std::string& room, const std::string& text,
                           std::function<void()> refused) {
    if (send_id_ || !mesh::running()) return false;
    // Direct posts name their room explicitly, even while the history viewer is switching.
    if (!refused && (room_changed_ || command_pending_)) return false;
    const auto& s=client().status().rrc;
    if(generation_!=s.generation || identity_!=client().status().generation || hub!=hex16(s.hub)) return false;
    const auto cmd=core::parseSlash(text,room);
    if (refused && cmd.kind!=core::SlashKind::Text) return false;
    if(cmd.kind==core::SlashKind::Private) {
        uint8_t recipient[16]{};
        if(!parse16(cmd.target,recipient)) return false;
        send(text);
    } else {
        if(!core::slash::validRoom(room) || (cmd.kind!=core::SlashKind::Text && cmd.kind!=core::SlashKind::Emote)) return false;
        bool action=cmd.kind==core::SlashKind::Emote;
        send_done_=false;
        command(uint8_t(action?core::Action::Emote:core::Action::Message),room.c_str(),action?cmd.body:text,
                true,std::move(refused));
    }
    return send_id_!=0;
}

void RrcBridge::send(const std::string& body) {
    using K = core::SlashKind;
    if (body.empty() || send_id_) return;
    auto cmd = core::parseSlash(body, room_);
    if (cmd.kind == K::Text) {
        if (room_.empty()) return;
        send_done_ = false;
        command(uint8_t(core::Action::Message), room_.c_str(), body, true);
        return;
    }
    if (command_pending_) return;
    if (cmd.kind == K::Invalid || cmd.kind == K::Local) return commandFailed("Invalid command. Try /help.");
    if (!mesh::running()) return commandFailed(core::codeName(core::Code::Offline));
    if (generation_ != client().status().rrc.generation || identity_ != client().status().generation)
        return commandFailed(core::codeName(core::Code::Stale));
    command_at_ = millis();
    command_after_ = UINT32_MAX;
    command_kind_ = cmd.kind;
    command_room_ = cmd.room;
    command_pending_ = true;
    members_requested_ = false;
    command_error_.clear();
    ++command_serial_;

    if (cmd.kind != K::Private) return submitSlash(cmd);
    uint8_t recipient[16]{};
    if (parse16(cmd.target, recipient)) return submitSlash(cmd, recipient);
    // Resolve only exact, unique nicknames within the current hub session.
    // The full identity is mandatory on the wire, never a nickname or prefix.
    if (!client().requestRrcPeople("", [this, serial = command_serial_, cmd = std::move(cmd)](
            const Result& result, const core::PersonView* people, size_t count) {
            if (serial != command_serial_ || !command_pending_) return;
            if (result.outcome != Outcome::Ok || result.revision != client().status().rrc.generation)
                return commandFailed(core::codeName(core::Code::Stale));
            uint8_t target[16]{};
            if (!core::uniqueRecipient(cmd.target, people, count, target))
                return commandFailed("Unknown or ambiguous nickname. Use the full 32-digit identity.");
            submitSlash(cmd, target);
        })) commandFailed(core::codeName(core::Code::Busy));
}

void RrcBridge::submitSlash(const core::SlashCommand& cmd, const uint8_t* recipient) {
    using K = core::SlashKind;
    using A = core::Action;
    const auto& s = client().status().rrc;
    if (s.generation != generation_ || identity_ != client().status().generation)
        return commandFailed(core::codeName(core::Code::Stale));
    core::Command wire;
    wire.generation = s.generation;
    std::memcpy(wire.hub, s.hub, 16);
    switch (cmd.kind) {
    case K::Who: wire.action = A::Who; break;
    case K::Join: wire.action = A::Join; break;
    case K::Leave: wire.action = A::Leave; break;
    case K::Directory:
        if (s.directoryPending) { command_after_ = reply_seen_; return; }
        wire.action = A::Directory;
        break;
    case K::Emote: wire.action = A::Emote; break;
    case K::Private:
        if (!recipient) return commandFailed("Invalid command. Try /help.");
        wire.action = A::PrivateNotice;
        std::memcpy(wire.participant, recipient, 16);
        break;
    case K::Topic: case K::Ping: case K::Hub: wire.action = A::Advanced; break;
    default: return commandFailed("Invalid command. Try /help.");
    }
    if (wire.action != A::Advanced && wire.action != A::PrivateNotice) {
        if (cmd.room.size() >= sizeof wire.room) return commandFailed(core::codeName(core::Code::TooLong));
        std::memcpy(wire.room, cmd.room.data(), cmd.room.size());
    }
    const size_t length = cmd.kind == K::Directory || cmd.kind == K::Who ? 0 : cmd.body.size();
    if (length > core::PacketCapacity) return commandFailed(core::codeName(core::Code::TooLong));
    const auto id = client().rrcCommand(wire, reinterpret_cast<const uint8_t*>(cmd.body.data()), length,
        [this, serial = command_serial_](const Result& result) {
            if (serial != command_serial_) return;
            if (result.outcome != Outcome::Ok) {
                if (command_kind_ == K::Emote || command_kind_ == K::Private) send_done_ = true;
                return commandFailed(core::codeName(core::Code(result.next)));
            }
            command_after_ = result.total;
            if (command_kind_ == K::Emote) command_pending_ = false;
            if (command_kind_ == K::Join || command_kind_ == K::Leave) {
                model::RrcLine ack;
                ack.system = true;
                ack.nick = command_kind_ == K::Join ? "Joining room" : "Leaving room";
                ack.text = "#" + command_room_;
                queueReply(std::move(ack));
                rooms_wanted_ = true;
                command_pending_ = false;
            }
        }, true);
    if (!id) return commandFailed(core::codeName(core::Code::Busy));
    if (cmd.kind == K::Emote || cmd.kind == K::Private) {
        send_done_ = false;
        send_id_ = id;
        if (cmd.kind == K::Private) {
            private_target_ = cmd.target;
            private_peer_ = hex16(recipient);
            private_text_ = cmd.body;
        }
    }
}

void RrcBridge::requestKnownMembers() {
    members_requested_ = true;
    client().requestRrcPeople(command_room_.c_str(), [this, serial = command_serial_](
            const Result& result, const core::PersonView* people, size_t count) {
        if (serial != command_serial_ || !command_pending_ || result.outcome != Outcome::Ok ||
            result.revision != client().status().rrc.generation || !count) return;
        model::RrcLine members;
        members.system = true;
        members.nick = "Known members";
        members.text = "#" + command_room_;
        for (size_t i = 0; i < count; ++i) {
            members.text += '\n';
            if (people[i].operators || people[i].voices) members.text += people[i].operators ? '@' : '+';
            if (people[i].nickname[0]) {
                members.text += clean(people[i].nickname, sizeof people[i].nickname);
                members.text += " · ";
            }
            members.text += hex16(people[i].identity).substr(0, 12);
        }
        queueReply(std::move(members));
    });
}

void RrcBridge::pollReplies(model::Rrc& room, uint32_t now_ms, bool& changed) {
    using K = core::SlashKind;
    if (reply_seen_ < reply_target_ && !replies_busy_ && due(now_ms, reply_retry_)) {
        replies_busy_ = client().requestRrcReplies(reply_seen_, [this, generation = generation_](
                const Result& result, const core::ReplyView* rows, size_t count) {
            if (generation != generation_) return;
            replies_busy_ = false;
            if (result.outcome != Outcome::Ok || result.revision != client().status().rrc.generation || !count) {
                reply_retry_ = millis() + 500;
                return;
            }
            reply_retry_ = 0;
            reply_target_ = std::max(reply_target_, result.next);
            for (size_t i = 0; i < count; ++i) {
                const auto& row = rows[i];
                if (row.sequence <= reply_seen_) continue;
                if (row.sequence != reply_seen_ + 1) command_error_ = "Some earlier replies are unavailable.";
                reply_seen_ = row.sequence;
                model::RrcLine line;
                line.system = row.kind != core::ReplyKind::Direct;
                if (!line.system) {
                    const auto id = hex16(row.source);
                    line.peer = id;
                    line.nick = row.nickname[0] ? clean(row.nickname, sizeof row.nickname) + " · " + id.substr(0, 12) : id;
                }
                line.time = row.timestamp;
                line.text = clean(row.text, sizeof row.text);
                if (command_pending_ && line.system && row.sequence > command_after_ &&
                    (command_kind_ == K::Who || command_kind_ == K::Topic || command_kind_ == K::Directory ||
                     command_kind_ == K::Hub || (command_kind_ == K::Ping && row.kind != core::ReplyKind::Hub)))
                    command_pending_ = false;
                queueReply(std::move(line));
            }
        }) != 0;
        if (!replies_busy_) reply_retry_ = now_ms + 500;
    }
    if (command_pending_) {
        if (now_ms - command_at_ >= 45000) commandFailed("No reply from hub");
        else if (command_kind_ == K::Who && !members_requested_ && now_ms - command_at_ >= 1800)
            requestKnownMembers();
    }
    if (!replies_.empty()) {
        for (auto& line : replies_) {
            line.id = ++reply_id_;
            if (room.replies.size() >= 24) room.replies.erase(room.replies.begin());
            room.replies.push_back(std::move(line));
        }
        replies_.clear();
        changed = true;
    }
    if (room.command_error != command_error_ || room.command_pending != command_pending_) {
        room.command_error = command_error_;
        room.command_pending = command_pending_;
        changed = true;
    }
}

void RrcBridge::poll(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out, bool standby) {
    const auto air=air_.update(now_ms,mesh::transmittedMs());
    if(m.rrc.air_ms!=air) {
        m.rrc.air_ms=air;
        if(!room_.empty()) signalRrc(out);
    }
    if (mesh::running()) pollStatus(m, now_ms, out, standby);
    pollLines(m, now_ms, out);
}

void RrcBridge::pollStatus(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out, bool standby) {
    auto& c = client();
    const auto& s = c.status().rrc;
    auto& r = m.rrc;
    bool changed = false;

    if (s.revision != status_rev_ || s.generation != generation_ || c.status().generation != identity_) {
        if (s.generation != generation_ || c.status().generation != identity_) {
            if (identity_ != c.status().generation || r.hub != hex16(s.hub)) {
                r.rooms.clear();
                r.directory.clear();
                r.replies.clear();
            }
            identity_ = c.status().generation;
            generation_ = s.generation;
            ++command_serial_;
            command_pending_ = members_requested_ = replies_busy_ = false;
            send_id_ = reply_seen_ = reply_target_ = reply_retry_ = 0;
            send_done_ = false;
            command_error_.clear();
            private_target_.clear();
            private_text_.clear();
            replies_.clear();
            alert_rev_ = s.alertRevision;
            rooms_retry_ = 0;
            rooms_ready_ = dir_ready_ = false;
            if (!room_.empty()) room_changed_ = true;
        }
        status_rev_ = s.revision;
        r.phase = model::RrcPhase(uint8_t(s.phase) <= uint8_t(model::RrcPhase::Recovering) ? uint8_t(s.phase) : 0);
        bool any = false;
        for (auto b : s.hub) any |= b != 0;
        r.hub = any ? hex16(s.hub) : std::string();
        r.hub_name = clean(s.name, sizeof s.name);
        r.nickname = clean(s.nickname, sizeof s.nickname);
        if (s.notice[0]) {
            const auto notice = clean(s.notice, sizeof s.notice);
            if (command_pending_ && notice != r.notice &&
                (notice == "Command transmission timed out" || notice == "Command was not transmitted"))
                commandFailed(notice.c_str());
            r.notice = notice;
        }
        r.body_limit = s.bodyLimit;
        r.nickname_limit = s.nicknameLimit;
        r.link_rtt_ms = s.linkRttMs;
        r.directory_pending = s.directoryPending;
        hubs_wanted_ = rooms_wanted_ = true;
        changed = true;
    }

    if (!error_.empty()) {
        r.notice = error_;
        error_.clear();
        changed = true;
    }

    // Only the periodic UI catalogue can wait. Honour initial, revision
    // and bookmark requests even in standby. Leave the timestamp untouched
    // so an overdue refresh runs on the first foreground pass.
    if (!hubs_busy_ && (hubs_wanted_ || (!standby && now_ms - hubs_at_ >= kHubsEveryMs))) {
        hubs_wanted_ = false;
        hubs_at_ = now_ms;
        hubs_busy_ = true;
        if (!c.requestRrcHubs([this](const Result& res, const core::HubView* rows, size_t n) {
                hubs_busy_ = false;
                if (res.outcome != Outcome::Ok) return;
                hubs_.clear();
                for (size_t i = 0; i < n; ++i) {
                    model::RrcHub h;
                    h.address = hex16(rows[i].address);
                    h.name = clean(rows[i].name, sizeof rows[i].name);
                    h.route = routeName(rows[i].route);
                    h.hops = rows[i].hops;
                    h.saved = rows[i].saved;
                    h.heard = rows[i].heard;
                    h.active = rows[i].active;
                    hubs_.push_back(std::move(h));
                }
                hubs_ready_ = true;
            }))
            hubs_busy_ = false;
    }
    if (rooms_wanted_ && !rooms_busy_ && s.generation && due(now_ms, rooms_retry_)) {
        rooms_wanted_ = false;
        rooms_busy_ = true;
        if (!c.requestRrcRooms([this](const Result& res, const core::RoomView* rows, size_t n) {
                rooms_busy_ = false;
                if (res.outcome != Outcome::Ok || res.revision != client().status().rrc.generation) {
                    rooms_wanted_ = true;
                    rooms_retry_ = millis() + 500;
                    return;
                }
                rooms_retry_ = 0;
                reply_target_ = std::max(reply_target_, res.next);
                rooms_.clear();
                for (size_t i = 0; i < n; ++i) {
                    model::RrcRoom rm;
                    rm.name = clean(rows[i].name, sizeof rows[i].name);
                    rm.topic = clean(rows[i].topic, sizeof rows[i].topic);
                    rm.state = model::RrcRoomState(uint8_t(rows[i].phase) <= uint8_t(model::RrcRoomState::Available)
                                                       ? uint8_t(rows[i].phase)
                                                       : 0);
                    rm.unread = uint16_t(rows[i].unread > 0xffff ? 0xffff : rows[i].unread);
                    rm.muted = rows[i].muted || rows[i].notifications == core::Notifications::Muted;
                    if (rows[i].restriction != core::Restriction::None)
                        rm.problem = core::restrictionName(rows[i].restriction);
                    rooms_.push_back(std::move(rm));
                }
                rooms_ready_ = true;
            })) {
            rooms_busy_ = false;
            rooms_wanted_ = true;
            rooms_retry_ = now_ms + 500;
        }
    }

    if (s.directoryKnown && !s.directoryPending && !dir_busy_ &&
        (s.directoryCount != dir_count_ || s.generation != dir_generation_)) {
        dir_count_ = s.directoryCount;
        dir_generation_ = s.generation;
        dir_partial_.clear();
        dir_busy_ = true;
        struct Pager {
            static void page(RrcBridge* self, size_t offset) {
                if (!client().requestRrcDirectory(offset, [self](const Result& res, const core::DirectoryView* rows,
                                                                 size_t n) {
                        if (res.outcome != Outcome::Ok) {
                            self->dir_busy_ = false;
                            self->dir_count_ = 0xff;
                            return;
                        }
                        for (size_t i = 0; i < n; ++i)
                            self->dir_partial_.push_back({clean(rows[i].name, sizeof rows[i].name),
                                                          clean(rows[i].topic, sizeof rows[i].topic)});
                        if (res.more && n && self->dir_partial_.size() < 256) {
                            page(self, self->dir_partial_.size());
                            return;
                        }
                        self->dir_ = std::move(self->dir_partial_);
                        self->dir_partial_.clear();
                        self->dir_ready_ = true;
                        self->dir_busy_ = false;
                    }))
                    self->dir_busy_ = false;
            }
        };
        Pager::page(this, 0);
    }

    if (hubs_ready_) {
        hubs_ready_ = false;

        auto same = [](const model::RrcHub& a, const model::RrcHub& b) {
            return a.address == b.address && a.name == b.name && a.route == b.route && a.hops == b.hops &&
                   a.saved == b.saved && a.heard == b.heard && a.active == b.active;
        };
        if (!std::equal(r.hubs.begin(), r.hubs.end(), hubs_.begin(), hubs_.end(), same)) {
            r.hubs = std::move(hubs_);
            changed = true;
        }
        hubs_.clear();
    }
    if (rooms_ready_) {
        rooms_ready_ = false;

        if (s.alertRevision != alert_rev_) for (const auto& now_room : rooms_) {
            if (now_room.muted) continue;
            const auto* before = r.room(now_room.name);
            if (now_room.unread > (before ? before->unread : 0)) out.push_back({ui::Change::Rrc,0,0,true,now_room.name});
        }
        alert_rev_ = s.alertRevision;
        r.rooms = std::move(rooms_);
        rooms_.clear();
        signalRrc(out);
        changed = false;
    }
    if (dir_ready_) {
        dir_ready_ = false;
        r.directory = std::move(dir_);
        dir_.clear();
        changed = true;
    }
    if (send_id_ && (send_done_ || (s.sendRevision == send_id_ && s.sendSettled))) {
        if (!private_target_.empty()) {
            model::RrcLine sent;
            sent.nick = std::move(private_target_);
            sent.peer = std::move(private_peer_);
            sent.text = std::move(private_text_);
            sent.outgoing = true;
            sent.state = !send_done_ && s.sending == core::SendPhase::Transmitted
                ? model::Delivery::Sent : model::Delivery::Failed;
            queueReply(std::move(sent));
            private_target_.clear();
            private_text_.clear();
            command_pending_ = false;
        }
        send_id_ = 0;
        send_done_ = false;
        r.sending = false;
        changed = true;
    } else if (r.sending != (send_id_ != 0)) {
        r.sending = send_id_ != 0;
        changed = true;
    }
    // Let the protocol publish its own identity and hub. Never connect to
    // an archived destination, or expose private replies to a different one.
    if (r.restoreReplies(m.mesh.identity_hash,reply_id_)) changed=true;
    pollReplies(r, now_ms, changed);
    if (changed) signalRrc(out);
}

void RrcBridge::pollRead(uint32_t now_ms) {
    if (read_pending_ || read_through_ <= read_sent_ || read_failures_ >= kMaxAttempts || !due(now_ms, read_retry_)) return;
    auto& c = client();
    const auto& s = c.status().rrc;
    core::Command cmd;
    cmd.action = core::Action::MarkRead;
    cmd.generation = s.generation;
    cmd.counter = read_through_;
    std::memcpy(cmd.hub, s.hub, 16);
    std::strncpy(cmd.room, room_.c_str(), sizeof cmd.room - 1);
    read_pending_ = c.rrcCommand(cmd, nullptr, 0,
        [this, view = view_, through = cmd.counter](const Result& result) {
            if (view != view_) return;
            read_pending_ = false;
            if (result.outcome == Outcome::Ok) {
                read_sent_ = through;
                read_failures_ = 0;
                read_retry_ = 0;
                rooms_wanted_ = true;
            } else {
                ++read_failures_;
                read_retry_ = millis() + 1000;
            }
        }, true) != 0;
    if (!read_pending_) {
        ++read_failures_;
        read_retry_ = now_ms + 1000;
    }
}

void RrcBridge::pollDetail(model::Rrc& room, uint32_t now_ms) {
    if (detail_pending_ || detail_failed_ || !due(now_ms, detail_retry_)) return;
    auto& c = client();
    auto& h = c.historyWindow();
    if (h.loading() || c.conversationWindow().ownerTicket().valid()) return;
    for (const auto& line : room.lines) {
        if (!line.truncated) continue;
        core::Conversation binding;
        std::memcpy(binding.hub, c.status().rrc.hub, 16);
        std::strncpy(binding.room, room_.c_str(), sizeof binding.room - 1);
        detail_pending_ = c.requestRrcDetail(binding, h.peer(), line.id,
            [this, view = view_, revision = history_rev_, id = line.id](
                const Result& result, const core::MessageDetail* rows, size_t count) {
                if (view != view_) return;
                detail_pending_ = false;
                if (revision != history_rev_) return;
                if (result.outcome == Outcome::Ok && count == 1 && rows[0].counter == id &&
                    rows[0].length && rows[0].length <= core::PacketCapacity) {
                    detail_text_ = text::sanitizeUntrusted(std::string(rows[0].text, rows[0].length));
                    detail_id_ = id;
                    detail_failures_ = 0;
                    detail_retry_ = 0;
                } else {
                    detail_failed_ = ++detail_failures_ >= kMaxAttempts;
                    detail_retry_ = millis() + 1000;
                }
            }) != 0;
        if (!detail_pending_) {
            detail_failed_ = ++detail_failures_ >= kMaxAttempts;
            detail_retry_ = now_ms + 1000;
        }
        break;
    }
}

void RrcBridge::pollLines(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out) {
    auto& r = m.rrc;
    bool changed = false;
    auto publish = [&](bool loading, bool failed) {
        if (!changed && loading == r.history_loading && failed == r.history_error) return;
        r.history_loading = loading;
        r.history_error = failed;
        out.push_back({ui::Change::RrcLines, 0, r.lines.empty() ? 0 : r.lines.back().id, false, r.open_room});
    };

    if (room_changed_) {
        room_changed_ = false;
        ++view_;
        watching_ = read_pending_ = read_latest_ = page_pending_ = detail_pending_ = detail_failed_ = false;
        watch_failures_ = detail_failures_ = read_failures_ = 0;
        watch_retry_ = failure_query_ = detail_retry_ = read_retry_ = 0;
        history_rev_ = UINT32_MAX;
        displayed_ = read_through_ = read_sent_ = detail_id_ = 0;
        detail_text_.clear();
        if (mesh::running() && client().rrcHistory()) client().closeHistory();
        r.open_room = room_;
        r.lines.clear();
        r.history_older = r.history_newer = false;
        opened_at_ = now_ms;
        first_lines_ = false;
        changed = true;
        if (!room_.empty()) Serial.println("[rrc] room opened");
    }
    if (room_.empty()) return publish(false, false);
    if (!mesh::running() || r.hub.empty() || watch_failures_ >= kMaxAttempts) return publish(false, true);

    auto& c = client();
    const auto& s = c.status().rrc;
    if ((!watching_ || !c.rrcHistory()) && due(now_ms, watch_retry_)) {
        core::Conversation binding;
        std::memcpy(binding.hub, s.hub, 16);
        std::strncpy(binding.room, room_.c_str(), sizeof binding.room - 1);
        watching_ = c.watchRrcHistory(binding, [this, view = view_](const Result& res) {
            if (view != view_) return;
            if (res.outcome != Outcome::Ok) {
                ++watch_failures_;
                watching_ = false;
                watch_retry_ = millis() + 1000;
            }
        }) != 0;
        if (!watching_) {
            ++watch_failures_;
            watch_retry_ = now_ms + 1000;
        }
        history_rev_ = UINT32_MAX;
    }
    if (!watching_ || !c.rrcHistory()) return publish(true, false);

    auto& h = c.historyWindow();
    using State = handheld::history::HistoryWindow::State;
    if (h.state() == State::Retrying && !h.ownerTicket().valid() && failure_query_ != h.pendingNonce()) {
        failure_query_ = h.pendingNonce();
        ++watch_failures_;
        Serial.printf("[rrc] history retry %u error %u storage %u\n", unsigned(watch_failures_),
                      unsigned(h.error()), unsigned(h.storageError()));
    }
    if (watch_failures_ >= kMaxAttempts || h.state() == State::Exhausted) {
        watch_failures_ = kMaxAttempts;
        watching_ = false;
        read_latest_ = page_pending_ = false;
        c.closeHistory();
        return publish(false, true);
    }
    if (!h.visible()) return publish(true, false);

    if (history_rev_ != h.revision()) {
        history_rev_ = h.revision();
        page_pending_ = false;
        watch_failures_ = 0;
        watch_retry_ = 0;
        std::vector<model::RrcLine> lines;
        lines.reserve(h.spanCount());
        for (size_t i = 0; i < h.spanCount(); ++i) {
            const auto* sp = h.span(i);
            if (!sp) continue;
            model::RrcLine line;
            line.id = sp->counter;
            line.outgoing = !sp->incoming();
            line.time = int64_t(sp->timestamp);
            line.state = line.outgoing ? lineState(sp->status) : model::Delivery::Received;
            line.system = (sp->flags & handheld::history::HistoryWindow::Span::Read) != 0;
            line.unavailable = sp->unavailable();
            line.truncated = sp->more();
            line.unread = sp->incoming() && !line.system && h.firstUnread() && line.id >= h.firstUnread() &&
                          line.id > read_sent_;
            const char* t = h.text(i);
            std::string all = t ? std::string(t, sp->textLength) : std::string();
            if (sp->titleLength && sp->sourceOffset == 0) {
                const size_t nl = all.find('\n');
                line.nick = text::sanitizeUntrusted(all.substr(0, nl), 64);
                all = nl == std::string::npos ? std::string() : all.substr(nl + 1);
            }
            line.text = text::sanitizeUntrusted(all);
            if (line.truncated) {
                // A receipt or a reconnect may refresh the same page. Reuse an
                // already expanded message only within this room and identity.
                for (const auto& old : r.lines) {
                    if (old.id == line.id && !old.truncated && !old.unavailable) {
                        line.text = old.text;
                        line.truncated = false;
                        break;
                    }
                }
            }
            lines.push_back(std::move(line));
        }
        h.acknowledgePublication(history_rev_);
        r.history_older = h.canOlder();
        r.history_newer = h.canNewer();
        if (!r.history_newer && !h.followsNewest()) h.setViewportAtNewest(true);
        if (read_latest_) {
            read_latest_ = false;
            const auto through = core::latestThrough(lines, h.firstUnread(), h.canNewer());
            if (through > read_sent_) {
                read_through_ = through;
                read_failures_ = read_retry_ = 0;
            }
        }
        r.lines = std::move(lines);
        changed = true;
        if (!first_lines_ && !r.lines.empty()) {
            first_lines_ = true;
            Serial.printf("[rrc] room shown %lu ms after it was opened: %u lines\n",
                          (unsigned long)(now_ms - opened_at_), unsigned(r.lines.size()));
        }
    }

    if (detail_id_) {
        for (auto& line : r.lines) if (line.id == detail_id_ && line.truncated) {
            line.text = std::move(detail_text_);
            line.truncated = false;
            changed = true;
            break;
        }
        detail_id_ = 0;
        detail_text_.clear();
    }
    for (auto& line : r.lines) {
        if (line.unread && line.id <= read_sent_) {
            line.unread = false;
            changed = true;
        }
    }
    pollDetail(r, now_ms);
    if (displayed_) {
        const auto through = core::readableThrough(r.lines, h.firstUnread(), displayed_);
        if (through > read_through_) {
            read_through_ = through;
            read_failures_ = 0;
        }
        displayed_ = 0;
    }
    pollRead(now_ms);
    publish(page_pending_, detail_failed_ || read_failures_ >= kMaxAttempts);
}

}
