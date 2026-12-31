#include "FakeBackend.h"
#include "core/protocol/RrcSlash.h"

#include <algorithm>
#include <cstdio>

using namespace jacce::model;

namespace {

constexpr const char* kBaseCamp = "7039005a0c3de945a5e6be383cdc3c60";
constexpr const char* kValley = "c0ffee00c0ffee00c0ffee00c0ffee00";

struct Topic {
    const char* room;
    const char* topic;
};
constexpr Topic kDirectory[] = {
    {"hut", "Who is at the hut tonight"},
    {"weather", "Forecasts and what you see outside"},
    {"radio", "LoRa, antennas, nodes"},
};

constexpr const char* kChatter[] = {
    "Fog on the pass, slow going",
    "Anyone heading down before dark?",
    "Stove fixed, tea in ten minutes",
};

}

RrcRoom* FakeBackend::rrcRoom(const std::string& name) {
    for (auto& r : m_->rrc.rooms)
        if (r.name == name) return &r;
    return nullptr;
}

void FakeBackend::rrcLoad() {
    Rrc& r = m_->rrc;
    r = Rrc{};
    r.nickname = "jacceOS";
    RrcHub a;
    a.address = kBaseCamp;
    a.name = "Base camp RRC";
    a.route = "TCP";
    a.hops = 2;
    a.heard = true;
    a.saved = cfg_.seed;
    RrcHub b;
    b.address = kValley;
    b.name = "Valley relay";
    b.route = "LoRa";
    b.hops = 2;
    b.heard = true;
    r.hubs = {a, b};

}

void FakeBackend::rrcPhase(RrcPhase p, const char* notice) {
    m_->rrc.phase = p;
    if (notice) m_->rrc.notice = notice;
    emit(Change::Rrc);
}

void FakeBackend::rrcShowRoom() {
    Rrc& r = m_->rrc;
    r.lines.clear();
    r.history_older = r.history_newer = false;
    r.history_loading = false;
    r.history_error = failRoomHistory && !r.open_room.empty();
    if (r.history_error) return;
    for (const auto& rl : rrc_lines_) {
        if (rl.room != r.open_room || rl.lines.empty()) continue;
        if (rrc_start_ >= rl.lines.size()) {
            auto unread = std::find_if(rl.lines.begin(), rl.lines.end(), [](const auto& l) { return l.unread; });
            rrc_start_ = size_t((unread == rl.lines.end() ? unread - 1 : unread) - rl.lines.begin()) / 8 * 8;
        }
        const size_t end = std::min(rrc_start_ + 8, rl.lines.size());
        r.history_older = rrc_start_ > 0;
        r.history_newer = end != rl.lines.size();
        r.lines.assign(rl.lines.begin() + rrc_start_, rl.lines.begin() + end);
    }
}

void FakeBackend::rrcAdd(const std::string& room, RrcLine line, bool incoming) {
    line.id = rrc_next_line_++;
    RrcRoomLines* target = nullptr;
    for (auto& rl : rrc_lines_)
        if (rl.room == room) target = &rl;
    if (!target) {
        rrc_lines_.push_back({room, {}});
        target = &rrc_lines_.back();
    }
    line.unread = incoming;
    target->lines.push_back(line);
    if (incoming) {
        if (RrcRoom* rm = rrcRoom(room)) ++rm->unread;
        pending_.push_back({Change::Rrc, 0, 0, true, room});
    }
    if (room == m_->rrc.open_room && !m_->rrc.history_loading) {
        rrcShowRoom();
        emit(Change::RrcLines, 0, line.id);
    }
}

void FakeBackend::rrcConnect(const std::string& hub) {
    Rrc& r = m_->rrc;
    const uint32_t gen = ++rrc_gen_;
    for (auto& h : r.hubs) h.active = false;
    r.rooms.clear();
    r.replies.clear();
    r.command_pending = false;
    r.command_error.clear();
    r.directory.clear();
    r.lines.clear();
    r.sending = false;
    if (hub.empty()) {
        r.hub.clear();
        r.hub_name.clear();
        rrcPhase(RrcPhase::Off, "Disconnected");
        std::printf("[rrc] %u ms: disconnected\n", unsigned(now_ms_));
        return;
    }
    r.hub = hub;
    r.hub_name = "Hub " + hub.substr(0, 6);
    for (auto& h : r.hubs)
        if (h.address == hub) {
            h.active = true;
            r.hub_name = h.name;
        }
    std::printf("[rrc] %u ms: connect %s\n", unsigned(now_ms_), hub.c_str());
    rrcPhase(RrcPhase::Finding, "");
    if (hub != kBaseCamp) {
        after(4000, [this, gen] {
            if (gen == rrc_gen_) rrcPhase(RrcPhase::Recovering, "Hub unavailable; reconnecting");
        });
        return;
    }
    after(600, [this, gen] { if (gen == rrc_gen_) rrcPhase(RrcPhase::Connecting, nullptr); });
    after(1200, [this, gen] { if (gen == rrc_gen_) rrcPhase(RrcPhase::Identifying, nullptr); });
    after(1700, [this, gen] { if (gen == rrc_gen_) rrcPhase(RrcPhase::Greeting, nullptr); });
    after(2200, [this, gen] {
        if (gen != rrc_gen_) return;

        if (rrc_lines_.empty()) {
            RrcLine l;
            l.nick = "dave / 3fa01c22e9b1";
            l.text = "Hut is open, wood is dry";
            l.time = now() - 3600;
            rrc_lines_.push_back({"hut", {l}});
        }
        for (const auto& rl : rrc_lines_) {
            RrcRoom room;
            room.name = rl.room;
            room.state = RrcRoomState::Joined;
            for (const auto& t : kDirectory)
                if (rl.room == t.room) room.topic = t.topic;
            m_->rrc.rooms.push_back(room);
        }
        rrcPhase(RrcPhase::Online, "Connected");
        rrcDirectory();
    });
}

