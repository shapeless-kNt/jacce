"""Exercise the actual wait branches and MAX PM lock transitions with a virtual clock."""
from pathlib import Path
import tempfile, subprocess

src=Path(__file__).resolve().parents[1]/'src'
app=src/'boards/tdeckmax/app'
def part(file,start,end):
    s=(app/file).read_text()
    a=s.index(start)
    return s[a:s.index(end,a)]
code=r'''
#include <cassert>
#include <atomic>
#include <mutex>
#include <string>
#include "power/HoldTimes.h"
#include "power/EnergyPolicy.h"
namespace pm {
using Hold=jacce::power::SleepHold;
constexpr int kCount=int(Hold::Count);
int token,*awakeLock=&token;
unsigned now,delayCount,requested;
uint16_t physical,expected;
std::mutex holdMutex;
jacce::power::HoldClock holdClock;
std::atomic<uint16_t> held{},seen{};
unsigned millis(){return now;}
void esp_pm_lock_acquire(int* p){assert(p==awakeLock && !physical);physical=1;}
void esp_pm_lock_release(int* p){assert(p==awakeLock && physical);physical=0;}
unsigned pdMS_TO_TICKS(unsigned v){return v;}
void vTaskDelay(unsigned ms){
    assert(bool(physical)==bool(expected) && held==expected && ms==requested);
    now+=ms;++delayCount;
}
'''+part('PowerManager.cpp','void hold(Hold why','power::HoldTimes holdTimes()')+r'''
}
using namespace pm;
'''+part('IrcWorker.cpp','pm::Hold power(unsigned id)','std::vector<Event> incoming;')+r'''
struct Socket {bool open;bool connected(){return open;}};
void ircWait(unsigned id,unsigned mask){
    struct {unsigned network;bool tls;} c{id,true};
    struct {Socket file,download;} direct{{bool(mask&1)},{bool(mask&2)}};
    struct {bool ready;} s{!(mask&4)};
    struct {bool processing;} link{bool(mask&8)};
    struct {int fd;} reverse{mask&16?1:-1};
    auto retry=[](int,bool){return true;};
    int n=-1;
    do{
'''+part('IrcWorker.cpp','        if(retry(n,c.tls)) {','        if(n<=0) break;')+r'''
    }while(false);
}
void sshWait(bool received,bool sent,bool error){
    std::string pending=sent?"x":"";
    auto pause=[](){vTaskDelay(30);};
    do{
'''+part('SshWorker.cpp','  if(error)break;\n  if(received','\n }\n if(!cancel)')+r'''
    }while(false);
}
int main(){
    now=UINT32_MAX-33;
    for(int i=0;i<kCount;i++)hold(Hold(i),true);
    constexpr uint16_t full=(1u<<kCount)-1;
    assert(held==full && physical);
    for(unsigned id=0;id<2;id++)for(unsigned mask=0;mask<32;mask++){
        expected=mask?full:full^(1u<<unsigned(power(id)));
        requested=(mask&3)?1:50;
        auto before=delayCount;
        ircWait(id,mask);
        assert(delayCount==before+1 && physical && held==full);
    }
    for(unsigned m=0;m<8;m++){
        expected=m?full:full^(1u<<unsigned(Hold::Ssh));requested=30;
        auto before=delayCount;
        sshWait(m&1,m&2,m&4);
        assert(delayCount==before+!(m&4) && physical && held==full);
    }
    for (unsigned profile=0;profile<3;++profile) for(bool locked:{true,false}) {
        const jacce::power::EnergyPolicy policy{jacce::model::EnergyProfile(profile),locked};
        setReceiveInterval(policy.idleReceiveMs());
        const unsigned rest=locked && profile ? (profile==2?250u:125u):0u;
        expected=full^(1u<<unsigned(Hold::Ssh));
        requested=rest?rest:30u;sshWait(false,false,false);
        expected=full^(1u<<unsigned(Hold::Irc));
        requested=rest?rest:50u;ircWait(0,0);
        requested=100;networkWait(Hold::Irc,100);
        expected=full;requested=1;ircWait(0,1);
        requested=30;sshWait(true,false,false);
    }
    for(int i=0;i<kCount;i++)hold(Hold(i),false);
    auto start=holdClock.snapshot(now);
    for(auto h:{Hold::Irc,Hold::Irc2,Hold::Ssh}){
        hold(h,true);expected=0;
        for(unsigned ms:{30u,50u,100u}){
            requested=ms;
            for(unsigned n=0;n<100;n++)networkWait(h,ms);
        }
        hold(h,false);
    }
    auto end=holdClock.snapshot(now);
    for(int i=0;i<=kCount;i++)assert(start.ms[i]==end.ms[i]);
    assert(!physical && !held);
    puts("PASS 64 IRC paths, 8 SSH paths, independent holds, wrap and 900 idle waits");
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'wait.cpp'
    p.write_text(code)
    exe=p.with_suffix('')
    subprocess.run(['g++','-std=c++17','-I'+str(src),'-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,timeout=10)
