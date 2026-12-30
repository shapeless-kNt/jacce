"""Run MAX player and mixer paths with deterministic task interleavings."""
from pathlib import Path
import tempfile,subprocess
app=Path(__file__).resolve().parents[1]/'src/boards/tdeckmax/app'
u=(app/'UtilityWorker.cpp').read_text()
m=(app/'AudioMixer.inc').read_text()
assert 'while(dev.ready())' in u and 'if(player&&transport.paused)' not in u
assert 'workers[0].cancel=true;wakePlayer();' in u
code=r'''
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <cstring>
#include <functional>
using TaskHandle_t=int*;
using QueueHandle_t=int*;int ids[]={0,1,2,3,4};
using StaticQueue_t=int;
#define EXT_RAM_BSS_ATTR
constexpr int pdTRUE=1,portMAX_DELAY=-1;
int pdMS_TO_TICKS(int n){return n;}
namespace pm{
 enum class Hold{Utility};
 bool held;
 void hold(Hold,bool value){assert(held!=value);held=value;}
}
namespace utility {
 constexpr unsigned samples=160,jobCount=8;
 void mix(int16_t* out,const int16_t* a,const int16_t* b,const int16_t* c){
  *out=(a?*a:0)+(b?*b:0)+(c?*c:0);
 }
}
namespace note {
 constexpr unsigned block=160;
 struct State{unsigned frame,count;bool paused;};
 unsigned jump(unsigned f,int s,unsigned){return f+s;}
}
namespace rec{bool privatePlay;}
namespace phonejournal{void wipe(void* p,size_t n){memset(p,0,n);}}
int ended,opened,writes,sample,reads;
struct Yield{};
namespace handheld::voice{
 enum class Code{AudioUnavailable};
 struct AudioDevice {
  void end(){++ended;}
  bool prepare(int,bool){++opened;return true;}
  bool beginNote(){return false;}
  bool readNote(uint8_t*,bool&){return false;}
  unsigned write(int16_t* p,unsigned n){++writes;sample=*p;throw Yield{};}
 };
}
int slots[5],signals[3],task=1;
int* xTaskGetCurrentTaskHandle(){return ids+task;}
void xTaskNotifyGive(int* addr){int h=*addr;assert(h==1||h==2);++signals[h];}
std::function<void()> during;
int ulTaskNotifyTake(int clear,int limit){
 assert(clear && limit==portMAX_DELAY);
 if(task==2)throw Yield{};
 during();
 assert(signals[1]);signals[1]=0;return 1;
}
void vTaskDelay(int){assert(false);}
int xQueueReceive(int* q,void* p,int){
 if(!slots[*q])return 0;
 --slots[*q]; *static_cast<int16_t*>(p)=*q;++reads;return pdTRUE;
}
void xQueueReset(int* q){slots[*q]=0;}
int xQueueSend(int* q,const void*,int){++slots[*q];return pdTRUE;}
int uxQueueMessagesWaiting(int* q){return slots[*q];}
'''+u[u.index('std::mutex lifecycle;'):u.index('#include "AudioMixer.inc"')]+m[:m.index('bool AudioPort::prepare')].replace(' bool opened=false,capturing=false;',' static bool opened=false,capturing=false;')+r'''
struct Worker{std::atomic<bool> cancel{false};} workers[8];
int status(unsigned){return 1;}
'''+u[u.index('note::State noteState()'):u.index('bool recording()')]+u[u.index('void stop(unsigned n)'):u.index('uint32_t lastAudioProgress')]+r'''
void step(){task=2;signals[2]=0;try{mixLoop(nullptr);}catch(Yield&){}task=1;}
int main(){
 mixerTask=ids+2;
 for(unsigned i=0;i<4;i++){ports[i].queue=ids+i+1;ports[i].cancelled=&workers[i].cancel;}
 auto& p=ports[0];p.player=true;
 for(unsigned other:{0u,1u,3u})for(unsigned action=0;action<6;action++){
  transport.reset();workers[0].cancel=false;transport.count=100;
  acquireJob();if(other)acquireJob();
  p.state=PortState::Opening;slots[1]=4;
  step();assert(transport.frame==1 && slots[1]==3 && sample==1);
  noteControl(0);
  if(other){ports[other].state=PortState::Live;slots[other+1]=1;}
  unsigned previous=writes,ends=ended;
  step();
  assert(transport.frame==1 && slots[1]==3);
  assert(writes==previous+bool(other) && ended==ends+!other);
  if(other)assert(sample==int(other+1));
  int cycles=0;
  during=[&]{
   ++cycles;
   assert(parkedPlayer==ids+1 && jobs==bool(other) && pm::held==bool(other));
   if(action==0){noteControl(2);assert(noteState().frame==3);}
   if(action==1)stop(0);
   else if(action==2)stop();
   else if(action==3 && cycles==1)xTaskNotifyGive(ids+1);
   else if(action==4 && cycles==1){noteControl(0);noteControl(0);}
   else noteControl(0);
  };
  if(action==5){int16_t data[160]{};assert(p.write(data,160)==160);}
  else assert(p.ready()==(action!=1 && action!=2));
  assert(cycles==1+(action==3||action==4));
  assert(!parkedPlayer && jobs==1+bool(other) && pm::held);
  if(!transport.paused){
   assert(signals[2]);transport.seek=UINT32_MAX;
   step();assert(sample==1 && transport.frame==2);
  }
  p.state=PortState::Closing;
  if(other){ports[other].state=PortState::Closing;releaseJob();}
  step();releaseJob();assert(!pm::held && !jobs && p.state==PortState::Idle);
  for(auto& w:workers)w.cancel=false;
 }
 assert(opened==ended);
 puts("PASS pause, seek, stop, stop all, stale signal, rapid resume/pause, PCM queue, radio, alarm and PM ownership");
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'audio.cpp'
    p.write_text(code)
    exe=p.with_suffix('')
    subprocess.run(['g++','-std=c++17','-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,timeout=10)
