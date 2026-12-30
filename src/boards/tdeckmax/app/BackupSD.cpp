#include "BackupSD.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <memory>
#include <new>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>
#include <mbedtls/sha256.h>
#ifdef ESP_PLATFORM
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

#ifndef JACCE_BACKUP_SD_ROOT
#define JACCE_BACKUP_SD_ROOT "/sd"
#endif

namespace jacce::fw::backup::sd {
namespace {

// Keep reserved directories the same length as the live names so every VFS
// path that can be saved can also be staged, checked and removed.
struct Root { const char *live, *next, *old; };
constexpr Root roots[] = {
    {JACCE_BACKUP_SD_ROOT "/jacce", JACCE_BACKUP_SD_ROOT "/JCBN1", JACCE_BACKUP_SD_ROOT "/JCBO1"},
    {JACCE_BACKUP_SD_ROOT "/Voice", JACCE_BACKUP_SD_ROOT "/JCBN2", JACCE_BACKUP_SD_ROOT "/JCBO2"},
    // Archive.inc can spill encrypted room history and log pages onto the card.
    {JACCE_BACKUP_SD_ROOT "/.jacce051", JACCE_BACKUP_SD_ROOT "/JCBN3.ARC", JACCE_BACKUP_SD_ROOT "/JCBO3.ARC"}
};
// A rename creates the destination directory entry before freeing the source.
// On a full FAT16 root (or a full FAT32 card), even a rename can therefore
// fail after the internal install. Reserve nine contiguous entries during
// staging: one short name plus eight 13-character LFN entries. Renaming this
// marker to JCSNAP.TXN releases them BEFORE we authorize any live changes.
// At most three short old names and three two-entry live names are needed.
constexpr char building[] = JACCE_BACKUP_SD_ROOT
    "/.jacce-restore-reserved-directory-space-for-installing-data-keep-card-in-device-until-restart.tmp";
constexpr size_t markerLength = sizeof building - sizeof(JACCE_BACKUP_SD_ROOT) - 1;
static_assert(markerLength > 7 * 13 && markerLength <= 8 * 13);
constexpr char legacyBuilding[] = JACCE_BACKUP_SD_ROOT "/JCSNAP.TMP";
constexpr char complete[] = JACCE_BACKUP_SD_ROOT "/JCSNAP.TXN";
constexpr unsigned count = sizeof roots / sizeof *roots;
constexpr uint8_t allRoots = (1u << count) - 1;
constexpr uint8_t end = 0, folder = 1, file = 2;
constexpr unsigned maxDepth = 16;
constexpr size_t block = 4096;
constexpr size_t pathLimit = 1024; // The virtual filesystem reserves FILENAME_MAX plus a drive prefix.
static_assert(FILENAME_MAX >= pathLimit);
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);

void cooperate() {
#ifdef ESP_PLATFORM
    static TickType_t last;
    const TickType_t now = xTaskGetTickCount();
    if (now - last >= pdMS_TO_TICKS(40)) { last = now; vTaskDelay(1); }
#endif
}

enum class Kind { Absent, Directory, File, Error };
Kind inspect(const char* path, struct stat& st) {
#ifdef ESP_PLATFORM
    const int rc = ::stat(path, &st); // FAT does not support symlinks.
#else
    const int rc = ::lstat(path, &st);
#endif
    if (rc) return errno == ENOENT ? Kind::Absent : Kind::Error;
    if (S_ISDIR(st.st_mode)) return Kind::Directory;
    if (S_ISREG(st.st_mode)) return Kind::File;
    return Kind::Error;
}
Kind inspect(const char* path) {
    struct stat st{};
    return inspect(path, st);
}

struct Path {
    char text[sizeof(JACCE_BACKUP_SD_ROOT) + pathLimit];
    explicit Path(const char* root) { std::strcpy(text, root); }
    // A name is a single FAT component. In particular reject aliases through
    // drive letters, backslashes, trailing padding, embedded NUL or dot names.
    bool append(const char* name, size_t n) {
        size_t used = std::strlen(text);
        if (!n || n > 255 || used + 1 + n >= sizeof text ||
            name[n - 1] == '.' || name[n - 1] == ' ') return false;
        for (size_t i = 0; i < n; ++i) {
            unsigned char c = name[i];
            if (c < 32 || std::strchr("\"*/:<>?\\|", c)) return false;
        }
        text[used++] = '/';
        std::memcpy(text + used, name, n);
        text[used + n] = '\0';
        return true;
    }
};

// The digest covers the exact tree encoding, including root presence, names,
// types, lengths, modification times, empty directories, EOFs and file data.
// FAT replays entries in creation order, including after a root rename.
struct Hash final : Writer {
    mbedtls_sha256_context ctx;
    bool ok;
    Hash() {
        mbedtls_sha256_init(&ctx);
        ok = mbedtls_sha256_starts(&ctx, 0) == 0;
    }
    ~Hash() override { mbedtls_sha256_free(&ctx); }
    bool write(const void* data, size_t n) override {
        return ok && mbedtls_sha256_update(&ctx, static_cast<const uint8_t*>(data), n) == 0;
    }
    bool result(uint8_t* output) {
        return ok && mbedtls_sha256_finish(&ctx, output) == 0;
    }
};

struct Source {
    Reader& reader;
    Hash* hash;
    bool take(void* data, size_t n) {
        return reader.read(data, n) && (!hash || hash->write(data, n));
    }
};

struct Buffer {
    std::unique_ptr<uint8_t[]> bytes{new (std::nothrow) uint8_t[block]};
    ~Buffer() {
        if (volatile uint8_t* p = bytes.get())
            for (size_t i = 0; i < block; ++i) p[i] = 0;
    }
};

bool readFile(const char* path, Writer& out, uint8_t* bytes, uint32_t length) {
    int fd = ::open(path, O_RDONLY);
    if (fd < 0) return false;
    bool ok = true;
    while (length && ok) {
        const size_t n = std::min<size_t>(length, block);
        ok = ::read(fd, bytes, n) == ssize_t(n) && out.write(bytes, n);
        length -= n;
        cooperate();
    }
    ok = ok && ::read(fd, bytes, 1) == 0;
    return ::close(fd) == 0 && ok;
}

// File sizes are unsigned 32-bit values even on targets where
// stat exposes the same 32 bits through a signed off_t.
template<class T> bool fitsFat(T n) {
    if constexpr (sizeof(T) > sizeof(uint32_t)) return uint64_t(n) <= UINT32_MAX;
    return true;
}

bool encodeFile(const char* path, const struct stat& st, Writer& out, uint8_t* bytes) {
    if (!fitsFat(st.st_size)) return false;
    const uint32_t length = uint32_t(st.st_size);
    // Canonical date for an uninitialized RTC outside the FAT range.
    const int64_t stamp = st.st_mtime >= 315532800LL && st.st_mtime <= 4354819199LL
        ? int64_t(st.st_mtime) : 315619200LL;
    return out.write(&length, sizeof length) && out.write(&stamp, sizeof stamp) &&
           readFile(path, out, bytes, length);
}

// An alarm may reference a WAV/MP3 anywhere in the user's SD tree. Never
// replay such a path from an archive. Store the audio as a regular file
// inside /jacce, keyed by slot and the exact original path (including case).
constexpr unsigned slots = 8;
constexpr char hex[] = "0123456789abcdef";
constexpr size_t alarmLen = 6 + 64 + 4; // .jab0-<SHA256>.wav
using AlarmName = char[alarmLen + 1];

const char* extension(const char* original) {
    if (!original || original[0] != '/') return nullptr;
    size_t n = ::strnlen(original, 241);
    if (n < 5 || n > 240) return nullptr;
    const char* ext = original + n - 4;
    if (!::strcasecmp(ext, ".wav")) return ".wav";
    if (!::strcasecmp(ext, ".mp3")) return ".mp3";
    return nullptr;
}

bool alarmName(unsigned slot, const char* original, const char* ext, AlarmName& name) {
    Hash hash;
    uint8_t bytes[32];
    if (!hash.write(original, std::strlen(original)) || !hash.result(bytes)) return false;
    std::memcpy(name, ".jab0-", 6);
    name[4] = char('0' + slot);
    for (unsigned i = 0; i < sizeof bytes; ++i) {
        name[6 + i * 2] = hex[bytes[i] >> 4];
        name[7 + i * 2] = hex[bytes[i] & 15];
    }
    std::memcpy(name + 70, ext, 5);
    return true;
}

int alarmSlot(const char* name, size_t len) {
    if (len != alarmLen || std::memcmp(name, ".jab", 4) || name[5] != '-' ||
        name[4] < '0' || name[4] > '7' || std::strspn(name + 6, hex) != 64 ||
        (std::strcmp(name + 70, ".wav") && std::strcmp(name + 70, ".mp3"))) return -1;
    return name[4] - '0';
}

bool external(const char* original, Path& path) {
    if (std::strchr(original, '~') || std::strchr(original, 127)) return false;
    for (const char* p = original + 1;;) {
        const auto* slash = std::strchr(p, '/');
        size_t len = slash ? size_t(slash - p) : std::strlen(p);
        if (!path.append(p, len)) return false;
        if (p == original + 1)
            for (const auto& root : roots)
                if (!::strcasecmp(path.text, root.live)) return false;
        if (!slash) return true;
#ifndef ESP_PLATFORM
        // FAT has no symlinks. Reject them on host filesystems as well.
        auto kind = inspect(path.text);
        if (kind != Kind::Directory && kind != Kind::Absent) return false;
#endif
        p = slash + 1;
    }
}

// Emit exactly one reserved name per selected external slot, in slot order.
// On verification the same canonical ordering is reconstructed from the card.
// This avoids duplicates when the original reappears after a previous restore.
struct AlarmFiles {
    const char* const* selected;
    AlarmName names[slots]{};
    const char* originals[slots]{};
    bool any = false;

