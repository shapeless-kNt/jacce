#pragma once
#include "Volumes.h"

namespace jacce::fw::drives {

// On this FAT volume the boot sector, both FATs and the root directory
// share page 0. Keep an atomic, bounded set of replacement sectors for
// that page. It is durable before WRITE10 succeeds. There is no timer,
// write-behind queue or assumption that the host will eject cleanly.
struct HeadPatch {
    static_assert(Page == 32 * Sector);
    static constexpr uint32_t Magic=0x3148504a;
    static constexpr size_t Header=12, Maximum=Page+Header;

    static uint32_t checksum(const uint8_t* p, size_t n) {
        uint32_t crc=0xffffffff;
        while (n--) {
            crc^=*p++;
            for (int i=0;i<8;++i) crc=(crc>>1) ^ ((0u-(crc&1u))&0xedb88320u);
        }
        return ~crc;
    }

    static size_t pack(uint8_t* out,const uint8_t* page,uint32_t mask) {
        std::memcpy(out,&Magic,4);
        std::memcpy(out+4,&mask,4);
        size_t used=8;
        for (unsigned i=0;i<32;++i) if (mask&(uint32_t(1)<<i)) {
            std::memcpy(out+used,page+i*Sector,Sector);
            used+=Sector;
        }
        const uint32_t crc=checksum(out,used);
        std::memcpy(out+used,&crc,4);
        return used+4;
    }

    // Validate the entire record before changing a single sector.
    static bool apply(const uint8_t* in,size_t length,uint8_t* page) {
        if (length<Header+Sector || length>Maximum) return false;
        uint32_t magic,mask,crc;
        std::memcpy(&magic,in,4);
        std::memcpy(&mask,in+4,4);
        std::memcpy(&crc,in+length-4,4);
        if (magic!=Magic || !mask || length!=Header+size_t(__builtin_popcount(mask))*Sector ||
            checksum(in,length-4)!=crc) return false;
        in+=8;
        for (unsigned i=0;i<32;++i) if (mask&(uint32_t(1)<<i)) {
            std::memcpy(page+i*Sector,in,Sector);
            in+=Sector;
        }
        return true;
    }
};

template<class Store>
bool replayHead(Store& store,const uint8_t* patch,size_t length,uint8_t* page) {
    // Replaying the same patch after a reset between save and remove is
    // idempotent. Never discard an unreadable or uncommitted record.
    return store.read(0,0,page,Page) && HeadPatch::apply(patch,length,page) &&
           store.save(0,page) && store.clearPatch();
}

// Cache clean pages in spare PSRAM only during a USB disk boot. Pin page
// zero. Other slots can be replaced without flushing or losing data.
template<class Store>
class DiskCache {
    static constexpr unsigned Slots=MaxSectors*Sector/Page;
    Store& store_;
    uint8_t* data_=nullptr;
    uint8_t* packed_=nullptr;
    uint16_t tags_[Slots]{};
    unsigned slots_=0;
    uint32_t headMask_=0;
    unsigned slot(unsigned page) const { return page ? 1+(page-1)%(slots_-1) : 0; }
public:
    explicit DiskCache(Store& store):store_(store) {}
    void start(uint8_t* pages,unsigned count,uint8_t* packed) {
        if (!pages || count<2 || count>Slots || !packed) return;
        data_=pages;
        slots_=count;
        packed_=packed;
    }
    bool read(unsigned page,size_t offset,void* out,size_t n) {
        if (!slots_) return store_.read(page,offset,out,n);
        const auto i=slot(page);
        auto* p=data_+i*Page;
        if (tags_[i]!=page+1) {
            tags_[i]=0;
            if (!store_.read(page,0,p,Page)) return false;
            tags_[i]=uint16_t(page+1);
        }
        std::memcpy(out,p+offset,n);
        return true;
    }
    bool save(unsigned page,const void* bytes) {
        if (!slots_) return store_.save(page,bytes);
        const auto i=slot(page);
        auto* p=data_+i*Page;
        const auto* src=static_cast<const uint8_t*>(bytes);
        const bool hit=tags_[i]==page+1;
        if (hit && std::memcmp(p,src,Page)==0) return true;
        if (page==0 && hit) {
            uint32_t mask=headMask_;
            for (unsigned k=0;k<32;++k) {
                if (std::memcmp(src+k*Sector,p+k*Sector,Sector)) mask|=uint32_t(1)<<k;
            }
            const auto used=HeadPatch::pack(packed_,src,mask);
            if (!store_.savePatch(packed_,used)) return false;
            headMask_=mask;
        } else {
            if (!store_.save(page,bytes)) return false;
        }
        std::memcpy(p,src,Page);
        tags_[i]=uint16_t(page+1);
        return true;
    }
    bool sync() {
        if (!headMask_) return true;
        if (!store_.save(0,data_) || !store_.clearPatch()) return false;
        headMask_=0;
        return true;
    }
};

} // namespace jacce::fw::drives
