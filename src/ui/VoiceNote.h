#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
namespace jacce::note {
constexpr uint32_t rate=8000, headerSize=24, block=160;
inline uint32_t be(const uint8_t* p){
 return uint32_t(p[0])<<24 | uint32_t(p[1])<<16 | uint32_t(p[2])<<8 | p[3];
}
inline void put(uint8_t* p,uint32_t v){
 for(unsigned i=0;i<4;i++)p[i]=uint8_t(v>>(24-i*8));
}
inline void header(uint8_t* p,uint32_t bytes){
 std::memcpy(p,".snd",4);put(p+4,headerSize);put(p+8,bytes);
 put(p+12,1);put(p+16,rate);put(p+20,1);
}
inline bool parse(const uint8_t* p,uint32_t size,uint32_t& offset,uint32_t& bytes){
 if(size<headerSize||std::memcmp(p,".snd",4)||be(p+12)!=1||be(p+16)!=rate||be(p+20)!=1)return false;
 offset=be(p+4);bytes=be(p+8);
 if(offset<headerSize||offset>=size)return false;
 if(bytes==UINT32_MAX)bytes=size-offset;
 return bytes && bytes<=size-offset;
}
inline int16_t decode(uint8_t code){
 const uint8_t v=uint8_t(~code);
 const int value=(((v&15)*8+132)<<((v>>4)&7))-132;
 return int16_t(v&128?-value:value);
}
// Fallback for an unexpected I2S DMA layout. Same G.711 bitstream.
inline uint8_t encode(int16_t sample){
 int v=std::min(32635,sample<0?-int(sample):int(sample))+132;
 int exponent=0;
 while(v>=256){++exponent;v>>=1;}
 return uint8_t((sample<0?0x7f:0xff)^((exponent<<4)|((v>>3)&15)));
}
// The decoder has 100 ms of lookahead. Reduce gain before a loud block,
// then recover gradually. Work in Q8, independently of master volume.
struct SpeechLevel {
 int gain=0;
 void apply(int16_t* pcm,unsigned count){
  int peak=1;
  for(unsigned i=0;i<count;++i){
   const int s=pcm[i];
   peak=std::max(peak,s<0?-s:s);
  }
  const int limit=std::min(16*256,26000*256/peak);
  if(!gain||limit<gain)gain=limit;
  const int start=gain;
  // Do not turn up the room tone during pauses.
  if(peak>=128)gain=std::min(limit,gain+gain/5);
  for(unsigned i=0;i<count;++i){
   const int g=start+(gain-start)*int(i+1)/int(count);
   pcm[i]=int16_t(int(pcm[i])*g/256);
  }
 }
};
inline uint32_t jump(uint32_t frame,int seconds,uint32_t count){
 return uint32_t(std::clamp<int64_t>(int64_t(frame)+int64_t(seconds)*50,0,count?count-1:0));
}
struct State {uint32_t frame=0,count=0;bool paused=false;};
}
