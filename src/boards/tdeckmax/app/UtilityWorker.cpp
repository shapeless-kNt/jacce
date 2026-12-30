#include "usbnet/UsbStorage.h"
#include "UtilityWorker.h"
#include "BackupSD.h"
#include "CallRecorder.h"
#include <esp_app_desc.h>
#include "Telephony.h"
#include "CallBlocks.h"
#include "PhoneRecordCodec.h"
#include "entropy/Entropy.h"
#include <Preferences.h>
#include "ui/UtilityCore.h"
#include "ui/FeedDownload.h"
#include "ui/WavFormat.h"
#include "ui/IcyReader.h"
#include "ui/Text.h"
#include "voice/AudioDevice.h"
#include "hal/SharedSPIBus.h"
#include "app/PowerManager.h"
#include <Arduino.h>
#include "esp_attr.h"
#include "NetworkProbe.h"
#include <lwip/sockets.h>
#include <SD.h>
#include <LittleFS.h>
#include "storage/FlashVolume.h"
#include <esp_heap_caps.h>
#include <freertos/stream_buffer.h>
#include <freertos/queue.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <minimp3.h>
#include <atomic>
#include <mutex>
#include <memory>
#include <optional>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <fcntl.h>
#include <unistd.h>
#include "audio/AmrPlayer.h"
#include "CallRecorder.inc"
namespace jacce::fw::utilityworker {
namespace {
using utility::Error;
std::mutex lifecycle;
unsigned jobs=0;
void acquireJob(){if(!jobs++)pm::hold(pm::Hold::Utility,true);}
void releaseJob(){if(!--jobs)pm::hold(pm::Hold::Utility,false);}
#include "AudioMixer.inc"
struct Job{Mode mode;std::string target,dest;std::vector<std::string> files{};bool cut=false;};
struct DecoderStorage{
 uint8_t bytes[8192];
 int16_t pcm[2304];
 mp3dec_t dec;
};
EXT_RAM_BSS_ATTR DecoderStorage decoders[3];
// Single recorder. Keep staging off the flash-writing task's stack.
EXT_RAM_BSS_ATTR char notePage[4096];
EXT_RAM_BSS_ATTR uint8_t recordBuffer[note::block*25];
// The radio already has one serialized decoder. Reserve its input FIFO and
// reader once. No codec, DMA, filesystem or NVS operation runs on this stack.
EXT_RAM_BSS_ATTR uint8_t radioInput[160*1024];
#if CONFIG_IDF_TARGET_ESP32S3 && CONFIG_FREERTOS_TASK_CREATE_ALLOW_EXT_MEM
EXT_RAM_BSS_ATTR
#endif
alignas(16) StackType_t inputStack[10240/sizeof(StackType_t)];
StaticTask_t inputControl;
TaskHandle_t inputTask=nullptr;
struct FeedReport {
 size_t bytes=0;
 unsigned items=0,summaries=0,stackFree=0;
 int failure=-4;
};
struct Worker {
 std::atomic<Error> reason{Error::None};
 std::atomic<int> state{0};
 std::atomic<bool> cancel{false};
 std::mutex guard;
 std::string output;
 utility::StreamInfo stream;
 Job pending{};
 bool running()const{return !cancel.load();}
struct Pcm {
 AudioPort& dev;unsigned rate=0,phase=0,count=0,at=0;int32_t sum=0;int16_t block[160]{};
 bool feed(const int16_t* in,unsigned frames,unsigned channels,unsigned hz){
  if(hz<8000||hz>48000||(channels!=1&&channels!=2))return false;
  if(rate!=hz){rate=hz;phase=0;count=0;sum=0;}
  for(unsigned i=0;i<frames&&dev.running();i++){sum+=channels==1?in[i]:(int32_t(in[i*2])+in[i*2+1])/2;++count;phase+=8000;
   if(phase>=rate){phase-=rate;block[at++]=int16_t(sum/int(count));count=0;sum=0;if(at==160){if(dev.write(block,160)!=160)return false;if(std::any_of(block,block+160,[](int16_t v){return v>64||v<-64;}))dev.progress=millis();at=0;}}
  }return dev.running();
 }
 bool flush(){if(at){std::fill(block+at,block+160,0);if(dev.write(block,160)!=160)return false;if(std::any_of(block,block+160,[](int16_t v){return v>64||v<-64;}))dev.progress=millis();at=0;}return true;}
};
template<class Reader> bool mp3(AudioPort& dev,Reader read,bool station=false){
 auto& [bytes,pcm,dec]=decoders[pending.mode==Mode::AlarmPlay?2:unsigned(pending.mode)];
 std::memset(&dec,0,sizeof dec);
 mp3dec_init(&dec);
 Pcm out{dev};
 bool decoded=false,eof=false;
 int used=0;
 unsigned bad=0;
 while(running()){
  if(!eof&&used<4096){
   int n=read(bytes+used,8192-used);
   if(n<0||n>8192-used)return false;
   if(!n)eof=true;
   used+=n;
   if(!eof&&used<4096)continue;
  }
  if(used<4)break;
  mp3dec_frame_info_t info{};
  int frames=mp3dec_decode_frame(&dec,bytes,used,pcm,&info);
  if(info.frame_bytes<0||info.frame_bytes>used)return false;
  int advance=info.frame_bytes;
  if(frames>0){
   if(info.channels<1||info.channels>2||frames>1152||!advance||
      !out.feed(pcm,frames,info.channels,info.hz))return false;
   if(station&&!decoded){
    std::lock_guard<std::mutex> l(guard);
    if(stream.sampleRate.empty())stream.sampleRate=std::to_string(info.hz);
    if(stream.bitrate.empty())stream.bitrate=std::to_string(info.bitrate_kbps);
   }
   decoded=true;
   bad=0;
  }else{
   if(++bad>1024)return false;
   if(!advance||(advance==used&&info.channels==0))advance=used-(eof?3:3072);
  }
  used-=advance;
  std::memmove(bytes,bytes+advance,used);
 }
 return running()&&decoded&&out.flush();
}
bool play(AudioPort& dev,const std::string& path){
 File f;
 {
  SharedSPILock lock(pdMS_TO_TICKS(100));
  auto* fs=lock.locked()?drives::filesystem(path):nullptr;
  if(!fs)return false;
  if(pending.mode==Mode::AlarmPlay && pending.dest.size()==1 &&
     pending.dest[0]>='0' && pending.dest[0]<='7'){
   const auto chosen=backup::sd::alarmPath(pending.dest[0]-'0',path.c_str());
   f=fs->open(chosen.c_str(),FILE_READ);
  }else f=fs->open(drives::localPath(path),FILE_READ);
  if(!f||f.isDirectory())return false;
 }
 auto read=[&](uint8_t* b,unsigned n)->int{SharedSPILock lock(pdMS_TO_TICKS(100));if(!lock.locked())return -1;return f.read(b,n);};
 bool ok=false;auto ext=path.substr(path.find_last_of('.')==std::string::npos?path.size():path.find_last_of('.'));for(auto& c:ext)c=char(std::tolower((unsigned char)c));
 if(ext==".mp3")ok=mp3(dev,read);
 else if(ext==".amr"){
  jacce::audio::AmrPlayer decoder;
  auto& bytes=decoders[0].bytes;
  Pcm out{dev};
  auto feed=[&](const int16_t* b,unsigned n,unsigned ch,unsigned hz){return out.feed(b,n,ch,hz);};
  while(dev.running()){
   int n=read(bytes,1024);
   if(!n){ok=decoder.done()&&out.flush();break;}
   if(n<0||!decoder.push(bytes,n,feed))break;
  }
  phonejournal::wipe(bytes,1024);phonejournal::wipe(out.block,sizeof out.block);
 }
 else if(ext==".wav"||ext==".au"){
  const bool law=ext==".au";
  const bool player=dev.player;
  jacce::notify::Wav w;
  {
   SharedSPILock lock;
   if(law){
    uint8_t h[note::headerSize];
    ok=f.read(h,sizeof h)==sizeof h&&note::parse(h,f.size(),w.offset,w.bytes);
    w.channels=1;w.rate=note::rate;
   }else ok=jacce::notify::wavHeader(f.size(),[&](uint32_t off,uint8_t* b,size_t n){return f.seek(off)&&f.read(b,n)==n;},w);
   if(ok)ok=f.seek(w.offset);
  }
  if(ok){
   const uint32_t stride=law?1:w.channels*2;
   if(player)transport.count=uint32_t((uint64_t(w.bytes/stride)*50+w.rate-1)/w.rate);
   uint32_t left=w.bytes;
   int16_t pcm[800];
   note::SpeechLevel level;
   Pcm out{dev};
   while(dev.ready()){
    if(player&&transport.seek!=UINT32_MAX){
     xQueueReset(dev.queue);
     uint32_t frame=transport.seek.exchange(UINT32_MAX);
     uint32_t offset=uint32_t(uint64_t(frame)*w.rate/50)*stride;
     SharedSPILock lock;
     if(offset>=w.bytes||!f.seek(w.offset+offset)){ok=false;break;}
     left=w.bytes-offset;transport.frame=frame;
     out.at=out.phase=out.count=0;out.sum=0;level={};
    }
    if(!left){
     if(!out.flush()){ok=false;break;}
     if(!player||!uxQueueMessagesWaiting(dev.queue))break;
     vTaskDelay(pdMS_TO_TICKS(10));continue;
    }
    unsigned n=std::min<unsigned>(law?800:sizeof pcm,left);
    n-=n%stride;
    auto* bytes=reinterpret_cast<uint8_t*>(pcm);
    if(!n||read(bytes,n)!=int(n)){ok=false;break;}
    if(law)for(unsigned i=n;i>0;--i)pcm[i-1]=note::decode(bytes[i-1]);
    if(player&&(law||path.rfind("int:/Voice/",0)==0||path.rfind("/Voice/",0)==0))level.apply(pcm,n/stride*w.channels);
    if(!out.feed(pcm,n/stride,w.channels,w.rate)){ok=false;break;}
    left-=n;
   }
   ok=ok&&dev.running();
  }
 }
 {SharedSPILock lock;f.close();}return ok;
}
__attribute__((noinline)) bool record(AudioPort& dev,const std::string& path,const std::string& destination){
 // Wait for TX teardown, not for the radio HTTP socket to finish closing.
 const uint32_t start=millis();
 while(!playbackReleased&&running()){
  if(millis()-start>=2500){reason=Error::AudioBusy;return false;}
  vTaskDelay(pdMS_TO_TICKS(10));
 }
 if(!running())return false;
 File f;uint8_t h[note::headerSize]{};
 FILE* flash=nullptr;
 auto active=[&]{return flash||bool(f);};
 auto append=[&](const uint8_t* src,size_t size){
  return flash?std::fwrite(src,1,size,flash):f.write(src,size);
 };
 bool ready=false;
 for(unsigned i=0;i<20&&running()&&!ready;i++){ready=dev.prepare(75,true);if(!ready)vTaskDelay(pdMS_TO_TICKS(25));}
 if(!ready){if(running())reason=Error::AudioUnavailable;return false;}
 uint32_t total=0;unsigned part=0;bool saved=false,internal=destination!="2";
 const bool automatic=destination=="0"||destination.empty();
 uint64_t remaining=0;
 fs::FS* volume=nullptr;std::string name,tmp;
 auto openPart=[&](){
  volume=drives::filesystem(internal?"int:/":"/");
  remaining=volume?drives::recordingBytes(internal):0;
  if(!remaining)return false;
  if(!volume->exists("/Voice")&&!volume->mkdir("/Voice"))return false;
  name=part?path.substr(0,path.size()-3)+"-"+std::to_string(part)+".au":path;
  tmp=name+".part";
  if(volume->exists(name.c_str())||volume->exists(tmp.c_str()))return false;
  if(internal){
   // Use checked close on INT. File::close discards write errors.
   const int fd=::open(("/internal"+tmp).c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);
   if(fd<0)return false;
   flash=::fdopen(fd,"wb");
   if(!flash){::close(fd);volume->remove(tmp.c_str());return false;}
   std::setvbuf(flash,notePage,_IOFBF,sizeof notePage);
  }else f=volume->open(tmp.c_str(),FILE_WRITE);
  note::header(h,UINT32_MAX);
  if(!active()||append(h,sizeof h)!=sizeof h){
   if(flash){std::fclose(flash);flash=nullptr;}else f.close();
   volume->remove(tmp.c_str());return false;
  }
  total=0;return true;
 };
 auto finish=[&](){
  if(!active())return true;
  bool ok;
  if(flash){
   // AU 0xffffffff means through EOF. Avoid rewriting the first flash
   // page and syncing metadata twice. Publish only after a checked close.
   const bool clean=!std::ferror(flash);
   ok=std::fclose(flash)==0&&clean;
   flash=nullptr;
  }else{
   note::header(h,total);
   ok=f.seek(0)&&f.write(h,sizeof h)==sizeof h;f.flush();f.close();
  }
  if(!total){volume->remove(tmp.c_str());return true;}
  if(!ok||volume->exists(name.c_str())||!volume->rename(tmp.c_str(),name.c_str()))return false;
  saved=true;++part;return true;
 };
 // The capture task stays at priority 7. Disk work should yield to the
 // panel task and share CPU time with input handling.
 vTaskPrioritySet(nullptr,1);
 auto* frames=recordBuffer;
 uint32_t nextCheck=65536;
 while(running()||uxQueueMessagesWaiting(dev.queue)){
  unsigned used=0;
  while(used<sizeof recordBuffer){
   if(dev.read(frames+used,160)!=160){if(running())reason=Error::CaptureFailed;break;}
   used+=160;
  }
  size_t offset=0;
  while(offset<used){
   // Internal storage uses a separate, reentrant filesystem on flash.
   // Acquire the display bus only for SD, including after a rollover.
   std::optional<SharedSPILock> bus;
   if(!internal)bus.emplace();
   if(!running())vTaskPrioritySet(nullptr,2);
   const bool check=internal&&total>=nextCheck;
   if(check)nextCheck=total+65536;
   if(active()&&(total>=1073741824u||remaining<used-offset||(check&&!handheld::storage::flash::aboveReserve(655360)))){
    if(!finish()){reason=Error::SdWrite;break;}
    if(internal&&!automatic){reason=Error::SdFull;break;}
    if(!internal&&remaining<used-offset){reason=Error::SdFull;break;}
    internal=false;
    continue; // reacquire the SPI bus before touching the SD volume
   }
   if(!active()&&!openPart()){
    if(internal&&automatic){internal=false;continue;}
    reason=!internal&&SD.cardType()==CARD_NONE?Error::NoSd:Error::SdFull;break;
   }
   size_t n=append(frames+offset,used-offset);
   if(n){offset+=n;total+=n;remaining-=n;continue;}
   if(!finish()||!internal||!automatic){reason=Error::SdFull;break;}
   internal=false;
  }
  if(reason!=Error::None)break;
  vTaskDelay(1);
 }
 dev.end();
 vTaskPrioritySet(nullptr,2);
 {
  std::optional<SharedSPILock> bus;
  if(!internal)bus.emplace();
  if(!finish())reason=Error::SdWrite;
 }
 return saved&&reason==Error::None;
}

// Separate HTTP/TLS latency from the decoder and I2S writes. One producer,
// one consumer. The reader and HTTP handle outlive the producer.
template<class Read> bool bufferedRadio(AudioPort& dev,Read read){
 StaticStreamBuffer_t control{};
 auto fifo=xStreamBufferCreateStatic(sizeof radioInput,1,radioInput,&control);
 struct Pump{Worker* owner;Read* read;StreamBufferHandle_t fifo;std::atomic<bool> stop{false};};
 static std::atomic<Pump*> activePump{nullptr};
 Pump pump{this,&read,fifo};
 auto produce=[](void*){
  uint8_t block[1536];
  for(;;){
   ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
   auto* p=activePump.load();
   if(!p)continue;
   while(p->owner->running()&&!p->stop){
    int n=(*p->read)(block,sizeof block);if(n<=0)break;
    for(int pos=0;pos<n&&p->owner->running()&&!p->stop;)
     pos+=xStreamBufferSend(p->fifo,block+pos,n-pos,pdMS_TO_TICKS(50));
   }
   // Hand back the reader, stream control block and HTTP client together.
   // No reference to the session is used beyond this publication.
   activePump.store(nullptr);
  }
 };
 bool ok=false;
 if(!inputTask)inputTask=xTaskCreateStatic(produce,"icy-input",sizeof inputStack,nullptr,4,inputStack,&inputControl);
 if(fifo&&inputTask){
  activePump.store(&pump);
  xTaskNotifyGive(inputTask);
  bool prime=true;
  ok=mp3(dev,[&](uint8_t* b,unsigned n)->int{
   if(prime){
    uint32_t start=millis();
    while(running()&&activePump.load()&&xStreamBufferBytesAvailable(fifo)<96000&&millis()-start<5000)vTaskDelay(pdMS_TO_TICKS(25));
    prime=false;
   }
   while(running()){
    auto got=xStreamBufferReceive(fifo,b,n,pdMS_TO_TICKS(50));
    if(got)return int(got);
    if(!activePump.load()&&!xStreamBufferBytesAvailable(fifo))return 0;
   }
   return -1;
  },true);
  pump.stop=true;
  while(activePump.load())vTaskDelay(1);
 }
 if(fifo)vStreamBufferDelete(fifo);
 return ok;
}
struct IcyHeaders{uint32_t interval=0;bool invalid=false;utility::StreamInfo info;};
static esp_err_t headerEvent(esp_http_client_event_t* ev){
 if(ev->event_id!=HTTP_EVENT_ON_HEADER||!ev->header_key||!ev->header_value||!ev->user_data)return ESP_OK;
 auto& h=*static_cast<IcyHeaders*>(ev->user_data);const char* k=ev->header_key;const char* v=ev->header_value;
 if(!strcasecmp(k,"icy-metaint")){
  char* end=nullptr;unsigned long n=std::strtoul(v,&end,10);
  if(!end||end==v||*end||n>1048576||!n||(h.interval&&h.interval!=n))h.invalid=true;else h.interval=uint32_t(n);
 }else{
  std::string* dest=nullptr;
  if(!strcasecmp(k,"icy-name"))dest=&h.info.station;
  else if(!strcasecmp(k,"icy-genre"))dest=&h.info.genre;
  else if(!strcasecmp(k,"icy-description"))dest=&h.info.description;
  else if(!strcasecmp(k,"icy-url"))dest=&h.info.url;
  else if(!strcasecmp(k,"icy-br"))dest=&h.info.bitrate;
  else if(!strcasecmp(k,"icy-sr"))dest=&h.info.sampleRate;
  else if(!strcasecmp(k,"content-type"))dest=&h.info.contentType;
  if(dest)*dest=jacce::text::sanitizeUntrusted(std::string(v,strnlen(v,512)),256);
 }return ESP_OK;
}

struct FeedHeaders { std::string location; };
static esp_err_t feedHeader(esp_http_client_event_t* ev){
 if(ev->event_id==HTTP_EVENT_ON_HEADER && ev->header_key && ev->header_value &&
    !strcasecmp(ev->header_key,"Location") && strnlen(ev->header_value,513)<=512)
  static_cast<FeedHeaders*>(ev->user_data)->location=ev->header_value;
 return ESP_OK;
}
__attribute__((noinline)) bool receiveFeed(utility::FeedDownload& feed,esp_http_client_handle_t h,int64_t length){
 if(!reserveFeed(feed.data,feed.goal(length)))return false;
 char block[utility::FeedDownload::block];
 const uint32_t started=millis();
 while((!h||running())&&!feed.complete(length)&&millis()-started<35000){
  const auto ask=feed.next(length);
  const int n=h?esp_http_client_read(h,block,ask):utility::feedSample(block,ask,feed.data.size());
  if(n<=0||size_t(n)>ask)break;
  feed.data.append(block,n);
 }
 return true;
}
__attribute__((noinline)) bool fetchFeed(const Job& j,FeedReport* check=nullptr){
 struct ifreq route{};
 if(j.dest.empty()||j.dest.size()>=sizeof(route.ifr_name))return false;
 std::memcpy(route.ifr_name,j.dest.c_str(),j.dest.size());
 std::string diagnostic;
 for(unsigned attempt=0;attempt<(check?2u:3u)&&running();++attempt){
  if(check)*check={};
  if(attempt)for(unsigned i=0;i<attempt*10&&running();++i)vTaskDelay(pdMS_TO_TICKS(100));
  std::string url=j.target;
  bool transient=true;
  for(unsigned hop=0;hop<=3&&running();++hop){
   FeedHeaders headers;
   esp_http_client_config_t cfg{};
   cfg.url=url.c_str();cfg.if_name=&route;cfg.crt_bundle_attach=esp_crt_bundle_attach;
   if(!check){cfg.event_handler=feedHeader;cfg.user_data=&headers;}
   cfg.disable_auto_redirect=true;
   cfg.timeout_ms=12000;cfg.buffer_size=2048;cfg.user_agent="jacceOS/0.5d RSS";
   auto h=esp_http_client_init(&cfg);
   if(!h){reason=Error::NoMemory;return false;}
   struct Client {esp_http_client_handle_t h;~Client(){esp_http_client_cleanup(h);}} client{h};
   esp_http_client_set_header(h,"Accept","application/rss+xml, application/atom+xml, application/xml, text/xml, */*");
   esp_http_client_set_header(h,"Accept-Encoding","identity");
   esp_http_client_set_header(h,"Connection","close");
   const auto error=esp_http_client_open(h,0);
   const int64_t length=error==ESP_OK?esp_http_client_fetch_headers(h):-1;
   if(length<0){
    if(error==ESP_ERR_NO_MEM){reason=Error::NoMemory;return false;}
    int tls=0,flags=0;
    esp_http_client_get_and_clear_last_tls_error(h,&tls,&flags);
    if(check){
     check->failure=flags||tls?-5:error==ESP_OK?-6:-4;
     if(flags || tls)return false;
     break;
    }
    diagnostic=flags||tls?"TLS "+std::to_string(tls)+" / "+std::to_string(flags):
      std::string(error==ESP_OK?"HTTP headers ":"TCP ")+esp_err_to_name(error)+" / "+std::to_string(esp_http_client_get_errno(h));
    if(flags)transient=false;
    break;
   }
   const int code=esp_http_client_get_status_code(h);
   if(code!=200){
    if(check){
     check->failure=-6;
     if(code==408 || code==502 || code==503 || code==504)break;
     return false;
    }
    diagnostic="HTTP "+std::to_string(code);
    if(code==301||code==302||code==303||code==307||code==308){
     auto next=utility::feedRedirect(url,headers.location);
     if(!next.empty()&&hop<3){url=std::move(next);continue;}
    }
    transient=code==408 || code==429 || code>=500;
    break;
   }
   utility::FeedDownload feed;
   if(!receiveFeed(feed,h,length)){reason=Error::NoMemory;return false;}
   if(!running())return false;
   if(check){
    check->bytes=feed.data.size();
    if(length>0?uint64_t(length)!=check->bytes:!esp_http_client_is_complete_data_received(h)){
     check->failure=-7;
     break;
    }
    utility::FeedCursor cursor(feed.data);
    std::string title;
    while(cursor.next(title)){
     ++check->items;
     if(!cursor.read(std::move(title)).summary.empty())++check->summaries;
    }
    check->failure=-8;
    return check->items!=0;
   }
   if(feed.usable()){
    std::lock_guard<std::mutex> l(guard);
    if(!running())return false;
    output=std::move(feed.data);
    return true;
   }
   transient=!feed.complete(length)&&!esp_http_client_is_complete_data_received(h);
   diagnostic=std::string(transient?"HTTP 200 / incomplete ":"RSS/Atom XML / ")+std::to_string(feed.data.size())+" B";
   break;
  }
  if(!transient)break;
 }
 if(running()){
  std::lock_guard<std::mutex> l(guard);
   if(running())output=std::move(diagnostic);
 }
 return false;
}
__attribute__((noinline)) bool radio(const Job& j){
 IcyHeaders metadata;esp_http_client_config_t cfg{};cfg.event_handler=headerEvent;cfg.user_data=&metadata;cfg.url=j.target.c_str();cfg.timeout_ms=3000;cfg.buffer_size=4096;cfg.disable_auto_redirect=true;cfg.crt_bundle_attach=esp_crt_bundle_attach;

 struct ifreq route{};if(j.dest.empty()||j.dest.size()>=sizeof(route.ifr_name))return false;
 std::memcpy(route.ifr_name,j.dest.c_str(),j.dest.size());cfg.if_name=&route;
 auto h=esp_http_client_init(&cfg);if(!h)return false;bool ok=false;

 esp_http_client_set_header(h,"Icy-MetaData","1");
 if(esp_http_client_open(h,0)==ESP_OK){
  esp_http_client_fetch_headers(h);
  if(esp_http_client_get_status_code(h)==200){
   esp_http_client_set_timeout_ms(h,1800);
   {std::lock_guard<std::mutex> l(guard);stream=metadata.info;}
   auto reader=[&](uint8_t* b,unsigned n)->int{
    for(unsigned retry=0;retry<5&&running();++retry){
     int got=esp_http_client_read(h,reinterpret_cast<char*>(b),n);
     if(got>0){std::lock_guard<std::mutex> l(guard);stream.bytes=utility::saturatingAdd(stream.bytes,uint64_t(got));}
     if(got!=-ESP_ERR_HTTP_EAGAIN)return got;
    }return -1;
   };
   if(!metadata.invalid){utility::IcyReader icy(metadata.interval);ok=bufferedRadio(ports[1],[&](uint8_t* b,unsigned n){return icy.read(b,n,reader,[this](const std::string& block){auto title=jacce::text::sanitizeUntrusted(utility::icyField(block,"StreamTitle"),256);std::lock_guard<std::mutex> l(guard);if(!title.empty()||block.find("StreamTitle='';")!=std::string::npos)stream.title=std::move(title);});});}
  }
  esp_http_client_close(h);
 }
 esp_http_client_cleanup(h);return ok;
}
#include "FileTransfer.inc"
 // Each mode has a different task stack budget. Keep decoder, probe
 // and recorder scratch buffers out of the shared dispatch frame.
 __attribute__((noinline)) bool runProbe(const Job& j){
   auto publish=[this](const char* line){std::lock_guard<std::mutex> l(guard);output+=line;};
   reason=probe::run(j.target,j.dest,j.mode==Mode::Trace,cancel,publish);
   return running()&&reason==Error::None;
 }
 __attribute__((noinline)) bool playPrivate(AudioPort& dev,const Job& j){
  Pcm out{dev};
  bool ok=rec::play(j.target.substr(1),[&](const int16_t* p,unsigned n,unsigned ch,unsigned rate){
   return out.feed(p,n,ch,rate);
  })&&out.flush();
  phonejournal::wipe(out.block,sizeof out.block);
  return ok;
 }
 __attribute__((noinline)) bool execute(){
  auto& j=pending;
  const unsigned mode=unsigned(j.mode);
  if(j.mode==Mode::Ping||j.mode==Mode::Trace)return runProbe(j);
  if(j.mode==Mode::Copy)return batchCopy(j);
  if(j.mode==Mode::Fetch)return fetchFeed(j);
  auto& dev=ports[mode==5?3:mode];
  dev.cancelled=&cancel;
  dev.progress=j.mode==Mode::Record?0:millis();
  if(j.mode==Mode::Record){
   if(j.dest=="C"||j.dest.size()==2){
    bool ok=rec::capture(cancel,j.dest=="C",j.target,j.dest.back());
    if(!ok)reason=Error::CaptureFailed;
    return ok;
   }
   return record(dev,j.target,j.dest);
  }
  bool ready=false;
  for(unsigned i=0;i<20&&running()&&!ready;i++){
   ready=dev.prepare(75,false);if(!ready)vTaskDelay(pdMS_TO_TICKS(25));
  }
  if(!ready){if(running())reason=Error::AudioUnavailable;return false;}
  bool ok;
  if(j.mode==Mode::Play&&j.dest=="JCR")ok=playPrivate(dev,j);
  else ok=j.mode==Mode::Stream?radio(j):play(dev,j.target);
  if(running())dev.drain();
  dev.end();
  return ok;
 }
 void run(){
  bool ok=execute();
  if(!ok&&reason==Error::None&&!cancel)reason=Error::Invalid;
  std::lock_guard<std::mutex> lock(lifecycle);
  if(pending.dest=="JCR"){
   rec::failure=!ok&&!cancel;
   rec::privatePlay=false;
  }
  pending={};
  releaseJob();
  state=ok?2:cancel&&reason==Error::None?0:-1;
 }
};
Worker workers[utility::jobCount];
constexpr unsigned fetch=unsigned(Mode::Fetch);
constexpr unsigned sizes[]={16384,16384,12288,14336,8192,16384,6144,6144};
// The decoder uses a large stack. Reserve the radio stack up front so
// opening tools before starting playback cannot fragment it away.
alignas(16) StackType_t radioStack[16384/sizeof(StackType_t)];
StaticTask_t radioControl;
TaskHandle_t radioTask=nullptr;
// This job only reads sockets and works in RAM. Keep flash writes, file
// operations and NVS out of this task. Boot reserves the whole stack so a
// fragmented internal heap cannot prevent a fetch after radio playback.
#if CONFIG_IDF_TARGET_ESP32S3 && CONFIG_FREERTOS_TASK_CREATE_ALLOW_EXT_MEM
EXT_RAM_BSS_ATTR
#endif
alignas(16) StackType_t feedStack[sizes[fetch]/sizeof(StackType_t)];
StaticTask_t feedControl;
TaskHandle_t feedTask=nullptr;
std::atomic<int> sampleResult{0};
constexpr int testing=-3;
// This slot never owns the reader's pending job, output or error. Its
// aggregate result is published only after closing the HTTP client.
Worker publicReader;
std::atomic<int> publicState{-1};
FeedReport publicReport;
unsigned attemptedFeeds=0;
void runPublicFeed(){
 FeedReport report;
 int result=-3;
 if(std::time(nullptr)>=1735689600){
  if(publicReader.fetchFeed(publicReader.pending,&report))result=1;
  else result=publicReader.reason==Error::NoMemory?-9:report.failure;
 }
 report.stackFree=uxTaskGetStackHighWaterMark(nullptr);
 std::lock_guard<std::mutex> lock(lifecycle);
 publicReader.pending={};
 releaseJob();
 publicReport=report;
 publicState=publicReader.cancel?-2:result;
}
// Probes only use sockets and RAM. Keep their stacks out of DMA-capable memory.
EXT_RAM_BSS_ATTR alignas(16) StackType_t probeStacks[2][6144/sizeof(StackType_t)];
StaticTask_t probeControl[2];
TaskHandle_t probeTasks[2]{};
void persistentLoop(void* arg){
 auto& worker=*static_cast<Worker*>(arg);
 for(;;){
  ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
  if(&worker==&workers[fetch]&&sampleResult==testing){
   int count;
   {
    utility::FeedDownload feed;
    count=worker.receiveFeed(feed,nullptr,feed.limit)?utility::countSample(feed):-2;
   }
   sampleResult=count;
  }else{
   if(&worker==&workers[fetch]&&publicState==0)runPublicFeed();
   // A real request can preempt the diagnostic while its blocking read
   // drains. Notifications may coalesce, so also check the user slot now.
   if(worker.state==1)worker.run();
  }
 }
}
bool wakeFeed(){
 if(!feedTask)feedTask=xTaskCreateStatic(persistentLoop,"rss",sizeof feedStack,&workers[fetch],utility::priority(fetch),feedStack,&feedControl);
 if(!feedTask)return false;
 xTaskNotifyGive(feedTask);
 return true;
}
void runOnce(void* arg){
 static_cast<Worker*>(arg)->run();vTaskDelete(nullptr);
}
}
int feedSelfTest(){
 {
  std::lock_guard<std::mutex> lock(lifecycle);
  if(active()||sampleResult==testing)return -1;
  sampleResult=testing;
  if(!wakeFeed()){sampleResult=-2;return -2;}
 }
 const auto start=millis();
 while(sampleResult==testing&&millis()-start<2000)vTaskDelay(1);
 return sampleResult.load();
}
bool startPublicFeed(unsigned id,const char* ifname){
 static constexpr const char* urls[]={
  "https://www.ansa.it/sito/notizie/topnews/topnews_rss.xml",
  "https://www.rfc-editor.org/rfcrss.xml",
  "https://feeds.bbci.co.uk/news/rss.xml"
 };
 struct ifreq route{};
 if(id<1||id>3||!ifname||!*ifname||strnlen(ifname,sizeof route.ifr_name)>=sizeof route.ifr_name)return false;
 std::lock_guard<std::mutex> lock(lifecycle);
 const auto bit=1u<<id;
 if(active()||sampleResult==testing||(attemptedFeeds&bit))return false;
 publicReader.pending={Mode::Fetch,urls[id-1],ifname};
 publicReader.reason=Error::None;
 publicReader.cancel=false;
 publicReport={};
 acquireJob();
 publicState=0;
 if(!wakeFeed()){
  publicState=-9;
  releaseJob();
  publicReader.pending={};
  return false;
 }
 attemptedFeeds|=bit;
 return true;
}
int publicFeedResult(size_t& bytes,unsigned& items,unsigned& summaries,unsigned& stackFree){
 std::lock_guard<std::mutex> lock(lifecycle);
 bytes=publicReport.bytes;
 items=publicReport.items;
 summaries=publicReport.summaries;
 stackFree=publicReport.stackFree;
 return publicState.load();
}
void cancelPublicFeed(){publicReader.cancel=true;}
bool start(Mode mode,const std::string& target,const std::string& dest,const std::vector<std::string>* files,bool cut){
 const auto n=unsigned(mode);
 if(n>=utility::jobCount)return false;
 if(mode==Mode::Copy){if(!utility::storagePath(target)||!utility::storagePath(dest)||utility::volumeRoot(target)||utility::volumeRoot(dest)||target==dest)return false;}else if(mode==Mode::Play&&utility::internalPath(target)){if(!utility::storagePath(target))return false;}else if(mode==Mode::Play||mode==Mode::AlarmPlay||mode==Mode::Record){if(!utility::userPath(target)||target=="/")return false;}
 else if(mode==Mode::Ping||mode==Mode::Trace){if(!utility::validHost(target))return false;}
 else if(target.size()>512||(target.rfind("https://",0)!=0&&target.rfind("http://",0)!=0)||target.find('@')!=std::string::npos||target.find_first_of("\r\n\t ")!=std::string::npos)return false;
 std::lock_guard<std::mutex> lock(lifecycle);
 auto& w=workers[n];
 if(w.state==1||(n==fetch&&sampleResult==testing))return false;
 if(n==fetch&&publicState==0)cancelPublicFeed();
 if((mode==Mode::Stream||mode==Mode::Play)&&workers[2].state==1)return false;
 if(mode==Mode::Play)transport.reset();
 w.cancel=false;w.reason=Error::None;
 {std::lock_guard<std::mutex> data(w.guard);w.output.clear();if(n==1)w.stream={};}
 if(utility::audioJob(n)&&!(mode==Mode::Record&&(dest=="C"||dest.size()==2))&&!ensureMixer()){w.reason=Error::NoMemory;w.state=-1;return false;}
 if(mode==Mode::AlarmPlay)ports[3].progress=millis();
 if(mode==Mode::Record){rec::nativeNote=dest.size()==2;capturedFrames=0;ports[2].progress=0;workers[0].cancel=true;wakePlayer();workers[1].cancel=true;}
 w.pending={mode,target,dest};
 if(files){w.pending.files=*files;w.pending.cut=cut;}
 w.state=1;
 acquireJob();
 constexpr const char* names[]={"player","radio","recorder","rss","copy","alarm-pcm","ping","trace"};
 if(mode==Mode::Fetch){
  if(wakeFeed())return true;
 }else if(mode==Mode::Stream){
  if(!radioTask)radioTask=xTaskCreateStatic(persistentLoop,names[n],sizeof radioStack,&w,utility::priority(n),radioStack,&radioControl);
  if(radioTask){xTaskNotifyGive(radioTask);return true;}
 }else if(mode==Mode::Ping||mode==Mode::Trace){
  const unsigned i=n-unsigned(Mode::Ping);
  auto& task=probeTasks[i];
  if(!task)task=xTaskCreateStatic(persistentLoop,names[n],sizeof probeStacks[i],&w,utility::priority(n),probeStacks[i],&probeControl[i]);
  if(task){xTaskNotifyGive(task);return true;}
 }else if(xTaskCreate(runOnce,names[n],sizes[n],&w,utility::priority(n),nullptr)==pdPASS)return true;
 releaseJob();
 w.pending={};w.reason=Error::NoMemory;w.state=-1;
 return false;
}
int status(unsigned n){return n<utility::jobCount?workers[n].state.load():0;}
note::State noteState(){
 const uint32_t target=transport.seek.load();
 return {target==UINT32_MAX?transport.frame.load():target,transport.count.load(),transport.paused.load()};
}
void noteControl(int seconds){
 if(status(0)!=1)return;
 if(!seconds){
  std::lock_guard<std::mutex> lock(lifecycle);
  if(status(0)==1 && !(transport.paused=!transport.paused)){
   wakePlayer();
   xTaskNotifyGive(mixerTask);
  }
  return;
 }
 const auto s=noteState();
 if(s.count)transport.seek=note::jump(s.frame,seconds,s.count);
}
bool recording(){return status(2)==1;}
bool alarmPlaying(){return status(5)==1;}
bool audioActive(){return status(0)==1||status(1)==1||recording()||alarmPlaying();}
bool active(){for(auto& w:workers)if(w.state==1)return true;return publicState==0;}
void resetStream(){auto& w=workers[1];std::lock_guard<std::mutex> l(w.guard);w.stream={};}
utility::StreamInfo streamInfo(){auto& w=workers[1];std::lock_guard<std::mutex> l(w.guard);return w.stream;}
void stop(unsigned n){
 if(n>=utility::jobCount)return;
 workers[n].cancel=true;
 if(!n){std::lock_guard<std::mutex> lock(lifecycle);wakePlayer();}
}
void stop(){cancelPublicFeed();for(unsigned i=0;i<utility::jobCount;++i)stop(i);}
uint32_t lastAudioProgress(){return ports[3].progress.load();}
void stopRecording(){stop(2);}
void stopNetwork(){cancelPublicFeed();for(unsigned i:{1,3,6,7})stop(i);}
void stopAudio(){for(unsigned i:{0,1,2})stop(i);}
utility::Error error(unsigned n){return n<utility::jobCount?workers[n].reason.load():Error::Invalid;}
bool networkActive(){for(unsigned i:{1,3,6,7})if(status(i)==1&&!workers[i].cancel)return true;return publicState==0&&!publicReader.cancel;}
size_t feedBytes(){
 auto& w=workers[fetch];
 std::lock_guard<std::mutex> lock(w.guard);
 return utility::feedAllocation(w.output);
}
bool releaseFeed(){
 auto& w=workers[fetch];
 std::lock_guard<std::mutex> lock(w.guard);
 const bool changed=w.state==1||utility::feedAllocation(w.output);
 w.cancel=true;
 std::string{}.swap(w.output);
 return changed;
}
size_t taskBytes(unsigned n){
 if(n>=utility::jobCount)return 0;
 auto& w=workers[n];
 std::lock_guard<std::mutex> lock(w.guard);
 // All network workers retain their dedicated stacks between requests.
 return (utility::networkJob(n)||w.state==1?sizes[n]:0)+utility::feedAllocation(w.output)+
        (n==unsigned(Mode::Stream)?sizeof inputStack+sizeof radioInput:0);
}
std::string result(unsigned n){
 if(n==2){
  if(rec::nativeNote){
   auto t=rec::duration.load();char line[48];snprintf(line,sizeof line,"U22 WAV  %02u:%02u:%02u",unsigned(t/3600),unsigned(t/60%60),unsigned(t%60));return line;
  }
  const auto code=ports[2].progress.load();
  if(!code)return {};
  const unsigned sec=capturedFrames.load()/50;
  char time[40];
  std::snprintf(time,sizeof time,"G.711u %s   %02u:%02u:%02u",code==1?"HW":"SW",sec/3600,sec/60%60,sec%60);
  return time;
 }
 if(n>=utility::jobCount)return {};
 auto& w=workers[n];std::lock_guard<std::mutex> l(w.guard);
 // RSS has one consumer. Transfer ownership without retaining a second
 // copy until another job happens to replace it.
 if(n==fetch&&w.state!=1)return std::move(w.output);
 return w.output;
}
}
