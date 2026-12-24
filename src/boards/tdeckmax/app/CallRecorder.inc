namespace jacce::fw::rec {
using N=modem::NativeAudio;
using phonejournal::wipe;
using namespace jacce::calls;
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
bool settings(Policy& policy,bool write){
 Key k;
 if(!k.load(write))return false;
 Preferences p;if(!p.begin("jacce_rec",!write))return false;
 std::string plain,line;
 // A new application image must not inherit an active recording mode.
 std::string aad="call-policy/1";
 aad.append(reinterpret_cast<const char*>(esp_app_get_description()->app_elf_sha256),32);
 bool ok=false;
 if(write){
  uint8_t nonce[12];plain=policy.encode();
  ok=!plain.empty()&&randomBytes(nonce,12)&&phonejournal::seal(k.bytes,nonce,aad,plain,line)&&
    line.size()<=3900&&p.putString("policy",line.c_str())==line.size();
 }else{
  line=p.getString("policy","").c_str();
  if(phonejournal::open(k.bytes,aad,line,plain)){policy=Policy::decode(plain);ok=policy.accepted;}
 }
 wipe(plain);return ok;
}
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
 if(!at.supported||at.leg||at.status!=N::Free||!command(N::Check))return D::Failed;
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
  if(!at.supported||at.status!=N::Free||!phone::running()||managing)return false;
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
  if(cancel||!command(N::Check))return false;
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
   while(!cancel&&!at.interrupted&&at.supported&&at.leg==at.token){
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
}
