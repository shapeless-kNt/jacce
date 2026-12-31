"""Run MAX motion configuration and polling with simulated Bosch responses."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src'
hal=src/'boards/tdeckmax/hal'
s=(hal/'Motion.cpp').read_text()
def section(a,b):
    return s[s.index(a):s.index(b,s.index(a))]
code=r"""
#include <cassert>
#include <cstdio>
#include "Motion.h"
#include "MotionSchedule.h"
#include "power/WakeStats.h"
#include "motion/MotionPolicy.h"
#include "bosch/bhy2.h"
using namespace jacce;
using jacce::hal::motion::Reading;
using jacce::hal::motion::Gestures;
using jacce::hal::motion::MotionRecovery;
using jacce::hal::motion::fifoDue;
"""+section("bhy2_dev dev","void signalWake")+r"""
bool arm=true,valid=true;
unsigned sets=0,stops=0,confirms=0,rawStarts=0,len=12,lat=0,rate=0x3f800000;
struct {void printf(const char*,...){}void println(const char*){}} Serial;
bool sensor(uint8_t id,float hz,uint32_t latency){
 ++sets;
 if(id==wakeId)return arm;
 if(id==accId){
  if(hz==0)++stops;
  else if(hz==25)++rawStarts;
  else assert(hz==50 && latency==200);
 }
 return true;
}
bool available(uint8_t){return true;}
int bhy2_hif_get_parameter(int param,uint8_t* cfg,unsigned size,uint32_t* got,void*){
 assert(param==BHY2_PARAM_SENSOR_CONF_0+wakeId && size==12);
 ++confirms;*got=len;
 for(unsigned i=0;i<4;i++){cfg[i]=rate>>(8*i);cfg[i+4]=lat>>(8*i);}
 return valid?0:-1;
}
void saveCount(){}
void refreshScale(){}
constexpr int IMU_INT=21;
int digitalRead(int){return 1;}
extern "C" int8_t bhy2_set_virt_sensor_range(uint8_t,uint16_t,bhy2_dev*){return 0;}
extern "C" int8_t bhy2_get_and_process_fifo(uint8_t*,uint32_t,bhy2_dev*){return 0;}
"""+section("bool motionConfirmed()","\n}\n}")+"\n}\n"+section("void configure(","Reading reading()")+r"""
int main(){
 state.ready=true;wakeId=BHY2_SENSOR_ID_ANY_MOTION_LP_WU;
 configure(false,true,false,250);
 assert(!idleBudgetMs(0));
 configure(false,true,false,500);
 lastPoll=UINT32_MAX-399;
 assert(idleBudgetMs(lastPoll)==1000 && idleBudgetMs(0)==600 && idleBudgetMs(599)==1 && idleBudgetMs(600)==1);
 failures=1;assert(!idleBudgetMs(10));failures=0;
 irqHigh=true;assert(!idleBudgetMs(10));irqHigh=false;
 gestures.motion=false;assert(!idleBudgetMs(10));gestures.motion=true;
 lastPoll=0;
 auto before=sets;
 for(unsigned i=0;i<100;i++)configure(false,true,false,i%2?250:500);
 assert(sets==before && !confirms);
 arm=false;gestures.rearmMotion=true;poll(1000);
 assert(rawWake && rawStarts==1 && state.wake);
 assert(!idleBudgetMs(1000));
 arm=true;
 auto disabled=stops;
 poll(2999);assert(!confirms);
 len=4;poll(3000);assert(!confirms);poll(3040);assert(confirms==1 && rawWake);
 len=12;rate=0;poll(7040);assert(confirms==2 && rawWake);
 rate=0x3f800000;lat=10;poll(15040);assert(confirms==3 && rawWake);
 lat=0;valid=false;poll(31040);assert(confirms==4 && rawWake && stops==disabled);
 valid=true;poll(63040);assert(confirms==5 && !rawWake && stops==disabled+1 && state.wake);
 configure(false,true,true,200);arm=false;gestures.rearmMotion=true;
 assert(!idleBudgetMs(64000));
 for(unsigned t=64000;t<164000;t+=250)poll(t);
 assert(rawWake && confirms==5 && stops==disabled+1 && rawStarts==1);
 configure(true,false,false,250);irqHigh=false;
 assert(idleBudgetMs(lastPoll)==1000);
 state.steps=false;assert(!idleBudgetMs(lastPoll));
 puts("PASS: 100 latency transitions without writes, fallback, short/rate/latency/error, recovery, fall isolation");
}
"""
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'motion.cpp'
 p.write_text(code)
 exe=p.with_suffix('')
 subprocess.run(['g++','-std=c++17','-I'+str(src),'-I'+str(hal),'-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True,timeout=10)
