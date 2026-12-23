#pragma once
#include <cstdint>
#include <string>
#include <cstring>

namespace jacce::irc {
// One user-requested PTR lookup. Only decode names within the reply.
// A DNS result is display text, never an identity or IRC command.
struct PtrQuery {
    std::string wire;
    void put(unsigned n) {wire+=char(n>>8);wire+=char(n);}
    void label(const std::string& s) {wire+=char(s.size());wire+=s;}
    void build(const uint8_t* bytes,bool ipv6,uint16_t id) {
        wire.clear();put(id);put(256);put(1);put(0);put(0);put(0);
        if(ipv6) {
            for(int i=15;i>=0;--i) {
                constexpr char digit[]="0123456789abcdef";
                label(std::string(1,digit[bytes[i]&15]));
                label(std::string(1,digit[bytes[i]>>4]));
            }
            label("ip6");
        } else {
            for(int i=3;i>=0;--i) label(std::to_string(bytes[i]));
            label("in-addr");
        }
        label("arpa");wire+=char(0);put(12);put(1);
    }
    static bool name(const uint8_t* p,size_t size,size_t& pos,std::string& out) {
        size_t at=pos,resume=0;
        for(unsigned steps=0;steps<128 && at<size;++steps) {
            unsigned n=p[at++];
            if(!n) {pos=resume?resume:at;return !out.empty();}
            if((n&192)==192) {
                if(at>=size) return false;
                size_t target=((n&63)<<8)|p[at++];
                if(target<12 || target>=at-2) return false;
                if(!resume) resume=at;
                at=target;continue;
            }
            if(n>63 || at+n>size || out.size()+n+(out.empty()?0:1)>253) return false;
            if(!out.empty()) out+='.';
            while(n--) {
                char c=char(p[at++]);
                if(c>='A' && c<='Z') c+='a'-'A';
                if(!(c>='a' && c<='z') && !(c>='0' && c<='9') && c!='-' && c!='_') return false;
                out+=c;
            }
        }
        return false;
    }
    std::string parse(const uint8_t* p,size_t size) const {
        if(wire.size()<17 || size<wire.size() || std::memcmp(p,wire.data(),2) ||
           (p[2]&0xfa)!=0x80 || (p[3]&15) || p[4] || p[5]!=1 ||
           std::memcmp(p+12,wire.data()+12,wire.size()-12)) return {};
        auto read=[&](size_t i){return unsigned(p[i])*256+p[i+1];};
        size_t pos=12;
        std::string owner;
        if(!name(p,size,pos,owner)) return {};
        pos+=4;
        for(unsigned n=read(6);n && pos<size;--n) {
            std::string key,result;
            if(!name(p,size,pos,key) || pos+10>size) return {};
            auto type=read(pos),cls=read(pos+2),len=read(pos+8);
            pos+=10;
            size_t end=pos+len;
            if(end>size) return {};
            if(key==owner && cls==1 && (type==12 || type==5)) {
                if(!name(p,size,pos,result) || pos!=end) return {};
                if(type==12) return result;
                owner=std::move(result);
            }
            pos=end;
        }
        return {};
    }
};
}
