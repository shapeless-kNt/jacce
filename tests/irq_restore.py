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
int digitalRead(int){return level;}
int gpio_wakeup_enable(int pin,int pol){
    ++nWake;
    if(wakeFail)return -1;
    GPIO.pin[pin]={pol,true};return 0;
}
int gpio_wakeup_disable(int pin){GPIO.pin[pin].wakeup_enable=false;return 0;}
int gpio_intr_enable(int){
    ++nCpu;
    if(cpuFail)return -1;
    if(interrupt)masked=true;
    return 0;
}
namespace jacce::fw::pm{
void keepInSleep(int,bool){}
""" + pm[pm.index('bool wakeArmed('):pm.index('void keepInSleep(')] + "}" + ui[ui.index('struct LevelWakeGuard'):ui.index('void rearmUiWakePins')] + r"""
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
}
"""
with tempfile.TemporaryDirectory() as d:
 exe=Path(d)/'irq'
 subprocess.run(['g++','-std=c++17','-Wall','-Werror','-fsanitize=address,undefined','-no-pie','-x','c++','-','-o',str(exe)],input=cpp,text=True,check=True)
 subprocess.run([exe],check=True)
print('64 level wake cases PASS')
