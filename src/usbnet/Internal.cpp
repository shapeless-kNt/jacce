#include "UsbStorage.h"
#include "DiskCache.h"
#include "storage/FlashVolume.h"
#include <LittleFS.h>
#include <SD.h>
#include <vfs_api.h>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
extern "C" {
#include "ff.h"
#include "diskio.h"
#include "diskio_impl.h"
#include "esp_vfs_fat.h"
#ifdef JACCE_LFS_DISK_PORT
bool jacce_disk_begin(void);
void jacce_disk_prepare(void);
bool jacce_disk_commit(const char*,const void*,size_t);
#endif
}

namespace jacce::fw::drives {
namespace {
constexpr char root[] = "/littlefs/.internal1";
constexpr char meta[] = "/littlefs/.internal1/size";
constexpr char staging[] = "/littlefs/.internal1/pending";
constexpr char patchPath[] = "/littlefs/.internal1/head";
uint32_t sectors;
uint8_t *scratch;
bool mounted;
char fatId[]="0:";
#ifdef JACCE_LFS_DISK_PORT
bool nativeDisk;
#endif
struct Layout {
    uint32_t magic, count, inverse;
};
constexpr uint32_t Magic = 0x31464d4a;

bool commit(const char* dest,const void* bytes,size_t size) {
#ifdef JACCE_LFS_DISK_PORT
    if (nativeDisk) return jacce_disk_commit(dest,bytes,size);
#endif
    int fd = open(staging,O_WRONLY|O_CREAT|O_TRUNC,0600);
    if (fd < 0) return false;
    bool ok = ::write(fd,bytes,size)==ssize_t(size) && fsync(fd)==0;
    ok = close(fd)==0 && ok;
    return ok && rename(staging,dest)==0;
}

struct Pages {
    size_t free = 0;
    bool budget() {
        size_t total=0,used=0;
        if (!handheld::storage::flash::space(total,&used) || total < used) return false;
        free=total-used;
        return true;
    }
    void name(char* path,unsigned page) {
        snprintf(path,40,"%s/%03x",root,page);
    }
    bool read(unsigned page,size_t offset,void* out,size_t bytes) {
        char path[40]; name(path,page);
        int fd=open(path,O_RDONLY);
        if (fd<0) {
            if (errno!=ENOENT || !page) return false;
            std::memset(out,0,bytes);
            return true;
        }
        const bool ok = lseek(fd,offset,SEEK_SET)==off_t(offset) && ::read(fd,out,bytes)==ssize_t(bytes);
        return close(fd)==0 && ok;
    }
    bool reserve(size_t size) {
        // Refresh the conservative estimate as it approaches the phone reserve.
        if (free < 640*1024 && (!budget() || free < 576*1024)) return false;
        free-=size+8192;
        return true;
    }
    bool savePatch(const void* data,size_t n) {
        return reserve(n) && commit(patchPath,data,n);
    }
    bool clearPatch() { return unlink(patchPath)==0; }
    bool save(unsigned page,const void* data) {
        if (!reserve(Page)) return false;
        char path[40]; name(path,page);
        return commit(path,data,Page);
    }
} pages;
DiskCache<Pages> cache(pages);

bool recover() {
    int fd=open(patchPath,O_RDONLY);
    if (fd<0) return errno==ENOENT;
    const auto length=lseek(fd,0,SEEK_END);
    uint8_t* patch=nullptr;
    if (length>0 && size_t(length)<=HeadPatch::Maximum)
        patch=static_cast<uint8_t*>(heap_caps_malloc(length,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    const bool readOk=patch && lseek(fd,0,SEEK_SET)==0 && ::read(fd,patch,length)==length;
    const bool ok=close(fd)==0 && readOk && replayHead(pages,patch,length,scratch);
    free(patch);
    return ok;
}

bool prepare(bool create) {
    if (!handheld::storage::flash::mountedLabel()) return false;
    if (!scratch) scratch=static_cast<uint8_t*>(heap_caps_malloc(Page,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if (!scratch || !pages.budget()) return false;
    Layout layout{};
    int fd=open(meta,O_RDONLY);
    if (fd>=0) {
        bool ok=::read(fd,&layout,sizeof layout)==sizeof layout;
        if (close(fd)!=0 || !ok || layout.magic!=Magic || layout.inverse!=~layout.count ||
            !validSize(layout.count) || !recover() || !pages.read(0,0,scratch,Page)) return false;
    } else {
        // Create once, only on the first approved storage session. Never
        // repair or reformat a user disk just because a FAT mount failed.
        if (!create || errno!=ENOENT) return false;
        const auto count=capacity(pages.free);
        if (!count || (mkdir(root,0700) && errno!=EEXIST)) return false;
        struct stat st{};
        if (!stat("/littlefs/.internal1/000",&st) || errno!=ENOENT ||
            !stat(patchPath,&st) || errno!=ENOENT) return false;
        layout={Magic,count,~count};
        blank(scratch,count,esp_random());
        if (!pages.save(0,scratch) || !commit(meta,&layout,sizeof layout)) return false;
    }
    sectors=layout.count;
    return true;
}
bool internalIo(bool write,uint32_t lba,uint8_t* data,uint32_t count) {
    return transferPages(cache,scratch,sectors,write,lba,data,count);
}
DSTATUS status(BYTE) { return sectors ? 0 : STA_NOINIT; }
DRESULT readDrive(BYTE,BYTE* data,uint32_t lba,UINT count) {
    return internalIo(false,lba,data,count)?RES_OK:RES_ERROR;
}
DRESULT writeDrive(BYTE,const BYTE* data,uint32_t lba,UINT count) {
    return internalIo(true,lba,const_cast<BYTE*>(data),count)?RES_OK:RES_ERROR;
}
DRESULT ioctlDrive(BYTE,BYTE cmd,void* data) {
    switch (cmd) {
        case CTRL_SYNC: return RES_OK;
        case GET_SECTOR_COUNT: *static_cast<DWORD*>(data)=sectors; break;
        case GET_SECTOR_SIZE: *static_cast<WORD*>(data)=Sector; break;
        case GET_BLOCK_SIZE: *static_cast<DWORD*>(data)=Page/Sector; break;
        default: return RES_PARERR;
    }
    return RES_OK;
}
}

bool openInternal(Volume& volume) {
    if (mounted || !LittleFS.begin(false,"/littlefs",10,"littlefs")) return false;
#ifdef JACCE_LFS_DISK_PORT
    nativeDisk=jacce_disk_begin();
#endif
    if (!prepare(true)) return false;
#ifdef JACCE_LFS_DISK_PORT
    if (nativeDisk) jacce_disk_prepare();
#endif
    auto* packed=static_cast<uint8_t*>(heap_caps_malloc(HeadPatch::Maximum,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if (packed) {
        // Fall back to a smaller cache or direct, synchronous I/O.
        for (unsigned n=sectors*Sector/Page; n>=2; n/=2) {
            if (auto* p=static_cast<uint8_t*>(heap_caps_malloc(n*Page,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT))) {
                cache.start(p,n,packed);
                break;
            }
        }
    }
    // Every successful sector write is already durable. Consolidate the
    // head only on safe removal, not on every host SYNCHRONIZE CACHE.
    volume={internalIo,[](){return true;},sectors,false,false,[](){return cache.sync();}};
    return true;
}

bool mountInternal() {
    if (mounted) return true;
    BYTE drive=0xff;
    if (!prepare(false) || ff_diskio_get_drive(&drive)!=ESP_OK || drive>=10) return false;
    static const ff_diskio_impl_t driver={status,status,readDrive,writeDrive,ioctlDrive};
    auto& id=fatId;
    id[0]=char('0'+drive);
    const esp_vfs_fat_conf_t cfg={"/internal",id,3};
    FATFS* fs=nullptr;
    if (esp_vfs_fat_register_cfg(&cfg,&fs)!=ESP_OK) return false;
    ff_diskio_register(drive,&driver);
    if (f_mount(fs,id,1)!=FR_OK) {
        f_mount(nullptr,id,0);
        ff_diskio_register(drive,nullptr);
        esp_vfs_fat_unregister_path(cfg.base_path);
        return false;
    }
    mounted=true;
    return true;
}

uint64_t recordingBytes(bool internal){
    // Leave room for FAT metadata, file finalization and the phone journal.
    constexpr uint64_t margin=32768+44;
    uint64_t free=0;
    if(internal){
        FATFS* fat=nullptr;DWORD clusters=0;
        if(!mounted||f_getfree(fatId,&clusters,&fat)!=FR_OK||!fat)return 0;
        size_t used=0,total=0;
        if(!handheld::storage::flash::space(total,&used)||total<=used+640*1024)return 0;
        free=std::min<uint64_t>(uint64_t(clusters)*fat->csize*Sector,total-used-640*1024);
    }else if(SD.cardType()!=CARD_NONE){
        uint64_t total=SD.totalBytes(),used=SD.usedBytes();
        if(total>used)free=total-used;
    }
    return free>margin+1600?free-margin:0;
}
const char* localPath(const std::string& path) {
    return path.c_str()+(path.compare(0,5,"int:/")==0 ? 4 : 0);
}
fs::FS* filesystem(const std::string& path) {
    if (path.compare(0,5,"int:/")!=0) return SD.cardType()==CARD_NONE?nullptr:&SD;
    if (!mounted) return nullptr;
    static fs::FS internal([]{
        fs::FSImplPtr impl(new VFSImpl());
        impl->mountpoint("/internal");
        return impl;
    }());
    return &internal;
}
}