void FakeBackend::rrcSaveHub(const std::string& hub, bool saved) {
    if(!saved && m_->settings.rrc_hub==hub)m_->settings.rrc_hub.clear();
    for (auto& h : m_->rrc.hubs)
        if (h.address == hub) h.saved = saved;
    emit(Change::Rrc);
}

void FakeBackend::rrcNickname(const std::string& nick) {
    if (jacce::ui::usbconfig::rrcNick(nick)!=nick) {
        m_->rrc.notice = "Check the entered value";
    } else {
        m_->settings.rrc_name=nick;
        m_->rrc.nickname = jacce::ui::usbconfig::rrcNick(m_->settings.nameFor(nick),m_->rrc.nickname_limit);
    }
    emit(Change::Rrc);
}

void FakeBackend::rrcDirectory() {
    Rrc& r = m_->rrc;
    std::printf("[rrc] %u ms: directory requested\n", unsigned(now_ms_));
    if (!r.online()) {
        r.notice = "Hub unavailable";
        emit(Change::Rrc);
        return;
    }
    r.directory_pending = true;
    emit(Change::Rrc);
    const uint32_t gen = rrc_gen_;
    after(900, [this, gen] {
        if (gen != rrc_gen_) return;
        Rrc& rr = m_->rrc;
        rr.directory.clear();
        for (const auto& t : kDirectory) rr.directory.push_back({t.room, t.topic});
        rr.directory_pending = false;
        emit(Change::Rrc);
    });
}

void FakeBackend::rrcJoin(const std::string& room, bool join) {
    Rrc& r = m_->rrc;
    if (!r.online() || room.empty()) {
        r.notice = room.empty() ? "Check the entered value" : "Hub unavailable";
        emit(Change::Rrc);
        return;
    }
    RrcRoom* rm = rrcRoom(room);
    if (!join) {
        if (rm) rm->state = RrcRoomState::Saved;
        emit(Change::Rrc);
        return;
    }
    if (!rm) {
        r.rooms.push_back(RrcRoom{});
        rm = &r.rooms.back();
        rm->name = room;
        for (const auto& t : kDirectory)
            if (room == t.room) rm->topic = t.topic;
    }
    rm->state = RrcRoomState::Joining;
    rm->problem.clear();
    emit(Change::Rrc);
    const uint32_t gen = rrc_gen_;
    after(800, [this, gen, room] {
        if (gen != rrc_gen_) return;
        RrcRoom* j = rrcRoom(room);
        if (!j) return;
        j->state = RrcRoomState::Joined;
        emit(Change::Rrc);
    });
}

void FakeBackend::rrcOpenRoom(const std::string& room) {
    if (room != m_->rrc.open_room) std::printf("[rrc] %u ms: open room '%s'\n", unsigned(now_ms_), room.c_str());
    auto& r = m_->rrc;
    if (room == r.open_room && !r.history_error) return;
    r.open_room = room;
    rrc_start_ = SIZE_MAX;
    const auto request = ++rrc_request_;
    if (!room.empty() && roomDelay) {
        r.history_loading = true;
        r.history_error = r.history_older = r.history_newer = false;
        r.lines.clear();
        after(roomDelay, [this, request] {
            if (request != rrc_request_) return;
            rrcShowRoom();
            emit(Change::RrcLines);
        });
    } else rrcShowRoom();
    emit(Change::RrcLines);
}

void FakeBackend::receiveRoomLine(const std::string& name, const std::string& text) {
    auto& r = m_->rrc;
    if (!rrcRoom(name)) {
        RrcRoom room;
        room.name = name;
        room.state = RrcRoomState::Joined;
        r.rooms.push_back(room);
    }
    RrcLine line;
    line.nick = "Leo";
    line.text = text;
    line.time = now();
    rrcAdd(name, line, true);
}

