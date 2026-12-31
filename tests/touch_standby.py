"""Exercise the MAX touch polling and standby callbacks with a deterministic bus."""
from pathlib import Path
import tempfile, subprocess
src=Path(__file__).resolve().parents[1]/'src'
source=(src/'boards/tdeckmax/main.cpp').read_text(encoding="utf-8")
a=source.index('void jacceTouchStandby(bool enabled) {')
callback=source[a:source.index('\n}',a)+2]
b=source.index('void pollTouch() {')
poll=source[b:source.index('\n}',b)+2]
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)/'scan.cpp'
    p.write_text(r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <deque>
#include "boards/tdeckmax/hal/Touch.h"
#include "ui/TouchKeyFilter.h"
#include "ui/PointerQueue.h"
uint32_t clockMs=100;
uint32_t millis(){return clockMs;}
bool touchMasked=false;
jacce::hal::TouchReport lastTouch;
jacce::ui::PointerQueue pointerQueue;
unsigned busy=0,clicks=0;
void uiBusy(){++busy;}
void touchClick(){++clicks;}
struct {void printf(const char*,...) {}} Serial;
struct {void touch(uint8_t){}} input;
namespace jacce::ui::shell {
    bool consume=false,ignore=false,paused=false;
    bool keysPaused(){return paused;}
    unsigned inputs=0,samples=0;
    void activity(){}
    void userInput(){++inputs;}
    bool ownerUnlocked(){return false;}
    bool pointerSample(int,int,bool,bool* skipped=nullptr){
        if(skipped)*skipped=ignore;
        ++samples;
        return consume||ignore;
    }
}
struct {
    bool online=true, ack=true, physical=false;
    int attempts=0;
    std::deque<jacce::hal::TouchReport> reports;
    bool poll(jacce::hal::TouchReport& out){
        if(reports.empty())return false;
        out=reports.front();reports.pop_front();
        return true;
    }
    bool ready()const{return online;}
    bool lowPowerScan(bool reduced){
        ++attempts;
        physical=reduced; // a lost ACK does not prove that the device ignored the request
        return ack;
    }
} touch;
'''+callback+'\n'+poll+r'''
int main(){
    auto call=[](bool mode){jacceTouchStandby(mode);};
    call(false);
    assert(!touch.attempts);
    touch.ack=false;call(true);
    assert(touch.physical && touch.attempts==1);
    touch.ack=true;call(false);
    assert(!touch.physical && touch.attempts==2);
    call(false);assert(touch.attempts==2);
    call(true);
    touch.ack=false;call(false);
    touch.ack=true;call(true);
    assert(touch.physical && touch.attempts==5);
    touchMasked=true;call(false);
    assert(touch.physical && touch.attempts==5);
    touchMasked=false;
    lastTouch.down=false;touch.online=false;call(false);
    assert(touch.attempts==5);
    touch.online=true;call(false);assert(touch.attempts==6);
    touch.ack=false;
    clockMs=0;call(true);call(true);
    assert(touch.attempts==7);
    clockMs=999;call(true);assert(touch.attempts==7);
    for(clockMs=1000;clockMs<60000;clockMs+=5)call(true);
    printf("standby attempts with persistent fault in 60 simulated seconds: %d\n",touch.attempts-6);
    assert(touch.attempts-6==11);
    touch.ack=true;call(false);assert(!touch.physical);
    clockMs=UINT32_MAX-499;touch.ack=false;call(true);
    const int base=touch.attempts;
    clockMs=499;call(true);assert(touch.attempts==base);
    clockMs=500;touch.ack=true;call(true);assert(touch.attempts==base+1);
    for(int i=0;i<60;++i){clockMs+=1000;call(true);}
    assert(touch.attempts==base+1);
    touch.ack=false;
    for(int i=0;i<6;++i){clockMs+=1000;call(false);}
    assert(touch.attempts==base+7);
    touch.ack=true;clockMs+=1000;call(false);
    assert(touch.attempts==base+8 && !touch.physical);

    // On the locked screen, standby can be requested on every UI tick
    // until LVGL processes the first down. One IRQ can cover the whole drag.
    call(true);
    const int asleep=touch.attempts;
    assert(touch.physical);
    touchMasked=true;
    pollTouch();call(false);
    assert(touch.physical && touch.attempts==asleep);
    auto sample=[](bool down,uint16_t x){
        jacce::hal::TouchReport r;
        r.down=down;r.x=x;r.y=290;
        touch.reports.push_back(r);
        pollTouch();
    };
    sample(true,30);
    assert(lastTouch.down && !touch.physical && touch.attempts==asleep+1);
    for(unsigned x=31;x<=220;++x){
        clockMs+=5;
        sample(true,x);call(true);
        assert(!touch.physical && touch.attempts==asleep+1);
    }
    sample(false,220);call(true);
    assert(!lastTouch.down && !touch.physical);
    touchMasked=false;call(true);
    assert(touch.physical && touch.attempts==asleep+2);

    // A missing active-mode ACK must not restart a slow power transition
    // for every poll. Retry normal mode at the established cadence.
    touchMasked=true;touch.ack=false;sample(true,30);
    const int lost=touch.attempts;
    assert(lost==asleep+3);
    for(int i=1;i<200;++i){clockMs+=5;sample(true,31);call(true);}
    assert(touch.attempts==lost);
    touch.ack=true;clockMs+=5;call(true);
    assert(touch.attempts==lost+1 && !touch.physical);
    sample(false,31);touchMasked=false;call(true);
    assert(touch.physical && touch.attempts==lost+2);

    // The raw unlock recognizer owns the complete swipe. A second LVGL
    // press or a stream of forced redraws would lag behind the real finger.
    namespace shell=jacce::ui::shell;
    pointerQueue={};
    shell::consume=true;
    bool more=false;
    const auto empty=[]{
        bool more=false;
        const auto point=pointerQueue.read(more);
        assert(!more && point==jacce::ui::PointerSample{});
    };
    shell::paused=shell::ignore=true;
    const unsigned startBusy=busy,startClicks=clicks,startInputs=shell::inputs;
    const int standby=touch.attempts;
    sample(true,150);
    for(unsigned x=0;x<240;++x){sample(true,x);call(true);}
    sample(false,200);
    for(unsigned id=0;id<3;++id)for(bool pressed:{true,false}){
        jacce::hal::TouchReport r;
        r.key=true;r.key_id=id;r.key_down=pressed;
        touch.reports.push_back(r);pollTouch();
    }
    sample(true,175);
    clockMs+=jacce::ui::TouchKeyFilter::kSilenceMs+1;
    pollTouch();
    assert(!lastTouch.down && touch.physical && touch.attempts==standby);
    assert(busy==startBusy && clicks==startClicks && shell::inputs==startInputs);
    empty();
    shell::ignore=false;
    for (bool timedOut:{false,true}) {
        const unsigned before=shell::inputs;
        const unsigned samples=shell::samples;
        touchMasked=true;
        sample(true,30);
        assert(shell::inputs==before+1 && !touch.physical);
        empty();
        for(unsigned x=31;x<=220;++x){
            clockMs+=5;
            sample(true,x);call(true);
            assert(shell::inputs==before+1 && !touch.physical);
            empty();
        }
        if (timedOut) {
            clockMs+=jacce::ui::TouchKeyFilter::kSilenceMs+1;
            pollTouch();
        } else sample(false,220);
        assert(!lastTouch.down && shell::samples==samples+192);
        empty();
        touchMasked=false;call(true);
        assert(touch.physical);
    }

    // Normal LVGL pointer gestures still receive the original path.
    assert(clicks==startClicks+2);
    shell::paused=false;
    shell::consume=false;
    const unsigned before=shell::inputs;
    sample(true,35);sample(true,95);sample(false,95);
    auto point=pointerQueue.read(more);
    assert(more && point.down && point.x==35);
    point=pointerQueue.read(more);
    assert(more && point.down && point.x==95);
    point=pointerQueue.read(more);
    assert(!more && !point.down && shell::inputs>=before+2);
    puts("PASS first down, raw unlock isolation, LVGL forwarding, IRQ rearm, lost ACK, retry limits, zero and wrap");
}
''')
    exe=p.with_suffix('')
    subprocess.run(['g++','-std=c++17','-Wall','-Werror','-fsanitize=address,undefined','-no-pie','-I',str(src),str(p),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,timeout=10)
