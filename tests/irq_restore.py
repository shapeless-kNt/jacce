"""Exercise actual ESP32-S3 level interrupt guards with GPIO register doubles."""
from pathlib import Path
import tempfile, subprocess

board=Path(__file__).resolve().parents[1]/'src/boards/tdeckmax'
pm=(board/'app/PowerManager.cpp').read_text()
ui=(board/'main.cpp').read_text()
cpp=r"""
#include <cassert>
#include <cstdint>
using gpio_num_t=int;
constexpr int ESP_OK=0, HIGH=1, LOW=0, GPIO_INTR_HIGH_LEVEL=5, GPIO_INTR_LOW_LEVEL=4;
struct {struct {int int_type;bool wakeup_enable;bool int_ena=false;} pin[2];} GPIO;
int level, nWake, nCpu;
bool wakeFail,cpuFail,interrupt;
volatile bool masked;
constexpr int TOUCH_INT=0,IMU_INT=1;
bool touchWakeReady=false, imuReady=false, imuWakeReady=false, attachOk=false, readback=true;
volatile bool touchMasked=false,imuMasked=false;
unsigned attaches[2]={},detaches[2]={};
void onImuInt(){imuMasked=true;}
void onTouchInt(){touchMasked=true;}
int digitalRead(int){return level;}
int gpio_wakeup_enable(int pin,int pol){
    ++nWake;
    if(wakeFail)return -1;
    GPIO.pin[pin]={pol,true};return 0;
}
int gpio_wakeup_disable(int pin){GPIO.pin[pin].wakeup_enable=false;return 0;}
int gpio_intr_enable(int pin){
    ++nCpu;
    if(cpuFail)return -1;
    GPIO.pin[pin].int_ena=!interrupt;
    if(interrupt)masked=true;
    return 0;
}
namespace jacce::fw::pm{
void keepInSleep(int,bool){}
void wakeDetach(int pin){++detaches[pin];GPIO.pin[pin]={};}
bool wakeAttach(int pin,bool high,void(*handler)()){
    assert((pin==TOUCH_INT&&!high&&handler==onTouchInt)||(pin==IMU_INT&&high&&handler==onImuInt));
    ++attaches[pin];GPIO.pin[pin]={high?5:4,true,readback&&!interrupt};
    if(interrupt)handler();
    return attachOk;
}
""" + pm[pm.index('bool wakeArmed('):pm.index('void keepInSleep(')] + "}" + ui[ui.index('struct LevelWakeGuard'):ui.index('constexpr int16_t kW')] + r"""
int main(){
    for(int mask=0;mask<16;mask++){
        GPIO.pin[1]={mask&1?5:4,bool(mask&2),bool(mask&4)};
        assert(jacce::fw::pm::wakeArmed(1,mask&8)==((mask&6)==6 && bool(mask&1)==bool(mask&8)));
    }
    for(int bits=0;bits<64;bits++){
        bool high=bits&1;
        int want=high?5:4;
        GPIO.pin[1]={bits&2?want:9-want,bool(bits&4)};
        LevelWakeGuard guard;
        masked=true; level=!high; nWake=nCpu=0;
        wakeFail=bits&8; cpuFail=bits&16; interrupt=bits&32;
        guard.service(10,1,high,masked);
        bool repair=(bits&6)!=6;
        assert(nWake==int(repair));
        assert(nCpu==int(!(repair&&wakeFail)));
        assert(masked==((repair&&wakeFail)||cpuFail||interrupt));
        wakeFail=cpuFail=interrupt=false;
        guard.service(11,1,high,masked);
        assert(!masked && GPIO.pin[1].int_type==want && GPIO.pin[1].wakeup_enable);
        masked=true;level=high;
        guard.service(UINT32_MAX-200,1,high,masked);
        guard.service(48,1,high,masked);
        assert(!guard.paused);
        guard.service(49,1,high,masked);
        assert(guard.paused && !GPIO.pin[1].wakeup_enable);
        level=!high;wakeFail=true;
        guard.service(50,1,high,masked);
        assert(guard.paused && masked);
        wakeFail=false;
        guard.service(51,1,high,masked);
        assert(!guard.paused && !masked && GPIO.pin[1].wakeup_enable);
    }
    rearmUiWakePins(1,false);
    assert(!attaches[0]&&!attaches[1]);
    imuReady=true;
    rearmUiWakePins(UINT32_MAX-1999,true);
    assert(!touchWakeReady&&!imuWakeReady&&!GPIO.pin[0].int_ena&&!GPIO.pin[1].wakeup_enable);
    assert(touchWakeGuard.paused&&imuWakeGuard.paused);
    for(unsigned t=0;t<2000;++t)rearmUiWakePins(UINT32_MAX-1999+t,true);
    assert(attaches[0]==1&&attaches[1]==1);
    attachOk=interrupt=true;
    rearmUiWakePins(0,true);
    assert(attaches[0]==2&&attaches[1]==2);
    assert(touchWakeReady&&imuWakeReady&&touchMasked&&imuMasked);
    interrupt=false;level=0;
    rearmUiWakePins(1,true);
    assert(imuWakeGuard.proven&&!imuMasked&&touchMasked);
    level=1;rearmUiWakePins(2,true);
    assert(!touchMasked&&touchWakeGuard.proven);
    for(unsigned n=3;n<10003;++n)rearmUiWakePins(n,true);
    assert(attaches[0]==2&&attaches[1]==2);
    GPIO.pin[0].int_ena=false;
    GPIO.pin[1].int_type=4;
    rearmUiWakePins(10003,true);
    assert(attaches[0]==3&&attaches[1]==3&&!imuWakeGuard.proven&&!touchWakeGuard.proven);
    assert(jacce::fw::pm::wakeArmed(TOUCH_INT,false)&&jacce::fw::pm::wakeArmed(IMU_INT,true));
    GPIO.pin[1].wakeup_enable=false;
    imuReady=false;rearmUiWakePins(10004,true);
    assert(attaches[1]==3);
    imuReady=true;rearmUiWakePins(10005,true);
    assert(attaches[1]==4);
    GPIO.pin[0].wakeup_enable=false;
    readback=false;rearmUiWakePins(10006,true);
    assert(!touchWakeReady && touchWakeGuard.paused && attaches[0]==4);
    for(unsigned n=10007;n<12006;++n)rearmUiWakePins(n,true);
    assert(attaches[0]==4 && !GPIO.pin[0].wakeup_enable);
    readback=true;rearmUiWakePins(12006,true);
    assert(touchWakeReady&&!touchWakeGuard.paused&&attaches[0]==5);
}
"""
with tempfile.TemporaryDirectory() as d:
 exe=Path(d)/'irq'
 subprocess.run(['g++','-std=c++17','-Wall','-Werror','-fsanitize=address,undefined','-no-pie','-x','c++','-','-o',str(exe)],input=cpp,text=True,check=True)
 subprocess.run([exe],check=True)
print('64 level wake cases, reattach, synchronous IRQ, 10000 quiet polls and wrap PASS')
