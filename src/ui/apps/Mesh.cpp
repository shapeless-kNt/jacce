#include "../I18n.h"

#include <algorithm>
#include <cstdio>

#include "../Shell.h"
#include "../Text.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "Apps.h"
#include "MeshOptions.h"

namespace jacce::ui::apps {

namespace {

using namespace jacce::model;

enum PageKind { kOverview, kHeard, kNode, kLinks, kAdvanced };

class Mesh final : public PagedApp {
public:
    const char* id() const override { return "mesh"; }
    const char* name() const override { return TR("LXMF node"); }
    const char* icon() const override { return LV_SYMBOL_SHUFFLE; }
    char shortcut() const override { return 'r'; }

    void onChange(const Change& c) override {
        if (isOpen() && (c.what == Change::Mesh || c.what == Change::Status || c.what == Change::Settings))
            invalidate();
    }
    bool onAction() override {
        if (top().kind != kOverview) return false;
        announce();
        return true;
    }

protected:
    void build(lv_obj_t* root, const Page& p) override {
        lv_obj_t* pg = w::page(root);
        switch (p.kind) {
            case kOverview: buildOverview(pg); break;
            case kHeard: buildHeard(pg); break;
            case kNode: buildNode(pg); break;
            case kLinks: buildLinks(pg); break;
            case kAdvanced: buildAdvanced(pg); break;
        }
    }

private:
    static void announce() {
        shell::backend().announce();
        shell::toast(TR("Announce requested"), TR("Uses enabled Reticulum interfaces."));
    }

    void buildOverview(lv_obj_t* pg) {
        Model& m = shell::model();
        const int64_t now = shell::now();
        w::header(pg, TR("LXMF node"), TR("Announce"), announce);
        body_ = w::scrollBody(pg);

        w::row(body_, m.settings.nameFor(m.settings.lxmf_name),
               std::string(TR("Last announce")) + " · " + text::ago(m.mesh.last_announce, now), "", {});
        w::row(body_, TR("Heard nodes"), std::to_string(m.mesh.announces.size()),
               LV_SYMBOL_RIGHT, [this] { push(kHeard); });
        const Settings& set = m.settings;
        const char* lora = !m.status.lora_ok ? TR("down") : m.loraTransmits() ? "RX/TX" : TR("RX only");
        const std::string hub = set.hub_host.empty() ? TR("no hub")
                                : m.status.hub_up ? (m.status.uplink == Uplink::Wifi ? TR("hub via Wi-Fi") : TR("hub via LTE"))
                                                  : TR("hub waiting");
        w::row(body_, TR("Interfaces"), std::string("LoRa ") + lora + " · " + hub, LV_SYMBOL_RIGHT, [this] { push(kLinks); });
        if (!m.settings.propagation) {
            w::row(body_, TR("Propagation node"), TR("Off"), LV_SYMBOL_RIGHT, [this] { push(kAdvanced); });
        } else {
            std::string sub = TR("last sync ") + text::ago(m.mesh.last_sync, now);
            if (!m.mesh.sync_state.empty()) sub += std::string(" · ") + TR(m.mesh.sync_state.c_str());
            w::row(body_, m.mesh.propagation_node.empty() ? TR("No propagation node yet") : m.mesh.propagation_node, sub,
                   TR("Sync"), [] { shell::sync(); });
        }
        w::row(body_, TR("Advanced"), TR("Address, routing and sync"), LV_SYMBOL_RIGHT,
               [this] { push(kAdvanced); });
    }

    void buildAdvanced(lv_obj_t* pg) {
        const auto& mesh = shell::model().mesh;
        w::header(pg, TR("Advanced"));
        body_ = w::scrollBody(pg);
        meshOptions::announceInterval(body_);
        meshOptions::propagation(body_);
        w::section(body_, TR("LXMF address"));
        w::label(body_, mesh.identity_hash.empty() ? TR("(starting)") : mesh.identity_hash, theme::kFontSmall);
        w::row(body_, TR("Known paths"), "", std::to_string(mesh.paths), {});
    }

