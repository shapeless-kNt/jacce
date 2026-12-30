"""Run the production pollBattery path with a counting BQ27220 double."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src'
s=(src/'boards/tdeckmax/app/FirmwareBackend.cpp').read_text()
a=s.index('void FirmwareBackend::pollBattery(')
settings=(src/'ui/apps/Settings.cpp').read_text()
start=settings.index('        if (isOpen() && top().kind == kEnergyProfile)')
stop=settings.index('        if (isOpen() && top().kind==kBaseband)',start)
code=r'''
#include <cassert>
#include <array>
#include <cstdio>
#include "ui/Model.h"
#include "boards/tdeckmax/hal/FuelGauge.h"
#include "power/StandbyMeter.h"
#include "power/WakeStats.h"
using namespace jacce;
using namespace jacce::model;
static GaugeView view;
static hal::GaugeReading sample;
static unsigned reads,optional,logs,alerts,standalone;
static bool fail;
static uint16_t tte=320;
bool hal::FuelGauge::read(hal::GaugeReading& r, Mode mode, uint16_t* runtime){
 if(runtime&&!fail&&sample.present&&sample.voltage_mv&&sample.voltage_mv<6000&&sample.current_ma<0){++optional;*runtime=tte;}
 assert(mode==(reads?Mode::Display:Mode::Fresh));++reads;r=sample;return !fail;
}
uint16_t hal::FuelGauge::timeToEmpty(){++standalone;++optional;return tte;}
namespace jacce::ui {
struct Change {enum Kind {Status};};
enum class Alert {Charging};
namespace shell { GaugeView gaugeView(){return view;} }
}
struct {void printf(const char*,...){} } Serial;
namespace pm {uint32_t sleptMs(){return 0;} power::HoldTimes times;power::HoldTimes holdTimes(){return times;}}
namespace phone {power::DtrTimes dtrTimes(){return {};}}
namespace powerlog {void sample(const hal::GaugeReading*){++logs;}}
struct FirmwareBackend {
 bool battery_read_=false,on_usb_=false;
 unsigned battery_at_=0,battery_failures_=0;
 void alert(ui::Alert){++alerts;}
 void emitChange(std::vector<ui::Change>& out,ui::Change::Kind){out.emplace_back();}
 void pollBattery(model::Model&,uint32_t,std::vector<ui::Change>&);
};
'''+s[a:s.index('\n}\n',a)+3]+r'''
struct ProfileView {
 std::array<uint32_t,3> lastEstimates_{};unsigned invalidations=0;
 int kind=1;static constexpr int kEnergyProfile=1;
 bool isOpen(){return true;}
 ProfileView& top(){return *this;}
 void invalidate(){++invalidations;}
 void tick(uint32_t now){
'''+settings[start:stop]+r'''
 }
};
int main(){
 FirmwareBackend fw;
 Model m;
 std::vector<ui::Change> events;
 sample.voltage_mv=3900;sample.current_ma=-12;sample.present=true;
 sample.remaining_mah=2400;sample.soc_pct=80;
 auto tick=[&](uint32_t now,GaugeView v){
   view=v;events.clear();fw.pollBattery(m,now,events);
 };
 const uint32_t base=UINT32_MAX-45000u;
 for(unsigned i=0;i<60;++i){
  tick(base+i*10000,GaugeView::None);
  assert(events.size()==(i==0));
 }
 assert(reads==60&&logs==60&&!optional);
 auto now=base+600000;
 tick(now,GaugeView::Profiles);assert(!optional&&events.size()==1);
 tick(now+10000,GaugeView::Diagnostics);assert(!optional&&events.size()==1);
 tick(now+10001,GaugeView::Runtime);assert(optional==1&&m.status.battery_minutes==320&&events.size()==1);
 for(unsigned i=1;i<2000;++i)tick(now+10001+i,i%2?GaugeView::Runtime:GaugeView::None);
 assert(reads==62&&optional==1);
 tte=UINT16_MAX;
 tick(now+20000,GaugeView::Runtime);assert(optional==2&&m.status.battery_minutes==UINT16_MAX);
 tick(now+20001,GaugeView::Runtime);assert(optional==2&&events.empty());
 fw.on_usb_=true;
 tick(now+30000,GaugeView::Runtime);assert(optional==2);
 fw.on_usb_=false;
 sample.current_ma=50;
 tick(now+40000,GaugeView::Runtime);assert(optional==2&&alerts==1);
 sample.current_ma=-10;sample.present=false;
 tick(now+50000,GaugeView::Runtime);assert(optional==2&&m.status.gauge_mv==0);
 sample.present=true;fail=true;
 tick(now+60000,GaugeView::Runtime);assert(optional==2&&m.status.gauge_mv==-1);
 tick(now+60010,GaugeView::Runtime);assert(optional==2);
 fail=false;tte=800;
 tick(now+70000,GaugeView::Runtime);assert(optional==3&&m.status.battery_minutes==800);
 assert(reads==68&&logs==68);
 auto& meter=power::standbyMeter;
 for(unsigned mv : {0u,6000u,65535u}){
   meter.observe(true,false,64);
   for(unsigned i=0;i<=60;++i){
     sample.voltage_mv=3900;
     now+=10000;
     tick(now+70000,GaugeView::None);
   }
   assert(m.status.locked_minutes==14400);
   const unsigned before=optional;
   sample.voltage_mv=mv;
   now+=10000;
   tick(now+70000,GaugeView::Runtime);
   assert(m.status.locked_minutes==0&&!meter.active&&!meter.rateUa);
   assert(m.status.gauge_mv==-1&&m.status.battery_minutes==UINT16_MAX&&optional==before);
   tick(now+70001,GaugeView::Runtime);
   assert(optional==before);
 }
 assert(reads==254&&logs==254&&optional==3);
 sample.voltage_mv=3900;
 for(unsigned p=0;p<3;++p){
   meter.observe(true,false,64+p);
   auto frame=[&]{now+=10000;tick(now+70000,GaugeView::None);};
   for(unsigned i=0;i<60;++i)frame();
   assert(!m.status.locked_minutes);
   assert(power::wakeWindow.context.profile==p && !power::wakeWindow.context.modem);
   assert(power::wakeWindow.bqSamples==59 && power::wakeWindow.bqSleep==0);
   sample.sleepFlag=true;
   ++pm::times.ms[unsigned(power::SleepHold::Utility)];
   sample.current_ma=-300;frame();
   assert(power::wakeWindow.bqSamples==60 && power::wakeWindow.bqSleep==1);
   sample.sleepFlag=false;
   assert(meter.active && meter.last.seconds==600 && !m.status.locked_minutes);
   assert(meter.last.meanTenthsMa<-100);
   sample.current_ma=-10;
   for(unsigned i=0;i<59;++i){
     ++pm::times.ms[unsigned(power::SleepHold::Modem)];
     frame();
   }
   assert(!m.status.locked_minutes);
   frame();assert(m.status.locked_minutes==14400);
   pm::times.ms[unsigned(power::SleepHold::Game)]+=300;
   frame();assert(!m.status.locked_minutes && meter.last.seconds==1210);
 }
 assert(standalone==1);
 assert(reads==254+3*122 && logs==reads && optional==3);
 puts("PASS all profiles: jobs between samples excluded, diagnostics retained, modem included");
 puts("Invalid voltages at 0, 6000 and 65535 mV clear history without a TTE transaction");
 puts("620 reads and log entries including virtual traces, 2 bundled TTE, 1 on screen entry");
 for(unsigned p=0;p<3;++p){
   const auto before=reads;
   const uint32_t expiry=UINT32_MAX-10;
   fw.battery_at_=expiry-100;
   meter.invalidate();
   meter.observe(false,false,64+p);
   meter.rateUa=10000;meter.measuredAt=expiry-3600000;
   meter.history[(p+1)%3]={12000,expiry-1800000};
   m.status.locked_minutes=14400;
   ProfileView profiles;
   profiles.lastEstimates_[p]=14400;
   profiles.lastEstimates_[(p+1)%3]=12000;
   tick(expiry,GaugeView::Profiles);profiles.tick(expiry);
   assert(m.status.locked_minutes==14400&&!profiles.invalidations);
   tick(expiry+1,GaugeView::Profiles);profiles.tick(expiry+1);
   assert(!m.status.locked_minutes&&profiles.invalidations==1);
   profiles.lastEstimates_[p]=0;
   for(unsigned i=0;i<2000;++i){
     tick(expiry+2+i,GaugeView::Profiles);profiles.tick(expiry+2+i);
   }
   assert(profiles.invalidations==1&&reads==before&&optional==3);
   sample.current_ma=0;
   tick(expiry+10000,GaugeView::None);
   assert(!meter.rateUa&&meter.hasRates());
 }
 puts("PASS independent expiry and one UI invalidation across tick wrap, no extra gauge reads");
}
'''
with tempfile.TemporaryDirectory() as d:
 f=Path(d)/'view.cpp';f.write_text(code)
 subprocess.run(['g++','-std=c++17','-I'+str(src),'-I'+str(src/'core'),'-I'+str(src.parent/'protocol/include'),'-fsanitize=address,undefined','-no-pie',str(f),'-o',d+'/test'],check=True)
 subprocess.run([d+'/test'],check=True)
