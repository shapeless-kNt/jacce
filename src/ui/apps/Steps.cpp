#include "Apps.h"
#include "../I18n.h"
#include "../Shell.h"
#include "../Theme.h"
#include "../Widgets.h"

#include <algorithm>
#include <cstdlib>

namespace jacce::ui::apps {
void toggleFallDetection();

namespace {
class Steps final : public PagedApp {
    unsigned goal_ = 6000;
    bool fall_ready_ = false;
    std::string result_;
    enum { Summary, Advanced };

    void chooseGoal() {
        std::vector<std::pair<std::string, w::Fn>> choices;
        for (unsigned n : {1000u, 3000u, 6000u, 10000u, 15000u, 20000u}) {
            choices.emplace_back(std::to_string(n), [this, n] {
                if (shell::backend().utilitySave("stepgoal", std::to_string(n))) {
                    goal_ = n;
                    invalidate();
                } else shell::toast(TR("Step goal"), TR("Could not save goal"));
            });
        }
        w::choose(TR("Step goal"), choices);
    }

public:
    const char* id() const override { return "steps"; }
    const char* name() const override { return TR("Steps"); }
    const char* icon() const override { return LV_SYMBOL_GPS; }
    char shortcut() const override { return 'z'; }

    void onStart(lv_obj_t* root) override {
        const auto saved = shell::backend().utilityLoad("stepgoal");
        const auto goal = std::strtoul(saved.c_str(), nullptr, 10);
        if (goal >= 1000 && goal <= 30000) goal_ = goal;
        PagedApp::onStart(root);
    }

    void onChange(const Change& c) override {
        if (!isOpen()) return;
        const auto& motion = shell::model().motion;
        const bool changed = top().kind == Summary || fall_ready_ != motion.fall_ready || result_ != motion.result;
        if (c.what == Change::Settings || (c.what == Change::Motion && changed)) invalidate();
    }

protected:
    void build(lv_obj_t* root, const Page& page) override {
        const auto& m = shell::model();
        const auto& s = m.settings;
        auto* pg = w::page(root);
        w::header(pg, page.kind == Advanced ? TR("Advanced") : TR("Steps"));
        body_ = w::scrollBody(pg);

        if (page.kind == Advanced) {
            fall_ready_ = m.motion.fall_ready;
            result_ = m.motion.result;
            w::valueRow(body_, TR("Motion wake"), s.motion_wake ? TR("On") : TR("Off"), [] {
                auto& settings = shell::model().settings;
                settings.motion_wake = !settings.motion_wake;
                shell::settingsChanged();
            });
            w::valueRow(body_, TR("Detect falls"), s.fall_detection ?
                (m.motion.fall_ready ? TR("On") : TR("Not ready")) : TR("Off"), toggleFallDetection);
            w::label(body_, TR("The motion sensor switches off when counting, motion wake and fall detection are all off."), theme::kFontSmall);
            w::button(w::buttonRow(body_), TR("Reset step counter"), [] {
                w::confirm(TR("Reset step counter"), TR("The count starts again at zero."), TR("Reset"),
                           [] { shell::backend().resetSteps(); });
            });
            if (!m.motion.result.empty()) w::label(body_, TR(m.motion.result.c_str()), theme::kFontSmall);
            return;
        }

        const auto count = std::to_string(m.motion.steps);
        auto* font = theme::kFontHuge;
        if (lv_txt_get_width(count.c_str(), count.size(), font, 0, LV_TEXT_FLAG_NONE) > 208)
            font = theme::kFontTitle;
        auto* big = w::label(body_, count, font, false);
        lv_obj_set_width(big, 220);
        lv_obj_set_style_text_align(big, LV_TEXT_ALIGN_CENTER, 0);
        const char* status = !s.step_counter ? TR("Counting disabled") :
            !m.motion.available || !m.motion.counting ? TR("Sensor unavailable") :
            m.motion.stationary ? TR("Stationary") : TR("Steps since reset");
        auto* sub = w::label(body_, status, theme::kFontSmall);
        lv_obj_set_width(sub, 220);
        lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
        w::button(w::buttonRow(body_), s.step_counter ? TR("Stop counting") : TR("Start counting"), [] {
            auto& settings = shell::model().settings;
            settings.step_counter = !settings.step_counter;
            shell::settingsChanged();
        }, true);

        auto* bar = lv_bar_create(body_);
        lv_obj_set_size(bar, 216, 10);
        lv_bar_set_range(bar, 0, 100);
        lv_bar_set_value(bar, int(std::min<uint64_t>(100, uint64_t(m.motion.steps) * 100 / goal_)), LV_ANIM_OFF);
        lv_obj_set_style_bg_color(bar, theme::paper(), LV_PART_MAIN);
        lv_obj_set_style_border_width(bar, 1, LV_PART_MAIN);
        lv_obj_set_style_border_color(bar, theme::ink(), LV_PART_MAIN);
        lv_obj_set_style_bg_color(bar, theme::ink(), LV_PART_INDICATOR);
        w::valueRow(body_, TR("Step goal"), std::to_string(goal_), [this] { chooseGoal(); });
        w::row(body_, TR("Advanced"), "", LV_SYMBOL_RIGHT, [this] { push(Advanced); });
    }
};
}
App* makeSteps() { return new Steps; }
}
