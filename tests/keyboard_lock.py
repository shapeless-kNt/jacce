"""Exercise the matrix, event queue and synchronous reader across lock transitions."""
from pathlib import Path
import subprocess
import tempfile

board = Path(__file__).resolve().parents[1] / 'src/boards/tdeckmax'
source = (board / 'hal/Keyboard.cpp').read_text()
control = source[source.index('bool Keyboard::begin()'):source.index('void Keyboard::taskMain')]
reader = source[source.index('uint32_t Keyboard::poll()'):source.rindex('}')]
with tempfile.TemporaryDirectory() as root:
    test = Path(root) / 'lock.cpp'
    test.write_text(r'''
#include <cassert>
#include <deque>
#include <cstdio>
#include "hal/Keyboard.h"
namespace jacce::ui::shell { constexpr int kKeyMic=500, kTerminalChord=1024; }
namespace jacce::hal {
using namespace keymap;
using QueueHandle_t=void*;
constexpr int pdTRUE=1,KB_INT=15,KB_I2C_ADDR=52,kQueueLen=64,kTaskStack=3000,kTaskPriority=3;
constexpr int TCA8418_REG_INT_STAT=2,TCA8418_REG_KP_GPIO_1=29,TCA8418_REG_KP_GPIO_2=30,TCA8418_REG_KP_GPIO_3=31;
constexpr int LV_KEY_BACKSPACE=8,LV_KEY_ENTER=10,INPUT_PULLUP=2,pdPASS=1,MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2;
struct I2cGuard { I2cGuard(){} };
uint32_t now=0;
uint32_t millis(){return now;}
uint8_t regs[32]{};
std::deque<int> fifo;
bool fail=false,online=true,task=false;
void *kbdWake=nullptr;
int Wire=0,bus=0,token=0,queued=0;
struct {
    bool begin(int,int*){return true;}
    void matrix(int rows,int cols){
        unsigned mask=(1u<<cols)-1;
        regs[29]=(1u<<rows)-1;regs[30]=mask;regs[31]=mask>>8;
    }
    void writeRegister(int r,int val){++bus;regs[r]=val;}
} tca;
int keyRegister(int r){++bus;return fail?-1:regs[r];}
int eventCount(){++bus;return fifo.size();}
int readKeyEvent(){int n=fifo.front();fifo.pop_front();return n;}
void pinMode(int,int){}
bool keyIrqConfigured(bool){return true;}
void* xSemaphoreCreateBinary(){return online?&token:nullptr;}
void xSemaphoreGive(void*){++token;}
void vSemaphoreDelete(void*){}
void* xQueueCreateWithCaps(int,int,int){return &queued;}
void vQueueDeleteWithCaps(void*){}
void xQueueReset(void*){queued=0;}
int xQueueReceive(void*,uint32_t* k,int){*k=queued;return queued!=0;}
void(*runReader)(void*);
int xTaskCreatePinnedToCoreWithCaps(void(*fn)(void*),const char*,int,void*,int,void*,int,int){
    runReader=fn;return task;
}
struct {void println(const char*){}} Serial;
void Keyboard::taskMain(void* self){
    auto* k=static_cast<Keyboard*>(self);
    k->syncMatrix();
}
''' + control + reader + r'''
}
int main(){
    using namespace jacce::hal;
    for (online=false;;online=true) {
        Keyboard k;assert(k.begin());
        fifo={0x8a,10,0xa3,35};
        assert(k.poll()=='q' && k.poll()==0);
        fifo={0x81,1};
        k.setPaused(true);
        assert(!k.parked());
        assert(!k.poll() && !regs[29] && !regs[30] && !regs[31] && fifo.empty());
        assert(k.parked());
        const int quiet=bus;
        for(int i=0;i<1000;++i){k.setPaused(true);assert(!k.poll());}
        assert(bus==quiet && !token);
        fail=true;fifo={0x8a,10};k.setPaused(false);
        assert(!k.parked());
        assert(!k.poll());fail=false;
        now+=249;assert(!k.poll() && !fifo.empty());
        ++now;assert(!k.poll() && fifo.empty() && regs[29]==15 && regs[30]==255 && regs[31]==3);
        fifo={0x8a};assert(k.poll()=='q' && k.held('q'));
        k.setPaused(true);k.setPaused(false);
        assert(!k.parked() && !k.poll() && !k.held('q') && !k.parked());
        if(online)break;
    }
    Keyboard k;task=true;assert(k.begin());
    queued='q';k.setPaused(true);k.setPaused(false);
    assert(!k.poll() && token==2);
    runReader(&k);
    assert(!queued && !k.poll());
    queued='a';assert(k.poll()=='a');
    puts("PASS keypad parking, FIFO, modifiers, failed readback, task and UI fallback");
}
''')
    binary = test.with_suffix('')
    subprocess.run(['g++','-std=c++17','-Wall','-Werror','-fsanitize=address,undefined','-no-pie',
                    '-I',str(board),str(test),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True,timeout=10)
