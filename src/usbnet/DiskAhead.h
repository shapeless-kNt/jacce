// Exclusive USB boot only. No raw address is ever derived from the host.
// At session start take a conservative snapshot including both metadata
// copies, orphans and private files. A bit can only become MORE restrictive
// as this session allocates. The allocator's own free list is the second
// requirement. Do not prepare anything when either check fails.
#pragma once
enum { JacceMaxBlocks = 2048 };
struct JacceAhead {
    uint8_t reserved[JacceMaxBlocks/8];
    lfs_block_t start, next, stop;
    uint8_t prepared[JacceMaxBlocks/8];
    unsigned ready;
};
static struct JacceAhead ahead;

static int jacce_guard_block(void *ctx,lfs_block_t block) {
    const lfs_t *fs = (const lfs_t *)ctx;
    if (!fs || block >= fs->block_count || block >= JacceMaxBlocks) return LFS_ERR_CORRUPT;
    ahead.reserved[block/8] |= 1u << (block % 8);
    return 0;
}

static void jacce_prepare_init(lfs_t *fs) {
    memset(&ahead,0,sizeof(ahead));
    if (!fs || fs->mlist || !fs->block_count || fs->block_count > JacceMaxBlocks ||
            fs->cfg->compact_thresh != (lfs_size_t)-1 ||
            fs->cfg->block_size != JACCE_BLOCK || fs->cfg->lookahead_size*8 < fs->block_count ||
            lfs_fs_gc(fs) || fs->lookahead.size != fs->block_count ||
            lfs_fs_traverse(fs,jacce_guard_block,fs)) return;
    ahead.start = fs->lookahead.start;
    ahead.next = fs->lookahead.next;
    ahead.stop = fs->lookahead.size;
}

// Block numbers returned by LittleFS are never taken from USB. The
// callback records every allocation, even on a failed or skipped erase.
static bool jacce_disk_claim(lfs_block_t block) {
    if (!ahead.stop || block >= ahead.stop) return false;
    const uint8_t mask = 1u << (block % 8);
    ahead.reserved[block/8] |= mask;
    if (ahead.prepared[block/8] & mask) {
        ahead.prepared[block/8] &= (uint8_t)~mask;
        --ahead.ready;
        return true;
    }
    return false;
}

// Keep the original allocation order. Never cross a window boundary
// or touch either superblock, an allocated block or a block in use.
static bool jacce_available(lfs_t *fs, lfs_block_t pos, lfs_block_t block) {
    return pos >= fs->lookahead.next && pos < ahead.stop &&
           block >= 2 && block < ahead.stop &&
           block == (ahead.start + pos) % fs->block_count &&
           !(fs->lookahead.buffer[pos/8] & (1u << (pos%8))) &&
           !(ahead.reserved[block/8] & (1u << (block%8))) &&
           block != fs->rcache.block && block != fs->pcache.block;
}

// One erase command. Use the larger flash command only for a complete,
// aligned, contiguous group of free blocks, with no wrap. Verify every
// block before offering any of them to the filesystem.
static bool jacce_prepare_one(lfs_t *fs, unsigned target) {
    if (!ahead.stop || !fs || fs->mlist || ahead.ready >= target ||
            fs->cfg->block_size != JACCE_BLOCK || fs->cfg->lookahead_size*8 < ahead.stop ||
            fs->block_count != ahead.stop || fs->lookahead.start != ahead.start ||
            fs->lookahead.size != ahead.stop || fs->lookahead.next >= ahead.stop) return false;
    if (ahead.next < fs->lookahead.next) ahead.next = fs->lookahead.next;
    while (ahead.next < ahead.stop) {
        const lfs_block_t pos = ahead.next++;
        const lfs_block_t block = (ahead.start + pos) % fs->block_count;
        if (!jacce_available(fs,pos,block)) continue;
        unsigned n=1;
        if (block%16==0 && target-ahead.ready>=16) {
            while (n<16 && jacce_available(fs,pos+n,block+n)) ++n;
            if (n<16) n=1;
        }
        ahead.next+=n-1;
        for (unsigned i=block;i<block+n;++i) ahead.reserved[i/8] |= 1u << (i%8);
        const int error = n==1 ? jacce_original_erase(fs->cfg,block)
                               : jacce_erase_group(fs->cfg,block);
        if (error) { ahead.stop=0; return false; }
        for (unsigned i=block;i<block+n;++i) {
            if (!jacce_blank(fs->cfg,i)) { ahead.stop=0; return false; }
        }
        for (unsigned i=block;i<block+n;++i) ahead.prepared[i/8] |= 1u << (i%8);
        ahead.ready+=n;
        return true;
    }
    return false;
}
