#include "DiskCache.h"
#include <cassert>
#include <array>
#include <cstdio>
#include <map>
#include <vector>

using namespace jacce::fw::drives;
struct Store {
    std::map<unsigned,std::array<uint8_t,Page>> pages;
    bool writable=true, canClear=true;
    std::vector<uint8_t> patch;
    unsigned reads=0, saves=0;
    bool savePatch(const void* data,size_t n) {
        if (!writable) return false;
        const auto* p=static_cast<const uint8_t*>(data);
        patch.assign(p,p+n);
        return true;
    }
    bool clearPatch() {
        if (!canClear) return false;
        patch.clear();
        return true;
    }
    bool read(unsigned i,size_t offset,void* out,size_t n) {
        ++reads;
        assert(offset+n<=Page);
        const auto page=pages.find(i);
        if (page==pages.end()) std::memset(out,0,n);
        else std::memcpy(out,page->second.data()+offset,n);
        return true;
    }
    bool save(unsigned i,const void* bytes) {
        if (!writable) return false;
        ++saves;
        std::memcpy(pages[i].data(),bytes,Page);
        return true;
    }
};
static Store store;
static uint8_t scratch[Page];
static bool synced=false;
static bool io(bool write,uint32_t sector,uint8_t* b,uint32_t n) {
    return transferPages(store,scratch,MaxSectors,write,sector,b,n);
}

