#include "BasebandOta.h"
#include "BasebandPlan.h"
#include "config/BoardConfig.h"
#include "hal/SharedSPIBus.h"
#include <SD.h>
#include <SPI.h>
#include <atomic>
#include <ctime>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_pm.h>
#include <lwip/sockets.h>
#include <mbedtls/sha256.h>
#include <memory>

bool jacceServiceLink();

namespace jacce::fw::baseband::ota {
namespace {
constexpr char planPath[] = "/jacce/lfota.txt";
constexpr char stagePath[] = "/jacce/lfota-stage.bin";
constexpr char localPath[] = "/lfota.bin";
constexpr size_t block=4096;
static_assert(modem::package::Pages::width % block == 0);
std::atomic<State> status{State::Idle};
std::atomic<bool> selected{false};
std::atomic<bool> cancelled{false};
std::string pinned, verifiedTarget;
struct Job { std::string source, route; };
struct Hash {
    mbedtls_sha256_context ctx;
    Hash() { mbedtls_sha256_init(&ctx); }
    ~Hash() { mbedtls_sha256_free(&ctx); }
};

std::string hexHash(const uint8_t* bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(64);
    for (unsigned i=0;i<32;++i) {
        out += digits[bytes[i]>>4];
        out += digits[bytes[i]&15];
    }
    return out;
}

bool readPlan(const std::string& source, modem::package::Upload& upload,
              std::string& url, std::string& pin) {
    SharedSPILock lock(pdMS_TO_TICKS(1000));
    if (!lock.locked() || SD.cardType()==CARD_NONE) return false;
    auto file = SD.open(planPath,FILE_READ);
    if (!file || file.isDirectory()) return false;
    uint8_t bytes[maxManifest], hash[32];
    const size_t n = file.size();
    if (!n || n>sizeof bytes || file.read(bytes,n)!=n || mbedtls_sha256(bytes,n,hash,0)!=0 ||
        !manifest(View(reinterpret_cast<const char*>(bytes),n),source,upload,url)) return false;
    pin = hexHash(hash);
    return true;
}

// Keep SPI available for display and storage while waiting for the network.
// The reserved staging file alone never grants permission to apply a delta.
struct FileOwner {
    File file;
    ~FileOwner() { SharedSPILock lock; file.close(); }
};

struct Client {
    esp_http_client_handle_t h;
    ~Client() { if (h) esp_http_client_cleanup(h); }
};

esp_err_t headerEvent(esp_http_client_event_t* ev) {
    if (ev->event_id==HTTP_EVENT_ON_HEADER)
        static_cast<Headers*>(ev->user_data)->add(ev->header_key,ev->header_value);
    return ESP_OK;
}

bool expired(uint32_t started) { return cancelled.load() || millis()-started>=300000u; }

State fetch(const Job& job, const std::string& url, size_t size, uint8_t* buffer, uint32_t started) {
#if !defined(CONFIG_MBEDTLS_HAVE_TIME_DATE) || defined(CONFIG_ESP_TLS_INSECURE)
    return State::Clock;
#endif
    if (std::time(nullptr)<1735689600) return State::Clock;
    struct ifreq route{};
    if (job.route.empty() || job.route.size()>=sizeof(route.ifr_name)) return State::Network;
    std::memcpy(route.ifr_name,job.route.c_str(),job.route.size());
    Headers headers;
    esp_http_client_config_t cfg{};
    cfg.url=url.c_str();
    cfg.if_name=&route;
    cfg.transport_type=HTTP_TRANSPORT_OVER_SSL;
    cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.disable_auto_redirect=true;
    cfg.timeout_ms=12000;
    cfg.event_handler=headerEvent;
    cfg.user_data=&headers;
    Client client{esp_http_client_init(&cfg)};
    auto h=client.h;
    if (!h) return State::Memory;
    if (esp_http_client_open(h,0)!=ESP_OK) return State::Network;
    const auto length=esp_http_client_fetch_headers(h);
    if (!headers.accept(esp_http_client_get_status_code(h),length,size)) return State::Network;
    FileOwner file;
    {
        SharedSPILock lock(pdMS_TO_TICKS(1000));
        if (!lock.locked() || SD.cardType()==CARD_NONE) return State::Storage;
        file.file=SD.open(stagePath,FILE_WRITE);
        if (!file.file || file.file.isDirectory()) return State::Storage;
    }
    for (size_t left=size; left;) {
        const auto n=left>block ? block : left;
        if (expired(started)) return State::Network;
        const int got=esp_http_client_read(h,reinterpret_cast<char*>(buffer),n);
        if (got<=0 || size_t(got)>n) return State::Network;
        SharedSPILock lock(pdMS_TO_TICKS(1000));
        if (!lock.locked() || file.file.write(buffer,got)!=size_t(got)) return State::Storage;
        left-=got;
    }
    if (!esp_http_client_is_complete_data_received(h) || headers.bad) return State::Network;
    esp_http_client_close(h);
    SharedSPILock lock;
    if (!lock.locked()) return State::Storage;
    file.file.flush();
    return State::Ready;
}

State download(const Job& job) {
    const uint32_t started=millis();
    modem::package::Upload upload;
    std::string url,pin;
    // A short identifier can select a file, never authorize a transfer.
    // Staged::prepare rechecks the pinned manifest against the live identity.
    auto source=job.source;
    for (const auto& rev : modem::package::splitRevisions)
        if (rev.matches(source)) source=rev.canonical;
    if (!readPlan(source,upload,url,pin)) return State::Manifest;
    const bool local = url==localSource;
    if (local!=job.route.empty()) return State::Manifest;
    std::unique_ptr<uint8_t[]> buffer(new(std::nothrow) uint8_t[block]);
    if (!buffer) return State::Memory;
    if (!local) {
        const State fetched=fetch(job,url,upload.size,buffer.get(),started);
        if (fetched!=State::Ready) return fetched;
    }
    FileOwner file;
    {
        SharedSPILock lock(pdMS_TO_TICKS(1000));
        if (!lock.locked()) return State::Storage;
        file.file=SD.open(local ? localPath : stagePath,FILE_READ);
        if (!file.file || file.file.isDirectory() || file.file.size()!=upload.size) return State::Storage;
    }
    Hash hash;
    if (mbedtls_sha256_starts(&hash.ctx,0)) return State::Digest;
    for (size_t left=upload.size; left;) {
        if (expired(started)) return local ? State::Storage : State::Network;
        const auto n=left>block ? block : left;
        {
            SharedSPILock lock(pdMS_TO_TICKS(1000));
            if (!lock.locked() || file.file.read(buffer.get(),n)!=n) return State::Storage;
        }
        if ((left==upload.size && modem::package::container(buffer.get(),n)) ||
            mbedtls_sha256_update(&hash.ctx,buffer.get(),n)) return State::Digest;
        left-=n;
    }
    uint8_t result[32];
    if (mbedtls_sha256_finish(&hash.ctx,result) || hexHash(result)!=upload.sha || expired(started))
        return State::Digest;
    pinned=pin;
    verifiedTarget=upload.target;
    return State::Ready;
}

void worker(void* input) {
    auto* job=static_cast<Job*>(input);
    esp_pm_lock_handle_t hold=nullptr;
    if (esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP,0,"lfota",&hold)==ESP_OK) esp_pm_lock_acquire(hold);
    const auto result=download(*job);
    delete job;
    if (hold) { esp_pm_lock_release(hold); esp_pm_lock_delete(hold); }
    status.store(result);
    vTaskDelete(nullptr);
}
} // namespace