    bool prepare() {
        if (!selected) return true;
        for (unsigned i = 0; i < slots; ++i) {
            const char* ext = extension(selected[i]);
            Path path(JACCE_BACKUP_SD_ROOT);
            if (!ext || !external(selected[i], path)) continue;
            if (!alarmName(i, selected[i], ext, names[i])) return false;
            auto kind = inspect(path.text);
            if (kind == Kind::File) originals[i] = selected[i];
            else if (kind == Kind::Absent) {
                std::strcpy(path.text, roots[0].live);
                if (!path.append(names[i], alarmLen)) return false;
                kind = inspect(path.text);
            }
            if (kind == Kind::Error) return false;
            if (kind == Kind::File) any = true;
            else names[i][0] = 0; // original unavailable: retain built-in fallback
        }
        return true;
    }

    bool remember(int slot, const char* name) {
        if (selected) return true; // prepared from the current alarm book
        if (names[slot][0]) return false; // conflicting reserved files
        std::memcpy(names[slot], name, alarmLen + 1);
        return true;
    }

    bool emit(const char* root, Writer& out, uint8_t* bytes) const {
        const uint8_t header[] = {file, alarmLen};
        for (unsigned i = 0; i < slots; ++i) {
            if (!names[i][0]) continue;
            Path path(originals[i] ? JACCE_BACKUP_SD_ROOT : root);
            if (originals[i] ? !external(originals[i], path) : !path.append(names[i], alarmLen))
                return false;
            struct stat st{};
            if (inspect(path.text, st) != Kind::File || !out.write(header, sizeof header) ||
                !out.write(names[i], alarmLen) || !encodeFile(path.text, st, out, bytes)) return false;
        }
        return true;
    }
};

enum class Walk { Save, Verify, Preflight, Erase };
bool visit(Path& path, Walk op, Writer* out, uint8_t* bytes, unsigned depth = 0,
           AlarmFiles* alarms = nullptr) {
    cooperate();
    if (op == Walk::Preflight && ::access(path.text, W_OK) != 0) return false;
    DIR* dir = ::opendir(path.text);
    if (!dir) return false;
    const size_t base = std::strlen(path.text);
    bool ok = true;
    while (ok) {
        errno = 0;
        auto* entry = ::readdir(dir);
        if (!entry) { ok = errno == 0; break; }
        const char* name = entry->d_name;
        if (!std::strcmp(name, ".") || !std::strcmp(name, "..")) continue;
        const size_t len = std::strlen(name);
        if (!path.append(name, len)) { ok = false; break; }
        struct stat st{};
        Kind kind = inspect(path.text, st);
        if (kind != Kind::Directory && kind != Kind::File) { ok = false; break; }
        // Only BasebandOta's reserved modem installation payload is omitted.
        // Retain the owner's lfota.txt manifest, all user .bin data and any
        // identically named entries outside /jacce's top level. Recovery
        // journals must hash the exact data staged for each transaction.
        if (alarms && op == Walk::Save && kind == Kind::File && !::strcasecmp(name, "lfota-stage.bin")) {
            path.text[base] = '\0';
            continue;
        }
        const int slot = alarms ? alarmSlot(name, len) : -1;
        if (slot >= 0) {
            ok = kind == Kind::File && alarms->remember(slot, name);
            path.text[base] = '\0';
            continue;
        }
        const uint8_t header[] = {kind == Kind::Directory ? folder : file, uint8_t(len)};
        if (out) ok = out->write(header, sizeof header) && out->write(name, len);
        if (ok && kind == Kind::Directory)
            ok = depth < maxDepth && visit(path, op, out, bytes, depth + 1);
        else if (ok && out)
            ok = encodeFile(path.text, st, *out, bytes);
        else if (ok && op == Walk::Preflight)
            ok = ::access(path.text, W_OK) == 0;
        else if (ok)
            ok = ::unlink(path.text) == 0;
        path.text[base] = '\0';
        cooperate();
    }
    ok = ::closedir(dir) == 0 && ok;
    if (!ok) return false;
    if (op == Walk::Erase) return ::rmdir(path.text) == 0;
    if (alarms && !alarms->emit(path.text, *out, bytes)) return false;
    return !out || out->write(&end, 1);
}

bool inspectTree(const char* root, Walk op) {
    Path path(root);
    return visit(path, op, nullptr, nullptr);
}

// Wire format: SD, version, root mask. Each present root is a sequence of
// type + byte-length + name, then nested entries or u32 size + i64 time +
// file bytes. A zero type closes that directory. All integers little endian.
bool encode(Writer& out, Walk op, uint8_t mask, uint8_t staged, const char* const* selected = nullptr) {
    Buffer b;
    AlarmFiles alarms{selected};
    if (!alarms.prepare()) return false;
    const uint8_t header[] = {'S', 'D', 1, uint8_t(mask | (alarms.any ? 1 : 0))};
    if (!b.bytes || !out.write(header, sizeof header)) return false;
    for (unsigned i = 0; i < count; ++i) {
        if (i == 0 && !(mask & 1) && alarms.any) {
            // A card containing only a selected track needs a virtual /jacce.
            if (!alarms.emit(roots[0].live, out, b.bytes.get()) || !out.write(&end, 1)) return false;
        }
        if (!(mask & (1u << i))) continue;
        Path path(staged & (1u << i) ? roots[i].next : roots[i].live);
        if (!visit(path, op, &out, b.bytes.get(), 0, i == 0 ? &alarms : nullptr))
            return false;
    }
    return true;
}

bool matches(uint8_t present, uint8_t staged, const uint8_t* digest) {
    Hash hash;
    uint8_t actual[32];
    return digest && encode(hash, Walk::Verify, present, staged) && hash.result(actual) &&
           !std::memcmp(actual, digest, sizeof actual);
}

bool decodeFile(const char* path, Source& in, uint8_t* bytes) {
    uint32_t length;
    int64_t stamp;
    if (!in.take(&length, sizeof length) || !in.take(&stamp, sizeof stamp) ||
        stamp < 315532800LL || stamp > 4354819199LL) return false;
    int fd = -1;
    if (in.hash) {
        fd = ::open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0) return false;
    }
    bool ok = true;
    while (length && ok) {
        const size_t n = std::min<size_t>(length, block);
        ok = in.take(bytes, n) && (fd < 0 || ::write(fd, bytes, n) == ssize_t(n));
        length -= n;
        cooperate();
    }
    if (fd < 0) return ok;
    ok = ok && ::fsync(fd) == 0;
    const struct utimbuf times{time_t(stamp), time_t(stamp)};
    return ::close(fd) == 0 && ok && ::utime(path, &times) == 0;
}

