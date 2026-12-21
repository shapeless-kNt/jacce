#pragma once
#include "ui/Bluetooth.h"
namespace jacce::fw::btchat {
void prepare();
void session(bool enabled,const std::string& name);
void poll();
void backgroundSession();
bool retry();
bool initializing();
bt::Snapshot snapshot();
bt::Phase currentPhase();
uint32_t incomingCount();
void connect(const std::string&);
void confirm(bool);
void forget(const std::string&);
void disconnect();
bool send(const std::string&);
bool sendFile(const std::string&,const std::string&);
bool receivedFile(std::string&,std::string&);
void discardFile();
}