    void buildLinks(lv_obj_t* pg) {
        Model& m = shell::model();
        w::header(pg, TR("Interfaces"));
        body_ = w::scrollBody(pg);
        const char* lora = !m.status.lora_ok ? TR("down") : m.loraTransmits() ? "RX/TX" : TR("RX only");
        w::row(body_, "LoRa", m.mesh.lora_summary, lora, {});
        const Settings& set = m.settings;
        std::string wifi = !set.wifiOn() ? TR("off")
                           : m.status.wifi == WifiState::Connected ? TR("connected")
                           : m.status.wifi == WifiState::Connecting ? TR("joining")
                                                                     : TR("no network");
        w::row(body_, "Wi-Fi", m.status.wifi == WifiState::Connected ? m.status.wifi_ssid : "", wifi, {});
        std::string lte;
        if (!set.modem_power || m.status.modem == ModemState::Off) lte = TR("modem off");
        else if (set.lteData() == LteData::Off) lte = set.radio_silence ? TR("silenced") : TR("data off");
        else if (m.status.data == DataLink::Up) lte = TR("data up");
        else if (m.status.data == DataLink::Starting) lte = TR("connecting");
        else lte = set.lteData() == LteData::OnDemand ? TR("on demand") : TR("down");
        w::row(body_, "LTE", "", lte, {});
        std::string hub = set.hub_host.empty() ? TR("no hub")
                          : m.status.hub_up ? (m.status.uplink == Uplink::Wifi ? TR("via Wi-Fi") : TR("via LTE"))
                                            : TR("waiting");
        w::row(body_, "Hub", set.hub_host.empty() ? TR("Settings > Connections") : set.hub_host, hub, {});
    }

    void buildHeard(lv_obj_t* pg) {
        Model& m = shell::model();
        const int64_t now = shell::now();
        w::header(pg, TR("Heard nodes"));
        body_ = w::scrollBody(pg);
        std::vector<const Announce*> list;
        for (const auto& a : m.mesh.announces) list.push_back(&a);
        std::sort(list.begin(), list.end(), [](const Announce* a, const Announce* b) { return a->heard > b->heard; });
        for (const Announce* a : list) {
            char sub[80];
            std::snprintf(sub, sizeof sub, TR("%u hops · %d dBm · SNR %.1f"), unsigned(a->hops),
                          int(a->rssi), double(a->snr));
            const std::string hash = a->hash;
            lv_obj_t* r = w::row(body_, a->name.empty() ? text::shortHash(a->hash) : a->name, sub,
                                 text::ago(a->heard, now), [this, hash] {
                                     selected_ = hash;
                                     push(kNode);
                                 });
            if (a->propagation_node) lv_obj_move_to_index(w::tag(lv_obj_get_child(r, 0), "PN"), 0);
        }
        if (list.empty()) w::label(body_, TR("Nothing heard yet. LoRa RX is continuous; announces arrive over time."),
                                   theme::kFontSmall);
    }

    void buildNode(lv_obj_t* pg) {
        const Announce* a = nullptr;
        for (const auto& x : shell::model().mesh.announces)
            if (x.hash == selected_) a = &x;
        w::header(pg, a ? (a->name.empty() ? text::shortHash(a->hash) : a->name) : TR("Node"));
        body_ = w::scrollBody(pg);
        if (!a) return;
        const Announce an = *a;
        w::section(body_, an.propagation_node ? TR("Propagation node") : TR("LXMF destination"));
        w::label(body_, an.hash, theme::kFontSmall);
        char info[96];
        std::snprintf(info, sizeof info, TR("%u hops · %d dBm · SNR %.1f dB · heard %s ago"), unsigned(an.hops),
                      int(an.rssi), double(an.snr), text::ago(an.heard, shell::now()).c_str());
        w::label(body_, info, theme::kFontSmall);
        const std::string title = an.name.empty() ? text::shortHash(an.hash) : an.name;
        if (!an.propagation_node) {
            w::button(w::buttonRow(body_), TR(LV_SYMBOL_ENVELOPE " Message"), [an, title] { shell::compose(Kind::Lxmf, an.hash, title); },
                      true);
            w::button(w::buttonRow(body_), TR("Add contact"), [an, title] {
                Model& m = shell::model();
                for (const auto& c : m.contacts)
                    if (c.lxmf == an.hash) {
                        shell::toast(TR("Already in contacts"), c.name);
                        return;
                    }
                Contact c;
                uint32_t max_id = 0;
                for (const auto& x : m.contacts) max_id = std::max(max_id, x.id);
                c.id = max_id + 1;
                c.name = title;
                c.lxmf = an.hash;
                m.contacts.push_back(c);
                shell::backend().saveContact(c);
                shell::toast(TR("Contact added"), title);
            });
        }
    }

    std::string selected_;
};

}

App* makeMesh() { return new Mesh(); }

}
