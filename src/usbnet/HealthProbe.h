#pragma once
#include <cstdint>
#include <cstring>

namespace jacce::fw::usbserial {
// The two aggregate probes work on a retained session. UTC commands also
// require an unlocked owner for the whole line and a fresh RX boundary.
class Probe {
    char buf[21]{};
    unsigned n=0;
    uint32_t last=0,session_=0,started_=0,epoch_=0;
    bool sent=false,clockReady_=false;
public:
    enum Op {None, Health, Rss, Clock, SetClock};
    void reset(){n=0;session_=0;clockReady_=false;epoch_=0;}
    void beginFrame(uint32_t session,bool owner,bool buffered) {
        if (session_!=session) { reset();session_=session; }
        if (!owner || !session) clockReady_=false;
        // Never reinterpret queued bytes or a pending prefix as a clock
        // request after a lock, configuration handoff or cable change.
        else if (!buffered && !n) clockReady_=true;
    }
    uint32_t epoch() const { return epoch_; }
    Op push(int c,uint32_t now){
        if(c!='\n'&&c!='\r'){
            if(!n)started_=now;
            if(c<32 || c>126 || n>=sizeof buf-1)n=sizeof buf;
            else buf[n++]=char(c);
            return None;
        }
        const auto len=n;n=0;
        if(!len || len>=sizeof buf || (sent&&uint32_t(now-last)<1000u))return None;
        buf[len]=0;
        auto op=std::strcmp(buf,"JACCE5 STATUS")==0?Health:std::strcmp(buf,"JACCE5 RSS")==0?Rss:None;
        if(clockReady_ && uint32_t(now-started_)<=2000u) {
            if(!std::strcmp(buf,"clock")) op=Clock;
            if(len==20 && !std::memcmp(buf,"clock set ",10)) {
                uint64_t value=0;
                for(unsigned i=10;i<len;i++){
                    if(buf[i]<'0' || buf[i]>'9')return None;
                    value=value*10+unsigned(buf[i]-'0');
                }
                // UTC from 2026 through 2037, within the device clock range.
                if(value<1767225600 || value>2145916799)return None;
                epoch_=uint32_t(value);
                op=SetClock;
            }
        }
        if(op!=None){sent=true;last=now;}
        return op;
    }
};
}
