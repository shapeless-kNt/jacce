#pragma once
#include "IrcMatch.h"
#include "Irc.h"
#include <cstdint>

namespace jacce::irc {
// State belongs to one IRC connection. Only server-confirmed changes
// affect ranks, membership and the nick completion list.
struct Roster {
    struct Member {
        string room,nick,host,rank,account;
        uint32_t seen=0,messages=0;
        bool oper=false,away=false,refresh=false;
        string mask() const { return nick+(host.empty()?"":"!"+host); }
    };
    struct Left {string room,mask,why; uint32_t at;};
    struct RoomInfo {string room,flags,topic;};
    std::vector<RoomInfo> rooms;
    RoomInfo* info(const string& room) {
        if(!channel(room) || !token(room) || room.size()>128) return nullptr;
        for(auto& row:rooms) if(eq(row.room,room)) return &row;
        if(rooms.size()>=32) return nullptr;
        rooms.push_back({room,{},{}});return &rooms.back();
    }
    std::vector<Member> people;
    std::vector<Left> departed;
    std::vector<string> pending,friends,blocked;
    struct Access {
        string room;
        std::vector<string> masks;
        bool listing=false,overflow=false;
    } lists[3];
    char listModes[3]={'b','e','I'};
    static const char* listVerb(int index) {
        return index==0?"/tban":index==1?"/except":"/invex";
    }
    void change(Access& list,const string& mask,bool add) {
        if(!token(mask) || mask.size()>510) return;
        for(auto& entry:list.masks) if(eq(entry,mask)) {
            if(!add) entry.clear();
            return;
        }
        // Keep indexes stable until the next explicit refresh.
        if(!add) return;
        if(list.masks.size()<128) list.masks.push_back(mask);
        else list.overflow=true;
    }
    bool hasMode(const Member& user,char mode) const {
        auto i=modes.find(mode);
        return i<symbols.size() && user.rank.find(symbols[i])!=string::npos;
    }
    bool isOp(const Member& user) const {
        return hasMode(user,'o') || hasMode(user,'a') || hasMode(user,'q');
    }
    string describe(const string& nick,const string& room,uint32_t now) const {
        string out;
        for(auto& p:people) if((nick.empty() || eq(nick,p.nick)) && (room.empty() || eq(room,p.room))) {
            out+=p.room+" "+p.rank+p.nick+(p.oper?" IRCop":"")+(p.away?" AWAY":"")+
                (p.account.empty()?"":" ["+p.account+"]")+" "+std::to_string(p.messages)+" MSG "+
                std::to_string((now-p.seen)/1000)+"s\n";
            if(out.size()>2600) {out+="...";break;}
        }
        return out.empty()?"-":out;
    }
    unsigned maxModes=3;
    string modes="ov",symbols="@+",always="beIk",adding="l",mapping="rfc1459",types="#&+!";
    bool full=false,whox=false;
    string fold(string s) const {return casefold(std::move(s),mapping);}
    bool eq(const string& a,const string& b) const {return fold(a)==fold(b);}
    bool matches(string pattern,string value) const {
        pattern=fold(pattern);value=fold(value);
        size_t i=0,j=0,star=string::npos,back=0;
        while(j<value.size()) {
            if(i<pattern.size() && pattern[i]=='*') {star=i++;back=j;}
            else if(i<pattern.size() && (pattern[i]=='?' || pattern[i]==value[j])) {++i;++j;}
            else if(star!=string::npos) {i=star+1;j=++back;}
            else return false;
        }
        return pattern.find_first_not_of('*',i)==string::npos;
    }
    bool channel(const string& s) const {return !s.empty() && types.find(s[0])!=string::npos;}
    Member* get(const string& room,const string& nick,uint32_t now,bool create=true) {
        if(!channel(room) || !token(nick) || nick.size()>64 || room.size()>128) return nullptr;
        for(auto& p:people) if(eq(room,p.room) && eq(nick,p.nick)) return &p;
        if(!create) return nullptr;
        if(people.size()>=768) {full=true;return nullptr;}
        people.emplace_back();
        auto& p=people.back();p.room=room;p.nick=nick;p.seen=now;
        return &p;
    }
    void expire(uint32_t now) {
        while(!departed.empty() && now-departed.front().at>=600000) departed.erase(departed.begin());
    }
    void update(const Message& m,const string& me,uint32_t now) {
        auto args=m.args;
        auto room=word(args);
        const auto& op=m.verb;
        if(op=="001") {
            rooms.clear();people.clear();pending.clear();departed.clear();full=false;whox=false;
            for(auto& list:lists) list={};
            listModes[1]='e';listModes[2]='I';
            maxModes=3;modes="ov";symbols="@+";always="beIk";adding="l";mapping="rfc1459";types="#&+!";
            return;
        }
        if(op=="005") {
            while(!args.empty()) {
                auto k=word(args);
                if(jacce::irc::oneOf(k,"WHOX\000-WHOX\000")) whox=k=="WHOX";
                else if(k=="-CASEMAPPING") mapping="rfc1459";
                else if(k=="-CHANTYPES") types="#&+!";
                else if(k=="-PREFIX") {modes="ov";symbols="@+";}
                else if(k=="-MODES") maxModes=3;
                else if(k=="-CHANMODES") {always="beIk";adding="l";}
                else if(k.compare(0,6,"MODES=")==0) {
                    unsigned n=0;
                    for(auto c:k.substr(6)) {
                        if(c<'0' || c>'9' || n>99) {n=0;break;}
                        n=n*10+c-'0';
                    }
                    if(n) maxModes=std::min(n,12u);
                } else if(k.compare(0,7,"PREFIX=")==0 && k[7]=='(') {
                    auto end=k.find(')');
                    if(end!=k.npos && end>8 && end-8==k.size()-end-1) {
                        modes=k.substr(8,end-8);symbols=k.substr(end+1);
                    }
                } else if(jacce::irc::oneOf(k,"-EXCEPTS\000-INVEX\000")) {
                    int i=k=="-EXCEPTS"?1:2;
                    listModes[i]=0;lists[i]={};
                } else if(jacce::irc::oneOf(k,"EXCEPTS\000INVEX\000") || k.compare(0,8,"EXCEPTS=")==0 || k.compare(0,6,"INVEX=")==0) {
                    int i=k[0]=='E'?1:2;
                    auto at=k.find('=');
                    char value=at==k.npos?(i==1?'e':'I'):k[at+1];
                    if(std::isalpha((unsigned char)value) && value!='b' && value!=listModes[3-i]) {
                        if(listModes[i]!=value) lists[i]={};
                        listModes[i]=value;
                    }
                } else if(k.compare(0,10,"CHANMODES=")==0) {
                    auto v=k.substr(10);
                    std::replace(v.begin(),v.end(),',',' ');
                    // Empty groups are significant on some networks.
                    auto a=v.find(' '),b=a==v.npos?a:v.find(' ',a+1);
                    if(b!=v.npos) {always=v.substr(0,a)+v.substr(a+1,b-a-1);adding=v.substr(b+1,v.find(' ',b+1)-b-1);}
                } else if(k.compare(0,12,"CASEMAPPING=")==0) mapping=lower(k.substr(12));
                else if(k.compare(0,10,"CHANTYPES=")==0) types=k.substr(10);
            }
            return;
        }
        if(auto index=accessIndex(op);index>=0) {
            auto& list=lists[index];
            if(!list.listing || !eq(word(args),list.room)) return;
            if(jacce::irc::oneOf(op,"368\000349\000347\000")) list.listing=false;
            else change(list,word(args),true);
            return;
        }
        if(jacce::irc::oneOf(op,"353\000366\000")) {
            if(op=="353") word(args);
            room=word(args);
            if(!channel(room)) return;
            auto i=std::find(pending.begin(),pending.end(),fold(room));
            if(op=="366") {
                if(i!=pending.end()) {
                    people.erase(std::remove_if(people.begin(),people.end(),[&](auto& p){return p.refresh && eq(room,p.room);}),people.end());
                    pending.erase(i);
                }
                return;
            }
            if(i==pending.end() && pending.size()<16) {
                pending.push_back(fold(room));
                for(auto& p:people) if(eq(p.room,room)) p.refresh=true;
            }
            auto names=m.body;
            while(!names.empty()) {
                auto n=word(names);
                auto start=n.find_first_not_of(symbols);
                if(start==n.npos) continue;
                auto sep=n.find('!',start);
                if(auto* p=get(room,n.substr(start,sep-start),now)) {
                    p->refresh=false;p->rank=n.substr(0,start);
                    if(sep!=n.npos) p->host=n.substr(sep+1);
                }
            }
            return;
        }
        if(jacce::irc::oneOf(op,"352\000354\000")) {
            // Only decode the field set requested by our own WHOX command.
            if(op=="354" && word(args)!="427") return;
            room=word(args);
            auto user=word(args),host=word(args);
            word(args);
            auto n=word(args),flags=word(args);
            auto account=op=="354"?word(args):string();
            if(user.empty() || host.empty() || flags.empty() || (op=="354" && account.empty())) return;
            if(auto* p=get(room,n,now)) {
                if(!account.empty()) p->account=(account=="0" || account=="*")?"":account;
                p->host=jacce::irc::compose(user,"@",host);p->away=flags[0]=='G';p->oper=flags.find('*')!=flags.npos;
                p->rank.clear();
                for(char c:flags) if(symbols.find(c)!=symbols.npos) p->rank+=c;
            }
            return;
        }
        if(jacce::irc::oneOf(op,"topic\000332\000331\000")) {
            if(op!="topic") room=word(args);
            if(auto* state=info(room)) state->topic=op=="331"?"":m.body;
            return;
        }
        if(jacce::irc::oneOf(op,"mode\000324\000")) {
            if(op=="324") room=word(args);
            auto* state=info(room);
            if(state && op=="324") state->flags.clear();
            auto flags=word(args);
            if(!m.body.empty()) args+=(args.empty()?"":" ")+m.body;
            bool plus=true;
            for(char c:flags) {
                if(c=='+' || c=='-') {plus=c=='+';continue;}
                auto pos=modes.find(c);
                if(pos==modes.npos) {
                    bool handled=false;
                    for(unsigned i=0;i<3;++i) if(c==listModes[i]) {
                        auto mask=word(args);
                        if(eq(room,lists[i].room)) change(lists[i],mask,plus);
                        handled=true;break;
                    }
                    if(handled) continue;
                    // Store mode letters only. Never retain a channel key.
                    if(state && std::isalpha((unsigned char)c)) {
                        auto found=state->flags.find(c);
                        if(plus && found==string::npos) state->flags+=c;
                        else if(!plus && found!=string::npos) state->flags.erase(found,1);
                    }
                    if(always.find(c)!=string::npos || (plus && adding.find(c)!=string::npos)) word(args);
                    continue;
                }
                auto n=word(args);
                if(auto* p=get(room,n,now,false)) {
                    auto& rank=p->rank;
                    rank.erase(std::remove(rank.begin(),rank.end(),symbols[pos]),rank.end());
                    if(plus) rank+=symbols[pos];
                }
            }
            return;
        }
        if(jacce::irc::oneOf(op,"join\000privmsg\000")) {
            if(room.empty()) room=m.body;
            if(auto* p=get(room,m.from,now)) {
                p->refresh=false;p->seen=now;
                auto mark=m.prefix.find('!');
                if(mark!=m.prefix.npos) p->host=m.prefix.substr(mark+1);
                if(op=="privmsg") ++p->messages;
                auto acct=op=="join"?word(args):m.account;
                if(!acct.empty()) p->account=acct=="*"?"":acct;
            }
            return;
        }
        auto who=op=="kick"?word(args):m.from;
        if(jacce::irc::oneOf(op,"kick\000part\000quit\000")) {
            bool self=eq(who,me);
            if(self) rooms.erase(std::remove_if(rooms.begin(),rooms.end(),[&](auto& row){
                return op=="quit" || eq(row.room,room);
            }),rooms.end());
            if(self) for(auto& list:lists) if(op=="quit" || eq(room,list.room)) list={};
            expire(now);
            people.erase(std::remove_if(people.begin(),people.end(),[&](auto& p){
                if((op!="quit" && !eq(p.room,room)) || (!self && !eq(who,p.nick))) return false;
                if(!self) {
                    if(departed.size()>=64) departed.erase(departed.begin());
                    departed.push_back({p.room,p.mask(),op+" "+m.body.substr(0,96),now});
                }
                return true;
            }),people.end());
            if(self) pending.erase(std::remove(pending.begin(),pending.end(),fold(room)),pending.end());
            return;
        }
        for(auto& p:people) if(eq(who,p.nick)) {
            if(op=="nick") p.nick=m.body.empty()?room:m.body;
            if(op=="away") p.away=!m.body.empty() || !room.empty();
            if(op=="account") p.account=room=="*"?"":room;
            if(op=="chghost") p.host=room+"@"+wordCopy(args);
        }
    }
    static string wordCopy(string s) {return word(s);}
    static string lookup(const void* context,const string& name,string args,const string& current) {
        const auto& r=*static_cast<const Roster*>(context);
        if(name=="bmatch") {
            auto target=word(args);
            while(!args.empty()) {
                auto spec=word(args);
                if(r.matches(spec,target)) return spec;
            }
            return {};
        }
        if(jacce::irc::oneOf(name,"topic\000chanmode\000")) {
            auto room=args.empty()?current:word(args);
            if(name=="chanmode" && (jacce::irc::oneOf(args,"1\0002\0003\000"))) {
                auto& list=r.lists[args[0]-'1'];string out;
                if(r.eq(list.room,room) && !list.listing) for(auto& mask:list.masks) if(!mask.empty()) {
                    if(out.size()+mask.size()+1>510) break;
                    out+=(out.empty()?"":" ")+mask;
                }
                return out.empty()?"*":out;
            }
            for(auto& row:r.rooms) if(r.eq(row.room,room))
                return name=="topic"?row.topic:row.flags.empty()?"*":"+"+row.flags;
            return name=="topic"?"":"*";
        }
        if(name=="banonchannel") {
            auto room=word(args);
            if(!args.empty() && r.eq(r.lists[0].room,room))
                for(auto& mask:r.lists[0].masks) if(r.eq(mask,args)) return "1";
            return "0";
        }
        if(name=="isvoice" || (name=="ischanop" && r.channel(args))) {
            auto room=word(args);
            if(!r.channel(room)) std::swap(room,args);
            std::replace(args.begin(),args.end(),',',' ');
            string result;
            while(!args.empty()) {
                auto n=word(args);
                if(n.empty()) continue;
                bool hit=false;
                for(auto& p:r.people) if(r.eq(p.room,room) && r.eq(n,p.nick)) {
                    hit=name=="isvoice"?r.hasMode(p,'v'):r.isOp(p);break;
                }
                if(!result.empty()) result+=',';
                result+=hit?'1':'0';
            }
            return result;
        }
        if(name=="rmatch") {
            auto target=word(args);
            unsigned best=0,result=0,index=0;
            while(!args.empty()) {
                auto spec=word(args);++index;
                if(!r.matches(spec,target)) continue;
                unsigned score=1;
                for(auto c:spec) if(c!='*' && c!='?') ++score;
                if(score>best) {best=score;result=index;}
            }
            return std::to_string(result);
        }
        if(jacce::irc::oneOf(name,"match\000pattern\000filter\000rpattern\000rfilter\000")) {
            auto pattern=word(args);
            unsigned i=0;
            string out;
            while(!args.empty()) {
                auto item=word(args);++i;
                auto hit=name[0]=='r'?r.matches(item,pattern):r.matches(pattern,item);
                if(name=="match") {if(hit) return std::to_string(i);}
                else if(hit==(jacce::irc::oneOf(name,"pattern\000rpattern\000"))) out+=(out.empty()?"":" ")+item;
            }
            return name=="match"?"0":out;
        }
        if(name=="ischannel") return r.channel(args)?"1":"0";
        if(jacce::irc::oneOf(name,"isban\000isuser\000")) {
            auto room=word(args);
            for(auto row:name=="isban"?r.blocked:r.friends) {
                auto pat=word(row);
                if(r.matches(row,room) && r.matches(pat,args)) return "1";
            }
            return "0";
        }
        bool member=name=="onchannel" && !args.empty() && !r.channel(args);
        bool role=member || jacce::irc::oneOf(name,"ishalfop\000ischanop\000ischanvoice\000ischanhalfop\000isaway\000isoper\000");
        bool host=jacce::irc::oneOf(name,"userhost\000gethost\000uhost\000account\000");
        bool list=jacce::irc::oneOf(name,"chanusers\000channicks\000channelnicks\000");
        if(!role && !host && !list && name!="onchannel" && name!="numonchannel" && name!="chops" && name!="nochops" && name!="channelnicks" && name!="mychannels" && name!="channels") return {};
        auto nick=role || host?word(args):string();
        auto room=args.empty()?current:args;
        unsigned n=0;
        string out;
        for(auto& p:r.people) {
            if(jacce::irc::oneOf(name,"mychannels\000channels\000")) {
                if((jacce::irc::compose(" ",out," ")).find(jacce::irc::compose(" ",p.room," "))==string::npos) out+=(out.empty()?"":" ")+p.room;
                continue;
            }
            if(!r.eq(p.room,room) && !(host && args.empty())) continue;
            if(host && r.eq(p.nick,nick)) return name=="account"?p.account:p.host;
            bool op=r.isOp(p);
            if(member && r.eq(p.nick,nick)) return "1";
            if(role && r.eq(p.nick,nick)) return (name=="ischanop"?op:name=="isaway"?p.away:
                name=="isoper"?p.oper:r.hasMode(p,(jacce::irc::oneOf(name,"ischanhalfop\000ishalfop\000"))?'h':'v'))?"1":"0";
            if(name=="numonchannel") ++n;
            if((name=="onchannel" && !member) || list || (name=="chops" && op) || (name=="nochops" && !op)) {
                if(out.size()+p.nick.size()+1>510) break;
                out+=(out.empty()?"":(jacce::irc::oneOf(name,"channelnicks\000channicks\000"))?",":" ")+p.nick;
            }
        }
        if(role) return "0";
        return name=="numonchannel"?std::to_string(n):out;
    }
    void bind(Variables& vars) const {vars.context=this;vars.lookup=lookup;}
    bool query(const string& verb,string args,const string& current,uint32_t now,string& out) {
        static constexpr char verbs[]=" /spam /user /clones /showsplit /llook /u /scan /scano /scann /scanv /scani /scanf /scans /chops /nops /chanst /nwhois /nwhowas /wholeft /showidle /ostat /chgchan /chguh /userlist /adduser /unuser /shitlist /shit /addshit /unshit ";
        if(verb.size()<2 || verb[0]!='/' || !std::strstr(verbs,(jacce::irc::compose(" ",verb," ")).c_str())) return false;
        expire(now);
        auto add=[&](const string& line) {
            if(out.size()<3300) out+=(out.empty()?"":"\n")+line;
        };
        if(jacce::irc::oneOf(verb,"/chgchan\000/chguh\000")) {
            auto original=word(args);
            if(token(args)) for(auto& row:friends) {
                auto scope=row;
                auto pattern=word(scope);
                if(!eq(original,pattern)) continue;
                if(verb=="/chgchan") scope=args; else pattern=args;
                row=fold(jacce::irc::compose(pattern," ",scope));
                add(row);
            }
            if(out.empty()) out="-";
            return true;
        }
        if(jacce::irc::oneOf(verb,"/userlist\000/adduser\000/unuser\000/shitlist\000/addshit\000/shit\000/unshit\000")) {
            auto& list=verb.find("user")!=verb.npos?friends:blocked;
            auto mask=word(args),scope=word(args);
            if(!mask.empty() && verb!="/userlist" && verb!="/shitlist") {
                auto key=fold(mask+" "+(scope.empty()?"*":scope));
                list.erase(std::remove(list.begin(),list.end(),key),list.end());
                if(verb.substr(0,3)!="/un" && list.size()<64) list.push_back(key);
            }
            for(const auto& l:list) {
                if(jacce::irc::oneOf(verb,"/userlist\000/shitlist\000")) {
                    auto room=l;
                    auto pat=word(room);
                    if(!mask.empty() && channel(mask) && scope.empty()) {
                        if(!matches(room,mask)) continue;
                    } else if((!mask.empty() && !matches(mask,pat)) || (!scope.empty() && !matches(room,scope))) continue;
                }
                add(l);
            }
            if(out.empty()) out="-";
            return true;
        }
        if(jacce::irc::oneOf(verb,"/showsplit\000/llook\000")) {
            for(auto& d:departed) {
                if(d.why.substr(0,5)!="quit ") continue;
                auto s=d.why.substr(5);
                auto a=word(s);
                if(a.find('.')!=a.npos && s.find('.')!=s.npos && token(s) && out.find(d.why)==out.npos) add(d.why);
            }
            if(out.empty()) out="-";
            return true;
        }
        if(verb=="/spam") {
            auto base=word(args);
            if(!channel(base) || args.empty()) {out="/spam #a #b [#c]";return true;}
            std::replace(args.begin(),args.end(),',',' ');
            std::vector<string> names;
            for(auto& p:people) if(eq(p.room,base)) names.push_back(fold(p.nick));
            std::sort(names.begin(),names.end());
            auto rooms=" "+fold(args)+" ";
            for(auto& p:people) if(!eq(p.room,base) && rooms.find(" "+fold(p.room)+" ")!=rooms.npos &&
                std::binary_search(names.begin(),names.end(),fold(p.nick))) add(p.mask()+" "+p.room);
            if(out.empty()) out="-";
            return true;
        }
        if(verb=="/clones") {
            std::vector<std::pair<string,string>> hosts;
            for(auto& p:people) {
                if(!args.empty() && !eq(p.room,args)) continue;
                auto mark=p.host.find('@');
                if(mark==p.host.npos) continue;
                auto host=lower(p.host.substr(mark+1));
                auto i=std::find_if(hosts.begin(),hosts.end(),[&](auto& h){return h.first==host;});
                if(i==hosts.end()) hosts.emplace_back(host,jacce::irc::compose(" ",p.nick," "));
                else if(i->second.find(jacce::irc::compose(" ",p.nick," "))==string::npos && i->second.size()<512) i->second+=p.nick+" ";
            }
            for(auto& h:hosts) if(std::count(h.second.begin(),h.second.end(),' ')>2) add(h.first+h.second);
            if(out.empty()) out="-";
            return true;
        }
        auto arg=word(args);
        bool history=jacce::irc::oneOf(verb,"/wholeft\000/nwhowas\000");
        bool all=jacce::irc::oneOf(verb,"/ostat\000/nwhois\000/nwhowas\000") || lower(arg)=="-all";
        string room=channel(arg)?arg:all?"":current;
        string mask=channel(arg)?word(args):lower(arg)=="-all"?"":arg;
        if(!room.empty() && !channel(room)) room.clear();
        if(history) {
            for(auto& l:departed) if((room.empty() || eq(room,l.room)) &&
                (mask.empty() || matches(mask,l.mask) || matches(mask,l.mask.substr(0,l.mask.find('!')))))
                add(l.room+" "+l.mask+" "+l.why+" "+std::to_string((now-l.at)/1000)+"s");
            if(out.empty()) out="-";
            return true;
        }
        unsigned count=0,ops=0,voices=0,away=0,lines=0;
        string compact;
        for(auto& p:people) {
            if(!room.empty() && !eq(room,p.room)) continue;
            if(!mask.empty() && !matches(mask,p.nick) && !matches(mask,p.mask())) continue;
            bool op=isOp(p),voice=hasMode(p,'v');
            if((jacce::irc::oneOf(verb,"/scano\000/chops\000")) && !op) continue;
            if((jacce::irc::oneOf(verb,"/scann\000/nops\000")) && op) continue;
            if((verb=="/scanv" && !voice) || (verb=="/scani" && !p.oper)) continue;
            if(jacce::irc::oneOf(verb,"/scanf\000/scans\000")) {
                bool found=false;
                for(auto key:verb=="/scanf"?friends:blocked) {
                    auto pat=word(key);
                    if(matches(key,p.room) && (matches(pat,p.nick) || matches(pat,p.mask()))) {found=true;break;}
                }
                if(!found) continue;
            }
            ++count;ops+=op;voices+=voice;away+=p.away;lines+=p.messages;
            if(jacce::irc::oneOf(verb,"/chanst\000/ostat\000")) continue;
            if(verb.substr(0,5)=="/scan") {
                if(compact.size()<3100) compact+=p.rank+p.nick+" ";
            } else add((room.empty()?p.room+" ":"")+p.rank+p.mask()+(p.account.empty()?"":" ["+p.account+"]")+
                (p.away?" G":" H")+(p.oper?"*":"")+" "+std::to_string((now-p.seen)/1000)+"s "+std::to_string(p.messages));
        }
        if(!compact.empty()) add(compact);
        add(room+" ["+std::to_string(count)+"] @"+std::to_string(ops)+" +"+std::to_string(voices)+" G"+std::to_string(away)+" MSG "+std::to_string(lines));
        if(full || out.size()>=3300 || compact.size()>=3100) out+=" ...";
        return true;
    }
};
}
