// Called by the firmware poller. Radio callbacks enqueue only, never touch SPI.
namespace {
constexpr unsigned channels=5;
std::mutex queueLock;
std::string pendingLog[channels];
// Writers publish under queueLock. The UI can skip an empty slot without
// touching the filesystem or acquiring the producer mutex.
std::atomic<bool> logReady[channels]{};
uint32_t logTrimmed[channels]{}; // Bytes discarded under queueLock.
constexpr char logRoot[]="/.jacce051";
struct Segment {std::string path;bool local;};
bool validSegment(const std::string& name){
 if(name.size()!=25||name[0]!='L'||name.compare(21,4,".jlg")||name[20]<'0'||name[20]>'4')return false;
 for(size_t i=1;i<20;i++)if(unhex(name[i])<0)return false;
 return true;
}
void scanLogs(bool local,unsigned channel,std::vector<Segment>& files){
 auto& fs=volume(local);
 if(!fs.exists(logRoot))return;
 auto dir=fs.open(logRoot);
 if(!dir||!dir.isDirectory())return;
 while(auto f=dir.openNextFile()){
  std::string name=f.name();name.erase(0,name.find_last_of('/')+1);
  if(!f.isDirectory()&&validSegment(name)&&(channel>=channels||unsigned(name[20]-'0')==channel))
   files.push_back({std::string(logRoot)+"/"+name,local});
 }
}
bool readBlob(const Segment& seg,std::string& blob){
 auto f=volume(seg.local).open(seg.path.c_str(),FILE_READ);
 if(!f||!f.size()||f.size()>kLimitLine)return false;
 blob.resize(f.size());return f.read((uint8_t*)blob.data(),blob.size())==blob.size();
}
bool putBlob(const Segment& seg,const std::string& blob){
 auto& fs=volume(seg.local);
 if(!fs.exists(logRoot)&&!fs.mkdir(logRoot))return false;
 std::string check;
 if(fs.exists(seg.path.c_str()))return readBlob(seg,check)&&check==blob;
 Segment tmp{seg.path+".tmp",seg.local};
 auto f=fs.open(tmp.path.c_str(),FILE_WRITE);
 if(!f)return false;
 bool ok=f.write((const uint8_t*)blob.data(),blob.size())==blob.size();f.flush();f.close();
 if(ok&&readBlob(tmp,check)&&check==blob&&fs.rename(tmp.path.c_str(),seg.path.c_str()))return true;
 fs.remove(tmp.path.c_str());return false;
}
bool earlier(const Segment& a,const Segment& b){return a.path<b.path;}
bool roomForLog(const Key& k,bool card){
 size_t total=0,used=0;
 // An unreadable volume is not evidence that an old log must be evicted.
 if(!flash::space(total,&used)||used>total)return false;
 if(total-used>262144)return true;
 std::vector<Segment> list;scanLogs(true,channels,list);
 if(list.empty())return false;
 auto seg=*std::min_element(list.begin(),list.end(),earlier);
 std::string blob,plain;
 if(!readBlob(seg,blob)||!open(k.value,seg.path,blob,plain))return false;
 wipe(plain);
 if(card){
  if(SD.totalBytes()<=SD.usedBytes()+65536){
   list.clear();scanLogs(false,channels,list);
   if(list.empty())return false;
   auto oldest=*std::min_element(list.begin(),list.end(),earlier);
   if(earlier(oldest,seg)){
    std::string bytes;
    if(!readBlob(oldest,bytes)||!open(k.value,oldest.path,bytes,plain))return false;
    wipe(plain);if(!SD.remove(oldest.path.c_str()))return false;
   }else return LittleFS.remove(seg.path.c_str());
  }
  if(!putBlob({seg.path,false},blob))return false;
 }
 return LittleFS.remove(seg.path.c_str());
}
}
void logLine(unsigned channel,const std::string& value){
 if(channel>=channels||value.empty())return;
 std::lock_guard<std::mutex> lock(queueLock);
 auto& q=pendingLog[channel];
 if(q.size()+value.size()>32768){
  const auto cut=q.find('\n',4096);
  const size_t drop=std::min(q.size(),cut==q.npos?4096:cut+1);
  q.erase(0,drop);
  logTrimmed[channel]+=uint32_t(drop);
  q+="\n[...]\n";
 }
 q+=value;
 if(channel!=0)q+='\n';
 logReady[channel].store(true,std::memory_order_release);
}
static void flushChunk(unsigned now,unsigned channel,bool backup){
 if(!logReady[channel].load(std::memory_order_acquire)||!flash::mountedLabel())return;
 std::string data;
 uint32_t trimmed;
 {
  std::lock_guard<std::mutex> lock(queueLock);
  trimmed=logTrimmed[channel];
  data=pendingLog[channel].substr(0,4096);
 }
 if(data.empty())return;
 std::unique_lock<std::mutex> lock(journalMutex,std::try_to_lock);
 if(!lock)return;
 Key k;if(!key(k,true,true))return;
 uint8_t nonce[kNonce];auto* rng=entropy::global();
 if(!rng||rng->fill(nonce,sizeof nonce)!=entropy::Entropy::Status::Ok)return;
 char name[64];
 snprintf(name,sizeof name,"%s/L%08x%08x%03x%u.jlg",logRoot,unsigned(time(nullptr)),now,unsigned(nonce[0])*16+(nonce[1]&15),channel);
 auto raw=cold::pack(data);std::string blob;
 if(!seal(k.value,nonce,name,raw,blob))return;
 wipe(raw);
 SharedSPILock bus(pdMS_TO_TICKS(40));if(!bus.locked())return;
 const bool card=SD.cardType()!=CARD_NONE;
 // A backup must never evict existing history to store its last pages.
 bool ok=!backup&&roomForLog(k,card)&&putBlob({name,true},blob);
 if(!ok&&card)ok=putBlob({name,false},blob);
 if(ok){
  std::lock_guard<std::mutex> guard(queueLock);
  auto& q=pendingLog[channel];
  // An enqueue can trim the oldest bytes while storage is busy.
  const uint32_t lost=logTrimmed[channel]-trimmed;
  if(lost<data.size())q.erase(0,data.size()-lost);
  logReady[channel].store(!q.empty(),std::memory_order_release);
 }
 wipe(data);
}
void flushLogs(unsigned now){
 static unsigned last=0,next=0;
 if(now-last<1000)return;
 last=now;
 flushChunk(now,next++%channels,false);
}
bool flushForBackup(unsigned now){
 // Called from the sole consumer, after stopping the radio/terminal producers.
 // Bound the loop even if a producer unexpectedly continues publishing.
 for(unsigned channel=0;channel<channels;++channel){
  for(unsigned n=0;n<16 && logReady[channel].load(std::memory_order_acquire);++n){
   size_t before;
   {std::lock_guard<std::mutex> lock(queueLock);before=pendingLog[channel].size();}
   flushChunk(now++,channel,true);
   std::lock_guard<std::mutex> lock(queueLock);
   if(pendingLog[channel].size()>=before)return false;
  }
 }
 std::lock_guard<std::mutex> lock(queueLock);
 for(const auto& log:pendingLog)if(!log.empty())return false;
 return true;
}
std::string logPage(unsigned channel,unsigned index){
 if(channel>=channels)return {};
 {
  std::lock_guard<std::mutex> q(queueLock);
  auto& log=pendingLog[channel];
  if(!log.empty()){
   const size_t count=(log.size()+4095)/4096;
   if(index<count)return log.substr((count-1-index)*4096,4096);
   index-=count;
  }
 }
 std::lock_guard<std::mutex> lock(journalMutex);
 Key k;if(!key(k,false,true))return {};
 SharedSPILock bus(pdMS_TO_TICKS(120));if(!bus.locked())return {};
 std::vector<Segment> files;scanLogs(true,channel,files);
 if(SD.cardType()!=CARD_NONE)scanLogs(false,channel,files);
 if(index>=files.size())return {};
 std::sort(files.begin(),files.end(),earlier);
 const auto& seg=files[files.size()-1-index];
 std::string blob,raw;
 if(!readBlob(seg,blob)||!open(k.value,seg.path,blob,raw))return {};
 if(!cold::packed(raw.data(),raw.size()))return raw;
 std::string text;cold::unpack(raw,text,4096);wipe(raw);return text;
}

