#include "../I18n.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

#include "../../core/protocol/RrcSlash.h"
#include "../Shell.h"
#include "../Text.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "Apps.h"

namespace jacce::ui::apps {

namespace {

using namespace jacce::model;
using handheld::rrc::SlashKind;

enum PageKind { kHome, kRoom, kDirectory, kJoin, kHub, kAddress, kHubs, kCommands, kReplies };

constexpr lv_coord_t kBubbleTextW = 172;

const char* phaseText(RrcPhase p) {
    switch (p) {
        case RrcPhase::Off: return TR("not connected");
        case RrcPhase::Finding: return TR("finding hub");
        case RrcPhase::Connecting: return TR("connecting");
        case RrcPhase::Identifying: return TR("identifying");
        case RrcPhase::Greeting: return TR("waiting for hub");
        case RrcPhase::Online: return TR("connected");
        case RrcPhase::Recovering: return TR("reconnecting");
    }
    return "";
}

const char* roomStateText(RrcRoomState s) {
    switch (s) {
        case RrcRoomState::Saved: return TR("not joined");
        case RrcRoomState::Joining: return TR("joining");
        case RrcRoomState::Joined: return "";
        case RrcRoomState::Leaving: return TR("leaving");
        case RrcRoomState::Recovering: return TR("rejoining");
        case RrcRoomState::NeedsKey: return TR("needs a key");
        case RrcRoomState::Error: return TR("join failed");
        case RrcRoomState::Available: return TR("not joined");
    }
    return "";
}

const char* lineStateText(Delivery d) {
    switch (d) {
        case Delivery::Sending: return TR("sending");
        case Delivery::Sent: return LV_SYMBOL_OK;
        case Delivery::Delivered: return LV_SYMBOL_OK LV_SYMBOL_OK;
        case Delivery::Failed: return TR(LV_SYMBOL_WARNING " not sent");
        default: return "";
    }
}

std::string shortNick(const std::string& nick) {
    const size_t cut = nick.find(" / ");
    return cut == std::string::npos ? nick : nick.substr(0, cut);
}

std::string hubTitle(const Rrc& r) {
    if (!r.hub_name.empty()) return r.hub_name;
    return r.hub.empty() ? std::string(TR("No hub")) : "Hub " + text::shortHash(r.hub);
}

class Rooms final : public PagedApp {
public:
    const char* id() const override { return "rrc"; }
    const char* name() const override { return TR("RRC Chat"); }
    const char* icon() const override { return LV_SYMBOL_COPY; }
    char shortcut() const override { return 'o'; }
    uint32_t badge() const override { return shell::model().rrc.unreadTotal(); }
    void openItem(uint32_t index) override {
        const auto& rooms = shell::model().rrc.rooms;
        reset(kHome);
        if (index < rooms.size()) openRoom(rooms[index].name);
    }

    void onStop() override {
        shell::backend().rrcOpenRoom("");
        PagedApp::onStop();
    }

    void onChange(const Change& c) override {
        if (!isOpen()) return;
        const int page = top().kind;
        if (page == kRoom) {
            if (c.what == Change::RrcLines) fillLines();
            if (c.what == Change::Rrc) updateRoomStatus();
            return;
        }
        if (c.what != Change::Rrc || page == kAddress || page == kCommands) return;
        const auto& r = shell::model().rrc;
        if (page == kReplies && last_reply_ == lastReply(r) && pending_ == r.command_pending &&
            error_ == r.command_error) return;
        invalidate();
    }

    void tick(uint32_t now) override {
        PagedApp::tick(now);
        // The keyboard switch is attached by the shell after page layout.
        // Adjust once more if it reduced the available height.
        if (lines_ && position_) {
            lv_obj_update_layout(lines_);
            if (lv_obj_get_height(lines_) != position_height_) positionRows();
            if (!--position_ticks_) position_ = nullptr;
        }
        // Only the foreground app gets a tick. Require a rendered frame at
        // the same scroll position, with no banner, help or modal in front.
        if (!isOpen() || top().kind != kRoom || !lines_ || rows_.empty() ||
            !shell::canReadMessages() || lv_obj_is_scrolling(lines_)) {
            candidate_ = 0;
            return;
        }
        const Rrc& r = shell::model().rrc;
        if (r.open_room != room_ || r.history_loading || r.history_error) return;
        const auto* rm = r.room(room_);
        if (!rm || !rm->unread) return;
        lv_area_t view;
        lv_obj_get_content_coords(lines_, &view);
        uint32_t last = 0;
        for (const auto& row : rows_) {
            if (!row.unread || row.id <= acknowledged_) continue;
            if (!row.complete || !lv_obj_is_visible(row.object)) break;
            lv_area_t box;
            lv_obj_get_coords(row.object, &box);
            if (box.y2 > view.y2 + 1) break;
            if (box.y1 < view.y1 - 1 && lv_area_get_height(&box) <= lv_area_get_height(&view)) break;
            last = row.id;
        }
        const lv_coord_t y = lv_obj_get_scroll_y(lines_);
        if (last != candidate_ || y != candidate_y_) {
            candidate_ = last;
            candidate_y_ = y;
            candidate_since_ = now;
        } else if (last && now - candidate_since_ >= 180) {
            acknowledged_ = last;
            candidate_ = 0;
            shell::backend().rrcRead(room_, last);
        }
    }

