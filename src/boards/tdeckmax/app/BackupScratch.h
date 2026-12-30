#pragma once

#include "BackupArchive.h"
#include <cerrno>
#include <fcntl.h>
#include <memory>
#include <new>
#include <sys/stat.h>
#include <unistd.h>

#ifndef JACCE_BACKUP_SD_ROOT
#define JACCE_BACKUP_SD_ROOT "/sd"
#endif

namespace jacce::fw::backup {

// Volatile block device. Only encrypted records live on the card.
// The caller owns the card exclusively and supplies a fresh, independent
// random key for EVERY begin(), including for the other migration volume.
// No key or index is persisted. An interrupted scratch session is disposable.
class Scratch {
    static constexpr uint32_t sector = 4096;
    // Bound the *file* offset, including each tag and the header, even
    // on a driver with signed 32-bit off_t. Allocation can still fail.
    static constexpr uint32_t limit = (INT32_MAX - 40) / (sector + 16) * sector;

    static const char* path(bool legacy) {
        return legacy ? JACCE_BACKUP_SD_ROOT "/JCLFSOLD.TMP" : JACCE_BACKUP_SD_ROOT "/JCLFS.TMP";
    }
    static bool validSize(uint32_t n) { return n && n <= limit && n % sector == 0; }

    struct Stamp {
        uint8_t magic[16] = {'J','A','C','C','E','-','S','C','R','A','T','C','H',0,1,0};
        uint32_t size = 0, inverse = 0;
        uint8_t session[16]{};
        explicit Stamp(bool legacy) { magic[15] = legacy; }
    };
    struct Record { uint8_t cipher[sector], tag[16]; };
    static_assert(sizeof(Stamp) == 40 && sizeof(Record) == sector + 16);
    static off_t offset(uint32_t index) { return off_t(sizeof(Stamp) + index * sizeof(Record)); }

    // One plaintext sector plus a separate I/O buffer for GCM authenticated
    // decryption. Never let a physical slot above 4095 truncate or borrow
    // bits from the nonce counter. Revision zero represents erased flash.
    struct Entry { uint32_t slot, revision; };
    // Allocate physical slots consecutively on
    // first use, even when the highest logical sector is written first.
    struct Memory {
        mbedtls_gcm_context gcm;
        std::unique_ptr<Entry[]> index;
        uint8_t plain[sector];
        Record record;
        Memory() { mbedtls_gcm_init(&gcm); }
        ~Memory() {
            mbedtls_gcm_free(&gcm);
            mbedtls_platform_zeroize(plain, sizeof plain);
            mbedtls_platform_zeroize(&record, sizeof record);
        }
    };
    std::unique_ptr<Memory> mem;
    Stamp stamp;
    int fd = -1;
    uint32_t allocated = 0, cached = UINT32_MAX;
    bool good = false, dirty = false;
    void (*progress)(size_t) = nullptr;

    // Once the key is gone we can only recognize a reserved file by its
    // format and bounds. Permit a partial last record after a power cut.
    // During normal cleanup require the exact stamp from this session.
    static bool remove(bool legacy, const Stamp* expected = nullptr) {
        const char* name = path(legacy);
        struct stat st{};
#ifdef ESP_PLATFORM
        const int rc = ::stat(name, &st);
#else
        const int rc = ::lstat(name, &st);
#endif
        if (rc) return !expected && errno == ENOENT;
        if (!S_ISREG(st.st_mode) || st.st_size < off_t(sizeof(Stamp))) return false;
        const int file = ::open(name, O_RDONLY);
        if (file < 0) return false;
        Stamp s(legacy);
        const bool full = ::read(file, &s, sizeof s) == ssize_t(sizeof s);
        return ::close(file) == 0 && full &&
            !std::memcmp(s.magic, Stamp(legacy).magic, sizeof s.magic) &&
            validSize(s.size) && s.inverse == ~s.size && st.st_size <= offset(s.size / sector) &&
            (!expected || !std::memcmp(&s, expected, sizeof s)) && ::unlink(name) == 0;
    }

    bool put(const void* data, size_t n) {
        const auto written = ::write(fd, data, n);
        if (written == ssize_t(n)) return true;
        if (written >= 0) errno = ENOSPC;
        return false;
    }
    bool intact() const {
        // A writable seek may extend the file. Reject a truncated file
        // before any such seek, including one to an existing sector.
        struct stat st{};
        return !::fstat(fd, &st) && st.st_size == offset(allocated);
    }
    bool position(uint32_t index) const {
        const auto pos = offset(index);
        return intact() && ::lseek(fd, pos, SEEK_SET) == pos;
    }

