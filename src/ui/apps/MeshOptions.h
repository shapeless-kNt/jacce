#pragma once

#include "../I18n.h"
#include "../Shell.h"
#include "../Widgets.h"

namespace jacce::ui::apps::meshOptions {

inline void announceInterval(lv_obj_t* parent, const char* label = TR("Announce every")) {
    const unsigned minutes = shell::model().settings.announce_min;
    const std::string interval = !minutes ? TR("Off")
        : minutes % 60 ? std::to_string(minutes) + " min" : std::to_string(minutes / 60) + " h";
    w::valueRow(parent, label, interval, [] {
        auto select = [](uint16_t value) {
            return [value] {
                shell::model().settings.announce_min = value;
                shell::settingsChanged();
            };
        };
        w::choose(TR("Announce every"), {
            {TR("Off"), select(0)}, {TR("30 min (default)"), select(30)},
            {"1 h", select(60)}, {"2 h", select(120)}, {"6 h", select(360)}
        });
    });
}

inline void propagation(lv_obj_t* parent) {
    const bool enabled = shell::model().settings.propagation;
    w::valueRow(parent, TR("Use a propagation node"), enabled ? "Auto" : TR("Off"), [] {
        auto& settings = shell::model().settings;
        settings.propagation = !settings.propagation;
        shell::settingsChanged();
    });
}

}
