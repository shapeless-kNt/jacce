#include "BackupService.h"
#include "BackupTransaction.h"
#include "PasscodeKdfEsp.h"
#include "config/BoardConfig.h"
#include "entropy/Entropy.h"
#include "hal/FuelGauge.h"
#include "hal/SharedSPIBus.h"
#include "storage/FlashVolume.h"
#include "ui/Theme.h"
#include "ui/AlarmClock.h"
#include <Arduino.h>
#include <SD.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_system.h>
#include <atomic>
#include <ctime>
#include <new>
#include <optional>

namespace jacce::fw::backup {
namespace {
using Result=ui::BackupResult;
static_assert(security::kIterations==600000,"Update the archive version before changing PBKDF2");
constexpr uint32_t Save=0x4a424b53, Restore=0x4a424b52, Done=0x4a424b44;
struct Ticket {
    uint32_t mode,inverse;
    uint8_t header[sizeof(Header)], key[32], result;
};
RTC_NOINIT_ATTR Ticket retained;
Header header;
Secret secret;
bool restoreMode=false;
bool checkpointReady=false;
enum class State { Idle, Deriving, Ready, Draining };
std::atomic<State> state{State::Idle};
std::atomic<Result> result{Result::Idle};
lv_obj_t* label=nullptr;
void (*pumpDisplay)();
uint64_t processed=0;
uint32_t shown=0;
std::optional<SharedSPILock> cardBus;

void show(Result status) {
    if (!label) return;
    std::string text=TR("microSD backup");
    text+="\n\n";
    text+=ui::backupMessage(status);
    if (status==Result::Pending && processed)
        text+="\n\n"+std::to_string(processed/(1024*1024))+" MiB";
    lv_label_set_text(label,text.c_str());
    lv_obj_center(label);
    lv_obj_update_layout(label);
    lv_refr_now(nullptr);
    pumpDisplay();
}

struct Device {
    const esp_partition_t* flash=nullptr;
    Layout layout{};
    bool begin() {
        // Accept partition tables with either filesystem subtype,
        // including native subtype 0x83. Require a unique match.
        // Refuse ambiguous targets instead of picking one by position.
        auto it=esp_partition_find(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"littlefs");
        if (!it) return false;
        flash=esp_partition_get(it);
        if ((it=esp_partition_next(it))) {
            esp_partition_iterator_release(it);
            return false;
        }
        const auto* app=esp_ota_get_running_partition();
        if (!flash || !app || flash->encrypted || flash->readonly ||
            (flash->subtype!=ESP_PARTITION_SUBTYPE_DATA_SPIFFS &&
             flash->subtype!=ESP_PARTITION_SUBTYPE_DATA_LITTLEFS) ||
            handheld::storage::flash::mountedLabel()) return false;
        layout={app->address,app->size,flash->address,flash->size};
        return layout.valid();
    }
    static bool random(uint8_t* out,size_t n) {
        auto* rng=entropy::global();
        return rng && rng->fill(out,n)==entropy::Entropy::Status::Ok;
    }
    static bool saveCard(Writer& out) {
        static_assert(alarm::slots==8);
        alarm::Book book;
        const char* audio[alarm::slots]{};
        nvs_handle_t h;
        auto rc=nvs_open("jacce_alarm",NVS_READONLY,&h);
        if (rc==ESP_OK) {
            size_t n=sizeof book;
            rc=nvs_get_blob(h,"book",&book,&n);
            nvs_close(h);
            if (rc==ESP_OK && (n!=sizeof book || !book.valid())) return false;
        }
        if (rc!=ESP_OK && rc!=ESP_ERR_NVS_NOT_FOUND) return false;
        if (rc==ESP_OK) for (unsigned i=0;i<alarm::slots;++i) {
            const auto& entry=book.entries[i];
            if (entry.used && entry.path[0]) audio[i]=entry.path;
        }
        return sd::save(out,audio);
    }
    static void tick(size_t n) {
        processed+=n;
        static uint32_t last;
        const auto now=millis();
        if (now-last>=35) { delay(1); last=now; }
        if (now-shown>=8000) {
            // EPD runs on another task. Lend it the bus only between
            // complete synchronous card calls, never inside the filesystem driver.
            cardBus.reset();
            show(Result::Pending);
            cardBus.emplace();
            shown=millis();
        }
    }
    bool read(size_t offset,void* bytes,size_t length) {
        tick(0);
        return esp_partition_read(flash,offset,bytes,length)==ESP_OK;
    }
    bool load(size_t offset,uint8_t* bytes) {
        return read(offset,bytes,Sector);
    }
    bool store(size_t offset,const uint8_t* bytes) {
        return esp_partition_erase_range(flash,offset,Sector)==ESP_OK &&
            esp_partition_write(flash,offset,bytes,Sector)==ESP_OK;
    }
    static constexpr char ns[]="jb_replay";
    static constexpr char key[]="state";
    enum class Record { None, Valid, Error };
    static Record find(Journal& j) {
        nvs_handle_t h;
        auto rc=nvs_open(ns,NVS_READONLY,&h);
        if (rc==ESP_ERR_NVS_NOT_FOUND) return Record::None;
        if (rc!=ESP_OK) return Record::Error;
        size_t size=sizeof j;
        rc=nvs_get_blob(h,key,&j,&size);
        nvs_close(h);
        if (rc==ESP_ERR_NVS_NOT_FOUND) return Record::None;
        return rc==ESP_OK && size==sizeof j && j.valid() ? Record::Valid : Record::Error;
    }
    static bool persist(Journal& j,Step step) {
        nvs_handle_t h;
        j.step=step;
        if (nvs_open(ns,NVS_READWRITE,&h)!=ESP_OK) return false;
        const bool ok=nvs_set_blob(h,key,&j,sizeof j)==ESP_OK && nvs_commit(h)==ESP_OK;
        nvs_close(h);
        Journal test;
        return ok && find(test)==Record::Valid && !std::memcmp(&test,&j,sizeof j);
    }
    static bool clear() {
        Journal current;
        if (find(current)!=Record::Valid) return false;
        nvs_handle_t h;
        if (nvs_open(ns,NVS_READWRITE,&h)!=ESP_OK) return false;
        // A power loss after cleanup must not strand the restored drafts
        // between the two boots. Acknowledge only after the UI loads them.
        const auto done=current.step==Step::Cleanup ? Result::Restored : Result::IoError;
        const bool ok=nvs_set_u8(h,"resume",uint8_t(done))==ESP_OK && nvs_commit(h)==ESP_OK &&
            nvs_erase_key(h,key)==ESP_OK && nvs_commit(h)==ESP_OK;
        nvs_close(h);
        Journal test;
        return ok && find(test)==Record::None;
    }
};

bool powerReady() {
    hal::GaugeReading r;
    return hal::FuelGauge{}.read(r) && r.present && r.soc_pct>=20 && r.voltage_mv>=3500;
}
using Job=Transaction<Device>;

// Caller holds the card bus. Name recovery is deferred until the offline
// boot. Both preflight passes use the same path priority and file decoder.
Result openArchive(FileStream& file,Header& disk) {
    const auto* source=selectedArchive();
    if (!source) return errno==ENOENT ? Result::NoFile :
        errno==EINVAL ? Result::InvalidArchive : Result::IoError;
    if (!file.open(source)) return Result::IoError;
    return file.read(&disk,sizeof disk) && disk.valid() ? Result::Pending : Result::InvalidArchive;
}

// Detect an incorrect archive code while the user's session is still
// intact. This is only an early rejection. The offline job always checks
// every frame, the terminal tag, the layout and EOF again.
Result checkFirstFrame() {
    SharedSPILock bus(pdMS_TO_TICKS(350));
    if (!bus.locked()) return Result::Busy;
    FileStream file;
    Header disk;
    const auto status=openArchive(file,disk);
    if (status!=Result::Pending) return status;
    if (std::memcmp(&disk,&header,sizeof disk)) return Result::InvalidArchive;
    auto* memory=heap_caps_malloc(sizeof(Buffers),MALLOC_CAP_8BIT|MALLOC_CAP_SPIRAM);
    if (!memory) return Result::IoError;
    auto* b=new(memory) Buffers;
    bool recognized=false;
    {
        Decoder in(file,*b,disk,secret);
        if (disk.format[3]==5) {
            char label[sizeof preferences-1];
            recognized=in.read(label,sizeof label) && !std::memcmp(label,preferences,sizeof label);
        } else {
            uint32_t length=0;
            recognized=in.read(&length,sizeof length) && length!=0;
        }
    }
    b->~Buffers();
    heap_caps_free(memory);
    return recognized ? Result::Pending : Result::InvalidArchive;
}

Result execute(Job& job,Journal& journal,Device::Record recovery) {
    if (recovery==Device::Record::Valid) {
        const auto interrupted=journal.step==Step::Undo;
        if (!job.resume(journal)) return Result::Interrupted;
        return interrupted ? Result::IoError : Result::Restored;
    }
    if (!recoverArchive() || !sd::discard() || !removeOwned(staging) || !Scratch::discard())
        return Result::IoError;
    if (!restoreMode) {
        if (!job.save(header,secret) || !job.verify(part,header,secret) || !publish()) {
            const bool full=errno==ENOSPC;
            removeOwned(part);
            return full ? Result::NoSpace : Result::IoError;
        }
        return Result::Saved;
    }
    const auto* source=selectedArchive();
    if (!source || !job.verify(source,header,secret)) return Result::InvalidArchive;
    if (!job.stage(header,secret,journal) || !powerReady()) {
        const bool full=errno==ENOSPC;
        sd::discard();
        removeOwned(staging);
        if (!powerReady()) return Result::LowBattery;
        if (job.conversionFailed()) return Result::ConversionFailed;
        return full ? Result::NoSpace : Result::IoError;
    }
    if (job.install(journal)) return Result::Restored;
    // Do not infer commit state from an interrupted or failed NVS write.
    // Re-read the durable marker before attempting undo or cleanup.
    Journal pending;
    const auto record=Device::find(pending);
    if (record==Device::Record::None) {
        sd::discard();
        removeOwned(staging);
    } else if (record==Device::Record::Valid && pending.step==Step::Undo) {
        if (!job.resume(pending)) return Result::Interrupted;
    } else return Result::Interrupted;
    return Result::IoError;
}

Result offline() {
    setenv("TZ","UTC0",1);
    tzset();
    Journal journal;
    const auto recovery=Device::find(journal);
    if (recovery==Device::Record::Error) return Result::Interrupted;
    Device device;
    if (!device.begin()) return Result::IoError;
    if (!powerReady()) return Result::LowBattery;
    cardBus.emplace();
    if (!cardBus->locked() || (!SD.begin(SD_CS,SPI,16000000,"/sd",12,false) &&
        !SD.begin(SD_CS,SPI,4000000,"/sd",12,false))) {
        cardBus.reset();
        return Result::NoCard;
    }
    Result status=Result::IoError;
    // The tree walker and stream buffers live in PSRAM, never on the boot stack.
    void* memory=heap_caps_malloc(sizeof(Job),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (memory) {
        auto* job=new(memory) Job(device);
        status=execute(*job,journal,recovery);
        job->~Job();
        heap_caps_free(memory);
    }
    SD.end();
    cardBus.reset();
    return status;
}
}

Result lastResult() { return result.load(); }
bool pending() { return state.load()!=State::Idle; }
bool prepared() {
    auto ready=State::Ready;
    return state.compare_exchange_strong(ready,State::Draining);
}
bool restoring() { return restoreMode; }
void cancel(Result error) {
    mbedtls_platform_zeroize(secret.bytes,sizeof secret.bytes);
    result=error;
    state=State::Idle;
}

Result prepare(bool restore,const std::string& code) {
    if (pending()) return Result::Busy;
    restoreMode=restore;
    checkpointReady=false;
    header=Header{};
    {
        SharedSPILock bus(pdMS_TO_TICKS(350));
        if (!bus.locked()) return Result::Busy;
        if (SD.cardType()==CARD_NONE) return Result::NoCard;
        if (restore) {
            FileStream file;
            const auto status=openArchive(file,header);
            if (status!=Result::Pending) return status;
        } else if (!Device::random(header.salt,16) || !Device::random(header.prefix,8)) return Result::IoError;
    }
    auto* pass=new(std::nothrow) std::string(code);
    state=State::Deriving;
    result=Result::Pending;
    if (!pass || xTaskCreate([](void* arg) {
        auto* value=static_cast<std::string*>(arg);
        const bool ok=auth::derive(*value,header.salt,secret.bytes);
        mbedtls_platform_zeroize(value->data(),value->size());
        delete value;
        const auto status=!ok ? Result::IoError : restoreMode ? checkFirstFrame() : Result::Pending;
        if (status==Result::Pending) state=State::Ready;
        else cancel(status);
        vTaskDelete(nullptr);
    },"backup-key",8192,pass,tskIDLE_PRIORITY+1,nullptr)!=pdPASS) {
        if (pass) { mbedtls_platform_zeroize(pass->data(),pass->size()); delete pass; }
        cancel(Result::IoError);
        return Result::IoError;
    }
    return Result::Pending;
}

void setCheckpointReady(bool ready) { checkpointReady=ready; }
bool checkpointExpected() { return checkpointReady || result==Result::Restored; }

// The RTC ticket only survives a software restart. Leave a non-secret
// receipt for a brownout between shutdown, verification and the UI boot.
static bool rememberCheckpoint() {
    nvs_handle_t h;
    if (nvs_open(Device::ns,NVS_READWRITE,&h)!=ESP_OK) return false;
    uint8_t check=0;
    const bool ok=nvs_set_u8(h,"resume",uint8_t(Result::Pending))==ESP_OK &&
        nvs_commit(h)==ESP_OK && nvs_get_u8(h,"resume",&check)==ESP_OK &&
        check==uint8_t(Result::Pending);
    nvs_close(h);
    return ok;
}

void arm(bool modemOff) {
    if (checkpointReady && !rememberCheckpoint()) cancel(Result::IoError);
    if (!modemOff || state!=State::Draining) {
        if (!modemOff) cancel(Result::Busy);
        retained.result=uint8_t(result.load());
        retained.inverse=~Done;
        retained.mode=Done;
        return;
    }
    const uint32_t mode=restoreMode ? Restore : Save;
    std::memcpy(retained.header,&header,sizeof header);
    std::memcpy(retained.key,secret.bytes,sizeof retained.key);
    mbedtls_platform_zeroize(secret.bytes,sizeof secret.bytes);
    retained.inverse=~mode;
    retained.mode=mode;
}

bool consume() {
    const uint32_t mode=retained.mode;
    const bool valid=esp_reset_reason()==ESP_RST_SW && retained.inverse==~mode;
    const bool requested=valid && (mode==Save || mode==Restore);
    if (requested) {
        restoreMode=mode==Restore;
        std::memcpy(&header,retained.header,sizeof header);
        std::memcpy(secret.bytes,retained.key,sizeof retained.key);
    } else if (valid && mode==Done && retained.result<=uint8_t(Result::Interrupted)) {
        result=Result(retained.result);
    }
    mbedtls_platform_zeroize(&retained,sizeof retained);
    Journal pending;
    if (requested || Device::find(pending)!=Device::Record::None) return true;
    nvs_handle_t h;
    if (nvs_open(Device::ns,NVS_READONLY,&h)==ESP_OK) {
        uint8_t done=0;
        if (nvs_get_u8(h,"resume",&done)==ESP_OK) {
            if (done==uint8_t(Result::Idle)) checkpointReady=true;
            else if (done==uint8_t(Result::Pending)) {
                checkpointReady=true;
                if (result==Result::Idle) result=Result::IoError;
            } else if (done==uint8_t(Result::Restored) || done==uint8_t(Result::IoError)) {
                checkpointReady=true;
                result=Result(done);
            }
        }
        nvs_close(h);
    }
    return false;
}

bool checkpointLoaded() {
    // An Idle receipt owns the encrypted UI state across normal boots.
    // It never authorizes modem, recording or settings migration.
    if (result==Result::Idle) return checkpointReady;
    nvs_handle_t h;
    if (nvs_open(Device::ns,NVS_READWRITE,&h)!=ESP_OK) return false;
    uint8_t check=0xff;
    const bool ok=nvs_set_u8(h,"resume",uint8_t(Result::Idle))==ESP_OK && nvs_commit(h)==ESP_OK &&
        nvs_get_u8(h,"resume",&check)==ESP_OK && check==uint8_t(Result::Idle);
    nvs_close(h);
    if (ok) checkpointReady=false;
    return ok;
}

void run(void (*pump)(),bool displayReady) {
    pumpDisplay=pump;
    if (displayReady) {
        auto* screen=ui::theme::createScreen();
        lv_scr_load(screen);
        label=lv_label_create(screen);
        lv_obj_set_width(label,222);
        lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_set_style_text_font(label,ui::theme::fontFor(2,ui::theme::FontRole::Small,0),0);
        lv_label_set_long_mode(label,LV_LABEL_LONG_WRAP);
        show(Result::Pending);
    }
    shown=millis();
    auto status=displayReady ? offline() : Result::IoError;
    mbedtls_platform_zeroize(secret.bytes,sizeof secret.bytes);
    Journal check;
    const bool retry=Device::find(check)!=Device::Record::None;
    if (retry && status!=Result::LowBattery) status=Result::Interrupted;
    show(status);
    if (retry) {
        // Never start radio, storage export or UI on a mixed-generation
        // device. Retry only offline on the next boot.
        delay(15000);
    } else {
        delay(status==Result::Saved || status==Result::Restored ? 4000 : 6500);
        retained.result=uint8_t(status);
        retained.inverse=~Done;
        retained.mode=Done;
    }
    esp_restart();
}
}
