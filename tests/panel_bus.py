"""Run production panel bus and panel protocol against a virtual SPI and BUSY pin."""
from pathlib import Path
import tempfile
import subprocess

root=Path(__file__).resolve().parents[1]
app=root/'src/boards/tdeckmax/app'
src=(app/'EpdPanel.cpp').read_text()
bus=src[src.index('SemaphoreHandle_t panelEdge'):src.index('Gdeq031T10<PanelBus> display')]
assert src.index('initPanelEdge();') < src.index('xTaskCreatePinnedToCoreWithCaps')
assert 'LORA_IRQ, EPD_BUSY};' in (app/'PowerManager.cpp').read_text()
header=(app/'EpdPanel.h').read_text()
request=header[header.index('    bool wakeWhenDone('):header.index('    void setFrame(')]
finish=src[src.index('        p->busy_.store(false);'):src.index('    }\n}',src.index('        p->busy_.store(false);'))]
code=r'''
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <vector>
#include "Gdeq031T10.h"
#define IRAM_ATTR
#define pdMS_TO_TICKS(x) (x)
using gpio_num_t=int;
using BaseType_t=int;
using SemaphoreHandle_t=bool*;
enum {LOW=0,HIGH=1,EPD_BUSY=37,EPD_CS,EPD_DC,EPD_RST};
enum {ESP_OK=0,GPIO_INTR_DISABLE=0,GPIO_INTR_POSEDGE=1,pdFALSE=0,pdTRUE=1,MSBFIRST=1,SPI_MODE0=0};
struct {struct {bool int_ena;} pin[50];} GPIO;
uint32_t t,base,readyAt;
unsigned waits;
bool token,enabled,missing,noise,race,noLock,noSem,noRoute,noTrigger,noArm;
void (*isr)();
uint32_t millis(){return t;}
void delay(unsigned n){t+=n;}
void vTaskDelay(unsigned n){++waits;assert(n&&n<=2);t+=n;}
int digitalRead(int pin){assert(pin==EPD_BUSY);return t-base>=readyAt;}
void attachInterrupt(int pin,void (*f)(),int type){
 assert(pin==EPD_BUSY&&type==GPIO_INTR_DISABLE);GPIO.pin[pin].int_ena=!noRoute;isr=f;
}
int gpio_intr_enable(int pin){
 assert(pin==EPD_BUSY);
 if(noArm)return -1;
 if(race)t=base+readyAt;
 enabled=true;return ESP_OK;
}
void gpio_intr_disable(int pin){assert(pin==EPD_BUSY);enabled=false;}
int gpio_set_intr_type(int pin,int type){
 assert(!enabled&&pin==EPD_BUSY&&type==GPIO_INTR_POSEDGE);return noTrigger?-1:ESP_OK;
}
void portYIELD_FROM_ISR(){}
bool* xSemaphoreCreateBinary(){return noSem?nullptr:&token;}
void xSemaphoreGiveFromISR(bool* s,int* h){assert(enabled);*s=true;*h=pdTRUE;}
bool xSemaphoreTake(bool* s,uint32_t n){
 assert(enabled&&s&&n&&n<=16);++waits;
 if(!*s){
  if(noise){noise=false;++t;isr();}
  else if(!missing&&readyAt-(t-base)<=n){t=base+readyAt;isr();}
  else t+=n;
 }
 bool taken=*s;*s=false;return taken;
}
bool cs=true,dc=true,transaction;
void digitalWrite(int pin,bool value){
 if(pin==EPD_CS){assert(transaction&&cs!=value);cs=value;}
 else if(pin==EPD_DC)dc=value;
 else assert(pin==EPD_RST);
}
struct SharedSPILock{explicit SharedSPILock(unsigned n){assert(n==350);}bool locked(){return !noLock;}};
struct SPISettings{SPISettings(int f,int order,int mode){assert(f==4000000&&order==MSBFIRST&&mode==SPI_MODE0);}};
struct Spi {
 std::vector<uint8_t> sent;
 unsigned bulk=0,single=0,chunks=0;
 void beginTransaction(SPISettings){assert(cs&&!transaction);transaction=true;}
 void endTransaction(){assert(cs&&dc&&transaction);transaction=false;}
 void writeBytes(const uint8_t* v,size_t n){
  assert(transaction&&!cs&&dc&&n&&!(n%4)&&!(uintptr_t(v)%4));
  ++bulk;chunks+=(n+63)/64;sent.insert(sent.end(),v,v+n);
 }
 void transfer(uint8_t v){assert(transaction&&!cs);++single;sent.push_back(v);}
} SPI;
''' + bus + r'''
int wakes;
void wakeUI(){++wakes;}
struct Panel {
 std::atomic<void (*)()> completion_{nullptr};
 std::atomic<bool> busy_{false};
''' + request + r'''
 void done(){
  auto p=this;
''' + finish + r'''
 }
};
int main(){
 Panel job;
 assert(!job.wakeWhenDone(wakeUI));
 job.busy_=true;job.done();assert(!wakes);
 job.busy_=true;
 assert(job.wakeWhenDone(wakeUI)&&job.wakeWhenDone(wakeUI));
 job.done();assert(wakes==1 && !job.busy_ && !job.completion_);
 assert(!job.wakeWhenDone(wakeUI));
 job.busy_=true;job.done();assert(wakes==1);
 PanelBus bus;
 for(int mode=0;mode<8;++mode){
  noSem=mode==1;noRoute=mode==2;noTrigger=mode==3;noArm=mode==4;
  missing=mode==5;race=mode==6;
  initPanelEdge();
  for(uint32_t start:{0u,UINT32_MAX-42})for(unsigned at:{0u,1u,2u,17u,705u,1999u,2000u,2001u,12001u}){
   base=t=start;readyAt=at;waits=0;token=noise=mode==7;
   if(race&&at>2000)continue;
   assert(bus.waitReady(2000)==(at<=2000));
   assert(!enabled&&t-base<=2000);
   if(mode==0&&at==705)assert(t-base==705&&waits==44);
   if(missing&&at==705)assert(t-base-at<16);
  }
  noSem=noRoute=noTrigger=noArm=missing=race=noise=token=false;
  edgeReady=false;
 }
 alignas(4) uint8_t data[9604];
 for(unsigned i=0;i<sizeof(data);i++)data[i]=uint8_t(i*17);
 assert(!bus.write(true,nullptr,1)&&!bus.write(true,data,0)&&!bus.write(true,data,9601));
 noLock=true;assert(!bus.write(true,data,9600));noLock=false;
 for(unsigned offset=0;offset<4;offset++)for(size_t n=1;n<=9600;n++){
   SPI.sent.clear();
   assert(bus.write(true,data+offset,n));
   assert(SPI.sent.size()==n&&std::equal(SPI.sent.begin(),SPI.sent.end(),data+offset));
   assert(cs&&dc&&!transaction);
 }
 SPI={};readyAt=0;
 Gdeq031T10<PanelBus> panel;
 std::vector<uint8_t> frame(240*320);
 assert(panel.refresh(frame.data(),true,0,0,239,319));
 assert(SPI.bulk==3&&SPI.chunks==450&&SPI.sent.size()==28800+SPI.single);
 printf("panel PASS 38400 buffers, busy guards, full refresh: %u byte commands/data + 3 image calls (450 FIFO chunks)\n",SPI.single);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)
    (path/'bus.cpp').write_text(code)
    for name,file in [('bus',path/'bus.cpp'),('panel',root/'tests/host/test_epaper.cpp')]:
        subprocess.run(['g++','-std=c++17','-O1','-fsanitize=address,undefined','-no-pie',
                        '-fno-sanitize-recover=all','-I',str(app),str(file),'-o',name],cwd=path,check=True)
        subprocess.run([str(path/name)],check=True,cwd=path,timeout=60)