    bool onKey(uint32_t k) override {
        if (top().kind == kAddress && address_ && k == LV_KEY_ENTER) { connectTyped(); return true; }
        if (top().kind == kJoin && join_name_ && k == LV_KEY_ENTER) {
            joinTyped();
            return true;
        }
        if (top().kind == kHub && nick_) {
            if (k == LV_KEY_ENTER && w::focused() == nick_) {
                saveNick();
                return true;
            }

            if (((k >= 0x20 && k < 0x7F) || k == LV_KEY_BACKSPACE) && w::focused() != nick_) lv_group_focus_obj(nick_);
            return false;
        }
        if (top().kind == kJoin && join_name_ && ((k >= 0x20 && k < 0x7F) || k == LV_KEY_BACKSPACE) &&
            w::focused() != join_name_)
            lv_group_focus_obj(join_name_);
        if (top().kind != kRoom || !compose_) return false;
        if (k == LV_KEY_ENTER && w::focused() == compose_) {
            send();
            return true;
        }

        if (k >= 0x20 && k < 0x7F && w::focused() != compose_) lv_group_focus_obj(compose_);
        return false;
    }

    bool onAction() override {
        switch (top().kind) {
            case kRoom: send(); return true;
            case kHome: push(shell::model().rrc.online() ? kDirectory : kHub); return true;
            case kDirectory: shell::backend().rrcDirectory(); return true;
            case kJoin: joinTyped(); return true;
            default: return false;
        }
    }

protected:
    void build(lv_obj_t* root, const Page& p) override {
        compose_ = nullptr;
        lines_ = position_ = nullptr;
        rows_.clear();
        candidate_ = acknowledged_ = 0;
        status_ = nullptr;
        join_name_ = nullptr;
        nick_ = nullptr;
        address_ = nullptr;

        if (p.kind != kRoom && p.kind != kCommands && p.kind != kReplies)
            shell::backend().rrcOpenRoom("");

        if (p.kind == kHome) nick_editing_ = false;
        if (p.kind != kJoin) join_draft_.clear();
        lv_obj_t* pg = w::page(root);
        switch (p.kind) {
            case kHome: buildHome(pg); break;
            case kRoom: buildRoom(pg); break;
            case kDirectory: buildDirectory(pg); break;
            case kJoin: buildJoin(pg); break;
            case kHub: buildHub(pg); break;
            case kCommands: buildCommands(pg); break;
            case kReplies: buildReplies(pg); break;
            case kAddress: buildAddress(pg); break;
            case kHubs:
                w::header(pg, TR("Available hubs"));
                body_ = w::scrollBody(pg);
                buildHubRows(false);
                break;
        }
    }

    void leaving(const Page& p) override {
        if (p.kind == kRoom && compose_) drafts_[room_] = lv_textarea_get_text(compose_);
        if (p.kind == kHub && nick_) nick_draft_ = lv_textarea_get_text(nick_);
        if (p.kind == kJoin && join_name_) join_draft_ = lv_textarea_get_text(join_name_);
    }

private:
    void openRoom(const std::string& name) {
        room_ = name;
        push(kRoom);
    }

