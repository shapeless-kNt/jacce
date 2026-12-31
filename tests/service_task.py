"""Run the MAX mesh wait selection and ServiceRunner loop against a virtual clock."""
from pathlib import Path
import tempfile, subprocess
src=Path(__file__).resolve().parents[1]/'src'
runner=(src/'core/runtime/ServiceRunner.cpp').read_text()
body=runner[runner.index('namespace {'):runner.index('#endif',runner.index('void ServiceRunner::task'))]
mesh=(src/'boards/tdeckmax/app/Mesh.cpp').read_text()
start=mesh.index('        const auto& st = deviceService.ownerStatus();',mesh.index('void networkPoll()'))
location=mesh[mesh.index('        in.location_enabled ='):mesh.index('        in.network_syncs =')]
select=mesh[start:mesh.index(';',mesh.index('handheld::serviceQuietMs(',start))+1]
beat=mesh[mesh.index('    static uint32_t lastBeat'):mesh.index('    handheld::servicePaceNet(')]
notify=mesh[mesh.index('void setEnergyPolicy('):mesh.index('uint32_t rrcCostMs(')]
notify+=mesh[mesh.index('void setUplink('):mesh.index('bool hubConnected(')]
code=r"""
#include <algorithm>
#include <cassert>
#include <cstdio>
#include "power/EnergyPolicy.h"
#include "power/GnssPolicy.h"
#include "power/WakeStats.h"
#include "core/runtime/ServiceWake.h"
using namespace jacce::power;
using SemaphoreHandle_t=bool*;
using TickType_t=uint32_t;
using BaseType_t=int;
using portMUX_TYPE=int;
constexpr int portMUX_INITIALIZER_UNLOCKED=0,pdFALSE=0,pdTRUE=1;
#define IRAM_ATTR
void enter(int* p){assert(!*p);++*p;}
void leave(int* p){assert(*p==1);--*p;}
#define portENTER_CRITICAL enter
#define portEXIT_CRITICAL leave
#define portENTER_CRITICAL_ISR enter
#define portEXIT_CRITICAL_ISR leave
namespace net{enum class Uplink {None,Lte};}
enum Scenario {IDLE,ISR,MAIL,LIFE,BEFORE,NO_SEM,NO_LINK,ACTIVE};
Scenario scenario;
struct Done{};
bool token;
uint32_t t,pass,yields,origin;
bool boot=false,extended=false,cadence=false;
unsigned profile=0,work=0;
bool standby=false;
uint32_t millis(){return t;}
int64_t esp_timer_get_time(){return int64_t(t)*1000;}
uint32_t xTaskGetTickCount(){return t;}
uint32_t pdMS_TO_TICKS(uint32_t n){return n;}
void portYIELD_FROM_ISR(){++yields;}
bool* xSemaphoreCreateBinary(){return scenario==NO_SEM?nullptr:&token;}
void xSemaphoreGive(bool* p){assert(p);*p=true;}
void xSemaphoreGiveFromISR(bool* p,int* higher){xSemaphoreGive(p);*higher=pdTRUE;}
void vTaskDelay(uint32_t n){assert(scenario==NO_SEM&&n==(boot?1u:100u));t+=n;}
int xSemaphoreTake(bool* p,uint32_t n){
 assert(p);
 if(boot && scenario==ISR && pass==1){
  assert(n==10);t+=3;handheld::serviceWakeFromIsr();
 } else if(scenario==ISR && pass==1){assert(n==(extended?(origin?996u:1996u):1000u));t+=17;handheld::serviceWakeFromIsr();}
 if(scenario==BEFORE && pass==1)assert(*p);
 if(*p){*p=false;return pdTRUE;}
 t+=n;return pdFALSE;
}
struct FakeLora {bool up;bool isOnline(){return up;}};
namespace handheld {
enum class ServiceState {Running,Stopped};
namespace rrc {enum class Phase {Disconnected,Online};}
}
struct Status {
 handheld::ServiceState state=handheld::ServiceState::Running;
 bool ready=true,links=false,resources=false,queued=false,scanRunning=false;
 bool maintenancePending=false,maintenanceFailedPending=false,lora=false,wifi=false,ap=false,tcpUp=false;
 struct {bool busy=false;} propagation;
 struct {handheld::rrc::Phase phase=handheld::rrc::Phase::Disconnected;} rrc;
} status;
struct {
 bool rrcAllowsOfflineWait(unsigned ms) const {
  assert(ms==2000 || ms==1000);
  return status.rrc.phase==handheld::rrc::Phase::Disconnected;
 }
} protocolRuntime;
std::atomic<bool> gnssAllowed{false};
struct Service {bool pending;bool settingsApplyPending(){return pending;}const Status& ownerStatus(){return status;}};
struct Rail {bool off;bool confirmedOff(){return off;}};
struct Gps {
 uint32_t rate;
 bool baudDetected() const {return rate!=0;}
 uint32_t baudRate() const {return rate;}
};
void schedule(EnergyPolicy policy,unsigned mask,uint16_t why,uint32_t rate=0,bool fullGpsSlice=false){
 Gps gps{rate};
 GnssPolicy gnssPolicy;
 GnssInputs in;
 in.location_enabled=mask&256;
 in.conserve=policy.standby;
 gnssPolicy.step(in,0);
 bool allowed=mask&1,switchingUplink=mask&2;
 FakeLora loraIface{bool(mask&4)};
 Service deviceService{bool(mask&8)};
 Rail gnssRail{!(mask&16)};
 std::atomic<bool> hubUp{bool(mask&32)},netPending{bool(mask&64)},fallLocationWanted{bool(mask&128)},navWanted{bool(mask&256)};
 auto wanted=mask&512?net::Uplink::Lte:net::Uplink::None;
 auto appliedUplink=why&4?net::Uplink::Lte:net::Uplink::None;
 std::atomic<bool> hubSet{bool((why&4) && !(mask&1024))},addressChanged{bool(mask&2048)};
"""+select+r"""
}
void checkLocation(){
 struct {bool gpsLocationEnabled=true;} us;
 std::atomic<bool> navWanted{false};
 bool fallSampling=false;
 GnssPolicy gps;
 GnssInputs in;
 in.time_enabled=false;
 auto update=[&](uint32_t now,bool allowed=true){
"""+location+r"""
  return gps.step(in,now,allowed);
 };
 assert(update(0) && gps.why()==GnssPolicy::Why::Location);
 in.conserve=true;
 assert(!update(1) && us.gpsLocationEnabled);
 gps.hold(2,200);
 assert(update(2) && gps.why()==GnssPolicy::Why::Hold);
 assert(!update(202));
 for(bool saved:{false,true}){
  us.gpsLocationEnabled=saved;
  for(bool nav:{false,true})for(bool fall:{false,true}){
   navWanted=nav;fallSampling=fall;
   assert(update(203)==(nav||fall));
   assert(!update(204,false));
   assert(us.gpsLocationEnabled==saved);
  }
 }
 navWanted=false;fallSampling=false;
 in.time_enabled=true;
 assert(update(205) && gps.why()==GnssPolicy::Why::Sync);
 in.clock_synced=true;
 assert(!update(206));
 in.conserve=false;
 assert(update(207) && gps.why()==GnssPolicy::Why::Location);
}
namespace handheld{
struct TestService {
 void bindOwner(){}
 const auto& mailbox(){return *this;}
 bool normalWorkPending()const{return scenario==MAIL;}
 bool lifecyclePending()const{return scenario==LIFE;}
 void tick(){
  if(boot){
   if(scenario==IDLE){
    if(t-origin>=10000){
     assert(pass==(10000u+std::max(10u,work+1)-1)/std::max(10u,work+1));
     throw Done{};
    }
   } else if(pass){
    const unsigned expected[]={10,3,1,1,0,1,10,1};
    assert(t-origin==expected[scenario]);
    assert(yields==unsigned(scenario==ISR));
    throw Done{};
   }
   ++pass;
   t+=work;
   schedule({EnergyProfile(profile),standby},scenario==NO_LINK?1:0,scenario==ACTIVE?1:0);
   if(scenario==BEFORE)serviceWake();
   return;
  }
  if(cadence){
   if(!pass)t=origin+10000;
   else if(t-origin>=3610000){
    assert(pass>=1800 && pass<=1804);
    printf("offline hour profile %u origin %u: %u mesh passes\n",profile,origin,pass);
    throw Done{};
   }
   ++pass;
   t+=4;
   schedule({EnergyProfile(profile),true},0,0);
   return;
  }
  if(extended){
   if(!pass){
    t=origin+10004;
    ++pass;
    schedule({EnergyProfile(profile),true},0,0);
    if(scenario==BEFORE)serviceWake();
    return;
   }
   const unsigned expected[]={origin?996u:1996u,17,1,1,0,100};
   assert(t-origin-10004==expected[scenario]);
   assert(yields==unsigned(scenario==ISR));
   throw Done{};
  }
  if(!pass)t+=10000;
  else if(pass==1) {
   const unsigned expected[]={1000,17,1,1,0,100,500,10};
   assert(t-10000==expected[scenario]);
   assert(yields==unsigned(scenario==ISR));
   throw Done{};
  }
  ++pass;
  schedule({EnergyProfile::Performance,true},scenario==NO_LINK?1:0,scenario==ACTIVE?1:0);
  if(scenario==BEFORE)serviceWake();
 }
};
struct ServiceRunner {TestService _service;static void task(void*);};
"""+body+r"""
namespace wake_test {
namespace power=jacce::power;
std::atomic<uint8_t> idleProfile{UINT8_MAX};
std::atomic<bool> loraAllowed{false},addressChanged{false};
std::atomic<net::Uplink> requestedUplink{net::Uplink::None};
"""+notify+r"""
void check(){
 using namespace handheld;
 serviceWakeSem=&token;
 for(unsigned p=0;p<3;++p){
  auto checkEdge=[](auto change){
   assert(!token);
   change();
   assert(token);
   token=false;
   change();
   assert(!token);
  };
  checkEdge([&]{setEnergyPolicy({EnergyProfile(p),true});});
  checkEdge([]{setRadioAvailability(true,false);});
  checkEdge([]{setRadioAvailability(true,true);});
  checkEdge([]{setRadioAvailability(false,false);});
  checkEdge([]{setUplink(net::Uplink::Lte,false);});
  setUplink(net::Uplink::Lte,true);
  assert(token && addressChanged.exchange(false));token=false;
  checkEdge([]{setUplink(net::Uplink::None,false);});
  checkEdge([&]{setEnergyPolicy({EnergyProfile(p),false});});
 }
 serviceWakeSem=nullptr;
 puts("3 profiles: lock/unlock, LoRa, GNSS, uplink and address wake, unchanged states quiet");
}
}
namespace beat_test {
unsigned scans, heaps, reports, stats;
EnergyPolicy currentEnergy(){return {EnergyProfile(profile),standby};}
struct {unsigned stackFree;auto& ownerStatus(){return *this;}} deviceService;
unsigned uxTaskGetStackHighWaterMark(void*){++scans;return 9000;}
struct {unsigned getFreeHeap(){return ++heaps;} unsigned getFreePsram(){return ++heaps;}} ESP;
struct Backend{
 unsigned pathCount(){return ++stats;}
 unsigned linkCount(){return ++stats;}
 unsigned lxmfQueuedCount(){return ++stats;}
} fake, *backend=&fake;
struct {bool isOnline(){return false;}} loraIface;
struct {void printf(const char*,...){++reports;}} Serial;
void run(){
"""+beat+r"""
}
void check(){
 for(profile=0;profile<3;++profile){
  scans=heaps=reports=stats=0;
  standby=true;
  for(unsigned i=0;i<300;++i){t+=1000;run();}
  assert(!scans && !heaps && !stats && !reports);
  standby=false;
  run();
  assert(reports==1 && deviceService.stackFree==9000);
  t+=59999;run();assert(reports==1);
  ++t;run();
  assert(reports==2 && scans==2 && heaps==4 && stats==6);
 }
 t=UINT32_MAX-4000;run();
 const auto count=reports;
 t+=59999;run();assert(reports==count);
 ++t;run();assert(reports==count+1);
 puts("mesh serial diagnostics: 3 profiles, standby, resume, interval, rollover OK");
}
}
int main(){
 wake_test::check();
 beat_test::check();
 checkLocation();
 auto wait=[](unsigned profile=2,unsigned mask=0,unsigned why=0){
  schedule({EnergyProfile(profile),true},mask,why);
  return handheld::servicePace().quiet_ms;
 };
 for(unsigned p=0;p<3;++p){
  auto qualify=[&]{
   assert(wait(p)==1000 && wait(p)==1000 && wait(p)==2000);
  };
  for(auto* flag:{&status.links,&status.resources,&status.queued,&status.scanRunning,
      &status.maintenancePending,&status.maintenanceFailedPending,&status.lora,
      &status.wifi,&status.ap,&status.tcpUp,&status.propagation.busy}){
     qualify(); *flag=true; assert(wait(p)==1000); *flag=false;
  }
  qualify();status.ready=false;assert(wait(p)==1000);status.ready=true;
  qualify();status.state=handheld::ServiceState::Stopped;assert(wait(p)==1000);
  status.state=handheld::ServiceState::Running;
  qualify();status.rrc.phase=handheld::rrc::Phase::Online;assert(wait(p)==1000);
  status.rrc.phase=handheld::rrc::Phase::Disconnected;
  qualify();gnssAllowed=true;assert(wait(p)==1000);gnssAllowed=false;
  for(unsigned bit=1;bit<1024;bit*=2){qualify();assert(wait(p,bit)==(p==2?1000:500));}
  for(unsigned bit=1;bit<1024;bit*=2){qualify();assert(wait(p,0,bit)<2000);}
  qualify();
  schedule({EnergyProfile(p),false},0,0);
  assert(handheld::servicePace().quiet_ms==100);
 }
 puts("offline: 3 profiles, 3 quiet passes, blockers and unlock reset the extended wait");
 for(unsigned p=0;p<3;++p){
  const unsigned noHub=512|1024, slow=p==2?1000:500, fast=p==2?80:p==1?40:20;
  assert(wait(p,noHub,4)==slow);
  status.lora=true;
  assert(wait(p,noHub,4)==slow && wait(p,noHub,6)==10);
  status.lora=false;
  for(unsigned bit:{2u,8u,32u,64u,2048u})assert(wait(p,noHub|bit,4)==fast);
  assert(wait(p,1024,4)==fast && wait(p,512,4)==fast);
  for(auto* flag:{&status.links,&status.resources,&status.queued,&status.scanRunning,
     &status.maintenancePending,&status.maintenanceFailedPending,&status.tcpUp,&status.propagation.busy}){
    *flag=true;assert(wait(p,noHub,4)==fast);*flag=false;
  }
  status.rrc.phase=handheld::rrc::Phase::Online;assert(wait(p,noHub,4)==fast);
  status.rrc.phase=handheld::rrc::Phase::Disconnected;
  schedule({EnergyProfile(p),true},noHub,5,9600);
  assert(handheld::servicePace().quiet_ms==50);
  schedule({EnergyProfile(p),true},noHub|256,5,9600);
  assert(handheld::servicePace().quiet_ms==10);
  schedule({EnergyProfile(p),false},noHub,4);
  assert(handheld::servicePace().quiet_ms==10);
 }
 puts("mesh idle: route without hub, live reconfiguration, active traffic, GNSS and navigation OK");

 using namespace handheld;
 boot=true;
 for(profile=0;profile<3;++profile){
  for(int mode=0;mode<2;++mode){
   standby=mode;
   for(int i=0;i<=ACTIVE;++i){
    scenario=Scenario(i);pass=yields=0;token=false;
    origin=t=mode?UINT32_MAX-4000:0;
    ServiceRunner service;
    try {ServiceRunner::task(&service);} catch(Done&){}
    assert(wakeLock==0 && pass==(scenario==IDLE?1000u:1u));
   }
  }
 }
 scenario=IDLE;
 for(unsigned ms : {1u,4u,9u,10u,13u}){
  profile=2;work=ms;origin=t=pass=yields=0;token=false;
  ServiceRunner service;
  try {ServiceRunner::task(&service);} catch(Done&){}
  assert(wakeLock==0);
  printf("boot work %u ms, %u passes until %u ms\n",work,pass,t);
 }
 work=0;
 puts("boot: 3 profiles x 2 modes x 8 scenarios, 1000 idle passes in 10 s, ISR at 3 ms, rollover OK");
 boot=false;
 for(unsigned p=0;p<3;++p){
  for(unsigned mask=0;mask<1024;++mask){
   schedule({EnergyProfile(p),false},mask,0);
   assert(servicePace().quiet_ms==100);
   schedule({EnergyProfile(p),true},mask,4);
   assert(servicePace().quiet_ms==(p==2?80u:p==1?40u:20u));
   schedule({EnergyProfile(p),true},mask,0);
   assert(servicePace().quiet_ms==(!mask||p==2?1000:500));
   for(unsigned baud:{0u,9600u,38400u,115200u}){
     const bool idle=!(mask&(2|8|64|128|256));
     const unsigned expected=idle && baud==9600 ? 50 : idle && baud==38400 ? 20 : 10;
     schedule({EnergyProfile(p),true},mask,1,baud);
     assert(servicePace().quiet_ms==expected);
     schedule({EnergyProfile(p),false},mask,1,baud);
     assert(servicePace().quiet_ms==10);
     schedule({EnergyProfile(p),true},mask,5,baud);
     assert(servicePace().quiet_ms==10);
     schedule({EnergyProfile(p),true},mask,1,baud,true);
     assert(servicePace().quiet_ms==1);
   }
  }
 }
 puts("3 profiles x 1024 combinations x (3 modes + 4 GNSS rates x 4 states) OK");
 cadence=true;scenario=IDLE;
 for(profile=0;profile<3;++profile){
  for(unsigned phase:{0u,1000u,UINT32_MAX-900123u}){
   pass=yields=0;token=false;t=origin=phase;
   schedule({EnergyProfile(profile),false},0,0);
   ServiceRunner service;
   try {ServiceRunner::task(&service);} catch(Done&){}
   assert(wakeLock==0);
  }
 }
 cadence=false;
 extended=true;
 for(profile=0;profile<3;++profile) for(unsigned phase:{0u,1000u}){
  for(int i=0;i<=NO_SEM;++i){
   scenario=Scenario(i);pass=yields=0;token=false;t=origin=phase;
   schedule({EnergyProfile(profile),false},0,0);
   schedule({EnergyProfile(profile),true},0,0);
   schedule({EnergyProfile(profile),true},0,0);
   ServiceRunner service;
   try {ServiceRunner::task(&service);} catch(Done&){}
   assert(wakeLock==0 && pass==1);
  }
 }
 extended=false;
 schedule({EnergyProfile::Performance,false},0,0);
 puts("extended mesh wait: even and odd seconds, ISR, mailbox, lifecycle, preposted and missing semaphore OK");
 for(int i=0;i<=ACTIVE;++i){
  scenario=Scenario(i);pass=t=yields=0;token=false;
  ServiceRunner service;
  try {ServiceRunner::task(&service);} catch(Done&){}
  assert(wakeLock==0 && pass==1);
  printf("scenario %d, delay %u ms, OK\n",i,t-10000);
 }
}
"""
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'service.cpp'
 p.write_text(code)
 exe=p.with_suffix('')
 subprocess.run(['g++','-std=c++17','-I'+str(src),'-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True,timeout=10)
