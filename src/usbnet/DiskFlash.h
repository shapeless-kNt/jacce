// Included by the pinned LittleFS port and by the power-cut tests.
// The USB boot owns the mount exclusively. Never apply these callbacks to
// another volume, a normal boot, an encrypted partition or a card.
#pragma once

enum { JACCE_BLOCK = 4096 };
static bool jacce_blank(const struct lfs_config *c, lfs_block_t block) {
    uint32_t *buffer = jacce_disk_scratch;
    if (!buffer || c->block_size != JACCE_BLOCK || block >= jacce_disk_blocks ||
            c->read(c, block, 0, buffer, JACCE_BLOCK)) return false;
    for (size_t i=0; i<JACCE_BLOCK/sizeof(*buffer); ++i) {
        if (buffer[i] != UINT32_MAX) return false;
    }
    return true;
}

#include "DiskAhead.h"

// Trust only an erase completed AND verified in this mount. Consume
// the token before returning. Recheck all bytes at the point of use.
// A reset, read error, or non-blank word forces a full normal erase.
static int jacce_flash_erase(const struct lfs_config *c, lfs_block_t block) {
    if (c->block_size != JACCE_BLOCK || block >= jacce_disk_blocks) return LFS_ERR_CORRUPT;
    if (jacce_disk_claim(block) && jacce_blank(c,block)) return 0;
    return jacce_original_erase(c,block);
}

// The VFS syncs O_TRUNC immediately. Instead use the native atomic
// replacement of an existing LittleFS file, with just one directory
// commit on close. A new file still goes through a temporary name. It
// must never appear as an empty page after a reset during creation.
static int jacce_disk_replace(lfs_t *fs, const char *path, const void *data, lfs_size_t size) {
    const char *pending = "/.internal1/pending";
    lfs_file_t file;
    const struct lfs_file_config config = {.buffer = jacce_disk_file_buffer};
    int flags = LFS_O_WRONLY | LFS_O_TRUNC;
    int err = lfs_file_opencfg(fs, &file, path, flags, &config);
    const bool create = err == LFS_ERR_NOENT;
    if (create) err = lfs_file_opencfg(fs, &file, pending, flags | LFS_O_CREAT, &config);
    if (err) return err;
    const lfs_ssize_t written = lfs_file_write(fs, &file, data, size);
    if (written != (lfs_ssize_t)size) {
        // Explicitly suppress the close-time commit on *any* short write.
        file.flags |= LFS_F_ERRED;
        lfs_file_close(fs, &file);
        return written < 0 ? (int)written : LFS_ERR_IO;
    }
    err = lfs_file_close(fs, &file);
    if (err || !create) return err;
    return lfs_rename(fs, pending, path);
}
