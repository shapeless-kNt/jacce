#pragma once
#include "ui/CallRecording.h"
#include <mbedtls/gcm.h>
#include <mbedtls/md.h>
#include <mbedtls/platform_util.h>
#include <cstring>
namespace jacce::calls {
// JCR1. A distinct AES key per random 128-bit file id. Never append or
// overwrite a record. Block 0 authenticates the expected length and metadata.
struct Metadata {
 uint32_t version=1,bytes=0,seconds=0,rate=0,offset=0,samples=0;
 int64_t time=0;
 uint8_t incoming=0,amr=0,channels=0;
 char number[33]{};
 bool valid()const{
  // 2 denotes a recovered segment without original call metadata.
  return version==1&&bytes&&bytes<=4194304&&seconds<86400&&
    (incoming<=1||(incoming==2&&!time&&!number[0]))&&amr<=1&&!number[32]&&
    (amr||(channels>=1&&channels<=2&&rate>=8000&&rate<=48000&&offset>=44&&offset<bytes&&samples&&samples<=bytes-offset));
 }
};
struct Blocks {
 static constexpr unsigned block=1024,tag=16;
 mbedtls_gcm_context g;
 uint32_t next=0;
 bool ready=false;
 Blocks(){mbedtls_gcm_init(&g);}
 Blocks(const Blocks&)=delete;
 ~Blocks(){mbedtls_gcm_free(&g);}
 bool init(const uint8_t* master,const std::string& id){
  if(ready||!validId(id))return false;
  uint8_t sub[32];const auto* md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  ready=md&&!mbedtls_md_hmac(md,master,32,(const unsigned char*)id.data(),id.size(),sub)&&
    !mbedtls_gcm_setkey(&g,MBEDTLS_CIPHER_ID_AES,sub,256);
  mbedtls_platform_zeroize(sub,sizeof sub);
  return ready;
 }
 bool crypt(bool write,uint8_t* plain,uint8_t* cipher,unsigned n){
  if(!ready||!n||n>block||next>4096)return false;
  uint8_t nonce[12]={'J','C','R',1};
  for(unsigned i=0;i<4;i++)nonce[11-i]=uint8_t(next>>(8*i));
  ++next;
  int rc=write?mbedtls_gcm_crypt_and_tag(&g,MBEDTLS_GCM_ENCRYPT,n,nonce,12,nullptr,0,plain,cipher,tag,cipher+n):
    mbedtls_gcm_auth_decrypt(&g,n,nonce,12,nullptr,0,cipher+n,tag,cipher,plain);
  if(rc){ready=false;mbedtls_platform_zeroize(plain,n);}
  return !rc;
 }
 static uint32_t size(uint32_t n){return sizeof(Metadata)+tag+n+((n+block-1)/block)*tag;}
};
}
