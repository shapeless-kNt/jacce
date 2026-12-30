#pragma once

#include "BackupStream.h"
#ifndef ESP_LITTLEFS_RAW_API
#define ESP_LITTLEFS_RAW_API 1
#endif
#include <lfs.h>
#include <cstring>

namespace jacce::fw::backup {

// Operate only on exclusively owned mounts. A destination is always an
// empty scratch volume. Discard it on any failure, including close errors.
// The caller authenticates the enclosing stream and checks physical EOF.
//
// JFS1 stores the magic, root attribute and nested directories in
// bytewise name order (longer first if one is a prefix). Each record
// is a one-byte tag, u16 name
// length, name and attribute. A directory contains records terminated by
// tag 0. A file contains a u32 length followed by exactly that many bytes.
// Integers are little endian. Attributes use u16 length (ffff = absent)
// and raw bytes, preserving both the size and representation of time_t.
class Tree {
    static constexpr uint8_t end=0, directory=1, file=2;
    static constexpr size_t maxDepth=32, maxPath=1024, chunk=4096;
    // esp_littlefs.c uses only ESP_LITTLEFS_ATTR_MTIME. The raw disk
    // writer in DiskFlash.h creates files with no custom attributes.
    static constexpr uint8_t timeId='t';

    // Both stream directions and direct copies share one parser/walker.
    // Exactly one input is active. Validation has no output.
    struct Transfer {
        lfs_t* from;
        lfs_t* to;
        Reader* in;
        Writer* out;
        bool bytes(void* data,size_t n) const {
            return !n || ((!in || in->read(data,n)) && (!out || out->write(data,n)));
        }
        bool number(uint32_t& n,unsigned width) const {
            uint8_t b[4];
            for (unsigned i=0;i<width;++i) b[i]=uint8_t(n>>(8*i));
            if (!bytes(b,width)) return false;
            n=0;
            for (unsigned i=0;i<width;++i) n|=uint32_t(b[i])<<(8*i);
            return true;
        }
    };

    // Keep the walk and both file caches in the PSRAM-owned object.
    // Each level retains a slice of path, even after leaving a child, so
    // duplicate or unsorted sibling names need no per-directory allocation.
    struct Level {
        lfs_dir_t handle;
        size_t start,previous;
    } levels[maxDepth+1];
    size_t depth=0;
    char path[maxPath+1];
    lfs_info info;
    alignas(4) uint8_t buffer[chunk],readCache[chunk],writeCache[chunk];
    uint8_t timeBytes[LFS_ATTR_MAX];
    lfs_attr timeAttr;
    bool timed=false;

    static bool supported(const lfs_t* fs) {
        return !fs || (fs->cfg && fs->cfg->cache_size && fs->cfg->cache_size<=chunk &&
                       fs->name_max<=LFS_NAME_MAX && fs->attr_max<=LFS_ATTR_MAX);
    }