    void buildHome(lv_obj_t* pg) {
        const Rrc& r = shell::model().rrc;
        if (r.online()) w::header(pg, TR("RRC Chat"), TR("All rooms"), [this] { push(kDirectory); });
        else w::header(pg, TR("RRC Chat"));
        body_ = w::scrollBody(pg);

        if (r.phase == RrcPhase::Off && r.rooms.empty()) {
            w::label(body_, TR("Choose a hub or enter its address."), theme::kFontSmall);
            buildHubRows(true);
            return;
        }
        std::string sub = std::string(phaseText(r.phase)) + TR(" · as ") + (r.nickname.empty() ? "?" : r.nickname);
        w::row(body_, hubTitle(r), sub, LV_SYMBOL_SETTINGS, [this] { push(kHub); });
        if (!r.notice.empty() && !r.online()) w::label(body_, TR(r.notice.c_str()), theme::kFontSmall);

        w::section(body_, TR("Your rooms"));
        // Keep the hub's order within each group. A room with an active
        // unread badge should be reachable without scrolling past idle rooms.
        auto showRoom = [this](const RrcRoom& rm) {
            const std::string name = rm.name;
            std::string sub2 = rm.problem.empty() ? std::string(roomStateText(rm.state)) : TR(rm.problem.c_str());
            if (sub2.empty()) sub2 = rm.topic;
            if (rm.muted) sub2 = std::string(TR("Muted")) + (sub2.empty() ? "" : " · " + sub2);
            w::iconRow(body_, 0, "#" + name, sub2, LV_SYMBOL_RIGHT,
                       [this, name] { openRoom(name); }, rm.unread);
        };
        for (const auto& rm : r.rooms) if (rm.unread && !rm.muted) showRoom(rm);
        for (const auto& rm : r.rooms) if (!rm.unread || rm.muted) showRoom(rm);
        if (r.online()) w::row(body_, TR("Join a room by name"), "", LV_SYMBOL_PLUS, [this] { push(kJoin); });
        if (!r.replies.empty() || !r.command_error.empty() || r.command_pending)
            w::row(body_, TR("Hub replies"), "", LV_SYMBOL_RIGHT, [this] { openReplies(); });
        if (r.rooms.empty())
            w::label(body_, r.online() ? TR("No rooms yet: open All rooms, or join one by name.")
                                       : TR("Rooms come back when the hub answers."),
                     theme::kFontSmall);
    }

    void buildHubRows(bool connect_first) {
        const Rrc& r = shell::model().rrc;
        w::row(body_, TR("Connect by address"), TR("32 hex characters"), LV_SYMBOL_RIGHT, [this] { push(kAddress); });
        if (connect_first) w::section(body_, TR("Available hubs"));
        const auto& configured = shell::model().settings.rrc_hub;
        auto showHub = [this,connect_first](RrcHub hub) {
            std::string sub = hub.route.empty() ? std::string(TR("no path yet")) : hub.route + " · " +
                                                                                  std::to_string(hub.hops) + TR(" hops");
            if (hub.saved) sub += TR(" · saved");
            const std::string name = hub.name.empty() ? "Hub " + text::shortHash(hub.address) : hub.name;
            w::row(body_, name, sub, hub.active ? LV_SYMBOL_OK : "", [hub, name, connect_first] {
                if (connect_first && !hub.active) {
                    shell::backend().rrcConnect(hub.address);
                    return;
                }
                std::vector<std::pair<std::string, w::Fn>> opts;
                if (!hub.active) opts.push_back({TR("Connect"), [hub] { shell::backend().rrcConnect(hub.address); }});
                opts.push_back({hub.saved ? TR("Forget hub") : TR("Save hub"),
                                [hub] { shell::backend().rrcSaveHub(hub.address, !hub.saved); }});
                w::choose(name, opts);
            });
        };
        if (!configured.empty()) {
            RrcHub pinned;
            for (const auto& h : r.hubs) if (h.address == configured) pinned = h;
            pinned.address = configured;
            pinned.saved = true;
            pinned.active = r.phase != RrcPhase::Off && r.hub == configured;
            if (pinned.name.empty()) pinned.name = "USB · " + text::shortHash(configured);
            showHub(pinned);
        }
        for (const auto& h : r.hubs) if (h.address != configured) showHub(h);
        if (configured.empty() && r.hubs.empty())
            w::label(body_, TR("No hub heard yet. Hubs announce themselves on the mesh; wait a few minutes."),
                     theme::kFontSmall);
    }

