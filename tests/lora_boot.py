"""Exercise MAX boot branches with storage, RF and preferences doubles."""
from pathlib import Path
import tempfile, subprocess
src=Path(__file__).resolve().parents[1]/'src'
m=(src/'boards/tdeckmax/app/Mesh.cpp').read_text()
start=m.index('bool begin(void (*historyWake)())')
body=m[start:m.index('    serviceRunner.start();',start)]
apply=m[m.index('void refreshRadioCosts('):m.index('String displayName()')]
settings=(src/'core/radio/RadioSettings.h').read_text().split('enum class RadioApply')[1]
code=r"""
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include "power/LoRaRest.h"
#include "core/radio/RnodePreamble.h"
namespace power=jacce::power;
int fail;
bool enabled,allowed,working,configured;
struct UserSettings {
 bool loraEnabled,sdStorageEnabled=true;
 int loraFrequency=10,loraSF=7,loraBW=125,loraCR=5,loraTxPower=10,loraPreamble=8;
};
enum class RadioApply"""+settings+r"""
struct BoardRadio {
 bool live=false,sleeping=false;
 int rx=0,freq=0;
 bool begin(int){freq=configured?10:1;return live=working;}
 bool isRadioOnline(){return live;}
 void receive(){assert(allowed&&enabled&&live);sleeping=false;rx++;}
 void sleep(){sleeping=true;}
 bool sleepRequested(){return sleeping;}
 bool sleepBusyHigh(){return sleeping;}
 void setYieldCallback(void(*)()){}
 int getFrequency(){return freq;}
 void setFrequency(int v){sleeping=false;freq=v;}
 #define SETTING(name,v) int get##name(){return v;} void set##name(int){}
 SETTING(SpreadingFactor,7)
 SETTING(SignalBandwidth,125)
 SETTING(CodingRate4,5)
 SETTING(TxPower,10)
 SETTING(PreambleLength,18)
} radio;
struct LoRaInterface {
 bool up=false;
 bool isOnline(){return up;}
 void start(){radio.receive();up=true;}
 void stop(){up=false;}
 void setTxAllowed(bool){}
 int packetAirtimeMs(int){return 1;}
} loraIface;
bool radioOnline,importRrc;
std::atomic<bool> loraAllowed,gnssAllowed;
std::atomic<unsigned> rrcCosts[27];
struct {void printf(const char*,...){}void println(const char*){}} Serial;
"""+apply+r"""
enum {SPI_SCK,SPI_MISO,SPI_MOSI,LORA_CS,OUTPUT,HIGH,SD_CS,EPD_CS,RS_HANDHELD_PROFILE_SMALL,MALLOC_CAP_SPIRAM,MALLOC_CAP_8BIT};
void initializeSharedSPIBus(){}
void pinMode(int,int){}
void digitalWrite(int,int){}
void delay(int){}
int millis(){return 0;}
const char* posixTz(){return "UTC";}
void yield(){}
struct {void begin(int,int,int){}} SPI;
struct FlashStore{
 enum class ResetState{Clear};
 ResetState resetState(){return ResetState::Clear;}
 bool begin(){return fail!=1;}
 bool exists(const char*){return true;}
} flash;
struct {bool begin(void*,int){assert(!working||radio.sleeping);return false;}
 bool formatForRsDeck(){return false;}} sdStore;
struct {void load(FlashStore&){}bool settingsPending(){return true;}
 UserSettings settings(){return {enabled};}} userConfig;
struct {bool begin(void*,void*){return fail!=2;}int activeIndex(){return 0;}} identities;
struct SettingsTransaction {
 bool ok;bool complete(){return ok;}
 static SettingsTransaction recover(...){return {fail!=3};}
 static SettingsTransaction recoverAtBoot(...){return {fail!=6};}
};
struct MessageStore{
 enum class BootResult{Failed,Ready};
 BootResult beginForBoot(...){return fail==4?BootResult::Failed:BootResult::Ready;}
 void releaseStartupSeeds(){}
} messageStore;
struct Protocol{
 bool begin(...){return fail!=5;}
 Protocol& pump(){return *this;}
 void attachLoRa(void*){}
 struct Name{const char* c_str(){return "";}};Name destinationHashHex(){return {};}
} protocolRuntime;
struct Preferences {
 bool begin(const char*,bool){return true;}
 bool getBool(const char* k,bool d){return strcmp(k,"lora_power")?d:allowed;}
 void end(){}
};
int current,ifacMask,ifacUnmask,announceManager;
int loadNet(){return 1;}void applyHub(int){}void applyPolicy(int){}
namespace handheld{
 namespace ifac{struct {int mask,unmask;} hooks;}
 bool prepareDiscovery(...){return fail!=7;}
}
struct {void beginStoreOnly(void*){}} lxmf;
int displayName(){return 0;}
struct Device{
 bool begin(int){return fail!=8;}
 Device& mailbox(){return *this;}
 void setHistoryWake(void(*)()){}
} deviceService;
struct {bool initialize(...){return fail!=9;}} serviceClient;
void installHooks(){}
"""+body+r"""
 return true;
}
int main(){
 int cases=0;
 for(fail=0;fail<10;++fail)for(unsigned mask=0;mask<16;++mask){
  enabled=mask&1;allowed=mask&2;working=mask&4;configured=mask&8;
  radioOnline=false;radio={};loraIface={};
  bool ok=begin(nullptr);
  assert(ok==!fail);
  bool expected=ok&&working&&enabled&&allowed;
  assert(loraIface.up==expected);
  assert(radio.rx==int(working&&enabled&&allowed&&(!fail||fail>=7)));
  if(working)assert(radio.sleeping!=expected);
  assert(power::loraRest.load()==(!working?power::LoRaRest::Unknown:
         expected?power::LoRaRest::Active:power::LoRaRest::High));
  if(ok&&working&&enabled)assert(radio.freq==10);
  ++cases;
 }
 printf("%d LoRa boot combinations OK\n",cases);
}
"""
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'boot.cpp'
 p.write_text(code)
 exe=p.with_suffix('')
 subprocess.run(['g++','-std=c++17','-I'+str(src),'-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True,timeout=10)
