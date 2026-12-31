"""Exercise MAX boot and motion power transitions with simulated NVS and I2C."""
import subprocess
import tempfile
from pathlib import Path

src = Path(__file__).resolve().parents[1] / "src"
main = (src / "boards/tdeckmax/main.cpp").read_text()
boot = main[main.index("    pinMode(GPS_TX, INPUT);", main.index("void setup()")):
            main.index('    Serial.printf("[io] XL9555 safe defaults')]
motion = main[main.index("void jacceMotionEnabled(bool enabled) {"):
              main.index("uint32_t jacceEpdRefreshes() {")]
measured = main[main.index("uint16_t jacceMeasuredRails() {"):
                main.index("\n}", main.index("uint16_t jacceMeasuredRails() {")) + 2]
cpp = r"""
#include "power/EnergyPolicy.h"
#include <cassert>
#include <string>
bool imuReady, imuPowered, imuRailKnown, imuMasked, imuWakeReady, ok, isolated, began;
int imuWakeGuard, writes, reads, flags;
uint32_t imuRetryAt, t;
constexpr int GPS_TX=1, INPUT=2, IMU_INT=3, XL9555_IMU_1V8_EN=3;
uint32_t millis(){return t;}
void delay(unsigned n){t+=n;}
void onImuInt(){}
void pinMode(int p,int m){assert(p==GPS_TX && m==INPUT);isolated=true;}
struct Preferences{
    bool begin(std::string s,bool ro){assert(s=="jacce_ui" && ro);++reads;return flags&8;}
    bool getBool(std::string k,bool d){
        if(k=="steps_on") {assert(d);return flags&1;}
        if(k=="motion_wake") {assert(d);return flags&2;}
        assert(k=="fall_on" && !d);return flags&4;
    }
    void end(){}
};
bool rail, phone;
uint16_t inputs;
unsigned samples;
struct IO{
    bool set(int pin,bool v){assert(pin==3);++writes;rail=v;return ok;}
    bool readInputs(uint16_t& pins){++samples;pins=inputs;return ok;}
} expander;
namespace jacce::hal {
bool expanderSafeDefaults(IO&,bool en,bool v){
    assert(isolated);rail=v;phone=en;return ok;
}
namespace motion {
bool begin(){assert(rail);return began;}
void end(){assert(imuReady);}
}
}
namespace jacce::fw::pm {
void wakeDetach(int){}
bool wakeAttach(int pin,bool high,void(*fn)()){
    assert(pin==IMU_INT && high && fn==onImuInt);
    return flags&16;
}
}
void boot(bool storageMode,bool enablePhone,bool backupMode){
""" + boot + "}" + motion + measured + r"""
int main(){
    for(unsigned n=0;n<65536;++n){
        inputs=uint16_t(n);
        ok=true;assert(jacceMeasuredRails()==n%2048);
        ok=false;assert(jacceMeasuredRails()==UINT16_MAX);
        assert(samples==2*(n+1) && !writes);
    }
    for(int i=0;i<512;++i){
        flags=i; reads=writes=0; isolated=imuReady=imuWakeReady=false; imuRetryAt=0;
        ok=i&128; began=true;
        boot(i&32,i&64,i&256);
        bool wanted=!(i&288) && (!(i&8) || (i&7));
        assert(phone==bool(i&64) && reads==!(i&288));
        assert(rail==wanted && imuRailKnown==ok && imuPowered==(ok&&wanted));
        bool retry=!ok; ok=true;
        jacceMotionEnabled(wanted);
        assert(writes==int(retry) && imuReady==wanted && imuRailKnown);
        assert(imuWakeReady==(wanted && (flags&16)));
        jacceMotionEnabled(!wanted);
        assert(rail!=wanted && imuReady!=wanted);
        jacceMotionEnabled(true);
        ok=false; t=UINT32_MAX-400;
        jacceMotionEnabled(false);
        assert(!imuReady && !imuRailKnown && !imuWakeReady);
        int prev=writes; ok=true; t+=999;
        jacceMotionEnabled(false);
        assert(prev==writes);
        ++t; jacceMotionEnabled(i&1);
        assert(writes==prev+1 && imuRailKnown && imuReady==bool(i&1));
        jacceMotionEnabled(false);
        began=false; jacceMotionEnabled(true);
        assert(!rail && !imuReady);
        began=true; t+=10000; jacceMotionEnabled(true);
        assert(imuReady && rail);
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "boot"
    subprocess.run(["g++", "-std=c++17", "-Wall", "-Werror", "-no-pie",
                    "-fsanitize=address,undefined", "-I", str(src), "-x", "c++",
                    "-", "-o", str(exe)], text=True, input=cpp, check=True)
    subprocess.run([exe], check=True)
print("MAX boot rails PASS (512 boot cases, all 65536 pin combinations with and without ACK, no diagnostic writes)")
