#include "../I18n.h"

#include <algorithm>
#include <cstdio>

#include "../Shell.h"
#include "../Text.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "Apps.h"

namespace jacce::ui::apps {

namespace {

using namespace jacce::model;

enum PageKind { kList, kThread, kNew, kInfo, kAddContact };

constexpr lv_coord_t kBubbleTextW = 172;
constexpr size_t kThreadPageSize = 30;
using HistoryAction = Backend::HistoryAction;

const char* deliveryText(Delivery d) {
    switch (d) {
        case Delivery::Queued: return TR("queued");
        case Delivery::Sending: return TR("sending");
        case Delivery::Sent: return LV_SYMBOL_OK;
        case Delivery::Delivered: return LV_SYMBOL_OK LV_SYMBOL_OK;
        case Delivery::Failed: return TR(LV_SYMBOL_WARNING " failed");
        case Delivery::Received: return "";
    }
    return "";
}

const char* viaText(Via v) {
    switch (v) {
        case Via::LoRa: return "LoRa";
        case Via::Cellular: return "SMS";
        case Via::Propagation: return "PN";
        case Via::Lte: return "LTE";
    }
    return "";
}

int64_t lastTime(const Conversation& c) { return c.messages.empty() ? 0 : c.messages.back().time; }

size_t firstUnread(const Conversation& c) {
    size_t first = c.messages.size();
    unsigned remaining = c.unread;
    for (size_t i = c.messages.size(); i && remaining; --i) {
        const auto& msg = c.messages[i - 1];
        if (msg.outgoing || msg.direct_read || (msg.lxmf_counter && !msg.lxmf_unread)) continue;
        first = i - 1;
        --remaining;
    }
    return first;
}

std::string linkLine(const Conversation& c, const Model& m) {
    switch (c.kind) {
        case Kind::Lxmf: {

            const Settings& set = m.settings;
            std::string via;
            if (m.status.lora_ok && set.lora_power && !set.radio_silence)
                via = m.loraTransmits() ? "LoRa" : TR("LoRa RX only");
            if (m.status.hub_up && !set.radio_silence) {
                const char* ipLink = m.status.uplink == Uplink::Wifi ? "Wi-Fi"
                                     : m.status.uplink == Uplink::Lte ? "LTE"
                                     : nullptr;
                if (ipLink) via += std::string(via.empty() ? "" : " + ") + ipLink;
            }
            return "LXMF " + text::shortHash(c.address) + " · " + (via.empty() ? TR("no link: sends wait") : via);
        }
        case Kind::Sms:
            if (m.settings.lteMode() == LteMode::Data) return TR("Data only · SMS sending off");
            return "SMS " + c.address + (m.status.modem == ModemState::Idle ? "" : TR(" · modem ") + modemText(m.status));
    }
    return "";
}

class Messages final : public PagedApp {
public:
    explicit Messages(Kind k):kind_(k){}
    const char* id() const override { return kind_==Kind::Sms?"sms":"lxmf"; }
    const char* name() const override { return kind_==Kind::Sms?"SMS":"LXMF"; }
    const char* icon() const override { return LV_SYMBOL_ENVELOPE; }
    char shortcut() const override { return kind_==Kind::Sms?'x':'m'; }
    bool available() const override {return kind_==Kind::Lxmf || shell::model().features.cellular;}
    uint32_t badge() const override { return shell::model().unread(kind_); }

    void openItem(uint32_t conv) override {
        openMessage(conv, 0);
    }

    void openMessage(uint32_t conv, uint32_t message) override {
        reset(kList);
        enterThread(conv, message);
    }

    void onStop() override {
        rememberDraft(thread_conv_);
        closeThread();
        compose_ = thread_ = nullptr;
        PagedApp::onStop();
    }

    bool onBack() override {
        if (top().kind == kThread) {
            const auto* cv = shell::model().conversation(top().arg);
            if (cv && cv->history_full && requestPage(HistoryAction::Back)) return true;
            closeThread();
        }
        return PagedApp::onBack();
    }

