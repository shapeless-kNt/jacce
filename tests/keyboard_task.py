"""Run the actual keyboard task loop with deterministic FreeRTOS and GPIO doubles."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src'
file=(src/'boards/tdeckmax/hal/Keyboard.cpp').read_text()
registers=file[file.index('int keyRegister'):file.index('int readKeyEvent')]
body=file[file.index('void Keyboard::taskMain'):file.index('uint32_t Keyboard::poll')]
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'driver.cpp'
 p.write_text("""#include <cassert>
#include <initializer_list>
#include <cstdio>
#include <cstdint>
#include "boards/tdeckmax/hal/KeyboardRecovery.h"
#include "power/WakeStats.h"
using namespace jacce::hal;
namespace power=jacce::power;
using QueueHandle_t=void*;
constexpr int pdTRUE=1,LOW=0,KB_INT=15,KB_I2C_ADDR=52,kStuckPasses=20,kSafetyMs=250,kProvenMs=2000,kPollMs=10,TCA8418_REG_INT_STAT=2;
using Handler=void(*)();
struct Stop{};
enum Scenario {NORMAL,MODIFIER,ATTACH_FAIL,HELD,MISSING,NO_SEM,BUS,SPURIOUS,REARM_FAIL,GRID,BAD_CFG,ACK_RACE,LOST_LOW,COINCIDENT,EMPTY_BUS,CFG_NACK,CFG_SHORT,UNLOCK,RETRY_CFG,RETRY_SHORT,RETRY_COUNT,RETRY_PRESS,ACTIVE_CFG,LATE_CFG,PERMANENT,RETRY_TAP,RECOVER_LATE,REPAIR,WRITE_FAIL,VERIFY_FAIL,AFTER_REPAIR,OTHER_BIT,SHORT_WRITE};
Scenario test;
unsigned stuck=0,ackAt=0,tapAt=0;
unsigned gridMode=0,seconds=0;
uint32_t now,attempts,queued,waits,shortWaits,longWaits,reads;
bool pending,enabled,late,countFailed;
uint32_t shared,acks,configs,writes;
constexpr int TCA8418_REG_CFG=1,TCA8418_REG_CFG_KE_IEN=1;
namespace jacce::hal{struct I2cGuard {};}
struct {
 uint8_t reg=0;bool data=false;
 void beginTransmission(int addr){assert(addr==KB_I2C_ADDR);}
 size_t write(uint8_t r){
    if(data){assert(reg==1 && r==0xA1);++writes;if(test==SHORT_WRITE)return 0;}
    else{assert(r==1||r==3);reg=r;data=true;}
    return 1;
 }
 int endTransmission(bool stop=true){
    data=false;
    if(stop)return test==WRITE_FAIL;
    if(reg==1)++configs;
    return reg==1 && ((gridMode==6 && configs==2)||(test==VERIFY_FAIL&&writes)||test==CFG_NACK||(test==LATE_CFG&&configs<3)||((test==RETRY_CFG||test==RETRY_PRESS||test==ACTIVE_CFG)&&configs==1));}
 int requestFrom(int addr,int count){
    assert(addr==KB_I2C_ADDR&&count==1);
    return !(reg==1 && (test==CFG_SHORT||(test==RETRY_SHORT&&configs==1)));
 }
 int read(){
    if(reg==1 && test==OTHER_BIT && writes)return 0x81;
    if(reg==1)return test==BAD_CFG || (test>=REPAIR && !writes) ? 0xA0 : 0xA1;
    if((test==EMPTY_BUS && waits==2)||(test==RETRY_COUNT && waits==2 && !countFailed)){countFailed=true;return -1;}
    return pending?0x11:0x10;
 }
} Wire;
"""+registers+"""
std::atomic<uint16_t>* share;

constexpr uint32_t portMAX_DELAY=UINT32_MAX;
void* kbdWake=&now;
void* xSemaphoreCreateBinary(){return test==NO_SEM?nullptr:&now;}
uint32_t millis(){return now;}
uint32_t xTaskGetTickCount(){return now;}
uint32_t pdMS_TO_TICKS(uint32_t n){return n;}
void advance(uint32_t n){assert(n>0);now+=n;if(now>=(test==LATE_CFG?22000u:6000u))throw Stop{};}
void vTaskDelay(uint32_t n){
 if(stuck>1 && now>=2510 && !tapAt){pending=true;tapAt=now+n;}
 if(stuck && tapAt && now==tapAt)assert(ackAt==tapAt);
 if(test==RETRY_TAP && now>=2520 && !queued)pending=true;
 if(test==RETRY_TAP && queued && now<3520)assert(n==10);
 advance(n);
}
void onKbdInt(){}
int digitalRead(int){return !(stuck || (test==HELD && now<3000) || (test==LOST_LOW && pending));}

