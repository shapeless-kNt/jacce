// The UI runs on one thread. Keep short-lived objects and labels together
// so that rebuilding a page cannot split the system's large transfer buffers.
#include <multi_heap.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_timer.h>
#endif
#include "ui/TaskMemory.h"
namespace jacce::ui::tasks {
namespace {
EXT_RAM_BSS_ATTR alignas(16) uint8_t arena[384*1024];
multi_heap_handle_t pool;
// Preserve allocator alignment. IDs outlive individual screen instances.
struct Header { uint32_t size, id; };
static_assert(sizeof(Header)==8 && alignof(Header)<=4);
size_t used[64]{};
unsigned current;
portMUX_TYPE failureLock=portMUX_INITIALIZER_UNLOCKED;
uint32_t failed{};
uint32_t startupStage{};
AllocationFailure first{};
uint64_t failureUs{};
// The hook may run with flash cache disabled. Use only internal RAM and
// IRAM routines here. Convert the timestamp later on the reporting task.
void IRAM_ATTR failure(size_t size,uint32_t caps,const char*){
    portENTER_CRITICAL_SAFE(&failureLock);
    if(!failed){
        first.size=uint32_t(size);
        first.caps=caps;
        first.stage=startupStage;
#if defined(ARDUINO_ARCH_ESP32)
        failureUs=uint64_t(esp_timer_get_time());
#endif
    }
    if(failed!=UINT32_MAX)++failed;
    portEXIT_CRITICAL_SAFE(&failureLock);
}
void monitorAllocator(){
    // Startup and display initialization run on the same thread.
    static bool installed=false;
    if(!installed){
        heap_caps_register_failed_alloc_callback(failure);
        installed=true;
    }
}
bool local(const Header* p) {
    return uintptr_t(p)-uintptr_t(arena)<sizeof arena;
}
void drop(Header* p){
    if(local(p)) multi_heap_free(pool,p);
    else heap_caps_free(p);
}
}
void memoryStage(uint32_t stage){
    portENTER_CRITICAL(&failureLock);
    startupStage=stage;
    portEXIT_CRITICAL(&failureLock);
    if(stage==1)monitorAllocator();
}
void recordRetention(uint32_t largest,uint32_t freeBefore,uint32_t freeAfter){
    portENTER_CRITICAL(&failureLock);
    first.before=largest;
    first.after=freeBefore>freeAfter ? freeBefore-freeAfter : 0;
    portEXIT_CRITICAL(&failureLock);
}
AllocationFailure firstFailure(){
    portENTER_CRITICAL(&failureLock);
    auto info=first;
    auto us=failureUs;
    portEXIT_CRITICAL(&failureLock);
    info.ms=uint32_t(us/1000);
    return info;
}
void init(){
    pool=multi_heap_register(arena,sizeof arena);
    // Keep stacks, DMA, interrupt allocations and buffers explicitly marked
    // INTERNAL in internal RAM. Most default allocations go to PSRAM first.
    heap_caps_malloc_extmem_enable(16);
    monitorAllocator();
}
unsigned owner(unsigned id){
    unsigned prev=current;
    current=id<64?id:0;
    return prev;
}
size_t displayBytes(unsigned id){return id && id<64 ? used[id] : 0;}
uint32_t allocationFailures(){
    portENTER_CRITICAL(&failureLock);
    auto n=failed;
    portEXIT_CRITICAL(&failureLock);
    return n;
}
Memory snapshot(){
    Memory result;
    auto read=[](uint32_t caps){
        multi_heap_info_t info{};
        heap_caps_get_info(&info,caps|MALLOC_CAP_8BIT);
        return Heap{info.total_free_bytes,info.largest_free_block};
    };
    result.internal=read(MALLOC_CAP_INTERNAL);
    result.external=read(MALLOC_CAP_SPIRAM);
    multi_heap_info_t info{};
    if(pool)multi_heap_get_info(pool,&info);
    result.display={info.total_free_bytes,info.largest_free_block};
    result.failures=allocationFailures();
    return result;
}
bool displayIntegrity(){return pool && multi_heap_check(pool,false);}
extern "C" void jacce_display_free(void* addr) {
    if(!addr)return;
    auto* p=static_cast<Header*>(addr)-1;
    used[p->id]-=p->size;
    drop(p);
}
extern "C" void* jacce_display_resize(void* addr,size_t n) {
    if(!n){jacce_display_free(addr);return nullptr;}
    if(n>SIZE_MAX-sizeof(Header))return nullptr;
    const size_t total=n+sizeof(Header);
    auto* p=addr ? static_cast<Header*>(addr)-1 : nullptr;
    const unsigned id=p?p->id:current;
    const size_t old=p?p->size:0;
    const bool external=p&&!local(p);
    // realloc must leave the original block and its counter intact on failure.
    Header* q=nullptr;
    if(pool&&!external) q=static_cast<Header*>(p?multi_heap_realloc(pool,p,total):multi_heap_malloc(pool,total));
    if(!q){
        constexpr unsigned caps=MALLOC_CAP_8BIT|MALLOC_CAP_SPIRAM;
        q=static_cast<Header*>(external?heap_caps_realloc(p,total,caps):heap_caps_malloc(total,caps));
        if(!q)return nullptr;
        if(p&&!external){
            std::memcpy(q+1,addr,std::min(old,n));
            drop(p);
        }
    }
    q->id=id;
    q->size=n;
    used[id]=used[id]-old+n;
    return q+1;
}
}