    void tick(uint32_t now_ms) override {
        PagedApp::tick(now_ms);
        if (!isOpen() || !thread_ || top().kind != kThread || top().arg != thread_conv_) return;
        if (refresh_) fillThread();
        else if (position_) {
            // The keyboard switch is attached after the first page layout.
            lv_obj_update_layout(thread_);
            if (lv_obj_get_height(thread_) != position_height_) positionThread();
            position_ = nullptr;
        }
        w::showLatest(latest_, thread_, more_);
        if (rows_.empty() || !shell::canReadMessages() || lv_obj_is_scrolling(thread_)) {
            candidate_first_ = 0;
            return;
        }
        auto* cv = shell::model().conversation(thread_conv_);
        if (!cv || !cv->unread || cv->history_loading || cv->history_failed) return;
        lv_obj_update_layout(thread_);
        lv_area_t view;
        lv_obj_get_content_coords(thread_, &view);
        uint32_t first = 0, last = 0;
        for (const auto& row : rows_) {
            if (!row.unread) continue;
            lv_area_t box;
            lv_obj_get_coords(row.object, &box);
            // A long bubble is complete once the user reaches its bottom.
            if (!row.complete || box.y2 > view.y2 + 1 || !lv_obj_is_visible(row.object) ||
                (box.y1 < view.y1 - 1 && lv_area_get_height(&box) <= lv_area_get_height(&view))) {
                if (first) break;
                continue;
            }
            if (!first) first = row.id;
            last = row.id;
        }
        const auto y = lv_obj_get_scroll_y(thread_);
        if (first != candidate_first_ || last != candidate_last_ || y != candidate_y_) {
            candidate_first_ = first;
            candidate_last_ = last;
            candidate_since_ = now_ms;
            candidate_y_ = y;
        } else if (first && now_ms - candidate_since_ >= 180) {
            candidate_first_ = 0;
            if (!shell::backend().markVisible(*cv, first, last)) return;
            bool inside = false;
            for (auto& row : rows_) {
                if (row.id == first) inside = true;
                if (inside) row.unread = false;
                if (row.id == last) break;
            }
        }
    }

    void onChange(const Change& c) override {
        if (!isOpen()) return;
        const int page = top().kind;
        if (page == kList && (c.what == Change::Conversations || c.what == Change::Message)) invalidate();
        if (page == kThread && thread_ && thread_conv_ == top().arg) {
            const auto* cv = shell::model().conversation(thread_conv_);
            if (c.what == Change::Message && c.conv == thread_conv_) refresh_ = true;
            if (c.what == Change::Conversations && cv && cv->unread != shown_unread_) refresh_ = true;
        }
        if (page == kThread && link_ && (c.what == Change::Status || c.what == Change::Settings || c.what == Change::Mesh)) {
            const auto& m = shell::model();
            if (const auto* cv = shell::model().conversation(thread_conv_)) {
                const auto status = linkLine(*cv, m);
                if (status != lv_label_get_text(link_)) lv_label_set_text(link_, status.c_str());
            }
        }
        if (page == kInfo && (c.what == Change::Conversations || c.what == Change::Settings)) invalidate();
        if (page == kThread && c.what == Change::Memo) invalidate();
    }

