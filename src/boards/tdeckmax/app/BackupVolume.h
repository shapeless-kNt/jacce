#pragma once

#include "BackupTree.h"
#include "BackupScratch.h"
#include <mbedtls/sha256.h>

namespace jacce::fw::backup {

constexpr uint32_t LegacyBytes=0x7f0000;
constexpr uint32_t Sector=4096;
// App slots never enter scratch or the archive. Validate sector geometry
// separately from data capacity. Use wide exclusive ends for the last sector.
inline bool validSlot(uint32_t n) { return n && n%Sector==0; }

inline bool validCapacity(uint32_t n) {
    return n>=2*Sector && n%Sector==0;
}

// Only the running firmware supplies addresses. Never take a flash address
// from a backup, even if it is authenticated with the owner's code.
struct Layout {
    uint32_t appBase,appBytes,dataBase,dataBytes;
    bool valid() const {
        constexpr uint64_t end=uint64_t(UINT32_MAX)+1;
        const uint64_t appEnd=uint64_t(appBase)+appBytes;
        const uint64_t dataEnd=uint64_t(dataBase)+dataBytes;
        return appBase>=0x10000 && !(appBase%65536) && validSlot(appBytes) &&
            dataBase>=0x10000 && !(dataBase%Sector) && validCapacity(dataBytes) &&
            appEnd<=end && dataEnd<=end && (appEnd<=dataBase || dataEnd<=appBase);
    }
};

// Encrypted JBK2 descriptor after the typed NVS section. The logical tree
// has its own schema, independent of the source image's physical format.
struct Manifest {
    uint8_t tag[8]={'J','V','O','L',1,1,1,0}; // descriptor, preferences, tree, flags
    uint32_t appBytes=0,dataBytes=0,sector=Sector,disk=LFS_DISK_VERSION;
    uint32_t reserved[2]{};
    bool valid() const {
        return !std::memcmp(tag,Manifest{}.tag,sizeof tag) && validSlot(appBytes) &&
            validCapacity(dataBytes) && sector==Sector && disk && !reserved[0] && !reserved[1];
    }
};
static_assert(sizeof(Manifest)==32 && __BYTE_ORDER__==__ORDER_LITTLE_ENDIAN__);

// Read-only access to the unmounted internal volume, or writable access to
// a scratch image. There is deliberately no erase/prog path to live flash.
class Volume {
    lfs_config cfg{};
    lfs_t fs{};
    bool mounted=false;
    static bool bounds(const lfs_config* c,lfs_block_t b,lfs_off_t off,lfs_size_t n) {
        return b<c->block_count && off<=Sector && n<=Sector-off;
    }
    template<class Source> void configure(Source& s,uint32_t bytes) {
        cfg={};
        cfg.context=&s;
        cfg.block_size=Sector;
        cfg.block_count=bytes/Sector;
        cfg.read_size=cfg.prog_size=128;
        cfg.cache_size=Sector;
        cfg.lookahead_size=256;
        cfg.block_cycles=512;
        cfg.read=[](const lfs_config* c,lfs_block_t b,lfs_off_t o,void* p,lfs_size_t n) {
            return bounds(c,b,o,n) && static_cast<Source*>(c->context)->read(b*Sector+o,p,n)
                ? 0 : int(LFS_ERR_IO);
        };
        cfg.prog=[](const lfs_config*,lfs_block_t,lfs_off_t,const void*,lfs_size_t) { return int(LFS_ERR_IO); };
        cfg.erase=[](const lfs_config*,lfs_block_t) { return int(LFS_ERR_IO); };
        cfg.sync=[](const lfs_config*) { return 0; };
    }
public:
    Volume()=default;
    Volume(const Volume&)=delete;
    ~Volume() { close(); }
    lfs_t& get() { return fs; }
    template<class Source> bool open(Source& src,uint32_t bytes) {
        if (mounted || !validCapacity(bytes)) return false;
        configure(src,bytes);
        mounted=lfs_mount(&fs,&cfg)==0;
        return mounted;
    }
    bool create(Scratch& scratch,uint32_t bytes) {
        if (mounted || !validCapacity(bytes)) return false;
        configure(scratch,bytes);
        cfg.prog=[](const lfs_config* c,lfs_block_t b,lfs_off_t o,const void* p,lfs_size_t n) {
            return bounds(c,b,o,n) && static_cast<Scratch*>(c->context)->write(b*Sector+o,p,n)
                ? 0 : int(LFS_ERR_IO);
        };
        cfg.erase=[](const lfs_config* c,lfs_block_t b) {
            return b<c->block_count && static_cast<Scratch*>(c->context)->erase(b*Sector)
                ? 0 : int(LFS_ERR_IO);
        };
        cfg.sync=[](const lfs_config* c) {
            return static_cast<Scratch*>(c->context)->sync() ? 0 : int(LFS_ERR_IO);
        };
        if (lfs_format(&fs,&cfg)!=0) return false;
        mounted=lfs_mount(&fs,&cfg)==0;
        return mounted;
    }
    bool close() {
        if (!mounted) return true;
        mounted=false;
        return lfs_unmount(&fs)==0;
    }
};

// The same canonical byte stream is hashed during creation, parsing and
// re-reading the rebuilt filesystem. This detects any omitted entry or
// attribute, including a partially successful filesystem write.
class TreeHash final : public Writer, public Reader {
    mbedtls_sha256_context ctx;
    Writer* output;
    Reader* input;
    bool ok;
    bool add(const void* p,size_t n) {
        return ok && (!n || !mbedtls_sha256_update(&ctx,static_cast<const uint8_t*>(p),n));
    }
public:
    explicit TreeHash(Writer* out=nullptr,Reader* in=nullptr) : output(out),input(in) {
        mbedtls_sha256_init(&ctx);
        ok=!mbedtls_sha256_starts(&ctx,0);
    }
    ~TreeHash() override { mbedtls_sha256_free(&ctx); }
    bool write(const void* p,size_t n) override {
        return add(p,n) && (!output || output->write(p,n));
    }
    bool read(void* p,size_t n) override {
        return input && input->read(p,n) && add(p,n);
    }
    bool finish(uint8_t digest[32]) {
        return ok && !mbedtls_sha256_finish(&ctx,digest);
    }
};

class PortableVolume {
    Tree tree;
    bool converting=false;
    bool readTree(Reader& in,lfs_t* target,uint8_t digest[32]) {
        TreeHash hash(nullptr,&in);
        uint8_t reference[32];
        return tree.restore(hash,target) && hash.finish(digest) &&
            in.read(reference,sizeof reference) && !std::memcmp(reference,digest,sizeof reference);
    }
    bool check(Scratch& dst,uint32_t bytes,const uint8_t expected[32]) {
        Volume disk;
        TreeHash hash;
        uint8_t actual[32];
        return dst.sync() && disk.open(dst,bytes) && tree.save(disk.get(),hash) &&
            disk.close() && hash.finish(actual) && !std::memcmp(actual,expected,sizeof actual);
    }
    template<class Device> static bool prepare(Scratch& s,uint32_t bytes) {
        Secret k;
        return Device::random(k.bytes,sizeof k.bytes) && s.begin(bytes,k,Device::tick);
    }
public:
    bool conversionFailed() const { return converting; }
    // JBK3+ has no image, offsets, allocation map, or source geometry. Only
    // live file contents, directory entries and their attributes leave flash.
    template<class Device> bool save(Device& dev,Writer& out) {
        Volume disk;
        TreeHash hash(&out);
        uint8_t digest[32];
        return dev.layout.valid() && disk.open(dev,dev.layout.dataBytes) &&
            tree.save(disk.get(),hash) && disk.close() &&
            hash.finish(digest) && out.write(digest,sizeof digest);
    }

