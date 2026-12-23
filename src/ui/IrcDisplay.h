#pragma once
#include "IrcMatch.h"
#include "IrcDigraph.h"

namespace jacce::irc {
struct Display {
    struct Window {
        bool joins=true,notices=true,notify=true;
        string status;
    };
    struct Format {string name,value;};
    std::vector<Format> formats,keys;
    Digraphs digraphs;
    string compose(string args) {
        string result;digraphs.command(args,result);return result;
    }
    bool showServer=true,showModes=true,oper=false;
    bool operEvent(const Event& e) const {
        return oper && !e.past && (e.kind=="wallops" || e.kind=="globops" || e.kind=="chatops" ||
            e.kind=="locops" || e.kind=="operwall" || e.kind=="snotice" ||
            (e.kind=="notices" && e.target.empty() && e.source.find('!')==string::npos &&
             e.source.find('.')!=string::npos));
    }
    static const string* find(const std::vector<Format>& list,const string& name) {
        for(auto& f:list) if(f.name==name) return &f.value;
        return nullptr;
    }
    static void set(std::vector<Format>& list,const string& name,const string& value) {
        list.erase(std::remove_if(list.begin(),list.end(),[&](auto& f){return f.name==name;}),list.end());
        if(!value.empty() && list.size()<16) list.push_back({name,value});
    }
    static string keyName(unsigned raw) {
        // T-Deck Alt+Sym sends the symbol corresponding to this letter.
        string codes="#()_:;'?!./*";
        string names="qtyuhjkvbmga";
        auto p=codes.find(char(raw));
        return p==string::npos?"":names.substr(p,1);
    }
    bool configure(string verb,string args,Window& win,string& out) {
        if(jacce::irc::oneOf(verb,"/bind\000/rbind\000/fset\000")) {
            auto& list=verb=="/fset"?formats:keys;
            auto key=lower(word(args));
            if(!key.empty()) {
                if(verb!="/fset" && (key.size()!=1 || key.find_first_of("qtyuhjkvbmga")==key.npos)) {
                    out="/bind Q T Y U H J K V B M G A";return true;
                }
                if(verb=="/rbind" || args=="-") set(list,key,"");
                else if(!args.empty()) set(list,key,args);
            }
            for(auto& f:list) if(key.empty() || key==f.name) out+=jacce::irc::compose(f.name," ",f.value,"\n");
            if(out.empty()) out="-";
            return true;
        }
        if(verb=="/reinitstat") {win={};out="/wset";return true;}
        if(verb=="/reinit") {formats.clear();keys.clear();showServer=showModes=true;out="/set";return true;}
        if(verb!="/cset" && verb!="/wset" && verb!="/set" && verb!="/toggle" && verb!="/swatch") return false;
        string name=verb=="/swatch"?"server":lower(word(args));
        if(jacce::irc::oneOf(name,"status\000status_format\000")) {
            if(!args.empty()) win.status=args=="-"?"":args;
            out="/wset status "+win.status;return true;
        }
        bool* flag=name=="joins"?&win.joins:name=="notices"?&win.notices:name=="notify"?&win.notify:
                   name=="server"?&showServer:name=="modes"?&showModes:nullptr;
        if(!flag) {out="/set server|modes on|off\n/wset joins|notices|notify on|off\n/wset status $N $C\n/fset public <$0> $2-";return true;}
        args=lower(args);
        if(verb=="/toggle" || args=="toggle") *flag=!*flag;
        else if(jacce::irc::oneOf(args,"on\000off\000")) *flag=args=="on";
        out=name+(*flag?" on":" off");return true;
    }
    bool visible(const Event& e,const Window& win) const {
        if((e.kind=="join" || e.kind=="part" || e.kind=="quit") && !win.joins) return false;
        if(e.kind=="mode" && !showModes) return false;
        if(e.kind=="notices" && (!win.notices || (!showServer && e.source.find('!')==e.source.npos))) return false;
        return true;
    }
    string format(const Event& e,const Variables& v,const string& me) const {
        auto* pat=find(formats,e.kind=="msgs"?"msg":e.kind=="notices"?"notice":e.kind);
        if(!pat || e.past || e.sender.empty()) return e.text;
        string args=e.sender+(e.kind=="public"?" "+e.target:"")+" "+e.payload;
        auto rendered=v.expand(*pat,args,e.target,me,false);
        return rendered.empty()?e.text:rendered;
    }
};
}
