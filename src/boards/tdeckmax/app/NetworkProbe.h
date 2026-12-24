#pragma once
#include "ui/ProbeReply.h"
#include "ui/UtilityCore.h"
#include <atomic>
#include <lwip/netdb.h>
#include <lwip/sockets.h>
#include <esp_timer.h>
#include <esp_random.h>
#include <cerrno>
#include <cstdio>

namespace jacce::probe {
using utility::Error;
template<class Publish> inline Error run(const std::string& host,const std::string& iface,bool trace,
                 const std::atomic<bool>& cancel,Publish publish){
 addrinfo hints{},*answer=nullptr;
 hints.ai_family=AF_INET;
 if(getaddrinfo(host.c_str(),nullptr,&hints,&answer)||!answer)return Error::Dns;
 sockaddr_in dst=*reinterpret_cast<sockaddr_in*>(answer->ai_addr);
 freeaddrinfo(answer);
 if(cancel)return Error::None;
 const uint32_t ip=ntohl(dst.sin_addr.s_addr);
 if(!ip||ip>=0xe0000000u)return Error::Dns;
 struct Socket {int fd;~Socket(){if(fd>=0)close(fd);}} sock{socket(AF_INET,SOCK_RAW,IPPROTO_ICMP)};
 int fd=sock.fd;
 ifreq route{};
 if(fd<0||iface.empty()||iface.size()>=sizeof(route.ifr_name))return Error::ProbeSocket;
 memcpy(route.ifr_name,iface.data(),iface.size());
 timeval timeout{0,150000};
 if(setsockopt(fd,SOL_SOCKET,SO_BINDTODEVICE,&route,sizeof route)||
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout))return Error::ProbeSocket;
 char addr[16]{},line[96];
 inet_ntop(AF_INET,&dst.sin_addr,addr,sizeof addr);
 snprintf(line,sizeof line,"%s   IPv4\n",addr);publish(line);
 const unsigned id=(esp_random()&32767)|(trace?32768:0);
 unsigned received=0,sent=0;
 int64_t total=0,low=INT64_MAX,high=0;
 for(unsigned i=1;i<=(trace?30u:5u)&&!cancel;++i){
  int ttl=trace?i:64;
  if(setsockopt(fd,IPPROTO_IP,IP_TTL,&ttl,sizeof ttl))return Error::ProbeSocket;
  uint8_t packet[32]={8,0,0,0,uint8_t(id>>8),uint8_t(id),0,uint8_t(i)};
  unsigned sum=0x800+id+i;
  sum=(sum&65535)+(sum>>16);
  packet[2]=uint8_t(~sum>>8);packet[3]=uint8_t(~sum);
  auto start=esp_timer_get_time();
  if(sendto(fd,packet,sizeof packet,0,reinterpret_cast<sockaddr*>(&dst),sizeof dst)!=sizeof packet)
   return Error::NetworkTimeout;
  ++sent;
  Reply reply=Reply::Ignore;
  uint8_t buf[256];
  while(!cancel&&esp_timer_get_time()-start<1800000){
   int n=recv(fd,buf,sizeof buf,0);
   if(n<0){
    if(errno==EAGAIN||errno==EINTR||errno==ETIMEDOUT)continue;
    return Error::NetworkTimeout;
   }
   reply=match(buf,n,&dst.sin_addr,packet);
   if(reply!=Reply::Ignore)break;
  }
  if(cancel)return Error::None;
  int64_t us=esp_timer_get_time()-start;
  if(reply==Reply::Ignore)snprintf(line,sizeof line,"%02u   *\n",i);
  else{
   inet_ntop(AF_INET,buf+12,addr,sizeof addr);
   snprintf(line,sizeof line,"%02u  %s  %.1f ms%s\n",i,addr,us/1000.,
     reply==Reply::Unreachable?" !":reply==Reply::Echo?" OK":"");
   if(reply==Reply::Echo){
    ++received;total+=us;if(us<low)low=us;if(us>high)high=us;
   }
  }
  publish(line);
  if(reply==Reply::Unreachable||(trace&&reply==Reply::Echo))break;
  if(!trace&&i<5)while(!cancel&&esp_timer_get_time()-start<1000000)vTaskDelay(pdMS_TO_TICKS(50));
 }
 if(!trace&&sent&&!cancel){
  snprintf(line,sizeof line,"RX/TX %u/%u   loss %u%%\n",received,sent,100*(sent-received)/sent);
  publish(line);
  if(received){
   snprintf(line,sizeof line,"min/avg/max  %.1f/%.1f/%.1f ms\n",low/1000.,total/1000./received,high/1000.);
   publish(line);
  }
 }
 return Error::None;
}
}
