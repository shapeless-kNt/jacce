#pragma once
#include <cstdint>
#include <string>

namespace jacce::fw {
// Only explicit USB approval starts a connection. Loading settings never does.
class RrcProvision {
    std::string target_;
    uint32_t generation_=0, last_=0;
    unsigned attempts_=0;
    bool pending_=false, connected_=false;
public:
    void cancel() { ++generation_; target_.clear(); pending_=false; }
    void start(const std::string& hub,uint32_t now) {
        cancel();
        target_=hub;
        connected_=false;
        attempts_=0;
        last_=now-1500;
    }
    template<class Bridge>
    void poll(Bridge& bridge,uint32_t now,bool alreadyActive) {
        if(target_.empty()||pending_||now-last_<1500)return;
        if(alreadyActive&&!connected_) { connected_=true; attempts_=0; }
        last_=now;
        ++attempts_;
        pending_=true;
        const auto token=generation_;
        auto done=[this,token](bool ok) {
            if(token!=generation_)return;
            pending_=false;
            if(ok&&!connected_) { connected_=true; attempts_=0; }
            else if(ok||attempts_>=10) cancel();
        };
        // A full bookmark list must never prevent connection by address.
        if(connected_)bridge.saveHub(target_,true,done);
        else bridge.connect(target_,done);
    }
};
}
