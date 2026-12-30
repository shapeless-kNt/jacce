#pragma once
#include <cstddef>
#include <cstdint>
namespace jacce::utility {
enum class Mode : unsigned {Play,Stream,Record,Fetch,Copy,AlarmPlay,Ping,Trace,Count};
constexpr unsigned jobCount=unsigned(Mode::Count);
constexpr bool audioJob(unsigned i){return i<=2||i==5;}
constexpr bool networkJob(unsigned i){return i==1||i==3||i==6||i==7;}
// A request can be stamped by millis() after the current frame sampled now.
// Both the frame delay and network timeouts are shorter than half a tick cycle.
constexpr bool networkTimedOut(uint32_t now,uint32_t requested,int32_t timeoutMs){
 return int32_t(now-requested)>=timeoutMs;
}
constexpr unsigned priority(unsigned i){return i==2?5:audioJob(i)?4:1;}
constexpr unsigned mixPriority=7;
constexpr unsigned samples=160;
inline void mix(int16_t* out,const int16_t* a,const int16_t* b,const int16_t* alarm){
 for(unsigned n=0;n<samples;n++){
  if(alarm)out[n]=alarm[n];
  else if(a&&b)out[n]=int16_t((int32_t(a[n])+int32_t(b[n]))/2);
  else out[n]=a?a[n]:b?b[n]:0;
 }
}
}
