#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
namespace jacce::utility {
inline uint64_t saturatingAdd(uint64_t a,uint64_t b){return UINT64_MAX-a<b?UINT64_MAX:a+b;}
struct Bytes {
 uint64_t rx=0,tx=0;
 uint64_t total()const{return saturatingAdd(rx,tx);}
 void add(Bytes b){rx=saturatingAdd(rx,b.rx);tx=saturatingAdd(tx,b.tx);}
};

struct DataUsage {
 uint32_t version=1,monthKey=0;
 Bytes lifetime,month,trip,unassigned;
 bool valid()const{return version==1&&(!monthKey||(monthKey>=202301&&monthKey<=209912&&monthKey%100>=1&&monthKey%100<=12));}
 bool update(Bytes delta,uint32_t key){
  if(!delta.rx && !delta.tx && key==monthKey && !unassigned.rx && !unassigned.tx)return false;
  bool changed=delta.total()!=0;
  if(key>=202301&&key<=209912&&key%100>=1&&key%100<=12&&key>monthKey){
   month=unassigned;unassigned={};monthKey=key;changed=true;
  }
  lifetime.add(delta);trip.add(delta);
  if(key&&key==monthKey){month.add(unassigned);if(unassigned.total())changed=true;unassigned={};month.add(delta);}else unassigned.add(delta);
  return changed;
 }
};
inline std::string byteCount(uint64_t n){
 const char* units[]={"B","KiB","MiB","GiB","TiB","PiB","EiB"};
 unsigned i=0;double v=double(n);while(v>=1024&&i<6){v/=1024;++i;}
 char b[48];if(!i)std::snprintf(b,sizeof b,"%llu B",(unsigned long long)n);else std::snprintf(b,sizeof b,"%.2f %s",v,units[i]);return b;
}
struct StreamInfo {
 std::string title,station,genre,description,url,contentType,bitrate,sampleRate;
 uint64_t bytes=0;
};
}
