#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// The device test double models typed keys, namespaces, failure injection,
// and scanning. The device uses native nonvolatile storage.
using esp_err_t=int;
enum { ESP_OK=0, ESP_ERR_NVS_NOT_FOUND=1, Fault=2 };
enum nvs_open_mode_t { NVS_READONLY, NVS_READWRITE };
enum nvs_type_t {
    NVS_TYPE_U8=1,NVS_TYPE_U16=2,NVS_TYPE_U32=4,NVS_TYPE_U64=8,
    NVS_TYPE_I8=17,NVS_TYPE_I16=18,NVS_TYPE_I32=20,NVS_TYPE_I64=24,
    NVS_TYPE_STR=33,NVS_TYPE_BLOB=66,NVS_TYPE_ANY=255
};
struct nvs_entry_info_t { char namespace_name[16],key[16]; nvs_type_t type; };
struct nvs_stats_t { size_t used_entries,free_entries,available_entries,total_entries,namespace_count; };
namespace test {
using Blob=std::vector<uint8_t>;
using Value=std::pair<nvs_type_t,Blob>;
using Space=std::map<std::string,Value>;
inline std::map<std::string,Space> storage;
inline bool failWrite=false;
inline bool failOpen=false, failCommit=false;
inline unsigned failReadAt=0;
inline bool failStats=false,failCount=false,bounded=false;
inline size_t pages=5,erases=0;
inline size_t slots(nvs_type_t type,size_t bytes) {
    if (type==NVS_TYPE_STR) return 1+(bytes+31)/32;
    if (type==NVS_TYPE_BLOB) return 2+(bytes+31)/32+(bytes ? (bytes-1)/4000 : 0);
    return 1;
}
inline size_t entries(const Space& space) {
    size_t result=0;
    for (const auto& pair:space) result+=slots(pair.second.first,pair.second.second.size());
    return result;
}
}
using nvs_handle_t=test::Space*;
inline int nvs_get_stats(const char* label,nvs_stats_t* s) {
    if (test::failStats || !label || std::strcmp(label,"nvs")) return Fault;
    s->namespace_count=test::storage.size();
    s->used_entries=s->namespace_count;
    for (const auto& pair:test::storage) s->used_entries+=test::entries(pair.second);
    s->total_entries=test::pages*126;
    s->free_entries=s->total_entries>s->used_entries ? s->total_entries-s->used_entries : 0;
    s->available_entries=s->free_entries>126 ? s->free_entries-126 : 0;
    return ESP_OK;
}
inline int nvs_get_used_entry_count(nvs_handle_t h,size_t* n) {
    if (test::failCount) return Fault;
    *n=test::entries(*h);
    return ESP_OK;
}
struct Iterator { std::vector<nvs_entry_info_t> all; size_t at=0; };
using nvs_iterator_t=Iterator*;
inline int nvs_open(const char* ns,nvs_open_mode_t m,nvs_handle_t* h) {
    if (test::failOpen) { test::failOpen=false; return Fault; }
    if (m==NVS_READONLY && !test::storage.count(ns)) return ESP_ERR_NVS_NOT_FOUND;
    if (test::bounded && !test::storage.count(ns)) {
        nvs_stats_t stats{};
        if (nvs_get_stats("nvs",&stats)!=ESP_OK || !stats.available_entries ||
            stats.namespace_count>=254) return Fault;
    }
    *h=&test::storage[ns];
    return 0;
}
inline void nvs_close(nvs_handle_t) {}
inline int nvs_erase_all(nvs_handle_t h) { ++test::erases; h->clear(); return 0; }
inline int nvs_commit(nvs_handle_t) {
    if (test::failCommit) { test::failCommit=false; return Fault; }
    return 0;
}
inline int nvs_entry_find(const char*,const char*,nvs_type_t,nvs_iterator_t* p) {
    *p=new Iterator;
    for (auto& [ns,s]:test::storage) for (auto& [key,v]:s) {
        nvs_entry_info_t row{};
        std::strcpy(row.namespace_name,ns.c_str()); std::strcpy(row.key,key.c_str());
        row.type=v.first;
        (*p)->all.push_back(row);
    }
    return (*p)->all.empty() ? ESP_ERR_NVS_NOT_FOUND : ESP_OK;
}
inline void nvs_release_iterator(nvs_iterator_t i) { delete i; }
inline int nvs_entry_info(nvs_iterator_t i,nvs_entry_info_t* e) { *e=i->all.at(i->at); return 0; }
inline int nvs_entry_next(nvs_iterator_t* i) {
    return ++(*i)->at==(*i)->all.size() ? ESP_ERR_NVS_NOT_FOUND : ESP_OK;
}
inline int get(nvs_handle_t h,const char* name,void* p,size_t* n,nvs_type_t t) {
    if (test::failReadAt && !--test::failReadAt) return Fault;
    if (!h->count(name)) return ESP_ERR_NVS_NOT_FOUND;
    const auto& [type,bytes]=h->at(name);
    if (*n<bytes.size() || type!=t) return Fault;
    *n=bytes.size();
    if (*n) std::memcpy(p,bytes.data(),*n);
    return 0;
}
inline int put(nvs_handle_t h,const char* name,const void* p,size_t n,nvs_type_t t) {
    if (test::failWrite) { test::failWrite=false; return Fault; }
    if (test::bounded) {
        nvs_stats_t stats{};
        if (nvs_get_stats("nvs",&stats)!=ESP_OK || test::slots(t,n)>stats.available_entries)
            return Fault;
    }
    const auto* b=static_cast<const uint8_t*>(p);
    (*h)[name]={t,test::Blob(b,b+n)};
    return 0;
}
#define SCALAR(tag,suffix,T) \
inline int nvs_get_##suffix(nvs_handle_t h,const char* name,T* v) { \
    size_t n=sizeof(T); return get(h,name,v,&n,NVS_TYPE_##tag); } \
inline int nvs_set_##suffix(nvs_handle_t h,const char* name,T v) { return put(h,name,&v,sizeof(T),NVS_TYPE_##tag); }
SCALAR(U8,u8,uint8_t)
SCALAR(I8,i8,int8_t)
SCALAR(U16,u16,uint16_t)
SCALAR(I16,i16,int16_t)
SCALAR(U32,u32,uint32_t)
SCALAR(I32,i32,int32_t)
SCALAR(U64,u64,uint64_t)
SCALAR(I64,i64,int64_t)
#undef SCALAR
inline int nvs_get_blob(nvs_handle_t h,const char* k,void* b,size_t* n) { return get(h,k,b,n,NVS_TYPE_BLOB); }
inline int nvs_get_str(nvs_handle_t h,const char* k,char* b,size_t* n) { return get(h,k,b,n,NVS_TYPE_STR); }
inline int nvs_set_blob(nvs_handle_t h,const char* k,const void* b,size_t n) { return put(h,k,b,n,NVS_TYPE_BLOB); }
inline int nvs_set_str(nvs_handle_t h,const char* k,const char* b) { return put(h,k,b,std::strlen(b)+1,NVS_TYPE_STR); }
