#pragma once
#include "IrcMatch.h"
#include "IrcRoster.h"
#include <cstdlib>

namespace jacce::irc {
struct Profile {
    struct Listing {
        struct Row {string name;unsigned count;};
        std::vector<Row> rows;
        unsigned minimum=0,maximum=0;
        bool active=false,topic=false,wide=false,byUsers=false,byName=false;
        int visibility=0;
        string pattern;
        string request(string args,const string& room) {
            *this={};
            if(args.empty()) return {};
            bool ircu=false;
            string mask;
            while(!args.empty()) {
                auto item=word(args);
                if(item[0]!='/' && item[0]!='-') {mask=item;continue;}
                auto opt=lower(item.substr(1));
                if(opt=="min" || opt=="max" || opt=="mi" || opt=="ma") {
                    auto n=word(args);
                    if(n.empty() || n.size()>8 || n.find_first_not_of("0123456789")!=n.npos) return {};
                    (opt[1]=='i'?minimum:maximum)=std::atoi(n.c_str());
                } else if(opt=="yes" || opt=="y") continue;
                else if(opt=="public" || opt=="pu") visibility=1;
                else if(opt=="private" || opt=="pr") visibility=-1;
                else if(opt=="all" || opt=="a") visibility=0;
                else if(opt=="topic" || opt=="t") topic=true;
                else if(opt=="wide" || opt=="w") wide=true;
                else if(opt=="users" || opt=="u") byUsers=true;
                else if(opt=="name" || opt=="n") byName=true;
                else if(opt=="ircu" || opt=="i") ircu=true;
                else return {};
            }
            if(mask=="*") mask=room;
            if(!mask.empty() && !token(mask)) return {};
            if(mask.find('*')!=mask.npos) {pattern=mask;mask.clear();}
            if(ircu && (minimum || maximum)) {
                mask=minimum?">"+std::to_string(minimum-1):"";
                if(maximum) mask+=(minimum?",<":"<")+std::to_string(maximum+1);
            }
            active=true;
            return mask.empty()?"LIST":"LIST "+mask;
        }
        bool visible(const Roster& r,Event& e) {
            if(!active || e.past) return true;
            if(e.kind=="001" || e.offline || e.kind=="263" || e.kind=="416") {*this={};return true;}
            if(e.kind=="323") {
                if(!rows.empty()) {
                    if(byUsers || byName) std::sort(rows.begin(),rows.end(),[&](const Row& a,const Row& b){
                        if(!byName && a.count!=b.count) return a.count>b.count;
                        return lower(a.name)<lower(b.name);
                    });
                    string result;
                    for(auto& row:rows) result+=row.name+"("+std::to_string(row.count)+") ";
                    e.text=jacce::irc::compose(result,"\n",e.text);
                }
                *this={};return true;
            }
            if(e.kind!="322") return true;
            auto args=e.payload;word(args);
            auto name=word(args),n=word(args);
            if(name.empty() || n.empty() || n.size()>9 || n.find_first_not_of("0123456789")!=n.npos) return false;
            unsigned count=std::atoi(n.c_str());
            if(count<minimum || (maximum && count>maximum) || (topic && args.empty()) ||
               (visibility<0 && name[0]!='*') || (visibility>0 && (name[0]=='*' || name[0]=='@')) ||
               (!pattern.empty() && !r.matches(pattern,name))) return false;
            // Fall back to live rows when the bounded summary is full.
            if(!wide || rows.size()>=96 || name.size()>64) return true;
            rows.push_back({name,count});return false;
        }
    } listing;
    unsigned numWhowas=4;
    // Build the whole request before sending. Never leak a local -cmd body to IRC.
    bool queries(const Roster& r,const string& op,string args,const string& target,
                 const string& me,std::vector<string>& lines) const {
        bool who=jacce::irc::oneOf(op,"/whois\000/wi\000"),was=jacce::irc::oneOf(op,"/whowas\000/ww\000");
        bool twice=op=="/wii",ison=op=="/ison";
        bool host=jacce::irc::oneOf(op,"/host\000/userhost\000/userip\000/usrip\000");
        if(!who && !was && !twice && !ison && !host) return false;
        if(args.empty()) args=(who || twice) && !target.empty() && target!="*oper*" && !r.channel(target)?target:me;
        if(args.empty() || args.find_first_of("\r\n\0",0,3)!=string::npos) return true;
        if(who || was) {
            if(was && args.find(' ')==args.npos) args+=" "+std::to_string(numWhowas);
            lines.push_back((was?"WHOWAS ":"WHOIS ")+args);
            return true;
        }
        const char* prefix=ison?"ISON ":op=="/userip"?"USERIP ":op=="/usrip"?"USRIP ":"USERHOST ";
        string group;
        unsigned count=0;
        while(!args.empty()) {
            auto name=word(args);
            if(host && lower(name)=="-direct") continue;
            if(!token(name) || name[0]=='-' || name.size()>64 || name.find_first_of(",!@#*?")!=name.npos) {
                lines.clear();return true;
            }
            if(twice) lines.push_back(jacce::irc::compose("WHOIS ",name," ",name));
            else {
                if((host && count==5) || group.size()+1+name.size()>500) {
                    lines.push_back(prefix+group);group.clear();count=0;
                }
                if(count++) group+=' ';
                group+=name;
            }
        }
        if(!group.empty()) lines.push_back(prefix+group);
        else if(host && token(me)) lines.push_back(prefix+me);
        return true;
    }
    struct Filter {string pattern,types;uint32_t start,ttl;};
    std::vector<Filter> rules;
    std::vector<string> rooms;
    string awayLog="msgs,notices",awayText,archive;
    bool away=false,flood=false;
    string patterns,forward;
    bool traceHook=false,traceAlias=false,traceMsg=false;
    string redirectTo,redirectNick,redirectType;
    uint32_t redirectAt=0;
    string redirect(string dest,string cmd,string room,const Roster& r,const string& me,uint32_t now) {
        if(dest=="*") dest=room;
        if(!token(dest) || service(dest) || r.eq(dest,me) || dest.find_first_of("*?,=$@%")!=dest.npos) return {};
        if(cmd[0]=='/') cmd.erase(0,1);
        auto op=lower(word(cmd));
        bool channelQuery=jacce::irc::oneOf(op,"names\000who\000topic\000list\000");
        if(channelQuery && cmd.empty()) cmd=room;
        if(!token(cmd) || cmd.find_first_of("*,?")!=cmd.npos || service(cmd) ||
            (channelQuery?!r.channel(cmd):(op!="whois" && op!="whowas"))) return {};
        redirectAt=now;redirectType=op;redirectTo=dest;redirectNick=cmd;
        return jacce::irc::compose(op," ",cmd);
    }
    string redirected(const Event& e,const Roster& r,uint32_t now) {
        if(redirectTo.empty()) return {};
        if(now-redirectAt>15000 || e.kind=="001" || e.offline) {redirectTo.clear();return {};}
        if(e.past || e.kind.size()!=3 || e.kind.find_first_not_of("0123456789")!=e.kind.npos) return {};
        bool names=redirectType=="names",was=redirectType=="whowas";
        string codes=names?" 353 366 403 ":was?" 314 312 369 406 ":
            redirectType=="topic"?" 331 332 403 442 ":redirectType=="who"?" 352 315 403 ":
            redirectType=="list"?" 322 323 403 ":" 311 312 313 317 318 319 330 401 671 ";
        if(codes.find(jacce::irc::compose(" ",e.kind," "))==codes.npos) return {};
        if(e.kind=="323") {redirectTo.clear();return {};}
        auto line=e.payload;
        if(line.empty()) {
            line=e.text;
            size_t pos=line.find(jacce::irc::compose("*** ",e.kind," "));
            if(pos==line.npos) return {};
            line.erase(0,pos+8);
        }
        word(line);
        if(e.kind=="353") word(line);
        if(!r.eq(word(line),redirectNick)) return {};
        if(e.kind=="315" || e.kind=="403" || e.kind=="442" || e.kind=="366" || e.kind=="318" || e.kind=="369" || e.kind=="401" || e.kind=="406") {
            redirectTo.clear();return {};
        }
        auto wire="PRIVMSG "+redirectTo+" :"+e.kind+" "+redirectNick+" "+line;
        if(e.kind=="331" || e.kind=="332" || e.kind=="322") redirectTo.clear();
        return wire.size()<=510?wire:string();
    }
    std::vector<std::pair<string,string>> replies;
    unsigned matchType=0;
    bool response=true;
    bool routing(const Roster& r,const string& op,string args,const string& me,string& out) {
        if(jacce::irc::oneOf(op,"/forward\000/addforward\000/unforward\000/noforward\000")) {
            if(jacce::irc::oneOf(op,"/unforward\000/noforward\000") || lower(args)=="off") forward.clear();
            else if(!args.empty()) {
                if(!token(args) || args.size()>64 || args.find_first_of(",*?$@%:\001")!=args.npos ||
                   r.eq(args,me) || service(args)) {out="-";return true;}
                forward=args;
            }
            out=forward.empty()?"/forward off":"/forward "+forward+" | /unforward";
            return true;
        }
        if(op=="/setar") {
            if(args=="-") {patterns.clear();replies.clear();}
            else if(args=="d") {
                patterns=me;
                auto a=me.find_first_not_of("_^\\{}[]|-0123456789");
                auto b=me.find_last_not_of("_^\\{}[]|-0123456789");
                if(a!=me.npos && b-a>=2 && b-a+1<me.size()) patterns+=" "+me.substr(a,b-a+1);
            } else if(!args.empty()) patterns=args;
            out="/setar "+patterns;return true;
        }
        if(op=="/clearauto") {
            if(args.empty()) replies.clear();
            while(!args.empty()) {
                auto name=word(args);
                replies.erase(std::remove_if(replies.begin(),replies.end(),
                    [&](auto& p){return r.eq(name,p.second);}),replies.end());
            }
            out=std::to_string(replies.size());return true;
        }
        if(op=="/set") {
            auto key=lower(word(args));
            if(key=="num_of_whowas") {
                if(!args.empty() && args.size()<=9 && args.find_first_not_of("0123456789")==args.npos)
                    numWhowas=std::atoi(args.c_str());
                out=key+" "+std::to_string(numWhowas);return true;
            }
            if(key=="auto_response") {
                if(!args.empty()) response=lower(args)=="on";
                out=key+(response?" on":" off");return true;
            }
            if(key=="nick_completion_type") {
                if(args.size()==1 && args[0]>='0' && args[0]<='3') matchType=args[0]-'0';
                out=key+" "+std::to_string(matchType);return true;
            }
        }
        return false;
    }
    string route(const Roster& r,const Event& e,const string& me) {
        if(e.kind=="001") {forward.clear();replies.clear();}
        if(e.past || e.sender.empty() || e.payload.empty()) return {};
        bool own=r.eq(e.sender,me);
        if(e.kind=="public" && !own && response && !patterns.empty()) {
            auto pats=patterns;
            auto msg=r.fold(e.payload);
            while(!pats.empty()) {
                auto p=r.fold(word(pats));
                if(p.empty() || !(matchType==0?msg.compare(0,p.size(),p)==0:matchType==1?msg.find(p)!=msg.npos:
                    matchType==2?r.matches(p,msg):p==msg)) continue;
                replies.erase(std::remove_if(replies.begin(),replies.end(),
                    [&](auto& row){return r.eq(row.first,e.target) && r.eq(row.second,e.sender);}),replies.end());
                if(replies.size()>=24) replies.pop_back();
                replies.insert(replies.begin(),{e.target,e.sender});break;
            }
        }
        if(e.payload.compare(0,6,"[SED] ")==0 || forward.empty() || e.kind!="msgs" || !token(e.target) || service(e.target) ||
           r.eq(e.target,forward) || r.eq(e.target,me) || r.channel(e.target)) return {};
        string line=jacce::irc::compose("NOTICE ",forward," :")+(own?"-> ":"")+"*"+e.target+"* "+e.payload;
        return line.size()<=510?line:string();
    }
    struct Burst {string key;uint32_t start;unsigned lines;};
    std::vector<Burst> bursts;
    std::vector<string> exempt;
    bool excessive(const Roster& r,const Event& e,uint32_t now) {
        if(!flood || e.past || e.sender.empty() ||
           (e.kind!="msgs" && e.kind!="public" && e.kind!="ctcp" && e.kind!="notices")) return false;
        for(auto& mask:exempt) if(r.matches(mask,e.sender) || r.matches(mask,e.source)) return false;
        auto at=e.source.find('@');
        string key=r.fold(at==e.source.npos?e.sender:e.source.substr(at));
        for(auto& b:bursts) if(b.key==key) {
            if(now-b.start>=5000) { b.start=now;b.lines=0; }
            return ++b.lines>6;
        }
        if(bursts.size()>=64) bursts.erase(bursts.begin());
        bursts.push_back({key,now,1});return false;
    }
    void expire(uint32_t now) {
        rules.erase(std::remove_if(rules.begin(),rules.end(),[&](const auto& r){
            return r.ttl && now-r.start>=r.ttl;
        }),rules.end());
    }
    static string ignoreType(string kind) {
        if(jacce::irc::oneOf(kind,"ctcp\000ctcp-reply\000")) return "ctcps";
        if(jacce::irc::oneOf(kind,"topic\000nick\000join\000")) return kind+"s";
        return kind;
    }
    static bool includes(string list,const string& kind) {
        std::replace(list.begin(),list.end(),',',' ');
        auto wanted=ignoreType(kind);
        bool hit=false;
        while(!list.empty()) {
            auto item=word(list);
            bool except=item[0]=='^';
            if(except) item.erase(0,1);
            if(item!="all" && ignoreType(item)!=wanted) continue;
            if(except) return false;
            hit=true;
        }
        return hit;
    }
    string ignoreLookup(const Roster& r,const string& name,string args,uint32_t now) const {
        string out;
        auto append=[&](const string& value) {
            if(out.size()+value.size()+1<=510) out+=(out.empty()?"":" ")+value;
        };
        bool masks=jacce::irc::oneOf(name,"igmask\000rigmask\000");
        if(name=="rigtype") std::replace(args.begin(),args.end(),',',' ');
        while(!args.empty()) {
            auto param=masks?word(args):lower(args);
            for(auto& rule:rules) {
                if(rule.ttl && now-rule.start>=rule.ttl) continue;
                if(masks) {
                    if(name=="igmask"?r.matches(param,rule.pattern):r.matches(rule.pattern,param)) append(rule.pattern);
                } else if(name=="igtype" && r.eq(rule.pattern,param)) {
                    auto types=rule.types;
                    std::replace(types.begin(),types.end(),',',' ');
                    while(!types.empty()) {
                        auto item=word(types);
                        if(item.empty()) continue;
                        item=item[0]=='^'?"^"+ignoreType(item.substr(1)):ignoreType(item);
                        for(char& c:item) if(c>='a' && c<='z') c-=32;
                        append(item);
                    }
                    return out;
                } else if(name=="rigtype") {
                    auto filter=param;
                    bool match=true;
                    while(!filter.empty()) {
                        auto level=word(filter);
                        if(level.empty()) continue;
                        if(level[0]=='^') {
                            auto list=rule.types;
                            std::replace(list.begin(),list.end(),' ',',');
                            if((jacce::irc::compose(",",list,",")).find(jacce::irc::compose(",",level,","))==string::npos) match=false;
                        } else if(!includes(rule.types,level)) match=false;
                    }
                    if(match) append(rule.pattern);
                }
            }
            if(!masks) break;
        }
        return out;
    }
    bool hidden(const Roster& r,const Event& e,uint32_t now) {
        if(e.sender.empty()) return false;
        expire(now);
        for(auto& rule:rules) if(includes(rule.types,e.kind) && (r.matches(rule.pattern,e.sender) ||
            (!e.source.empty() && r.matches(rule.pattern,e.source)))) return true;
        return false;
    }
    void log(const Event& e) {
        if(e.kind=="305") away=false;
        if(e.kind=="306") away=true;
        if(!away || e.sender.empty() || !includes(awayLog,e.kind)) return;
        archive+=e.text+"\n";
        while(archive.size()>3072) archive.erase(0,archive.find('\n')+1);
    }
    string join(const string& excluded) const {
        string list;
        for(auto& room:rooms) if(lower(room)!=lower(excluded)) list+=(list.empty()?"":",")+room;
        return list.empty()?"":"JOIN "+list;
    }
    bool local(const Roster& r,const string& op,string args,uint32_t now,string& out) {
        if(jacce::irc::oneOf(op,"/fprot\000/addnoflood\000")) {
            if(op=="/fprot") flood=args.empty()?!flood:lower(args)=="on";
            else if(token(args) && exempt.size()<32) exempt.push_back(args);
            out=flood?"/fprot on":"/fprot off";
            for(auto& name:exempt) out+=" "+name;
            return true;
        }
        if(jacce::irc::oneOf(op,"/readlog\000/remlog\000")) {
            if(op=="/remlog") archive.clear();
            out=archive.empty()?"-":archive;return true;
        }
        if(op=="/awaymsg") {
            if(!args.empty()) awayText=args=="-"?"":args;
            out="/awaymsg "+awayText;
            return true;
        }
        if(op=="/awaylog") {
            if(args=="-clear") archive.clear();
            else if(!args.empty()) awayLog=lower(args);
            out=jacce::irc::compose("/awaylog ",awayLog,"\n",archive);
            return true;
        }
        if(jacce::irc::oneOf(op,"/ajoin\000/ajoinlist\000/unajoin\000")) {
            std::replace(args.begin(),args.end(),',',' ');
            while(!args.empty() && op!="/ajoinlist") {
                auto room=word(args);
                if(!r.channel(room) || !token(room) || room.size()>64) continue;
                auto i=std::find_if(rooms.begin(),rooms.end(),[&](auto& n){return r.eq(room,n);});
                if(op=="/unajoin") { if(i!=rooms.end()) rooms.erase(i); }
                else if(i==rooms.end() && rooms.size()<16 && join("").size()+room.size()<490) rooms.push_back(room);
            }
            out="/ajoin";
            for(auto& room:rooms) out+=" "+room;
            return true;
        }
        static constexpr char verbs[]=" /ignore /unignore /ig /unig /igh /unigh /igt /ight /tignore ";
        if(op.size()<2 || op[0]!='/' || !std::strstr(verbs,(jacce::irc::compose(" ",op," ")).c_str())) return false;
        expire(now);
        auto mask=word(args);
        bool remove=op.substr(0,3)=="/un" || mask[0]=='-';
        if(mask[0]=='+' || mask[0]=='-') mask.erase(0,1);
        uint32_t ttl=0;
        if(jacce::irc::oneOf(op,"/tignore\000/igt\000/ight\000")) {
            auto time=word(args);
            if(time.empty()) time="300";
            if(time.size()>5 || time.find_first_not_of("0123456789")!=time.npos || !(ttl=std::atoi(time.c_str())*1000u)) {
                out="/tignore nick 300";return true;
            }
        }
        if(!mask.empty()) {
            if(jacce::irc::oneOf(op,"/igh\000/ight\000/unigh\000")) {
                for(auto& p:r.people) if(r.eq(p.nick,mask) && p.host.find('@')!=p.host.npos) {
                    mask="*!*"+p.host.substr(p.host.find('@')); break;
                }
                if(mask.find('@')==mask.npos) {out="/who "+mask;return true;}
            }
            rules.erase(std::remove_if(rules.begin(),rules.end(),[&](auto& x){return r.eq(mask,x.pattern);}),rules.end());
            bool shorthand=jacce::irc::oneOf(op,"/ig\000/igh\000/igt\000/ight\000");
            if(!remove && rules.size()<64) rules.push_back({mask,shorthand?"msgs,notices,ctcp,invites":args.empty()?"all":lower(args),now,ttl});
        }
        for(auto& x:rules) {
            out+=jacce::irc::compose(x.pattern," ",x.types);
            if(x.ttl) out+=" "+std::to_string((x.ttl-(now-x.start)+999)/1000)+"s";
            out+='\n';
            if(out.size()>3000) break;
        }
        if(out.empty()) out="-";
        return true;
    }
};
}
