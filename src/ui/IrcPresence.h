#pragma once
#include "IrcMatch.h"
#include "Irc.h"
#include <cstdint>

namespace jacce::irc {
// Own presence state separately for each network. Server MONITOR state is
// per connection, so re-subscribe after 001 and the new 005 advertisement.
struct Presence {
    struct Watch {string name; int state=-1;};
    std::vector<Watch> watched;
    string original,info;
    bool monitor=false,subscribed=false,waiting=false,manual=false,ctcp=false;
    uint32_t polled=0,replyAt=0,probeAt=0,reclaimAt=0;
    string probe,serverProbe,waitId,afterWait;
    uint32_t waitAt=0;
    uint32_t serverAt=0;
    bool replied=false;
    void reset(uint32_t now) {
        monitor=subscribed=waiting=manual=false;polled=reclaimAt=now;probe.clear();serverProbe.clear();waitId.clear();wipe(afterWait);
        for(auto& w:watched) w.state=-1;
    }
    string names(char separator) const {
        string list;
        for(auto& w:watched) { if(!list.empty()) list+=separator; list+=w.name; }
        return list;
    }
    template<class Send,class Emit>
    bool local(string line,const string& me,uint32_t now,Send send,Emit emit) {
        auto op=word(line);
        auto report=[&](string text){emit(Event{"","*** "+text});};
        if(op=="ctcp") {ctcp=line=="on";report(ctcp?"CTCP ON":"CTCP OFF");return true;}
        if(op=="info") { info=line.substr(0,128);report("USERINFO "+info);return true; }
        if(op=="orignick") {
            if(line=="-") original.clear();
            else if(token(line) && line.size()<=32 && line.find_first_of(",!*@#")==line.npos) original=line;
            report("ORIGNICK "+original);reclaimAt=now;
            return original.empty() || lower(original)==lower(me) || send("NICK "+original);
        }
        if(op=="wait") {
            if(!waitId.empty()) {report("WAIT BUSY");return true;}
            waitAt=now;waitId="bxw-"+std::to_string(now);afterWait=line;
            return send("PING "+waitId);
        }
        if(op=="sping") {
            if(line=="-clear") {serverProbe.clear();return true;}
            if(line=="." || line.empty()) line.clear();
            else if(!token(line)) return true;
            serverAt=now;
            serverProbe="bx-"+std::to_string(now);
            return send("PING "+serverProbe+(line.empty()?"":" "+line));
        }
        if(op=="ping") {
            if(!token(line) || line.find_first_of(",#!&+*?")!=line.npos) {report("/ping nick");return true;}
            probe=line;probeAt=now;
            return send(jacce::irc::compose("PRIVMSG ",line," :\001PING ")+std::to_string(now)+"\001");
        }
        if(op!="notify") return true;
        if(line.empty()) {
            string list;
            for(auto& w:watched) list+=string(w.state==1?"+":w.state==0?"-":"?")+w.name+" ";
            report("NOTIFY "+list);return true;
        }
        if(line=="-") { watched.clear(); return !monitor || send("MONITOR C"); }
        std::replace(line.begin(),line.end(),',',' ');
        string plus,minus;
        while(!line.empty()) {
            auto n=word(line);
            bool remove=n[0]=='-';
            if(remove || n[0]=='+') n.erase(0,1);
            if(!token(n) || n.size()>32 || n.find_first_of("*!@#&?")!=n.npos) continue;
            auto i=std::find_if(watched.begin(),watched.end(),[&](auto& w){return lower(w.name)==lower(n);});
            if(remove && i!=watched.end()) {watched.erase(i);minus+=(minus.empty()?"":",")+n;}
            if(!remove && i==watched.end() && watched.size()<32 && names(' ').size()+n.size()<390) {
                watched.push_back({n});plus+=(plus.empty()?"":",")+n;
            }
        }
        if(!monitor) { if(!waiting) polled=now-60000;return true; }
        if(!subscribed) return true;
        return (minus.empty() || send("MONITOR - "+minus)) && (plus.empty() || send("MONITOR + "+plus));
    }
    template<class Send>
    bool tick(const string& me,uint32_t now,Send send) {
        if(!waitId.empty() && now-waitAt>=30000) {waitId.clear();wipe(afterWait);}
        if(!original.empty() && lower(original)!=lower(me) && now-reclaimAt>=60000) {
            reclaimAt=now;return send("NICK "+original);
        }
        if(watched.empty()) return true;
        if(monitor) {
            if(subscribed) return true;
            subscribed=true;return send("MONITOR + "+names(','));
        }
        if(manual && now-polled<90000) return true;
        manual=false;
        if(now-polled<60000) return true;
        polled=now;waiting=true;
        return send("ISON "+names(' '));
    }
    template<class Send,class Emit>
    bool incoming(const Message& m,const string& me,uint32_t now,Send send,Emit emit) {
        if(m.batch) return false;
        if(m.verb=="pong" && !waitId.empty() && (m.body==waitId || m.args==waitId)) {
            bool ok=afterWait.empty() || send(afterWait);
            emit(Event{"",ok?"*** WAIT OK":"*** WAIT ERROR"});
            waitId.clear();wipe(afterWait);return true;
        }
        if(m.verb=="pong" && !serverProbe.empty() && (m.body==serverProbe || m.args==serverProbe)) {
            emit(Event{"",jacce::irc::compose("*** PING ",m.from," ")+std::to_string(now-serverAt)+" ms"});
            serverProbe.clear();return true;
        }
        if(m.verb=="005") {
            auto features=m.args;word(features);
            while(!features.empty()) {
                auto name=word(features);
                if(name=="MONITOR" || name.compare(0,8,"MONITOR=")==0) monitor=true;
                if(name=="-MONITOR") monitor=subscribed=false;
            }
        }
        if(m.verb=="421" && lower(m.args).find(" monitor")!=string::npos) monitor=subscribed=false;
        if(m.verb=="303" && manual) {manual=false;return false;}
        if(jacce::irc::oneOf(m.verb,"730\000731\000") || (m.verb=="303" && waiting)) {
            bool ison=m.verb=="303";
            string list=m.body;
            std::replace(list.begin(),list.end(),',',' ');
            string online=" ";
            while(!list.empty()) {
                auto n=word(list);
                online+=lower(n.substr(0,n.find('!')))+" ";
            }
            for(auto& w:watched) {
                bool found=online.find(" "+lower(w.name)+" ")!=string::npos;
                if(!found && !ison) continue;
                int next=found && m.verb!="731";
                if(ison && next!=w.state) emit(Event{"","*** NOTIFY "+w.name+(next?" +":" -")});
                w.state=next;
            }
            if(ison) {waiting=false;return true;}
        }
        if(m.body.size()<3 || m.body[0]!=1 || m.body.back()!=1 ||
           !token(m.from) || m.from.find_first_of(",#&!+*:")!=string::npos ||
           lower(m.args)!=lower(me)) return false;
        auto arg=m.body.substr(1,m.body.size()-2);
        auto op=lower(word(arg));
        if(m.verb=="notice" && op=="ping" && !probe.empty() &&
           lower(probe)==lower(m.from) && arg==std::to_string(probeAt)) {
            emit(Event{"",jacce::irc::compose("*** PING ",probe," ")+std::to_string(now-probeAt)+" ms"});
            probe.clear();return true;
        }
        if(!ctcp || m.verb!="privmsg" || (replied && now-replyAt<3000) ||
           arg.size()>128 || arg.find_first_of("\001\r\n")!=string::npos) return false;
        string answer;
        if(op=="ping") answer="PING"+(arg.empty()?"":" "+arg);
        if(op=="version") answer="VERSION BitchX (jacceOS)";
        if(jacce::irc::oneOf(op,"echo\000errmsg\000")) {
            size_t end=std::min<size_t>(60,arg.size());
            while(end && end<arg.size() && (static_cast<unsigned char>(arg[end])&192)==128) --end;
            answer=op=="echo"?"ECHO":"ERRMSG";
            if(end) answer+=" "+arg.substr(0,end);
        }
        if(op=="time") {
            auto wall=std::time(nullptr);
            char text[32];
            if(wall>0 && ctime_r(&wall,text)) {answer="TIME "+string(text);trim(answer);}
        }
        if(op=="clientinfo") {
            static constexpr struct {const char* name;const char* description;} commands[]={
                {"ACTION","describes an action"},{"DCC","direct client connections"},
                {"VERSION","shows client type, version and environment"},
                {"CLIENTINFO","gives information about available CTCP commands"},
                {"USERINFO","returns user settable information"},{"ERRMSG","returns error messages"},
                {"TIME","tells you the time on the user's host"},{"PING","returns the arguments it receives"},
                {"ECHO","returns the arguments it receives"}};
            answer="CLIENTINFO";
            auto name=lower(arg);
            for(auto& c:commands) {
                if(name.empty()) answer+=" "+string(c.name);
                else if(name==lower(c.name)) {answer+=" "+string(c.name)+" "+c.description;break;}
            }
            if(answer=="CLIENTINFO") answer=jacce::irc::compose("ERRMSG CLIENTINFO: ",arg," is not a valid function");
        }
        if(op=="userinfo" && !info.empty()) answer="USERINFO "+info;
        if(!answer.empty()) {
            replied=true;replyAt=now;
            send(jacce::irc::compose("NOTICE ",m.from," :\001",answer,"\001"));
        }
        return false;
    }
};
}
