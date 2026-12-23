#pragma once
#include "RrcTypes.h"
#include <cstring>

namespace handheld::rrc {

// Local to this Reticulum identity. Bookmarks and channel history do not
// imply membership. Keys stay in the existing sealed room preferences.
class Resume {
    struct Record {
        uint8_t magic[4]={'R','R','S',1};
        uint8_t local[16]{}, hub[16]{};
        char rooms[RoomCapacity][65]{};
        uint8_t checksum[4]{};
    } data_;
    static constexpr const char* path="/transport/rrc_resume.bin";
    bool dirty_=false, pending_=false, welcomed_=false;
    uint64_t retry_=0;
    static uint32_t checksum(const Record& r) {
        const auto* p=reinterpret_cast<const uint8_t*>(&r);
        uint32_t hash=2166136261u;
        for(size_t i=0;i<offsetof(Record,checksum);++i)hash=(hash^p[i])*16777619u;
        return hash;
    }
    bool active() const {
        for(auto b:data_.hub)if(b)return true;
        return false;
    }
public:
    template<class Flash> void load(Flash* flash,const uint8_t* local) {
        *this=Resume{};
        size_t n=0;
        if(flash && flash->exists(path) &&
           flash->readFileFully(path,reinterpret_cast<uint8_t*>(&data_),sizeof data_,n) &&
           n==sizeof data_ && !memcmp(data_.magic,"RRS\1",4) &&
           !memcmp(data_.local,local,16)) {
            const auto sum=checksum(data_);
            bool valid=true;
            for(unsigned i=0;i<4;i++)valid &= data_.checksum[i]==uint8_t(sum>>(8*i));
            for(const auto& room:data_.rooms)valid &= room[64]==0;
            if(valid){pending_=active();return;}
        }
        data_=Record{};
        memcpy(data_.local,local,16);
    }
    template<class Flash> bool flush(Flash* flash,uint64_t now,bool force) {
        if(!dirty_)return true;
        if(!flash||(!force&&now<retry_))return false;
        const auto sum=checksum(data_);
        for(unsigned i=0;i<4;i++)data_.checksum[i]=uint8_t(sum>>(8*i));
        if(!flash->writeAtomic(path,reinterpret_cast<const uint8_t*>(&data_),sizeof data_)){
            retry_=now+3000;
            return false;
        }
        dirty_=false;retry_=0;
        return true;
    }
    const uint8_t* pending() const { return pending_?data_.hub:nullptr; }
    const char* room(size_t n) const { return data_.rooms[n]; }
    void clear() {
        pending_=welcomed_=false;
        if(!active())return;
        memset(data_.hub,0,sizeof data_.hub);
        memset(data_.rooms,0,sizeof data_.rooms);
        dirty_=true;
    }
    void select(const uint8_t* hub) {
        pending_=false;
        if(memcmp(data_.hub,hub,16))clear();
    }
    // A selected destination survives a reboot while unreachable. Joining
    // rooms still requires confirmation by this hub after authentication.
    void request(const uint8_t* hub) {
        select(hub);
        welcomed_=false;
        if(!active()){memcpy(data_.hub,hub,16);dirty_=true;}
    }
    void welcomed(const uint8_t* hub) {
        request(hub);
        welcomed_=true;
    }
    bool contains(const char* name) const {
        for(const auto& room:data_.rooms)if(room[0]&&!strcmp(room,name))return true;
        return false;
    }
    // A replacement key in the pending write buffer is not durable yet.
    // Avoid replay of either an old key or a passwordless JOIN on power loss.
    void confirmed(const char* name,bool wanted,bool needsKey,bool stored) {
        membership(name,wanted && (!needsKey || stored));
    }
    void membership(const char* name,bool joined) {
        if(!active()||(joined&&!welcomed_)||!name||!*name||strlen(name)>64)return;
        char* freeSlot=nullptr;
        for(auto& room:data_.rooms){
            if(!strcmp(room,name)){
                if(!joined){memset(room,0,sizeof room);dirty_=true;}
                return;
            }
            if(!room[0]&&!freeSlot)freeSlot=room;
        }
        if(joined&&freeSlot){strcpy(freeSlot,name);dirty_=true;}
    }
};

// A TCP socket can be replaced without an observable offline interval.
struct TcpRoute {
    uint32_t generation=0;
    enum class Event { None, Lost, Ready };
    Event observe(uint32_t liveGeneration) {
        if(generation==liveGeneration)return Event::None;
        generation=liveGeneration;
        return generation?Event::Ready:Event::Lost;
    }
};
}
