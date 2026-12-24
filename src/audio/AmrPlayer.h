#pragma once
#include <interf_dec.h>
#include <cstdint>
#include <cstring>
namespace jacce::audio {
// 3GPP AMR-NB storage frames, one mono 20 ms frame per record.
class AmrPlayer {
 void* decoder=nullptr;
 uint8_t frame[32]{};
 int16_t pcm[160]{};
 unsigned header=0,used=0,need=0;
 bool decoded=false;
public:
 AmrPlayer()=default;
 AmrPlayer(const AmrPlayer&)=delete;
 ~AmrPlayer(){
  if(decoder)Decoder_Interface_exit(decoder);
  for(volatile auto& x:pcm)x=0;
  for(volatile auto& x:frame)x=0;
 }
 template<class Feed> bool push(const uint8_t* p,unsigned n,Feed& feed){
  static constexpr uint8_t sizes[]={13,14,16,18,20,21,27,32,6,0,0,0,0,0,0,1};
  for(unsigned i=0;i<n;++i){
   const uint8_t b=p[i];
   if(header<6){
    if(b!="#!AMR\n"[header++])return false;
    continue;
   }
   if(!used){
    need=sizes[(b>>3)&15];
    if(!need||(b&0x83))return false;
    memset(frame,0,sizeof frame);
   }
   frame[used++]=b;
   if(used==need){
    if(!decoder)decoder=Decoder_Interface_init();
    if(!decoder)return false;
    Decoder_Interface_Decode(decoder,frame,pcm,(frame[0]&4)==0);
    if(!feed(pcm,160,1,8000))return false;
    used=0;decoded=true;
   }
  }
  return true;
 }
 bool done()const{return decoded&&!used;}
};
}
