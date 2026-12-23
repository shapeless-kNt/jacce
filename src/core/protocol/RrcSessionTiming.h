#pragma once
#include "RrcProofs.h"
#include <memory>
#include <new>

namespace handheld::rrc {
// Session.allow_send counts content, including commands carried as T_MSG.
// Keep radio retries with the same id outside the budget.
class ContentRate {
    static constexpr unsigned Capacity = 1024;
    std::unique_ptr<uint32_t[]> times;
    unsigned first=0, used=0, limit=192;
    uint64_t last=0;
public:
    void configure(uint32_t perMinute) {
        const uint64_t margin=uint64_t(perMinute ? perMinute : 240)*4/5;
        limit=margin>Capacity ? Capacity : margin ? unsigned(margin) : 1;
    }
    bool ready(uint64_t now) {
        if (now<last || now-last>60000) used=0;
        while (used && uint32_t(now)-times[first]>60000) {
            first=(first+1)%Capacity;
            --used;
        }
        if (!times) times.reset(new (std::nothrow) uint32_t[Capacity]);
        return times && used<limit;
    }
    void record(uint64_t now) {
        times[(first+used++)%Capacity]=uint32_t(now);
        last=now;
    }
};

class PendingPings {
    struct Entry { uint64_t at; uint8_t id[8]; };
    Entry entries[8]{};
    unsigned used=0;
    void remove(unsigned i) {
        --used;
        std::memmove(entries+i,entries+i+1,(used-i)*sizeof(Entry));
    }
public:
    void sent(const uint8_t id[8], uint64_t now) {
        if (used==8) remove(0);
        entries[used].at=now;
        std::memcpy(entries[used++].id,id,8);
    }
    bool match(const uint8_t* body,size_t size,uint64_t now,uint32_t& lag) {
        while (used && now-entries[0].at>120000) remove(0);
        if (!used) return false;
        unsigned i=0;
        // Only a non-byte body permits the legacy oldest-ping fallback.
        if (size && (*body>>5)==2) {
            proofs::Reader in{body,size};
            uint64_t length;
            if (!in.head(2,length) || length!=8 || in.left!=8) return false;
            while (i<used && std::memcmp(entries[i].id,in.p,8)) ++i;
            if (i==used) return false;
        }
        lag=uint32_t(now-entries[i].at);
        remove(i);
        return true;
    }
};
}
