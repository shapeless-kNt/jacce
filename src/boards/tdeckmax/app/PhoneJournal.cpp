#include "app/PhoneJournal.h"
#include "app/PhoneRecordCodec.h"
#include <Arduino.h>
#include <SD.h>
#include <LittleFS.h>
#include <nvs.h>
#include "config/BoardConfig.h"
#include "entropy/Entropy.h"
#include "hal/SharedSPIBus.h"
#include "storage/FlashVolume.h"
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
constexpr size_t kLimitJournal = 128*1024;
constexpr size_t kReadTail = 32*1024;
struct Paths { const char* current; const char* previous; const char* aad; };
constexpr Paths kPaths[] = {
    {SD_PATH_SMS "/in.v1", SD_PATH_SMS "/in.old", "jacce.phone.v1.inbox"},
    {SD_PATH_SMS "/out.v1", SD_PATH_SMS "/out.old", "jacce.phone.v1.outbox"},
    {SD_PATH_SMS "/call.v1", SD_PATH_SMS "/call.old", "jacce.phone.v1.calls"}
};
// A separate key namespace prevents a missing card from provisioning a
// new key over the one required for that card. Never rotate or evict flash
// records. The SIM remains authoritative if local storage is unavailable.
constexpr Paths kFlash[] = {
    {"/.phone-in.v1", nullptr, "jacce.local.v1.inbox"},
    {"/.phone-out.v1", nullptr, "jacce.local.v1.outbox"},
    {"/.phone-call.v1", nullptr, "jacce.local.v1.calls"}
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
            for (auto& p:kPaths) existing |= SD.exists(p.current)||SD.exists(p.previous);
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
template<class Visit>
bool records(fs::FS& storage, const char* path, const Paths& p, const Key& k, size_t maxBytes, Visit visit) {
    if (!path || !storage.exists(path)) return true;
    File f=storage.open(path,FILE_READ);
    if (!f) return false;
    const size_t size=f.size();
    if (size>kLimitJournal) return false;
    size_t remaining=std::min(size,maxBytes);
    bool skipPartial=size>remaining;
    if (skipPartial && !f.seek(size-remaining)) return false;
    std::string line,plain;
    bool tooLong=false;
    uint8_t buffer[512];
    // Bound the walk by the file snapshot even if a failing card reports
    // stale availability. Include skipped partial lines in the work budget.
    uint32_t started=millis();
    while (remaining) {
        const size_t requested=std::min(remaining,sizeof buffer);
        const size_t count=f.read(buffer,requested);
        if (!count || count>requested) return false;
        remaining-=count;
        for (size_t i=0;i<count;++i) {
            const char c=char(buffer[i]);
            if (skipPartial) {
                if (c=='\n') skipPartial=false;
                continue;
            }
            if (c=='\n') {
                if (!tooLong && open(k.value,p.aad,line,plain)) {
                    JsonDocument doc;
                    const bool valid=!deserializeJson(doc,plain) && doc.is<JsonObject>();
                    wipe(plain);
                    if (valid && !visit(doc)) return true;
                }
                line.clear();
                tooLong=false;
            } else if (!tooLong) {
                if (line.size()>=kLimitLine) { line.clear(); tooLong=true; }
                else line.push_back(c);
            }
        }

        if (uint32_t(millis()-started)>=16) {
            vTaskDelay(1);
            started=millis();
        }
    }
    return true;
}
}