bool decode(Path& path, Source& in, uint8_t* bytes, unsigned depth = 0) {
    if (in.hash && ::mkdir(path.text, 0700) != 0) return false;
    const size_t base = std::strlen(path.text);
    for (;;) {
        cooperate();
        uint8_t tag, len;
        if (!in.reader.read(&tag, 1)) return false;
        if (tag == end) return !in.hash || in.hash->write(&tag,1);
        if ((tag != file && tag != folder) || !in.reader.read(&len, 1) || !len ||
            !in.reader.read(bytes, len) || !path.append(reinterpret_cast<const char*>(bytes), len))
            return false;
        // Authenticate and consume a legacy modem update, but keep both
        // the staged files and their digest free of installation payloads.
        if (!depth && tag==file && !::strcasecmp(path.text,JACCE_BACKUP_SD_ROOT "/JCBN1/lfota-stage.bin")) {
            Source skip{in.reader,nullptr};
            if (!decodeFile(path.text,skip,bytes)) return false;
            path.text[base]='\0';
            continue;
        }
        if (in.hash && (!in.hash->write(&tag,1) || !in.hash->write(&len,1) ||
                        !in.hash->write(bytes,len))) return false;
        if (tag == folder) {
            if (depth >= maxDepth || !decode(path, in, bytes, depth + 1)) return false;
        } else if (!decodeFile(path.text, in, bytes)) return false;
        path.text[base] = '\0';
    }
}

