// Compile both filesystem source files as C and link them here.
// The fixture requires neither board hardware nor host mounts.
#include "BackupTree.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

namespace {
using namespace jacce::fw::backup;
using Data=std::vector<uint8_t>;

struct Volume {
    lfs_config cfg{};
    lfs_t fs{};
    Data flash;
    bool failRead=false,failWrite=false,failSync=false;
    static Volume& device(const lfs_config* c) {
        return *static_cast<Volume*>(c->context);
    }
    static uint8_t* addr(const lfs_config* c,lfs_block_t b,lfs_off_t off,lfs_size_t n) {
        assert(b<c->block_count && off<=c->block_size && n<=c->block_size-off);
        return device(c).flash.data()+b*c->block_size+off;
    }
    explicit Volume(unsigned blocks=128,unsigned cache=4096,unsigned nameLimit=0,
                    unsigned fileLimit=0,unsigned attrLimit=0) : flash(blocks*4096,0xff) {
        cfg.context=this;
        cfg.read=[](const lfs_config* c,lfs_block_t b,lfs_off_t off,void* p,lfs_size_t n)->int {
            if (device(c).failRead) return LFS_ERR_IO;
            std::memcpy(p,addr(c,b,off,n),n);
            return 0;
        };
        cfg.prog=[](const lfs_config* c,lfs_block_t b,lfs_off_t off,const void* p,lfs_size_t n)->int {
            if (device(c).failWrite) return LFS_ERR_IO;
            auto* dst=addr(c,b,off,n);
            const auto* src=static_cast<const uint8_t*>(p);
            for (size_t i=0;i<n;++i) {
                assert((dst[i]&src[i])==src[i]);
                dst[i]=src[i];
            }
            return 0;
        };
        cfg.erase=[](const lfs_config* c,lfs_block_t b)->int {
            if (device(c).failWrite) return LFS_ERR_IO;
            std::memset(addr(c,b,0,c->block_size),0xff,c->block_size);
            return 0;
        };
        cfg.sync=[](const lfs_config* c)->int {return device(c).failSync?LFS_ERR_IO:0;};
        cfg.block_size=4096;
        cfg.block_count=blocks;
        cfg.block_cycles=512;
        cfg.read_size=cfg.prog_size=128;
        cfg.cache_size=cache;
        cfg.lookahead_size=32;
        cfg.name_max=nameLimit;
        cfg.file_max=fileLimit;
        cfg.attr_max=attrLimit;
        assert(!lfs_format(&fs,&cfg) && !lfs_mount(&fs,&cfg));
    }
    ~Volume() { assert(!fs.mlist && !lfs_unmount(&fs)); }
    void remount() {
        assert(!fs.mlist && !lfs_unmount(&fs) && !lfs_mount(&fs,&cfg));
    }
    void dir(const std::string& path) {
        assert(!lfs_mkdir(&fs,path.c_str()));
    }
    void file(const std::string& path,const std::string& bytes) {
        lfs_file_t f{};
        assert(!lfs_file_open(&fs,&f,path.c_str(),LFS_O_WRONLY|LFS_O_CREAT|LFS_O_EXCL));
        if (!bytes.empty())
            assert(lfs_file_write(&fs,&f,bytes.data(),bytes.size())==int(bytes.size()));
        assert(!lfs_file_close(&fs,&f));
    }
    void timestamp(const std::string& path,const std::string& raw) {
        assert(!lfs_setattr(&fs,path.c_str(),'t',raw.data(),raw.size()));
    }
};

struct Sink : Writer {
    Data data;
    size_t limit=SIZE_MAX;
    bool write(const void* buf,size_t n) override {
        if (n>limit-data.size()) return false;
        const auto* p=static_cast<const uint8_t*>(buf);
        data.insert(data.end(),p,p+n);
        return true;
    }
};
struct Source : Reader {
    const Data& data;
    size_t pos=0,limit;
    explicit Source(const Data& d,size_t n=SIZE_MAX): data(d),limit(std::min(n,d.size())) {}
    bool read(void* buf,size_t n) override {
        if (n>limit-pos) return false;
        std::memcpy(buf,data.data()+pos,n);
        pos+=n;
        return true;
    }
};

Tree tree;
Data encode(Volume& v) {
    Sink out;
    const bool ok=tree.save(v.fs,out);
    if (!ok) {
        std::fprintf(stderr,"encode failed at %zu bytes, tail:",out.data.size());
        for (auto i=out.data.size()>80?out.data.size()-80:0; i<out.data.size(); ++i)
            std::fprintf(stderr,"%02x ",out.data[i]);
        std::fputc('\n',stderr);
    }
    assert(ok && !v.fs.mlist);
    return out.data;
}
void check(Volume& from) {
    const auto original=encode(from);
    Source validate(original);
    assert(tree.restore(validate,nullptr) && validate.pos==original.size());
    from.remount();
    assert(encode(from)==original);
    Volume restored(192,512),copied(208,256);
    Source in(original);
    assert(tree.restore(in,&restored.fs) && in.pos==original.size());
    assert(tree.copy(from.fs,copied.fs) && !tree.copy(from.fs,from.fs));
    restored.remount();
    copied.remount();
    assert(encode(restored)==original && encode(copied)==original);
    if (original.size()>7) {
        Source again(original);
        assert(!tree.restore(again,&restored.fs) && encode(restored)==original);
        assert(!tree.copy(from.fs,copied.fs) && encode(copied)==original);
    }
}
void basic() {
    Volume v;
    assert(encode(v)==Data({'J','F','S',1,255,255,0}));
    check(v);
    v.timestamp("/",std::string("\x81\0\x02\xef",4));
    v.dir("/.empty");
    v.timestamp("/.empty","");
    v.dir("/.jacce051");
    v.file("/.jacce051/zero","");
    v.timestamp("/.jacce051/zero",std::string("\xff\0\xff\x80\x00\x02\x03\0",8));
    v.file("/.jacce051/call",std::string("\0a\0b\0",5));
    v.timestamp("/.jacce051/call","abcd");
    const Data before=encode(v);
    // A round trip alone would not reveal a timestamp omitted on both
    // passes. Pin the wire representation, including present-but-empty.
    const Data expected={
        'J','F','S',1,4,0,0x81,0,2,0xef,
        1,6,0,'.','e','m','p','t','y',0,0,0,
        1,9,0,'.','j','a','c','c','e','0','5','1',255,255,
        2,4,0,'c','a','l','l',4,0,'a','b','c','d',5,0,0,0,0,'a',0,'b',0,
        2,4,0,'z','e','r','o',8,0,0xff,0,0xff,0x80,0,2,3,0,0,0,0,0,
        0,0
    };
    assert(before==expected);
    v.file("/.erased","never-export-this-deleted-content");
    assert(!lfs_remove(&v.fs,"/.erased"));
    assert(encode(v)==before);
    check(v);
    // The next byte belongs to the enclosing archive, even in validation mode.
    auto combined=before;
    combined.push_back(0x91);
    Source bounded(combined);
    uint8_t next=0;
    assert(tree.restore(bounded,nullptr) && bounded.read(&next,1) && next==0x91);
    for (size_t n=0;n<before.size();++n) {
        Source partial(before,n);
        assert(!tree.restore(partial,nullptr));
        Sink out;
        out.limit=n;
        assert(!tree.save(v.fs,out) && !v.fs.mlist);
    }
    assert(encode(v)==before);
}
void canonical() {
    Volume a,b;
    std::string large(16387,0);
    for (size_t i=0;i<large.size();++i) large[i]=char(i^(i>>8));
    for (Volume* v:{&a,&b}) {
        v->dir("/.internal1");
        v->file("/.internal1/000",large);
        v->file("/.internal1/001",large.substr(0,4096));
        v->file("/.internal1/002",large.substr(0,4097));
        v->timestamp("/.internal1/000",std::string(8,'\0'));
        v->file("/.internal1a","after nested folder");
        v->file("/a","");
        v->dir("/aa");
        v->file("/aaa","a");
        v->file("/A","A");
        v->dir("/grüße");
        v->file("/grüße/漢字","UTF-8");
        v->file("/"+std::string(LFS_NAME_MAX,'z'),"max name");
        // Force the directory to split across metadata pairs.
        for (int i=0;i<145;++i) {
            auto name="/page-"+std::to_string(v==&a?i:144-i);
            v->file(name,name);
        }
    }
    assert(encode(a)==encode(b));
    check(a);
}
void malformed() {
    auto invalid=[](const Data& d) {
        Source in(d);
        assert(!tree.restore(in,nullptr));
    };
    const Data start={'J','F','S',1,255,255};
    invalid({'J','F','S',2,255,255,0});
    invalid({'J','F','S',1,255,254,0});
    invalid({'J','F','S',1,255,255,3,0});
    invalid({'J','F','S',1,255,255,2,1,0,'x',255,255,0,0,0,128,0});
    auto entry=[](Data& d,const std::string& name) {
        d.insert(d.end(),{1,uint8_t(name.size()),uint8_t(name.size()>>8)});
        d.insert(d.end(),name.begin(),name.end());
        d.insert(d.end(),{255,255,0});
    };
    for (const auto& name:std::vector<std::string>{"",".","..","/a","a/b","a\\b","../x",
            std::string("a\0x",3),std::string(LFS_NAME_MAX+1,'z')}) {
        auto d=start;
        entry(d,name);
        d.push_back(0);
        invalid(d);
    }
    for (const auto* second:{"bb","ba","bbb"}) {
        auto d=start;
        entry(d,"bb");
        entry(d,second);
        d.push_back(0);
        invalid(d);
    }
    auto depth=start;
    for (unsigned i=0;i<33;++i) depth.insert(depth.end(),{1,1,0,'a',255,255});
    depth.insert(depth.end(),34,0);
    invalid(depth);
    auto wide=start;
    for (unsigned i=0;i<16;++i) {
        wide.insert(wide.end(),{1,63,0});
        wide.insert(wide.end(),63,'d');
        wide.insert(wide.end(),{255,255});
    }
    auto tooWide=wide;
    entry(tooWide,"z");
    tooWide.insert(tooWide.end(),17,0);
    invalid(tooWide);
    wide.insert(wide.end(),17,0);
    Source exact(wide);
    assert(tree.restore(exact,nullptr) && exact.pos==wide.size());
    Volume deep;
    std::string path;
    for (unsigned i=0;i<32;++i) {
        path+="/a";
        deep.dir(path);
    }
    check(deep);
    deep.dir(path+"/z");
    Sink out;
    assert(!tree.save(deep.fs,out) && !deep.fs.mlist);
}
void resetMarkers() {
    for (std::string name:{".factory-reset",".factory-reset.tmp",".factory-reset.bak"}) {
        Volume source,target;
        source.file("/"+name,"");
        Sink out;
        assert(!tree.save(source.fs,out) && !tree.copy(source.fs,target.fs));
        assert(!source.fs.mlist && !target.fs.mlist);
        // Even a directory, or a marker with no valid reset scope, blocks
        // normal startup. Reject both during validation and during staging.
        for (const uint8_t tag:{1,2}) {
            Data d={'J','F','S',1,255,255,tag,uint8_t(name.size()),0};
            d.insert(d.end(),name.begin(),name.end());
            d.insert(d.end(),{255,255});
            d.insert(d.end(),tag==1?2:5,0);
            Source checkOnly(d),install(d);
            assert(!tree.restore(checkOnly,nullptr) && !tree.restore(install,&target.fs));
            assert(encode(target)==Data({'J','F','S',1,255,255,0}));
        }
    }
    Volume user;
    user.dir("/messages");
    user.file("/messages/.factory-reset","preserve");
    user.file("/.factory-reset.backup","preserve");
    user.file("/.jacce-backup.state","checkpoint");
    check(user);
}
void faults() {
    Volume original;
    original.file("/messages",std::string(44123,'M'));
    original.timestamp("/messages","12345678");
    auto raw=encode(original);
    for (size_t trim:{1,2,4096,8191,16000}) {
        Source in(raw,raw.size()-trim);
        Volume fresh;
        assert(!tree.restore(in,&fresh.fs));
    }
    Volume small(8),names(16,256,5),files(16,256,0,4096),attrs(16,256,0,0,4);
    for (Volume* dest:{&small,&names,&files,&attrs}) {
        Source in(raw);
        assert(!tree.restore(in,&dest->fs) && !dest->fs.mlist);
    }
    for (unsigned mode=0;mode<3;++mode) {
        Volume broken;
        broken.failWrite=mode==0;
        broken.failSync=mode==1;
        broken.failRead=mode==2;
        assert(!tree.copy(original.fs,broken.fs) && !original.fs.mlist && !broken.fs.mlist);
    }
    original.failRead=true;
    Sink sink;
    assert(!tree.save(original.fs,sink) && !original.fs.mlist);
    original.failRead=false;
    original.remount();
    assert(encode(original)==raw);
}
}

int main() {
    std::setbuf(stdout,nullptr);
    std::puts("Testing LittleFS tree encoding and truncation");
    basic();
    std::puts("Testing canonical order across allocation and mount changes");
    canonical();
    std::puts("Testing malformed input");
    malformed();
    resetMarkers();
    std::puts("Testing allocation limits and I/O errors");
    faults();
    std::printf("LittleFS tree round trips, ordering, size limits and I/O faults passed (%zu bytes)\n",sizeof tree);
}