static void testCache() {
    Store base;
    DiskCache<Store> cache(base);
    std::vector<uint8_t> psram(3*Page), packed(HeadPatch::Maximum);
    std::vector<uint8_t> data(4*Page),out(data.size());
    cache.start(psram.data(),3,packed.data());
    for (unsigned i=0;i<data.size();++i) data[i]=uint8_t(i*17+i/512+1);
    auto io=[&](bool wr,unsigned lba,uint8_t* b,unsigned n) {
        return transferPages(cache,scratch,MaxSectors,wr,lba,b,n);
    };
    assert(io(true,0,data.data(),128));
    assert(base.saves==4 && base.patch.empty());
    assert(io(true,0,data.data(),32) && base.saves==4);
    assert(io(false,0,out.data(),128) && data==out);
    auto clean=base.reads;
    assert(io(false,0,out.data(),32) && clean==base.reads);
    data[2*Sector]=144;
    assert(io(true,2,data.data()+2*Sector,1));
    assert(base.patch.size()==Sector+HeadPatch::Header && base.saves==4);
    data[31*Sector+10]=232;
    assert(io(true,31,data.data()+31*Sector,1));
    assert(base.patch.size()==2*Sector+HeadPatch::Header && base.saves==4);
    auto patch=base.patch;
    base.writable=false;
    uint8_t rejected[Sector]{};
    assert(!io(true,0,rejected,1) && base.patch==patch);
    assert(!cache.sync() && base.patch==patch);
    assert(io(false,0,out.data(),128) && out==data);
    base.writable=true;
    // A restart before checkpoint must recover from the last acknowledged
    // image. Invalid or incomplete records must not change any page.
    Store reboot=base;
    for (size_t n=0;n<patch.size();++n)
        assert(!replayHead(reboot,patch.data(),n,scratch));
    patch[10]^=1;
    assert(!replayHead(reboot,patch.data(),patch.size(),scratch));
    assert(reboot.pages==base.pages && reboot.patch==base.patch);
    reboot.canClear=false;
    assert(!replayHead(reboot,reboot.patch.data(),reboot.patch.size(),scratch));
    assert(reboot.patch==base.patch);
    reboot.canClear=true;
    assert(replayHead(reboot,reboot.patch.data(),reboot.patch.size(),scratch));
    assert(reboot.patch.empty() && !std::memcmp(data.data(),reboot.pages[0].data(),Page));
    assert(cache.sync() && base.patch.empty() && base.pages==reboot.pages);
    assert(cache.sync() && base.saves==5);
    std::memset(data.data(),0x4c,Page);
    assert(io(true,0,data.data(),32) && base.patch.size()==HeadPatch::Maximum);
    assert(cache.sync() && !std::memcmp(base.pages[0].data(),data.data(),Page));
}
int main(int argc,char** argv) {
    testCache();
    assert(!capacity(1*1024*1024));
    assert(capacity(8*1024*1024)==MaxSectors);
    assert(!validSize(MinSectors-1) && !validSize(MaxSectors+1));
    for (uint32_t count:{MinSectors,MaxSectors}) {
        blank(scratch,count,0x12345678);
        assert(scratch[510]==0x55 && scratch[511]==0xaa);
        assert((scratch[19]+256u*scratch[20])==count);
        assert(!std::memcmp(scratch+2*Sector,scratch+6*Sector,4*Sector));
        assert(!std::memcmp(scratch+43,scratch+10*Sector,11));
        assert(store.save(0,scratch));
        if (argc==3) {
            FILE* f=std::fopen(argv[count==MinSectors?1:2],"wb");
            assert(f);
            for (uint32_t page=0;page<count*Sector/Page;++page) {
                assert(store.read(page,0,scratch,Page));
                assert(std::fwrite(scratch,1,Page,f)==Page);
            }
            assert(std::fclose(f)==0);
        }
    }

    Volume internal{io,[](){return synced;},MaxSectors};
    Volume sd{};
    assert(internal.ready() && !sd.ready() && !sd.eject());
    std::vector<uint8_t> data(2*Page),out(data.size());
    for (size_t i=0;i<data.size();++i) data[i]=uint8_t(i*123u+7u);
    assert(internal.transfer(true,31,0,data.data(),data.size()));
    assert(internal.transfer(false,31,0,out.data(),out.size()) && data==out);
    assert(!internal.transfer(true,0,1,data.data(),Sector));
    assert(!internal.transfer(true,0,0,data.data(),513));
    assert(!internal.transfer(true,UINT32_MAX,0,data.data(),Sector));
    assert(!internal.transfer(true,MaxSectors-1,0,data.data(),2*Sector));
    assert(internal.transfer(true,MaxSectors-1,0,data.data(),Sector));
    assert(!internal.transfer(true,0,0,nullptr,Sector));
    assert(!internal.transfer(true,0,0,data.data(),0));
    assert(!sd.transfer(true,0,0,data.data(),Sector));
    store.writable=false;
    assert(!internal.transfer(true,31,0,out.data()+1,Sector));
    assert(internal.transfer(false,31,0,out.data(),out.size()) && data==out);
    assert(!internal.eject());
    synced=true;
    internal.checkpoint=[](){return false;};
    assert(!internal.eject() && internal.ready());
    internal.checkpoint=[](){return true;};
    internal.prevent=true;
    assert(!internal.eject());
    internal.prevent=false;
    assert(internal.eject() && !internal.ready());
    assert(!internal.transfer(false,31,0,out.data(),out.size()));

    StorageSession disk;
    assert(!disk.finished(0,false));
    assert(!disk.finished(1000,true) && !disk.finished(1349,true));
    assert(!disk.finished(1350,false));
    assert(!disk.finished(UINT32_MAX-150,true));
    assert(!disk.finished(198,true) && disk.finished(199,true));
    for (uint32_t t=100;t<=40000;t+=100) assert(!disk.unplugged(t,1));
    for (uint32_t t=40100;t<=40700;t+=100) assert(!disk.unplugged(t,-1));
    for (uint32_t t=40800;t<=41300;t+=100) assert(!disk.unplugged(t,0));
    assert(!disk.unplugged(41400,-1));
    for (uint32_t t=41500;t<=42000;t+=100) assert(!disk.unplugged(t,0));
    assert(!disk.unplugged(42100,1));
    for (uint32_t t=42200;t<42800;++t) assert(!disk.unplugged(t,0));
    assert(disk.unplugged(42800,0));
    StorageSession rollover;
    for (unsigned i=0;i<6;++i) assert(!rollover.unplugged(UINT32_MAX-250+i*100,0));
    assert(rollover.unplugged(349,0));

    RecentUnlock pin;
    pin.begin(0); pin.finish(100,true);
    assert(!pin.take(0,200));
    pin.begin(1); pin.finish(100,true);
    assert(!pin.take(2,200) && !pin.take(1,201));
    pin.begin(1); pin.finish(100,false);
    assert(!pin.take(1,200));
    pin.begin(1); pin.finish(100,true);
    assert(!pin.take(1,5100));
    pin.begin(1); pin.finish(100,true); pin.begin(0);
    assert(!pin.take(1,110));
    pin.begin(1); pin.finish(UINT32_MAX-100,true);
    assert(pin.take(1,25) && !pin.take(1,26));

    HostConnection host;
    uint32_t session=0;
    assert(!host.poll(-1,session) && !session);
    assert(!host.poll(false,session));
    assert(host.poll(true,session) && session==1);
    assert(!host.poll(-1,session) && session==1);
    for (unsigned i=0;i<1000;++i) assert(!host.poll(1,session) && session==1);
    assert(!host.poll(true,session) && session==1);
    assert(host.poll(false,session) && !session);
    assert(!host.poll(false,session) && !session);
    assert(host.poll(true,session) && session==2);
    std::puts("PASS FAT geometry, sparse writes, bounds, ejection, USB session and reconnect");
}
