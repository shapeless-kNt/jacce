// Link with the pinned LittleFS implementation, not a mock filesystem.
// The emulated NOR supports only 1->0 programming. Reboot after every
// complete or torn program/erase and compare the entire committed image.
#include "lfs.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

enum { blocks = 2032, bytes = 4096, page = 16384 };
static uint8_t medium[blocks][bytes], snapshot[blocks][bytes];
static uint32_t tmp[bytes/4], *jacce_disk_scratch = tmp;
static uint8_t fileBuffer[bytes], rc[bytes], pc[bytes], lookahead[256];
static void *jacce_disk_file_buffer = fileBuffer;
static uint32_t jacce_disk_blocks = blocks;
static unsigned programs, erases, stop, step;
static int readFault, ioFault;
static jmp_buf reset;
static void cut(void) {
    if (++step == stop) longjmp(reset,1);
}
static int get(const struct lfs_config *c, lfs_block_t b, lfs_off_t off, void *p, lfs_size_t n) {
    assert(b < c->block_count && off+n <= bytes);
    if (readFault) return LFS_ERR_IO;
    memcpy(p, medium[b]+off, n);
    return 0;
}
static int put(const struct lfs_config *c,lfs_block_t b,lfs_off_t off,const void *p,lfs_size_t n) {
    assert(b < c->block_count && off+n <= bytes);
    ++programs;
    if (ioFault) return LFS_ERR_IO;
    for (unsigned i=0;i<n;++i) {
        if (i==n/2) cut();
        const uint8_t v=((const uint8_t*)p)[i];
        assert((medium[b][off+i]&v)==v);
        medium[b][off+i]=v;
    }
    cut();
    return 0;
}
static int jacce_original_erase(const struct lfs_config *c,lfs_block_t b) {
    assert(b<c->block_count);
    ++erases;
    memset(medium[b],255,bytes/2);
    cut();
    memset(medium[b]+bytes/2,255,bytes/2);
    cut();
    return 0;
}
static int syncDisk(const struct lfs_config *c) { (void)c; return 0; }
static unsigned groups;
static int jacce_erase_group(const struct lfs_config* c,lfs_block_t b) {
    assert(b%16==0 && b>=16 && b+16<=blocks);
    ++groups;
    for (unsigned i=b;i<b+16;++i) assert(!jacce_original_erase(c,i));
    return 0;
}
#include "DiskFlash.h"
static const struct lfs_config cfg={
    .read=get,.prog=put,.erase=jacce_flash_erase,.sync=syncDisk,
    .read_size=128,.prog_size=128,.block_size=bytes,.block_count=blocks,
    .block_cycles=512,.cache_size=bytes,.lookahead_size=sizeof(lookahead),
    .read_buffer=rc,.prog_buffer=pc,.lookahead_buffer=lookahead
};
static lfs_t fs;
static uint8_t before[page+12],after[page+12],output[page+12];
static const char name[]="/.internal1/000";
static const char sentinel[]="/private";
static unsigned readImage(const char *path) {
    lfs_file_t f;
    int err=lfs_file_open(&fs,&f,path,LFS_O_RDONLY);
    if (err==LFS_ERR_NOENT) return 0;
    assert(!err);
    int n=lfs_file_read(&fs,&f,output,sizeof(output));
    assert(n>0 && !lfs_file_close(&fs,&f));
    return (unsigned)n;
}
static void remount(void) {
    memset(&fs,0,sizeof(fs));
    assert(!lfs_mount(&fs,&cfg));
    assert(readImage(sentinel)==page && !memcmp(output,before,page));
}
static unsigned faults;
static void check(unsigned oldSize, unsigned newSize) {
    // Include programmed free blocks and a partially used directory.
    memset(medium,0,sizeof(medium));
    assert(!lfs_format(&fs,&cfg) && !lfs_mount(&fs,&cfg));
    assert(!lfs_mkdir(&fs,"/.internal1"));
    assert(!jacce_disk_replace(&fs,sentinel,before,page));
    if (oldSize) assert(!jacce_disk_replace(&fs,name,before,oldSize));
    assert(!lfs_unmount(&fs));
    memcpy(snapshot,medium,sizeof(snapshot));
    remount();
    step=0;
    assert(!jacce_disk_replace(&fs,name,after,newSize));
    unsigned steps=step;
    assert(!lfs_unmount(&fs));
    remount();
    assert(readImage(name)==newSize && !memcmp(output,after,newSize));
    assert(!lfs_unmount(&fs));
    for (unsigned i=1;i<=steps;i++) {
        memcpy(medium,snapshot,sizeof(snapshot));
        remount();
        stop=i;
        step=0;
        if (!setjmp(reset)) {
            jacce_disk_replace(&fs,name,after,newSize);
            assert(0);
        }
        ++faults;
        stop=0;
        remount();
        unsigned n=readImage(name);
        assert((n==oldSize && !memcmp(output,before,n)) ||
               (n==newSize && !memcmp(output,after,n)));
        assert(!jacce_disk_replace(&fs,name,after,newSize));
        assert(!lfs_unmount(&fs));
        remount();
        assert(readImage(name)==newSize && !memcmp(output,after,newSize));
        assert(!lfs_unmount(&fs));
    }
    memcpy(medium,snapshot,sizeof(snapshot));
    remount();
    ioFault=1;
    assert(jacce_disk_replace(&fs,name,after,newSize)<0);
    ioFault=0;
    assert(!lfs_unmount(&fs));
    remount();
    assert(readImage(name)==oldSize && !memcmp(output,before,oldSize));
    assert(!lfs_unmount(&fs));
}
// Compare calls to the NOR layer, independent of host timing. Emulate the
// previous staged VFS commit (immediate sync on open, write, sync, rename).
static void compare(unsigned fill, bool native) {
    memset(medium,fill,sizeof(medium));
    struct lfs_config c=cfg;
    if (!native) c.erase=jacce_original_erase;
    assert(!lfs_format(&fs,&c) && !lfs_mount(&fs,&c));
    assert(!lfs_mkdir(&fs,"/.internal1"));
    const char *path[]={"/.internal1/001","/.internal1/002","/.internal1/003","/.internal1/004"};
    for (unsigned i=0;i<4;i++) assert(!jacce_disk_replace(&fs,path[i],before,page));
    erases=programs=0;
    for (unsigned i=0;i<4;i++) {
        if (native) {
            assert(!jacce_disk_replace(&fs,path[i],after,page));
        } else {
            lfs_file_t f;
            const char *staging="/.internal1/pending";
            assert(!lfs_file_open(&fs,&f,staging,LFS_O_WRONLY|LFS_O_CREAT|LFS_O_TRUNC));
            assert(!lfs_file_sync(&fs,&f));
            assert(lfs_file_write(&fs,&f,after,page)==page);
            assert(!lfs_file_sync(&fs,&f) && !lfs_file_close(&fs,&f));
            assert(!lfs_rename(&fs,staging,path[i]));
        }
    }
    assert(!lfs_unmount(&fs));
    assert(!lfs_mount(&fs,&c));
    for (unsigned i=0;i<4;i++) {
        assert(readImage(path[i])==page && !memcmp(output,after,page));
    }
    assert(!lfs_unmount(&fs));
    printf("64 KiB, free blocks 0x%02x, %s: %u erases, %u programs\n",
           fill,native ? "native" : "staged",erases,programs);
    assert(erases >= 20); // No in-session erase token, even on 0xff.
}
static unsigned live[blocks];
static int mark(void *ctx,lfs_block_t b){
    (void)ctx;
    assert(b < blocks);
    live[b]++;
    return 0;
}
static void unmodified(void){
    for (unsigned b=0;b<blocks;b++) if(live[b])
         assert(!memcmp(medium[b],snapshot[b],bytes));
}
static void verify_idle(void) {
    memset(live,0,sizeof(live));
    assert(!lfs_fs_traverse(&fs,mark,NULL));
    memcpy(snapshot,medium,sizeof(snapshot));
    while(jacce_prepare_one(&fs,32)) unmodified();
}
static void check_idle_reset(void) {
    // Change the underlying erase even if it is in progress. The live
    // file and the two copies of every directory must survive a reboot.
    struct lfs_config c=cfg;
    c.compact_thresh=(lfs_size_t)-1;
    for (volatile unsigned i=1;i<=34;++i) {
        memset(medium,0,sizeof(medium));
        assert(!lfs_format(&fs,&c) && !lfs_mount(&fs,&c));
        assert(!lfs_mkdir(&fs,"/.internal1"));
        assert(!jacce_disk_replace(&fs,sentinel,before,page));
        assert(!jacce_disk_replace(&fs,name,after,page));
        jacce_prepare_init(&fs);
        memset(live,0,sizeof(live));
        assert(!lfs_fs_traverse(&fs,mark,NULL));
        memcpy(snapshot,medium,sizeof(snapshot));
        step=0;
        stop=i;
        if (!setjmp(reset)) {
            while (jacce_prepare_one(&fs,64)) unmodified();
            assert(0);
        }
        stop=0;
        unmodified();
        memset(&ahead,0,sizeof(ahead));
        remount();
        assert(readImage(name)==page && !memcmp(output,after,page));
        assert(!lfs_unmount(&fs));
    }
    assert(!lfs_mount(&fs,&c));
    jacce_prepare_init(&fs);
    assert(jacce_guard_block(&fs,blocks)==LFS_ERR_CORRUPT);
    assert(jacce_guard_block(&fs,blocks-1)==0);
    readFault=1;
    assert(!jacce_prepare_one(&fs,32));
    assert(!ahead.stop);
    readFault=0;
    assert(!lfs_unmount(&fs));
}

