#pragma once

#include "Model.h"
#include "Text.h"
#include <algorithm>

namespace jacce::ui::chatdraft {

// The label is for display in the private logs. No reconnect, reply or
// editor code uses it as a network address or a destination.
inline std::string key(char channel,const std::string& label) {
    auto safe=text::sanitizeUntrusted(label,320);
    std::replace(safe.begin(),safe.end(),'\n',' ');
    return safe.empty()?std::string():channel+std::string(" ")+safe;
}

// Names are not unique. Each live editor remembers only its own slot,
// never one inherited from another session or a restored checkpoint.
class Snapshot {
    std::string slot_;
public:
    void keep(model::Model& m,const std::string& address,const std::string& body) {
        if (address.empty() || body.empty()) { slot_.clear(); return; }
        auto& drafts=m.session_drafts;
        const auto old=drafts.find(slot_);
        if (old!=drafts.end() && old->second==body) return;
        slot_=address;
        for (unsigned n=2;drafts.count(slot_);++n)
            slot_=key(address[0],"["+std::to_string(n)+"] "+address.substr(2));
        drafts.emplace(slot_,body);
    }

    void resume(model::Model& m,const std::string& body) {
        if (slot_.empty()) return;
        const auto it=m.session_drafts.find(slot_);
        if (it!=m.session_drafts.end() && it->second==body) m.session_drafts.erase(it);
        slot_.clear();
    }
};

inline bool ircMessage(std::string target,const std::string& text) {
    // Keep literal messages only. The IRC input doubles as a command,
    // script, service authentication, DCC and password prompt.
    if (target.empty() || target[0]=='=' || target[0]=='*' ||
        text.find_first_of("\r\n\001")!=text.npos) return false;
    const auto start=text.find_first_not_of(" \t");
    if (start==text.npos || text[start]=='/') return false;
    if (target[0]=='#' || target[0]=='&' || target[0]=='+' || target[0]=='!') return true;
    auto lower=[](char& c){ if (c>='A' && c<='Z') c=char(c+('a'-'A')); };
    std::for_each(target.begin(),target.end(),lower);
    if (target.size()<2 || target.find("serv")!=target.npos || target=="auth") return false;
    auto verb=text.substr(start,text.find_first_of(" \t",start)-start);
    std::for_each(verb.begin(),verb.end(),lower);
    for (const char* command:{"identify","id","auth","login","register","password","pass","passwd","sasl"})
        if (verb==command) return false;
    return true;
}

}
