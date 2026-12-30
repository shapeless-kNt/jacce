#pragma once

#include "BackupText.h"
#include "BackupPreferences.h"
#include "BackupSD.h"
#include "BackupVolume.h"
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef JACCE_BACKUP_SD_ROOT
#define JACCE_BACKUP_SD_ROOT "/sd"
#endif

namespace jacce::fw::backup {
constexpr char archive[] = JACCE_BACKUP_SD_ROOT "/jacce.txt";
constexpr char legacyArchive[] = JACCE_BACKUP_SD_ROOT "/jacce.jbk";
constexpr char part[] = JACCE_BACKUP_SD_ROOT "/jacce.part";
constexpr char previous[] = JACCE_BACKUP_SD_ROOT "/jacce.prev";
constexpr char staging[] = JACCE_BACKUP_SD_ROOT "/JCREPLAY.BIN";

enum class Step : uint8_t { Undo=1, Install, Cleanup };
struct Journal {
    uint8_t magic[4]={'J','T','X',2};
    Step step=Step::Undo;
    uint8_t id[16]{}, digest[32]{};
    Secret temporary;
    bool valid() const {
        return !std::memcmp(magic,"JTX",3) && (magic[3]==1 || magic[3]==2) &&
            step>=Step::Undo && step<=Step::Cleanup;
    }
};

// Keep the file descriptor private. Refuse an existing file on creation.
// Short writes, failed fsync/close, extra bytes and physical EOF are distinct
// from the authenticated stream terminator.
class RawFile final : public Reader, public Writer {
    int fd=-1;
    bool writing=false;
    const char* created=nullptr;
    void (*progress)(size_t)=nullptr;
    uint64_t bytes=0;
public:
    explicit RawFile(void (*tick)(size_t)=nullptr) : progress(tick) {}
    ~RawFile() {
        const int saved=errno;
        if (fd>=0) ::close(fd);
        // Only a successful O_EXCL grants ownership, including a failed
        // first header write that left a zero-byte file on a full card.
        if (created) ::unlink(created);
        errno=saved;
    }
    RawFile(const RawFile&)=delete;
    bool open(const char* path,bool create=false) {
        writing=create;
        fd=::open(path,create ? O_CREAT|O_EXCL|O_WRONLY : O_RDONLY,0600);
        if (fd>=0 && create) created=path;
        return fd>=0;
    }
    bool write(const void* p,size_t n) override {
        if (n>UINT32_MAX-bytes) { errno=ENOSPC; return false; }
        const auto written=::write(fd,p,n);
        if (written!=ssize_t(n)) {
            if (written>=0) errno=ENOSPC;
            return false;
        }
        bytes+=n;
        if (progress) progress(n);
        return true;
    }
    bool read(void* p,size_t n) override {
        if (::read(fd,p,n)!=ssize_t(n)) return false;
        if (progress) progress(n);
        return true;
    }
    bool finish() {
        uint8_t tail;
        const bool ok=writing ? ::fsync(fd)==0 : ::read(fd,&tail,1)==0;
        const int rc=::close(fd);
        fd=-1;
        if (ok && !rc) created=nullptr;
        return ok && !rc;
    }
};

// The file on SD is always printable text for generation 5. Only the
// private transaction replay and legacy archives have binary framing.
class FileStream final : public Reader, public Writer {
    RawFile raw;
    TextStream text;
    bool first=true, armored=false;
public:
    explicit FileStream(void (*tick)(size_t)=nullptr):raw(tick) {}
    bool open(const char* path,bool create=false) {
        if (!path || !raw.open(path,create)) return false;
        armored=create && !std::strcmp(path,part);
        return !armored || (text.begin(nullptr,&raw) && text.section(textHeader));
    }
    bool write(const void* p,size_t n) override {
        if (!armored) return raw.write(p,n);
        if (!text.write(p,n)) return false;
        if (!first) return true;
        first=false;
        return n==sizeof(Header) && text.section(body);
    }
    bool read(void* p,size_t n) override {
        if (!first) return armored ? text.read(p,n) : raw.read(p,n);
        first=false;
        // The public header is a complete, bounded record. Reading it
        // during PIN entry never requires buffering a ciphertext frame.
        static_assert(sizeof(textHeader)-1<sizeof(Header));
        constexpr size_t prefix=sizeof(textHeader)-1;
        if (n!=sizeof(Header) || !raw.read(p,prefix)) return false;
        armored=!std::memcmp(p,textHeader,prefix);
        if (armored) {
            if (!text.begin(&raw,nullptr) || !text.read(p,n) || !text.section(body)) return false;
        } else if (!raw.read(static_cast<uint8_t*>(p)+prefix,n-prefix)) return false;
        return (static_cast<const uint8_t*>(p)[3]==5)==armored;
    }
    bool finish() { return (!armored || text.section(endText)) && raw.finish(); }
};

inline bool regularFile(const char* path) {
    struct stat s{};
#ifdef ESP_PLATFORM
    if (::stat(path,&s)) return false;
#else
    if (::lstat(path,&s)) return false;
#endif
    if (S_ISREG(s.st_mode)) return true;
    errno=EINVAL;
    return false;
}
// Only absence permits fallback. A broken or inaccessible higher-priority
// file must never silently select an older snapshot with the same PIN.
inline const char* selectedArchive() {
    for (const char* path : {archive,previous,legacyArchive}) {
        if (regularFile(path)) return path;
        if (errno!=ENOENT) break;
    }
    return nullptr;
}
enum class FileState { Missing, Ours, Unknown };
inline FileState identify(const char* path,uint8_t* version=nullptr) {
    if (!regularFile(path)) return errno==ENOENT ? FileState::Missing : FileState::Unknown;
    FileStream f;
    Header h;
    if (!f.open(path) || !f.read(&h,sizeof h) || !h.valid()) return FileState::Unknown;
    if (version) *version=h.format[3];
    return FileState::Ours;
}
inline bool removeOwned(const char* path) {
    auto kind=identify(path);
    return kind==FileState::Missing || (kind==FileState::Ours && ::unlink(path)==0);
}
// Both generations used the same temporary names. Recover the previous
// complete file to its own generation's path only if that path is absent.
// Never replace an existing .jbk, even if the host supports atomic overwrite.
inline bool recoverPrevious(bool publishing=false) {
    uint8_t version=0;
    const auto old=identify(previous,&version);
    if (old!=FileState::Ours) return old==FileState::Missing;
    const auto* target=version<5 ? legacyArchive : archive;
    if (regularFile(target)) {
        // A foreign .jbk must not cause the only legacy copy to be
        // discarded when .prev is reused for the next text rotation.
        return !publishing || version==5 || identify(target)==FileState::Ours;
    }
    return errno==ENOENT && ::rename(previous,target)==0;
}
inline bool recoverArchive() {
    // Never promote an unverified partial, even if it is the only file.
    return identify(archive)!=FileState::Unknown && recoverPrevious() && removeOwned(part);
}
inline bool publish() {
    uint8_t version=0;
    if (identify(part,&version)!=FileState::Ours || version!=5 || !recoverPrevious(true)) return false;
    const auto active=identify(archive);
    if (active==FileState::Unknown) return false;
    if (active==FileState::Missing) return ::rename(part,archive)==0;
    if (!removeOwned(previous) || ::rename(archive,previous)) return false;
    if (::rename(part,archive)) {
        ::rename(previous,archive);
        return false;
    }
    return removeOwned(previous);
}

// The journal never contains a PIN, the PIN-derived key, or a copy of the
// user's archive. A new random key protects only this restore's replay file.
// Undo and Install make the only irreversible boundary explicit.
template<class Device> class Transaction {
    Device& dev;
    Buffers input, output;
    PreferencesImage prefs;
    PortableVolume volume;
    uint8_t page[Sector], check[Sector];

    enum class Pass { Check, Before, Apply, Confirm };
    bool flash(Reader& in,Pass pass) {
        for (size_t offset=0;offset<dev.layout.dataBytes;offset+=Sector) {
            if (!in.read(page,Sector)) return false;
            if (pass==Pass::Apply || pass==Pass::Confirm) {
                if (!dev.load(offset,check)) return false;
                if (std::memcmp(page,check,Sector) &&
                    (pass==Pass::Confirm || !dev.store(offset,page) ||
                     !dev.load(offset,check) || std::memcmp(page,check,Sector)))
                    return false;
            }
        }
        return true;
    }
    static Header replayHeader(const Journal& j) {
        Header h;
        h.format[3]=j.magic[3];
        std::memcpy(h.salt,j.id,16);
        std::memcpy(h.prefix,h.legacy() ? "REPLAY01" : "REPLAY02",8);
        return h;
    }
    // A replay contains the original preferences first, then the new
    // filesystem and preferences. Authenticate all of it before authorizing
    // any writes. A second authenticated pass prevents card substitution.
    bool replay(Journal& j,Pass pass) {
        Header h,expected=replayHeader(j);
        FileStream file(Device::tick);
        if (!file.open(staging) || !file.read(&h,sizeof h) || std::memcmp(&h,&expected,sizeof h)) return false;
        Decoder in(file,input,h,j.temporary);
        // A replay, unlike an archive, belongs to one target partition.
        // A firmware change during an interrupted install cannot retarget it.
        if (!dev.layout.valid()) return false;
        if (h.legacy()) {
            if (dev.layout.dataBase!=0x810000 || dev.layout.dataBytes!=LegacyBytes) return false;
        } else {
            Layout target{};
            if (!in.read(&target,sizeof target) || std::memcmp(&target,&dev.layout,sizeof target)) return false;
        }
        if (!prefs.read(in)) return false;
        if (pass==Pass::Before) return prefs.matches() || prefs.replace();
        return flash(in,pass) && prefs.read(in) && in.finish() && file.finish() &&
            (pass!=Pass::Confirm || prefs.matches());
    }

public:
    explicit Transaction(Device& d):dev(d) {}
    bool conversionFailed() const { return volume.conversionFailed(); }
    ~Transaction() {
        mbedtls_platform_zeroize(page,sizeof page);
        mbedtls_platform_zeroize(check,sizeof check);
    }
    bool save(const Header& h,const Secret& key) {
        if (!h.valid() || h.format[3]!=5 || !dev.layout.valid() || !prefs.capture() ||
            !prefs.modemProfiles(h.format[3],true)) return false;
        FileStream file(Device::tick);
        if (!file.open(part,true)) return false;
        Encoder out(file,output,h,key);
        TextStream doc;
        return doc.begin(nullptr,&out) && doc.section(preferences) && prefs.write(doc) &&
            doc.section(internalFiles) && volume.save(dev,doc) &&
            doc.section(cardFiles) && dev.saveCard(doc) && doc.section(endText) &&
            out.finish() && file.finish();
    }

private:
    // Verification and staging must consume exactly the same document,
    // including the authenticated terminator and physical EOF.
    bool consume(FileStream& file,const Header& h,const Secret& key,Journal* journal) {
        Decoder decrypted(file,input,h,key);
        TextStream doc;
        const bool current=h.format[3]==5;
        if (current && (!doc.begin(&decrypted,nullptr) || !doc.section(preferences))) return false;
        Reader& in=current ? static_cast<Reader&>(doc) : static_cast<Reader&>(decrypted);
        FileStream tmp(Device::tick);
        if (journal && (!dev.random(journal->id,16) || !dev.random(journal->temporary.bytes,32) ||
            !prefs.capture() || !tmp.open(staging,true))) return false;
        if (journal) {
            journal->magic[3]=2;
            Encoder out(tmp,output,replayHeader(*journal),journal->temporary);
            if (!out.write(&dev.layout,sizeof dev.layout) || !prefs.write(out) ||
                !readInternal(in,doc,h.format[3],&out) || !prefs.write(out) ||
                !out.finish() || !tmp.finish()) return false;
        } else if (!readInternal(in,doc,h.format[3],nullptr)) return false;
        return (!current || doc.section(cardFiles)) &&
            sd::restore(in,journal!=nullptr,journal ? journal->id : nullptr,journal ? journal->digest : nullptr) &&
            (!current || doc.section(endText)) && decrypted.finish() && file.finish();
    }
    bool readInternal(Reader& in,TextStream& doc,uint8_t version,Writer* replay) {
        return prefs.read(in) && prefs.modemProfiles(version) &&
            (version!=5 || doc.section(internalFiles)) && volume.read(dev,version,in,replay,page);
    }
    bool load(const char* path,const Header& expected,const Secret& key,Journal* journal) {
        FileStream file(Device::tick);
        Header h;
        return dev.layout.valid() && file.open(path) && file.read(&h,sizeof h) && h.valid() &&
            !std::memcmp(&h,&expected,sizeof h) && consume(file,h,key,journal);
    }
public:
    bool verify(const char* path,const Header& expected,const Secret& key) {
        return load(path,expected,key,nullptr);
    }
    bool stage(const Header& expected,const Secret& key,Journal& j) {
        return load(selectedArchive(),expected,key,&j) && sd::ready(j.id,j.digest) && replay(j,Pass::Check);
    }

    bool install(Journal& j) {
        // A failure while allocating NVS keys never starts a flash erase.
        // On interruption at this point the old settings are reinstated.
        if (!j.valid() || !sd::ready(j.id,j.digest) || !replay(j,Pass::Check) ||
            !prefs.fitsRestore(sizeof j) ||
            !dev.persist(j,Step::Undo) || !prefs.replace() || !dev.persist(j,Step::Install))
            return false;
        return resume(j);
    }

    bool resume(Journal& j) {
        if (!j.valid()) return false;
        if (j.step==Step::Undo) {
            if (!replay(j,Pass::Check) || !replay(j,Pass::Before) || !dev.clear()) return false;
            return sd::discard() && removeOwned(staging);
        }
        if (j.step==Step::Install) {
            if (!sd::ready(j.id,j.digest) || !replay(j,Pass::Check) ||
                (!prefs.matches() && !prefs.replace()) ||
                !replay(j,Pass::Apply) || !replay(j,Pass::Confirm) ||
                !sd::commit(j.id) || !dev.persist(j,Step::Cleanup))
                return false;
        }
        return sd::finish(j.id,j.digest) && removeOwned(staging) && dev.clear();
    }
};
}
