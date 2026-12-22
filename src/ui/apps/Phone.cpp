#include "../I18n.h"

#include "../Shell.h"
#include "../Text.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "Apps.h"

namespace jacce::ui::apps {

namespace {

using namespace jacce::model;

enum PageKind { kPad, kRecent };

class Phone final : public PagedApp {
public:
    const char* id() const override { return "phone"; }
    const char* name() const override { return shell::model().features.cellular ? TR("Phone") : "112"; }
    const char* icon() const override { return LV_SYMBOL_CALL; }
    char shortcut() const override { return 'p'; }

    bool available() const override { return shell::model().features.phone(); }
    uint32_t badge() const override { return shell::model().missedCalls(); }
    void openItem(uint32_t) override { reset(kPad); openRecent(); }

    void tick(uint32_t now) override {
        PagedApp::tick(now);
        if (first_unseen_ && top().kind == kRecent && shell::canReadMessages()) {
            lv_obj_update_layout(body_);
            lv_obj_scroll_to_view(first_unseen_, LV_ANIM_OFF);
            first_unseen_ = nullptr;
        }
    }

    void onChange(const Change& c) override {
        if (!isOpen()) return;
        if (c.what == Change::CallLog) invalidate();
        if ((c.what == Change::Status || c.what == Change::Settings) && top().kind == kPad && status_) {
            lv_label_set_text(status_, statusLine().c_str());
        }
    }

    bool onKey(uint32_t k) override {
        if (top().kind == kPad && k == LV_KEY_ENTER && number_ && w::focused() == number_) {
            call();
            return true;
        }
        return false;
    }
    bool onAction() override {
        if (top().kind == kPad && number_) call();
        return true;
    }

protected:
    void build(lv_obj_t* root, const Page& p) override {
        number_ = nullptr;
        status_ = nullptr;
        first_unseen_ = nullptr;
        lv_obj_t* pg = w::page(root);
        if (p.kind == kPad) buildPad(pg);
        else buildRecent(pg);
    }
    void leaving(const Page& p) override {
        if (p.kind == kPad && number_) draft_ = lv_textarea_get_text(number_);
    }

private:
    static std::string statusLine() {
        if (shell::model().settings.lteMode() == LteMode::Data) return TR("Voice and SMS off");
        const Status& st = shell::model().status;
        return std::string(TR(LV_SYMBOL_VOLUME_MAX " Speakerphone · ")) +
               (st.modem == ModemState::Idle ? modemText(st) : TR("modem ") + modemText(st));
    }

    void call() {
        if (!number_) return;
        const std::string n = lv_textarea_get_text(number_);
        if (n.empty()) {
            shell::toast(TR("Number"), TR("Check the phone number."));
            lv_group_focus_obj(number_);
            return;
        }
        shell::dial(n);
    }

    void buildEmergency(lv_obj_t* pg) {
        w::header(pg, TR("Emergency call"));
        w::label(pg,
                 TR("Calls and messages go over Reticulum. The modem is a data link; it still calls 112, also without "
                 "a SIM where the network allows it."),
                 theme::kFontSmall);
        lv_obj_t* r = w::buttonRow(pg);
        lv_obj_t* b = w::button(r, TR(LV_SYMBOL_CALL " Call 112"), [] { shell::dial("112"); }, true);
        lv_obj_set_width(b, 170);
        status_ = w::label(pg, statusLine(), theme::kFontStatus, false);
        lv_obj_set_style_text_align(status_, LV_TEXT_ALIGN_CENTER, 0);
    }

