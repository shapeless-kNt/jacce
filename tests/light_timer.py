"""Run the MAX light driver with a deterministic LEDC and GPIO backend."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src/boards/tdeckmax'
backend=(src/'app/FirmwareBackend.cpp').read_text()
a=backend.index('void FirmwareBackend::setLightingAwake(')
methods=backend[a:backend.index('\n}',backend.index('void FirmwareBackend::setFrontlight(',a))+2]
saving=next(line for line in backend.splitlines() if 'lights.set(lighting_awake_ ? s.frontlight' in line)
with tempfile.TemporaryDirectory() as root:
    d=Path(root)
    for name in ['driver/gpio.h','driver/ledc.h','app/PowerManager.h','config/BoardConfig.h']:
        h=d/name
        h.parent.mkdir(exist_ok=True)
        h.write_text('#pragma once\n')
    p=d/'lights.cpp'
    p.write_text(r"""
#include <cassert>
#include <cstdio>
#include <cstdint>
using gpio_num_t=int;
using ledc_channel_t=int;
constexpr int EPD_FRONTLIGHT_PWM=41,KB_BACKLIGHT_PWM=42,LEDC_LOW_SPEED_MODE=1,
 LEDC_TIMER_0=0,LEDC_CHANNEL_0=0,LEDC_CHANNEL_1=1,LEDC_TIMER_8_BIT=8,
 LEDC_USE_XTAL_CLK=10,GPIO_MODE_OUTPUT=1,ESP_OK=0;
struct gpio_config_t {uint64_t pin_bit_mask;int mode;};
struct ledc_channel_config_t {int gpio_num,speed_mode,channel,timer_sel,duty;};
struct ledc_timer_config_t {int speed_mode,timer_num,freq_hz,duty_resolution,clk_cfg;};
enum Op {GPIO,CONFIG,ROUTE,START,DUTY,UPDATE,STOP,PAUSE,NONE};
struct Hardware {
    unsigned ops=0,configs=0,stops=0;
    bool running=false,hold=false;
    int duty[2]{},buffer[2]{};
    Op fail=NONE;
    int result(Op op){++ops;if(fail!=op)return 0;fail=NONE;return -1;}
} hw;
namespace jacce::fw::pm {
enum class Hold {Light};
void hold(Hold,bool lit){if(!lit)assert(!hw.duty[0]&&!hw.duty[1]);hw.hold=lit;}
}
int gpio_set_level(int pin,int n){assert(pin==41||pin==42);assert(!n);return 0;}
int gpio_config(gpio_config_t* c){
 assert(c->mode==GPIO_MODE_OUTPUT);
 assert(c->pin_bit_mask==(1ULL<<41)||c->pin_bit_mask==(1ULL<<42));
 return hw.result(GPIO);
}
int ledc_timer_config(ledc_timer_config_t* c){
 assert(hw.hold && !hw.running && c->speed_mode==1 && !c->timer_num && c->freq_hz==5000);
 assert(c->duty_resolution==8 && c->clk_cfg==10);
 if(hw.result(CONFIG))return -1;
 ++hw.configs;hw.running=true;return 0;
}
int ledc_timer_pause(int,int){
 assert(hw.running && !hw.duty[0]&&!hw.duty[1]);
 if(hw.result(PAUSE))return -1;
 hw.running=false;return 0;
}
int ledc_timer_resume(int,int){
 assert(hw.hold && !hw.running);
 if(hw.result(START))return -1;
 hw.running=true;return 0;
}
int ledc_channel_config(ledc_channel_config_t* c){
 assert(hw.hold && hw.running && c->gpio_num==41+c->channel && !c->timer_sel);
 if(hw.result(ROUTE))return -1;
 hw.duty[c->channel]=c->duty;return 0;
}
int ledc_stop(int,int ch,int idle){
 assert(!idle && hw.running && hw.hold);
 if(hw.result(STOP))return -1;
 hw.duty[ch]=0;++hw.stops;return 0;
}
int ledc_set_duty(int,int ch,int duty){
 assert(hw.running && hw.hold);
 if(hw.result(DUTY))return -1;
 hw.buffer[ch]=duty;return 0;
}
int ledc_update_duty(int,int ch){
 if(hw.result(UPDATE))return -1;
 hw.duty[ch]=hw.buffer[ch];return 0;
}
#include "app/Lights.h"
using jacce::fw::Lights;
void check(int n){
 const int expected[]={0,40,120,255};
 assert(hw.duty[0]==expected[n&3] && hw.duty[1]==(n&4?128:0));
 assert(hw.hold==bool(n) && hw.running==bool(n));
}
namespace integration {
uint32_t t;
uint32_t millis(){return ++t;}
struct Settings {uint8_t frontlight;bool kbd_backlight;};
struct Model {Settings settings;};
Lights lights;
struct FirmwareBackend {
    bool lighting_awake_=false;
    Model* model_;
    void setLightingAwake(bool);
    void setFrontlight(uint8_t);
    void save(const Settings& s){
""" + saving + r"""
    }
};
""" + methods + r"""
void test(){
    Model model{};
    FirmwareBackend backend{false,&model};
    for(int n=0;n<8;++n){
        model.settings={uint8_t(n&3),bool(n&4)};
        backend.setLightingAwake(false);
        backend.save(model.settings);
        backend.setFrontlight(3);
        check(0);
        backend.setLightingAwake(true);
        check(n);
        backend.save(model.settings);
        check(n);
        backend.setLightingAwake(false);
        check(0);
    }
    assert(hw.configs==1);
    puts("PASS locked settings, brightness preview and restore across 8 light combinations");
}
}
int main(){
 integration::test();
 for(int a=0;a<8;++a)for(int b=0;b<8;++b){
    hw={};Lights lights;
    lights.set(0,false,0);check(0);assert(!hw.configs);
    lights.set(a,a&4,1);check(a);
    lights.set(b,b&4,2);check(b);
    unsigned ops=hw.ops;
    for(unsigned t=3;t<10003;++t){lights.service(t);lights.set(b,b&4,t);}
    assert(hw.ops==ops);
    lights.set(0,false,10003);check(0);
    assert(hw.configs==unsigned(a||b));
 }
 for(int op=GPIO;op<NONE;++op){
    hw={};Lights lights;
    if(op!=GPIO)lights.set(0,false,0);
    if(op>=START)lights.set(5,true,1);
    if(op==START)lights.set(0,false,2);
    hw.fail=Op(op);
    const int n=op==GPIO||op==STOP||op==PAUSE?0:6;
    const uint32_t t=UINT32_MAX-400;
    lights.set(n,n&4,t);
    assert(hw.fail==NONE);
    if(op==STOP)assert(hw.duty[0] && !hw.duty[1] && hw.hold && hw.running);
    const auto ops=hw.ops;
    for(unsigned j=0;j<1000;++j){lights.service(t+j);lights.set(n,n&4,t+j);}
    assert(hw.ops==ops);
    lights.service(t+1000);check(n);
    lights.set(0,false,t+1001);check(0);
 }
 hw={};Lights lights;
 lights.set(1,false,0);
 hw.fail=UPDATE;lights.set(3,false,1);
 lights.set(1,false,2);check(1);
 lights.set(0,false,3);check(0);
 puts("PASS 64 transitions, 640000 unchanged frames, 8 failures, reversal and rollover");
}
""")
    exe=d/'lights'
    subprocess.run(['g++','-std=c++17','-Wall','-Werror','-I'+root,'-I'+str(src),'-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