bool append(Kind kind, const JsonDocument& doc, const char* dedup, bool* internal) {
    if (doc.overflowed()) return false;
    std::lock_guard<std::mutex> journal(journalMutex);
    std::optional<SharedSPILock> bus(std::in_place,pdMS_TO_TICKS(100));
    if (!bus->locked()) return false;
    const bool local=SD.cardType()==CARD_NONE;
    if (local) bus.reset();
    if (internal) *internal=local;
    if (!local && !SD.exists(SD_PATH_SMS) && !SD.mkdir(SD_PATH_SMS)) return false;
    // A SIM sweep can replay the entire inbox. Check for an existing
    // durable record before asking LittleFS to compute free space.
    if (local && !flash::mountedLabel()) return false;
    fs::FS& storage=local ? static_cast<fs::FS&>(LittleFS) : static_cast<fs::FS&>(SD);
    Key k;
    if (!key(k,true,local)) return false;
    const Paths& p=paths(kind,local);
    if (dedup) {
        bool exists=false;
        auto visit=[&](const JsonDocument& item) {
            const char* id=item["k"]|"";
            if (std::strcmp(id,dedup)==0) {
                // Older binary records kept only the byte count. They do
                // not confirm durable storage of the actual payload.
                if (doc["dataHex"].is<const char*>() &&
                    std::strcmp(item["dataHex"] | "", doc["dataHex"].as<const char*>()) != 0) return true;
                exists=true;
                return false;
            }
            return true;
        };
        if (!records(storage,p.current,p,k,kLimitJournal,visit)) return false;
        if (exists) return true;
        if (!records(storage,p.previous,p,k,kLimitJournal,visit)) return false;
        if (exists) return true;
    }
    const size_t n=measureJson(doc);
    if (!n || n>kLimitPlain) return false;
    std::string plain,line;
    plain.reserve(n);
    if (serializeJson(doc,plain)!=n) { wipe(plain); return false; }
    uint8_t nonce[kNonce];
    auto* rng=entropy::global();
    const bool encoded=rng && rng->fill(nonce,sizeof nonce)==entropy::Entropy::Status::Ok &&
        seal(k.value,nonce,p.aad,plain,line);
    wipe(plain);
    if (!encoded) return false;
    size_t oldSize=0;
    if (storage.exists(p.current)) {
        File old=storage.open(p.current,FILE_READ);
        if (!old) return false;
        oldSize=old.size(); old.close();
        if (oldSize>kLimitJournal) return false;
        if (!local && oldSize+line.size()+2>kLimitJournal) {
            if (SD.exists(p.previous) && !SD.remove(p.previous)) return false;
            if (!SD.rename(p.current,p.previous)) return false;
            oldSize=0;
        }
    }
    if (local) {
        size_t used=0, total=0;
        const size_t added=line.size()+2;
        if (oldSize+added>kReadTail || !flash::space(total,&used) ||
            used>total || total-used<kReserve+added) return false;
    }
    File f=storage.open(p.current,FILE_APPEND);
    if (!f) return false;

    const bool ok=f.print('\n')==1 && f.write(reinterpret_cast<const uint8_t*>(line.data()),line.size())==line.size() &&
        f.print('\n')==1;
    f.flush(); f.close();
    if (!ok) return false;

    f=storage.open(p.current,FILE_READ);
    if (!f || f.size()!=oldSize+line.size()+2 || !f.seek(oldSize+1)) return false;
    uint8_t verify[512];
    for (size_t pos=0;pos<line.size();) {
        const size_t n=std::min(sizeof verify,line.size()-pos);
        if (f.read(verify,n)!=n || std::memcmp(verify,line.data()+pos,n)!=0) return false;
        pos+=n;
    }
    return f.read()=='\n';
}
void read(Kind kind, const std::function<void(const JsonDocument&)>& visit) {
    std::lock_guard<std::mutex> journal(journalMutex);
    auto each=[&](const JsonDocument& doc) { visit(doc); return true; };
    auto load=[&](fs::FS& storage, bool local) {
        Key k;
        if (!key(k,false,local)) return;
        const Paths& p=paths(kind,local);
        (void)records(storage,p.previous,p,k,kReadTail,each);
        (void)records(storage,p.current,p,k,kReadTail,each);
    };
    if (flash::mountedLabel()) load(LittleFS,true);
    SharedSPILock lock(pdMS_TO_TICKS(100));
    if (lock.locked() && SD.cardType()!=CARD_NONE) load(SD,false);
}
}