int xQueueSend(QueueHandle_t,const uint32_t* k,int){assert(*k==32);queued++;return pdTRUE;}
bool pauseRequest=false,lockTest=false;
int xSemaphoreTake(bool sem,uint32_t n){
 assert(sem);
 if(lockTest) {
   if(n==portMAX_DELAY) {
     assert(!enabled && pauseRequest && attempts==1 && waits==1);
     pauseRequest=false;return 1;
   }
   assert(enabled);
   if(++waits==1){pauseRequest=true;return 1;}
   assert(!pauseRequest && attempts==2);
   throw Stop{};
 }
 if(!n){const bool got=late;late=false;return got;}
 assert(enabled);
 ++waits;
 if(n<=250)++shortWaits;else if(n<=500){assert(n>=375);++shared;}else if(n>=750&&n<=1000){
   assert(gridMode && configs>=2 && waits>=9);++seconds;
   if(gridMode==2){pending=true;advance(7);return 1;}
   if(gridMode==3){*share=0;}
   if(gridMode==4){pending=true;advance(n);return 0;}
 }else{assert(n>=1500 && n<=2000);++longWaits;}
 if(test==REARM_FAIL && waits==2){assert(attempts==2 && !longWaits);pending=true;advance(10);return 1;}
 if(test==UNLOCK && waits==2)*share=false;
 if((test==RETRY_PRESS||test==AFTER_REPAIR) && waits==9){pending=true;advance(10);return 1;}
 if(test==GRID||test==BAD_CFG||test==ACK_RACE||test>=EMPTY_BUS){advance(n);return 0;}
 if((test==LOST_LOW||test==COINCIDENT)&&waits==2){
    advance(n);pending=true;late=test==COINCIDENT;return 0;
 }
 if(waits==1 || (test==MISSING && waits==2)){
     if(test==SPURIOUS){advance(10);return 1;}
     if(test==MISSING && waits==1){advance(n);pending=true;return 0;}
     advance(10);pending=true;return 1;
 }
 advance(n);return 0;
}
namespace jacce::fw::pm{
 bool wakeArmed(int pin,bool high){assert(pin==KB_INT&&!high);return !(gridMode==5&&waits==8);}
 bool wakeAttach(int,bool,Handler){assert(!enabled);attempts++;if(test==PERMANENT||test==RETRY_TAP||(test==RECOVER_LATE&&attempts<3))return false;
 return enabled=(test!=ATTACH_FAIL||attempts>1);}
 void wakeDetach(int){enabled=false;}
 bool rearm(int pin,bool high){assert(enabled && pin==KB_INT && !high);return test!=REARM_FAIL || attempts>1;}
}
struct {void writeRegister(int,int){ackAt=now;if(++acks==1 && test==ACK_RACE)pending=true;}} tca;
struct {void println(const char*){}void printf(const char*,...){} } Serial;
struct Keyboard{
 bool parked=false;
 bool pending()const{return parked!=pauseRequest;}
 bool paused()const{return parked;}
 bool syncMatrix(){assert(!enabled);parked=pauseRequest;return true;}
 QueueHandle_t queue_=nullptr;
 bool bus_ok_=true;
 std::atomic<uint16_t> share_{0};
 Handler wake_=nullptr;
 uint32_t presses=0;
 uint32_t pressSequence(){return presses;}
 uint32_t readChip(bool* drained){
    assert(++reads<1500);
    if(test==BUS && waits==1 && ::pending){::pending=false;bus_ok_=false;return 0;}
    if(!::pending)return 0;
    ::pending=false;*drained=true;
    if(stuck==3)return 0;
    ++presses;
    return test==MODIFIER?0:32;
 }
 static void taskMain(void*);
};
"""+body+"""
int main(){
 {
  Keyboard kb;lockTest=true;
  try {Keyboard::taskMain(&kb);} catch(Stop&){}
  assert(attempts==2 && waits==2 && !queued && !kb.parked);
  lockTest=false;
 }
 for(stuck=1;stuck<=3;++stuck){
  test=HELD;Keyboard kb;
  now=attempts=queued=reads=acks=ackAt=tapAt=0;
  pending=enabled=false;
  try {Keyboard::taskMain(&kb);} catch(Stop&){}
  assert(!enabled && !attempts && queued==unsigned(stuck==2));
  assert(reads>=235 && acks<80);
  if(stuck>1)assert(tapAt && ackAt>=tapAt);
  printf("stuck %u reads %u acks %u queued %u OK\\n",stuck,reads,acks,queued);
 }
 stuck=0;
 for(gridMode=1;gridMode<=6;++gridMode){
  test=GRID;Keyboard kb;kb.share_=1000;share=&kb.share_;
  now=attempts=queued=waits=shortWaits=longWaits=reads=0;
  shared=acks=configs=writes=seconds=0;
  pending=enabled=late=countFailed=false;
  try {Keyboard::taskMain(&kb);} catch(Stop&){}
  if(gridMode==1)assert(shared==8 && seconds==2 && !shortWaits && !queued && configs==2);
  if(gridMode==2)assert(queued==1 && seconds==1 && longWaits>=1);
  if(gridMode==3)assert(seconds==1 && shortWaits==4);
  if(gridMode==4)assert(queued==1 && !enabled && !longWaits);
  if(gridMode==5)assert(!seconds && shared==12 && acks>=2);
  if(gridMode==6)assert(!seconds && shortWaits==8);
 }
 gridMode=0;
 // Exercise the same helper used before reader creation.
 for(auto scenario:{GRID,CFG_NACK,CFG_SHORT,REPAIR,WRITE_FAIL,VERIFY_FAIL,OTHER_BIT,SHORT_WRITE}){
  test=scenario;
  configs=writes=0;
  bool ok=keyIrqConfigured(true);
  assert(ok==(test==GRID||test==REPAIR));
  assert(writes==unsigned(test>=REPAIR));
 }
 for(int i=0;i<=SHORT_WRITE;i++){
  test=Scenario(i);Keyboard kb;
  // Without a semaphore begin() leaves the FIFO to the UI reader.
  if(test==NO_SEM){assert(!xSemaphoreCreateBinary());continue;}
  now=attempts=queued=waits=shortWaits=longWaits=reads=0;
  pending=enabled=late=countFailed=false;
  writes=shared=acks=configs=0;
  kb.share_=(test>=GRID && test!=ACTIVE_CFG)?500:0;share=&kb.share_;
  try {Keyboard::taskMain(&kb);} catch(Stop&){}
  assert(writes==unsigned(test==BAD_CFG||test>=REPAIR));
  if(test==PERMANENT){assert(!enabled && !waits && attempts==3 && reads<=230 && !queued);}
  else if(test==RETRY_TAP){assert(!enabled && !waits && attempts==3 && reads<=310 && queued==1);}
  else if(test==RECOVER_LATE){assert(enabled && attempts==3 && reads<=180 && shared==4);}
  else if(test==REPAIR){assert(configs==3 && shared==8 && shortWaits==8 && !longWaits);}
  else if(test==AFTER_REPAIR){assert(configs==3 && queued==1 && shortWaits==8 && shared==1 && longWaits>=2);}
  else if(test==BAD_CFG||test==VERIFY_FAIL||test==WRITE_FAIL||test==OTHER_BIT||test==SHORT_WRITE){assert(!shared && !longWaits && shortWaits==24 && configs==((test==WRITE_FAIL||test==SHORT_WRITE)?2u:3u));}
  else if(test==GRID){assert(shared==12 && !longWaits && !shortWaits && reads==1);}
  else if(test==UNLOCK){assert(shared==2 && shortWaits==20 && !longWaits);}
  else if(test==CFG_NACK||test==CFG_SHORT){assert(!shared && !longWaits && shortWaits==24 && configs==2);}
  else if(test==ACK_RACE){assert(queued==1 && !longWaits && shared && reads==3);}
  else if(test==LOST_LOW){assert(queued==2 && attempts==2 && longWaits==1);}
  else if(test==COINCIDENT){assert(queued==2 && attempts==1 && longWaits>=3);}
  else if(test==EMPTY_BUS){assert(configs==2 && shared==8 && shortWaits==8 && !longWaits);}
  else if(test==RETRY_CFG||test==RETRY_SHORT){assert(configs==2 && shortWaits==8 && shared==8 && !longWaits);}
  else if(test==RETRY_COUNT){assert(configs==2 && shortWaits==8 && shared==8 && !longWaits);}
  else if(test==RETRY_PRESS){assert(configs==2 && queued==1 && shortWaits==8 && shared==1 && longWaits>=2);}
  else if(test==ACTIVE_CFG){assert(configs==1 && !shared && shortWaits==24);}
  else if(test==LATE_CFG){assert(configs==3 && shared==8 && shortWaits==72 && !longWaits);}
  else if(test==REARM_FAIL){assert(attempts==2 && queued==2 && enabled && longWaits>=1);}
  else if(test==BUS || test==SPURIOUS){assert(!longWaits && shortWaits>=20);}
  else {
    assert(longWaits>0 && enabled);
    assert(queued==(test==MODIFIER?0u:test==MISSING?2u:1u));
    if(test==ATTACH_FAIL||test==MISSING)assert(attempts==2);
    if(test==HELD)assert(attempts==1 && reads<200);
  }
  printf("case %d attempts %u queued %u short %u shared %u long %u reads %u OK\\n",i,attempts,queued,shortWaits,shared,longWaits,reads);
 }
}
""")
 exe=p.with_suffix('')
 subprocess.run(['g++','-std=c++17','-I'+str(src),'-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True,timeout=10)
