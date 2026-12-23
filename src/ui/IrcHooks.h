#pragma once
#include "IrcMatch.h"
#include "IrcScript.h"
#include "IrcRoster.h"

namespace jacce::irc {
// Hooks use the same bounded interpreter as local aliases, but a network
// event cannot enqueue output or mutate the user's global variables.
struct Hooks {
    struct Hook {string type,pattern,body;bool quiet;};
    std::vector<Hook> rows;
    bool configure(string line,string& out) {
        auto type=lower(word(line));
        bool remove=type[0]=='-',quiet=type[0]=='^';
        if(remove || quiet) type.erase(0,1);
        string pattern;
        if(line[0]=='"') {
            auto end=line.find('"',1);
            if(end==string::npos) return false;
            pattern=line.substr(1,end-1);line.erase(0,end+1);trim(line);
        } else pattern=word(line);
        if(pattern.size()>120 || type.size()>24) return false;
        if(remove || !line.empty()) {
            string body;
            if(type.empty() || pattern.empty()) return false;
            if(!remove && (!Script::group(line,body) || !line.empty())) return false;
            rows.erase(std::remove_if(rows.begin(),rows.end(),[&](const auto& h){
                return h.type==type && h.pattern==pattern;
            }),rows.end());
            if(!remove) {
                if(rows.size()>=12) return false;
                rows.push_back({type,pattern,body,quiet});
            }
        }
        for(const auto& h:rows) if(type.empty() || type==h.type)
            out+=string(h.quiet?"^":"")+h.type+" "+h.pattern+"\n";
        if(out.empty()) out="-";
        return true;
    }
    template<class Show>
    bool run(const Event& e,const Roster& r,const Variables& v,const string& me,Show show) const {
        if(rows.empty() || e.kind.empty() || e.past || e.sender.empty() || r.eq(me,e.sender)) return true;
        auto type=e.kind=="msgs"?"msg":e.kind=="notices"?"notice":e.kind=="invites"?"invite":e.kind;
        auto params=e.sender+(r.channel(e.target)?" "+e.target:"");
        if(!e.payload.empty()) params+=" "+e.payload;
        bool visible=fire(type,params,e.target,r,v,me,show);
        if(type=="ctcp" && e.payload.compare(0,7,"ACTION ")==0)
            visible=fire("action",jacce::irc::compose(e.sender," ",e.target," ")+e.payload.substr(7),e.target,r,v,me,show) && visible;
        if(jacce::irc::oneOf(type,"quit\000nick\000"))
            visible=fire(type=="quit"?"signoff":"nickname",params,e.target,r,v,me,show) && visible;
        return visible;
    }
    template<class Show>
    bool fire(string type,const string& params,const string& target,const Roster& r,const Variables& v,const string& me,Show show) const {
        bool visible=true;
        unsigned limit=6;
        for(auto& h:rows) {
            if(type!=h.type || !r.matches(h.pattern,params)) continue;
            Script script(v,params,target,me);
            if(!script.block(h.body) || std::any_of(script.actions.begin(),script.actions.end(),[](auto& a){return !a.echo || a.ms;})) continue;
            if(h.quiet) visible=false;
            for(auto& a:script.actions) {
                if(!limit) return visible;
                --limit;show(a.text);
            }
        }
        return visible;
    }
};
}
