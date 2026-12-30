#include "../ui/Irc.h"

namespace jacce::irc {

// The socket worker and local UI both call this parser. Compile its string
// and event cleanup once with the same exception support as the worker.
bool Session::parse(const Message& m,const Delivery& io) {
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

} // namespace jacce::irc
