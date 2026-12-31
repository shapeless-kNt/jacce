from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src'
s=(src/'boards/tdeckmax/main.cpp').read_text()
a=s.index('    uint32_t wait = busy ? 5 : 250;')
b=s.index('    // A FIFO interrupt',a)
shell=(src/'ui/Shell.cpp').read_text()
guard=shell[shell.index('bool sleepTickOptional()'):shell.index('bool quietMode()')]
timeout=s[s.index('        const auto period = pdMS_TO_TICKS(wait);'):s.index('        deadlines.arm(DueUi, tick, timeout);')]
runner=(src/'core/runtime/ServiceRunner.cpp').read_text()
mesh=runner[runner.index('        if (period == 2000 && sem)'):runner.index('        jacce::power::deadlines.arm')]
code=r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include "ui/Model.h"
#include "power/WakeStats.h"
#include "power/ModemPath.h"
bool uiWake=true,shutdownKind=false,imuMasked=false,hapticPlaying=false,imuReady=false;
bool touchWakeReady=true,bootWakeReady=true,touchMasked=false,bootMasked=false;
struct {bool paused=false,proven=false;}touchWakeGuard,imuWakeGuard;
bool imuWakeReady=true;
namespace jacce::hal::motion {
 uint32_t budget=0;
 uint32_t idleBudgetMs(uint32_t){return budget;}
}
uint16_t shared;
struct {bool ready=true,stopped=false;bool hasReader(){return ready;}bool parked(){return stopped;}
 void shareIdleTick(uint16_t value){shared=value;}}keyboard;
namespace jacce::fw::phone {
 bool ready=true;bool modemMaySleep(){return ready;}
 power::ModemPath path=power::ModemPath::Direct;
 bool directUiIdle(){return path==power::ModemPath::Direct && modemMaySleep();}
 bool confirmed=true;bool off(){return confirmed;}bool parkedUiIdle(){return false;}}