    // Nonces are (volume, logical sector, revision). Revision zero is
    // reserved for the stamp. GCM binds the nonce and the format stamp to
    // each record. Never read a counter from SD or retry a failed seal.
    bool flush() {
        if (!dirty) return true;
        auto& entry = mem->index[cached];
        const uint32_t physical = entry.revision ? entry.slot : allocated;
        const uint32_t revision = entry.revision;
        if (revision == UINT32_MAX || !position(physical)) return good = false;
        const uint32_t nonce[] = {stamp.magic[15], cached, revision + 1};
        auto& r = mem->record;
        if (mbedtls_gcm_crypt_and_tag(&mem->gcm, MBEDTLS_GCM_ENCRYPT, sector,
                reinterpret_cast<const uint8_t*>(nonce), sizeof nonce,
                reinterpret_cast<const uint8_t*>(&stamp), sizeof stamp, mem->plain,
                r.cipher, sizeof r.tag, r.tag) || !put(&r, sizeof r)) return good = false;
        if (!entry.revision) ++allocated;
        entry = {physical, revision + 1};
        dirty = false;
        if (progress) progress(0);
        return true;
    }
    bool load(uint32_t block) {
        if (cached == block) return true;
        if (!flush()) return false;
        const auto entry = mem->index[block];
        if (!entry.revision) {
            std::memset(mem->plain, 0xff, sector);
        } else {
            const uint32_t nonce[] = {stamp.magic[15], block, entry.revision};
            auto& r = mem->record;
            if (!position(entry.slot) || ::read(fd, &r, sizeof r) != ssize_t(sizeof r) ||
                mbedtls_gcm_auth_decrypt(&mem->gcm, sector,
                    reinterpret_cast<const uint8_t*>(nonce), sizeof nonce,
                    reinterpret_cast<const uint8_t*>(&stamp), sizeof stamp,
                    r.tag, sizeof r.tag, r.cipher, mem->plain)) return good = false;
        }
        cached = block;
        if (progress) progress(0);
        return true;
    }
    bool transfer(size_t at, uint8_t* out, const uint8_t* src, size_t n) {
        if (!good || at > stamp.size || n > stamp.size - at || (n && !out && !src)) return false;
        while (n) {
            if (!load(at / sector)) return false;
            const size_t within = at % sector;
            const size_t take = std::min<size_t>(n, sector - within);
            if (src) {
                std::memcpy(mem->plain + within, src, take);
                dirty = true;
                src += take;
            } else {
                std::memcpy(out, mem->plain + within, take);
                out += take;
            }
            at += take;
            n -= take;
        }
        return true;
    }

public:
    explicit Scratch(bool legacySource = false) : stamp(legacySource) {}
    Scratch(const Scratch&) = delete;
    ~Scratch() {
        const int saved = errno;
        close();
        errno = saved;
    }
    bool begin(uint32_t size, const Secret& randomKey, void (*tick)(size_t)) {
        if (fd >= 0 || !validSize(size)) return false;
        std::unique_ptr<Memory> m(new (std::nothrow) Memory);
        if (!m) return false;
        m->index.reset(new (std::nothrow) Entry[size / sector]());
        if (!m->index || mbedtls_gcm_setkey(&m->gcm, MBEDTLS_CIPHER_ID_AES,
                                             randomKey.bytes, 256)) return false;
        stamp.size = size;
        stamp.inverse = ~size;
        const uint32_t nonce[] = {stamp.magic[15], 0, 0};
        if (mbedtls_gcm_crypt_and_tag(&m->gcm, MBEDTLS_GCM_ENCRYPT, 0,
                reinterpret_cast<const uint8_t*>(nonce), sizeof nonce,
                reinterpret_cast<const uint8_t*>(&stamp), sizeof stamp - sizeof stamp.session,
                m->plain, m->record.cipher, sizeof stamp.session, stamp.session)) return false;
        const auto* name = path(stamp.magic[15]);
        fd = ::open(name, O_CREAT | O_EXCL | O_RDWR, 0600);
        if (fd < 0) return false;
        if (!put(&stamp, sizeof stamp) || ::fsync(fd)) {
            const int saved = errno;
            ::close(fd);
            fd = -1;
            ::unlink(name); // O_EXCL granted ownership even on a short stamp write.
            errno = saved;
            return false;
        }
        mem = std::move(m);
        progress = tick;
        allocated = 0;
        cached = UINT32_MAX;
        dirty = false;
        return good = true;
    }
    bool read(size_t at, void* out, size_t n) {
        return transfer(at, static_cast<uint8_t*>(out), nullptr, n);
    }
    bool write(size_t at, const void* bytes, size_t n) {
        return transfer(at, nullptr, static_cast<const uint8_t*>(bytes), n);
    }
    bool erase(size_t at) {
        if (!good || at >= stamp.size || at % sector || !load(at / sector)) return false;
        std::memset(mem->plain, 0xff, sector);
        dirty = mem->index[cached].revision != 0;
        return true;
    }
    bool sync() {
        if (!good || !flush()) return false;
        Stamp disk(stamp.magic[15]);
        if (::fsync(fd) || !intact() || ::lseek(fd, 0, SEEK_SET) != 0 ||
            ::read(fd, &disk, sizeof disk) != ssize_t(sizeof disk) ||
            std::memcmp(&disk, &stamp, sizeof stamp)) return good = false;
        cached = UINT32_MAX; // authenticate from disk on the next read
        if (progress) progress(0);
        return true;
    }
    bool close() {
        if (fd < 0) return true;
        const bool synced = sync();
        const int rc = ::close(fd);
        fd = -1;
        good = false;
        mem.reset();
        return remove(stamp.magic[15], &stamp) && !rc && synced;
    }
    // Offline only, before opening either volume, e.g. after a reset.
    static bool discard() {
        const bool current = remove(false);
        return remove(true) && current;
    }
};

} // namespace jacce::fw::backup
