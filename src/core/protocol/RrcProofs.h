#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace handheld::rrc::proofs {
// Preserve capabilities 0..2. Keep echo enabled for hubs without proofs.
// Envelope body format 2 accepts a pre-encoded, validated CBOR value.
inline constexpr uint8_t greeting[] = {
    0xa3, 0, 0x66,'b','i','t','c','h','r',
    1,0x6d,'1','.','5','.','0','-','j','a','c','c','e','O','S',
    2,0xa5,0,0xf5,1,0xf5,2,0xf5,0x18,65,0xf5,0x18,66,0xf5
};

// Inspect only the validated WELCOME body. Unknown or ambiguous extensions
// disable retry. Never infer support from byte patterns inside text fields.
struct Reader {
    const uint8_t* p;
    size_t left;
    bool head(unsigned major,uint64_t& value) {
        if(!left || (*p>>5)!=major) return false;
        unsigned ai=*p++&31; --left;
        if(ai<24) { value=ai; return true; }
        if(ai>27) return false;
        unsigned n=1u<<(ai-24);
        if(n>left) return false;
        left-=n; value=0;
        while(n--) value=value*256+*p++;
        return true;
    }
    bool skip(unsigned depth=0) {
        if(!left || depth>5) return false;
        unsigned kind=*p>>5;
        uint64_t n;
        if(!head(kind,n)) return false;
        if(kind==2 || kind==3) {
            if(n>left) return false;
            p+=size_t(n); left-=size_t(n);
        } else if(kind==4 || kind==5) {
            if(n>left) return false;
            for(;n;--n) if(!skip(depth+1) || (kind==5 && !skip(depth+1))) return false;
        } else if(kind==6) return false;
        return true;
    }
};
inline bool negotiated(const uint8_t* data,size_t length) {
    Reader in{data,length};
    uint64_t entries,key,fields,field;
    if(!in.head(5,entries)) return false;
    bool seen=false, enabled=false;
    for(;entries;--entries) {
        if(!in.head(0,key)) return false;
        if(key!=2) { if(!in.skip()) return false; continue; }
        if(seen || !in.head(5,fields)) return false;
        seen=true;
        for(;fields;--fields) {
            if(!in.head(0,field)) return false;
            if(field==65) {
                if(enabled || !in.left || *in.p!=0xf5) return false;
                enabled=true;
            }
            if(!in.skip()) return false;
        }
    }
    return !in.left && enabled;
}
inline uint32_t timeout(double seconds) {
    if(!(seconds>0.66666667)) return 4000;
    return seconds>=25.0/6 ? 25000 : uint32_t(seconds*6000);
}
struct Pending {
    uint8_t hashes[2][32]{};
    bool sent[2]{}, retried=false;
    unsigned attempt() const { return retried?1:0; }
    bool matches(const uint8_t* hash) const {
        for(unsigned i=0;i<2;++i) if(sent[i] && !std::memcmp(hash,hashes[i],32)) return true;
        return false;
    }
    bool retry() {
        if(!sent[0] || retried) return false;
        retried=true;
        return true;
    }
};
}
