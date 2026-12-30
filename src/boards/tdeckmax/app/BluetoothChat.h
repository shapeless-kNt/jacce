#pragma once
#include "ui/Bluetooth.h"
namespace jacce::fw::btchat {
void prepare();
void session(bool enabled,const std::string& name);
void poll();
void backgroundSession();
bool retry();
// Keep the phase, initialization flag and notification counter coherent
// without copying peer lists or messages into the UI polling loop.
struct Activity {
    bt::Phase phase;
    bool initializing;
    uint32_t incoming;
    bool enabled() const {
        return initializing || (phase != bt::Phase::Off && phase != bt::Phase::Error);
    }
    bool needsHold() const {
        return initializing || (enabled() && phase != bt::Phase::Connected);
    }
};
Activity activity();
inline bool initializing() { return activity().initializing; }
bt::Snapshot snapshot();
inline bt::Phase currentPhase() { return activity().phase; }
inline uint32_t incomingCount() { return activity().incoming; }
void connect(const std::string&);
void confirm(bool);
void forget(const std::string&);
void disconnect();
bool send(const std::string&);
bool sendFile(const std::string&,const std::string&);
bool receivedFile(std::string&,std::string&);
void discardFile();
}
