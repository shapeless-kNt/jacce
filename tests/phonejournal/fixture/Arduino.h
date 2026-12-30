#pragma once
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

constexpr unsigned FILE_READ = 1, FILE_APPEND = 2, FILE_WRITE = 3, CARD_NONE = 0;
constexpr unsigned MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;
constexpr unsigned pdMS_TO_TICKS(unsigned n) { return n; }
inline bool busHeld = false;
inline unsigned delays = 0;
inline std::vector<void*> allocations;
inline void* heap_caps_malloc(size_t n, unsigned flags) {
    assert(flags == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    allocations.push_back(std::malloc(n));
    return allocations.back();
}
struct SharedSPILock {
    explicit SharedSPILock(unsigned) { assert(!busHeld); busHeld = true; }
    ~SharedSPILock() { busHeld = false; }
    bool locked() const { return busHeld; }
};
inline void vTaskDelay(unsigned) { assert(!busHeld); ++delays; }

#define SD_PATH_SMS "/private"
inline size_t bytesRead = 0;
inline bool failWrite = false;
struct File {
    std::string* data = nullptr;
    size_t pos = 0;
    explicit operator bool() const { return data != nullptr; }
    size_t size() const { return data->size(); }
    bool isDirectory() const { return false; }
    File openNextFile() { return {}; }
    const char* name() const { return ""; }
    void close() { data = nullptr; }
    void flush() {}
    bool seek(size_t target) {
        if (target > size()) return false;
        pos = target;
        return true;
    }
    int read() {
        if (pos >= size()) return -1;
        ++bytesRead;
        return static_cast<unsigned char>((*data)[pos++]);
    }
    size_t read(uint8_t* out, size_t n) {
        n = std::min(n,size()-pos);
        std::memcpy(out,data->data()+pos,n);
        bytesRead += n;
        pos += n;
        return n;
    }
    size_t print(char c) { data->push_back(c); return 1; }
    size_t write(const uint8_t* src, size_t n) {
        if (failWrite) n /= 2;
        data->append(reinterpret_cast<const char*>(src),n);
        return n;
    }
};
namespace fs {
struct FS {
    std::map<std::string,std::string> files;
    bool mounted = true;
    unsigned cardType() const { return mounted ? 1 : CARD_NONE; }
    bool exists(const char* path) const { return files.count(path); }
    bool mkdir(const char*) { return true; }
    bool remove(const char* path) { return files.erase(path); }
    bool rename(const char* from, const char* to) {
        if (!exists(from)) return false;
        files[to] = files[from];
        return remove(from);
    }
    size_t totalBytes() const {return 8*1024*1024;}
    size_t usedBytes() const {return 0;}
    File open(const char* path, unsigned mode=FILE_READ) {
        if(mode==FILE_WRITE)files[path].clear();
        if (mode == FILE_READ && !exists(path)) return {};
        return {&files[path]};
    }
};
}
inline fs::FS SD, LittleFS;
namespace handheld::storage::flash {
inline size_t freeBytes = 2*1024*1024;
inline unsigned walks=0;
inline bool failSpace=false;
}
inline bool esp_littlefs_mounted(const char* label) {return LittleFS.mounted && !std::strcmp(label,"littlefs");}
inline int esp_littlefs_info(const char* label,size_t* total,size_t* used) {
    using namespace handheld::storage::flash;
    if(!esp_littlefs_mounted(label)||failSpace)return -1;
    *total=4*1024*1024;
    if(used){*used=*total-freeBytes;++walks;}
    return 0;
}

using nvs_handle_t = int;
using esp_err_t = int;
constexpr int NVS_READWRITE = 1, NVS_READONLY = 0, ESP_OK = 0, ESP_ERR_NVS_NOT_FOUND = 1;
inline std::map<std::string,std::vector<uint8_t>> persistent;
inline int nvs_open(const char*, int, int* handle) { *handle = 1; return ESP_OK; }
inline int nvs_get_blob(int, const char* name, uint8_t* buf, size_t* size) {
    auto it = persistent.find(name);
    if (it == persistent.end()) return ESP_ERR_NVS_NOT_FOUND;
    assert(*size >= it->second.size());
    *size = it->second.size();
    std::memcpy(buf,it->second.data(),*size);
    return ESP_OK;
}
inline int nvs_set_blob(int, const char* name, const uint8_t* buf, size_t size) {
    persistent[name].assign(buf,buf+size);
    return ESP_OK;
}
inline int nvs_commit(int) { return ESP_OK; }
inline void nvs_close(int) {}

namespace entropy {
struct Entropy {
    enum class Status { Ok };
    unsigned serial = 0;
    Status fill(uint8_t* dst, size_t n) {
        assert(n >= sizeof(serial));
        ++serial;
        std::memset(dst,0,n);
        std::memcpy(dst,&serial,sizeof(serial));
        return Status::Ok;
    }
};
inline Entropy* global() { static Entropy source; return &source; }
}