namespace {
// An archive is bound to the local identity, hub and room. Only ciphertext
// leaves the device. Filenames are hints, never trusted as message content.
std::string roomDir(const disk::Context& c){
 const auto* p=reinterpret_cast<const char*>(&c);
 char name[48];
 snprintf(name,sizeof name,"%s/R%08x%08x",logRoot,
          unsigned(cold::checksum(std::string(p,sizeof c))),
          unsigned(cold::checksum(std::string(p+16,32))));
 return name;
}
Segment roomSegment(const disk::Context& c,uint32_t counter){
 char tail[20];snprintf(tail,sizeof tail,"/%08x.jrr",unsigned(counter));
 return {roomDir(c)+tail,false};
}
bool loadRoom(const Key& k,const disk::Context& c,uint32_t counter,disk::Record& out){
 auto seg=roomSegment(c,counter);
 std::string blob,raw;
 if(!readBlob(seg,blob)||!open(k.value,seg.path,blob,raw))return false;
 if(cold::packed(raw.data(),raw.size())){
  std::string plain;if(!cold::unpack(raw,plain,disk::SizeLimit))return false;
  raw.swap(plain);
 }
 if(raw.size()>sizeof out.bytes)return false;
 memcpy(out.bytes,raw.data(),raw.size());
 return out.valid(raw.size())&&out.kind()==disk::Kind::Message&&out.matches(c)&&out.counter()==counter;
}
bool counterOf(File& f,uint32_t& n){
 if(f.isDirectory())return false;
 std::string name=f.name();name.erase(0,name.find_last_of('/')+1);
 if(name.size()!=12||name.compare(8,4,".jrr"))return false;
 n=0;
 for(unsigned i=0;i<8;i++){int d=unhex(name[i]);if(d<0)return false;n=n*16+unsigned(d);}
 return n!=0;
}
}
bool archivedMessage(const disk::Context& c,uint32_t counter,disk::Record& out){
 std::lock_guard<std::mutex> journal(journalMutex);
 SharedSPILock bus(pdMS_TO_TICKS(160));Key k;
 return bus.locked()&&SD.cardType()!=CARD_NONE&&key(k,false,true)&&loadRoom(k,c,counter,out);
}
bool archiveRoom(const disk::Record& record){
 if(record.flags())return true;
 std::lock_guard<std::mutex> journal(journalMutex);
 SharedSPILock bus(pdMS_TO_TICKS(200));
 if(!bus.locked())return false;
 if(SD.cardType()==CARD_NONE)return true; // internal retention at capacity
 auto c=record.context();auto folder=roomDir(c);
 Key k;if(!key(k,true,true))return false;
 if(SD.totalBytes()<=SD.usedBytes()+65536){
  auto dir=SD.open(folder.c_str());
  uint32_t first=record.counter();
  if(dir)while(auto file=dir.openNextFile()){
   uint32_t n;if(counterOf(file,n)&&n<first)first=n;
  }
  dir.close();
  if(first==record.counter())return true;
  disk::Record check;
  if(!loadRoom(k,c,first,check)||!SD.remove(roomSegment(c,first).path.c_str()))return false;
 }
 if((!SD.exists(logRoot)&&!SD.mkdir(logRoot))||(!SD.exists(folder.c_str())&&!SD.mkdir(folder.c_str())))return false;
 const auto seg=roomSegment(c,record.counter());
 if(!SD.exists(seg.path.c_str())){
  uint8_t nonce[kNonce];auto* rng=entropy::global();std::string blob;
  if(!rng||rng->fill(nonce,sizeof nonce)!=entropy::Entropy::Status::Ok||
    !seal(k.value,nonce,seg.path,cold::pack(std::string((const char*)record.bytes,record.length())),blob)||
    !putBlob(seg,blob))return false;
 }
 disk::Record check;
 return loadRoom(k,c,record.counter(),check)&&record.length()==check.length()&&
   !memcmp(check.bytes,record.bytes,record.length());
}
void archivedRows(const disk::Context& c,std::vector<disk::Selector>& rows,uint32_t deleted,bool clear){
 std::lock_guard<std::mutex> journal(journalMutex);
 SharedSPILock bus(pdMS_TO_TICKS(160));Key k;
 if(!bus.locked()||SD.cardType()==CARD_NONE)return;
 auto folder=roomDir(c);if(!SD.exists(folder.c_str())||!key(k,false,true))return;
 auto dir=SD.open(folder.c_str());if(!dir)return;
 while(auto file=dir.openNextFile()){
  uint32_t counter;if(!counterOf(file,counter))continue;
  file.close();
  if(clear?counter>deleted:counter<=deleted)continue;
  disk::Record record;
  if(!loadRoom(k,c,counter,record))continue;
  if(clear){SD.remove(roomSegment(c,counter).path.c_str());continue;}
  disk::Selector s{};s.counter=counter;s.revision=record.revision();s.status=record.status();s.flags=record.flags();
  rows.push_back(s);
 }
}

