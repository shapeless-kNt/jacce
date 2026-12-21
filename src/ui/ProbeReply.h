#pragma once
#include <cstdint>
#include <cstring>
#include <cstddef>
namespace jacce::probe {
enum class Reply { Ignore, Echo, Hop, Unreachable };
inline size_t ipHeader(const uint8_t* p,size_t n){
 if(n<20||(p[0]>>4)!=4||p[9]!=1||(p[6]&31)||p[7])return 0;
 size_t len=(p[0]&15)*4;
 return len>=20&&len+8<=n?len:0;
}
// Errors quote the original IPv4 header and at least eight bytes of ICMP.
inline Reply match(const uint8_t* p,size_t n,const void* dest,const uint8_t* request){
 size_t off=ipHeader(p,n);
 if(!off)return Reply::Ignore;
 const auto* icmp=p+off;
 if(icmp[0]==0&&icmp[1]==0&&!memcmp(p+12,dest,4)&&!memcmp(icmp+4,request+4,4))
  return Reply::Echo;
 if(icmp[0]!=3&&(icmp[0]!=11||icmp[1]!=0))return Reply::Ignore;
 const auto* original=icmp+8;
 size_t inner=ipHeader(original,n-off-8);
 if(!inner||memcmp(original+16,dest,4)||original[inner]!=8||
    memcmp(original+inner+4,request+4,4))return Reply::Ignore;
 return icmp[0]==11?Reply::Hop:Reply::Unreachable;
}
}