bool FakeBackend::rrcLatest() {
    for (const auto& rl : rrc_lines_) if (rl.room == m_->rrc.open_room && !rl.lines.empty()) {
        rrc_start_ = (rl.lines.size()-1)/8*8;
        rrcShowRoom();
        emit(Change::RrcLines);
        return true;
    }
    return false;
}

void FakeBackend::rrcPage(bool older) {
    const auto& r = m_->rrc;
    if (older ? !r.history_older : !r.history_newer) return;
    rrc_start_ = older ? rrc_start_ - 8 : rrc_start_ + 8;
    rrcShowRoom();
    emit(Change::RrcLines);
}

void FakeBackend::rrcRead(const std::string& name, uint32_t last) {
    auto& r = m_->rrc;
    auto* room = rrcRoom(name);
    if (!room || name != r.open_room) return;
    for (auto& rl : rrc_lines_) {
        if (rl.room != name) continue;
        for (auto& line : rl.lines) {
            if (!line.unread || line.id > last) continue;
            if (r.lines.empty() || line.id < r.lines.front().id) return;
            line.unread = false;
            if (room->unread) --room->unread;
        }
    }
    for (auto& line : r.lines) if (line.id <= last) line.unread = false;
    emit(Change::Rrc);
}

void FakeBackend::rrcClearHistory(const std::string& room) {
    std::printf("[rrc] %u ms: clear history of '%s'\n", unsigned(now_ms_), room.c_str());
    for (auto& rl : rrc_lines_)
        if (rl.room == room) rl.lines.clear();
    if (auto* rm = rrcRoom(room)) rm->unread = 0;
    if (m_->rrc.open_room == room) {
        rrcShowRoom();
        emit(Change::RrcLines);
    }
    emit(Change::Rrc);
}