    bool openDir(lfs_t& fs,lfs_dir_t& d) {
        if (lfs_dir_open(&fs,&d,path)) return false;
        // The raw API supplies these two synthetic entries first.
        if (lfs_dir_read(&fs,&d,&info)==1 && info.type==LFS_TYPE_DIR && !std::strcmp(info.name,".") &&
            lfs_dir_read(&fs,&d,&info)==1 && info.type==LFS_TYPE_DIR && !std::strcmp(info.name,".."))
            return true;
        lfs_dir_close(&fs,&d);
        return false;
    }
    bool empty(lfs_t& fs) {
        auto& d=levels[0].handle;
        if (!openDir(fs,d)) return false;
        const auto n=lfs_dir_read(&fs,&d,&info);
        return !lfs_dir_close(&fs,&d) && n==0 &&
               lfs_getattr(&fs,path,timeId,timeBytes,sizeof timeBytes)==LFS_ERR_NOATTR;
    }
    bool enter(lfs_t* fs,size_t length) {
        if (depth>maxDepth) return false;
        auto& level=levels[depth];
        if (fs && !openDir(*fs,level.handle)) return false;
        level.start=depth ? length+1 : 1;
        level.previous=0;
        ++depth;
        return true;
    }
    bool leave(lfs_t* fs) {
        --depth;
        return !fs || !lfs_dir_close(fs,&levels[depth].handle);
    }
    bool component(const Transfer& t,Level& level,size_t& length) {
        uint32_t n=t.from ? ::strnlen(info.name,sizeof info.name) : 0;
        if (!t.number(n,2) || !n || n>LFS_NAME_MAX || (t.from && n>t.from->name_max) ||
            (t.to && n>t.to->name_max) || level.start+n>maxPath || !t.bytes(info.name,n))
            return false;
        const char* name=info.name;
        if ((n==1 && name[0]=='.') || (n==2 && !std::memcmp(name,"..",2)) ||
            std::memchr(name,0,n) || std::memchr(name,'/',n) || std::memchr(name,'\\',n))
            return false;
        if (level.previous) {
            const auto prior=level.previous;
            const int order=std::memcmp(path+level.start,name,n<prior ? n : prior);
            // lfs_dir_find_match compares stored bytes with the lookup
            // key, then uses lookup length versus stored length for ties.
            if (order>0 || (!order && prior<=n)) return false;
        }
        level.previous=n;
        path[level.start-1]='/';
        std::memcpy(path+level.start,name,n);
        length=level.start+n;
        path[length]=0;
        // FlashStore treats any of these root objects as a pending factory
        // reset, even with no valid payload. Never export or install a tree
        // that would force the next boot into destructive reset recovery.
        if (depth==1 && (!std::strcmp(path,"/.factory-reset") ||
                        !std::strcmp(path,"/.factory-reset.tmp") ||
                        !std::strcmp(path,"/.factory-reset.bak"))) return false;
        return true;
    }
    bool attribute(const Transfer& t,bool dir) {
        uint32_t n=UINT16_MAX;
        if (t.from) {
            auto got=lfs_getattr(t.from,path,timeId,timeBytes,sizeof timeBytes);
            if (got>=0) n=uint32_t(got);
            else if (got!=LFS_ERR_NOATTR) return false;
        }
        if (!t.number(n,2)) return false;
        timed=n!=UINT16_MAX;
        if (!timed) return true;
        if (n>sizeof timeBytes || (t.from && n>t.from->attr_max) ||
            (t.to && n>t.to->attr_max) || !t.bytes(timeBytes,n)) return false;
        timeAttr={timeId,timeBytes,n};
        return !dir || !t.to || !lfs_setattr(t.to,path,timeId,timeBytes,n);
    }
    bool contents(const Transfer& t) {
        uint32_t size=t.from ? info.size : 0;
        if (!t.number(size,4) || size>LFS_FILE_MAX || (t.from && size>t.from->file_max) ||
            (t.to && size>t.to->file_max)) return false;
        lfs_file_t input{},output{};
        lfs_file_config read{},write{};
        read.buffer=readCache;
        write.buffer=writeCache;
        if (timed) {
            write.attrs=&timeAttr;
            write.attr_count=1;
        }
        if (t.from && lfs_file_opencfg(t.from,&input,path,LFS_O_RDONLY,&read)) return false;
        if (t.to && lfs_file_opencfg(t.to,&output,path,LFS_O_WRONLY|LFS_O_CREAT|LFS_O_EXCL,&write)) {
            if (t.from) lfs_file_close(t.from,&input);
            return false;
        }
        bool ok=true;
        while (size && ok) {
            const lfs_size_t n=size>chunk ? chunk : size;
            ok=(!t.from || lfs_file_read(t.from,&input,buffer,n)==lfs_ssize_t(n)) &&
                t.bytes(buffer,n) &&
                (!t.to || lfs_file_write(t.to,&output,buffer,n)==lfs_ssize_t(n));
            size-=n;
        }
        if (t.from) {
            ok=ok && lfs_file_read(t.from,&input,buffer,1)==0;
            if (lfs_file_close(t.from,&input)) ok=false;
        }
        if (t.to) {
            if (!ok) output.flags|=LFS_F_ERRED;
            if (lfs_file_close(t.to,&output)) ok=false;
        }
        return ok;
    }
    bool walk(const Transfer& t) {
        constexpr uint8_t signature[]={'J','F','S',1};
        std::memcpy(buffer,signature,sizeof signature);
        std::strcpy(path,"/");
        if (!t.bytes(buffer,sizeof signature) || std::memcmp(buffer,signature,sizeof signature) ||
            (t.to && !empty(*t.to)) || !attribute(t,true) || !enter(t.from,1)) return false;
        while (depth) {
            auto& level=levels[depth-1];
            uint8_t tag=end;
            if (t.from) {
                const int rc=lfs_dir_read(t.from,&level.handle,&info);
                if (rc<0) return false;
                if (rc>0) {
                    if (info.type==LFS_TYPE_REG) tag=file;
                    else if (info.type==LFS_TYPE_DIR) tag=directory;
                    else return false;
                }
            }
            if (!t.bytes(&tag,1)) return false;
            if (tag==end) {
                if (!leave(t.from)) return false;
                continue;
            }
            size_t length;
            if ((tag!=directory && tag!=file) || !component(t,level,length)) return false;
            if (tag==directory) {
                if (depth>maxDepth || (t.to && lfs_mkdir(t.to,path)) ||
                    !attribute(t,true) || !enter(t.from,length)) return false;
            } else if (!attribute(t,false) || !contents(t)) return false;
        }
        return true;
    }
    bool run(const Transfer& t) {
        const bool ok=supported(t.from) && supported(t.to) && walk(t);
        while (depth) leave(t.from);
        return ok;
    }
public:
    Tree()=default;
    Tree(const Tree&)=delete;
    Tree& operator=(const Tree&)=delete;
    ~Tree() {
        volatile auto* p=reinterpret_cast<volatile uint8_t*>(this);
        for (size_t i=0;i<sizeof *this;++i) p[i]=0;
    }
    bool save(lfs_t& fs,Writer& out) { return run({&fs,nullptr,nullptr,&out}); }
    bool restore(Reader& in,lfs_t* fs) { return run({nullptr,fs,&in,nullptr}); }
    bool copy(lfs_t& from,lfs_t& to) { return &from!=&to && run({&from,&to,nullptr,nullptr}); }
};

} // namespace jacce::fw::backup