namespace jacce::fw::mesh {struct Fix {bool powered=false;} gps; Fix gnss(){return gps;}}
namespace jacce::fw::pm{
 uint16_t held=0;bool enabled=true;
 uint16_t holds(){return held;}bool lightSleep(){return enabled;}
}
namespace jacce::ui::shell{
 jacce::model::Model state;
 auto& model(){return state;}
 bool unlocked=false,quiet=true;
 bool ownerUnlocked(){return unlocked;}
 bool quietMode(){return quiet;}
 bool running(){return true;}
 struct Alerts{bool active=false;bool alertActive(){return active;}} alerts;
 Alerts& backend(){return alerts;}
}
namespace jacce::ui::shell {
enum class Screen { Sleep, Face };
struct UsbPrompt {enum Step {Idle, Pending} step=Idle;};
struct Entry {bool enabled=false;int snooze=0;};
struct AlarmBackend {
 struct {Entry entries[4];} alarmBook;
 int64_t time=1;int64_t now(){return time;}
 bool dirty=false;
 bool alarmSavePending(){return dirty;}
} alarm;
struct {bool locked=true,sleeping=true;Screen shown=Screen::Sleep;UsbPrompt usb;
 jacce::model::Model& m=state;AlarmBackend* be=&alarm;} s;
'''+guard+r'''
}
#define pdMS_TO_TICKS(ms) (ms)
void uiWakeFromTask(){}
struct {bool running=true;bool wakeWhenDone(void (*fn)()){assert(fn==uiWakeFromTask);return running;}}panel;
uint32_t waitFor(bool busy=false,uint32_t tick=0,uint8_t why=0){
 using namespace jacce::power;
 const uint32_t end=tick;
'''+s[a:b]+r'''
 if(tick){
'''+timeout+r'''
  return timeout;
 }
 return wait;
}
using namespace jacce::power;
using namespace jacce::ui::shell;
unsigned count(uint32_t start,unsigned period,unsigned key,unsigned settle,unsigned& frames){
 uint32_t due[3]={0,0,0},periods[3]={period,1000,key};
 unsigned wakes=0;
 for(unsigned n=0;;++n){
  unsigned at=std::min(due[0],std::min(due[1],due[2]));
  if(at>=settle+60000)break;
  if(at>=settle){++wakes;frames+=due[0]==at;}
  for(unsigned i=0;i<3;i++)if(at==due[i]){
   unsigned work=1+(start+13*n+7*i)%15;
   due[i]=at+work+idleTicks(start+at+work,periods[i]);
  }
 }
 return wakes;
}
unsigned meshWait(unsigned tick){
 unsigned period=2000,wait=period;
 bool sem=true;
'''+mesh+r'''
 return wait;
}
unsigned joined(unsigned phase, bool face, bool borrow=true, bool readerLate=false){
 s.shown=face?Screen::Face:Screen::Sleep;s.sleeping=!face;
 deadlines.due[DueKey-DueUi]=0;
 unsigned key=(borrow&&!keyboard.stopped)?phase:UINT32_MAX,ui=phase,mesh=phase,events=0;
 for(unsigned step=0;;++step){
  unsigned at=std::min({key,ui,mesh});
  if(at>=phase+80000)break;
  if(at>=phase+20000)++events;
  unsigned delta=1+(phase+step*13)%14;
  const bool delayed=readerLate && key==at && ui==at;
  if(key==at){
    key=at+1+idleTicks(at+1,2000);
    deadlines.due[DueKey-DueUi]=borrow && !delayed ? key : 0;
  }
  if(mesh==at)mesh=at+delta+meshWait(at+delta);
  alarm.time=120+(at+phase)/1000;
  if(ui==at)ui=at+delta+waitFor(false,at+delta);
  if(delayed && borrow)deadlines.due[DueKey-DueUi]=key;
 }
 return events;
}
int main(){
 auto& m=model();
 m.settings.energy_profile=EnergyProfile::Maximum;
 m.settings.motion_wake=m.settings.step_counter=m.settings.fall_detection=false;
 auto& held=jacce::fw::pm::held;
 held=1;assert(waitFor()==250);held=1u<<unsigned(SleepHold::Panel);
 for(unsigned reason=1;reason<64;++reason)assert(waitFor(true,0,reason)==(reason==8?40u:5u));
 for(auto flag:{&touchMasked,&bootMasked,&imuMasked,&shutdownKind,&unlocked,&hapticPlaying,
                &alerts.active,&m.call.preparing,&m.settings.fall_detection,&touchWakeGuard.paused,
                &panel.running,&touchWakeReady,&bootWakeReady,&uiWake,&keyboard.ready,&quiet}){
   *flag=!*flag;assert(waitFor(true,0,8)==5);*flag=!*flag;
 }
 m.call.state=jacce::model::CallState::Incoming;assert(waitFor(true,0,8)==5);
 m.call.state=jacce::model::CallState::Idle;
 m.status.data=jacce::model::DataLink::Starting;assert(waitFor(true,0,8)==5);
 m.status.data=jacce::model::DataLink::Down;
 for(unsigned i=0;i<holdCount;++i){
  held=(1u<<unsigned(SleepHold::Panel))|(1u<<i);
  assert(waitFor(true,0,8)==(i==unsigned(SleepHold::Panel)?40u:5u));
 }
 held=0;assert(waitFor(true,0,8)==5);
 puts("Panel-only UI wait: job, wake pins, calls, PM holds and all 63 busy masks OK");
 assert(waitFor()==1000&&waitFor(true)==5);
 assert(waitFor()==1000&&shared==500);
 bootWakeReady=false;assert(waitFor()==10&&!shared);bootWakeReady=true;
 uiWake=false;assert(waitFor()==10&&!shared);uiWake=true;
 for(auto flag:{&touchWakeReady,&keyboard.ready}){
  *flag=false;assert(waitFor()==750);*flag=true;
 }
 for(auto flag:{&m.settings.motion_wake,&m.settings.step_counter,&touchMasked,&bootMasked}){
  *flag=true;assert(waitFor()<=750);*flag=false;
 }
 for(auto flag:{&shutdownKind,&imuMasked,&hapticPlaying,&m.settings.fall_detection,&m.call.preparing,&unlocked}){
  *flag=true;assert(waitFor()==250);*flag=false;
 }
 alerts.active=true;assert(waitFor()==5);alerts.active=false;
 touchWakeGuard.paused=true;assert(waitFor()==40);touchWakeGuard.paused=false;
 imuReady=true;assert(waitFor()==500&&shared);imuReady=false;
 {
  auto& budget=jacce::hal::motion::budget;
  m.status.battery_pct=75;
  imuReady=m.settings.step_counter=m.settings.motion_wake=true;
  keyboard.stopped=imuWakeGuard.proven=true;
  for(uint32_t n=1;n<=1000;++n){
   budget=n;assert(waitFor(false,4000)==n);
  }
  for(auto flag:{&imuWakeGuard.proven,&keyboard.stopped,&alarm.dirty,&alarm.alarmBook.entries[0].enabled,
                 &m.status.charging,&bootMasked,&touchMasked,&touchWakeReady}){
   *flag=!*flag;assert(waitFor(false,4000)==500);*flag=!*flag;
  }
  imuWakeReady=false;assert(waitFor(false,4000)==250);imuWakeReady=true;
  imuMasked=true;assert(waitFor(false,4000)==250);imuMasked=false;
  m.settings.fall_detection=true;assert(waitFor(false,4000)==250);m.settings.fall_detection=false;
  alerts.active=true;assert(waitFor(false,4000)==5);alerts.active=false;
  m.call.state=jacce::model::CallState::Incoming;assert(waitFor(false,4000)==250);
  m.call.state=jacce::model::CallState::Idle;
  budget=0;assert(waitFor(false,4000)==500);
  imuReady=m.settings.step_counter=m.settings.motion_wake=keyboard.stopped=imuWakeGuard.proven=false;
  puts("Motion FIFO budget: 1000 deadlines, missing wake sources, calls, alarms and recovery OK");
 }
 m.settings.energy_profile=EnergyProfile::Balanced;assert(waitFor()==500&&shared);
 m.settings.energy_profile=EnergyProfile::Performance;assert(waitFor()==250&&!shared);
 m.settings.lora_power=m.settings.gnss_on=false;
 m.settings.modem_power=m.settings.wifi_on=m.settings.bluetooth_on=false;
 for(unsigned p=0;p<3;++p){
  m.settings.energy_profile=EnergyProfile(p);
  const unsigned normal=p==0?250:p==1?500:1000;
  const unsigned slow=p==0?500:1000;
  const auto saved=m.settings;
  m.settings.setLteMode(jacce::model::LteMode::Voice);
  m.status.modem=jacce::model::ModemState::Idle;m.status.registration=1;m.status.radio_tech="LTE";
  deadlines.due[DueKey-DueUi]=4000;
  m.status.battery_pct=80;
  for(unsigned phase=2000;phase<4000;phase++)
    assert(waitFor(false,phase)==idleTicks(phase,1000) && shared==1000);
  for(auto flag:{&m.status.charging,&alarm.dirty,&alarm.alarmBook.entries[1].enabled}){
    *flag=true;assert(waitFor(false,2004)==slow-4 && shared==slow);*flag=false;
  }
  alarm.alarmBook.entries[0].snooze=1;assert(waitFor()==slow);
  alarm.alarmBook.entries[0].snooze=0;
  m.status.battery_pct=15;assert(waitFor()==slow);m.status.battery_pct=80;
  s.usb.step=UsbPrompt::Pending;assert(waitFor()==slow);s.usb.step=UsbPrompt::Idle;
  s.sleeping=false;s.shown=Screen::Face;
  for(unsigned sec=0;sec<60;++sec){
    alarm.time=120+sec;
    assert(waitFor()==(sec>=58?slow:1000u));
  }
  s.sleeping=true;s.shown=Screen::Sleep;
  for(auto flag:{&m.settings.wifi_on,&m.settings.bluetooth_on,&m.settings.lora_power,&m.settings.gnss_on,
                 &m.status.lora_ok,&m.status.hub_up,&m.wifi_scanning,&m.status.usb_storage,&jacce::fw::mesh::gps.powered}){
    *flag=true;assert(waitFor()==normal && shared!=1000);*flag=false;
  }
  alerts.active=true;assert(waitFor()==5&&!shared);alerts.active=false;
  m.call.preparing=true;assert(waitFor()==250&&!shared);m.call.preparing=false;
  m.status.data=jacce::model::DataLink::Starting;assert(waitFor()==250&&!shared);
  m.status.data=jacce::model::DataLink::Down;
  unsigned prior=0,next=0,frames0=0,frames1=0;
  for(unsigned phase=0;phase<1000;phase++){
    prior+=count(phase,slow,slow,10000,frames0);
    const auto period=waitFor();
    next+=count(phase,period,shared,10000,frames1);
  }
  assert(prior==(p?60000u:120000u) && next==60000u && frames1==60000u);
  printf("LTE voice profile %u, shared deadlines/min %u -> %u after clean probes\n",p,prior/1000,next/1000);
  for(auto path:{ModemPath::Mux,ModemPath::Unknown,ModemPath::NoRi,ModemPath::Unconfirmed,ModemPath::DtrFault}){
    jacce::fw::phone::path=path;assert(waitFor()==normal && shared!=1000);
  }
  jacce::fw::phone::path=ModemPath::Direct;
  jacce::fw::phone::ready=false;assert(waitFor()==normal && shared!=1000);jacce::fw::phone::ready=true;
  m.status.registration=0;assert(waitFor()==normal && shared!=1000);m.status.registration=1;
  m.settings.radio_silence=true;assert(waitFor()==normal && shared!=1000);m.settings.radio_silence=false;
  m.status.radio_tech="GSM";assert(waitFor()==normal && shared!=1000);m.status.radio_tech="LTE";
  m.call.state=jacce::model::CallState::Incoming;assert(waitFor()==250&&!shared);
  m.call.state=jacce::model::CallState::Idle;
  m.settings.setLteMode(jacce::model::LteMode::Both);assert(waitFor()==normal && shared!=1000);
  m.settings=saved;m.status.modem=jacce::model::ModemState::Off;m.status.registration=0;m.status.radio_tech.clear();
  assert(waitFor()==slow && shared==slow);
  auto& due=deadlines.due[DueKey-DueUi];
  m.status.battery_pct=80;
  due=4000;
  assert(waitFor(false,2004)==1996u);
  {
    const unsigned fallback=slow-4;
    for(auto invalid:{0u,2000u,3000u,3500u,3999u,6000u}){
     due=invalid;assert(waitFor(false,2004)==fallback);
    }
    due=4000;
    for(auto flag:{&m.status.charging,&alarm.dirty,&alarm.alarmBook.entries[3].enabled}){
     *flag=true;assert(waitFor(false,2004)==fallback);*flag=false;
    }
    for(auto flag:{&m.settings.modem_power,&m.settings.wifi_on,&m.settings.lora_power}){
     *flag=true;assert(waitFor(false,2004)==normal-4);*flag=false;
    }
    alarm.alarmBook.entries[0].snooze=1;assert(waitFor(false,2004)==fallback);
    alarm.alarmBook.entries[0].snooze=0;
    s.sleeping=false;assert(waitFor(false,2004)==fallback);s.sleeping=true;
    s.shown=Screen::Face;assert(waitFor(false,2004)==fallback);s.shown=Screen::Sleep;
    s.usb.step=UsbPrompt::Pending;assert(waitFor(false,2004)==fallback);s.usb.step=UsbPrompt::Idle;
    for(int pct:{-1,0,10,15}){m.status.battery_pct=pct;assert(waitFor(false,2004)==fallback);}
    m.status.battery_pct=80;
    assert(waitFor(false,UINT32_MAX-3)<=1000);
    assert(waitFor(true,2004)==5);
    for(unsigned t=2000;t<4000;++t){
     unsigned w=waitFor(false,t);
     if(t<3000)assert(t+w==4000);else assert(w<=1000);
    }
    s.sleeping=false;s.shown=Screen::Face;
    for(int sec=0;sec<60;++sec){
      alarm.time=120+sec;
      assert(waitFor(false,2004)==(sec>=58?fallback:1996u));
    }
    unsigned face=0;
    for(unsigned phase=0;phase<2000;++phase){
      const auto baseline=p==0?120u:p==1?60u:30u;
      assert(joined(phase,false,p==2)==baseline);
      assert(joined(phase,false)==30);
      const auto late=joined(phase,false,true,true);
      assert(late>=30 && late<=(p?60u:120u));
      auto n=joined(phase,true);assert(n>=30 && n<=(p?32:34));face+=n;
    }
    s.sleeping=true;s.shown=Screen::Sleep;
    printf("profile %u, 2000 phases: sleep %u -> 30/min face %.2f/min, late reader bounded\n",
           p,p==0?120u:p==1?60u:30u,face/2000.);
    puts("Sleep UI: proven key deadline, 2000 phases, alarm, power, radio, wrap guards passed");
  }
  due=0;
  for(unsigned phase=0;phase<2000;++phase)
    assert(joined(phase,false,false)==(p?60u:120u));
  keyboard.stopped=true;
  for(unsigned phase=0;phase<2000;++phase){
   const auto at=2000u+phase;
   assert(waitFor(false,at)==idleTicks(at,2000));
   assert(joined(phase,false,false)==30);
  }
  s.sleeping=true;s.shown=Screen::Sleep;
  for(auto flag:{&alarm.dirty,&alarm.alarmBook.entries[3].enabled,&m.status.charging}){
   *flag=true;assert(waitFor(false,2004)==slow-4);*flag=false;
  }
  s.usb.step=UsbPrompt::Pending;assert(waitFor(false,2004)==slow-4);s.usb.step=UsbPrompt::Idle;
  s.sleeping=false;s.shown=Screen::Face;
  alarm.time=178;assert(waitFor(false,2004)==slow-4);
  alarm.time=180;assert(waitFor(false,2004)==1996u);
  assert(waitFor(false,UINT32_MAX-3)==idleTicks(UINT32_MAX-3,2000));
  s.sleeping=true;s.shown=Screen::Sleep;keyboard.stopped=false;
  assert(waitFor(false,2004)==slow-4);
  printf("Parked matrix: profile %u, 2000 phases, UI and service deadlines %u -> 30/min\n",p,p?60u:120u);
  unsigned past=0,current=0,frames=0;
  for(unsigned phase=0;phase<1000;phase++){
    past+=count(phase,slow,500,10000,frames);
    current+=count(phase,slow,shared,10000,frames);
  }
  printf("Keyboard grid profile %u deadlines/min %u -> %u\n",p,past/1000,current/1000);
  assert(past==120000 && current==(p?60000u:120000u));
  assert(waitFor(true)==5&&!shared);
  quiet=false;assert(waitFor()==250&&!shared);quiet=true;
  bootWakeReady=false;assert(waitFor()==10&&!shared);bootWakeReady=true;
  touchWakeGuard.paused=true;assert(waitFor()==40&&!shared);touchWakeGuard.paused=false;
  for(auto flag:{&m.call.preparing,&m.settings.fall_detection,&shutdownKind,&hapticPlaying,&imuMasked}){
   *flag=true;assert(waitFor()==250&&!shared);*flag=false;
  }
  m.call.state=jacce::model::CallState::Incoming;assert(waitFor()==250&&!shared);
  m.call.state=jacce::model::CallState::Idle;
  m.status.data=jacce::model::DataLink::Starting;assert(waitFor()==250&&!shared);
  m.status.data=jacce::model::DataLink::Down;
  for(auto flag:{&m.settings.lora_power,&m.settings.gnss_on,&m.settings.wifi_on,&m.settings.bluetooth_on,
                 &m.settings.modem_power,&m.status.lora_ok,&m.status.hub_up,&m.wifi_scanning,&m.status.usb_storage,
                 &jacce::fw::mesh::gps.powered}){
    *flag=true;assert(waitFor()==normal && shared!=1000);*flag=false;
  }
  jacce::fw::phone::confirmed=false;assert(waitFor()==normal);jacce::fw::phone::confirmed=true;
  m.status.usb_session=1;assert(waitFor()==normal);m.status.usb_session=0;
  m.status.wifi=jacce::model::WifiState::Connected;assert(waitFor()==normal);m.status.wifi=jacce::model::WifiState::Off;
  m.status.uplink=jacce::model::Uplink::Lte;assert(waitFor()==normal);m.status.uplink=jacce::model::Uplink::None;
  m.status.modem=jacce::model::ModemState::Booting;assert(waitFor()==normal);m.status.modem=jacce::model::ModemState::Off;
  keyboard.ready=false;assert(waitFor()==(p==2?750:normal));keyboard.ready=true;
  imuReady=true;assert(waitFor()==(p?500:250));imuReady=false;
  alerts.active=true;assert(waitFor()==5);alerts.active=false;
  unlocked=true;assert(waitFor()==250);unlocked=false;
  for(unsigned key:{500u,2000u}){
   unsigned before=0,after=0,fa=0,fb=0;
   for(unsigned phase=0;phase<1000;++phase){
    unsigned x=count(phase,normal,p==0 && key==500?250:key,10000,fa);
    unsigned y=count(phase,waitFor(),key,10000,fb);
    assert(y<=x);
    before+=x;after+=y;
   }
   printf("offline profile %u, key %u, deadlines/min %u -> %u, UI %u -> %u\n",p,key,before/1000,after/1000,fa/1000,fb/1000);
  }
 }
 m.settings.energy_profile=EnergyProfile::Maximum;
 m.call.state=jacce::model::CallState::Incoming;assert(waitFor()==250);
 m.call.state=jacce::model::CallState::Idle;
 m.status.data=jacce::model::DataLink::Up;assert(waitFor()==250);
 m.status.data=jacce::model::DataLink::Down;
 for(unsigned settle:{2000u,10000u})for(unsigned key:{250u,500u,2000u}){
  unsigned fa=0,fb=0;int better=0,worse=0;unsigned old=0,now=0;
  for(unsigned i=0;i<6000;i++){
   unsigned x=count(i,750,key,settle,fa),y=count(i,waitFor(),key,settle,fb);
   old+=x;now+=y;better+=y<x;worse+=y>x;
  }
  std::printf("key %u ms, 6000 phases, before %.2f after %.2f, better %d worse %d\n",key,old/6000.,now/6000.,better,worse);
  std::printf("settle %u ms, average UI deadlines %.2f -> %.2f\n",settle,fa/6000.,fb/6000.);
  assert(fb<fa);
  if(settle==10000&&key==250)assert(!better&&!worse);
  if(key==2000)assert(better==6000&&!worse);
 }
}
'''
with tempfile.TemporaryDirectory() as d:
 f=Path(d)/'wait.cpp';f.write_text(code)
 subprocess.run(['g++','-std=c++17','-O1','-I'+str(src),'-I'+str(src/'core'),'-I'+str(src.parent/'protocol/include'),'-fsanitize=address,undefined','-no-pie',str(f),'-o',d+'/test'],check=True)
 subprocess.run([d+'/test'],check=True)
