// Built in the private copy of esp_littlefs.c. The mount lock protects
// both scratch buffers, including during filesystem maintenance.
#include "esp_heap_caps.h"
static esp_littlefs_t *jacce_disk;
static uint32_t *jacce_disk_scratch;
static void *jacce_disk_file_buffer;
static uint32_t jacce_disk_blocks;
static unsigned jacce_goal=32;
static const uint8_t *jacce_map;
static esp_partition_mmap_handle_t jacce_map_handle;
#define jacce_original_erase littlefs_esp_part_erase
static int jacce_erase_group(const struct lfs_config *c, lfs_block_t block) {
    const esp_littlefs_t *e = c->context;
    if (e != jacce_disk || block%16 || block<16 || c->block_size!=4096 ||
            block>=jacce_disk_blocks || jacce_disk_blocks-block<16 ||
            e->partition->address%65536) return LFS_ERR_CORRUPT;
    return esp_partition_erase_range(e->partition,block*4096,65536) == ESP_OK ? 0 : LFS_ERR_IO;
}
#include "DiskFlash.h"

static int jacce_disk_read(const struct lfs_config *c, lfs_block_t block,
                           lfs_off_t off, void *data, lfs_size_t n) {
    if (block >= jacce_disk_blocks || off > JACCE_BLOCK || n > JACCE_BLOCK-off) return LFS_ERR_IO;
    memcpy(data, jacce_map + block * JACCE_BLOCK + off, n);
    return 0;
}

bool jacce_disk_begin(void) {
    int index;
    if (jacce_disk || esp_littlefs_by_label("littlefs", &index) != ESP_OK) return false;
    esp_littlefs_t *e = _efs[index];
    sem_take(e);
    const esp_partition_t *p = e->partition;
    if (!p || p->encrypted || e->read_only || e->fd_count || !e->fs ||
            e->fs->cfg != &e->cfg || e->cfg.block_size != JACCE_BLOCK ||
            !e->fs->block_count || e->fs->block_count > p->size / JACCE_BLOCK ||
            e->cfg.erase != littlefs_esp_part_erase || e->cfg.prog != littlefs_esp_part_write) {
        sem_give(e);
        return false;
    }
    jacce_disk_blocks = e->fs->block_count;
    // Both allocations are optional. No external RAM is passed to the
    // flash driver when a dedicated internal file buffer is available.
    jacce_disk_file_buffer = heap_caps_malloc(e->cfg.cache_size, MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    jacce_disk_scratch = heap_caps_malloc(JACCE_BLOCK, MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    const void *addr = NULL;
    if (esp_partition_mmap(p, 0, p->size, ESP_PARTITION_MMAP_DATA, &addr, &jacce_map_handle) == ESP_OK) {
        jacce_map = addr;
        e->cfg.read = jacce_disk_read;
    }
    e->cfg.erase = jacce_flash_erase;
    jacce_disk = e;
    sem_give(e);
    return true;
}

void jacce_disk_prepare(void) {
    esp_littlefs_t *e = jacce_disk;
    if (!e || !jacce_disk_scratch) return;
    sem_take(e);
    if (!e->fd_count) {
        // Populate the filesystem allocation window without compacting
        // directories. The snapshot can only veto an allocation.
        lfs_size_t saved = e->cfg.compact_thresh;
        e->cfg.compact_thresh = (lfs_size_t)-1;
        jacce_prepare_init(e->fs);
        e->cfg.compact_thresh = saved;
    }
    sem_give(e);
}

void jacce_disk_idle(void) {
    esp_littlefs_t *e = jacce_disk;
    if (!e || !ahead.stop || ahead.ready >= jacce_goal || ahead.next >= ahead.stop) return;
    sem_take(e);
    if (!e->fd_count) jacce_prepare_one(e->fs, jacce_goal);
    sem_give(e);
}

bool jacce_disk_commit(const char *path, const void *data, size_t size) {
    esp_littlefs_t *e = jacce_disk;
    if (!e || !data || !size || size > 16384+12 || strncmp(path,"/littlefs/.internal1/",21)) return false;
    sem_take(e);
    // If a large write consumes the idle reserve, prepare the next
    // allocation before opening the file. At most one command. When
    // fragmented, this is the same single erase it would require anyway.
    if (!e->fd_count && size >= JACCE_BLOCK && ahead.ready < size/JACCE_BLOCK+1)
        jacce_prepare_one(e->fs, jacce_goal);
    int err = jacce_disk_replace(e->fs, path + sizeof("/littlefs") - 1, data, size);
    // Small initial reserve. Only expand after sustained writes, up to
    // 192 sectors of physical flash (under 10% of the board data partition).
    // No work is queued once the current allocation window runs out.
    if (!err && ahead.stop && size >= 4096 && jacce_goal < 192) {
        jacce_goal += 2*(size/JACCE_BLOCK);
        if (jacce_goal > 192) jacce_goal = 192;
    }
    sem_give(e);
    return err == 0;
}
