"""Verify first-failure attribution and concurrent updates using the MAX heap hook."""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / "src"
cpp = r"""
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#define ARDUINO 1
#define ARDUINO_ARCH_ESP32 1
#define IRAM_ATTR
#define EXT_RAM_BSS_ATTR
#define portMUX_TYPE std::mutex
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL_SAFE(p) ((p)->lock())
#define portEXIT_CRITICAL_SAFE(p) ((p)->unlock())
#define portENTER_CRITICAL(p) portENTER_CRITICAL_SAFE(p)
#define portEXIT_CRITICAL(p) portEXIT_CRITICAL_SAFE(p)
enum { MALLOC_CAP_8BIT=1, MALLOC_CAP_SPIRAM=2, MALLOC_CAP_INTERNAL=4 };
using multi_heap_handle_t = void*;
struct multi_heap_info_t { size_t total_free_bytes, largest_free_block; };
void* multi_heap_register(void* p,size_t){return p;}
void multi_heap_free(void*,void*){std::abort();}
void* multi_heap_realloc(void*,void*,size_t){std::abort();}
void* multi_heap_malloc(void*,size_t){std::abort();}
void multi_heap_get_info(void*,multi_heap_info_t*){}
bool multi_heap_check(void*,bool){return true;}
void heap_caps_get_info(multi_heap_info_t*,unsigned){}
void* heap_caps_realloc(void*,size_t,unsigned){std::abort();}
void* heap_caps_malloc(size_t,unsigned){std::abort();}
void heap_caps_free(void*){std::abort();}
void heap_caps_malloc_extmem_enable(size_t){}
static unsigned reads;
uint64_t esp_timer_get_time(){++reads;return 16076999;}
using Hook=void(*)(size_t,uint32_t,const char*);
static Hook hook;
void heap_caps_register_failed_alloc_callback(Hook f){assert(!hook);hook=f;}
#include "boards/tdeckmax/app/DisplayHeap.inc"
int main(){
    using namespace jacce::ui::tasks;
    memoryStage(1);
    assert(hook);
    recordRetention(5232,6240,7230);
    auto blank=firstFailure();
    assert(!blank.size && !blank.caps && !blank.ms && !blank.stage);
    assert(blank.before==5232 && !blank.after);
    memoryStage(6);
    init();
    assert(!allocationFailures());
    memoryStage(14);
    hook(4624,16384,nullptr);
    recordRetention(4812,9432,4460);
    memoryStage(13);
    auto verify=[](){
        const auto info=firstFailure();
        assert(info.ms==16076 && info.stage==14 && info.size==4624 && info.caps==16384);
        assert(info.before==4812 && info.after==4972);
    };
    auto writer=[](){for(unsigned i=0;i<10000;++i)hook(123,1,nullptr);};
    std::thread a(writer),b(writer);
    for(unsigned i=0;i<10000;++i)verify();
    a.join();
    b.join();
    verify();
    assert(reads==1 && allocationFailures()==20001 && snapshot().failures==20001);
    failed=UINT32_MAX;
    hook(7,3,nullptr);
    verify();
    assert(allocationFailures()==UINT32_MAX);
}
"""
with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    for name in ("multi_heap.h", "esp_timer.h"):
        (root / name).touch()
    probe = root / "probe.cpp"
    probe.write_text(cpp)
    exe = root / "probe"
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pthread",
                    "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-no-pie",
                    "-I", root, "-I", src, probe, "-o", exe], check=True)
    subprocess.run([exe], check=True, timeout=30)
print("PASS startup heap hook, retention samples, concurrent reporting and saturation")