    bool memoActiveHere() const {
        const MemoState& mm = shell::model().memo;
        return (mm.phase == MemoState::Phase::Recording || mm.phase == MemoState::Phase::Recorded) &&
               mm.conv == top().arg;
    }
    void toggleMemo() {
        const MemoState& mm = shell::model().memo;
        if (memoActiveHere()) shell::backend().stopMemo(true);
        else if (mm.phase == MemoState::Phase::Idle) shell::backend().startMemo(top().arg);
    }
    static std::string memoLength(uint16_t ms) {
        const unsigned s = (ms + 500) / 1000;
        char b[16];
        std::snprintf(b, sizeof b, "%u:%02u", s / 60, s % 60);
        return b;
    }
    void buildMemoPanel(lv_obj_t* pg) {
        const MemoState& mm = shell::model().memo;
        lv_obj_t* box = lv_obj_create(pg);
        lv_obj_remove_style_all(box);
        lv_obj_set_size(box, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_border_width(box, 2, 0);
        lv_obj_set_style_border_side(box, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_color(box, theme::ink(), 0);
        lv_obj_set_style_pad_all(box, 4, 0);
        lv_obj_set_style_pad_row(box, 3, 0);
        lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);

        if (mm.phase == MemoState::Phase::Recording)
            w::label(box, TR(LV_SYMBOL_AUDIO " Recording voice note (max ") + memoLength(kMemoLimitMs) + ")", theme::kFontBody, true);
        else
            w::label(box, TR(LV_SYMBOL_AUDIO " Voice note ") + memoLength(mm.length_ms) + TR(" ready"), theme::kFontBody, true);
        lv_obj_t* r = w::buttonRow(box);
        w::button(r, TR(LV_SYMBOL_CLOSE " Discard"), [] { shell::backend().stopMemo(false); });
        lv_obj_t* s = w::button(r, TR(LV_SYMBOL_RIGHT " Send"), [] { shell::backend().stopMemo(true); }, true);
        lv_group_focus_obj(s);
    }

    bool onKey(uint32_t k) override {
        if (top().kind == kNew && k == LV_KEY_ENTER && recipient_ && w::focused()==recipient_) {
            startSms();
            return true;
        }
        if (top().kind == kThread && k == shell::kKeyMic) {
            const Conversation* c = shell::model().conversation(top().arg);
            if (c && c->kind == Kind::Lxmf) toggleMemo();
            else shell::toast(TR(LV_SYMBOL_AUDIO " Voice notes"), TR("Only in mesh (LXMF) conversations"));
            return true;
        }
        if (top().kind == kAddContact && contact_name_ && k == LV_KEY_ENTER) {
            saveContact();
            return true;
        }
        if (top().kind != kThread || !compose_) return false;
        if (k == LV_KEY_ENTER && w::focused() == compose_) {
            send();
            return true;
        }

        if (k >= 0x20 && k < 0x7F && w::focused() != compose_) lv_group_focus_obj(compose_);
        return false;
    }

    bool onAction() override {
        if (top().kind == kNew && recipient_ && w::focused()==recipient_) {
            startSms();
            return true;
        }
        if (top().kind == kThread) {
            if (memoActiveHere()) shell::backend().stopMemo(true);
            else send();
            return true;
        }
        if (top().kind == kList) {
            push(kNew);
            return true;
        }
        return false;
    }

protected:
    void build(lv_obj_t* root, const Page& p) override {
        rows_.clear();
        position_ = nullptr;
        candidate_first_ = 0;
        compose_ = nullptr;
        link_ = recipient_ = nullptr;
        latest_ = thread_ = nullptr;
        counter_ = nullptr;
        contact_name_ = nullptr;
        lv_obj_t* pg = w::page(root);
        switch (p.kind) {
            case kList: buildList(pg); break;
            case kThread: buildThread(pg, p.arg); break;
            case kNew: buildNew(pg); break;
            case kInfo: buildInfo(pg, p.arg); break;
            case kAddContact: buildAddContact(pg, p.arg); break;
        }
    }

    void leaving(const Page& p) override {
        if (p.kind == kThread) rememberDraft(p.arg);
    }

private:
    Kind kind_;

    void rememberDraft(uint32_t id) {
        if (compose_)
            if (auto* c = shell::model().conversation(id)) c->draft = lv_textarea_get_text(compose_);
    }

    void enterThread(uint32_t conv, uint32_t message = 0) {
        if (thread_conv_ && (kind_ == Kind::Sms || thread_conv_ != conv)) closeThread();
        focus_message_ = message;
        highlight_message_ = message;
        full_message_ = 0;
        window_first_ = SIZE_MAX;
        push(kThread, conv);
    }

    void closeThread() {
        if (thread_conv_) shell::backend().messageHistory(thread_conv_, HistoryAction::Close);
        thread_conv_ = 0;
        jumping_ = false;
        rows_.clear();
        position_ = nullptr;
        candidate_first_ = 0;
        refresh_ = false;
    }

    void buildList(lv_obj_t* pg) {
        w::header(pg, name(), TR("+ New"), [this] { push(kNew); });
        body_ = w::scrollBody(pg);
        Model& m = shell::model();
        if (kind_ == Kind::Sms) {
            if (m.status.sms_indexing) w::label(body_, TR("Checking SMS history..."), theme::kFontSmall);
            else if (m.status.sms_index_partial)
                w::row(body_, TR("Some SMS could not be loaded."), TR("Try again"), LV_SYMBOL_REFRESH,
                       [] { shell::backend().retrySmsHistory(); });
        }
        std::vector<const Conversation*> convs;
        for (const auto& c : m.conversations)
            if (c.kind == kind_) convs.push_back(&c);
        std::stable_sort(convs.begin(), convs.end(), [](const Conversation* a, const Conversation* b) {
            if (!!a->unread != !!b->unread) return a->unread != 0;
            return lastTime(*a) > lastTime(*b);
        });
        const int64_t now = shell::now();
        for (const Conversation* c : convs) {
            std::string preview;
            std::string time;
            if (!c->messages.empty()) {
                const size_t unread = firstUnread(*c);
                const Message& last = unread < c->messages.size() ? c->messages[unread] : c->messages.back();
                if (last.time) time = text::shortTime(last.time, now);
                preview = (last.outgoing ? TR("You: ") : "") + last.text;
                if (last.audio_ms) preview = TR("Voice note");
                for (auto& ch : preview)
                    if (ch == '\n') ch = ' ';
            }
            const uint32_t id = c->id;
            if (c->unread && !time.empty()) preview = time + " · " + preview;
            w::iconRow(body_, 0, c->title, preview, c->unread ? "" : time, [this, id] { enterThread(id); }, c->unread);
        }
        if (convs.empty() && (kind_ != Kind::Sms || (!m.status.sms_indexing && !m.status.sms_index_partial)))
            w::label(body_, TR("No conversations yet. Tap + New."), theme::kFontSmall);
        if (kind_ == Kind::Lxmf)
            w::row(body_, TR("LXMF node"), TR("Announce and network status"), LV_SYMBOL_RIGHT,
                   [] { shell::openApp("mesh"); });
    }

    void buildThread(lv_obj_t* pg, uint32_t conv_id) {
        Model& m = shell::model();
        Conversation* c = m.conversation(conv_id);
        if (!c) {
            w::header(pg, name());
            w::label(pg, TR("Conversation not found."));
            return;
        }

        if (c->kind == Kind::Lxmf) shell::backend().openConversation(c->kind, c->address, c->title);
        else shell::backend().messageHistory(conv_id, HistoryAction::Open, focus_message_);
        w::header(pg, c->title, TR("Info"), [this, conv_id] { push(kInfo, conv_id); });
        lv_obj_t* link = w::label(pg, linkLine(*c, m), theme::kFontSmall, false);
        link_ = link;
        lv_obj_set_style_border_width(link, 1, 0);
        lv_obj_set_style_border_side(link, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_color(link, theme::ink(), 0);

        thread_ = w::scrollBody(pg);
        lv_obj_set_style_pad_all(thread_, 4, 0);
        lv_obj_set_style_pad_row(thread_, 6, 0);
        thread_conv_ = conv_id;
        refresh_ = true;
        if (c->history_full) return;
        auto jump = [this] {
            const auto* cv = shell::model().conversation(thread_conv_);
            if (!cv || cv->history_loading) return;
            position_ = nullptr;
            focus_message_ = 0;
            if (!more_) { w::scrollEnd(thread_); return; }
            jumping_ = true;
            if (cv->history_newer) {
                if (!requestPage(HistoryAction::Latest)) jumping_ = false;
            } else {
                rows_.clear();
                fillThread();
            }
        };

        if (c->kind == Kind::Sms && c->sms_sender_id) {
            latest_ = w::latestButton(pg, jump);
            w::label(pg, TR("Sender ID only. Replies are unavailable."),theme::kFontSmall);
            return;
        }

        compose_ = nullptr;
        counter_ = nullptr;
        if (memoActiveHere()) {
            buildMemoPanel(pg);
            return;
        }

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

        compose_ = w::textarea(bar, c->kind == Kind::Sms ? "SMS" : TR("Message"), false);
        lv_obj_set_flex_grow(compose_, 1);
        lv_obj_set_width(compose_, 10);
        lv_obj_set_height(compose_, LV_SIZE_CONTENT);
        lv_obj_set_style_max_height(compose_, 52, 0);
        lv_textarea_set_text(compose_, c->draft.c_str());
        latest_ = w::latestButton(bar, jump);
        if (c->kind == Kind::Lxmf) w::button(bar, LV_SYMBOL_AUDIO, [this] { toggleMemo(); });
        w::button(bar, LV_SYMBOL_RIGHT, [this] { send(); }, true);

        if (c->kind == Kind::Sms) {
            counter_ = w::label(pg, "", theme::kFontSmall, false);
            lv_obj_set_style_text_align(counter_, LV_TEXT_ALIGN_RIGHT, 0);
            updateCounter();
            w::on(compose_, LV_EVENT_VALUE_CHANGED, [this] { updateCounter(); });
        }
        lv_group_focus_obj(compose_);
    }

    bool requestPage(HistoryAction action, uint32_t msg = 0) {
        if (!thread_ || !isOpen() || top().kind != kThread || top().arg != thread_conv_) return false;
        if (!shell::backend().messageHistory(thread_conv_, action, msg)) {
            shell::toast(TR("History unavailable"), TR("Try again"));
            return false;
        }
        if (action == HistoryAction::Full) full_message_ = msg;
        focus_message_ = action == HistoryAction::Back ? full_message_ : 0;
        window_first_ = SIZE_MAX;
        rows_.clear();
        refresh_ = true;
        if (action == HistoryAction::Back || action == HistoryAction::Full || action == HistoryAction::Retry)
            invalidate();
        return true;
    }

    void pageControl(const char* label, HistoryAction action, uint32_t msg = 0) {
        w::row(thread_, label, "", action == HistoryAction::Older ? LV_SYMBOL_UP :
                                    action == HistoryAction::Newer ? LV_SYMBOL_DOWN : LV_SYMBOL_RIGHT,
               [this, action, msg] { requestPage(action, msg); });
    }

    void localPage(const char* label, size_t first, bool older) {
        w::row(thread_, label, "", older ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, [this, first] {
            window_first_ = first;
            focus_message_ = 0;
            rows_.clear();
            refresh_ = true;
        });
    }

    void fillThread() {
        refresh_ = more_ = false;
        position_ = nullptr;
        candidate_first_ = 0;
        const auto* c = shell::model().conversation(thread_conv_);
        lv_obj_update_layout(thread_);
        lv_area_t view;
        lv_obj_get_content_coords(thread_, &view);
        uint32_t anchor = 0;
        lv_coord_t offset = 0;
        const bool redraw = !rows_.empty();
        if (!focus_message_ && lv_obj_get_scroll_bottom(thread_) > 1) {
            for (const auto& row : rows_) {
                lv_area_t box;
                lv_obj_get_coords(row.object, &box);
                if (box.y2 < view.y1) continue;
                anchor = row.id;
                offset = box.y1 - view.y1;
                break;
            }
        }
        rows_.clear();
        lv_obj_clean(thread_);
        if (!c) { w::label(thread_, TR("Conversation not found.")); return; }
        const size_t count = c->messages.size();
        const bool preview = std::any_of(c->messages.begin(), c->messages.end(),
                                         [](const Message& msg) { return msg.lxmf_preview; });
        const bool loading = !c->history_failed && (preview || c->history_loading);
        shown_unread_ = c->unread;
        if (loading || c->history_failed || (!count && c->unread)) {
            w::label(thread_, loading ? TR("Loading messages...") : TR("History unavailable"), theme::kFontSmall);
            if (!loading) pageControl(TR("Try again"), HistoryAction::Retry);
            // A snippet can help identify the thread, but never consumes the unread marker.
            if (preview) for (const auto& msg : c->messages)
                if (msg.lxmf_preview && !msg.text.empty()) bubble(thread_, msg, shell::now());
            lv_obj_scroll_to_y(thread_, 0, LV_ANIM_OFF);
            return;
        }
        if (!count) { w::label(thread_, TR("No messages yet."), theme::kFontSmall); return; }

        const size_t unread = firstUnread(*c);
        size_t selected = jumping_ ? count : unread;
        if (jumping_) window_first_ = SIZE_MAX;
        jumping_ = false;
        if (focus_message_) {
            for (size_t i = 0; i < count; ++i)
                if (c->messages[i].id == focus_message_) { selected = i; break; }
        }
        const size_t latest = count > kThreadPageSize ? count - kThreadPageSize : 0;
        const bool manual = window_first_ != SIZE_MAX;
        const size_t first = std::min(latest, anchor ? rendered_first_ : manual ? window_first_ : selected);
        rendered_first_ = first;
        const size_t end = std::min(count, first + kThreadPageSize);
        if (first) localPage(TR("Older messages"), first > kThreadPageSize ? first - kThreadPageSize : 0, true);
        else if (c->history_older) pageControl(c->history_full ? TR("Previous part") : TR("Older messages"), HistoryAction::Older);

        const auto now = shell::now();
        lv_obj_t* target = nullptr;
        lv_obj_t* unreadTag = nullptr;
        lv_obj_t* keep = nullptr;
        lv_obj_t* last = nullptr;
        bool missingSms = false;
        for (size_t i = first; i < end; ++i) {
            const auto& msg = c->messages[i];
            const bool incomingUnread = i >= unread && !msg.outgoing && !msg.direct_read &&
                                        (!msg.lxmf_counter || msg.lxmf_unread);
            if (i == unread && !c->history_full) unreadTag = w::tag(thread_, TR("Unread"));
            last = bubble(thread_, msg, now);
            if (anchor && msg.id == anchor) keep = last;
            rows_.push_back({last, msg.id, incomingUnread,
                             msg.sms_durable && !msg.sms_unavailable && !msg.lxmf_more && !msg.lxmf_unavailable &&
                             (!msg.text.empty() || msg.audio_ms)});
            missingSms |= msg.sms_unavailable;
            if (i == selected) target = last;
            // The one-shot jump and the persistent lock-screen selection are
            // separate. A read receipt must not reset either the border or scroll.
            if (highlight_message_ ? msg.id == highlight_message_ : i == selected)
                lv_obj_set_style_border_width(lv_obj_get_child(last, 0), 2, 0);
            if (msg.lxmf_more && !c->history_full) pageControl(TR("Full message"), HistoryAction::Full, msg.id);
        }
        if (missingSms) pageControl(TR("Try again"), HistoryAction::Retry);
        more_ = end < count || c->history_newer;
        if (end < count) localPage(TR("Newer messages"), end, false);
        else if (c->history_newer) pageControl(c->history_full ? TR("Next part") : TR("Newer messages"), HistoryAction::Newer);

        lv_obj_update_layout(thread_);
        if (unreadTag && target && selected == unread && !focus_message_ &&
            lv_obj_get_height(unreadTag) + lv_obj_get_height(target) + 8 < lv_obj_get_content_height(thread_))
            target = unreadTag;
        position_ = keep ? keep : target;
        position_offset_ = keep ? offset : 0;
        position_height_ = lv_obj_get_height(thread_);
        bottom_ = !position_ && (redraw || (!manual && !c->history_full && !c->history_newer));
        if (bottom_) position_ = last;
        positionThread();
        focus_message_ = 0;
    }

    void positionThread() {
        if (!position_) lv_obj_scroll_to_y(thread_, 0, LV_ANIM_OFF);
        else if (bottom_) w::scrollEnd(thread_);
        else {
            lv_area_t box, view;
            lv_obj_get_content_coords(thread_, &view);
            lv_obj_get_coords(position_, &box);
            lv_obj_scroll_to_y(thread_, lv_obj_get_scroll_y(thread_) + box.y1 - view.y1 - position_offset_, LV_ANIM_OFF);
        }
    }

    lv_obj_t* bubble(lv_obj_t* parent, const Message& msg, int64_t now) {
        lv_obj_t* line = lv_obj_create(parent);
        lv_obj_remove_style_all(line);
        lv_obj_set_size(line, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(line, msg.outgoing ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                              LV_FLEX_ALIGN_START);
        lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* b = lv_obj_create(line);
        lv_obj_remove_style_all(b);
        lv_obj_set_style_border_color(b, theme::ink(), 0);
        lv_obj_set_style_border_width(b, msg.outgoing ? 2 : 1, 0);
        lv_obj_set_style_radius(b, 6, 0);
        lv_obj_set_style_pad_all(b, 4, 0);
        lv_obj_set_style_pad_row(b, 1, 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_size(b, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

        std::string body = text::foldForFont(msg.text);
        if (msg.audio_ms) {
            const MemoState& mm = shell::model().memo;
            const bool playing = mm.phase == MemoState::Phase::Playing && mm.msg == msg.id;
            std::string head = std::string(playing ? TR(LV_SYMBOL_STOP " Playing ") : TR(LV_SYMBOL_PLAY " Voice note ")) +
                               memoLength(msg.audio_ms);
            if (!msg.outgoing && !msg.audio_played) head += TR(" - new");
            body = body.empty() ? head : head + "\n" + body;
            lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
            const uint32_t conv = thread_conv_, id = msg.id;
            w::onClick(b, [conv, id] { shell::backend().playMemo(conv, id); });
        }
        // The persisted record carries the protocol, not the physical carrier.
        std::string meta = text::shortTime(msg.time, now) + " - " +
                           (kind_ == Kind::Lxmf && msg.via == Via::LoRa ? "LXMF" : viaText(msg.via));
        if (msg.outgoing) meta += std::string(" ") + (msg.sms_uncertain?TR("unconfirmed"):deliveryText(msg.state));
        if (msg.outgoing && msg.state == Delivery::Failed && !msg.sms_error.empty())
            meta += "\n" + text::foldForFont(msg.sms_error);

        lv_point_t sz;
        lv_txt_get_size(&sz, body.c_str(), theme::kFontBody, 0, 0, kBubbleTextW, LV_TEXT_FLAG_NONE);
        lv_point_t msz;
        lv_txt_get_size(&msz, meta.c_str(), theme::kFontSmall, 0, 0, kBubbleTextW, LV_TEXT_FLAG_NONE);
        const lv_coord_t width = std::max(sz.x, msz.x) + 2;

        lv_obj_t* t = lv_label_create(b);
        lv_obj_remove_style_all(t);
        lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(t, width);
        lv_label_set_text(t, body.c_str());

        lv_obj_t* mt = lv_label_create(b);
        lv_obj_remove_style_all(mt);
        lv_obj_set_style_text_font(mt, theme::kFontSmall, 0);
        lv_obj_set_width(mt, width);
        lv_obj_set_style_text_align(mt, msg.outgoing ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
        lv_label_set_text(mt, meta.c_str());
        return line;
    }

    void updateCounter() {
        if (!counter_ || !compose_) return;
        const auto len = text::smsLength(lv_textarea_get_text(compose_));
        if (len.segments <= 1) lv_label_set_text_fmt(counter_, "%d/%d%s", len.units, len.per_segment, len.gsm7 ? "" : " UCS-2");
        else lv_label_set_text_fmt(counter_, TR("%d SMS - %d left%s"), len.segments, len.left, len.gsm7 ? "" : " - UCS-2");
    }

    void send() {
        if (top().kind != kThread || !compose_) return;
        std::string txt = lv_textarea_get_text(compose_);
        while (!txt.empty() && (txt.back() == '\n' || txt.back() == ' ')) txt.pop_back();
        if (txt.empty()) return;
        const uint32_t conv = top().arg;
        Conversation* c = shell::model().conversation(conv);
        if (!c) return;
        if (c->kind == Kind::Sms && (!shell::model().settings.voiceOn() || !shell::model().status.onNetwork())) {
            auto& model = shell::model();
            model.status.sms_error = model.settings.radio_silence ? TR("Radio silence is active.") :
                !model.settings.voiceOn() ? TR("Enable voice in Quick controls.") : modemText(model.status);
            shell::toast(TR("SMS not sent"), model.status.sms_error);
            return;
        }
        auto doSend = [this, conv, txt] {
            if (!isOpen() || !compose_ || top().kind!=kThread || top().arg!=conv) return;
            if (!shell::backend().sendMessage(conv, txt)) return;
            if (auto* thread = shell::model().conversation(conv)) thread->draft.clear();
            if (compose_) lv_textarea_set_text(compose_, "");
            updateCounter();
            window_first_ = SIZE_MAX;
            rows_.clear();
            refresh_ = true;
        };

        const auto len = c->kind == Kind::Sms ? text::smsLength(txt) : text::SmsLength{};
        if (len.segments > 8) { shell::toast(TR("SMS too long"), TR("Up to eight segments per send.")); return; }
        if (c->kind == Kind::Sms && len.segments >= 3) {
            w::confirm(TR("Send ") + std::to_string(len.segments) + " SMS?",
                       TR("This message is long and goes out as ") + std::to_string(len.segments) + " SMS.", TR("Send"),
                       doSend);
            return;
        }
        doSend();
    }

    void buildNew(lv_obj_t* pg) {
        w::header(pg, TR("New message"));
        body_ = w::scrollBody(pg);
        Model& m = shell::model();
        if (kind_==Kind::Sms && m.features.cellular) buildNewSms();
        buildNewContacts(m);
    }

    void startSms() {
        const std::string n = lv_textarea_get_text(recipient_);
        shell::compose(Kind::Sms, n, n);
    }

    void buildNewSms() {
        w::section(body_, TR("SMS to a number"));
        lv_obj_t* r = lv_obj_create(body_);
        lv_obj_remove_style_all(r);
        lv_obj_set_size(r, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_hor(r, 4, 0);
        lv_obj_set_style_pad_column(r, 4, 0);
        lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t* num = w::textarea(r, "+39 ...", true);
        recipient_ = num;
        lv_textarea_set_accepted_chars(num, "+0123456789 ");
        lv_obj_set_flex_grow(num, 1);
        lv_obj_set_width(num, 10);
        w::button(r, "SMS", [this] { startSms(); });
        lv_group_focus_obj(num);
    }

    void buildNewContacts(Model& m) {
        const bool sms=kind_==Kind::Sms;
        w::section(body_, TR("Contacts"));
        bool anyContact = false;
        for(const auto& c:m.contacts){
            if(sms?c.phone.empty():c.lxmf.empty())continue;
            anyContact = true;
            w::row(body_,c.name,sms?c.phone:text::shortHash(c.lxmf),LV_SYMBOL_RIGHT,[c,sms]{
                shell::compose(sms?Kind::Sms:Kind::Lxmf,sms?c.phone:c.lxmf,c.name);
            });
        }
        if (!anyContact)
            w::row(body_, TR("Add contact"), sms ? TR("Phone number") : TR("LXMF address"),
                   LV_SYMBOL_RIGHT, [] { shell::openApp("contacts"); });
        if(sms)return;
        w::section(body_, TR("Heard on the mesh"));
        int n = 0;
        for (const auto& a : m.mesh.announces) {
            if (a.propagation_node) continue;
            const Announce an = a;
            w::row(body_, an.name.empty() ? text::shortHash(an.hash) : an.name,
                   text::shortHash(an.hash) + " · " + std::to_string(an.hops) + TR(" hops"), LV_SYMBOL_RIGHT,
                   [an] { shell::compose(Kind::Lxmf, an.hash, an.name.empty() ? text::shortHash(an.hash) : an.name); });
            ++n;
        }
        if (!n) w::label(body_, TR("No announces heard yet."), theme::kFontSmall);
    }

    void buildInfo(lv_obj_t* pg, uint32_t conv_id) {
        Model& m = shell::model();
        Conversation* c = m.conversation(conv_id);
        w::header(pg, TR("Info"));
        if (c) w::label(pg, c->title, theme::kFontBody, false);
        body_ = w::scrollBody(pg);
        if (!c) return;

        if (c->kind == Kind::Sms && c->sms_sender_id) {
            w::label(body_, TR("Sender ID only. Replies are unavailable."),theme::kFontSmall);
            return;
        }

        if (const Contact* ct = contactFor(*c)) {
            const uint32_t id = ct->id;
            w::row(body_, ct->name, TR("In your contacts"), LV_SYMBOL_RIGHT, [id] { shell::openContact(id); });
        } else {
            w::button(w::buttonRow(body_), TR(LV_SYMBOL_PLUS " Add to contacts"), [this, conv_id] { push(kAddContact, conv_id); },
                      true);
        }
        switch (c->kind) {
            case Kind::Lxmf:
                w::section(body_, TR("LXMF destination"));
                w::label(body_, c->address, theme::kFontSmall);
                w::label(body_,
                         TR("Reticulum encrypts messages end to end. Routes can use Wi-Fi, LTE or LoRa. A propagation node can keep messages for an offline recipient."),
                         theme::kFontSmall);
                break;
            case Kind::Sms:
                w::section(body_, TR("Phone number"));
                w::label(body_, c->address);
                w::label(body_, TR("SMS is not encrypted: the operator can read it."), theme::kFontSmall);
                if (m.features.cellular)
                    w::button(w::buttonRow(body_), TR(LV_SYMBOL_CALL " Call"), [n = c->address] { shell::dial(n); });
                break;
        }
    }

    static const Contact* contactFor(const Conversation& c) {
        for (const auto& k : shell::model().contacts)
            if (c.kind == Kind::Lxmf ? k.lxmf == c.address : (!k.phone.empty() && k.phone == c.address)) return &k;
        return nullptr;
    }

    void buildAddContact(lv_obj_t* pg, uint32_t conv_id) {
        const Conversation* c = shell::model().conversation(conv_id);
        w::header(pg, TR("Add to contacts"), TR("Save"), [this] { saveContact(); });
        body_ = w::scrollBody(pg);
        if (!c) return;
        lv_obj_set_style_pad_hor(body_, 4, 0);
        w::section(body_, TR("Name"));
        contact_name_ = w::textarea(body_, TR("Name"), true);
        lv_textarea_set_max_length(contact_name_, 40);

        if (c->title != text::shortHash(c->address) && c->title != c->address)
            lv_textarea_set_text(contact_name_, c->title.c_str());
        w::section(body_, c->kind == Kind::Lxmf ? TR("LXMF address") : TR("Phone"));
        w::label(body_, c->address, theme::kFontSmall);
        lv_group_focus_obj(contact_name_);
    }

    void saveContact() {
        if (top().kind != kAddContact || !contact_name_) return;
        Model& m = shell::model();
        Conversation* c = m.conversation(top().arg);
        if (!c) return;
        Contact k;
        k.name = lv_textarea_get_text(contact_name_);
        if (k.name.empty()) {
            shell::toast(TR("Contact not saved"), TR("It needs a name"));
            return;
        }
        if (contactFor(*c)) {
            onBack();
            return;
        }
        if (c->kind == Kind::Lxmf) k.lxmf = c->address;
        else k.phone = c->address;
        uint32_t max_id = 0;
        for (const auto& x : m.contacts) max_id = std::max(max_id, x.id);
        k.id = max_id + 1;
        m.contacts.push_back(k);
        c->title = k.name;
        shell::backend().saveContact(k);
        contact_name_ = nullptr;
        shell::toast(TR("Contact added"), k.name);
        onBack();
    }

    lv_obj_t* contact_name_ = nullptr;
    lv_obj_t* compose_ = nullptr;
    lv_obj_t* recipient_ = nullptr;
    lv_obj_t* link_ = nullptr;
    bool jumping_ = false, more_ = false;
    lv_obj_t* latest_ = nullptr;
    lv_obj_t* thread_ = nullptr;
    lv_obj_t* counter_ = nullptr;
    uint32_t thread_conv_ = 0;
    uint32_t focus_message_ = 0;
    uint32_t highlight_message_ = 0;
    uint32_t full_message_ = 0;
    size_t window_first_ = SIZE_MAX;
    size_t rendered_first_ = 0;
    uint16_t shown_unread_ = 0;
    struct Row { lv_obj_t* object; uint32_t id; bool unread, complete; };
    std::vector<Row> rows_;
    lv_obj_t* position_ = nullptr;
    lv_coord_t position_offset_ = 0, position_height_ = 0;
    bool bottom_ = false;
    uint32_t candidate_first_ = 0, candidate_last_ = 0, candidate_since_ = 0;
    lv_coord_t candidate_y_ = 0;
    bool refresh_ = false;
};

}

App* makeMessages(model::Kind k) { return new Messages(k); }

}