// The marker carries no secrets. It identifies exactly the two before/after
// layouts. It never authorizes a commit, which needs the internal journal.
struct Marker {
    uint8_t magic[8] = {'J','A','C','C','E','S','D',1};
    uint8_t id[16]{};
    uint8_t before = 0, after = 0;
    uint8_t check[18]{};

    bool create(const uint8_t* transaction) {
        std::memcpy(id, transaction, sizeof id);
        for (size_t i = 0; i < sizeof id; ++i) check[i] = ~id[i];
        check[16] = ~before;
        check[17] = ~after;
        const int fd = ::open(building, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0) return false;
        const bool ok = ::write(fd, this, sizeof *this) == ssize_t(sizeof *this) &&
                        ::fsync(fd) == 0;
        if (::close(fd) == 0 && ok) return true;
        ::unlink(building);
        return false;
    }
    bool load(const char* name, const uint8_t* expected) {
        int fd = ::open(name, O_RDONLY);
        if (fd < 0) return false;
        uint8_t extra;
        const bool ok = ::read(fd, this, sizeof *this) == ssize_t(sizeof *this) &&
                        ::read(fd, &extra, 1) == 0;
        if (::close(fd) != 0 || !ok || std::memcmp(magic, Marker{}.magic, sizeof magic) ||
            (expected && std::memcmp(expected, id, sizeof id)) ||
            ((before | after) & ~allRoots) ||
            check[16] != uint8_t(~before) || check[17] != uint8_t(~after)) return false;
        for (size_t i = 0; i < sizeof id; ++i)
            if (check[i] != uint8_t(~id[i])) return false;
        return true;
    }
};
static_assert(sizeof(Marker) == 44);