State state() { return status.load(); }
void cancelDownload() { cancelled=true; }
std::string target() { return state()==State::Ready ? verifiedTarget : std::string{}; }
bool start(const std::string& source, const std::string& interfaceName) {
    if (selected.load() || state()==State::Downloading) return false;
    cancelled=false;
    status.store(State::Downloading);
    auto* job=new(std::nothrow) Job{source,interfaceName};
    if (job && xTaskCreate(worker,"lfota",14336,job,1,nullptr)==pdPASS) return true;
    delete job;
    status.store(State::Memory);
    return false;
}
bool select() {
    if (state()!=State::Ready) return false;
    selected.store(true);
    return true;
}
std::string takePin() {
    if (!selected.exchange(false) || state()!=State::Ready) return {};
    status.store(State::Idle);
    return pinned;
}

std::string hashPages(const modem::package::Pages& data) {
    Hash hash;
    uint8_t result[32];
    if (mbedtls_sha256_starts(&hash.ctx,0) || !data.visit([&](const uint8_t* bytes,size_t count) {
        return jacceServiceLink() && !mbedtls_sha256_update(&hash.ctx,bytes,count);
    }) || mbedtls_sha256_finish(&hash.ctx,result)) return {};
    return hexHash(result);
}

bool Staged::prepare(const std::string& source, modem::package::Upload& upload) {
    // Share the existing mount. readPlan takes the SPI lock.
    std::string current,url;
    if (!readPlan(source,upload,url,current) || current!=pin) return false;
    local = url==localSource;
    return true;
}
bool Staged::read(modem::package::Pages& data) {
    const size_t size=data.size();
    FileOwner file;
    {
        SharedSPILock lock(pdMS_TO_TICKS(1000));
        if (!lock.locked()) return false;
        file.file=SD.open(local ? localPath : stagePath,FILE_READ);
        if (!file.file || file.file.isDirectory() || file.file.size()!=size) return false;
    }
    const auto start=millis();
    for (size_t n=0;n<size;) {
        if (millis()-start>=120000u) return false;
        const auto count=size-n>block ? block : size-n;
        auto* dst=data.at(n,count);
        {
            SharedSPILock lock(pdMS_TO_TICKS(1000));
            if (!dst || !lock.locked() || file.file.read(dst,count)!=count) return false;
        }
        n+=count;
        if (!(n%65536u)) {
            jacceServiceLink();
            delay(1);
        }
    }
    return true;
}
} // namespace jacce::fw::baseband::ota