    void buildRoom(lv_obj_t* pg) {
        shell::backend().rrcOpenRoom(room_);
        w::header(pg, "#" + room_, TR("More"), [this] {
            const std::string name = room_;
            w::choose("#" + name,
                      {{TR("Commands"), [this] { push(kCommands); }},
                       {TR("Hub replies"), [this] { openReplies(); }},
                       {TR("Clear history"), [this, name] { clearHistory(name); }},
                       {TR("Leave room"), [this, name] {
                            w::confirm(TR("Leave #") + name + "?", TR("You stop receiving its messages. Its history stays here."),
                                       TR("Leave"), [this, name] {
                                           shell::backend().rrcJoin(name, false);
                                           onBack();
                                       });
                        }}});
        });
        status_ = w::label(pg, "", theme::kFontSmall, false);
        lv_obj_add_flag(status_, LV_OBJ_FLAG_CLICKABLE);
        w::onClick(status_, [this] {
            if (hasReply()) openReplies();
            else w::notice("#" + room_, full_status_);
        });
        lv_obj_set_style_border_width(status_, 1, 0);
        lv_obj_set_style_border_side(status_, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_color(status_, theme::ink(), 0);

        lines_ = w::scrollBody(pg);
        lv_obj_set_style_pad_all(lines_, 4, 0);
        lv_obj_set_style_pad_row(lines_, 6, 0);

        lv_obj_t* bar = lv_obj_create(pg);
        lv_obj_remove_style_all(bar);
        lv_obj_set_size(bar, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_border_width(bar, 2, 0);
        lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_color(bar, theme::ink(), 0);
        lv_obj_set_style_pad_all(bar, 3, 0);
        lv_obj_set_style_pad_column(bar, 3, 0);
        lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
        compose_ = w::textarea(bar, TR("Message"), false);
        lv_obj_set_flex_grow(compose_, 1);
        lv_obj_set_width(compose_, 10);
        lv_obj_set_height(compose_, LV_SIZE_CONTENT);
        lv_obj_set_style_max_height(compose_, 52, 0);
        lv_textarea_set_text(compose_, drafts_[room_].c_str());
        w::on(compose_, LV_EVENT_VALUE_CHANGED, [this] { updateRoomStatus(); });
        w::button(bar, LV_SYMBOL_RIGHT, [this] { send(); }, true);
        // The composer takes space from the scroll area. Position the
        // unread boundary only once the final viewport is known.
        fillLines();
        lv_group_focus_obj(compose_);
    }

    void updateRoomStatus() {
        if (!status_) return;
        const Rrc& r = shell::model().rrc;
        const RrcRoom* rm = r.room(room_);
        const size_t used = compose_ ? std::strlen(lv_textarea_get_text(compose_)) : 0;
        std::string s;
        if (hasReply()) s = std::string(TR("Hub replies")) + " " LV_SYMBOL_RIGHT;
        else if (!r.online()) s = std::string("Hub ") + phaseText(r.phase) + TR(": sending waits");
        else if (!rm || rm->state != RrcRoomState::Joined)
            s = rm && !rm->problem.empty() ? TR(rm->problem.c_str())
                : rm ? std::string(TR("Room ")) + roomStateText(rm->state) : std::string(TR("Not joined"));
        else if (r.sending) s = TR("Sending...");
        else if (used * 5 >= size_t(r.body_limit) * 4)
            s = std::to_string(used) + "/" + std::to_string(r.body_limit) + TR(" bytes");
        else s = rm->topic.empty() ? hubTitle(r) : rm->topic;
        full_status_ = s;
        lv_label_set_text(status_, s.c_str());
    }

    void fillLines() {
        if (!lines_) return;
        const Rrc& r = shell::model().rrc;
        const auto* rm = r.room(room_);
        const bool same = r.open_room == room_;
        // Preserve the reader's place on asynchronous refresh. If a
        // different page replaces this one, start at its unread boundary.
        lv_obj_update_layout(lines_);
        const bool atEnd = lv_obj_get_scroll_bottom(lines_) <= 2;
        uint32_t anchor = 0;
        lv_coord_t offset = 0;
        lv_area_t view;
        lv_obj_get_content_coords(lines_, &view);
        if (!position_ && !atEnd) for (const auto& row : rows_) {
            lv_area_t box;
            lv_obj_get_coords(row.object, &box);
            if (box.y2 < view.y1) continue;
            anchor = row.id;
            offset = box.y1 - view.y1;
            break;
        }
        rows_.clear();
        candidate_ = acknowledged_ = 0;
        lv_obj_clean(lines_);
        auto retry = [this] {
            w::button(w::buttonRow(lines_), TR("Try again"), [this] {
                shell::backend().rrcOpenRoom(room_);
            });
        };
        auto page = [this](bool older) {
            w::row(lines_, older ? TR("Older messages") : TR("Newer messages"), "",
                   older ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, [older] { shell::backend().rrcPage(older); });
        };
        lv_obj_t* keep = nullptr;
        lv_obj_t* firstUnread = nullptr;
        const int64_t now = shell::now();
        if (same && r.history_older) page(true);
        if (same) for (const auto& line : r.lines) {
            if (line.unread && !line.system && !firstUnread)
                firstUnread = w::tag(lines_, TR("Unread"));
            auto* row = bubble(lines_, line, now);
            if (anchor && line.id == anchor) keep = row;
            rows_.push_back({row, line.id, line.unread && !line.outgoing && !line.system,
                             !line.truncated && !line.unavailable && !line.text.empty()});
        }
        if (same && r.history_newer) page(false);
        if (!same || r.history_loading) {
            w::label(lines_, TR("Loading messages..."), theme::kFontSmall);
        } else if (r.history_error || (r.lines.empty() && rm && rm->unread)) {
            w::label(lines_, TR("History unavailable"), theme::kFontSmall);
            retry();
        } else if (r.lines.empty()) {
            w::label(lines_, TR("No messages here yet."), theme::kFontSmall);
        } else if (std::any_of(r.lines.begin(), r.lines.end(), [](const RrcLine& line) {
                       return line.unavailable || line.truncated;
                   })) {
            retry();
        }
        updateRoomStatus();
        lv_obj_update_layout(lines_);
        position_ = keep ? keep : firstUnread;
        position_offset_ = keep ? offset : 0;
        position_height_ = lv_obj_get_height(lines_);
        position_ticks_ = 2;
        bottom_ = !position_ && !rows_.empty();
        if (bottom_) position_ = rows_.back().object;
        positionRows();
    }

    void positionRows() {
        if (!position_) lv_obj_scroll_to_y(lines_, 0, LV_ANIM_OFF);
        else if (bottom_) lv_obj_scroll_to_view(position_, LV_ANIM_OFF);
        else {
            lv_area_t view, box;
            lv_obj_get_content_coords(lines_, &view);
            lv_obj_get_coords(position_, &box);
            lv_obj_scroll_to_y(lines_, lv_obj_get_scroll_y(lines_) + box.y1 - view.y1 - position_offset_,
                               LV_ANIM_OFF);
        }
    }

    lv_obj_t* bubble(lv_obj_t* parent, const RrcLine& l, int64_t now) {
        lv_obj_t* line = lv_obj_create(parent);
        lv_obj_remove_style_all(line);
        lv_obj_set_size(line, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(line, l.outgoing ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                              LV_FLEX_ALIGN_START);
        lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* b = lv_obj_create(line);
        lv_obj_remove_style_all(b);
        lv_obj_set_style_border_color(b, theme::ink(), 0);
        lv_obj_set_style_border_width(b, l.outgoing ? 2 : 1, 0);
        lv_obj_set_style_radius(b, 6, 0);
        lv_obj_set_style_pad_all(b, 4, 0);
        lv_obj_set_style_pad_row(b, 1, 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_size(b, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

        const std::string nick = l.outgoing ? std::string() : text::foldForFont(shortNick(l.nick));
        const std::string body = l.unavailable || l.text.empty() ? TR("Message unavailable") :
                                 l.truncated ? TR("Loading messages...") : text::foldForFont(l.text);
        std::string meta = text::shortTime(l.time, now);
        if (l.outgoing) meta += std::string(" ") + lineStateText(l.state);

        lv_point_t sz, nsz{0, 0}, msz;
        lv_txt_get_size(&sz, body.c_str(), theme::kFontBody, 0, 0, kBubbleTextW, LV_TEXT_FLAG_NONE);
        if (!nick.empty()) lv_txt_get_size(&nsz, nick.c_str(), theme::kFontSmall, 0, 0, kBubbleTextW, LV_TEXT_FLAG_NONE);
        lv_txt_get_size(&msz, meta.c_str(), theme::kFontSmall, 0, 0, kBubbleTextW, LV_TEXT_FLAG_NONE);
        const lv_coord_t width = std::max({sz.x, nsz.x, msz.x}) + 2;

        if (!nick.empty()) {
            lv_obj_t* n = lv_label_create(b);
            lv_obj_remove_style_all(n);
            lv_obj_set_style_text_font(n, theme::kFontSmall, 0);
            lv_obj_set_style_text_decor(n, LV_TEXT_DECOR_UNDERLINE, 0);
            lv_obj_set_width(n, width);
            lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
            lv_label_set_text(n, nick.c_str());
        }
        lv_obj_t* t = lv_label_create(b);
        lv_obj_remove_style_all(t);
        lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(t, width);
        lv_label_set_text(t, body.c_str());

        lv_obj_t* mt = lv_label_create(b);
        lv_obj_remove_style_all(mt);
        lv_obj_set_style_text_font(mt, theme::kFontSmall, 0);
        lv_obj_set_width(mt, width);
        lv_obj_set_style_text_align(mt, l.outgoing ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
        lv_label_set_text(mt, meta.c_str());
        return line;
    }

    static uint32_t lastReply(const Rrc& r) {
        return r.replies.empty() ? 0 : r.replies.back().id;
    }

    bool hasReply() const {
        const auto& r = shell::model().rrc;
        return (lastReply(r) && lastReply(r) != last_reply_) ||
               (!r.command_error.empty() && r.command_error != error_);
    }

    void openReplies() {
        request_name_.clear();
        after_reply_ = 0;
        push(kReplies);
    }

    void buildReplies(lv_obj_t* pg) {
        const Rrc& r = shell::model().rrc;
        w::header(pg, TR("Hub replies"));
        body_ = w::scrollBody(pg);
        lv_obj_set_style_pad_row(body_, 5, 0);
        last_reply_ = lastReply(r);
        pending_ = r.command_pending;
        error_ = r.command_error;
        if (!request_name_.empty()) w::section(body_, request_name_);
        if (!error_.empty()) w::label(body_, TR(error_.c_str()), theme::kFontEmphasis);
        if (pending_) w::label(body_, TR("Waiting for a reply..."), theme::kFontSmall);
        if (!pending_ && error_.empty() && r.replies.empty())
            w::label(body_, TR("No replies yet."), theme::kFontSmall);

        auto show = [this](const RrcLine& line) {
            std::string sender = line.nick;
            if (line.system) sender = sender.empty() ? "Hub" : TR(sender.c_str());
            else if (line.outgoing) sender = std::string(TR("To")) + " " + sender;
            if (line.time) sender += " · " + text::shortTime(line.time, shell::now());
            auto* caption = w::label(body_, sender, theme::kFontSmall);
            lv_obj_set_style_text_decor(caption, LV_TEXT_DECOR_UNDERLINE, 0);
            w::label(body_, line.text, theme::kFontBody);
            if (line.state == Delivery::Failed) w::label(body_, TR("Not sent"), theme::kFontEmphasis);
        };
        // Keep multipart replies in their original order. Old results must
        // never appear to be a reply to the current command.
        auto first = r.replies.begin();
        if (!request_name_.empty()) {
            while (first != r.replies.end() && first->id <= after_reply_) ++first;
        } else if (r.replies.size() > 1) first = r.replies.end() - 1;
        for (auto it = first; it != r.replies.end(); ++it) show(*it);
        if (first != r.replies.begin()) {
            w::section(body_, TR("Previous replies"));
            for (auto it = first; it != r.replies.begin();) show(*--it);
        }
    }

    void buildCommands(lv_obj_t* pg) {
        w::header(pg, TR("Commands"));
        body_ = w::scrollBody(pg);
        w::section(body_, TR("Ask the hub"));
        auto query = [this](const char* command, const char* description) {
            w::row(body_, command, description, LV_SYMBOL_RIGHT, [this, command] {
                submitCommand(command, true);
            });
        };
        query("/who", TR("Members of this room"));
        query("/topic", TR("Room topic"));
        query("/list", TR("Public rooms"));
        query("/ping", TR("Check the hub connection"));
        query("/help", TR("Ask the hub for help"));
        w::section(body_, TR("Type in the message field"));
        w::label(body_, TR("/me action\n/msg identity text\n/join room\n/part room\n/nick name"), theme::kFontSmall);
        w::label(body_, TR("Use /who for this room or /who followed by another room name. The hub decides which commands you can use."), theme::kFontSmall);
    }

    void clearHistory(const std::string& name) {
        w::confirm(TR("Clear #") + name + "?",
                   TR("Its messages are removed from this device. The hub and the others keep theirs."),
                   TR("Clear"), [name] { shell::backend().rrcClearHistory(name); });
    }

    void clearEditor() {
        drafts_.erase(room_);
        if (compose_) lv_textarea_set_text(compose_, "");
    }

    void localCommand(const std::string& verb, std::string argument) {
        if (verb == "nick") {
            if (argument.empty() || !usbconfig::name(argument)) {
                w::notice(TR("Nickname"), TR("Use up to 16 characters."));
                return;
            }
            shell::backend().rrcNickname(argument);
            clearEditor();
            shell::toast(TR("Nickname"), argument);
        } else if (verb == "connect") {
            if (argument.empty()) { clearEditor(); push(kAddress); return; }
            if (argument.size() != 32 || argument.find_first_not_of('0') == std::string::npos ||
                argument.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
                w::notice(TR("Invalid address"), TR("Enter exactly 32 hexadecimal characters."));
                return;
            }
            for (char& c : argument) if (c >= 'A' && c <= 'F') c = char(c - 'A' + 'a');
            w::confirm(TR("Connect"), argument, TR("Connect"), [this, argument] {
                clearEditor();
                shell::backend().rrcConnect(argument);
                reset(kHome);
            });
        } else if (!argument.empty()) {
            w::notice(TR("Not sent"), TR("Invalid command. Try /help."));
        } else if (verb == "clear") {
            clearEditor();
            clearHistory(room_);
        } else if (verb == "disconnect" || verb == "quit") {
            w::confirm(TR("Disconnect?"), TR("Disconnect and stop restoring this hub and its rooms on restart?"),
                       TR("Disconnect"), [this] {
                           clearEditor();
                           shell::backend().rrcConnect("");
                           reset(kHome);
                       });
        } else w::notice(TR("Not sent"), TR("Invalid command. Try /help."));
    }

    void submitCommand(const std::string& txt, bool menu = false) {
        const auto cmd = handheld::rrc::parseSlash(txt, room_);
        if (!menu && (txt == "/" || (cmd.verb == "help" && cmd.body == "/help"))) {
            clearEditor();
            push(kCommands);
            return;
        }
        if (cmd.kind == SlashKind::Invalid || cmd.kind == SlashKind::Text) {
            w::notice(TR("Not sent"), TR("Invalid command. Try /help."));
            return;
        }
        if (cmd.kind == SlashKind::Local) {
            localCommand(cmd.verb, cmd.body);
            return;
        }
        const Rrc& r = shell::model().rrc;
        if (!readyToSend(r, txt)) return;
        if (r.command_pending) {
            w::notice(TR("Wait a moment"), TR("Waiting for a reply..."));
            return;
        }
        after_reply_ = lastReply(r);
        // Keep only the verb. Arguments can contain keys or private text.
        request_name_ = "/" + cmd.verb;
        if (cmd.kind == SlashKind::Who || cmd.kind == SlashKind::Topic)
            request_name_ += " #" + (cmd.room.empty() ? room_ : cmd.room);
        shell::backend().rrcSend(txt);
        if (!menu) clearEditor();
        if (cmd.kind != SlashKind::Emote) {
            if (menu) replace(kReplies);
            else push(kReplies);
        }
    }

    bool readyToSend(const Rrc& r, const std::string& txt) const {
        if (!r.online()) {
            w::notice(TR("Not sent"), std::string("Hub ") + phaseText(r.phase));
            return false;
        }
        if (r.sending) {
            w::notice(TR("Wait a moment"), TR("The previous message is still on its way"));
            return false;
        }
        if (txt.size() > r.body_limit) {
            w::notice(TR("Too long"), TR("This hub takes ") + std::to_string(r.body_limit) + TR(" bytes per message"));
            return false;
        }
        return true;
    }

    void send() {
        if (top().kind != kRoom || !compose_) return;
        std::string txt = lv_textarea_get_text(compose_);
        const auto end = txt.find_last_not_of(" \r\n\t");
        if (end == std::string::npos) return;
        txt.resize(end + 1);
        const auto start = txt.find_first_not_of(" \r\n\t");
        if (txt[start] == '/') {
            submitCommand(txt.substr(start));
            return;
        }
        const auto& r = shell::model().rrc;
        if (!readyToSend(r, txt)) return;
        const RrcRoom* rm = r.room(room_);
        if (!rm || rm->state != RrcRoomState::Joined) {
            const std::string name = room_;
            w::confirm(TR("Join #") + name + "?", TR("You need to be in the room to write in it."), TR("Join"),
                       [name] { shell::backend().rrcJoin(name, true); });
            return;
        }
        shell::backend().rrcSend(txt);
        clearEditor();
        updateRoomStatus();
    }

    void buildDirectory(lv_obj_t* pg) {
        const Rrc& r = shell::model().rrc;
        w::header(pg, TR("All rooms"), TR("Refresh"), [] { shell::backend().rrcDirectory(); });
        body_ = w::scrollBody(pg);
        if (!r.online()) {
            w::label(body_, std::string("Hub ") + phaseText(r.phase) + ".", theme::kFontSmall);
            return;
        }
        w::row(body_, TR("Join a room by name"), "", LV_SYMBOL_PLUS, [this] { push(kJoin); });
        if (r.directory_pending) w::label(body_, TR("Asking the hub..."), theme::kFontSmall);
        for (const auto& t : r.directory) {
            const std::string name = t.name;
            const RrcRoom* mine = r.room(name);
            const bool joined = mine && mine->state == RrcRoomState::Joined;
            w::iconRow(body_, 0, "#" + name, t.topic, joined ? LV_SYMBOL_OK : LV_SYMBOL_PLUS, [this, name, joined] {
                if (!joined) shell::backend().rrcJoin(name, true);
                openRoom(name);
            }, mine ? mine->unread : 0);
        }
        if (r.directory.empty() && !r.directory_pending)
            w::label(body_, TR("The hub has not listed its rooms. Tap Refresh, or join one by name."), theme::kFontSmall);
    }

    void buildJoin(lv_obj_t* pg) {
        w::header(pg, TR("Join a room"), TR("Join"), [this] { joinTyped(); });
        body_ = w::scrollBody(pg);
        lv_obj_set_style_pad_hor(body_, 4, 0);
        w::section(body_, TR("Room name"));
        join_name_ = w::textarea(body_, TR("e.g. hut"), true);
        lv_textarea_set_max_length(join_name_, 64);
        lv_textarea_set_text(join_name_, join_draft_.c_str());
        w::label(body_, TR("Rooms are created by the hub. A room the hub does not know may be created when you join."),
                 theme::kFontSmall);
        lv_group_focus_obj(join_name_);
    }

    void joinTyped() {
        if (top().kind != kJoin || !join_name_) return;
        std::string name = lv_textarea_get_text(join_name_);
        while (!name.empty() && name.back() == ' ') name.pop_back();
        size_t start = 0;
        while (start < name.size() && (name[start] == ' ' || name[start] == '#')) ++start;
        name = name.substr(start);
        if (name.empty()) { shell::toast(TR("Room name"), TR("Enter a room name.")); return; }
        shell::backend().rrcJoin(name, true);
        room_ = name;
        replace(kRoom);
    }

    void buildHub(lv_obj_t* pg) {
        const Rrc& r = shell::model().rrc;
        w::header(pg, "Hub", r.phase != RrcPhase::Off ? TR("Disconnect") : nullptr, [] {
            w::confirm(TR("Disconnect?"), TR("Disconnect and stop restoring this hub and its rooms on restart?"),
                       TR("Disconnect"), [] { shell::backend().rrcConnect(""); });
        });
        body_ = w::scrollBody(pg);
        if (r.phase != RrcPhase::Off) {
            std::string state = std::string(phaseText(r.phase));
            if (!r.notice.empty()) state += std::string(" · ") + TR(r.notice.c_str());
            w::row(body_, hubTitle(r), state, "", {});
        }
        lv_obj_set_style_pad_hor(body_, 2, 0);
        w::section(body_, TR("Nickname"));
        lv_obj_t* row = lv_obj_create(body_);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_hor(row, 2, 0);
        lv_obj_set_style_pad_column(row, 4, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        nick_ = w::textarea(row, TR("Nickname"), true);
        lv_textarea_set_max_length(nick_, 16);

        if (!nick_editing_) nick_draft_ = shell::model().settings.rrc_name;
        nick_editing_ = true;
        lv_textarea_set_text(nick_, nick_draft_.c_str());
        lv_obj_set_flex_grow(nick_, 1);
        lv_obj_set_width(nick_, 10);
        w::button(row, TR("Set"), [this] { saveNick(); });
        w::row(body_, TR("Available hubs"), TR("Connect, save or forget a hub"), LV_SYMBOL_RIGHT,
               [this] { push(kHubs); });
        lv_group_focus_obj(nick_);
    }

    void buildAddress(lv_obj_t* pg) {
        w::header(pg, TR("RRC hub address"), TR("Connect"), [this] { connectTyped(); });
        body_ = w::scrollBody(pg);
        lv_obj_set_style_pad_all(body_, 6, 0);
        address_ = w::textarea(body_, TR("32 hex digits"), true);
        lv_textarea_set_max_length(address_, 32);
        const auto& m = shell::model();
        std::string destination = m.settings.rrc_hub;
        // An older installation may have just one saved hub and no USB setting.
        if (destination.empty()) {
            for (const auto& hub : m.rrc.hubs) if (hub.saved) {
                if (!destination.empty()) { destination.clear(); break; }
                destination = hub.address;
            }
        }
        lv_textarea_set_text(address_, destination.c_str());
        lv_textarea_set_accepted_chars(address_, "0123456789abcdefABCDEF");
        w::label(body_, TR("Use the RRC service destination from Cairn or the hub operator, not the TCP transport address."), theme::kFontSmall);
        lv_group_focus_obj(address_);
    }

    void connectTyped() {
        if (!address_) return;
        std::string hex = lv_textarea_get_text(address_);
        if (hex.size() != 32 || hex.find_first_not_of('0') == std::string::npos || hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
            shell::toast(TR("Invalid address"), TR("Enter exactly 32 hexadecimal characters."));
            return;
        }
        for (char& c : hex) if (c >= 'A' && c <= 'F') c = char(c - 'A' + 'a');
        shell::backend().rrcConnect(hex);
        reset(kHome);
    }

    void saveNick() {
        if (!nick_) return;
        const std::string n = lv_textarea_get_text(nick_);
        if (!usbconfig::name(n)) {
            shell::toast(TR("Nickname"), TR("Use up to 16 characters."));
            return;
        }
        shell::backend().rrcNickname(n);
        shell::toast(TR("Nickname"), shell::model().settings.nameFor(n));
    }

    struct RenderedRow {
        lv_obj_t* object;
        uint32_t id;
        bool unread, complete;
    };
    std::vector<RenderedRow> rows_;
    uint32_t candidate_ = 0, candidate_since_ = 0, acknowledged_ = 0;
    lv_coord_t candidate_y_ = 0;
    std::string room_, full_status_, request_name_, error_;
    uint32_t last_reply_ = 0, after_reply_ = 0;
    bool pending_ = false;
    std::map<std::string, std::string> drafts_;
    std::string nick_draft_, join_draft_;
    bool nick_editing_ = false;
    lv_obj_t* compose_ = nullptr;
    lv_obj_t* lines_ = nullptr;
    lv_obj_t* position_ = nullptr;
    lv_coord_t position_height_ = 0, position_offset_ = 0;
    bool bottom_ = false;
    unsigned position_ticks_ = 0;
    lv_obj_t* status_ = nullptr;
    lv_obj_t* join_name_ = nullptr;
    lv_obj_t* nick_ = nullptr;
    lv_obj_t* address_ = nullptr;
};

}

App* makeRooms() { return new Rooms(); }

}
