#pragma once
#include <cstdint>
#include <cstring>

namespace jacce::fw::usbserial {
// No console, arbitrary AT, identifiers, settings, network addresses or
// persistent actions. Discard overflow through EOL, including valid suffixes.
class Probe {
    char buf[16]{};
    unsigned n=0;
    uint32_t last=0;
    bool sent=false;
public:
    enum Op {None, Health, Rss};
    void reset(){n=0;}
    Op push(int c,uint32_t now){
        if(c!='\n'&&c!='\r'){
            if(c<32 || c>126 || n>=sizeof buf-1)n=sizeof buf;
            else buf[n++]=char(c);
            return None;
        }
        auto len=n;reset();
        if(!len || len>=sizeof buf || (sent&&uint32_t(now-last)<1000u))return None;
        buf[len]=0;
        auto op=std::strcmp(buf,"JACCE5 STATUS")==0?Health:std::strcmp(buf,"JACCE5 RSS")==0?Rss:None;
        if(op!=None){sent=true;last=now;}
        return op;
    }
};
}
