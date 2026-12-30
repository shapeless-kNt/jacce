"""SD transaction lifetime, EPD indication and SPI release order."""
from pathlib import Path
import tempfile, sys, subprocess

src=Path(__file__).resolve().parents[1]/'src'
driver=''
if len(sys.argv)>1:
    source=Path(sys.argv[1]).read_text()
    start=source.index('struct AcquireSPI {')
    driver=source[start:source.index('\n};',start)+3]
    assert driver.count('jacce::power::sd::begin();')==2
    assert driver.count('jacce::power::sd::end();')==1
    driver='#define CHECK_DRIVER\n'+driver
code=r"""
#include <cassert>
#include "power/SdActivity.h"
using namespace jacce::power::sd;
int step;
constexpr int MSBFIRST=1,SPI_MODE0=0,HIGH=1;
struct SPISettings{SPISettings(int,int,int){}};
struct Spi {
 void beginTransaction(SPISettings){assert(step==0);step=1;}
 void transfer(int x){assert(step==2 && x==255);step=3;}
 void endTransaction(){assert(step==3 && event==Released);step=4;}
};
void digitalWrite(int pin,int v){assert(pin==48 && v==HIGH && step==1);step=2;}
struct ardu_sdcard_t{Spi* spi;int ssPin,frequency;};
"""+driver+r"""
int main(){
 Indicator ui;
 assert(ui.glyph(false)==0xe12b && ui.glyph(true)==0xe169);
 assert(!ui.update(0,true));
 begin();
 assert(ui.update(1,true) && ui.glyph(true)==0xe12a);
 assert(!ui.update(9000,true) && ui.visible);
 end();
 assert(!ui.update(9100,true));
 for(unsigned t=9101;t<10600;++t)assert(!ui.update(t,true));
 assert(ui.update(10600,true) && !ui.visible);
 begin();end();
 assert(ui.update(UINT32_MAX-200,true));
 assert(!ui.update(1298,true) && ui.visible);
 assert(ui.update(1299,true) && !ui.visible);
 for(unsigned i=0;i<10000;++i){
  begin();end();
  assert(ui.update(i,true)==(i==0));
 }
 assert(ui.update(10001,false));
 begin();end();
 assert(!ui.update(11000,false));
 assert(!ui.update(11001,true) && !ui.visible);
#ifdef CHECK_DRIVER
 Spi spi;
 ardu_sdcard_t card{&spi,48,16000000};
 {AcquireSPI guard(&card);assert(step==1 && event==Selected);}
 assert(step==4);
 step=0;
 {AcquireSPI guard(&card,400000);assert(step==1 && event==Selected);}
 assert(step==4);
#endif
}
"""
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'sd.cpp'
    p.write_text(code)
    subprocess.run(['g++','-std=c++17','-I'+str(src),str(p),'-o',str(p.with_suffix(''))],check=True)
    subprocess.run([str(p.with_suffix(''))],check=True,timeout=10)
print('SD icon: busy, brief, rollover, burst, sleep PASS', 'driver CS/clock order PASS' if driver else '')