// Page IDs and model handles are boot-local. Never replay a previous boot's
// navigation actions, PIN prompts or terminal commands.
bool pageCache(const char* app,std::string& data,bool save){
 if(!app||!*app||strlen(app)>20||!flash::mountedLabel())return false;
 for(const char* s=app;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='_')return false;
 std::lock_guard<std::mutex> journal(journalMutex);
 SharedSPILock bus(pdMS_TO_TICKS(100));Key k;
 if(!bus.locked()||!key(k,save,true))return false;
 const auto path=std::string(logRoot)+"/S"+app+".page";
 const bool card=SD.cardType()!=CARD_NONE;
 if(save){
  if(data.empty()||data.size()>4096)return false;
  std::string blob;auto* rng=entropy::global();uint8_t nonce[kNonce];
  if(!rng||rng->fill(nonce,sizeof nonce)!=entropy::Entropy::Status::Ok||
     !seal(k.value,nonce,path,data,blob))return false;
  const bool local=flash::aboveReserve(262144);
  if(!local&&!card)return false;
  auto& v=volume(local);
  if(v.exists(path.c_str())&&!v.remove(path.c_str()))return false;
  if(!putBlob({path,local},blob))return false;
  if((card||!local)&&volume(!local).exists(path.c_str()))volume(!local).remove(path.c_str());
  return true;
 }
 for(bool local:{true,false}){
  if(!local&&!card)break;
  std::string blob,raw;
  if(readBlob({path,local},blob)&&open(k.value,path,blob,raw)&&raw==data){
   data.swap(raw);volume(local).remove(path.c_str());return true;
  }
 }
 return false;
}
