"""Exercise the actual ES8311 bus functions and recovery state machine."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src'
board=src/'boards/tdeckmax'
s=(board/'audio/AudioDevice.cpp').read_text()
code=r"""
#include <cassert>
#include <cstdio>
#include "audio/CodecRest.h"
using handheld::voice::CodecRest;
unsigned now,depth;
uint32_t millis(){return now;}
namespace jacce::hal {
 struct I2cGuard {
  I2cGuard(){assert(!depth++);}
  ~I2cGuard(){assert(!--depth);}
 };
}
constexpr uint8_t ES8311_I2C_ADDR=0x18;
struct {
 bool open=false,reading=false;
 unsigned pos=0,reads=0,tx=0,drop=0;
 uint8_t command=0,value=0,regs[256]{};
 bool nack=false,shortRead=false,ignoreDac=false;
 void beginTransmission(uint8_t addr){
  assert(depth && addr==ES8311_I2C_ADDR && !open && !reading);
  open=true;pos=0;++tx;
 }
 size_t write(uint8_t v){
  assert(depth && open);
  if(++pos==drop)return 0;
  if(pos==1)command=v;
  else value=v;
  return 1;
 }
 int endTransmission(bool stop=true){
  assert(depth && open);open=false;
  if(nack)return 3;
  if(!stop){assert(pos==1);reading=true;}
  else if(pos==2 && !drop && !(ignoreDac && command==0x12))regs[command]=value;
  return 0;
 }
 int requestFrom(uint8_t addr,uint8_t len){
  assert(depth && reading && addr==ES8311_I2C_ADDR && len==1);
  ++reads;reading=false;
  return !shortRead;
 }
 int read(){assert(depth && !reading);return regs[command];}
} Wire;
"""+s[s.index('bool reg('):s.index('bool codec(')]+s[s.index('CodecRest codecRest'):s.index('void idleAudioPins')]+r"""
int main(){
 Wire.drop=1;
 assert(!reg(1,2) && readCodecRegister(1)<0);
 Wire.drop=2;assert(!reg(1,2));
 Wire.drop=0;Wire.nack=true;
 assert(!reg(1,2) && readCodecRegister(1)<0);
 Wire.nack=false;
 Wire.ignoreDac=true;
 auto start=Wire.tx;
 codecRest.release(nullptr,reg,millis);
 assert(Wire.tx==start+19 && Wire.reads==4 && !Wire.regs[0x12]);
 Wire.ignoreDac=false;now=1000;
 auto step=[](){codecRest.service(codecPresent,reg,millis);};
 step();
 assert(Wire.tx==start+39 && Wire.reads==8 && Wire.regs[0x12]==2);
 start=Wire.tx;
 for(int i=0;i<10000;++i){now+=100;step();}
 assert(Wire.tx==start);
 int stream;
 assert(codecRest.claim(&stream));
 Wire.shortRead=true;
 codecRest.release(&stream,reg,millis);
 assert(Wire.tx==start+16);
 now+=1000;step();
 assert(Wire.tx==start+17);
 Wire.shortRead=false;
 assert(codecRest.claim(&stream));
 now+=60000;step();
 assert(Wire.tx==start+17 && codecRest.owns(&stream));
 codecRest.release(&stream,reg,millis);
 assert(Wire.tx==start+36 && !Wire.open && !Wire.reading && !depth);
 puts("PASS short writes, NACK, ignored DAC, 10000 idle passes, short read, deferred read only, stream handoff");
}
"""
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'audio.cpp'
 p.write_text(code)
 exe=p.with_suffix('')
 subprocess.run(['g++','-std=c++17','-I'+str(src),'-I'+str(board),'-Wall','-Werror','-fsanitize=address,undefined','-no-pie',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True,timeout=10)
