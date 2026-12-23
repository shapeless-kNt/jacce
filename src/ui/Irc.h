#pragma once
#include "IrcMatch.h"
#include "IrcExpand.h"

namespace jacce::irc {
constexpr unsigned networks=2;
enum class StartError { None, Invalid, Disabled, Silence, Busy, Active, Offline };
inline void trim(string& text) {
    auto begin=text.find_first_not_of(" \t\r\n");
    if(begin==string::npos) { text.clear(); return; }
    text.erase(0,begin);
    text.resize(text.find_last_not_of(" \t\r\n")+1);
}
struct Config {
    unsigned network=0;
    string host, nick, account, password, serverPass, channel, username="jacce", realname;
    int port=6667;
    bool tls=false, extensions=false, external=false;
    bool capabilities() const { return extensions || external || !account.empty(); }
    void normalize() {
        trim(host); trim(nick); trim(channel); trim(account);
        if(channel.compare(0,2,"\\#")==0) channel.erase(0,1);
        if(!channel.empty() && channel.find_first_of("#&+!")!=0) channel="#"+channel;
    }
    bool identity(string args,bool rename) {
        auto name=rename?word(args):nick;
        auto user=word(args);
        if(!token(user) || user.size()>32 || user.find_first_of("@!")!=user.npos ||
           !token(name) || name.size()>32 || name.find_first_of(",!*@#")!=name.npos ||
           args.size()>128 || args.find_first_of("\r\n")!=args.npos) return false;
        nick=name; username=user;
        if(!args.empty()) realname=args;
        return true;
    }
    bool validNick() const {
        return token(nick) && nick.size()<=32 && nick.find_first_of(",!*@#")==string::npos;
    }
    bool validRoom() const {
        return channel.empty() || (token(channel) && channel.size()>1 &&
            channel.find_first_of("#&+!")==0 && channel.find_first_of(",\a")==string::npos);
    }
    bool valid() const {
        return token(username) && username.size()<=32 && username.find_first_of("@!")==username.npos &&
            realname.size()<=128 && realname.find_first_of("\r\n")==string::npos && network<networks && token(host) && host.size()<=253 && validNick() && port>0 && port<=65535 && validRoom() &&
            (!external || (tls && account.empty() && password.empty())) &&
            (tls || (account.empty() && password.empty() && serverPass.empty())) &&
            (account.empty()==password.empty()) && (account.empty() || token(account)) &&
            password.find_first_of("\r\n")==string::npos && serverPass.find_first_of("\r\n")==string::npos;
    }
    template<class Send>
    bool registration(Send send) const {
        return valid() && (!capabilities() || send("CAP LS 302")) &&
            (serverPass.empty() || send("PASS :"+serverPass)) &&
            send("NICK "+nick) && send(jacce::irc::compose("USER ",username," 0 * :")+(realname.empty()?nick:realname));
    }
    void forget() { external=false; wipe(password); wipe(serverPass); }
    ~Config() { forget(); }
};

// Strip IRC formatting before sending text to the monochrome font renderer.
// Keep a comma when no valid background colour follows it.
inline string plainText(string s) {
    size_t dst=0;
    for(size_t i=0;i<s.size();) {
        unsigned char c=s[i++];
        if(c==27 && i<s.size() && s[i]=='[') {
            // CSI attributes and cursor controls have no printable cells on e-paper.
            size_t end=i+1;
            while(end<s.size() && s[end]>='0' && s[end]<='?') ++end;
            while(end<s.size() && s[end]>=' ' && s[end]<='/') ++end;
            if(end<s.size() && s[end]>='@' && s[end]<='~') i=end+1;
        } else if(c==3 || c==4) {
            for(int field=0;field<2;++field) {
                size_t start=i;
                if(field && (i==s.size() || s[i++]!=',')) {i=start;break;}
                size_t digits=i;
                while(i<s.size() && i-digits<(c==3?2u:6u) &&
                      (c==3?std::isdigit((unsigned char)s[i]):std::isxdigit((unsigned char)s[i]))) ++i;
                if(i==digits || (c==4 && i-digits!=6)) {i=start;break;}
            }
        } else if(c>=32 && c!=127) s[dst++]=char(c);
        else if(c==9) s[dst++]=' ';
    }
    s.resize(dst);return s;
}
struct Event {
    string target, text, sender, ownNick, update, source, kind, payload;
    bool past=false;
    unsigned network=0;
    bool offline=false;
    Event(string dest={},string content={},string from={}):
        target(std::move(dest)),text(std::move(content)),sender(std::move(from)) {}
};
inline int accessIndex(const string& code) {
    return jacce::irc::oneOf(code,"367\000368\000")?0:jacce::irc::oneOf(code,"348\000349\000")?1:
           jacce::irc::oneOf(code,"346\000347\000")?2:-1;
}
struct Message {
    string stamp, from, verb, args, body, prefix, account, batchId;
    bool batch=false;
    explicit Message(string line) {
        if(line[0]=='@') {
            string tags=word(line);
            tags[0]=';';
            auto b=tags.find(";batch=");
            batch=b!=string::npos;
            if(batch) batchId=tags.substr(b+7,tags.find(';',b+7)-b-7);
            auto p=tags.find(";account=");
            if(p!=string::npos) account=tags.substr(p+9,tags.find(';',p+9)-(p+9));
            auto t=tags.find(";time=");
            if(t!=string::npos && tags.size()>=t+25 && tags[t+16]=='T') stamp=tags.substr(t+17,5)+" ";
        }
        if(line[0]==':') { prefix=word(line).substr(1); from=prefix; from.resize(std::min(from.size(),from.find('!'))); }
        verb=lower(word(line));
        auto i=line.find(" :");
        if(line[0]==':') body=line.substr(1);
        else if(i!=string::npos) { args=line.substr(0,i); body=line.substr(i+2); }
        else args=line;
    }
};

// The transport owns the session. A credential is never sent before TLS
// verification or, for SASL, outside the negotiated challenge.
inline string casefold(string s,const string& mapping) {
    s=lower(s);
    if(mapping!="ascii") for(char& c:s) {
        if(c=='[' || c==']' || c=='\\') c+=32;
        else if(c=='^' && mapping=="rfc1459") c='~';
    }
    return s;
}
struct Membership {
    std::vector<string> rooms;
    void update(const Message& m,const string& nick,const string& mapping="rfc1459") {
        if (m.verb!="join" && m.verb!="part" && m.verb!="kick") return;
        string args=m.args;
        string room=args.empty()?m.body:word(args);
        if (!token(room) || room.size()>128 || room.find(',')!=string::npos) return;
        if (casefold(m.verb=="kick"?word(args):m.from,mapping)!=casefold(nick,mapping)) return;
        auto found=std::find_if(rooms.begin(),rooms.end(),[&](const auto& r){return casefold(r,mapping)==casefold(room,mapping);});
        if(m.verb=="join") {
            if(found==rooms.end() && rooms.size()<16) rooms.push_back(room);
        } else if(found!=rooms.end()) rooms.erase(found);
    }
};

struct Session {
    string nick, caps, auth, channelTypes="#&!+", statusPrefixes, mapping="rfc1459";
    // Unknown groups stay passive, including nested history and playback.
    std::vector<string> liveGroups;
    // Keep only capabilities the client understands on a live connection.
    // SASL is negotiated exclusively during registration.
    static constexpr const char* supported[]={"server-time","message-tags","batch","account-tag",
        "userhost-in-names","multi-prefix","away-notify","account-notify","extended-join","chghost",
        "invite-notify","draft/chathistory"};
    unsigned offered=0,enabled=0,pending=0;
    static unsigned bits(string list) {
        unsigned mask=0;
        while(!list.empty()) {
            auto item=word(list);
            auto end=item.find('=');
            if(end!=item.npos) item.resize(end);
            unsigned flag=1;
            for(auto name:supported) {
                if(item==name) {mask|=flag;break;}
                flag<<=1;
            }
        }
        return mask;
    }
    string request(unsigned available) {
        if(!extensions) return {};
        constexpr unsigned deps=1|4,history=1u<<11;
        if((offered&deps)!=deps) available&=~history;
        else if((available&deps) && (offered&history)) available|=history;
        available&=~(enabled|pending);
        pending|=available;
        unsigned flag=1;
        string req;
        for(auto name:supported) {
            if(available&flag) req+=" "+string(name);
            flag<<=1;
        }
        return req;
    }
    bool live(const Message& m) const {
        return !m.batch || std::find(liveGroups.begin(),liveGroups.end(),m.batchId)!=liveGroups.end();
    }
    unsigned collisions=0;
    bool ready=false, challenge=false, authenticating=false, external=false, extensions=true;
    ~Session() { wipe(auth); }
    // Non-owning callbacks for synchronous delivery. Keep just one copy of
    // the protocol parser for the network worker, local echo and /pretend.
    struct Delivery {
        void* writer;
        void* reader;
        bool (*sendLine)(void*,string);
        void (*show)(void*,Event);
    };
    template<class Send,class Emit>
    bool receive(const Message& m,Send send,Emit emit) {
        Delivery io{&send,&emit,
            [](void* p,string line){return (*static_cast<Send*>(p))(std::move(line));},
            [](void* p,Event e){(*static_cast<Emit*>(p))(std::move(e));}};
        return parse(m,io);
    }
    bool parse(const Message& m,const Delivery& io) {
        auto send=[&](string line){return io.sendLine(io.writer,std::move(line));};
        auto emit=[&](Event e){io.show(io.reader,std::move(e));};
        string args=m.args, dest=word(args);
        if(m.batch && !live(m) && (jacce::irc::oneOf(m.verb,"cap\000authenticate\000001\000ping\000433\000") || (m.verb>="903" && m.verb<="907"))) return true;
        if(m.verb=="ping") return send("PONG :"+(m.body.empty()?dest:m.body));
        if(m.verb=="cap") {
            string action=lower(word(args));
            auto list=m.body.empty()?args:m.body;
            if(jacce::irc::oneOf(action,"ack\000nak\000")) {
                auto mask=bits(list);
                pending&=~mask;
                if(action=="ack") {
                    enabled|=mask;
                    auto rest=list;
                    while(!rest.empty()) {
                        auto cap=word(rest);
                        if(cap[0]=='-') enabled&=~bits(cap.substr(1));
                    }
                }
            }
            if(ready) {
                if(action=="del") {
                    auto lost=bits(list);
                    offered&=~lost;enabled&=~lost;pending&=~lost;
                } else if(action=="new" && extensions) {
                    auto added=bits(list);
                    offered|=added;
                    auto req=request(added);
                    if(!req.empty() && !send("CAP REQ :"+req.substr(1))) return false;
                }
                emit(Event{"",jacce::irc::compose("*** CAP ",action," ")+plainText(list),m.from});
                return true;
            }
            if(action=="ls" && !ready) {
                if(caps.size()+list.size()+2>4096) return false;
                caps+=jacce::irc::compose(" ",list," ");
                if(args=="*") return true;
                offered=bits(caps);
                string req=request(offered);
                if(!auth.empty()) {
                    if(caps.find(" sasl ")==string::npos && caps.find(" sasl=")==string::npos) return false;
                    auto at=caps.find(" sasl=");
                    if(at!=caps.npos) {
                        auto list=lower(caps.substr(at+6,caps.find(' ',at+6)-at-6));
                        if(!list.empty() && (jacce::irc::compose(",",list,",")).find(external?",external,":",plain,")==string::npos) return false;
                    }
                    req+=" sasl";
                }
                return send(req.empty()?"CAP END":"CAP REQ :"+req.substr(1));
            }
            if(!ready && (jacce::irc::oneOf(action,"ack\000nak\000"))) {
                if(challenge || authenticating) return false;
                if(auth.empty()) return send("CAP END");
                if(action!="ack" || (jacce::irc::compose(" ",list," ")).find(" sasl ")==string::npos) return false;
                challenge=true;
                return send(external?"AUTHENTICATE EXTERNAL":"AUTHENTICATE PLAIN");
            }
            return true;
        }
        if(m.verb=="authenticate") {
            if(!challenge || dest!="+" || auth.empty()) return false;
            challenge=false;
            authenticating=true;
            bool ok=true;
            for(size_t off=0;ok && off<auth.size();off+=400)
                ok=send("AUTHENTICATE "+auth.substr(off,400));
            if(ok && auth.size()%400==0) ok=send("AUTHENTICATE +");
            wipe(auth);
            return ok;
        }
        if(m.verb=="903" && authenticating) { authenticating=false; return send("CAP END"); }
        if(m.verb>="904" && m.verb<="907" && m.verb.size()==3) return false;
        if(!ready && m.verb=="433" && !nick.empty() && collisions<3) {
            nick.resize(std::min<size_t>(nick.size(),26));
            nick+="_"+std::to_string(++collisions);
            return send("NICK "+nick);
        }
        if(m.verb=="batch") {
            if(dest.size()<2 || dest.size()>65) return true;
            auto id=dest.substr(1);
            liveGroups.erase(std::remove(liveGroups.begin(),liveGroups.end(),id),liveGroups.end());
            auto kind=lower(word(args));
            if(dest[0]=='+' && live(m) && liveGroups.size()<8 &&
               (jacce::irc::oneOf(kind,"netsplit\000netjoin\000labeled-response\000"))) liveGroups.push_back(id);
            return true;
        }
        bool active=live(m);
        bool rename=active && m.verb=="nick" && casefold(m.from,mapping)==casefold(nick,mapping);
        if(m.verb=="001") {
            if(!auth.empty() || authenticating) return false;
            nick=dest; ready=true;pending=0;string().swap(caps);
        }
        if(m.verb=="tagmsg") return true;
        if(m.verb=="join" && dest.empty()) dest=m.body;
        if(rename) nick=m.body.empty()?dest:m.body;
        if(active && m.verb=="005") {
            string features=args;
            while(!features.empty()) {
                auto param=word(features);
                if(param=="-CASEMAPPING") mapping="rfc1459";
                if(param=="-STATUSMSG") statusPrefixes.clear();
                if(param=="-CHANTYPES") channelTypes="#&!+";
                if(param.compare(0,12,"CASEMAPPING=")==0) mapping=lower(param.substr(12));
                if(param.compare(0,10,"CHANTYPES=")==0) channelTypes=param.substr(10);
                if(param.compare(0,10,"STATUSMSG=")==0) statusPrefixes=param.substr(10);
            }
        }
        auto isChannel=[&](const string& name){return !name.empty() && channelTypes.find(name[0])!=string::npos;};
        if(jacce::irc::oneOf(m.verb,"privmsg\000notice\000")) {
            auto pos=dest.find_first_not_of(statusPrefixes);
            if(pos!=string::npos && pos && isChannel(dest.substr(pos))) dest.erase(0,pos);
        }
        bool channel=isChannel(dest);
        auto publish=[&](Event e) {
            e.source=m.prefix;
            e.past=!active;
            e.text=plainText(std::move(e.text));
            if(active && m.body.size()<=510) e.payload=plainText(m.body);
            e.kind=m.verb=="privmsg"?(m.body[0]==1?"ctcp":channel?"public":"msgs"):
                   m.verb=="notice"?(m.body[0]==1?"ctcp-reply":"notices"):m.verb=="invite"?"invites":m.verb;
            // Preserve middle parameters that would otherwise be absent from hooks.
            if(active && m.args.size()+m.body.size()<=510 &&
               (jacce::irc::oneOf(m.verb,"mode\000kick\000nick\000account\000chghost\000invite\000") || std::isdigit((unsigned char)m.verb[0]))) {
                auto middle=m.args;
                if(channel && (jacce::irc::oneOf(m.verb,"mode\000kick\000"))) word(middle);
                if(!middle.empty()) e.payload=plainText(middle)+(e.payload.empty()?"":" "+e.payload);
            }
            if(active && m.prefix.size()+m.args.size()+m.body.size()<=1024 &&
               (jacce::irc::oneOf(m.verb,"001\000005\000324\000331\000332\000topic\000") || accessIndex(m.verb)>=0 || jacce::irc::oneOf(m.verb,"353\000366\000") || (jacce::irc::oneOf(m.verb,"352\000354\000")) ||
                jacce::irc::oneOf(m.verb,"join\000kick\000part\000mode\000nick\000quit\000away\000account\000chghost\000") ||
                (m.verb=="privmsg" && channel && !m.prefix.empty()))) {
                if(!m.account.empty() && token(m.account)) e.update=jacce::irc::compose("@account=",m.account," ");
                if(!m.prefix.empty()) e.update+=jacce::irc::compose(":",m.prefix," ");
                e.update+=jacce::irc::compose(m.verb," ",m.args);
                if(!m.body.empty() && m.verb!="privmsg") e.update+=" :"+m.body;
            }
            emit(std::move(e));
        };
        if(jacce::irc::oneOf(m.verb,"privmsg\000notice\000")) {
            bool action=m.body.compare(0,8,"\001ACTION ")==0;
            string label=action?jacce::irc::compose("* ",m.from," "):m.verb=="notice"?jacce::irc::compose("-",m.from,"- "):"<"+m.from+"> ";
            string body=action?m.body.substr(8):m.body;
            if(action && !body.empty() && body.back()=='\001') body.pop_back();
            // History may contain messages sent by our own nick to a peer.
            string peer=casefold(m.from,mapping)==casefold(nick,mapping)?dest:m.from;
            publish(Event{channel?dest:m.verb=="notice"?"":peer,m.stamp+label+body,m.from});
        } else {
            if(!channel && (jacce::irc::oneOf(m.verb,"353\000366\000") || accessIndex(m.verb)>=0 || jacce::irc::oneOf(m.verb,"324\000331\000332\000333\000") || (jacce::irc::oneOf(m.verb,"352\000354\000")))) {
                if(jacce::irc::oneOf(m.verb,"353\000354\000")) word(args);
                auto room=word(args);
                if(isChannel(room)) { dest=room; channel=true; }
            }
            Event e{channel?dest:"",m.stamp+"*** "+(m.from.empty()||m.verb[0]<'a'?"":m.from+" ")+m.verb+" "+m.args+" "+m.body,m.from};
            if(rename || m.verb=="001") e.ownNick=nick;
            publish(std::move(e));
        }
        return m.verb!="error";
    }
};

inline bool service(string name) {
    name=lower(word(name));
    name.resize(std::min(name.size(),name.find('@')));
    return jacce::irc::oneOf(name,"nickserv\000chanserv\000memoserv\000operserv\000helpserv\000");
}
inline string command(string line,const string& target) {
    if(line.empty() || line.find_first_of("\r\n\0",0,3)!=string::npos) return {};
    if(line[0]!='/' || line.compare(0,2,"//")==0)
        return token(target)?jacce::irc::compose("PRIVMSG ",target," :")+line.substr(line[0]=='/'):string();
    line.erase(0,1);
    auto verb=lower(word(line));
    if(jacce::irc::oneOf(verb,"raw\000quote\000xquote\000")) return line[0]=='/'?string():line;
    if(jacce::irc::oneOf(verb,"kline\000tkline\000dline\000unkline\000")) {
        auto mask=word(line);
        if(!token(mask)) return {};
        return jacce::irc::compose(verb," ",mask)+(line.empty()?"":" :"+line);
    }
    if(verb=="host") return token(line)?"USERHOST "+line:string();
    if(verb=="deoper") return token(line)?jacce::irc::compose("MODE ",line," -o"):string();
    if(verb=="banstat") {
        auto room=line.empty()?target:line;
        return token(room)?jacce::irc::compose("MODE ",room," +b"):string();
    }
    if(verb=="wii") return token(line)?jacce::irc::compose("WHOIS ",line," ",line):string();
    if(verb=="jnw") {
        if(line.size()>=6 && line.substr(line.size()-6)==" -hide") line.resize(line.size()-6);
        return line.empty()?string():"join "+line;
    }
    if(jacce::irc::oneOf(verb,"squery\000wallchops\000kill\000squit\000")) {
        auto dest=word(line);
        return token(dest)?jacce::irc::compose(verb," ",dest)+(line.empty()?"":" :"+line):string();
    }
    if(jacce::irc::oneOf(verb,"chatops\000locops\000operwall\000swallop\000setname\000"))
        return line.empty()?string():verb+" :"+line;
    if(verb=="finger") return token(line)?jacce::irc::compose("PRIVMSG ",line," :\001FINGER\001"):string();
    if(verb=="chathistory") {
        auto count=[](const string& v) {
            return !v.empty() && v.size()<=3 && v.find_first_not_of("0123456789")==v.npos &&
                v.find_first_not_of('0')!=v.npos;
        };
        if(line.empty()) line="30";
        if(count(line)) return token(target)?jacce::irc::compose("CHATHISTORY LATEST ",target," * ",line):string();
        auto sub=lower(word(line));
        bool targets=sub=="targets";
        if(!targets && sub!="between" && sub!="before" && sub!="after" && sub!="around" && sub!="latest") return {};
        string request="CHATHISTORY "+sub;
        if(!targets) {
            auto room=word(line);
            if(!token(room)) return {};
            request+=" "+room;
        }
        for(unsigned i=0;i<((targets || sub=="between")?2u:1u);++i) {
            auto key=word(line);
            if(!(sub=="latest" && key=="*") && !(key.size()>6 && key.compare(0,6,"msgid=")==0) &&
               !(key.size()>10 && key.compare(0,10,"timestamp=")==0)) return {};
            request+=" "+key;
        }
        return count(line)?jacce::irc::compose(request," ",line):string();
    }
    if(verb=="notify") {
        if(line.empty()) return "MONITOR L";
        if(line[0]=='-') return line.size()==1?"MONITOR C":"MONITOR - "+line.substr(1);
        if(line[0]=='+') line.erase(0,1);
        return token(line)?"MONITOR + "+line:string();
    }
    if(verb=="unnotify") return line.empty()?"MONITOR C":"MONITOR - "+line;
    if(verb=="ison" && line.empty()) return {};
    if(verb=="partall") return "JOIN 0";
    if(verb=="back") return "AWAY";
    if(jacce::irc::oneOf(verb,"say\000sendline\000")) return token(target) && !line.empty()?jacce::irc::compose("PRIVMSG ",target," :",line):string();
    if(service(verb) && token(verb))
        return line.empty()?string():"PRIVMSG "+verb+" :"+line;
    if(jacce::irc::oneOf(verb,"history\000cycle\000reconnect\000")) return {};
    if(verb=="wall" && token(target)) return jacce::irc::compose("NOTICE @",target," :",line);
    if(jacce::irc::oneOf(verb,"query\000q\000alias\000exec\000load\000dcc\000")) return {};
    // Short aliases used by BitchX 1.2.1.
    static constexpr struct {const char* shortName; const char* name;} aliases[]={
        {"request","ctcp"},{"rmap","map"},{"date","time"},{"send","say"},{"sv","ver"},{"unvoice","devoice"},{"gone","away"},{"qme","me"},{"wallmsg","wall"},{"usrip","userip"},{"channel","join"},{"bye","quit"},{"exit","quit"},{"dop","deop"},{"mesg","msg"},{"j","join"},{"l","part"},{"m","msg"},{"i","invite"},{"k","kick"},{"n","names"},
        {"sc","names"},{"t","topic"},{"w","who"},{"wi","whois"},{"ww","whowas"},
        {"ub","unban"},{"b","ban"},{"d","describe"},{"c","mode"},{"p","ping"}
    };
    for(const auto& alias:aliases) if(verb==alias.shortName) { verb=alias.name; break; }
    if(jacce::irc::oneOf(verb,"describe\000ctcp\000ping\000ver\000")) {
        auto nick=word(line);
        if(verb=="ping") line="PING";
        if(verb=="ver") line="VERSION";
        if(verb=="describe") line="ACTION "+line;
        if(!token(nick)||line.empty()) return {};
        return jacce::irc::compose("PRIVMSG ",nick," :\001",line,"\001");
    }
    if((jacce::irc::oneOf(verb,"names\000who\000")) && line.empty()) line=target;
    if(verb=="mode" && line.empty()) return token(target)?"MODE "+target:string();
    if(verb=="mode" && !line.empty() && line[0]!='+' && line[0]!='-') return "MODE "+line;
    if(verb=="leave") verb="part";
    if(jacce::irc::oneOf(verb,"msg\000notice\000xtra\000privmsg\000")) {
        auto nick=word(line);
        if(!token(nick)||line.empty()) return {};
        return (verb=="notice"?"NOTICE ":verb=="xtra"?"XTRA ":"PRIVMSG ")+nick+" :"+line;
    }
    if(verb=="me") return token(target)?jacce::irc::compose("PRIVMSG ",target," :\001ACTION ",line,"\001"):string();
    if(jacce::irc::oneOf(verb,"away\000quit\000wallops\000")) return verb+(line.empty()?"":" :"+line);
    if(jacce::irc::oneOf(verb,"part\000topic\000kick\000invite\000mode\000untopic\000unkey\000hop\000dehop\000op\000deop\000voice\000devoice\000ban\000unban\000")) {
        string room=line.find_first_of("#&!")==0 || (line[0]=='+' && verb!="mode")?word(line):target;
        if(verb=="invite") {
            auto nick=word(line);
            if(!token(nick)) return {};
            if(!line.empty()) room=line;
            return token(room)?jacce::irc::compose("INVITE ",nick," ",room):string();
        }
        if(!token(room)) return {};
        if(verb=="untopic") return jacce::irc::compose("TOPIC ",room," :");
        if(verb=="unkey") return jacce::irc::compose("MODE ",room," -k ")+(line.empty()?"*":line);
        if(verb=="kick") { auto user=word(line); return jacce::irc::compose("KICK ",room," ",user)+(line.empty()?"":" :"+line); }
        if(jacce::irc::oneOf(verb,"part\000topic\000")) return jacce::irc::compose(verb," ",room)+(line.empty()?"":" :"+line);
        if(verb!="mode") {
            string flag=verb=="hop"?"+h":verb=="dehop"?"-h":verb=="op"?"+o":verb=="deop"?"-o":verb=="voice"?"+v":verb=="devoice"?"-v":verb=="ban"?"+b":"-b";
            if(line.find(' ')!=string::npos) {
                size_t count=std::count(line.begin(),line.end(),' ')+1;
                if(count>12) return {};
                flag+=string(count-1,flag.back());
            }
            line=flag+(line.empty()?"":" "+line);
        }
        return jacce::irc::compose("MODE ",room," ",line);
    }
    // A client-only command must never forward its arguments to the server.
    // Unlisted protocol extensions remain available through /raw.
    static constexpr char passthrough[]=
        " note hash traceserv userip rping admin cap connect info ison join kill knock links list lusers map monitor motd names nick "
        " oper pass pong rehash restart rules server services servlist squery stats summon time trace "
        " userhost users version who whois whowas helpop watch silence chathistory setname invite "
        " chghost sethost listx globops chatops samode sajoin sapart tagmsg redir metadata ";
    if(verb.empty() || verb.find_first_not_of("abcdefghijklmnopqrstuvwxyz")!=string::npos ||
       !std::strstr(passthrough,(jacce::irc::compose(" ",verb," ")).c_str())) return {};
    return verb+(line.empty()?"":" "+line);
}
}
