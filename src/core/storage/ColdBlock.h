#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <algorithm>
#include <vector>

// Single independently readable LZ block. Little endian size and checksum,
// 1..128 literal bytes or a 3..130 byte backward match. No external dictionary.
namespace jacce::cold {
inline bool old(uint64_t stamp,uint64_t now){
 return stamp>=1577836800ull&&now>stamp&&now-stamp>86400;
}
inline uint32_t checksum(const std::string& data){
 uint32_t v=2166136261u;
 for(unsigned char c:data)v=(v^c)*16777619u;
 return v;
}
inline bool packed(const void* bytes,size_t size){
 return size>=10&&!memcmp(bytes,"JZ01",4);
}
inline std::string pack(const std::string& in){
 if(in.size()<16||in.size()>65535)return in;
 std::vector<uint16_t> dict(in.size()<1024?256:2048,65535);
 std::string out="JZ01";
 auto coldWord=[&](uint32_t x){out+=char(x);out+=char(x>>8);};
 coldWord(in.size());auto sum=checksum(in);coldWord(sum);coldWord(sum>>16);
 size_t start=0;
 auto literals=[&](size_t end){
  while(start<end){
   size_t n=std::min<size_t>(128,end-start);
   out+=char(n-1);out.append(in,start,n);start+=n;
  }
 };
 for(size_t i=0;i+3<in.size();){
  const auto* p=reinterpret_cast<const unsigned char*>(in.data()+i);
  auto& at=dict[((p[0]*251u+p[1])*251u+p[2])&(dict.size()-1)];
  size_t prev=at;at=uint16_t(i);
  size_t n=0;
  if(prev<i)while(n<130&&i+n<in.size()&&in[prev+n]==in[i+n])++n;
  if(n<4){++i;continue;}
  literals(i);out+=char(128+n-3);coldWord(i-prev);i+=n;start=i;
 }
 literals(in.size());return out.size()<in.size()?out:in;
}
inline bool unpack(const std::string& src,std::string& result,size_t limit){
 if(!packed(src.data(),src.size()))return false;
 auto* p=reinterpret_cast<const uint8_t*>(src.data());
 auto coldWord=[&](size_t i){return unsigned(p[i])|(unsigned(p[i+1])<<8);};
 const size_t size=coldWord(4);
 if(!size||size>limit)return false;
 std::string out;out.reserve(size);
 for(size_t i=10;i<src.size();){
  unsigned c=p[i++],n=(c&127)+(c<128?1:3);
  if(out.size()+n>size)return false;
  if(c<128){
   if(i+n>src.size())return false;
   out.append(src,i,n);i+=n;
  }else{
   if(i+2>src.size())return false;
   unsigned delta=coldWord(i);i+=2;
   if(!delta||delta>out.size())return false;
   while(n--)out+=out[out.size()-delta];
  }
 }
 if(out.size()!=size||checksum(out)!=(coldWord(6)|(coldWord(8)<<16)))return false;
 result.swap(out);return true;
}
}