    // During verification nothing is created. During staging only the
    // encrypted replay receives the destination image. A failed conversion
    // therefore cannot cause even the first live sector erase.
    template<class Device> bool read(Device& dev,uint8_t version,Reader& in,Writer* replay,uint8_t* page) {
        converting=false;
        const auto& layout=dev.layout;
        if (!layout.valid() || version<1 || version>5) return false;
        const bool legacy=version==1;
        uint32_t imageBytes=legacy ? LegacyBytes : 0;
        if (version==2) {
            Manifest m;
            if (!in.read(&m,sizeof m) || !m.valid()) return false;
            imageBytes=m.dataBytes;
        }
        converting=replay!=nullptr;
        Scratch source(true);
        if (replay && legacy && !prepare<Device>(source,imageBytes)) return false;
        // JBK2 includes two representations. Authenticate the raw image but
        // never install it, including on an equal-sized target.
        for (size_t pos=0;pos<imageBytes;pos+=Sector) {
            if (!in.read(page,Sector)) return false;
            if (replay && legacy && !source.write(pos,page,Sector)) return false;
        }
        uint8_t digest[32];
        if (!replay) return legacy || readTree(in,nullptr,digest);

        Scratch scratch;
        Volume dst;
        if (!prepare<Device>(scratch,layout.dataBytes) || !dst.create(scratch,layout.dataBytes))
            return false;
        if (legacy) {
            // JBK1 stores a volume image. Extract files from the read-only
            // source image in a separate encrypted block device.
            Volume src;
            TreeHash original;
            if (!source.sync() || !src.open(source,imageBytes) || !tree.save(src.get(),original) ||
                !original.finish(digest) || !tree.copy(src.get(),dst.get()) ||
                !src.close() || !source.close()) return false;
        } else if (!readTree(in,&dst.get(),digest)) return false;
        if (!dst.close() || !check(scratch,layout.dataBytes,digest)) return false;
        for (size_t pos=0;pos<layout.dataBytes;pos+=Sector)
            if (!scratch.read(pos,page,Sector) || !replay->write(page,Sector)) return false;
        if (!scratch.close()) return false;
        converting=false;
        return true;
    }
};

} // namespace jacce::fw::backup
