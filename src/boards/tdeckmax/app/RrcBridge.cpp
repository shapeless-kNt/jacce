#include "app/RrcBridge.h"

#include <Arduino.h>
#include <Preferences.h>

#include <algorithm>
#include <cstring>

#include "Text.h"
#include "app/Mesh.h"
#include "protocol/RrcReadCursor.h"
#include "protocol/RrcTypes.h"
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

}

void RrcBridge::begin() {
    Preferences p;
    if (p.begin(kNs, false)) {
        if (p.isKey("hub")) p.remove("hub");
        p.end();
    }
}

void RrcBridge::command(uint8_t action, const std::string& room, const std::string& body, bool track_send) {
    if (!mesh::running()) return;
    const auto& s = client().status().rrc;
    core::Command c;
    c.action = core::Action(action);
    c.generation = s.generation;
    std::memcpy(c.hub, s.hub, 16);
    std::strncpy(c.room, room.c_str(), sizeof c.room - 1);
    const uint32_t id = client().rrcCommand(
        c, reinterpret_cast<const uint8_t*>(body.data()), body.size(),
        [this, track_send](const Result& r) {
            if (r.outcome == Outcome::Ok) return;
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
    command(uint8_t(j ? core::Action::Join : core::Action::Leave), room, "");
    rooms_wanted_ = true;
}

void RrcBridge::openRoom(const std::string& room) {
    if (room.empty() && room_.empty()) return;
    room_ = room;
    room_changed_ = true;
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
    command(uint8_t(core::Action::ClearHistory), room, "");
    rooms_wanted_ = true;
    Serial.println("[rrc] clear history asked");
}

void RrcBridge::send(const std::string& body) {
    if (room_.empty() || body.empty() || send_id_) return;
    send_done_ = false;
    command(uint8_t(core::Action::Message), room_, body, true);
    Serial.printf("[rrc] send %u bytes\n", unsigned(body.size()));
}

void RrcBridge::poll(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out) {
    if (mesh::running()) pollStatus(m, now_ms, out);
    pollLines(m, now_ms, out);
}

void RrcBridge::pollStatus(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out) {
    auto& c = client();
    const auto& s = c.status().rrc;
    auto& r = m.rrc;
    bool changed = false;

    if (s.revision != status_rev_ || s.generation != generation_ || c.status().generation != identity_) {
        if (s.generation != generation_ || c.status().generation != identity_) {
            if (identity_ != c.status().generation || r.hub != hex16(s.hub)) {
                r.rooms.clear();
                r.directory.clear();
            }
            identity_ = c.status().generation;
            generation_ = s.generation;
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
        if (s.notice[0]) r.notice = clean(s.notice, sizeof s.notice);
        r.body_limit = s.bodyLimit;
        r.directory_pending = s.directoryPending;
        hubs_wanted_ = rooms_wanted_ = true;
        changed = true;
    }

    if (!error_.empty()) {
        r.notice = error_;
        error_.clear();
        changed = true;
    }

    if ((hubs_wanted_ || now_ms - hubs_at_ >= kHubsEveryMs) && !hubs_busy_) {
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
        out.push_back({ui::Change::Rrc});
        changed = false;
    }
    if (dir_ready_) {
        dir_ready_ = false;
        r.directory = std::move(dir_);
        dir_.clear();
        changed = true;
    }
    if (send_id_ && (send_done_ || (s.sendRevision == send_id_ && s.sendSettled))) {
        send_id_ = 0;
        send_done_ = false;
        r.sending = false;
        changed = true;
    } else if (r.sending != (send_id_ != 0)) {
        r.sending = send_id_ != 0;
        changed = true;
    }
    if (changed) out.push_back({ui::Change::Rrc});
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
        watching_ = read_pending_ = page_pending_ = detail_pending_ = detail_failed_ = false;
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
