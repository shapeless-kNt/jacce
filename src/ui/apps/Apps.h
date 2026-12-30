#pragma once

#include <string>

#include "../App.h"
#include "../Model.h"

namespace jacce::ui::apps {

App* makeMessages(model::Kind k);
App* makeRooms(bool terminal=false);
App* makeBitchX();
App* makePhone();
App* makeContacts();
App* makeMesh();
App* makeSettings();
App* makeGames();
App* makeSteps();
App* makeLoraApps();
App* makeNearby();
App* makeEspNow();
std::vector<App*> makeUtilities();
size_t feedBytes();
bool releaseFeed();

const char* kindTag(const model::Conversation& c);
std::string modemText(const model::Status& st);

}