void FakeBackend::rrcSend(const std::string& text) {
    rrcSendTo(text,m_->rrc.open_room);
}
bool FakeBackend::rrcAuthor(uint32_t id,std::function<void(std::string,std::string)> done) {
    for(const auto& line:m_->rrc.lines) if(line.id==id && !line.outgoing){
        done("abcdef12345600000000000000000001","abcdef12345600000000000000000002");
        return true;
    }
    return false;
}
bool FakeBackend::rrcResolve(const std::string& hub,const std::string& nick,std::function<void(std::string)> done) {
    if(hub!=m_->rrc.hub) return false;
    auto name=nick;
    handheld::rrc::slash::lower(name);
    auto resolve=[name,done=std::move(done)] {
        done(name=="leo"?"abcdef12345600000000000000000001":
             name=="ada"?"abcdef12345600000000000000000003":"");
    };
    if(roomDelay) after(roomDelay,std::move(resolve));
    else resolve();
    return true;
}
bool FakeBackend::rrcQueuedText(const std::string& hub, const std::string& room, const std::string& text,
                                std::function<void()> refused) {
    auto& r=m_->rrc;
    if(hub!=r.hub || !r.online() || r.sending || (!refused && r.command_pending)) return false;
    auto cmd=handheld::rrc::parseSlash(text,room);
    if (refused) {
        if (cmd.kind!=handheld::rrc::SlashKind::Text || refuseRoomPost) return false;
        if (refuseRoomPostAfter) {
            r.sending = true;
            after(refuseRoomPostAfter, [this, refused = std::move(refused)] {
                m_->rrc.sending = false;
                refused();
                emit(Change::Rrc);
            });
            return true;
        }
    }
    if(room.empty() && (cmd.kind!=handheld::rrc::SlashKind::Private || cmd.target.size()!=32)) return false;
    rrcSendTo(text,room);
    return r.sending || r.command_pending;
}
void FakeBackend::rrcSendTo(const std::string& text,const std::string& room) {
    Rrc& r = m_->rrc;
    std::printf("[rrc] %u ms: send %u bytes to %s\n", unsigned(now_ms_), unsigned(text.size()), room.c_str());
    const RrcRoom* rm = r.room(room);
    if (!r.online() || (!room.empty() && (!rm || rm->state != RrcRoomState::Joined)) || r.sending || text.empty()) {
        r.notice = !r.online() ? "Hub unavailable" : "Join this channel first";
        emit(Change::Rrc);
        return;
    }
    if (text.size() > r.body_limit) {
        r.notice = "Too long for this hub or radio packet";
        emit(Change::Rrc);
        return;
    }
    using handheld::rrc::SlashKind;
    const auto cmd = handheld::rrc::parseSlash(text, room);
    if (cmd.kind != SlashKind::Text && cmd.kind != SlashKind::Emote) {
        r.command_error.clear();
        if (cmd.kind == SlashKind::Invalid || cmd.kind == SlashKind::Local) {
            r.command_error = "Invalid command. Try /help.";
            emit(Change::Rrc);
            return;
        }
        lastRoomCommand = cmd.kind == SlashKind::Private ? "/msg" : cmd.body;
        if (cmd.kind == SlashKind::Join || cmd.kind == SlashKind::Leave)
            rrcJoin(cmd.room, cmd.kind == SlashKind::Join);
        r.command_pending = true;
        emit(Change::Rrc);
        after(500, [this, gen = rrc_gen_, cmd] {
            if (gen != rrc_gen_) return;
            auto& hub = m_->rrc;
            hub.command_pending = false;
            if (cmd.kind == SlashKind::Private && cmd.target.size() != 32) {
                hub.command_error = "Unknown or ambiguous nickname. Use the full 32-digit identity.";
            } else {
                auto reply = [&](const std::string& value) {
                    RrcLine line;
                    line.id = rrc_next_line_++;
                    line.time = now();
                    line.system = true;
                    line.text = value;
                    hub.replies.push_back(std::move(line));
                };
                if (denyRoomCommand) {
                    reply("Permission denied. Only a trusted operator may request this list. Contact the hub operator for access.");
                } else if (cmd.kind == SlashKind::Who) {
                    reply("#" + cmd.room + " · Ada, Leo, Nora, Elia, Mira, Ivo, Lina, Kai, Zoe, Liv, Teo, Eva, Alex, Sara, Nico, Ezra, Omar");
                    reply("17");
                } else if (cmd.kind == SlashKind::Directory) reply("#hut #weather #radio");
                else if (cmd.kind == SlashKind::Private) reply("OK");
                else if (cmd.kind == SlashKind::Ping) reply("PONG");
                else reply("/" + cmd.verb);
            }
            emit(Change::Rrc);
        });
        return;
    }
    RrcLine l;
    l.outgoing = true;
    l.nick = r.nickname + " / 6cb2287aedba";
    l.text = cmd.kind == SlashKind::Emote ? cmd.body : text;
    l.time = now();
    l.state = Delivery::Sending;
    rrcAdd(room, l, false);
    const uint32_t id = rrc_next_line_ - 1;
    r.sending = true;
    emit(Change::Rrc);
    const uint32_t gen = rrc_gen_;
    const bool fails = text.find("fail") != std::string::npos;
    after(1200, [this, gen, room, id, fails] {
        if (gen != rrc_gen_) return;
        for (auto& rl : rrc_lines_)
            if (rl.room == room)
                for (auto& x : rl.lines)
                    if (x.id == id) x.state = fails ? Delivery::Failed : Delivery::Delivered;
        Rrc& rr = m_->rrc;
        rr.sending = false;
        if (fails) rr.notice = "Not sent; text kept";
        if (rr.open_room == room) rrcShowRoom();
        emit(Change::RrcLines, 0, id, false);
        emit(Change::Rrc);
        if (!fails && room == "hut")
            after(2500, [this, gen, room] {
                if (gen != rrc_gen_) return;
                RrcLine reply;
                reply.nick = "hutbot / 9d1e0b7a44c2";
                reply.text = "Noted. Beds left tonight: 3";
                reply.time = now();
                rrcAdd(room, reply, true);
            });
    });
}

bool FakeBackend::rrcInject(const std::string& name) {
    Rrc& r = m_->rrc;
    if (name == "rrc") {
        std::string room = r.open_room;
        if (room.empty())
            for (const auto& rm : r.rooms)
                if (rm.state == RrcRoomState::Joined) {
                    room = rm.name;
                    break;
                }
        if (room.empty() || !r.online()) {
            std::printf("[sim] rrc ignored: no joined room\n");
            return true;
        }
        RrcLine l;
        l.nick = "erin / 51c3aa0f7d20";
        l.text = kChatter[rrc_rot_++ % 3];
        l.time = now();
        rrcAdd(room, l, true);
        return true;
    }
    if (name == "rrc_connect") {
        rrcConnect(kBaseCamp);
        return true;
    }
    if (name == "rrc_drop") {
        if (!r.online()) return true;
        const uint32_t gen = ++rrc_gen_;
        for (auto& rm : r.rooms)
            if (rm.state == RrcRoomState::Joined) rm.state = RrcRoomState::Recovering;
        rrcPhase(RrcPhase::Recovering, "Connection lost; reconnecting");
        after(3000, [this, gen] {
            if (gen != rrc_gen_) return;
            for (auto& rm : m_->rrc.rooms)
                if (rm.state == RrcRoomState::Recovering) rm.state = RrcRoomState::Joined;
            rrcPhase(RrcPhase::Online, "Connected");
        });
        return true;
    }
    return false;
}
