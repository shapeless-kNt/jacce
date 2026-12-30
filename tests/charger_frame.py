"""Exercise production charger sampling, host transitions and standby decisions."""
from pathlib import Path
import tempfile, subprocess
src=Path(__file__).resolve().parents[1]/'src'
app=src/'boards/tdeckmax/app'
backend=(app/'FirmwareBackend.cpp').read_text()
start=backend.index('    const bool available = !usbnet::mode() && !m.status.usb_storage;')
stop=backend.index('    m.status.usb_storage_available=',start)
header=(app/'FirmwareBackend.h').read_text()
flags=next(s for s in header.splitlines() if 'bool charger_present_' in s)
code=r"""
#include <cassert>
#include <cstdio>
#include <string>
#include "usbnet/Volumes.h"
#include "usbnet/SerialSession.h"
#include "power/EnergyPolicy.h"
using namespace jacce;
using namespace jacce::fw;
namespace jacce::fw::drives {
bool returnedFromEject(){return false;}
void reportLastSession(){}
}
namespace usbnet { bool busy=false;bool mode(){return busy;} }
namespace utilityworker { bool active=false;bool audioActive(){return active;} }
namespace jacce::fw::usbserial {
volatile Ticket retained{};
Session session;
}
namespace jacce::model { enum class UsbMode {ChargeOnly,SerialPort}; enum class CallState { Idle,Active }; }
namespace ui::shell { bool unlocked=true;bool ownerUnlocked(){return unlocked;} }
namespace ui { namespace usbconfig { enum class Phase {Idle}; } enum class Change {Status}; }
bool jtag=false;
bool usb_serial_jtag_is_connected(){return jtag;}
struct Frame {
 bool enabled=false;
 void jacceSerialAccess(bool allowed){enabled=allowed;}
 struct {void println(const char*){}} Serial;
 struct {struct {bool usb_storage=false,usb_after_eject=false;model::UsbMode usb_mode=model::UsbMode::ChargeOnly;uint32_t usb_session=0;std::string usb_error;} status;
         struct {model::CallState state=model::CallState::Idle;} call;} m;
 bool keepCheckpoint_=false;
 uint32_t checkpointAt_=0,refreshes=0;
 void refreshCheckpoint(){++refreshes;}
 struct {ui::usbconfig::Phase phase=ui::usbconfig::Phase::Idle;} usb_config_;
 struct {void begin(int){}}usb_unlock_;
 drives::HostConnection usb_host_;
 unsigned events=0,closes=0,reads=0,delay=0;
 int first=0,second=0,out=0;
 uint32_t clock=0,usb_sample_at_=0;
 bool serialReady(){return false;}
 void closeSerial(){
   ++closes;
   usbserial::session.stop(usbserial::retained);
   jacceSerialAccess(false);
   m.status.usb_mode=model::UsbMode::ChargeOnly;
 }
 void emitChange(int,ui::Change){++events;}
 uint32_t millis(){return clock;}
 int jacceUsbStatus(bool diag){assert(!diag && ++reads<=2);clock+=delay;return reads==1?first:second;}
""" + flags + r"""
 bool tick(uint32_t now_ms,int a=0,int b=0,unsigned latency=0){
  first=a;second=b;delay=latency;clock=now_ms;reads=0;
""" + backend[start:stop] + r"""
  return power::RuntimeState{on_usb_,true,false,false,false,false}.policy(power::EnergyProfile::Maximum).standby;
 }
};
int main(){
 {
  Frame f;
  f.tick(30000);assert(!f.refreshes);
  f.keepCheckpoint_=true;
  f.checkpointAt_=UINT32_MAX-15000;
  f.tick(14998);assert(!f.refreshes);
  ui::shell::unlocked=false;
  f.tick(14999);assert(!f.refreshes);
  ui::shell::unlocked=true;
  utilityworker::active=true;
  f.tick(15000);assert(!f.refreshes);
  utilityworker::active=false;
  f.m.call.state=model::CallState::Active;
  f.tick(15001);assert(!f.refreshes);
  f.m.call.state=model::CallState::Idle;
  usbnet::busy=true;
  f.tick(15002);assert(!f.refreshes);
  usbnet::busy=false;
  f.tick(15003);f.tick(45002);assert(f.refreshes==1);
  f.tick(45003);assert(f.refreshes==2);
 }
 for(uint32_t start:{0u,UINT32_MAX-752u,UINT32_MAX-100u,0x80000001u}){
  Frame f;
  assert(f.tick(start)&&f.reads==1);
  for(unsigned i=1;i<750;++i)assert(f.tick(start+i)&&!f.reads);
  assert(f.tick(start+750,-1,0,4)&&f.reads==2&&!f.events);
  assert(!f.tick(start+1500,-1,-1)&&f.reads==2&&!f.events);
  assert(!f.tick(start+2250,-1,0)&&f.reads==1&&!f.events);
  assert(f.tick(start+3000)&&f.reads==1);
  assert(!f.tick(start+3750,-1,0,5)&&f.reads==1);
  assert(f.tick(start+4500));
  assert(!f.tick(start+5250,-1,1)&&f.reads==2&&f.events==1&&f.m.status.usb_session==1);
  assert(!f.tick(start+6000,-1,0)&&f.reads==1&&f.events==1&&f.m.status.usb_session==1);
  assert(f.tick(start+6200)&&f.events==2&&f.closes==1);
  jtag=true;assert(!f.tick(start+6201)&&!f.reads);jtag=false;
  for(bool storage:{true,false}){
   Frame x;
   assert(x.tick(start));
   x.m.status.usb_storage=storage;usbnet::busy=!storage;
   assert(!x.tick(start+2)&&!x.reads);
   assert(!x.tick(start+750)&&!x.reads);
   x.m.status.usb_storage=usbnet::busy=false;
   assert(!x.tick(start+751,1)&&x.reads==1&&x.events==1);
   assert(!x.tick(start+752)&&!x.reads);
   Frame y;
   assert(y.tick(start));
   y.m.status.usb_storage=storage;usbnet::busy=!storage;
   assert(!y.tick(start+1)&&!y.reads);
   y.m.status.usb_storage=usbnet::busy=false;
   assert(!y.tick(start+2,-1)&&y.reads==1&&!y.events);
  }
 }
 {
  namespace us=jacce::fw::usbserial;
  auto& token=us::retained;
  auto& port=us::session;
  // Cold boot, special modes and corrupt/incomplete markers cannot resume.
  token.arm();port.boot(token,false);assert(!port.resume(1,0) && !token.first);
  token.arm();token.second=0;port.boot(token,true);assert(!port.resume(1,0));
  for (int missing:{0,-1}) {
   token.arm();port.boot(token,true);
   Frame f;
   f.tick(0,missing,missing);
   f.tick(750,1);
   assert(!f.enabled && !token.first);
  }
  for(uint32_t t:{0u,UINT32_MAX-400}){
   token.arm();port.boot(token,true);
   Frame f;
   ui::shell::unlocked=false;
   f.tick(t,-1,1);
   assert(f.reads==2 && f.enabled && !token.first && f.m.status.usb_session && !ui::shell::ownerUnlocked());
   jtag=true;
   f.tick(t+40,1);
   assert(token.first==us::Ticket::tag && f.enabled);
   jtag=false;
   f.tick(t+1040,1);assert(f.enabled);
   f.tick(t+7040,1);assert(f.enabled);
   jtag=true;f.tick(t+7240,-1);assert(f.enabled);
   jtag=false;f.tick(t+15040,1);assert(f.enabled);
   f.tick(t+15240,1);assert(!f.enabled && !token.first && f.closes==1);
   jtag=true;
   f.tick(t+16200,1);assert(!f.enabled);
   f.tick(t+16500,0);f.tick(t+17300,1);
   assert(!f.enabled && !token.first);
   jtag=false;
  }
  token.arm();port.boot(token,true);
  Frame unpowered;
  unpowered.tick(0,1);
  unpowered.tick(5000,1);assert(unpowered.enabled);
  unpowered.tick(20000,1);assert(!unpowered.enabled && !token.first);
  token.arm();port.boot(token,true);
  Frame detach;detach.tick(0,1);jtag=true;detach.tick(750,1);
  assert(detach.enabled && token.first);
  detach.tick(950,0);assert(!detach.enabled && !token.first);
  jtag=false;
  puts("PASS serial resume, locked shell, SOF loss, detach, wrap and no replay");
 }
 puts("PASS charger NACK, VBUS, USB storage/network handoff, host sessions, JTAG and tick wrap");
}
"""
with tempfile.TemporaryDirectory() as d:
 exe=Path(d)/'frame'
 subprocess.run(['g++','-std=c++17','-Wall','-Werror','-no-pie','-fsanitize=address,undefined','-I'+str(src),'-x','c++','-','-o',str(exe)],input=code,text=True,check=True)
 subprocess.run([exe],check=True)