static void check_idle(void) {
    memset(medium,0,sizeof(medium));
    struct lfs_config c=cfg;
    c.compact_thresh=(lfs_size_t)-1;
    assert(!lfs_format(&fs,&c) && !lfs_mount(&fs,&c));
    assert(!lfs_mkdir(&fs,"/.internal1"));
    assert(!jacce_disk_replace(&fs,sentinel,before,page));
    const char *path[]={"/.internal1/001","/.internal1/002","/.internal1/003","/.internal1/004"};
    for (unsigned i=0;i<4;i++) assert(!jacce_disk_replace(&fs,path[i],before,page));
    jacce_prepare_init(&fs);
    erases=0;
    verify_idle();
    printf("Idle erases %u\n",erases);
    erases=programs=0;
    for (unsigned i=0;i<4;i++) assert(!jacce_disk_replace(&fs,path[i],after,page));
    printf("In transfer %u erases, %u programs\n",erases,programs);
    assert(erases<20);
    for (unsigned i=0;i<1000;i++) {
        const unsigned p=i%4;
        if (i%9==0) {
            lfs_file_t f;
            assert(!lfs_file_open(&fs,&f,sentinel,LFS_O_RDONLY));
            assert(!jacce_prepare_one(&fs,64));
            assert(!lfs_file_close(&fs,&f));
        }
        verify_idle();
        memset(after,i,page);
        assert(!jacce_disk_replace(&fs,path[p],after,page));
        if (i%3==0) {
            assert(!lfs_unmount(&fs));
            assert(!lfs_mount(&fs,&c));
            jacce_prepare_init(&fs);
        }
        assert(readImage(sentinel)==page && !memcmp(output,before,page));
        assert(readImage(path[p])==page && !memcmp(output,after,page));
    }
    assert(!lfs_unmount(&fs));
    assert(groups>0);
    printf("PASS 34 idle interruptions, 1000 idle cycles and live-block checks, %u grouped erases\n",groups);
}
int main(void) {
    memset(medium,255,sizeof(medium));
    assert(jacce_flash_erase(&cfg,blocks)==LFS_ERR_CORRUPT && erases==0);
    assert(!jacce_flash_erase(&cfg,3) && erases==1);
    // A prepared block with a changed tail must be erased again.
    ahead.stop=blocks;
    ahead.ready=1;
    ahead.prepared[0]=1u<<3;
    medium[3][bytes-1]=254;
    assert(!jacce_flash_erase(&cfg,3) && erases==2 && !ahead.ready);
    ahead.ready=1;
    ahead.prepared[0]=1u<<3;
    assert(!jacce_flash_erase(&cfg,3) && erases==2 && !ahead.ready);
    assert(!jacce_flash_erase(&cfg,3) && erases==3);
    memset(&ahead,0,sizeof(ahead));
    jacce_disk_scratch=NULL;
    assert(!jacce_flash_erase(&cfg,3) && erases==4);
    jacce_disk_scratch=tmp;
    for (unsigned i=0;i<sizeof(before);i++) {
        before[i]=(uint8_t)(i*11+57);
        after[i]=(uint8_t)(i*73+3);
    }
    compare(255,false);
    compare(255,true);
    compare(0,false);
    compare(0,true);
    check(0,page);
    check(page,page);
    check(0,524);
    check(524,page+12);
    check(page+12,524);
    check_idle_reset();
    check_idle();
    printf("PASS %u interrupted LittleFS writes, remount, replay and private sentinel\n",faults);
    return 0;
}
