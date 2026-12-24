#pragma once
#include <cstdint>
namespace jacce::ui {
struct RetryWindow {
 uint32_t first=0,last=0;
 bool pending=false;
 void reset(){pending=false;}
 void lost(uint32_t now){if(!pending){pending=true;first=last=now;}}
 bool expired(uint32_t now)const{return pending&&uint32_t(now-first)>=900000u;}
 bool due(uint32_t now){
  if(!pending||expired(now)||uint32_t(now-last)<3000u)return false;
  last=now;return true;
 }
};
}
