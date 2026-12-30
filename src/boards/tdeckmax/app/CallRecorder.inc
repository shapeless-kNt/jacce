#include "app/BackupState.h"

namespace jacce::fw::rec {
using phonejournal::wipe;
using namespace jacce::calls;
static bool randomBytes(uint8_t* b,size_t n){
 auto* r=entropy::global();return r&&r->fill(b,n)==entropy::Entropy::Status::Ok;
}
struct Key{
 uint8_t bytes[32]{};
 ~Key(){wipe(bytes,sizeof bytes);}
 bool load(bool create){
  Preferences p;if(!p.begin("jacce_rec",!create))return false;
  if(p.isKey("key"))return p.getBytes("key",bytes,32)==32;
  return create&&!p.isKey("policy")&&randomBytes(bytes,32)&&p.putBytes("key",bytes,32)==32;
 }
};
static std::string currentBuild(){
 return {reinterpret_cast<const char*>(esp_app_get_description()->app_elf_sha256),32};
}
static std::string policyContext(const std::string& build,bool suspended){
 // Keep the original AAD for grants made by this exact application image.
 return (suspended?"call-policy/suspended/1":"call-policy/1")+build;
}
static bool readPolicy(const Key& key,const std::string& line,backupstate::Recording& record,bool& suspended){
 suspended=!phonejournal::open(key.bytes,policyContext(record.build,false),line,record.policy);
 if(suspended&&!phonejournal::open(key.bytes,policyContext(record.build,true),line,record.policy))return false;
 return record.valid();
}
static bool storePolicy(Preferences& p,const Key& key,const backupstate::Recording& record,bool suspended){
 uint8_t nonce[12];
 std::string line;
 return record.valid()&&randomBytes(nonce,sizeof nonce)&&
  phonejournal::seal(key.bytes,nonce,policyContext(record.build,suspended),record.policy,line)&&
  line.size()<=3900&&p.putString("policy",line.c_str())==line.size()&&
  line==p.getString("policy","").c_str();
}
static bool loadPolicy(Policy& policy,backupstate::Recording& record){
 Key k;
 Preferences p;
 if(!k.load(false)||!p.begin("jacce_rec",true))return false;
 record.build=currentBuild();
 bool suspended;
 if(!readPolicy(k,p.getString("policy","").c_str(),record,suspended))return false;
 policy=Policy::decode(record.policy);
 // Keep migrated policies suspended across subsequent imports,
 // even if the embedded CR1 settings are complete.
 if(suspended){policy.mode=0;policy.accepted=false;policy.confirm=true;}
 return true;
}
bool settings(Policy& policy,bool write){
 backupstate::Recording record;
 if(!write)return loadPolicy(policy,record);
 Key k;
 Preferences p;
 if(!policy.accepted||!k.load(true)||!p.begin("jacce_rec",false))return false;
 record.build=currentBuild();
 record.policy=policy.encode();
 return storePolicy(p,k,record,false);
}
// For records without a source build ID, use only the exact
// app_elf_sha256 descriptors of the released images. Reject
// version strings. This check is separate from ordinary unlock.
static bool historicalPolicy(backupstate::Recording& record){
 static constexpr char builds[][33]={
  // Order matches ORIGINALS followed by VARIANTS in scripts/update-app.py.
  "\xe4\x67\xfa\x06\xc2\x29\xb8\x4a\x7f\x52\x9b\x81\x16\x6c\x34\xb9\xec\x75\x8a\x1f\xd9\x22\x60\xf0\xa1\x1e\x44\x40\x72\xdf\xcf\x03",
  "\x78\xa8\xf6\x1d\xf8\xc9\x27\xd5\xa3\xdd\xe5\xa3\xa1\x15\x47\xec\x9e\x47\x21\xfb\x06\xe2\x5b\xd9\xc4\xdc\x67\xa7\x82\xdc\x54\x9b",
  "\xd0\x7f\x80\xc0\xb3\xad\x79\x23\x10\xa4\x4c\xcb\x23\x55\x1a\x4d\x4d\x03\xd5\x40\xa4\xbb\x89\x6f\x0a\xa4\x14\x73\x59\x87\xa3\x7b",
  "\x18\x89\xc2\xa9\xb8\xf2\x63\x18\x40\x3b\xb2\xd6\x63\x61\xa0\x6e\x1b\x06\xea\x86\xdc\xf5\xf4\x25\x86\xdf\x12\xc4\x2c\x9b\x6f\xbf",
  "\xb3\xe4\xc9\x34\x5f\x9e\xb0\xb5\xf0\x3f\xf6\x8f\xa2\x8a\xbf\x8e\x82\x04\x57\x15\xf6\x82\xaa\x6c\x4d\x1f\x79\x17\x03\x69\x75\x88",
  // app SHA-256 460c0c29ef0e6521cd9bad3f4cb7b7923f6227fe62e5b409e678241f14b3d81a.
  "\x11\xe2\xe1\x57\xa5\x15\x0c\x08\xaf\x90\x0f\x44\x15\xb2\x97\x01\x87\x2d\x39\x1f\xb6\xe4\x25\xd0\xe8\xd7\x6f\x78\x0b\xaa\x20\xb8",
  // app SHA-256 62a5fc9066bf74bbdc0a8c0d739d8f001cfdf809b5e2e563ab91d13708d0906d.
  "\x9a\x0f\xb8\x58\x59\x2f\xa3\xa8\x6d\xf0\xa1\x3d\xfa\x9b\x0b\x1c\x7d\x1d\xb0\x23\x06\x95\x83\x04\x95\x16\x1e\xde\xf4\xd6\xb4\x2b",
  // app SHA-256 8db867a11819fa5c15abe6f8a0c3f403cfe38a43cd0ad5fa3c477e21c1d5d017.
  "\x30\xe2\x43\xcc\xe9\xf2\xf6\x84\xce\x61\x78\x24\x10\x13\x1b\xbf\x93\x6f\xd5\xde\x6a\x79\x3a\xb5\x32\x21\x7f\xb5\xd6\x52\x29\x33",
  // app SHA-256 296c2e7a06620475e8d2d17bbeaf336ebbd99910f4f1071247ddc71a138b4895.
  "\xff\x01\x3d\x7f\x6e\x42\xbf\x54\x34\x16\x2d\xa2\x59\x72\xeb\xd2\x34\xa6\x7d\xc2\xe0\x0c\x07\xb6\x37\xdd\xc6\x5e\x16\xe6\xe7\x3e",
  // app SHA-256 65ca0afd045f4fab75af744ddea0125f0cc2610e0ea71fca78849473cb703093.
  "\xf1\x29\x29\x98\x27\x8c\x15\xf2\x8a\x29\x4b\xda\x9d\xa2\x44\x83\x16\x22\x3d\x3c\x4b\x60\xfd\x53\x2a\xa1\xcc\xfb\x74\x09\xbd\x1d",
  // app SHA-256 ce0632bcbb64cc5d0decdacb836e05956a05024e100c89cd247d0fb9d13071be.
  "\x5c\xae\x6d\xdf\x20\xdd\xeb\xfc\xc8\xd7\xcd\xff\xbf\x03\xea\x4d\x31\xd6\x83\x03\x95\x32\x1c\xa2\x4a\xfa\x52\x0f\x5e\x5d\xbe\xc3",
  // app SHA-256 cadf9082bc8671266d23f8dc1b5f3c18ec7f0888e98e15ef3b9123f665d20a11.
  "\xd3\xe3\xaf\x22\xb8\x80\x0a\xa0\xd1\xfc\x0c\x0a\x40\xc8\x51\x20\xb1\x42\x5c\x77\x77\xd2\xdb\xc0\x0b\x9c\x9f\xbe\x84\x69\x5e\x3c",
  // app SHA-256 3d87ef25701bdf0235c3fabb9c5a04f7724d4a0f3fda83dd630bf11b54fd1034.
  "\x2f\x7d\x77\x98\xbc\x55\xb9\x45\x78\xbd\x56\xac\x10\xd4\x87\x1f\x22\x22\x4e\x93\x5c\xce\xf1\xe1\x34\x25\x42\x79\xe5\xf1\xb5\x8f",
  // app SHA-256 c74d7ef6c73e7696739cf7d180f798298646699ab6ffa4a66b9bdb1c5d841468.
  "\xc0\x04\x4e\x1a\xbb\x82\xa0\xdc\x87\x97\x86\x7e\xc4\xfc\xe8\x7c\xc5\x8e\x73\x7f\xb1\x1b\x60\xb5\x17\xea\xd4\xc2\xd0\x38\x29\xe8",
  // app SHA-256 17cb895b3ed00f27090dc321737d2a26ab81ad855d1663f81e38b3c7e65d580c.
  "\x3f\x69\xbc\xad\x3d\x79\xa6\xff\x62\xda\x39\xd5\xb7\x49\x53\xd2\x43\xbd\x10\x47\x25\xa9\x16\xe5\xe3\x22\x41\xc9\x28\x95\x37\x16",
  // app SHA-256 8d155cda59c36858c4360dae8c9a6ed88b7c0e80c087d661c16977987d908b4a.
  "\xdb\xa3\x90\x9e\x95\xb2\x28\x2d\xa5\xd9\x52\x27\x84\xc6\x9c\x46\x5c\xf9\xc2\x87\xfd\x8c\x64\x6c\xf4\xb8\x6d\xa2\xfb\xb3\x26\x67",
  // app SHA-256 cd7fa0edae5bdcaeba89f5464ef4accfdbe2ede2c665bb63a96a62528b81feb0.
  "\x2d\xb6\x4f\x74\x79\x00\x84\xeb\x65\xfd\x97\x6d\xfd\x66\x92\x49\x92\x3d\x41\x09\xa8\x75\x82\x31\x8c\x0c\x57\x2b\xc7\x85\xee\x09",
  // app SHA-256 88401f1929a22839d0d22ded6be3296004518b09bcc68b52888da9ada379477f.
  "\xcf\x97\xa6\x11\x30\x69\x16\xd3\x05\x1c\xa9\xa1\xd5\xa5\x1b\xf6\x2f\x7d\xf1\x64\xe2\x04\xcb\xdf\xfd\x6f\xbc\x9c\x7f\xd4\x83\x0e",
  // app SHA-256 47d03780523bb08d3251ca6afda74432bbbbd3430ff032ef10a001d7a6af8bdf.
  "\x2d\x3a\x4b\xb2\xd0\xf5\x57\xac\x31\x30\x2e\x86\xe8\x1d\x4d\x5f\x80\x55\xe9\x55\xd6\x3c\x42\x24\x87\x26\x6f\xdb\x67\x5d\xbe\xbb",
  // app SHA-256 3b4cf2324fea0e2319bc7e35fbb1f19e0369a5eeb4bf71937383c30cce09eadc.
  "\x2c\xbf\x50\xac\xb8\x82\x97\x98\x94\x3d\x6e\x60\x9c\xb9\x01\xd8\x1a\x66\x73\xe6\x72\x51\xab\x5a\x98\xd2\xd6\x03\xd0\x63\xf3\x84",
  // app SHA-256 11433cf499b92b3cc69f8564e8f01b17ad0f5bffbd6aba7030b388cd24be9c37.
  "\x2a\x9a\x39\xda\xf6\x1f\xa5\x51\x0a\xa1\xa2\x3e\x2f\x44\xfc\x11\xbd\xb5\x3f\x10\x94\x80\xf9\xd5\x61\xc5\x7b\x17\x41\x8d\x7f\xd7",
  // app SHA-256 6577b94fcdf4bc3cd8faef8c34db69959e9dd9f517a83b79ba9322fe9e337c03.
  "\xb2\x0b\xa4\x71\x9e\x4b\x03\x4e\x51\xda\x0c\x73\x9a\x13\xb6\xeb\x41\x90\xff\x2a\x24\x04\xb5\x40\x49\x47\xc7\xd1\xa6\x59\xba\x87",
  // app SHA-256 db843ead2af690c7c411ed599cb3fb55155e583b55d00479bad6d833c49f5262.
  "\x72\x39\x6a\xd9\x95\x36\xa8\xe9\x96\x61\xd7\x6f\xf4\xc1\xd4\xaf\xeb\xbe\x16\x4b\xc0\x98\x56\xb2\x64\x94\x22\xf7\xf7\x7e\xd3\xd5",
  // app SHA-256 1dd5ffe2a98e20bf8c41a4a8ae109dee6cd1e3382562d581629db8332311d742.
  "\x34\xe4\xea\x8f\x73\x34\x5d\x26\xf1\x1f\xe9\x07\xd1\xe1\xef\xb1\xa5\xeb\x20\xe5\xe0\xf4\xeb\x84\xce\x6c\x26\x19\xe4\xa2\x13\xe0",
  // app SHA-256 bf78e466245d72f480f4555e629ff41b4c00c1435cedcbe9277d66784558a63c.
  "\x07\x95\x30\x29\x03\x41\x52\x02\x9b\x40\x4c\x7b\xf0\x74\x26\x9f\xd2\x1b\x31\xd2\xbb\xde\x80\x35\xa2\x0f\xd9\x48\x68\x65\xdb\x6a",
  // app SHA-256 5e8252a9db76246c4c12a69f0ac1fffc2e398f5c9db24b2ca9e241bb603b3cfb.
  "\x75\xa2\x4a\x88\x58\xc2\xf2\x24\xd7\xa5\x27\xf3\x16\xd9\xfa\xd0\xb2\xf1\xbf\x19\xb6\x6a\x86\x46\xa2\xc8\x91\xb7\xe2\x67\x2d\x84",
  // app SHA-256 463b115b4e2ff9262c258c0b71d1f2e858c686a1d85a450c4c44ebe85e0f8db1.
  "\xac\x92\xbb\x7b\xf1\x93\xd5\xc9\x28\x4b\x69\xdb\x30\x48\x40\x3e\xe5\xee\xfa\xd6\xd8\x7d\x46\x77\xee\xb6\x1c\x8b\x63\xd4\xdf\xb1",
  // app SHA-256 5118565faf195441bed978cf9c350a49aaebafc8e46870edd1792bea0c85ddfe.
  "\x84\x4d\xca\xeb\x3e\x28\x95\xda\xc9\x5b\x6c\x07\xf2\x49\x0a\xcf\x55\xaf\xb7\x61\x1c\xcc\x7c\x61\x4c\xd1\x4c\xeb\xa4\x57\x4b\xac"
 };
 Key k;
 Preferences p;
 if(!k.load(false)||!p.begin("jacce_rec",true))return false;
 const std::string line=p.getString("policy","").c_str();
 if(line.empty()||line.size()>3900)return false;
 const std::string current=currentBuild();
 for(const auto& id:builds){
  record.build.assign(id,32);
  bool suspended;
  if(record.build!=current&&readPolicy(k,line,record,suspended))return true;
 }
 return false;
}
bool capturePolicy(const Policy& live,backupstate::Recording& out){
 Policy loaded;
 backupstate::Recording record;
 const bool found=loadPolicy(loaded,record);
 if(live.encode()!=loaded.encode())return false;
 // Do not alter the source NVS on backup. Unknown profiles still travel
 // as opaque NVS records, without being treated as consent.
 if(found||historicalPolicy(record))out=std::move(record);
 return true;
}
bool restorePolicy(const backupstate::Recording& checkpoint){
 const bool legacy=checkpoint.build.empty()&&checkpoint.policy.empty();
 backupstate::Recording recovered;
 if(legacy&&!historicalPolicy(recovered))return true;
 const auto& source=legacy?recovered:checkpoint;
 if(!source.valid())return false;
 Key k;
 Preferences p;
 if(!k.load(false)||!p.begin("jacce_rec",false))return false;
 const std::string line=p.getString("policy","").c_str();
 backupstate::Recording record;
 record.build=currentBuild();
 bool suspended;
 // No rewrite on the original image, or when retrying after a reset
 // between the NVS commit and consumption of the checkpoint.
 if(readPolicy(k,line,record,suspended))
  return record.policy==source.policy;
 if(record.build==source.build)return false;
 record.build=source.build;
 if(!readPolicy(k,line,record,suspended)||record.policy!=source.policy)return false;
 record.build=currentBuild();
 // Only the explicit, owner-confirmed restore reaches this point. Preserve
 // the authenticated source state, including any previous suspension.
 return storePolicy(p,k,record,suspended);
}

#ifndef JACCE_TEST_CALL_POLICY_ONLY
using N=modem::NativeAudio;
static auto& at=phone::nativeAudio;
std::atomic<Phase> phase{Phase::Idle};
std::atomic<uint32_t> duration{0};
std::atomic<bool> managing{false},privatePlay{false},nativeNote{false};
static std::atomic<bool> failure{false},residual{false};
static std::mutex guard;
static std::vector<Item> list;
static uint64_t available=0;
static constexpr char root[]="/jacce/recordings/calls";
static std::string path(const std::string& id){return std::string(root)+"/"+id+".jcr";}
Status status(){
 Status s;s.phase=phase;s.seconds=duration;s.leg=at.leg;s.supported=at.supported;
 s.busy=managing;s.failed=failure;s.playing=privatePlay;
 s.paused=s.playing&&utilityworker::noteState().paused;
 std::lock_guard<std::mutex> l(guard);s.available=available;return s;
}
std::vector<Item> items(){std::lock_guard<std::mutex> l(guard);return list;}
struct Job{
 Policy policy;
 uint32_t leg=0;
 Metadata meta;
 Action action=Action::List;
 std::vector<std::string> ids;
} job,admin;
static bool command(N::Op op){
 if(at.status!=N::Free)return false;
 at.refused=false;at.dispatched=false;
 at.op=op;at.abort=false;at.status=N::Request;phone::wakeAudio();
 const uint32_t start=millis();
 for(;;){
  auto st=at.status.load();
  if(st==N::Failed||st==N::Done){at.status=N::Free;return st==N::Done;}
  if(millis()-start>4500){
   at.abort=true;
   // Do not recycle buffers while UART is still writing to them.
   if(st==N::Request&&!phone::running())return false;
   if(millis()-start>10000)return false;
  }
  vTaskDelay(pdMS_TO_TICKS(10));
 }
}
static bool space(uint64_t& free){
 SharedSPILock bus;
 if(SD.cardType()==CARD_NONE)return false;
 auto total=SD.totalBytes(),used=SD.usedBytes();free=total>used?total-used:0;
 return total>0;
}
static bool directories(){
 SharedSPILock bus;
 for(auto d:{"/jacce","/jacce/recordings",root})if(!SD.exists(d)&&!SD.mkdir(d))return false;
 return true;
}
struct FileGuard{
 File f;
 ~FileGuard(){SharedSPILock bus;f.close();}
 bool read(uint8_t* data,size_t n){SharedSPILock bus;return f.read(data,n)==n;}
 bool append(const uint8_t* data,size_t n){SharedSPILock bus;return f.write(data,n)==n;}
 bool open(const std::string& file,bool write=false){
  SharedSPILock bus;
  if(write&&SD.exists(file.c_str()))return false;
  f=SD.open(file.c_str(),write?FILE_WRITE:FILE_READ);return f&&!f.isDirectory();
 }
};
struct Reader{
 FileGuard src;
 Metadata meta{};
 Blocks box;
 uint8_t cipher[Blocks::block+Blocks::tag];
 alignas(4) uint8_t plain[Blocks::block];
 uint32_t count=0,length=0;
 ~Reader(){wipe(&meta,sizeof meta);wipe(plain,sizeof plain);}
 bool open(const std::string& id){
  Key key;
  if(!validId(id)||!key.load(false)||!box.init(key.bytes,id)||!src.open(path(id)))return false;
  {SharedSPILock bus;length=src.f.size();}
  return src.read(cipher,sizeof meta+16)&&box.crypt(false,(uint8_t*)&meta,cipher,sizeof meta)&&meta.valid();
 }
 bool next(unsigned& n){
  n=std::min<uint32_t>(Blocks::block,meta.bytes-count);
  if(!n||!src.read(cipher,n+16)||!box.crypt(false,plain,cipher,n))return false;
  count+=n;return true;
 }
 bool verify(){
  if(length!=Blocks::size(meta.bytes))return false;
  unsigned n;
  while(count<meta.bytes){if(!next(n))return false;vTaskDelay(1);}
  return true;
 }
};
static bool scan(const Policy& p,int64_t now,uint64_t& used,bool expire){
 std::vector<Item> found;uint64_t free=0;used=0;
 if(!space(free))return false;
 FileGuard dir;
 {SharedSPILock bus;if(SD.exists(root)){dir.f=SD.open(root);if(!dir.f||!dir.f.isDirectory())return false;}}
 while(dir.f){
  Item item;
  {SharedSPILock bus;auto f=dir.f.openNextFile();if(!f)break;
   if(f.isDirectory())continue;
   std::string n=f.name();if(n.size()!=36||n.substr(32)!=".jcr"||!validId(n.substr(0,32)))continue;
   item.id=n.substr(0,32);item.bytes=f.size();}
  used+=item.bytes;
  {Reader rd;
   if(rd.open(item.id)){
    auto& m=rd.meta;item.time=m.time;item.seconds=m.seconds;item.incoming=m.incoming==1;item.recovered=m.incoming==2;
    item.number=m.number;item.amr=m.amr;item.complete=rd.length==Blocks::size(m.bytes);
   }else item.damaged=true;
  }
  if(expire&&p.days()&&item.complete&&item.time>=1700000000&&now>item.time&&
     uint64_t(now-item.time)>=uint64_t(p.days())*86400){
   SharedSPILock bus;if(SD.remove(path(item.id).c_str())){used-=item.bytes;continue;}
  }
  if(found.size()>=256)return false;
  found.push_back(std::move(item));vTaskDelay(1);
 }
 std::sort(found.begin(),found.end(),[](auto& a,auto& b){return a.time>b.time;});
 std::lock_guard<std::mutex> l(guard);list.swap(found);available=free;return true;
}
// Each Reader owns two block buffers. Keep its lifetime out of the
// caller's frame, especially when recovery runs on the storage task.
static __attribute__((noinline)) bool verifiedFile(const std::string& id){
 Reader r;
 return r.open(id)&&r.verify();
}
template<class Feed> bool play(const std::string& id,Feed feed){
 if(!verifiedFile(id))return false;
 Reader data;if(!data.open(id))return false;
 if(data.meta.amr){
  jacce::audio::AmrPlayer decoder;
  unsigned bytes;
  while(data.count<data.meta.bytes)
   if(!data.next(bytes)||!decoder.push(data.plain,bytes,feed))return false;
  return decoder.done();
 }
 auto& m=data.meta;unsigned n;
 while(data.count<m.bytes){
  uint32_t pos=data.count;
  if(!data.next(n))return false;
  unsigned start=std::max(pos,m.offset),end=std::min(data.count,m.offset+m.samples);
  if(end>start&&((start-pos)%2||(end-start)%(m.channels*2)||
     !feed(reinterpret_cast<int16_t*>(data.plain+start-pos),(end-start)/(m.channels*2),m.channels,m.rate)))return false;
 }
 return true;
}
static __attribute__((noinline)) bool validPrefix(const std::string& id,unsigned end){
 Reader inspect;if(!inspect.open(id))return false;
 unsigned n;
 while(inspect.count<end)if(!inspect.next(n))return false;
 return inspect.count==end;
}
static ModemDrive modemView;
ModemDrive drive(){std::lock_guard<std::mutex> l(guard);return modemView;}
static ModemDrive::State browseModem(const std::string& path,bool erase){
 using D=ModemDrive;
 if(!at.available(N::Drive)||at.leg||at.status!=N::Free||
    (at.available(N::Note)&&!command(N::Check)))return D::Failed;
 const auto slash=path.rfind('/')+1;
 at.folder=path.substr(0,slash);
 const std::string file=path.substr(slash);
 if(!N::safeFolder(at.folder))return D::Failed;
 struct RestoreRoot{
  ~RestoreRoot(){if(at.status==N::Free&&!at.folder.empty()){at.folder.clear();command(N::Folder);}}
 } restore;
 if(at.folder.empty()){
  if(!command(N::Root)&&!command(N::Folder))return D::Failed;
 }else if(!command(N::Folder))return D::Failed;
 if(file.empty()){
  if(!command(N::Space))return D::Failed;
  const auto left=at.value;
  std::vector<std::string> folders;
  if(command(N::Dirs))folders.swap(at.files);
  if(!command(N::Files))return D::Failed;
  std::vector<uint32_t> sizes;
  for(auto& n:at.files){
   if(at.leg)return D::Failed;
   at.source=n;
   sizes.push_back(command(N::FileSize)?at.value:UINT32_MAX);
  }
  std::lock_guard<std::mutex> l(guard);
  modemView.files.swap(at.files);modemView.folders.swap(folders);
  modemView.sizes.swap(sizes);modemView.free=left;
  return D::Ready;
 }
 if(!N::safeName(file))return D::Failed;
 at.source=file;
 if(erase){
  // Require the exact name in a fresh root listing. No wildcard or path.
  if(!command(N::Files)||std::find(at.files.begin(),at.files.end(),file)==at.files.end()||
     !(at.folder.empty()?command(N::Root):command(N::Folder))||!command(N::FileDelete))return D::Failed;
  const bool refresh=command(N::Space);
  std::lock_guard<std::mutex> l(guard);
  auto& v=modemView.files;
  auto it=std::find(v.begin(),v.end(),file);
  if(it!=v.end()){modemView.sizes.erase(modemView.sizes.begin()+(it-v.begin()));v.erase(it);}
  if(refresh)modemView.free=at.value;
  return D::Deleted;
 }
 if(!command(N::Files)||std::find(at.files.begin(),at.files.end(),file)==at.files.end()||!command(N::FileSize))return D::Failed;
 const uint32_t bytes=at.value;
 uint64_t free=0;
 if(!space(free)||free<bytes+65536)return D::Failed;
 const std::string dest="/Modem/"+file,tmp=dest+".jaccetmp";
 FileGuard out;
 {SharedSPILock bus;
  if(!SD.exists("/Modem")&&!SD.mkdir("/Modem"))return D::Failed;
  if(SD.exists(dest.c_str())||SD.exists(tmp.c_str()))return D::Exists;
 }
 if(!out.open(tmp,true))return D::Failed;
 bool ok=true;
 // Compare the closed SD file to a second binary read before publishing it.
 uint8_t block[1024];
 for(int pass=0;ok&&pass<2;++pass){
  if(pass&&!out.open(tmp)){ok=false;break;}
  for(uint32_t pos=0;ok&&pos<bytes;){
   at.offset=pos;at.want=std::min<uint32_t>(bytes-pos,sizeof at.bytes);
   ok=!at.leg&&command(N::FileRead);
   if(ok)ok=pass?(out.read(block,at.used)&&!memcmp(at.bytes,block,at.used)):out.append(at.bytes,at.used);
   pos+=at.want;vTaskDelay(1);
  }
  SharedSPILock bus;
  if(!pass)out.f.flush();
  if(pass&&out.f.size()!=bytes)ok=false;
  out.f.close();
 }
 wipe(block,sizeof block);
 {SharedSPILock bus;
  ok=ok&&!SD.exists(dest.c_str())&&SD.rename(tmp.c_str(),dest.c_str());
  if(!ok)SD.remove(tmp.c_str());
 }
 return ok?D::Saved:D::Failed;
}
static __attribute__((noinline)) bool perform(){
 auto& a=admin;
 bool ok=true;
 for(auto& id:a.ids){
  if(!validId(id))return false;
  if(a.action==Action::Remove){SharedSPILock bus;ok=SD.remove(path(id).c_str())&&ok;continue;}
  const bool valid=verifiedFile(id);
  if(a.action==Action::Verify){
   std::lock_guard<std::mutex> l(guard);
   for(auto& i:list)if(i.id==id){i.verified=valid;i.damaged=!valid;}
   return valid;
  }
  if(a.action==Action::Export||a.action==Action::Recover){
   if(!valid&&a.action!=Action::Recover)return false;
   Reader x;FileGuard out;
   if(!x.open(id))return false;
   unsigned end=x.meta.bytes;
   const bool prefix=a.action==Action::Recover;
   if(prefix){
    // Export only complete authenticated blocks. Do not repair invalid tags,
    // guess missing audio or alter the encrypted original.
    if(x.length>=Blocks::size(end)||x.length<sizeof(Metadata)+16+1040)return false;
    end=((x.length-sizeof(Metadata)-16)/1040)*1024;
    if(!end||end>=x.meta.bytes||(!x.meta.amr&&x.meta.offset>=end))return false;
    if(!validPrefix(id,end))return false;
   }
   const std::string name=std::string(prefix?"/partial-":"/export-")+id+(x.meta.amr?".amr":".wav");
   if(!out.open(name,true))return false;
   unsigned n;
   while(x.count<end){
    if(!x.next(n)){ok=false;break;}
    if(prefix&&!x.meta.amr&&x.count==n){
     uint32_t riff=end-8,data=end-x.meta.offset;
     if(x.meta.offset>n||x.meta.offset<44||memcmp(x.plain+x.meta.offset-8,"data",4)){ok=false;break;}
     memcpy(x.plain+4,&riff,4);memcpy(x.plain+x.meta.offset-4,&data,4);
    }
    if(!out.append(x.plain,n)){ok=false;break;}vTaskDelay(1);
   }
   SharedSPILock bus;out.f.flush();out.f.close();
   File check=SD.open(name.c_str());ok=ok&&check&&check.size()==end;check.close();
   if(!ok)SD.remove(name.c_str());
   return ok;
  }
 }
 uint64_t used=0;return scan(a.policy,a.meta.time,used,a.action==Action::Maintain)&&ok;
}
bool manage(Action op,const std::vector<std::string>& ids,const Policy& p,int64_t now){
 if(utilityworker::recording()||privatePlay||managing.exchange(true))return false;
 if(op==Action::Play){
  privatePlay=true;
  bool ok=ids.size()==1&&validId(ids.front())&&utilityworker::start(utilityworker::Mode::Play,"/"+ids.front(),"JCR");
  if(!ok)privatePlay=false;
  managing=false;return ok;
 }
 const bool modem=op==Action::ModemList||op==Action::ModemCopy||op==Action::ModemDelete;
 if(modem){
  if(ids.size()!=1){managing=false;return false;}
  std::lock_guard<std::mutex> l(guard);
  if(op==Action::ModemList)modemView={};
  modemView.target=ids.front();
  modemView.state=op==Action::ModemList?ModemDrive::Loading:op==Action::ModemDelete?ModemDrive::Deleting:ModemDrive::Copying;
 }
 failure=false;admin.action=op;admin.ids=ids;admin.policy=p;admin.meta.time=now;
 auto run=[](void*){
  if(admin.action==Action::ModemList||admin.action==Action::ModemCopy||admin.action==Action::ModemDelete){
   auto state=browseModem(admin.ids.front(),admin.action==Action::ModemDelete);
   if(at.status==N::Free){wipe(at.bytes,sizeof at.bytes);at.source.clear();at.files.clear();}
   std::lock_guard<std::mutex> l(guard);modemView.state=state;
  }else failure=!perform();
  admin={};managing=false;vTaskDelete(nullptr);
 };
 if(xTaskCreate(run,"call-files",14336,nullptr,1,nullptr)==pdPASS)return true;
 if(modem){std::lock_guard<std::mutex> l(guard);modemView.state=ModemDrive::Failed;}
 managing=false;return false;
}
// Single storage worker. Batch encrypted records into a bounded PSRAM ring.
// Each slot is complete before it becomes eligible for flushing.
static constexpr size_t stride=Blocks::block+Blocks::tag;
EXT_RAM_BSS_ATTR static uint8_t batch[4][stride];
static bool transfer(bool call,const std::string& id,const std::string& target,char dest,uint64_t limit,Metadata m){
 if(!command(N::Root)||!command(N::Size))return false;
 m.bytes=at.value;
 if(m.bytes>limit)return false;
 FileGuard out;
 Blocks box;Key key;
 uint8_t cipher[Blocks::block+16];
 std::string name=path(id),tmp;
 fs::FS* volume=&SD;
 if(call){
  if(!key.load(false)||!box.init(key.bytes,id))return false;
 }else{
  SharedSPILock bus;
  bool internal=dest!='2'&&drives::recordingBytes(true)>=m.bytes;
  if((dest=='1'&&!internal)||(!internal&&drives::recordingBytes(false)<m.bytes))return false;
  volume=drives::filesystem(internal?"int:/":"/");if(!volume)return false;
  if(!volume->exists("/Voice")&&!volume->mkdir("/Voice"))return false;
  name=target;tmp=name+".part";
  if(volume->exists(name.c_str())||volume->exists(tmp.c_str()))return false;
  out.f=volume->open(tmp.c_str(),FILE_WRITE);if(!out.f)return false;
 }
 uint32_t pos=0;unsigned slot=0;
 while(pos<m.bytes){
  at.offset=pos;at.want=std::min<uint32_t>(sizeof at.bytes,m.bytes-pos);
  if(!command(N::Read))return false;
  if(!pos){
   if(m.amr){
    if(m.bytes<7||memcmp(at.bytes,"#!AMR\n",6))return false;
   }else{
    notify::Wav w;
    if(!notify::wavHeader(m.bytes,[](uint32_t off,uint8_t* b,size_t n){
      if(off>at.used||n>at.used-off)return false;memcpy(b,at.bytes+off,n);return true;
     },w))return false;
    m.rate=w.rate;m.channels=w.channels;m.offset=w.offset;m.samples=w.bytes;
    m.seconds=(w.bytes/2/w.channels+w.rate-1)/w.rate;
   }
   if(call&&(!out.open(name,true)||!box.crypt(true,(uint8_t*)&m,cipher,sizeof m)||!out.append(cipher,sizeof m+16)))return false;
  }
  if(call){
   if(!box.crypt(true,at.bytes,batch[slot],at.used))return false;
   if(slot==3||pos+at.used==m.bytes){
    if(!out.append(reinterpret_cast<const uint8_t*>(batch),stride*slot+at.used+16))return false;
    slot=0;
   }else ++slot;
  }else if(!out.append(at.bytes,at.used))return false;
  pos+=at.used;
  wipe(at.bytes,sizeof at.bytes);
 }
 {SharedSPILock bus;out.f.flush();out.f.close();
  if(!call){
   auto check=volume->open(tmp.c_str(),FILE_READ);
   bool good=check&&check.size()==m.bytes;check.close();
   return good&&volume->rename(tmp.c_str(),name.c_str());
  }}
 return verifiedFile(id);
}

static bool newId(std::string& id){
 uint8_t random[16];if(!randomBytes(random,16))return false;
 static constexpr char hex[]="0123456789abcdef";
 for(auto b:random){id+=hex[b>>4];id+=hex[b&15];}
 return true;
}
bool capture(std::atomic<bool>& cancel,bool call,const std::string& target,char dest){
 phase=Phase::Preparing;duration=0;
 bool mixedFailed=false;
 auto run=[&](){
  vTaskPrioritySet(nullptr,1);
  if(!(call?at.supported.load():at.available(N::Note))||at.status!=N::Free||!phone::running()||managing)return false;
  at.interrupted=false;at.token=call?job.leg:0;
  residual=false;
  uint64_t limit=0;
  if(call){
   uint64_t free=0,used=0;
   Key key;if(!key.load(false))return false;
   if(!space(free)||free<131072||!directories()||!scan(job.policy,job.meta.time,used,false)||used>=job.policy.limit())return false;
   limit=std::min(free-65536,job.policy.limit()-used);
   limit=limit>128?(limit-128)*1024/1040:0;
  }else{
   if(dest!='2')limit=drives::recordingBytes(true);
   if(dest!='1'){SharedSPILock bus;limit=std::max(limit,drives::recordingBytes(false));}
  }
  if(cancel||!command(N::Check)||!command(N::Root))return false;
  if(call&&!command(N::MixedSupport)){mixedFailed=true;return false;}
  // Check space before opening a file. Avoid recording if
  // there is not enough room for both the file and modem housekeeping.
  if(!command(N::Space)||at.value<393216||cancel)return false;
  limit=std::min<uint64_t>(limit,at.value>262144?at.value-262144:0);
  std::string id;if(!newId(id))return false;
  const bool amr=call&&job.policy.amr;
  job.meta.amr=amr;
  std::snprintf(at.file,sizeof at.file,"c:/jcr_%.16s.%s",id.c_str(),amr?"amr":"wav");
  const unsigned speed=amr?1600:32000;
  if(call&&job.policy.beep&&(cancel||at.leg!=job.leg||!command(N::Tone)))return false;
  if(limit<speed*4||cancel||!command(N::Leg)||cancel||at.interrupted)return false;
  bool ok=command(call?N::Mixed:N::Local);
  // +CREC: 3 must be explicitly acknowledged, never fall back to local capture.
  if(call&&!ok)mixedFailed=true;
  const uint32_t started=millis();
  // A definite refusal did not create an owned session. Never send a
  // global stop on this path.
  if(!ok&&(at.refused||!at.dispatched))return false;
  if(ok){
   phase=Phase::Recording;
   uint32_t check=0;
   while(!cancel&&!at.interrupted&&(call?at.supported.load():at.available(N::Note))&&at.leg==at.token){
    duration=(millis()-started)/1000;
    if((duration.load()+3)*speed>=limit)break;
    if(duration>=check){
     check=duration+2;
     if(call){SharedSPILock bus(pdMS_TO_TICKS(40));if(bus.locked()&&(SD.cardType()==CARD_NONE||!SD.exists(root)))break;}
    }
    vTaskDelay(pdMS_TO_TICKS(20));
   }
  }
  phase=Phase::Saving;
  duration=(millis()-started)/1000;
  bool stopped=command(N::Stop)||command(N::Check);
  if(!stopped)stopped=command(N::Stop)||command(N::Check);
  if(!stopped){residual=true;return false;}
  // A failed start must never turn into an ambient or one-sided fallback.
  job.meta.seconds=duration;
  bool saved=ok&&transfer(call,id,target,dest,limit,job.meta);
  // Never touch a previous session. Only remove the file just imported.
  if(!saved||!command(N::Root)||!command(N::Delete)){residual=true;return false;}
  return saved;
 };
 bool ok=run();
 if(at.status==N::Free)wipe(at.bytes,sizeof at.bytes);
 wipe(&job.meta,sizeof job.meta);
 phase=residual?Phase::Residual:mixedFailed?Phase::MixedUnavailable:ok?Phase::Saved:Phase::Failed;
 return ok;
}
bool begin(const Policy& p,uint32_t token,bool incoming,const std::string& number,int64_t time){
 if(!token||at.leg!=token||!at.supported||managing||utilityworker::recording())return false;
 job.policy=p;job.leg=token;job.meta={};job.meta.time=time;job.meta.incoming=incoming;
 std::snprintf(job.meta.number,sizeof job.meta.number,"%s",number.c_str());
 phase=Phase::Preparing;duration=0;
 if(utilityworker::start(utilityworker::Mode::Record,"/call","C"))return true;
 phase=Phase::Failed;return false;
}
#endif
}
