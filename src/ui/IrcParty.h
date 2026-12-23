#pragma once
#include "IrcMatch.h"
#include "IrcCdcc.h"
namespace jacce::irc::dcc {

// File and chat sockets share the network worker, never the UI thread.
// Group traffic is opt-in per live chat. Party frames never enter the IRC command parser.
template<class Storage>
struct Party {
    static constexpr unsigned slots=4;
    Peer<Storage> file,download,chat[slots];
    Peer<Storage>* peerAt(unsigned i) {
        return i==0?&file:i==1?&download:&chat[i-2];
    }
    Catalog<Storage> catalog;
    bool xlink=false,bridge=false;
    uint32_t lastWho[slots]={};
    unsigned members() const {
        unsigned mask=0;
        for(unsigned i=0;i<slots;++i) if(chat[i].group && chat[i].connected()) mask|=1u<<i;
        return mask;
    }
    unsigned sharing=0;
    bool paired() const {
        auto mask=members();
        return mask && (mask&(mask-1));
    }
    void guardBridge() {
        if(bridge && sharing!=members()) bridge=false;
    }
    template<class Emit>
    void tick(uint32_t now,Emit emit) {
        guardBridge();
        // Use the same callback type for file and chat polling, so the
        // linker only needs one copy of the socket state machine.
        auto poll=[&](Peer<Storage>* peer) {
            peer->tick(now,[&](Event e){
            auto& c=*peer;
            if(c.group && !e.sender.empty()) {
                auto prefix=jacce::irc::compose("<",e.sender,"> clink_com ");
                if(e.text.compare(0,prefix.size(),prefix)==0) {
                    if(!xlink) return;
                    e.text=jacce::irc::compose("*** XLINK ",e.sender," ")+e.text.substr(prefix.size());
                } else {
                    auto start=jacce::irc::compose("<",e.sender,"> ");
                    if(e.text.compare(0,start.size(),start)==0) {
                        auto body=e.text.substr(start.size());
                        trim(body);
                        string recipient;
                        if(body==".quit") {c.group=false;bridge=false;}
                        else if(bridge && paired() && !body.empty() && body.find_first_of("\001\r\n")==body.npos) {
                            string frame;
                            if(body==".who" || body==".whom") {
                                auto& last=lastWho[peer-chat];
                                if(!last || now-last>=3000) {
                                    last=now?now:1;
                                    string list="[party]";
                                    for(auto& user:chat) if(user.group && user.connected()) list+=" "+user.name();
                                    c.relay(list);
                                }
                            } else if(body.compare(0,5,".act ")==0)
                                frame=jacce::irc::compose("* ",e.sender," ")+body.substr(5);
                            else if(body.compare(0,6,".cmsg ")==0) {
                                body.erase(0,6);
                                recipient=word(body);
                                if(!recipient.empty() && !body.empty()) frame=jacce::irc::compose("[PM ",e.sender,"] ",body);
                            } else if(body.find_first_of("./[<*!=:")!=0)
                                frame=jacce::irc::compose("[",e.sender,"] ",body);
                            if(!frame.empty()) for(auto& other:chat) {
                                if(&other==peer || !other.group || !other.connected()) continue;
                                if(!recipient.empty() && !other.matches(recipient)) continue;
                                if(!other.relay(frame)) emit(Event{"","*** DCC BRIDGE BUSY "+other.name()});
                            }
                        }
                    }
                }
            }
            emit(std::move(e));
            });
            guardBridge();
        };
        for(unsigned i=0;i<slots+2;++i) poll(peerAt(i));
    }
    template<class Send,class Emit>
    bool incoming(const Message& m,const string& me,uint32_t now,Send send,Emit emit) {
        if(m.batch) return false;
        if(catalog.incoming(m,me,now,send,emit) || file.control(m,me,now,send,emit) || download.control(m,me,now,send,emit)) return true;
        Offer offer;
        if(!offer.parse(m,me)) return false;
        if(!offer.chat) {
            if(download.idle()) return download.receive(m,me,now,emit);
            emit(Event{"","*** DCC GET BUSY "+m.from});return true;
        }
        for(auto& c:chat) if(c.matches(m.from)) return true;
        for(auto& c:chat) if(c.idle()) return c.receive(m,me,now,emit);
        emit(Event{"","*** DCC CHAT BUSY "+m.from});return true;
    }
    template<class Send,class Emit>
    void command(string line,const string& me,uint32_t now,uint32_t ip,Send send,Emit emit) {
        auto args=line;
        auto op=lower(word(args));
        auto print=[&](const string& text){emit(Event{"","*** DCC "+text});};
        if(op=="cdcc") {catalog.owner=me;catalog.local(args,file,now,ip,send,emit);return;}
        auto name=word(args);
        if(op=="ctoggle") {
            xlink=!xlink;
            print(xlink?"XLINK ON":"XLINK OFF");return;
        }
        if(op=="clink") {
            if(!Catalog<Storage>::valid(name) || args.find_first_of("\001\r\n")!=args.npos ||
               !send(jacce::irc::compose("PRIVMSG ",name," :\001XLINK")+(args.empty()?"":" "+args)+"\001")) print("/clink nick [text]");
            return;
        }
        if(jacce::irc::oneOf(op,"csay\000cwho\000cwhom\000cmsg\000cboot\000")) {
            string body;
            if(op=="csay" && !name.empty()) body=jacce::irc::compose("[",me,"@",me,"] ")+name+(args.empty()?"":" "+args);
            if(op=="cmsg" && Catalog<Storage>::valid(name) && !args.empty()) body=jacce::irc::compose(".cmsg ",name," ",args);
            if(op=="cboot" && Catalog<Storage>::valid(name)) body=jacce::irc::compose(".boot ",me," ",name," ")+(args.empty()?me:args);
            if(jacce::irc::oneOf(op,"cwho\000cwhom\000")) body=op=="cwho"?".who":".whom";
            if(body.empty() || body.size()>510 || body.find_first_of("\001\r\n")!=body.npos) {print("/help dcc");return;}
            unsigned count=0;
            if(op=="cmsg") {
                for(auto& c:chat) if(c.group && c.matches(name)) {
                    c.command("msg "+c.name()+" "+args,now,ip,send,emit);return;
                }
                if(paired()) {print("/dcc msg nick text");return;}
            }
            for(auto& c:chat) if(c.group) {
                if(jacce::irc::oneOf(op,"cwho\000cwhom\000")) print(c.name());
                c.command("msg "+c.name()+" "+body,now,ip,send,emit);++count;
            }
            if(!count) print("/dcc party nick");
            return;
        }
        if(jacce::irc::oneOf(op,"list\000status\000") || op.empty()) {
            bool any=false;
            for(unsigned i=0;i<slots+2;++i) {
                auto* c=peerAt(i);
                if(c->idle() || (!name.empty() && !c->matches(name))) continue;
                c->command("list",now,ip,send,emit);any=true;
            }
            if(!any) print("-");
            return;
        }
        if(op=="bridge") {
            if(name=="off" || !paired()) bridge=false;
            else if(name=="on") {bridge=true;sharing=members();}
            print(bridge?"BRIDGE ON":"BRIDGE OFF");return;
        }
        if(op=="party") {
            for(auto& c:chat) if(c.matches(name) && c.connected()) {
                c.group=args!="off";guardBridge();
                c.command("msg "+name+(c.group?" .chat":" .quit"),now,ip,send,emit);
                return;
            }
            print("/dcc chat nick");return;
        }
        bool shared=jacce::irc::oneOf(op,"accept\000reject\000close\000");
        if(shared) {
            Peer<Storage>* choice=nullptr;
            auto kind=lower(args);
            for(unsigned i=0;i<slots+2;++i) {
                auto* peer=peerAt(i);
                if(peer->idle() || (!name.empty() && !peer->matches(name))) continue;
                bool isChat=peer!=&file && peer!=&download;
                if(!kind.empty() && kind!=(isChat?"chat":peer==&file?"send":"get") &&
                   !(kind=="file" && !isChat)) continue;
                if(choice) {print(jacce::irc::compose("/dcc ",op," nick [chat|send|get]"));return;}
                choice=peer;
            }
            if(!choice) {print("/dcc list");return;}
            if(choice->group) bridge=false;
            choice->command(op+" "+choice->name(),now,ip,send,emit);return;
        }
        if(jacce::irc::oneOf(op,"msg\000action\000chat\000dcx\000")) {
            for(auto& c:chat) if(!c.idle() && (name.empty() || c.matches(name))) {
                c.command(line,now,ip,send,emit);return;
            }
            if(op=="chat") {
                for(auto& c:chat) if(c.idle()) {c.command(line,now,ip,send,emit);return;}
                print("CHAT BUSY");return;
            }
            print("/dcc list");return;
        }
        auto& peer=(jacce::irc::oneOf(op,"get\000tget\000resume\000reget\000treget\000rename\000dcg\000"))?download:file;
        peer.command(line,now,ip,send,emit);
    }
};
}
