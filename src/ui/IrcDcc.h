#pragma once
#include "IrcMatch.h"
#include "Irc.h"
#include <cerrno>
#include <cstdint>
#include <fcntl.h>
#ifdef ESP_PLATFORM
#include <lwip/sockets.h>
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif

namespace jacce::irc::dcc {
constexpr uint32_t limit=64u*1024*1024;
inline bool basenameOK(const string& s) {
    return !s.empty() && s.size()<=80 && s[0]!='.' && s.back()!='.' && s[0]!=' ' && s.back()!=' ' &&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._- ")==s.npos;
}
inline string quotedName(const string& s) {
    return s.find(' ')==s.npos?s:"\""+s+"\"";
}
inline string takeName(string& s) {
    if(s[0]!='"') return word(s);
    auto end=s.find('"',1);
    if(end==s.npos || (end+1<s.size() && s[end+1]!=' ')) return {};
    auto name=s.substr(1,end-1);
    s.erase(0,end+1);trim(s);
    return name;
}
inline uint32_t number(const string& s) {
    if(s.empty() || s.size()>10) return 0;
    uint64_t n=0;
    for(char c:s) { if(c<'0'||c>'9') return 0; n=n*10+c-'0'; }
    return n<=UINT32_MAX?uint32_t(n):0;
}
inline string endpoint(uint32_t address,uint16_t port) {
    return std::to_string(address>>24)+"."+std::to_string((address>>16)&255)+"."+
        std::to_string((address>>8)&255)+"."+std::to_string(address&255)+":"+std::to_string(port);
}
// Transfer record layout uses a uint16 tag, endian flag, alignment and uint32 offset.
// Encode explicitly so the ABI of the host running the simulator never leaks on wire.
inline string resendHeader(uint32_t offset) {
    string b("\xab\xfe\x01\0",4);
    for(unsigned i=0;i<4;++i) b+=char(offset>>(8*i));
    return b;
}
inline bool resendOffset(const string& b,uint32_t size,uint32_t& offset) {
    if(b.size()!=8 || (b[2]!=0 && b[2]!=1)) return false;
    bool little=b[2]==1;
    if(uint8_t(b[little?1:0])!=0xfe || uint8_t(b[little?0:1])!=0xab) return false;
    uint32_t result=0;
    for(int i=0;i<4;++i) result=(result<<8)|uint8_t(b[little?7-i:4+i]);
    if(result>=size) return false;
    offset=result;return true;
}
struct Offer {
    string peer,name;
    uint32_t address=0,size=0,port=0;
    bool chat=false,turbo=false,resend=false;
    bool parse(const Message& m,const string& nick) {
        if(m.verb!="privmsg" || lower(m.args)!=lower(nick) || !token(m.from) ||
           m.body.size()<10 || m.body.back()!=1 || lower(m.body.substr(0,5))!="\001dcc ") return false;
        string body=m.body.substr(5,m.body.size()-6);
        auto kind=lower(word(body));
        chat=kind=="chat";
        turbo=jacce::irc::oneOf(kind,"tsend\000tresend\000");
        resend=jacce::irc::oneOf(kind,"resend\000tresend\000");
        if(!chat && !turbo && !resend && kind!="send") return false;
        name=takeName(body);
        if(!basenameOK(name) || (chat && lower(name)!="chat")) return false;
        address=number(word(body)); port=number(word(body));
        size=chat?0:number(word(body));
        peer=m.from;
        return body.empty() && (address>>24)!=0 && (address>>24)<224 &&
            port>=1024 && port<=65535 && (chat || (size && size<=limit));
    }
};
inline bool blocked() { return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR; }
inline bool nonblocking(int fd) { return fcntl(fd,F_SETFL,O_NONBLOCK)==0; }

// Only the connection's worker owns these descriptors. A partial write,
// delayed acknowledgement or slow peer must never stall IRC PING handling.
template<class Storage>
class Peer {
    enum Phase { Idle, Offered, Resume, Listening, Authorize, Connecting, Live, Header } phase=Idle;
    int fd=-1;
    Offer offer;
    Storage files;
    uint32_t activeAt=0, count=0, acked=0;
    string pending, incoming,saveAs;
    bool sending=false;
    uint32_t rateStart=0,rateBase=0,minBytes=0,grace=0;
    void reset() {
        if(fd>=0) ::close(fd);
        fd=-1; files.cancel(); phase=Idle; offer={}; count=acked=0;
        pending.clear(); incoming.clear();saveAs.clear(); sending=false;group=false;minBytes=grace=0;
    }
    template<class Emit> void report(Emit emit,const string& note) const {
        emit(Event{"",jacce::irc::compose("*** DCC ",offer.peer," ",note)});
    }
    template<class Emit> void end(Emit emit,const string& note) { report(emit,note); reset(); }
    void acknowledge() {
        uint32_t n=htonl(offer.resend?count-rateBase:count);
        pending.assign(reinterpret_cast<const char*>(&n),4);
    }
    template<class Emit> void dial(uint32_t now,Emit emit) {
            fd=::socket(AF_INET,SOCK_STREAM,0);
            sockaddr_in dest{}; dest.sin_family=AF_INET;
            dest.sin_addr.s_addr=htonl(offer.address); dest.sin_port=htons(offer.port);
            if(fd<0 || !nonblocking(fd) ||
               (::connect(fd,reinterpret_cast<sockaddr*>(&dest),sizeof dest)<0 && errno!=EINPROGRESS)) {
                end(emit,"CONNECT ERROR");return;
            }
            phase=Connecting; activeAt=now; return;
    }
    string handshake(const string& op) const {
        return jacce::irc::compose("PRIVMSG ",offer.peer," :\001DCC ",op," ")+quotedName(offer.name)+" "+std::to_string(offer.port)+" "+std::to_string(count)+"\001";
    }
public:
    bool group=false;
    bool relay(const string& line) {
        if(!group || !connected() || line.size()>510 || pending.size()+line.size()+2>2048 ||
           line.find_first_of("\r\n\001")!=line.npos) return false;
        pending+=line+"\r\n";return true;
    }
    const string& name() const {return offer.peer;}
    bool matches(const string& nick) const {return !idle() && lower(nick)==lower(offer.peer);}
    void requireRate(uint32_t bytes,uint32_t seconds) {
        minBytes=bytes;grace=seconds*1000;
    }
    string status(uint32_t now) const {
        static constexpr const char* names[]={"IDLE","OFFER","RESUME","LISTEN","ACCEPT","CONNECT","LIVE","HEADER"};
        if(phase==Idle) return "-";
        string text=string(names[phase])+" "+(offer.chat?"CHAT":offer.resend?(sending?(offer.turbo?"TRESEND":"RESEND"):(offer.turbo?"TREGET":"REGET")):offer.turbo?(sending?"TSEND":"TGET"):sending?"SEND":"GET");
        if(offer.chat) return text;
        uint32_t done=sending?acked:count;
        text+=" "+quotedName(offer.name)+(saveAs.empty()?"":" -> "+quotedName(saveAs))+" "+std::to_string(done)+"/"+std::to_string(offer.size);
        if(phase==Live && offer.size) {
            uint32_t elapsed=now-rateStart;
            uint32_t rate=elapsed?uint32_t(std::min<uint64_t>(UINT32_MAX,uint64_t(done-rateBase)*1000/elapsed)):0;
            text+=" "+std::to_string(uint64_t(done)*100/offer.size)+"% "+std::to_string(rate)+" B/s";
            if(rate) text+=" ETA "+std::to_string((offer.size-done)/rate)+"s";
        }
        return text;
    }
    bool connected() const {return phase==Live;}
    bool idle() const {return phase==Idle;}
    Peer()=default;
    Peer(const Peer&)=delete;
    Peer& operator=(const Peer&)=delete;
    ~Peer(){reset();}
    template<class Send,class Emit>
    bool control(const Message& m,const string& me,uint32_t now,Send send,Emit emit) {
        if((phase!=Listening && phase!=Resume) || offer.resend || offer.chat || m.batch || m.verb!="privmsg" ||
           lower(m.from)!=lower(offer.peer) || lower(m.args)!=lower(me) ||
           m.body.size()<10 || m.body.back()!=1 || lower(m.body.substr(0,5))!="\001dcc ") return false;
        string body=m.body.substr(5,m.body.size()-6);
        auto op=lower(word(body));
        if(op!="resume" && op!="accept") return false;
        if(takeName(body)!=offer.name || number(word(body))!=offer.port) return true;
        uint32_t offset=number(body);
        if(!offset || offset>=offer.size) return true;
        if(phase==Listening && op=="resume" && !count) {
            if(!files.seek(offset)) {end(emit,"SD ERROR");return true;}
            count=acked=offset;activeAt=now;
            if(!send(handshake("ACCEPT"))) end(emit,"IRC ERROR");
        } else if(phase==Resume && op=="accept" && offset==count) dial(now,emit);
        return true;
    }
    template<class Emit>
    bool receive(const Message& m,const string& nick,uint32_t now,Emit emit) {
        Offer request;
        if(!request.parse(m,nick)) return false;
        if(phase!=Idle) return true;
        offer=request; phase=Offered; activeAt=now;
        report(emit,(offer.turbo?"TSEND ":"")+offer.name+" "+std::to_string(offer.size)+" "+endpoint(offer.address,offer.port)+
            " /dcc "+(offer.chat?"chat ":offer.resend?"reget ":"get ")+offer.peer+" | /dcc reject");
        return true;
    }
    template<class Send,class Emit>
    void command(string args,uint32_t now,uint32_t localAddress,Send sendIrc,Emit emit) {
        auto op=lower(word(args));
        bool turbo=jacce::irc::oneOf(op,"tsend\000tresend\000");
        bool resend=jacce::irc::oneOf(op,"resend\000tresend\000");
        if(turbo || resend) op="send";
        if(op=="treget" && offer.turbo) op="reget";
        if(op=="tget" && offer.turbo) op="get";
        string nick=word(args);
        bool same=lower(nick)==lower(offer.peer);
        if(op.empty() || op=="list") {
            report(emit,status(now));
            return;
        }
        if(!args.empty() && args[0]=='"' && (jacce::irc::oneOf(op,"send\000resume\000get\000reget\000rename\000"))) {
            string value=takeName(args);
            if(!args.empty() || !basenameOK(value)) {report(emit,"/dcc list");return;}
            args=std::move(value);
        }
        if(op=="rename") {
            if(phase==Offered && same && !offer.chat && basenameOK(args)) {
                saveAs=args;report(emit,status(now));
            } else report(emit,"/dcc rename nick file");
            return;
        }
        if(jacce::irc::oneOf(op,"dcg\000dcs\000dcx\000")) {
            if((nick.empty() || same) && phase!=Idle &&
               (op=="dcx"?offer.chat:!offer.chat && (op=="dcs")==sending)) end(emit,"CLOSE");
            else report(emit,"-");
            return;
        }
        if(jacce::irc::oneOf(op,"close\000reject\000")) { end(emit,"CLOSE"); return; }
        if((jacce::irc::oneOf(op,"msg\000action\000")) && phase==Live && offer.chat && same && !args.empty()) {
            if(op=="action") args=jacce::irc::compose("\001ACTION ",args,"\001");
            if(pending.size()+args.size()>2048 || args.find_first_of("\r\n")!=args.npos) {report(emit,"BUSY");return;}
            pending+=args+"\r\n";
            emit(Event{"="+offer.peer,"> "+args}); return;
        }
        if(op=="accept" && same && phase==Authorize) {
            rateStart=activeAt=now;rateBase=acked;phase=offer.resend?Header:Live;report(emit,"OK");return;
        }
        if(phase==Offered && same && !offer.chat && (jacce::irc::oneOf(op,"resume\000reget\000")) &&
           (args.empty() || args==offer.name)) {
            if(!files.resume(saveAs.empty()?offer.name:saveAs,offer.size,count)) {report(emit,"SD / .part");return;}
            if(offer.resend) {
                pending=resendHeader(count);dial(now,emit);return;
            }
            phase=Resume;activeAt=now;
            if(!sendIrc(handshake("RESUME"))) end(emit,"IRC ERROR");
            return;
        }
        if(phase==Offered && same && !offer.resend && ((op=="chat" && offer.chat) ||
            (op=="get" && !offer.chat && (args.empty() || args==offer.name)))) {
            if(!offer.chat && !files.create(saveAs.empty()?offer.name:saveAs,offer.size)) {report(emit,"SD / EXISTS | /dcc resume "+offer.peer);return;}
            dial(now,emit); return;
        }
        if(phase!=Idle || (op!="chat" && op!="send") || !token(nick) ||
           nick.find_first_of(",#!&+*?")!=nick.npos || !localAddress) {report(emit,"/dcc list");return;}
        offer.peer=nick; offer.resend=resend;offer.turbo=turbo;offer.chat=op=="chat"; offer.name=offer.chat?"chat":args;
        if(!offer.chat && (!basenameOK(args) || !files.open(args,offer.size) || !offer.size || offer.size>limit)) {
            end(emit,"SD / SIZE");return;
        }
        fd=::socket(AF_INET,SOCK_STREAM,0);
        sockaddr_in local{}; local.sin_family=AF_INET; local.sin_addr.s_addr=htonl(localAddress);
        socklen_t len=sizeof local;
        if(fd<0 || !nonblocking(fd) || ::bind(fd,reinterpret_cast<sockaddr*>(&local),len)<0 ||
           ::listen(fd,1)<0 || ::getsockname(fd,reinterpret_cast<sockaddr*>(&local),&len)<0) {
            end(emit,"LISTEN ERROR");return;
        }
        offer.port=ntohs(local.sin_port);
        string line=jacce::irc::compose("PRIVMSG ",nick," :\001DCC ")+(offer.chat?"CHAT ":offer.resend?(offer.turbo?"TRESEND ":"RESEND "):offer.turbo?"TSEND ":"SEND ")+quotedName(offer.name)+" "+
            std::to_string(localAddress)+" "+std::to_string(ntohs(local.sin_port))+
            (offer.chat?"":" "+std::to_string(offer.size))+"\001";
        if(!sendIrc(line)) {end(emit,"IRC ERROR");return;}
        activeAt=now; sending=true; phase=Listening; report(emit,"LISTEN");
    }
    template<class Emit>
    void tick(uint32_t now,Emit emit) {
        if(phase==Idle) return;
        if((phase!=Live || !offer.chat) && now-activeAt>90000) {end(emit,"TIMEOUT");return;}
        if(phase==Offered || phase==Resume || phase==Authorize) return;
        if(phase==Listening) {
            sockaddr_in addr{}; socklen_t len=sizeof addr;
            int other=::accept(fd,reinterpret_cast<sockaddr*>(&addr),&len);
            if(other<0) { if(!blocked()) end(emit,"ACCEPT ERROR"); return; }
            ::close(fd); fd=other;
            if(!nonblocking(fd)) {end(emit,"IO ERROR");return;}
            phase=Authorize; activeAt=now;
            report(emit,endpoint(ntohl(addr.sin_addr.s_addr),ntohs(addr.sin_port))+" /dcc accept "+offer.peer);
            return;
        }
        if(phase==Connecting) {
            fd_set out; FD_ZERO(&out); FD_SET(fd,&out); timeval tv{};
            int ready=::select(fd+1,nullptr,&out,nullptr,&tv);
            if(!ready) return;
            int error=0; socklen_t len=sizeof error;
            if(ready<0 || ::getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&len)<0 || error) {
                end(emit,"CONNECT ERROR");return;
            }
            rateStart=activeAt=now;rateBase=count;phase=Live;report(emit,"OK");
        }
        char block[1024];
        if(phase==Header) {
            int n=::recv(fd,block,8-incoming.size(),0);
            if(n<0 && blocked()) return;
            if(n<=0) {end(emit,"RESEND CLOSE");return;}
            incoming.append(block,n);
            if(incoming.size()<8) return;
            uint32_t offset=0;
            if(!resendOffset(incoming,offer.size,offset) || !files.seek(offset)) {
                end(emit,"RESEND ERROR");return;
            }
            incoming.clear();count=acked=rateBase=offset;rateStart=activeAt=now;phase=Live;
        }
        if(sending && !offer.chat && minBytes && now-rateStart>=grace &&
           uint64_t(acked-rateBase)*1000<uint64_t(minBytes)*(now-rateStart)) {
            end(emit,"MINSPEED");return;
        }
        // DCC acknowledgements are cumulative. Bound unacknowledged bytes,
        // keeping a single pending block even on slow or saturated links.
        if(sending && !offer.chat && pending.empty() && count-acked<8192 && count<offer.size) {
            size_t want=std::min<size_t>({sizeof block,offer.size-count,8192-(count-acked)});
            if(!files.read(block,want)) {end(emit,"SD ERROR");return;}
            pending.assign(block,want); count+=want;
        }
        if(!pending.empty()) {
            int n=::send(fd,pending.data(),pending.size(),0);
            if(n<0 && blocked()) return;
            if(n<=0) {end(emit,"WRITE ERROR");return;}
            activeAt=now; pending.erase(0,n);
            if(!pending.empty()) return;
        }
        // TDCC relies on TCP flow control. Count only complete socket writes.
        if(offer.turbo && sending) {
            acked=count;
            if(count==offer.size) end(emit,"TSEND TCP OK");
            return;
        }
        if(!offer.chat && !sending && count==offer.size) {end(emit,"GET OK");return;}
        int n=::recv(fd,block,sizeof block,0);
        if(n<0 && blocked()) return;
        if(n<=0) {end(emit,"CLOSE");return;}
        activeAt=now;
        if(offer.chat) {
            for(int i=0;i<n;++i) {
                if(block[i]=='\n') {
                    if(incoming.size()>=9 && incoming.compare(0,8,"\001ACTION ")==0 && incoming.back()==1)
                        emit(Event{"="+offer.peer,jacce::irc::compose("* ",offer.peer," ")+incoming.substr(8,incoming.size()-9),offer.peer});
                    else if(!incoming.empty()) emit(Event{"="+offer.peer,jacce::irc::compose("<",offer.peer,"> ",incoming),offer.peer});
                    incoming.clear();
                } else if(block[i]!='\r' && block[i] && incoming.size()<510) incoming+=block[i];
            }
        } else if(sending) {
            incoming.append(block,n);
            while(incoming.size()>=4) {
                uint32_t value; memcpy(&value,incoming.data(),4); incoming.erase(0,4);
                value=ntohl(value);
                if(offer.resend) {
                    if(value>offer.size-rateBase) {end(emit,"ACK ERROR");return;}
                    value+=rateBase;
                }
                if(value<acked || value>count) {end(emit,"ACK ERROR");return;}
                acked=value;
            }
            if(acked==offer.size) end(emit,"SEND OK");
        } else {
            if(uint32_t(n)>offer.size-count || !files.write(block,n)) {end(emit,"SIZE / SD ERROR");return;}
            count+=n;
            if(count==offer.size && !files.commit()) {end(emit,"SD ERROR");return;}
            if(!offer.turbo) acknowledge();
            else if(count==offer.size) end(emit,"GET OK");
        }
    }
};
}
