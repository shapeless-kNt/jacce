#pragma once
#include <cstdint>
#include <string>
#include "VoiceNote.h"
namespace jacce::utility {
struct VoiceSpace {
 uint64_t internal=0,sd=0;
 uint64_t bytes(unsigned dest)const{return dest==1?internal:dest==2?sd:internal+sd;}
 static std::string minutes(uint64_t bytes){
  if(!bytes)return "—";
  const auto secs=bytes/note::rate;
  return secs<60?(secs?std::to_string(secs)+" s":"<1 s"):std::to_string(secs/60)+" min "+std::to_string(secs%60)+" s";
 }
};
}
