// One high-priority task owns both codec directions. Producers never hold the
// I2S task behind SD, DNS or TLS. RX has 10.24 seconds of compressed headroom.
struct AudioFrame { int16_t data[utility::samples]; };
constexpr unsigned depth=32, captureDepth=512;
std::atomic<uint32_t> capturedFrames{0};
std::atomic<bool> playbackReleased{true};
EXT_RAM_BSS_ATTR uint8_t captureQueue[captureDepth*note::block];
struct Transport {
 std::atomic<uint32_t> frame{0},count{0},seek{UINT32_MAX};
 std::atomic<bool> paused{false};
 void reset(){frame=0;count=0;seek=UINT32_MAX;paused=false;}
} transport;
EXT_RAM_BSS_ATTR uint8_t sampleQueues[4][depth*sizeof(AudioFrame)];
enum class PortState : uint8_t { Idle,Opening,Live,Closing,Failed };
TaskHandle_t mixerTask=nullptr;
// Only the player task can park. Protect its transient handle and the
// utility hold count with lifecycle. Never wait with the mutex held.
TaskHandle_t parkedPlayer=nullptr;
void wakePlayer(){if(parkedPlayer)xTaskNotifyGive(parkedPlayer);}
struct AudioPort{
 StaticQueue_t control{};
 QueueHandle_t queue=nullptr;
 std::atomic<PortState> state{PortState::Idle};
 std::atomic<bool>* cancelled=nullptr;
 std::atomic<uint32_t> progress{0};
 bool running()const{return state==PortState::Live&&!*cancelled;}
 handheld::voice::Code error()const{return handheld::voice::Code::AudioUnavailable;}
 bool player=false;
 bool prepare(unsigned,bool);
 bool ready(){
  while(player && transport.paused && running()){
   std::unique_lock<std::mutex> lock(lifecycle);
   if(!transport.paused || !running())break;
   parkedPlayer=xTaskGetCurrentTaskHandle();
   releaseJob();
   lock.unlock();
   ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
   lock.lock();
   acquireJob();
   parkedPlayer=nullptr;
  }
  return running();
 }
 size_t read(uint8_t* dst,size_t count){
  while(running())if(xQueueReceive(queue,dst,pdMS_TO_TICKS(40))==pdTRUE)return count;
  // Preserve frames already buffered during a slow storage write at Stop.
  return xQueueReceive(queue,dst,0)==pdTRUE?count:0;
 }
 size_t write(const int16_t* src,size_t count){
  while(ready()){
   if(player&&transport.seek!=UINT32_MAX)return count;
   if(xQueueSend(queue,src,pdMS_TO_TICKS(20))==pdTRUE)return count;
  }
  return 0;
 }
 void drain(){
  while(ready()&&uxQueueMessagesWaiting(queue))vTaskDelay(1);
  if(running())vTaskDelay(pdMS_TO_TICKS(90));
 }
 void end(){
  if(state==PortState::Idle)return;
  state=PortState::Closing;xTaskNotifyGive(mixerTask);
  while(state!=PortState::Idle)vTaskDelay(1);
 }
};
AudioPort ports[4]; // player, radio, recorder, alarm
void mixLoop(void*){
 static handheld::voice::AudioDevice codec;
 bool opened=false,capturing=false;
 static AudioFrame frames[4],mixed;
 for(;;){
  bool live[4]{};
  for(unsigned i=0;i<4;i++){
   auto& port=ports[i];
   auto phase=port.state.load();
   if(phase==PortState::Closing){
    xQueueReset(port.queue);
    if(i==0&&rec::privatePlay){
     phonejournal::wipe(sampleQueues[i],sizeof sampleQueues[i]);
     phonejournal::wipe(&frames[i],sizeof frames[i]);
     phonejournal::wipe(&mixed,sizeof mixed);
    }
    port.state=PortState::Idle;
   }else if(phase==PortState::Opening||phase==PortState::Live){
    if(*port.cancelled){
     if(phase==PortState::Opening)port.state.compare_exchange_strong(phase,PortState::Failed);
    }else live[i]=i!=0 || phase==PortState::Opening || !transport.paused;
   }
  }
  bool input=live[2],output=live[0]||live[1]||live[3];
  if(!input&&!output){
   if(opened){codec.end();opened=false;}
   playbackReleased=true;
   ulTaskNotifyTake(pdTRUE,portMAX_DELAY);continue;
  }
  if(opened&&capturing!=input){codec.end();opened=false;}
  capturing=input;
  playbackReleased=input;
  bool ok=opened||(input?codec.beginNote():codec.prepare(75,false));
  if(ok){
   opened=true;
   for(unsigned i=0;i<4;i++)if(live[i]){
    auto phase=PortState::Opening;ports[i].state.compare_exchange_strong(phase,PortState::Live);
   }
   if(input){
    uint8_t data[note::block];
    bool hardware=false;
    if(!codec.readNote(data,hardware)||xQueueSend(ports[2].queue,data,0)!=pdTRUE){
     auto phase=PortState::Live;
     ports[2].state.compare_exchange_strong(phase,PortState::Failed);
    }else {ports[2].progress=hardware?1:2;++capturedFrames;}
   }
   if(output&&!input){
    auto take=[&](unsigned i)->const int16_t*{
     if(i==0&&(transport.paused||transport.seek!=UINT32_MAX))return nullptr;
     if(live[i]&&xQueueReceive(ports[i].queue,&frames[i],0)==pdTRUE){
      if(i==0&&transport.frame<transport.count)++transport.frame;
      return frames[i].data;
     }
     return nullptr;
    };
    utility::mix(mixed.data,take(0),take(1),take(3));
    ok=codec.write(mixed.data,utility::samples)==utility::samples;
   }
  }
  if(!ok){
   codec.end();opened=false;
   for(unsigned i=0;i<4;i++)if(live[i]){
    auto phase=ports[i].state.load();
    if(phase==PortState::Opening||phase==PortState::Live)
     ports[i].state.compare_exchange_strong(phase,PortState::Failed);
   }
  }
 }
}
bool AudioPort::prepare(unsigned,bool){
 if(!mixerTask||!queue)return false;
 state=PortState::Opening;xTaskNotifyGive(mixerTask);
 while(state==PortState::Opening)vTaskDelay(1);
 if(state==PortState::Live)return true;
 end();return false;
}
bool ensureMixer(){
 if(mixerTask)return true;
 for(unsigned i=0;i<4;i++){
  auto& p=ports[i];
  p.player=i==0;
  if(!p.queue)p.queue=i==2?xQueueCreateStatic(captureDepth,note::block,captureQueue,&p.control)
                          :xQueueCreateStatic(depth,sizeof(AudioFrame),sampleQueues[i],&p.control);
  if(!p.queue)return false;
 }
 return xTaskCreatePinnedToCore(mixLoop,"audio-io",6144,nullptr,utility::mixPriority,&mixerTask,1)==pdPASS;
}