struct State {
    Marker m;
    const char* marker = nullptr;
    uint8_t live = 0, next = 0, old = 0;

    static bool directory(const char* path, uint8_t bit, uint8_t& mask) {
        const auto kind = inspect(path);
        if (kind == Kind::Absent) return true;
        if (kind != Kind::Directory) return false;
        mask |= bit;
        return true;
    }
    bool load(const uint8_t* id = nullptr) {
        if (inspect(JACCE_BACKUP_SD_ROOT) != Kind::Directory) return false;
        for (auto path : {building, legacyBuilding, complete}) {
            const Kind k = inspect(path);
            if (k == Kind::Absent) continue;
            if (k != Kind::File || marker || !m.load(path, id)) return false;
            marker = path;
        }
        for (unsigned i = 0; i < count; ++i) {
            uint8_t bit = 1u << i;
            const auto& r = roots[i];
            if (!directory(r.live, bit, live) || !directory(r.next, bit, next) ||
                !directory(r.old, bit, old)) return false;
        }
        if (!marker) return !next && !old;
        return !(old & ~m.before) && !(next & ~m.after);
    }
    bool rotating() const {
        // For each root only three positions are possible: not started,
        // old moved aside, or new installed. Either tree can also be absent.
        uint8_t original = m.before & ~old;
        uint8_t installed = m.after & ~next;
        return marker == complete && !(original & installed) &&
               live == (original | installed);
    }
    bool remove(bool committed) const {
        if (!marker) return true;
        if (committed) {
            if (marker != complete || next || live != m.after) return false;
        } else if (old || live != m.before) return false;
        for (unsigned i = 0; i < count; ++i)
            if (((committed ? old : next) & (1u << i)) &&
                !inspectTree(committed ? roots[i].old : roots[i].next, Walk::Erase)) return false;
        return ::unlink(marker) == 0;
    }
};
} // namespace

