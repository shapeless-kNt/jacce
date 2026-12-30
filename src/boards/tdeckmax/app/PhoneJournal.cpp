#include "Archive.h"
#include <ctime>
#include "app/PhoneJournal.h"
#include "core/storage/ColdBlock.h"
#include "app/PhoneRecordCodec.h"
#include <Arduino.h>
#include <SD.h>
#include <LittleFS.h>
#include <nvs.h>
#include <esp_heap_caps.h>
#include <new>
#include "config/BoardConfig.h"
#include "entropy/Entropy.h"
#include "hal/SharedSPIBus.h"
#include "storage/FlashVolume.h"
#include "util/JsonInput.h"
#include <atomic>
#include <mutex>
#include <optional>
#include <algorithm>
#include <cstring>

namespace jacce::fw::phonejournal {
namespace {
// Protect the check, append and readback as one operation even when
// the log is on internal flash and the display can keep using SPI.
std::mutex journalMutex;
namespace flash = handheld::storage::flash;
// These limits apply only to call records. SMS files remain append-only.
constexpr size_t kCallLimit = 128*1024;
constexpr size_t kCallTail = 32*1024;
constexpr uint8_t kFlashFile = 1, kOldFile = 2, kSdFile = 3;
constexpr size_t kScanBytes = 2048;
constexpr size_t kReadBatch = 500;
static_assert(kLimitLine < UINT16_MAX);
struct Paths { const char* current; const char* previous; const char* aad; };
constexpr Paths kPaths[] = {
    {SD_PATH_SMS "/in.v1", SD_PATH_SMS "/in.old", "jacce.phone.v1.inbox"},
    {SD_PATH_SMS "/out.v1", SD_PATH_SMS "/out.old", "jacce.phone.v1.outbox"},
    {SD_PATH_SMS "/call.v1", SD_PATH_SMS "/call.old", "jacce.phone.v1.calls"},
    {SD_PATH_SMS "/read.v1", nullptr, "jacce.phone.v1.read"}
};
// A separate key namespace prevents a missing card from provisioning a
// new key over the one required for that card. Never rotate or evict flash
// records. The SIM remains authoritative if local storage is unavailable.
constexpr Paths kFlash[] = {
    {"/.phone-in.v1", nullptr, "jacce.local.v1.inbox"},
    {"/.phone-out.v1", nullptr, "jacce.local.v1.outbox"},
    {"/.phone-call.v1", nullptr, "jacce.local.v1.calls"},
    {"/.phone-read.v1", nullptr, "jacce.local.v1.read"}
};
constexpr size_t kReserve = 256 * 1024;
const Paths& paths(Kind kind, bool local) {
    return (local ? kFlash : kPaths)[static_cast<unsigned>(kind)];
}
struct Key {
    uint8_t value[kKey]{};
    ~Key() { wipe(value,sizeof value); }
};

bool key(Key& key, bool create, bool local) {
    const char* name = local ? "localkey" : "journalkey";
    nvs_handle_t nvs;
    if (nvs_open("jacce_phone",create ? NVS_READWRITE : NVS_READONLY,&nvs)!=ESP_OK) return false;
    size_t size=sizeof key.value;
    esp_err_t rc=nvs_get_blob(nvs,name,key.value,&size);
    if (rc==ESP_ERR_NVS_NOT_FOUND && create) {
        bool existing=false;
        if (local) {
            for (auto& p:kFlash) existing |= LittleFS.exists(p.current);
        } else {
            for (auto& p:kPaths) existing |= SD.exists(p.current)||(p.previous && SD.exists(p.previous));
        }
        auto* rng=entropy::global();
        if (!existing && rng && rng->fill(key.value,sizeof key.value)==entropy::Entropy::Status::Ok) {
            rc=nvs_set_blob(nvs,name,key.value,sizeof key.value);
            if (rc==ESP_OK) rc=nvs_commit(nvs);
            size=sizeof key.value;
        }
    }
    nvs_close(nvs);
    return rc==ESP_OK && size==sizeof key.value;
}
fs::FS& volume(bool local) {
    return local ? static_cast<fs::FS&>(LittleFS) : static_cast<fs::FS&>(SD);
}

bool parseId(const char* hex, uint64_t& id) {
    id = 0;
    for (unsigned i = 0; i < 16; ++i) {
        const int digit = unhex(hex[i]);
        if (digit < 0) return false;
        id = (id << 4) | unsigned(digit);
    }
    return true;
}

bool messageKey(const JsonDocument& doc, uint64_t& id) {
    const char* text = doc["k"] | "";
    return std::strlen(text) == 16 && parseId(text, id);
}

// The index is rebuilt from authenticated records. No addresses, messages
// or cryptographic keys are kept here. Grow in PSRAM, never on the modem
// stack or in memory reserved for the radio. All accesses use journalMutex.
struct Entry {
    Entry* next = nullptr;
    uint64_t id = 0;
    Locator loc;
    bool read = false, hasPayload = false;
};
struct Block {
    static constexpr unsigned capacity = 64;
    unsigned used = 0;
    Entry entries[capacity];
};
constexpr unsigned buckets = 512;
Entry* table[buckets]{};
Block* activeBlock = nullptr;

Entry* entry(uint64_t id, bool create) {
    auto& head = table[(id ^ (id >> 32)) % buckets];
    for (auto* e = head; e; e = e->next)
        if (e->id == id) return e;
    if (!create) return nullptr;
    if (!activeBlock || activeBlock->used == Block::capacity) {
        auto* mem = heap_caps_malloc(sizeof(Block), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!mem) return nullptr;
        activeBlock = new (mem) Block();
    }
    auto* e = &activeBlock->entries[activeBlock->used++];
    e->id = id;
    e->next = head;
    head = e;
    return e;
}

void indexRecord(Entry& e, Locator& loc, bool hasPayload) {
    const auto& old = e.loc;
    if (old.valid() && old.source == loc.source && old.offset == loc.offset) {
        loc.flags |= old.flags & 2;
    }
    // A replay of a SIM slot during startup can arrive before its old
    // record is indexed. The older copy is authoritative for unread state.
    if (!old.valid() || (hasPayload && !e.hasPayload) ||
        (hasPayload == e.hasPayload && (loc.source < old.source ||
          (loc.source == old.source && loc.offset <= old.offset)))) {
        e.loc = loc;
        e.hasPayload = hasPayload;
    }
}

bool decode(const Key& k, const Paths& p, const std::string& line, JsonDocument& out) {
    std::string plain;
    if (!open(k.value,p.aad,line,plain)) return false;
    if(cold::packed(plain.data(),plain.size())){
        std::string raw;
        if(!cold::unpack(plain,raw,kLimitPlain)){wipe(plain);return false;}
        wipe(plain);plain.swap(raw);
    }
    const bool ok = !handheld::readMemoryJson(out,plain) && out.is<JsonObject>();
    wipe(plain);
    return ok;
}

// Requires journalMutex. Acquire the bus only for SD, and release it
// before decrypting or running application code.
bool loadAt(Kind kind, Locator loc, JsonDocument& out) {
    out.clear();
    if (!loc.valid() || loc.source > kSdFile || loc.length > kLimitLine) return false;
    const bool local = loc.source == kFlashFile;
    const auto& p = paths(kind,local);
    const char* path = loc.source == kOldFile ? p.previous : p.current;
    Key k;
    if (!path || !key(k,false,local)) return false;
    std::string line(loc.length,'\0');
    {
        std::optional<SharedSPILock> bus;
        if (!local) {
            bus.emplace(pdMS_TO_TICKS(100));
            if (!bus->locked() || SD.cardType()==CARD_NONE) return false;
        } else if (!flash::mountedLabel()) return false;
        auto f = volume(local).open(path,FILE_READ);
        if (!f || uint64_t(loc.offset)+loc.length+1>f.size() || !f.seek(loc.offset) ||
            f.read(reinterpret_cast<uint8_t*>(line.data()),loc.length)!=loc.length ||
            f.read()!='\n') return false;
    }
    return decode(k,p,line,out);
}

// On return the record has been flushed, closed and compared byte-for-byte
// with its encoded form. Delimiters isolate a torn last record from the next
// append. Only the calls journal rotates on its own schedule.
bool writeRecord(const Paths& p, const Key& k, bool local, bool calls, const JsonDocument& doc, Locator& loc) {
    if (doc.overflowed()) return false;
    const size_t n = measureJson(doc);
    if (!n || n>kLimitPlain) return false;
    std::string plain,line;
    plain.reserve(n);
    if (serializeJson(doc,plain)!=n) { wipe(plain); return false; }
    // A locator is a physical offset. Encode each line independently before
    // sealing it, so no later rewrite can move an indexed or unread SMS.
    auto compact=cold::pack(plain);
    wipe(plain);plain.swap(compact);
    uint8_t nonce[kNonce];
    auto* rng=entropy::global();
    const bool encoded=rng && rng->fill(nonce,sizeof nonce)==entropy::Entropy::Status::Ok &&
        seal(k.value,nonce,p.aad,plain,line);
    wipe(plain);
    if (!encoded) return false;
    std::optional<SharedSPILock> bus;
    if (!local) {
        bus.emplace(pdMS_TO_TICKS(100));
        if (!bus->locked() || SD.cardType()==CARD_NONE) return false;
    }
    auto& storage=volume(local);
    size_t oldSize=0;
    bool torn=false;
    if (storage.exists(p.current)) {
        auto old=storage.open(p.current,FILE_READ);
        if (!old) return false;
        oldSize=old.size();
        if (oldSize) {
            if (!old.seek(oldSize-1)) return false;
            const int last=old.read();
            if (last<0) return false;
            torn=last!='\n';
        }
        old.close();
        if (calls && !local && uint64_t(oldSize)+line.size()+2>kCallLimit) {
            if (SD.exists(p.previous) && !SD.remove(p.previous)) return false;
            if (!SD.rename(p.current,p.previous)) return false;
            oldSize=0;
            torn=false;
        }
    }
    // A cut after the authentication tag but before its final newline
    // must not become committed by the *next* record's leading newline.
    const size_t prefix=torn ? 2 : 1;
    const size_t added=prefix+line.size()+1;
    if (uint64_t(oldSize)+added>UINT32_MAX) return false;
    if (local) {
        size_t used=0,total=0;
        if ((calls && oldSize+added>kCallTail) || !flash::space(total,&used) ||
            used>total || total-used<kReserve+added) return false;
    }
    File f=storage.open(p.current,FILE_APPEND);
    if (!f) return false;
    const bool ok=(!torn || f.print('!')==1) && f.print('\n')==1 &&
        f.write(reinterpret_cast<const uint8_t*>(line.data()),line.size())==line.size() && f.print('\n')==1;
    f.flush(); f.close();
    if (!ok) return false;
    f=storage.open(p.current,FILE_READ);
    if (!f || f.size()!=oldSize+added || !f.seek(oldSize) ||
        (torn && f.read()!='!') || f.read()!='\n') return false;
    uint8_t verify[512];
    for (size_t pos=0;pos<line.size();) {
        const size_t chunk=std::min(sizeof verify,line.size()-pos);
        if (f.read(verify,chunk)!=chunk || std::memcmp(verify,line.data()+pos,chunk)!=0) return false;
        pos+=chunk;
    }
    if (f.read()!='\n') return false;
    loc={uint32_t(oldSize+prefix),uint16_t(line.size()),local?kFlashFile:kSdFile,
         uint8_t(2|(doc["unread"]|false))};
    return true;
}

// The same volume-specific keys protect separate inbox, outbox, calls
// and read-confirmation records. Never fall back to plaintext.
bool store(Kind kind, const JsonDocument& doc, bool ack, bool preferLocal, Locator& loc) {
    std::optional<SharedSPILock> bus;
    bool local=preferLocal;
    if (!local) {
        bus.emplace(pdMS_TO_TICKS(100));
        if (!bus->locked()) return false;
        local=SD.cardType()==CARD_NONE;
    }
    if (local) {
        bus.reset();
        if (!flash::mountedLabel()) return false;
    } else if (!SD.exists(SD_PATH_SMS) && !SD.mkdir(SD_PATH_SMS)) return false;
    const auto& p=ack ? (local?kFlash[3]:kPaths[3]) : paths(kind,local);
    Key k;
    if (!key(k,true,local)) return false;
    bus.reset();
    return writeRecord(p,k,local,kind==Kind::Calls,doc,loc);
}

bool confirmRecord(const JsonDocument& doc) {
    const char* s=doc["seen"]|"";
    const auto n=std::strlen(s);
    if (!n || n%16 || n>16*kReadBatch) return false;
    std::lock_guard<std::mutex> journal(journalMutex);
    for (size_t i=0;i<n;i+=16) {
        uint64_t id;
        if (!parseId(s+i,id) || !entry(id,true)) return false;
    }
    for (size_t i=0;i<n;i+=16) {
        uint64_t id;
        parseId(s+i,id);
        entry(id,false)->read=true;
    }
    return true;
}
}

bool append(Kind kind, const JsonDocument& doc, const char* dedup, bool* internal) {
    return append(kind,doc,dedup,internal,nullptr);
}

bool append(Kind kind, const JsonDocument& doc, const char* dedup, bool* internal, Locator* loc) {
    if (loc) *loc={};
    if (doc.overflowed()) return false;
    std::lock_guard<std::mutex> journal(journalMutex);
    Entry* indexed=nullptr;
    const char* payload=doc["dataHex"].as<const char*>();
    if (kind==Kind::Inbox) {
        uint64_t id;
        if (!messageKey(doc,id) || (dedup && std::strcmp(doc["k"]|"",dedup))) return false;
        indexed=entry(id,true);
        if (!indexed) return false;
        if (indexed->loc.valid()) {
            JsonDocument old;
            uint64_t found;
            // Do not release a SIM slot on the strength of a RAM hit.
            // Verify the exact authenticated record and binary payload.
            if (loadAt(kind,indexed->loc,old) && messageKey(old,found) && found==id &&
                (!payload || !std::strcmp(old["dataHex"]|"",payload))) {
                if (internal) *internal=indexed->loc.source==kFlashFile;
                if (loc) *loc=indexed->loc;
                return true;
            }
        }
    }
    Locator stored;
    const bool local=flash::aboveReserve(262144);
    if (!store(kind,doc,false,local,stored) && (!local||!store(kind,doc,false,false,stored))) return false;
    if (internal) *internal=stored.source==kFlashFile;
    if (loc) *loc=stored;
    if (indexed) {
        indexed->loc=stored;
        indexed->hasPayload=payload!=nullptr;
    }
    return true;
}

bool readAt(Kind kind, const Locator& loc, JsonDocument& out) {
    std::lock_guard<std::mutex> journal(journalMutex);
    return loadAt(kind,loc,out);
}

bool lookup(Kind kind, uint64_t id, Locator& loc) {
    std::lock_guard<std::mutex> journal(journalMutex);
    const auto* indexed=kind==Kind::Inbox ? entry(id,false) : nullptr;
    loc=indexed?indexed->loc:Locator{};
    return loc.valid();
}

bool isRead(uint64_t id) {
    std::lock_guard<std::mutex> journal(journalMutex);
    const auto* indexed=entry(id,false);
    return indexed && indexed->read;
}

bool markRead(const uint64_t* keys, size_t count) {
    if (!count) return true;
    if (!keys || count>kReadBatch) return false;
    std::lock_guard<std::mutex> journal(journalMutex);
    bool preferLocal=false;
    std::string seen;
    seen.reserve(count*16);
    constexpr char digits[]="0123456789abcdef";
    for (size_t i=0;i<count;++i) {
        auto* indexed=entry(keys[i],false);
        if (!indexed || !indexed->loc.valid()) return false;
        if (indexed->read) continue;
        preferLocal |= indexed->loc.source==kFlashFile;
        for (int shift=60;shift>=0;shift-=4) seen.push_back(digits[(keys[i]>>shift)&15]);
    }
    if (seen.empty()) return true;
    JsonDocument doc;
    doc["seen"]=seen;
    Locator stored;
    if (!store(Kind::Inbox,doc,true,preferLocal,stored)) return false;
    for (size_t i=0;i<count;++i) entry(keys[i],false)->read=true;
    return true;
}

bool scanStep(Kind kind, ScanCursor& cursor, const Visitor& visit) {
    // Read confirmations first so the first publication of every inbox
    // entry already has its correct state, even across a restart.
    if (kind!=Kind::Inbox && cursor.stage<2) cursor.stage=2;
    if (cursor.stage>=5) return true;
    const bool ack=cursor.stage<2;
    const bool local=cursor.stage==0 || cursor.stage==2;
    const bool previous=cursor.stage==3;
    const auto& p=ack ? (local?kFlash[3]:kPaths[3]) : paths(kind,local);
    const char* path=previous ? p.previous : p.current;
    auto advance=[&](bool failed=false){
        cursor.failed |= failed;
        cursor.offset=cursor.limit=cursor.retries=0;
        cursor.skip=false;
        cursor.partial.clear();
        return ++cursor.stage>=5;
    };
    Key k;
    uint8_t bytes[kScanBytes];
    size_t count;
    {
        std::unique_lock<std::mutex> journal(journalMutex,std::try_to_lock);
        if (!journal.owns_lock()) return false;
        std::optional<SharedSPILock> bus;
        if (!local) {
            bus.emplace(pdMS_TO_TICKS(40));
            if (!bus->locked()) return ++cursor.retries<4 ? false : advance(true);
            if (SD.cardType()==CARD_NONE) return advance(cursor.limit!=0);
        } else if (!flash::mountedLabel()) return advance(cursor.limit!=0);
        auto& storage=volume(local);
        if (!cursor.limit && !storage.exists(path)) return advance();
        File file=storage.open(path,FILE_READ);
        if (!file || !key(k,false,local)) return advance(true);
        if (!cursor.limit) {
            cursor.limit=file.size();
            if (!cursor.limit) return advance();
            if (kind==Kind::Calls && cursor.limit>kCallTail) {
                cursor.offset=cursor.limit-kCallTail;
                cursor.skip=true;
            }
        }
        count=std::min<size_t>(kScanBytes,cursor.limit-cursor.offset);
        if ((cursor.offset && !file.seek(cursor.offset)) || file.read(bytes,count)!=count)
            return ++cursor.retries<4 ? false : advance(true);
        cursor.retries=0;
    }
    const uint8_t source=local?kFlashFile:previous?kOldFile:kSdFile;
    for (size_t i=0;i<count;++i) {
        const auto pos=cursor.offset++;
        const auto ch=char(bytes[i]);
        if (ch!='\n') {
            if (cursor.skip) continue;
            if (cursor.partial.size()==kLimitLine) {
                cursor.skip=cursor.failed=true;
                cursor.partial.clear();
            } else cursor.partial.push_back(ch);
            continue;
        }
        cursor.skip=false;
        if (cursor.partial.empty()) continue;
        if (cursor.partial.back()=='!') { cursor.partial.clear(); continue; }
        Locator loc{uint32_t(pos-cursor.partial.size()),uint16_t(cursor.partial.size()),source,0};
        JsonDocument doc;
        const bool ok=decode(k,p,cursor.partial,doc);
        cursor.partial.clear();
        if (!ok) { cursor.failed=true; continue; } // Report damage but keep later records visible.
        if (ack) {
            if (!confirmRecord(doc)) cursor.failed=true;
            continue;
        }
        if (kind==Kind::Inbox) {
            uint64_t id;
            if (!messageKey(doc,id)) { cursor.failed=true; continue; }
            loc.flags=(doc["unread"]|false)?1:0;
            std::lock_guard<std::mutex> journal(journalMutex);
            auto* indexed=entry(id,true);
            if (!indexed) cursor.failed=true;
            else indexRecord(*indexed,loc,doc["dataHex"].is<const char*>());
        }
        visit(doc,loc);
    }
    if (cursor.offset==cursor.limit) return advance();
    return false;
}

void scan(Kind kind, const Visitor& visit) {
    ScanCursor cursor;
    while (!scanStep(kind,cursor,visit)) vTaskDelay(1);
}

void read(Kind kind, const std::function<void(const JsonDocument&)>& visit) {
    scan(kind,[&](const JsonDocument& doc,Locator){visit(doc);});
}

#include "Archive.inc"
#include "BackupCheckpoint.inc"
}
