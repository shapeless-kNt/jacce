#pragma once
#include "IrcMatch.h"
#include "IrcDcc.h"
#include <memory>

namespace jacce::irc::dcc {
// Offers live only for this IRC connection. A remote request cannot start
// a transfer or choose a path. Explicit local SEND still uses Peer::Authorize.
template<class Storage>
struct Catalog {
    struct Secret {
        string value;
        ~Secret() {wipe(value);}
    };
    struct Pack {
        unsigned id;string name,description;uint32_t size;string note={};
        bool locked=false;
        std::unique_ptr<Secret> key={};
    };
    struct Request {unsigned id;string nick;uint32_t time;string method;};
    std::vector<Pack> packs;
    std::vector<Request> requests;
    unsigned serial=0,offers=0;
    uint32_t last=0;
    bool enabled=false,answered=false;
    string host,channel,owner;
    unsigned slot=0,minRate=0,minTime=30;
    bool useNotice=true,echo=true;
    unsigned minutes=0;
    uint32_t announced=0;
    template<class Send>
    bool timer(uint32_t now,const string& me,Send send) {
        if(!minutes || !enabled || channel.empty() || packs.empty() || now-announced<minutes*60000u) return true;
        announced=now;
        return send(string(useNotice?"NOTICE ":"PRIVMSG ")+channel+" :CDCC "+std::to_string(packs.size())+" /ctcp "+me+" CDCC LIST");
    }
    static bool validKey(const string& key) {
        return !key.empty() && key.size()<=64 && key.find_first_of(" \t\r\n\001\0",0,6)==key.npos;
    }
    void invalidate(unsigned id) {
        requests.erase(std::remove_if(requests.begin(),requests.end(),
            [id](auto& r){return r.id==id;}),requests.end());
    }
    bool protect(unsigned id,const string& value,bool remove=false) {
        if(!remove && !validKey(value)) return false;
        for(auto& p:packs) if(p.id==id) {
            invalidate(id);
            p.key.reset();p.locked=!remove;
            if(!remove) {p.key=std::make_unique<Secret>();p.key->value=value;}
            return true;
        }
        return false;
    }
    bool save() const {
        bool protectedList=std::any_of(packs.begin(),packs.end(),[](auto& p){return p.locked;});
        string data=(protectedList?"CDCC3 ":"CDCC2 ")+host+"\n";
        for(auto& p:packs) data+=std::to_string(p.id)+" "+std::to_string(p.size)+" "+quotedName(p.name)+" "+(protectedList?(p.locked?"1 ":"0 "):"")+std::to_string(p.description.size())+" "+p.description+p.note+"\n";
        return Storage::catalog(slot,data,true);
    }
    bool load() {
        string data;
        if(!Storage::catalog(slot,data,false) || data.empty() || data.size()>8192 ||
           data.find_first_of("\r\001\0",0,3)!=string::npos || data.back()!='\n') return false;
        auto pos=data.find('\n');
        bool v3=data.substr(0,pos)=="CDCC3 "+host;
        bool v2=v3 || data.substr(0,pos)=="CDCC2 "+host;
        if(!v2 && data.substr(0,pos)!="CDCC1 "+host) return false;
        std::vector<Pack> parsed;
        unsigned lastId=0;
        while(++pos<data.size()) {
            auto end=data.find('\n',pos);
            auto text=data.substr(pos,end-pos);pos=end;
            auto id=number(word(text)),size=number(word(text));
            auto name=takeName(text);
            bool locked=false;
            if(v3) {
                auto flag=word(text);
                if(flag!="0" && flag!="1") return false;
                locked=flag=="1";
            }
            string note;
            if(v2) {
                auto split=text.find(' ');
                auto key=text.substr(0,split);
                auto len=number(key);
                if(key!=std::to_string(len)) return false;
                text=split==text.npos?string():text.substr(split+1);
                if(len>text.size() || text.size()-len>120) return false;
                note=text.substr(len);text.resize(len);
            }
            if(!id || id<=lastId || id>65535 || !size || size>limit || !basenameOK(name) ||
               text.size()>120 || parsed.size()>=16) return false;
            for(auto& p:parsed) if(lower(p.name)==lower(name)) return false;
            Storage file;
            uint32_t actual=0;
            bool valid=file.open(name,actual) && actual==size;
            file.cancel();
            if(!valid) return false;
            parsed.push_back({id,name,text,size,note,locked});lastId=id;
        }
        packs.swap(parsed);serial=lastId;requests.clear();enabled=false;minutes=0;
        return true;
    }
    static unsigned index(const string& s) {return number(s[0]=='#'?s.substr(1):s);}
    static bool valid(const string& nick) {
        return token(nick) && nick.size()<=64 && nick.find_first_of(",#!&+*?@%$:\001")==nick.npos;
    }
    static string label(const Pack& p) {
        return "#"+std::to_string(p.id)+" "+p.name+" "+std::to_string(p.size)+(p.locked?(p.key?" [SECURE] ":" [LOCKED] "):" ")+p.description+(p.note.empty()?string():" | "+p.note);
    }
    void expire(uint32_t now) {
        requests.erase(std::remove_if(requests.begin(),requests.end(),
            [now](auto& r){return now-r.time>=600000;}),requests.end());
    }
    template<class Send,class Emit>
    bool incoming(const Message& m,const string& me,uint32_t now,Send send,Emit emit) {
        if(enabled && !m.batch && (jacce::irc::oneOf(m.verb,"nick\000quit\000chghost\000")))
            requests.erase(std::remove_if(requests.begin(),requests.end(),[&](auto& r){return lower(r.nick)==lower(m.from);}),requests.end());
        if(!enabled || m.batch || m.verb!="privmsg" || lower(m.args)!=lower(me) ||
           !valid(m.from) || lower(m.from)==lower(me) || m.body.size()<7 ||
           m.body.front()!=1 || m.body.back()!=1) return false;
        auto args=m.body.substr(1,m.body.size()-2);
        auto type=lower(word(args));
        if(type!="cdcc" && type!="xdcc") return false;
        struct Clear {string& s;~Clear(){wipe(s);}} clear{args};
        if(answered && now-last<3000) return true;
        last=now;answered=true;expire(now);
        auto op=lower(word(args));
        auto id=index(word(args));
        auto notice=[&](const string& text){return send(jacce::irc::compose("NOTICE ",m.from," :",text));};
        if(op=="help") {
            notice("CDCC LIST | INFO #N | SEND #N | TSEND #N | RESEND #N | TRESEND #N | QUEUE | CANCEL");
        } else if(op=="queue") {
            unsigned pos=0;
            for(auto& q:requests) {
                ++pos;
                if(lower(q.nick)==lower(m.from)) {
                    notice("CDCC QUEUE "+std::to_string(pos)+"/"+std::to_string(requests.size())+" #"+std::to_string(q.id));
                    return true;
                }
            }
            notice("CDCC QUEUE -");
        } else if(jacce::irc::oneOf(op,"list\000info\000")) {
            string list;
            for(auto& p:packs) if(!id || id==p.id) {
                auto item=id?label(p):"#"+std::to_string(p.id)+" "+p.name;
                if(list.size()+item.size()>375) {list+=" ...";break;}
                list+=item+" ";
            }
            notice(list.empty()?"-":list);
        } else if(jacce::irc::oneOf(op,"remove\000cancel\000")) {
            requests.erase(std::remove_if(requests.begin(),requests.end(),
                [&](auto& r){return lower(r.nick)==lower(m.from);}),requests.end());
            notice("CDCC -");
        } else if(jacce::irc::oneOf(op,"send\000tsend\000resend\000tresend\000get\000resume\000")) {
            for(auto& p:packs) if(p.id==id) {
                if(p.locked && (!p.key || args!=p.key->value)) {notice("CDCC DENIED");return true;}
                for(auto& r:requests) if(lower(r.nick)==lower(m.from)) return true;
                if(requests.size()>=12) {notice("CDCC BUSY");return true;}
                auto method=(jacce::irc::oneOf(op,"get\000resume\000"))?string("send"):op;
                requests.push_back({id,m.from,now,method});
                emit(Event{"",string("*** DCC /cdcc ")+method+" "+m.from+" #"+std::to_string(id)+" | "+p.name});
                notice("CDCC QUEUE "+std::to_string(requests.size()));return true;
            }
            notice("CDCC LIST");
        }
        return true;
    }
    template<class Send,class Emit>
    void local(string args,Peer<Storage>& peer,uint32_t now,uint32_t ip,Send send,Emit emit) {
        auto print=[&](const string& s){emit(Event{"","*** DCC CDCC "+s});};
        expire(now);
        auto op=lower(word(args));
        auto first=op=="offer"?takeName(args):word(args);
        auto id=index(first);
        if(op=="unsecure") {
            if(args.empty() && protect(id,{},true)) print("SECURE OFF");
            else print("-");
            return;
        }
        if(op=="timer") {
            if(!first.empty()) {
                auto value=number(first);
                if((!value && first!="0") || value>1440 || !args.empty() ||
                   (value && (!enabled || channel.empty() || packs.empty()))) {print("-");return;}
                minutes=value;announced=now;
            }
            print("TIMER "+std::to_string(minutes));return;
        }
        if(op=="minspeed") {
            if(!first.empty()) {
                auto dot=first.find('.');
                auto whole=first.substr(0,dot);
                string frac=dot==first.npos?"":first.substr(dot+1);
                unsigned seconds=args.empty()?30:number(args);
                if(whole.empty() || whole.size()>4 || frac.size()>2 || (whole+frac).find_first_not_of("0123456789")!=whole.npos ||
                    seconds<5 || seconds>3600) {print("/cdcc minspeed KB/s [5-3600]");return;}
                frac.resize(2,'0');
                minRate=number(whole)*1024+number(frac)*1024/100;
                minTime=seconds;
            }
            print(std::to_string(minRate)+" B/s "+std::to_string(minTime)+"s");return;
        }
        if(jacce::irc::oneOf(op,"save\000load\000")) {
            if(!first.empty() || !peer.idle() || !(op=="save"?save():load())) print("-");
            else print(op+" "+std::to_string(packs.size())+(op=="load"?" OFF":""));
            return;
        }
        if(jacce::irc::oneOf(op,"echo\000type\000")) {
            if(op=="echo") {if(!first.empty()) echo=lower(first)=="on";print(echo?"ECHO ON":"ECHO OFF");}
            else {if(!first.empty()) useNotice=lower(first)!="public";print(useNotice?"NOTICE":"PUBLIC");}
            return;
        }
        if(jacce::irc::oneOf(op,"channel\000notice\000plist\000")) {
            auto dest=first.empty()?channel:first;
            if(!token(dest) || dest.size()>64 || dest.find_first_of("#&+!")!=0 ||
               dest.find_first_of(",\001")!=dest.npos) {print("/cdcc channel #room");return;}
            if(op=="channel") {if(channel!=dest) minutes=0;channel=dest;print(channel);return;}
            if(!enabled || packs.empty()) {print("/cdcc on");return;}
            string body="CDCC "+std::to_string(packs.size());
            if(op=="plist") {
                for(auto& p:packs) {
                    auto item=" #"+std::to_string(p.id)+" "+p.name;
                    if(body.size()+item.size()>375) {body+=" ...";break;}
                    body+=item;
                }
            } else body+=jacce::irc::compose(" /ctcp ",owner," CDCC LIST");
            if(!send((useNotice || op=="notice"?"NOTICE ":"PRIVMSG ")+dest+" :"+body)) print("-");
            else if(echo) print(body);
            return;
        }
        if(jacce::irc::oneOf(op,"on\000off\000")) {
            enabled=op=="on";if(!enabled) {requests.clear();minutes=0;}
            print(op);return;
        }
        if(op=="list" || op.empty() || op=="stats") {
            print(string(enabled?"ON ":"OFF ")+std::to_string(packs.size())+" | QUEUE "+
                  std::to_string(requests.size())+" | SEND "+std::to_string(offers));
            if(op!="stats") for(auto& p:packs) print(label(p));
            return;
        }
        if(op=="queue") {
            unsigned n=0;
            for(auto i=requests.begin();i!=requests.end();++i) {
                ++n;
                if(lower(first)=="remove" && (index(args)==n || lower(args)==lower(i->nick))) {
                    requests.erase(i);print("-");return;
                }
                print(std::to_string(n)+" "+i->nick+" "+i->method+" #"+std::to_string(i->id));
            }
            if(!n) print("0");
            return;
        }
        if(args.size()>120 || args.find_first_of("\001\r\n")!=args.npos) {print("-");return;}
        if(op=="offer" && basenameOK(first) && packs.size()<16 && serial<65535) {
            for(auto& p:packs) if(lower(p.name)==lower(first)) {print(label(p));return;}
            Storage file;
            uint32_t size=0;
            bool ok=file.open(first,size);
            file.cancel();
            if(!ok || !size || size>limit) {print("SD / SIZE");return;}
            packs.push_back({++serial,first,args,size});print(label(packs.back()));return;
        }
        bool sending=jacce::irc::oneOf(op,"send\000tsend\000resend\000tresend\000resume\000");
        if(sending && !id) {id=index(args);args=first;}
        for(auto i=packs.begin();i!=packs.end();++i) if(i->id==id) {
            if(op=="doffer") {
                invalidate(id);
                packs.erase(i);if(packs.empty()) minutes=0;print("-");return;
            }
            if(jacce::irc::oneOf(op,"describe\000note\000")) {(op=="note"?i->note:i->description)=args;print(label(*i));return;}
            if(sending && valid(args)) {
                if(i->locked && (!i->key || std::none_of(requests.begin(),requests.end(),[&](auto& q){
                    return q.id==id && lower(q.nick)==lower(args);
                }))) {print("SECURE DENIED");return;}
                if(!peer.idle()) {print("BUSY");return;}
                peer.command((op=="resume"?string("send"):op)+" "+args+" "+i->name,now,ip,send,emit);
                if(!peer.idle()) {
                    peer.requireRate(minRate,minTime);
                    ++offers;
                    requests.erase(std::remove_if(requests.begin(),requests.end(),
                        [&](auto& r){return r.id==id && lower(r.nick)==lower(args);}),requests.end());
                }
                return;
            }
        }
        print("/cdcc offer file [text] | list | doffer #N | on | off | queue | send nick #N");
    }
};
}
