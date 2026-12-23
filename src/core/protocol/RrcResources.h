#pragma once
#include "RrcProofs.h"
#include <memory>
#include <new>
#include "../util/DisplayName.h"

namespace handheld::rrc {
// Resource envelope metadata is part of the authenticated hub packet.
// Match the completed plaintext against the exact advertised length and digest.
struct TextOffers {
    struct Entry {
        uint8_t digest[32]{},key[16]{};
        uint64_t born=0;
        size_t size=0;
        uint8_t rid[32]{};
        size_t ridLength=0;
        bool latin1=false, show=false;
    };
    static constexpr unsigned Capacity=8;
    std::unique_ptr<Entry[]> slots;
    bool add(const uint8_t* data,size_t n,const uint8_t key[16],uint64_t now,size_t limit) {
        proofs::Reader in{data,n};
        uint64_t count,id,size;
        if(!in.head(5,count) || count>16) return false;
        unsigned seen=0;
        Entry offer;
        while(count--) {
            if(!in.head(0,id)) return false;
            if(id==4 && in.left && (*in.p>>5)==3) {
                if(!in.head(3,size) || size>in.left) return false;
                char enc[12]{};
                unsigned used=0;
                for(size_t i=0;i<size && used<sizeof enc-1;i++) {
                    const auto c=in.p[i];
                    if(c!='-' && c!='_' && c!=' ') enc[used++]=char(c>='A'&&c<='Z'?c+32:c);
                }
                offer.latin1=!strcmp(enc,"latin1") || !strcmp(enc,"iso88591") || !strcmp(enc,"l1");
                in.p+=size;in.left-=size;
                continue;
            }
            if(id>3) {if(!in.skip()) return false;continue;}
            unsigned bit=1u<<id;
            if(seen&bit) return false;
            seen|=bit;
            if(id==2) {
                if(!in.head(0,size) || !size || size>limit) return false;
                offer.size=size;
                continue;
            }
            if(!in.head(id==1?3:2,size) || !size || size>in.left) return false;
            if(id==0) {
                if(size>sizeof offer.rid) return false;
                memcpy(offer.rid,in.p,size);
                offer.ridLength=size;
            }
            if(id==1) offer.show=(size==4 && !memcmp(in.p,"motd",4)) || (size==6 && !memcmp(in.p,"notice",6));
            if(id==3) {
                if(size!=32) return false;
                memcpy(offer.digest,in.p,32);
            }
            in.p+=size;in.left-=size;
        }
        if(seen!=15 || in.left) return false;
        memcpy(offer.key,key,16);offer.born=now;
        if(!slots) slots.reset(new (std::nothrow) Entry[Capacity]{});
        if(!slots) return false;
        Entry* target=nullptr;
        for(unsigned i=0;i<Capacity;++i) {
            auto& o=slots[i];
            if(o.ridLength==offer.ridLength && !memcmp(o.rid,offer.rid,o.ridLength)) {
                target=&o;
                break;
            }
            if(!target || !o.size || (target->size && o.born<target->born)) target=&o;
        }
        *target=offer;
        return true;
    }
    Entry* find(size_t size,uint64_t now,const uint8_t* digest=nullptr) {
        if(!slots || !size) return nullptr;
        for(unsigned i=0;i<Capacity;++i) {
            auto& o=slots[i];
            if(o.size==size && now>=o.born && now-o.born<=60000 &&
               (!digest || !memcmp(o.digest,digest,32))) return &o;
        }
        return nullptr;
    }
};

// Return consumed wire bytes independently of output length. Never split a
// UTF-8 scalar, including replacement characters and Latin-1 expansion.
inline size_t resourceText(char* out,size_t cap,const uint8_t* src,size_t size,bool latin1) {
    if(!cap) return 0;
    size_t i=0,w=0;
    while(i<size && w<cap-1) {
        const auto c=src[i];
        if(c<32 || c==127 || (latin1 && c>=128 && c<160)) {
            if(c==10) out[w++]='\n';
            if(c==9 || c==13) out[w++]=' ';
            ++i;
            continue;
        }
        if(latin1 && c>=128) {
            if(cap-1-w<2) break;
            out[w++]=char(0xc0|(c>>6)); out[w++]=char(0x80|(c&63)); ++i;
            continue;
        }
        size_t n=handheld::displayNameCodepoint(reinterpret_cast<const char*>(src+i),size-i);
        if(!n) {
            if(cap-1-w<3) break;
            memcpy(out+w,"\xef\xbf\xbd",3); w+=3; ++i;
            continue;
        }
        if((c==0xc2 && src[i+1]<0xa0) || (c==0xe2 && src[i+1]==0x80 &&
             (src[i+2]==0x8b || src[i+2]==0x8c || src[i+2]==0x8e || src[i+2]==0x8f ||
              (src[i+2]>=0xaa && src[i+2]<=0xae))) ||
           (c==0xe2 && src[i+1]==0x81 && src[i+2]>=0xa0 && src[i+2]<=0xaf)) {
            i+=n; continue;
        }
        if(n>cap-1-w) break;
        memcpy(out+w,src+i,n);w+=n;i+=n;
    }
    out[w]=0;
    return i;
}
}
