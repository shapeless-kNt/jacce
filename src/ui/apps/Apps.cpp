#include "../I18n.h"
#include "../Cellular.h"
#include "Apps.h"

namespace jacce::ui {

std::vector<App*> apps::createAll() {
    std::vector<App*> result={apps::makeLoraApps(), apps::makeNearby(),apps::makeEspNow(), apps::makeMessages(model::Kind::Lxmf), apps::makeMessages(model::Kind::Sms), apps::makeRooms(), apps::makePhone(), apps::makeContacts(), apps::makeMesh(), apps::makeSettings(), apps::makeGames(), apps::makeSteps(), apps::makeRooms(true), apps::makeBitchX()};
    auto extra=apps::makeUtilities();result.insert(result.end(),extra.begin(),extra.end());return result;
}

namespace apps {

const char* kindTag(const model::Conversation& c) {
    switch (c.kind) {
        case model::Kind::Lxmf: return "LXMF";
        case model::Kind::Sms: return "SMS";
    }
    return "";
}

std::string modemText(const model::Status& st) {
    if (st.sim_lock == 1) return TR("SIM PIN required");
    if (st.sim_lock == 2) return TR("SIM PUK required");
    if (st.sim_lock == 3) return TR("SIM error");
    switch (st.modem) {
        case model::ModemState::Off: return TR("off");
        case model::ModemState::Booting: return TR("starting");
        case model::ModemState::Registering: return TR("searching");
        case model::ModemState::NoSim: return TR("no SIM");
        case model::ModemState::Error: return TR("error");
        case model::ModemState::Idle:
            if (!st.onNetwork()) return TR("searching");
            if (!cellular::serving(st)) return st.operator_name.empty() ? TR("Registered") : st.operator_name;
            if (st.operator_name.empty()) return st.rat.empty() ? TR("Registered") : st.rat;
            return st.rat.empty() ? st.operator_name : st.operator_name + " " + st.rat;
    }
    return "";
}

}
}
