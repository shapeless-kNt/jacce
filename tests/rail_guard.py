"""Exercise the MAX rail monitor and the actual modem guard on a virtual clock."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src'
s=(src/'boards/tdeckmax/app/Telephony.cpp').read_text()
a=s.index('    uint32_t railWaitMs() const')
b=s.index('    static uint32_t modemLevels',a)
c=s.index('        const bool idleGuard =')
d=s.rindex('\n',c,s.index('power::deadlines.arm(power::DuePhone',c))
e=s.index('        idleChecks = idleGuard')
f=s.index('\n',e)
code=r"""
#include <cassert>
#include <cstdio>
#include <algorithm>
#include "power/WakeStats.h"
namespace power=jacce::power;
using namespace jacce::power;
enum class Rail{Ready,Unknown,RestoreFailed,Enabled,Released,Reconfigured};
uint32_t t,checks,io;
uint32_t millis(){return t;}
uint32_t pdMS_TO_TICKS(uint32_t n){return n;}
namespace datalink{bool closing(){return false;}}
std::atomic<bool> senseFault{false};
struct {bool name=false,fresh=false;uint32_t sampled=0;void sample(Rail){sampled=t;fresh=false;}} txWindow;
struct Board {
    bool rail_=true,pulsing_=false;
    Rail lastRail_=Rail::Ready;
    uint32_t lastCheck_=0;
    bool audioRetryPending()const{return false;}
    void checkPhonePower(){++checks;t+=io;lastCheck_=t;}
"""+s[a:b]+r"""
};
uint32_t guard(Board& board,bool asleep,bool quiet,bool railOn,uint32_t ticks,bool quietPpp=false){
        const auto tick=t;
"""+s[c:d]+r"""
        return ticks;
}
struct Result{unsigned passes=0,solo=0,reads=0;};
Result simulate(bool share, uint32_t start, unsigned jitter, unsigned burst=0){
 Board b;
 b.lastCheck_=t=start;
 checks=0;
 uint32_t uartAt=burst/2;
 unsigned idleChecks=0;
 Result r;
 for(unsigned i=0;t-start<120000;++i){
  auto dt=guard(b,true,true,true,1000);
  assert(dt && dt<=1000 && dt<=b.railWaitMs());
  bool notified=burst && t-start+dt>=uartAt;
  if(notified){
    assert(t-start<=uartAt);
    t=start+uartAt;
    uartAt+=burst;
  }else t+=dt;
  const uint32_t at=t;
  assert(at-b.lastCheck_<=3000);
  if(at-start>=120000)break;
  if(at-start>=10000){
    ++r.passes;
    if(at%1000)++r.solo;
  }
  t+=jitter?1+(start+13*i)%jitter:2;
  io=jitter?1+(start+17*i)%4:1;
  const bool timedOut=!notified,idleGuard=true;
"""+s[e:f]+r"""
  b.watchPower(share && idleChecks==3);
  t+=1;
  if(burst && t-start>=uartAt)uartAt+=burst;
 }
 r.reads=checks;return r;
}
int main(){
 setbuf(stdout,nullptr);
 Board b;
 io=0;
 for(auto state:{Rail::Ready,Rail::Unknown,Rail::RestoreFailed,Rail::Enabled,Rail::Released,Rail::Reconfigured}){
  b.lastRail_=state;
  unsigned limit=(state==Rail::Unknown||state==Rail::RestoreFailed)?250:3000;
  for(bool share:{false,true})for(unsigned age=0;age<=3100;++age){
    checks=0;b.lastCheck_=UINT32_MAX-55;t=b.lastCheck_+age;
    b.watchPower(share);
    assert(checks==unsigned(age+(share&&state==Rail::Ready?750:5)>=limit));
  }
 }
 b.lastRail_=Rail::Ready;checks=0;b.lastCheck_=0;
 t=2400;txWindow.name=true;txWindow.sampled=2300;b.watchPower(true);assert(!checks);
 txWindow.fresh=true;b.watchPower(true);assert(checks==1&&txWindow.sampled==t);
 txWindow.name=false;
 for(bool pulse:{true,false}){
  b.rail_=pulse;b.pulsing_=pulse;t+=4000;
  b.watchPower(true);assert(checks==1 && b.railWaitMs()==UINT32_MAX);
 }
 b={};t=1500;
 for(unsigned n=1;n<1000;++n)assert(guard(b,true,true,true,n)==n);
 assert(guard(b,false,true,true,1000)==1000);
 assert(guard(b,true,false,true,1000)==1000);
 b.lastRail_=Rail::Unknown;t=2150;b.lastCheck_=2100;
 assert(guard(b,true,true,true,1000)==200);
 b.lastRail_=Rail::RestoreFailed;
 assert(guard(b,true,true,true,1000)==200);
 assert(guard(b,false,false,true,1000,true)==200);
 assert(guard(b,false,false,true,1000,false)==1000);
 for(unsigned burst:{1237u,4500u,17035u,30000u,60000u,90000u}){
   unsigned p=0,q=0,x=0,y=0,i=0,j=0,worse=0;
   for(unsigned phase=0;phase<1000;phase++){
     auto a=simulate(false,phase,5,burst),z=simulate(true,phase,5,burst);
     p+=a.passes;q+=z.passes;x+=a.solo;y+=z.solo;i+=a.reads;j+=z.reads;
     worse+=z.passes>a.passes;
     assert(z.reads<=a.reads+1);
   }
   assert(!worse && q<=p && y<=x);
   if(burst==1237)assert(q==p && i==j);
   printf("UART %u: passes %u -> %u, off grid %u -> %u, reads %u -> %u, worse %u/1000\n",burst,p,q,x,y,i,j,worse);
 }
 for(unsigned jitter:{0u,5u,15u}){
  unsigned p=0,q=0,x=0,y=0,i=0,j=0,worse=0;
  for(unsigned phase=0;phase<1000;phase++){
    auto a=simulate(false,phase,jitter),z=simulate(true,phase,jitter);
    p+=a.passes;q+=z.passes;x+=a.solo;y+=z.solo;i+=a.reads;j+=z.reads;
    worse+=z.passes>a.passes;
    assert(z.reads<=a.reads+1);
  }
  printf("jitter %u: passes %u -> %u, off grid %u -> %u, reads %u -> %u, worse %u/1000\n",jitter,p,q,x,y,i,j,worse);
  assert(q<p && y<x && !worse);
  for(unsigned phase=0;phase<1000;++phase)simulate(true,UINT32_MAX-60000+phase,jitter);
 }
}
"""
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'rail.cpp'
 p.write_text(code)
 exe=p.with_suffix('')
 subprocess.run(['g++','-std=c++17','-I'+str(src),'-Wall','-Werror','-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True,timeout=10)