bool save(Writer& out, const char* const* alarms) {
    State state;
    return state.load() && !state.marker && encode(out, Walk::Save, state.live, 0, alarms);
}

std::string alarmPath(unsigned slot, const char* original) {
    const auto* ext = extension(original);
    if (!ext || slot >= slots) return original ? original : "";
    Path path(JACCE_BACKUP_SD_ROOT);
    if (!external(original, path) || inspect(path.text) != Kind::Absent) return original;
    AlarmName name;
    std::strcpy(path.text, roots[0].live);
    if (!alarmName(slot, original, ext, name) || !path.append(name, alarmLen) ||
        inspect(path.text) != Kind::File) return original;
    return path.text + std::strlen(JACCE_BACKUP_SD_ROOT);
}

bool restore(Reader& reader, bool stage, const uint8_t* id, uint8_t* digest) {
    Buffer b;
    Hash hash;
    Source in{reader, stage ? &hash : nullptr};
    uint8_t header[4];
    if (!b.bytes || !in.take(header, sizeof header) || header[0] != 'S' ||
        header[1] != 'D' || header[2] != 1 || (header[3] & ~allRoots)) return false;
    const uint8_t mask = header[3];
    if (stage) {
        State state;
        if (!id || !digest || !state.load() || state.marker) return false;
        // Discover unsupported target names and read-only files while aborting
        // is still harmless. Do not trap a device in a failing cleanup loop.
        for (unsigned i = 0; i < count; ++i)
            if ((state.live & (1u << i)) && !inspectTree(roots[i].live, Walk::Preflight))
                return false;
        state.m.before = state.live;
        state.m.after = mask;
        if (!state.m.create(id)) return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        if (!(mask & (1u << i))) continue;
        Path path(roots[i].next);
        if (!decode(path, in, b.bytes.get())) return false;
    }
    return !stage || (hash.result(digest) && ::rename(building, complete) == 0);
}

bool ready(const uint8_t* id, const uint8_t* digest) {
    State state;
    return id && state.load(id) && state.rotating() &&
           matches(state.m.after, state.next, digest);
}

bool commit(const uint8_t* id) {
    State state;
    if (!id || !state.load(id) || !state.rotating()) return false;
    for (unsigned i = 0; i < count; ++i) {
        auto& root = roots[i];
        uint8_t bit = 1u << i;
        if ((state.m.before & ~state.old & bit) && ::rename(root.live, root.old) != 0)
            return false;
        if ((state.next & bit) && ::rename(root.next, root.live) != 0) return false;
    }
    return true;
}

bool finish(const uint8_t* id, const uint8_t* digest) {
    State state;
    // Power can fail after unlinking the card marker but before the internal
    // journal is cleared. Even then require the actual installed data. A
    // missing marker alone cannot distinguish a completed card from a swap.
    return id && state.load(id) && !state.next &&
           matches(state.live, 0, digest) && state.remove(true);
}

bool discard() {
    State state;
    return state.load() && state.remove(false);
}
} // namespace jacce::fw::backup::sd
