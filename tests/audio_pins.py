"""Run the board's I2S idle hook against simulated ESP32-S3 pad registers."""
from pathlib import Path
import tempfile,subprocess
s=(Path(__file__).resolve().parents[1]/'src/boards/tdeckmax/audio/AudioDevice.cpp').read_text()
hook=s[s.index('void idleAudioPins'):s.index('void closeChannel')]
assert s.count('idleAudioPins(false);')==1 and s.count('idleAudioPins(true);')==2
assert s.index('idleAudioPins(false);') < s.index('i2s_channel_init_std_mode(')
assert 'idleAudioPins(true);\n    codecRest.release(this' in s
assert 'idleAudioPins(true);\n    codecRest.release(nullptr' in s
code=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
using gpio_num_t=int;
enum {ES8311_MCLK=38,ES8311_SCLK=39,ES8311_LRCK=18,ES8311_I2S_TX=40,ES8311_I2S_RX=17,
      IO_MUX_GPIO17_REG=17,IO_MUX_GPIO18_REG=18,IO_MUX_GPIO38_REG=38,IO_MUX_GPIO39_REG=39,IO_MUX_GPIO40_REG=40,
      FUN_PD=128,FUN_PU=256,SLP_PD=4,SLP_PU=8,SLP_OE=1,GPIO_ENABLE_REG=50,GPIO_ENABLE1_REG=51,
      GPIO_FLOATING=0,GPIO_PULLDOWN_ONLY=128,ESP_OK=0};
unsigned regs[52],calls=0,fail=0;
unsigned REG_READ(int i){return regs[i];}
int put(int p,int mode,unsigned shift){
 assert(p==17||p==18||p==38||p==39||p==40);
 assert(mode==0||mode==128);
 if(++calls==fail)return -1;
 regs[p]=(regs[p]&~(384u>>shift))|(unsigned(mode)>>shift);
 return 0;
}
int gpio_set_pull_mode(int p,int mode){return put(p,mode,0);}
int gpio_sleep_set_pull_mode(int p,int mode){return put(p,mode,5);}
'''+hook+r'''
int main(){
 constexpr int pins[]={38,39,18,40,17};
 for(auto p:pins) regs[p]=2562;
 for(unsigned mask=0;mask<32;mask++){
  for(unsigned flag:{0u,1u,4u,8u,128u,256u}){
   regs[50]=regs[51]=calls=0;
   for(int i=0;i<5;i++){
    auto p=pins[i];regs[p]=2562;
    if(mask&(1u<<i)){
     if(flag)regs[p]|=flag;
     else regs[50+(p>=32)]|=1u<<(p%32);
    }
   }
   idleAudioPins(true);unsigned count=calls;
   idleAudioPins(true);assert(count==calls);
   for(int i=0;i<5;i++)assert(regs[pins[i]]==((mask&(1u<<i))?(2562u|flag):2694u));
   idleAudioPins(false);assert(calls==2*count);
   idleAudioPins(false);assert(calls==2*count);
   for(int i=0;i<5;i++)assert(regs[pins[i]]==(2562u|((mask&(1u<<i))?flag:0u)));
  }
 }
 regs[50]=regs[51]=0;
 for(unsigned n=1;n<=20;n++){
  for(int p:pins)regs[p]=2562;
  calls=0;fail=n;
  idleAudioPins(true);idleAudioPins(false);idleAudioPins(false);
  for(int p:pins)assert(regs[p]==2562);
 }
 calls=fail=0;idleAudioPins(true);
 regs[17]=2562|FUN_PU|SLP_PU;
 idleAudioPins(false);
 assert(regs[17]==(2562|FUN_PU|SLP_PU));
 puts("I2S pads: 192 configurations, 20 failed writes and external change passed");
}
'''
with tempfile.TemporaryDirectory() as d:
 exe=d+'/test'
 subprocess.run(['g++','-std=c++17','-Wall','-Werror','-fsanitize=address,undefined','-no-pie','-x','c++','-','-o',exe],input=code,text=True,check=True)
 subprocess.run([exe],check=True)
