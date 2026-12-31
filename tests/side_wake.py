"""Exercise physical side-button sampling, level IRQ and SOS counting without a device."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src'
s=(src/'boards/tdeckmax/main.cpp').read_text()
def section(a,b):
 i=s.index(a)
 return s[i:s.index(b,i)]
code=r"""
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include "boards/tdeckmax/hal/SideButton.h"
#include "ui/EmergencyGesture.h"
using gpio_num_t=int;
enum {BOOT_BUTTON=0,HIGH=1,LOW=0,GPIO_INTR_HIGH_LEVEL=5,GPIO_INTR_LOW_LEVEL=4,INPUT_PULLUP=2,ESP_OK=0};
#define IRAM_ATTR
bool bootWakeReady=false,uiBusyActive=false,uiWake=true;
volatile bool bootMasked=false;
bool low=false,armed=false,notify=false,late=false;
int fail=0,irq=0,actions=0,sos=0,attached=0,clicks=0;
uint32_t t,uiBusyUntil;
uint32_t millis(){return t;}
void pinMode(int,int){}
void touchClick(){++clicks;}
int digitalRead(int n){assert(n==0);return !low;}
void uiWakeFromIsr(){notify=true;}
namespace jacce::ui::shell{
 EmergencyPresses gesture;
 struct Backend{bool silenceAlert(){return false;}} backend_;
 auto& backend(){return backend_;}
 bool running(){return true;}
 void sideButton(uint32_t now){++actions;if(gesture.press(now))++sos;}
}
namespace jacce::fw::pm {
 void maskFromIsr(int pin){assert(pin==0 && armed);armed=false;}
}
"""+section("constexpr uint32_t kUiBusyMs","SemaphoreHandle_t uiWake")+section("void uiBusy()","void uiWakeFromTask()")+section("void IRAM_ATTR onBootInt()","// UI task only.")+r"""
bool asserted(){return low ? irq==GPIO_INTR_LOW_LEVEL : irq==GPIO_INTR_HIGH_LEVEL;}
void edge(bool pressed){
 low=pressed;
 if(armed && asserted())onBootInt();
}
int gpio_intr_enable(int pin){
 assert(!armed&&pin==0&&!bootMasked);
 if(fail==3)return -1;
 if(late){low=!low;late=false;}
 armed=true;edge(low);return 0;
}
int gpio_wakeup_enable(int pin,int level){
 assert(!armed&&pin==0);
 if(fail==2)return -1;
 irq=level;return 0;
}
namespace jacce::fw::pm {
 bool wakeArmed(int pin,bool high){
  assert(pin==0);
  return armed && irq==(high?GPIO_INTR_HIGH_LEVEL:GPIO_INTR_LOW_LEVEL);
 }
 bool wakeAttach(int pin,bool high,void(*fn)()){
  assert(!armed && pin==0 && !high && fn==onBootInt);
  ++attached;
  if(fail==1)return false;
  irq=GPIO_INTR_LOW_LEVEL;
  armed=true;edge(low);return true;
 }
 void wakeDetach(int pin){assert(pin==0);irq=0;armed=false;}
}
"""+section("void pollBootButton(","namespace {")+r"""
uint32_t fallback(uint32_t wait){
"""+section("    if ((!bootWakeReady","\n")+r"""
 return wait;
}
void poll(uint32_t delta=0){t+=delta;notify=false;pollBootButton(t);}
void stable(bool pressed){
 edge(pressed); poll();
 for(int i=0;i<6;i++)poll(5);
}
int main(int argc,char** argv){
 assert(argc==2);
 int mode=atoi(argv[1]);
 t=UINT32_MAX-127;
 if(mode==1)low=true;
 if(mode==2)fail=1;
 poll();
 if(mode==1){
   assert(!actions&&armed&&!asserted()&&!inputBusy(t));
   poll(8000);assert(!actions);
   stable(false);
 }
 if(mode==2){
   assert(!bootWakeReady&&fallback(1000)==10&&fallback(5)==5);
   stable(true);stable(false);assert(actions==1);fail=0;
   poll(1940);assert(bootWakeReady&&attached==2);
 }
 if(mode==3||mode==4){
   fail=mode-1;stable(true);
   assert(!bootWakeReady&&!bootMasked&&!armed&&fallback(250)==10);
   fail=0;poll(2000);assert(armed&&!asserted());
   stable(false);
 }
 if(mode==5){
   edge(true);poll();late=true;poll(30);
   assert(bootMasked&&notify&&!armed&&!low);
   poll();poll(30);assert(armed&&!asserted());
 }
 if(mode==6){
   edge(true);poll();edge(false);poll(7);assert(!actions&&armed);
 }
 if(mode==7||mode==8){
   if(mode==7) armed=false;
   else irq=GPIO_INTR_HIGH_LEVEL;
   poll();assert(!bootWakeReady && !armed && fallback(1000)==10);
   stable(true);stable(false);assert(actions==1);
   poll(1939);assert(!armed && attached==1);
   poll(1);assert(armed && attached==2);
 }
 assert(fallback(1000)==1000);
 poll(3000);assert(!inputBusy(t));
 int before=actions;
 edge(true);assert(notify);poll();poll(29);assert(actions==before);
 poll(1);assert(actions==before+1&&armed&&!asserted());
 for(unsigned i=0;i<60;++i){
   poll(1000);
   if(i>=1)assert(!inputBusy(t)&&!bootMasked&&!asserted());
 }
 assert(actions==before+1);
 edge(false);assert(notify);poll();poll(30);assert(armed&&!asserted());
 for(int i=0;i<5;i++){stable(true);stable(false);}
 assert(actions==before+6&&sos==1&&clicks==actions);
 printf("mode %d held, release and five-press SOS OK\n",mode);
}
"""
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'side.cpp'
 p.write_text(code)
 exe=p.with_suffix('')
 subprocess.run(['g++','-std=c++17','-Wall','-Werror','-I'+str(src),'-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
 for i in range(9):subprocess.run([str(exe),str(i)],check=True,timeout=10)