    void buildPad(lv_obj_t* pg) {
        if (!shell::model().features.cellular) return buildEmergency(pg);
        const uint32_t missed = shell::model().missedCalls();
        std::string recent = TR("Recent");
        if (missed) recent += " " + std::to_string(missed);
        w::header(pg, TR("Phone"), recent.c_str(), [this] { openRecent(); });
        number_ = w::textarea(pg, TR("Number"), true);
        lv_obj_set_style_text_font(number_, theme::kFontTitle, 0);
        lv_obj_set_style_text_align(number_, LV_TEXT_ALIGN_CENTER, 0);
        lv_textarea_set_accepted_chars(number_, "+0123456789*# ");
        w::keyboardDedicated(number_);
        lv_textarea_set_max_length(number_, 24);
        lv_textarea_set_text(number_, draft_.c_str());

        static const char* kPad[] = {"1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n",
                                     "*", "0", "#", "\n", "+", LV_SYMBOL_BACKSPACE, ""};
        lv_obj_t* pad = lv_btnmatrix_create(pg);
        lv_btnmatrix_set_map(pad, kPad);
        w::keypadStyle(pad);
        lv_obj_set_width(pad, LV_PCT(100));
        lv_obj_set_flex_grow(pad, 1);
        lv_obj_set_style_pad_all(pad, 3, 0);
        lv_obj_set_style_pad_gap(pad, 3, 0);
        lv_obj_set_style_text_font(pad, theme::kFontTitle, 0);
        lv_group_remove_obj(pad);
        w::on(pad, LV_EVENT_VALUE_CHANGED, [this, pad] {
            const char* t = lv_btnmatrix_get_btn_text(pad, lv_btnmatrix_get_selected_btn(pad));
            if (!t || !number_) return;
            if (std::string(t) == LV_SYMBOL_BACKSPACE) lv_textarea_del_char(number_);
            else lv_textarea_add_text(number_, t);
        });

        lv_obj_t* r = w::buttonRow(pg);
        lv_obj_t* b = w::button(r, TR(LV_SYMBOL_CALL " Call"), [this] { call(); }, true);
        lv_obj_set_width(b, 150);
        status_ = w::label(pg, statusLine(), theme::kFontStatus, false);
        lv_obj_set_style_text_align(status_, LV_TEXT_ALIGN_CENTER, 0);
        lv_group_focus_obj(number_);
    }

    void openRecent() {
        show_unseen_ = true;
        push(kRecent);
    }

    void buildRecent(lv_obj_t* pg) {
        Model& m = shell::model();
        w::header(pg, TR("Recent calls"));
        body_ = w::scrollBody(pg);
        const int64_t now = shell::now();
        if (!m.call_log.empty())
            w::label(body_, TR("Choose a number to put it on the keypad."), theme::kFontSmall);
        for (size_t i = 0; i < m.call_log.size(); ++i) {
            const auto& e = m.call_log[i];
            const bool missed = e.dir == CallDir::Missed;
            const bool unseen = missed && !e.seen;
            const std::string number = e.number;
            const std::string title = number.empty() ? TR("Unknown caller") : e.name.empty() ? number : e.name;
            std::string sub;
            if (!e.name.empty() && !number.empty()) sub = number + " · ";
            if (missed) {
                if (!unseen) sub += TR("Missed");
            } else {
                sub += e.dir == CallDir::Incoming ? TR("Incoming") : TR("Outgoing");
                sub += " · " + text::duration(e.duration_s);
            }
            if (unseen) sub += text::shortTime(e.time, now);
            w::Fn choose;
            if (!number.empty()) choose = [this, number] {
                draft_ = number;
                onBack();
            };
            auto* row = w::row(body_, title, sub, unseen ? "" : text::shortTime(e.time, now), std::move(choose));
            if (!sub.empty()) {
                auto* detail = lv_obj_get_child(row, 1);
                lv_label_set_long_mode(detail, LV_LABEL_LONG_WRAP);
                lv_obj_set_height(detail, LV_SIZE_CONTENT);
            }
            if (unseen) {
                if (show_unseen_ && !first_unseen_) first_unseen_ = row;
                auto* line = lv_obj_get_child(row, 0);
                auto* tag = w::tag(line, TR("Missed"));
                // Only acknowledge the exact caller whose row has reached the display.
                w::on(tag, LV_EVENT_DRAW_POST_END, [this, i, number, time = e.time, line] {
                    if (!isOpen() || !shell::canReadMessages() || top().kind != kRecent) return;
                    lv_area_t view, title;
                    lv_obj_get_coords(body_, &view);
                    lv_obj_get_coords(line, &title);
                    if (title.y1 < view.y1 || title.y2 > view.y2) return;
                    const auto& calls = shell::model().call_log;
                    if (i < calls.size() && !calls[i].seen && calls[i].dir == CallDir::Missed &&
                        calls[i].time == time && calls[i].number == number)
                        shell::backend().markCallSeen(i);
                });
            }
        }
        show_unseen_ = false;
        if (m.call_log.empty()) w::label(body_, TR("No calls yet."), theme::kFontSmall);
    }

    bool show_unseen_ = false;
    lv_obj_t* first_unseen_ = nullptr;
    lv_obj_t* number_ = nullptr;
    lv_obj_t* status_ = nullptr;
    std::string draft_;
};

}

App* makePhone() { return new Phone(); }

}
