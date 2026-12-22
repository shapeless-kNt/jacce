#include "usbnet/UsbStorage.h"
#include "UtilityWorker.h"
#include "ui/UtilityCore.h"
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
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <minimp3.h>
#include <atomic>
#include <mutex>
#include <memory>
#include <cstring>
namespace jacce::fw::utilityworker {
namespace {
using utility::Error;
std::atomic<Error> reason{Error::None};
std::atomic<uint32_t> audioProgress{0};std::atomic<int> state{0};std::atomic<Mode> currentMode{Mode::Play};std::atomic<bool> cancel{false};std::mutex guard;std::string output;utility::StreamInfo stream;
struct Job{Mode mode;std::string target,dest;};
using handheld::voice::AudioDevice;
bool running(){return !cancel.load();}
struct Pcm {
 AudioDevice& dev;unsigned rate=0,phase=0,count=0,at=0;int32_t sum=0;int16_t block[160]{};
 bool feed(const int16_t* in,unsigned frames,unsigned channels,unsigned hz){
  if(hz<8000||hz>48000||(channels!=1&&channels!=2))return false;
  if(rate!=hz){rate=hz;phase=0;count=0;sum=0;}
  for(unsigned i=0;i<frames&&running();i++){sum+=channels==1?in[i]:(int32_t(in[i*2])+in[i*2+1])/2;++count;phase+=8000;
   if(phase>=rate){phase-=rate;block[at++]=int16_t(sum/int(count));count=0;sum=0;if(at==160){if(dev.write(block,160)!=160)return false;if(std::any_of(block,block+160,[](int16_t v){return v>64||v<-64;}))audioProgress=millis();at=0;}}
  }return running();
 }
 bool flush(){if(at){std::fill(block+at,block+160,0);if(dev.write(block,160)!=160)return false;if(std::any_of(block,block+160,[](int16_t v){return v>64||v<-64;}))audioProgress=millis();at=0;}return true;}
};
// The single worker serializes SD and HTTP decoding, so both can reuse this storage.
struct DecoderStorage{
 uint8_t bytes[8192];
 int16_t pcm[2304];
 mp3dec_t dec;
};
EXT_RAM_BSS_ATTR DecoderStorage decoderStorage;
template<class Reader> bool mp3(AudioDevice& dev,Reader read,bool station=false){
 auto& [bytes,pcm,dec]=decoderStorage;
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
bool play(AudioDevice& dev,const std::string& path){
 File f;{SharedSPILock lock(pdMS_TO_TICKS(100));if(!lock.locked()||SD.cardType()==CARD_NONE)return false;f=SD.open(path.c_str(),FILE_READ);if(!f||f.isDirectory())return false;}
 auto read=[&](uint8_t* b,unsigned n)->int{SharedSPILock lock(pdMS_TO_TICKS(100));if(!lock.locked())return -1;return f.read(b,n);};
 bool ok=false;auto ext=path.substr(path.find_last_of('.')==std::string::npos?path.size():path.find_last_of('.'));for(auto& c:ext)c=char(std::tolower((unsigned char)c));
 if(ext==".mp3")ok=mp3(dev,read);
 else if(ext==".wav"){
  jacce::notify::Wav w;
  {SharedSPILock lock(pdMS_TO_TICKS(100));if(lock.locked())ok=jacce::notify::wavHeader(f.size(),[&](uint32_t off,uint8_t* b,size_t n){return f.seek(off)&&f.read(b,n)==n;},w)&&f.seek(w.offset);}
  if(ok){Pcm out{dev};uint32_t left=w.bytes;int16_t pcm[512];while(left&&running()){unsigned n=std::min<unsigned>(sizeof pcm,left);n-=n%(w.channels*2);if(!n||read(reinterpret_cast<uint8_t*>(pcm),n)!=int(n)||!out.feed(pcm,n/(w.channels*2),w.channels,w.rate)){ok=false;break;}left-=n;}if(ok)ok=out.flush();}
 }
 {SharedSPILock lock;f.close();}return ok;
}
void put32(uint8_t* b,uint32_t v){for(int i=0;i<4;i++)b[i]=uint8_t(v>>(i*8));}
bool record(AudioDevice& dev,const std::string& path){
 const auto temp=path+".part";File f;uint8_t h[44]{};memcpy(h,"RIFF",4);memcpy(h+8,"WAVEfmt ",8);put32(h+16,16);h[20]=1;h[22]=1;put32(h+24,8000);put32(h+28,16000);h[32]=2;h[34]=16;memcpy(h+36,"data",4);
 {SharedSPILock lock(pdMS_TO_TICKS(350));
  if(!lock.locked()){reason=Error::Busy;return false;}
  if(SD.cardType()==CARD_NONE){reason=Error::NoSd;return false;}
  if(SD.exists(path.c_str())||SD.exists(temp.c_str())){reason=Error::SdWrite;return false;}
  f=SD.open(temp.c_str(),FILE_WRITE);
  if(!f||f.write(h,44)!=44){f.close();SD.remove(temp.c_str());reason=Error::SdWrite;return false;}}

 bool ready=false;
 for(unsigned i=0;i<20&&running()&&!ready;i++){ready=dev.prepare(75,true);if(!ready)vTaskDelay(pdMS_TO_TICKS(25));}
 if(!ready){if(running())reason=dev.error()==handheld::voice::Code::Busy?Error::AudioBusy:Error::AudioUnavailable;
  SharedSPILock lock;f.close();SD.remove(temp.c_str());return false;}
 uint32_t total=0;bool ok=true;int16_t frames[160*5];unsigned used=0;
 while(running()&&total+used*2<16000*300){
  if(dev.read(frames+used,160)!=160){reason=Error::CaptureFailed;ok=false;break;}used+=160;
  if(used==800){SharedSPILock lock(pdMS_TO_TICKS(350));if(!lock.locked()||f.write(reinterpret_cast<uint8_t*>(frames),used*2)!=used*2){reason=Error::SdWrite;ok=false;break;}total+=used*2;used=0;}
 }
 dev.end();
 {SharedSPILock lock;
  if(ok&&used){ok=f.write(reinterpret_cast<uint8_t*>(frames),used*2)==used*2;if(ok)total+=used*2;else reason=Error::SdWrite;}
  put32(h+4,total+36);put32(h+40,total);ok=ok&&total&&f.seek(0)&&f.write(h,44)==44;f.flush();f.close();
  if(ok)ok=!SD.exists(path.c_str())&&SD.rename(temp.c_str(),path.c_str());
  if(!ok){SD.remove(temp.c_str());if(reason==Error::None&&total)reason=Error::SdWrite;}}
 return ok;
}
struct IcyHeaders{uint32_t interval=0;bool invalid=false;utility::StreamInfo info;};
esp_err_t headerEvent(esp_http_client_event_t* ev){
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

bool network(const Job& j,AudioDevice& dev){
 IcyHeaders metadata;esp_http_client_config_t cfg{};cfg.event_handler=headerEvent;cfg.user_data=&metadata;cfg.url=j.target.c_str();cfg.timeout_ms=8000;cfg.disable_auto_redirect=true;cfg.crt_bundle_attach=esp_crt_bundle_attach;

 struct ifreq route{};if(j.dest.empty()||j.dest.size()>=sizeof(route.ifr_name))return false;
 std::memcpy(route.ifr_name,j.dest.c_str(),j.dest.size());cfg.if_name=&route;
 auto h=esp_http_client_init(&cfg);if(!h)return false;bool ok=false;

 if(j.mode==Mode::Stream)esp_http_client_set_header(h,"Icy-MetaData","1");
 if(esp_http_client_open(h,0)==ESP_OK){
  auto length=esp_http_client_fetch_headers(h);
  if((length>=0||j.mode==Mode::Stream)&&esp_http_client_get_status_code(h)==200){
   esp_http_client_set_timeout_ms(h,1800);
   if(j.mode==Mode::Stream){std::lock_guard<std::mutex> l(guard);stream=metadata.info;}
   auto reader=[&](uint8_t* b,unsigned n)->int{
    for(unsigned retry=0;retry<5&&running();++retry){
     int got=esp_http_client_read(h,reinterpret_cast<char*>(b),n);
     if(got>0&&j.mode==Mode::Stream){std::lock_guard<std::mutex> l(guard);stream.bytes=utility::saturatingAdd(stream.bytes,uint64_t(got));}
     if(got!=-ESP_ERR_HTTP_EAGAIN)return got;
    }return -1;
   };
   if(j.mode==Mode::Stream&&!metadata.invalid){utility::IcyReader icy(metadata.interval);ok=mp3(dev,[&](uint8_t* b,unsigned n){return icy.read(b,n,reader,[](const std::string& block){auto title=jacce::text::sanitizeUntrusted(utility::icyField(block,"StreamTitle"),256);std::lock_guard<std::mutex> l(guard);if(!title.empty()||block.find("StreamTitle='';")!=std::string::npos)stream.title=std::move(title);});},true);}
   else if(j.mode==Mode::Fetch&&length<=65536){std::string data;char b[1024];while(running()&&data.size()<65536){int n=reader(reinterpret_cast<uint8_t*>(b),std::min<unsigned>(sizeof b,65536-data.size()));if(n<0)break;if(!n){ok=true;break;}data.append(b,n);}
    if(ok){std::lock_guard<std::mutex> l(guard);output=std::move(data);}
   }
  }
  esp_http_client_close(h);
 }
 esp_http_client_cleanup(h);return ok;
}
bool copyFile(const std::string& source,const std::string& dest){
 const std::string temp=dest+".jaccetmp";if(!utility::storagePath(temp))return false;
 File in,out;
 fs::FS* dst=nullptr;
 const auto* tmp=drives::localPath(temp);
 const auto* target=drives::localPath(dest);uint32_t left=0;
 {
  SharedSPILock lock(pdMS_TO_TICKS(100));
  if(!lock.locked()) return false;
  auto* src=drives::filesystem(source);
  dst=drives::filesystem(dest);
  if(!src||!dst||dst->exists(target)||dst->exists(tmp))return false;
  in=src->open(drives::localPath(source),FILE_READ);if(!in||in.isDirectory())return false;
  left=in.size();out=dst->open(tmp,FILE_WRITE);if(!out)return false;
 }
 bool ok=true;std::unique_ptr<uint8_t[]> buffer(new(std::nothrow) uint8_t[4096]);if(!buffer)ok=false;
 while(ok&&left&&running()){
  unsigned n=std::min<uint32_t>(left,4096);
  {SharedSPILock lock(pdMS_TO_TICKS(100));if(!lock.locked()||in.read(buffer.get(),n)!=n||out.write(buffer.get(),n)!=n){ok=false;break;}}
  left-=n;vTaskDelay(1);
 }
 {
  SharedSPILock lock;in.close();out.flush();out.close();
  ok=ok&&!left&&running()&&!dst->exists(target)&&dst->rename(tmp,target);
  if(!ok)dst->remove(tmp);
 }
 return ok;
}
// Keep the internal stack available even after long periods of heap fragmentation.
alignas(16) StackType_t workerStack[16384 / sizeof(StackType_t)];
StaticTask_t workerControl;
TaskHandle_t worker=nullptr;
Job pending;
void execute(Job* j){
 AudioDevice dev;bool ok=false;
 bool audio=j->mode==Mode::Play||j->mode==Mode::AlarmPlay||j->mode==Mode::Stream;
 bool ready=!audio;
 if(j->mode==Mode::Record){
  SharedSPILock lock(pdMS_TO_TICKS(350));
  if(!lock.locked())reason=Error::Busy;
  else if(SD.cardType()==CARD_NONE)reason=Error::NoSd;
  else if(!SD.exists("/Voice")&&!SD.mkdir("/Voice"))reason=Error::SdWrite;
 }
 if(j->mode==Mode::Record)ready=reason==Error::None;
 if(audio&&reason==Error::None)for(unsigned i=0;i<20&&running()&&!ready;i++){ready=dev.prepare(75,false);if(!ready)vTaskDelay(pdMS_TO_TICKS(25));}
 if(!ready&&reason==Error::None&&running())reason=dev.error()==handheld::voice::Code::Busy?Error::AudioBusy:Error::AudioUnavailable;
 if(ready){
  if(j->mode==Mode::Ping||j->mode==Mode::Trace){
   auto publish=[](const char* line){std::lock_guard<std::mutex> l(guard);output+=line;};
   reason=probe::run(j->target,j->dest,j->mode==Mode::Trace,cancel,publish);
   ok=running()&&reason==Error::None;
  }
  else if(j->mode==Mode::Play||j->mode==Mode::AlarmPlay)ok=play(dev,j->target);
  else if(j->mode==Mode::Record)ok=record(dev,j->target);
  else if(j->mode==Mode::Copy)ok=copyFile(j->target,j->dest);else ok=network(*j,dev);
  if(audio){if(running())dev.drain();else dev.flush();dev.end();}
 }
 if(!ok&&reason==Error::None&&!cancel.load())reason=Error::Invalid;
 *j={};pm::hold(pm::Hold::Utility,false);state=ok?2:cancel.load()&&reason==Error::None?0:-1;
}
void task(void*){
 for(;;){
  ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
  execute(&pending);
 }

}
}
bool start(Mode mode,const std::string& target,const std::string& dest){
 if(mode==Mode::Copy){if(!utility::storagePath(target)||!utility::storagePath(dest)||utility::volumeRoot(target)||utility::volumeRoot(dest)||target==dest)return false;}else if(mode==Mode::Play||mode==Mode::AlarmPlay||mode==Mode::Record){if(!utility::userPath(target)||target=="/")return false;}
 else if(mode==Mode::Ping||mode==Mode::Trace){if(!utility::validHost(target))return false;}
 else if(target.size()>512||(target.rfind("https://",0)!=0&&target.rfind("http://",0)!=0)||target.find('@')!=std::string::npos||target.find_first_of("\r\n\t ")!=std::string::npos)return false;
 int old=state.load();if(old==1||!state.compare_exchange_strong(old,1))return false;cancel=false;reason=Error::None;currentMode=mode;audioProgress=millis();{std::lock_guard<std::mutex> l(guard);output.clear();if(mode==Mode::Stream)stream={};}
 if(!worker)worker=xTaskCreateStatic(task,"utility",sizeof workerStack,nullptr,1,workerStack,&workerControl);
 if(!worker){reason=Error::NoMemory;state=-1;return false;}
 pending={mode,target,dest};
 pm::hold(pm::Hold::Utility,true);
 xTaskNotifyGive(worker);
 return true;
}
void resetStream(){std::lock_guard<std::mutex> l(guard);stream={};}
utility::StreamInfo streamInfo(){std::lock_guard<std::mutex> l(guard);return stream;}
void stop(){cancel=true;}void stopNormal(){if(currentMode!=Mode::AlarmPlay)stop();}uint32_t lastAudioProgress(){return audioProgress.load();}bool alarmPlaying(){return currentMode==Mode::AlarmPlay&&state==1;}void stopRecording(){if(currentMode==Mode::Record)stop();}void stopNetwork(){if(currentMode==Mode::Stream||currentMode==Mode::Fetch||currentMode==Mode::Ping||currentMode==Mode::Trace)stop();}void stopAudio(){auto m=currentMode.load();if(m==Mode::Play||m==Mode::Stream||m==Mode::Record)stop();}int status(){return state.load();}utility::Error error(){return reason.load();}bool networkActive(){auto m=currentMode.load();return state==1&&!cancel&&(m==Mode::Stream||m==Mode::Fetch||m==Mode::Ping||m==Mode::Trace);}std::string result(){std::lock_guard<std::mutex> l(guard);return output;}
}
