#include "Motion.h"
#include "MotionSchedule.h"
#include "power/WakeStats.h"
#include "I2cBus.h"
#include "config/BoardConfig.h"
#include "app/PowerManager.h"
#include "motion/MotionPolicy.h"
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include "bosch/bhy2.h"
#include "bosch/bhy2_hif.h"
#include "bosch/bhy2_parse.h"
#if __has_include("bosch/BHI260AP.packed.h")
#include "core/util/InflateAsset.h"
#include "bosch/BHI260AP.packed.h"
#define JACCE_BHI_PACKED 1
#elif __has_include("bosch/BHI260AP.fw.h")
#include "bosch/BHI260AP.fw.h"
#else
#error "Run scripts/fetch-bhi260ap.sh (pinned Bosch RAM firmware)"
#endif
namespace jacce::hal::motion {
namespace {
bhy2_dev dev{};Reading state;jacce::motion::Steps counter;jacce::motion::FallDetector detector;
uint8_t work[1536];uint8_t stepsId=0,wakeId=0,pickupId=0,accId=BHY2_SENSOR_ID_ACC_WU;
uint32_t fifoLatency=250;
bool enabledSteps=false,enabledWake=false,enabledFall=false;bool configured=false;
uint32_t lastPoll=0,lastPersist=0,lastSaved=0;float scale=0.0f;unsigned failures=0;uint32_t irqHighSince=0;bool irqHigh=false,scalePending=false;
bool callbacks[256]{}; Gestures gestures; MotionRecovery recovery; bool rawWake=false;uint32_t rawLatency=250;jacce::motion::MotionWake movement;uint32_t lastWake=0;
void signalWake(){const uint32_t now=millis();if(!lastWake||now-lastWake>=350){++state.wakeEvent;lastWake=now;}state.still=false;}
int8_t read(uint8_t reg,uint8_t* d,uint32_t len,void*) {I2cGuard lock;if(len>124)return -1;Wire.beginTransmission(IMU_I2C_ADDR);Wire.write(reg);if(Wire.endTransmission(false)!=0||Wire.requestFrom(uint8_t(IMU_I2C_ADDR),size_t(len))!=len)return -1;for(uint32_t i=0;i<len;i++)d[i]=uint8_t(Wire.read());return 0;}
int8_t write(uint8_t reg,const uint8_t* d,uint32_t len,void*){if(len>124)return -1;{I2cGuard lock;Wire.beginTransmission(IMU_I2C_ADDR);Wire.write(reg);if(Wire.write(d,len)!=len||Wire.endTransmission()!=0)return -1;}return 0;}
void waitUs(uint32_t us,void*){if(us>=1000)delay((us+999)/1000);else delayMicroseconds(us);}
void saveCount(){Preferences p;if(p.begin("jacce_motion",false)){if(p.putUInt("steps",counter.total)==sizeof(uint32_t)){lastSaved=counter.total;lastPersist=millis();}p.end();}}
void refreshScale(){
 bhy2_phys_sensor_info phys{};bhy2_sensor_info virt{};
 if(bhy2_get_phys_sensor_info(BHY2_PHYS_SENSOR_ID_ACCELEROMETER,&phys,&dev)==BHY2_OK&&
    bhy2_get_sensor_info(accId,&virt,&dev)==BHY2_OK){
  auto range=phys.curr_range.u16_val;auto resolution=virt.resolution.u16_val;
  if((range==4||range==8||range==16)&&resolution==16){scale=float(range)/32768.0f;state.fall=true;scalePending=false;return;}
 }
 scale=0;state.fall=false;
}
void callback(const bhy2_fifo_parse_data_info* i,void*){
 if(!i||!i->data_ptr)return;
 if((i->sensor_id==BHY2_SYS_ID_META_EVENT||i->sensor_id==BHY2_SYS_ID_META_EVENT_WU)&&i->data_size>=3){
  const auto type=i->data_ptr[0]; const auto id=i->data_ptr[1];
  if(type==BHY2_META_EVENT_FIFO_OVERFLOW||type==BHY2_META_EVENT_RESET){detector.reset();counter.newSession();movement.reset();}
  if(type==BHY2_META_EVENT_DYNAMIC_RANGE_CHANGED&&id==accId&&enabledFall){scale=0;scalePending=true;detector.reset();}
  if(type==BHY2_META_EVENT_SENSOR_ERROR){detector.reset();if(id==accId){scale=0;scalePending=false;state.fall=false;}if(id==stepsId)state.steps=false;}
  return;
 }
 if(i->sensor_id==stepsId&&enabledSteps&&i->data_size==5){counter.update(BHY2_LE2U32(i->data_ptr));state.count=counter.total;}
 else if(enabledWake && i->sensor_id && (i->sensor_id==wakeId || i->sensor_id==pickupId)){
  if(i->sensor_id==pickupId) gestures.rearmPickup=true;
  else if(wakeId==BHY2_SENSOR_ID_ANY_MOTION_LP_WU || wakeId==BHY2_SENSOR_ID_ANY_MOTION_LP)
   gestures.rearmMotion=true;
  signalWake();
 }
 else if(enabledSteps&&i->sensor_id==BHY2_SENSOR_ID_STATIONARY_DET){state.still=true;}
 else if(i->sensor_id==BHY2_SENSOR_ID_MOTION_DET){state.still=false;}
 else if(i->sensor_id==accId&&i->data_size>=7&&i->time_stamp){
  bhy2_data_xyz a{};bhy2_parse_xyz(i->data_ptr,&a);
  if(enabledWake&&rawWake){
   if(movement.sample(a.x,a.y,a.z))signalWake();
  }
  if(enabledFall&&scale>0&&detector.sample(a.x*scale,a.y*scale,a.z*scale,uint32_t((*i->time_stamp)/64)))++state.fallEvent;
 }
}
bool uploadFirmware(){
#if JACCE_BHI_PACKED
 auto* bytes=jacce::assets::inflate(bhiPacked,sizeof bhiPacked,bhiRawSize);
 if(!bytes){Serial.println("[imu] asset inflation failed");return false;}
 const auto result=bhy2_upload_firmware_to_ram(bytes,bhiRawSize,&dev);heap_caps_free(bytes);return result==BHY2_OK;
#else
 return bhy2_upload_firmware_to_ram(bhy2_firmware_image,sizeof bhy2_firmware_image,&dev)==BHY2_OK;
#endif
}
bool available(uint8_t id){return bhy2_is_sensor_available(id,&dev)!=0;}
bool sensor(uint8_t id,float hz,uint32_t latency){
 if(!id||!available(id))return false;
 if(!callbacks[id]){if(bhy2_register_fifo_parse_callback(id,callback,nullptr,&dev)!=BHY2_OK)return false;callbacks[id]=true;}
 const int rc=bhy2_set_virt_sensor_cfg(id,hz,latency,&dev);
 if(rc!=BHY2_OK)Serial.printf("[imu] cfg %u rc %d\n",id,rc);
 return rc==BHY2_OK;
}
// Same parameter as bhy2_get_virt_sensor_cfg. Check the returned byte
// count as well before trusting the rate (IEEE 754 1.0) and latency.
bool motionConfirmed() {
 uint8_t cfg[12]{};
 uint32_t got=0;
 return bhy2_hif_get_parameter(BHY2_PARAM_SENSOR_CONF_0+wakeId,cfg,sizeof cfg,&got,&dev.hif)==BHY2_OK &&
        got==sizeof cfg && BHY2_LE2U32(cfg)==0x3f800000u && BHY2_LE2U32(&cfg[4])==0;
}
bool startRawWake(){
 rawLatency=fifoLatency;
 if(sensor(accId,25.0f,rawLatency))return true;
 if(rawLatency<=250)return false;
 rawLatency=250;
 return sensor(accId,25.0f,rawLatency);
}
}
void restoreSteps() {
 Preferences p;
 if (p.begin("jacce_motion", true)) {
  counter.total = p.getUInt("steps", 0);
  p.end();
 }
 state.count = lastSaved = counter.total;
}

bool flushForBackup() {
 if (counter.total != lastSaved) saveCount();
 return counter.total == lastSaved;
}

void end() {
 if (counter.total != lastSaved) saveCount();
 // Preserve lifetime counts and event sequence numbers across rail cycles.
 state.ready = state.steps = state.wake = state.fall = state.still = false;
 enabledSteps = enabledWake = enabledFall = configured = false;
 gestures = {};
 recovery = {};
 rawWake = scalePending = irqHigh = false;
 lastPoll = lastWake = failures = 0;
 counter.newSession();
 movement.reset();
 detector.reset();
}

bool begin(){
 dev = {};
 for (bool& active : callbacks) active = false;
 uint8_t id=0,status=0;uint16_t version=0;
 if(bhy2_init(BHY2_I2C_INTERFACE,read,write,waitUs,124,nullptr,&dev)!=BHY2_OK||
    bhy2_soft_reset(&dev)!=BHY2_OK||bhy2_get_product_id(&id,&dev)!=BHY2_OK||id!=BHY2_PRODUCT_ID||
    bhy2_set_host_interrupt_ctrl(BHY2_ICTL_DISABLE_STATUS_FIFO|BHY2_ICTL_DISABLE_DEBUG,&dev)!=BHY2_OK||
    bhy2_set_host_intf_ctrl(0,&dev)!=BHY2_OK||
    bhy2_get_boot_status(&status,&dev)!=BHY2_OK||!(status&BHY2_BST_HOST_INTERFACE_READY)||
    !uploadFirmware()||
    bhy2_boot_from_ram(&dev)!=BHY2_OK||
    bhy2_get_kernel_version(&version,&dev)!=BHY2_OK||!version||
    bhy2_update_virtual_sensor_list(&dev)!=BHY2_OK){Serial.println("[imu] BHI260AP unavailable");return false;}
 stepsId=available(BHY2_SENSOR_ID_STC_LP_WU)?BHY2_SENSOR_ID_STC_LP_WU:available(BHY2_SENSOR_ID_STC_WU)?BHY2_SENSOR_ID_STC_WU:0;
 wakeId=available(BHY2_SENSOR_ID_ANY_MOTION_LP_WU)?BHY2_SENSOR_ID_ANY_MOTION_LP_WU:available(BHY2_SENSOR_ID_ANY_MOTION_LP)?BHY2_SENSOR_ID_ANY_MOTION_LP:available(BHY2_SENSOR_ID_MOTION_DET)?BHY2_SENSOR_ID_MOTION_DET:0;
 accId=available(BHY2_SENSOR_ID_ACC_WU)?BHY2_SENSOR_ID_ACC_WU:available(BHY2_SENSOR_ID_ACC)?BHY2_SENSOR_ID_ACC:BHY2_SENSOR_ID_ACC_RAW_WU;
 pickupId=available(BHY2_SENSOR_ID_PICKUP_GESTURE)?BHY2_SENSOR_ID_PICKUP_GESTURE:0;


 if(bhy2_get_and_process_fifo(work,sizeof work,&dev)!=BHY2_OK)return false;
 bhy2_register_fifo_parse_callback(BHY2_SYS_ID_META_EVENT,callback,nullptr,&dev);
 bhy2_register_fifo_parse_callback(BHY2_SYS_ID_META_EVENT_WU,callback,nullptr,&dev);
 state.ready=true;pinMode(IMU_INT,INPUT);
 Serial.printf("[imu] BHI260AP kernel %u, steps %u, motion %u, pickup %u\n",version,stepsId,wakeId,pickupId);
 return true;
}
void configure(bool step,bool wake,bool fall,uint32_t latency){
 if (!state.ready) return;
 const bool changeLatency=fifoLatency!=latency;
 if (configured && !changeLatency && enabledSteps == step && enabledWake == wake && enabledFall == fall) return;
 fifoLatency=latency;
 const bool changeSteps = !configured || enabledSteps != step;
 if(!configured||enabledSteps!=step){if(!step&&enabledSteps)saveCount();enabledSteps=step;counter.newSession();if(!configured&&step&&!lastPoll){counter.previous=0;counter.baseline=true;}state.steps=sensor(stepsId,step?1.0f:0.0f,step?1000:0)&&step;}
 const bool changeWake=!configured||enabledWake!=wake,changeFall=!configured||enabledFall!=fall;
 if(changeWake){
  enabledWake=wake;
  movement.reset();
  gestures={};
  gestures.motion=sensor(wakeId,wake?1.0f:0.0f,0)&&wake;
  gestures.pickup=sensor(pickupId,wake?1.0f:0.0f,0)&&wake;
 }
 // Stillness is shown by Steps only. Do not leave those virtual sensors
 // running for fall detection or shared wake-only use.
 if (changeSteps || changeWake) {
  sensor(BHY2_SENSOR_ID_STATIONARY_DET, step ? 1.0f : 0.0f, 0);
  if (wakeId != BHY2_SENSOR_ID_MOTION_DET || !wake)
   sensor(BHY2_SENSOR_ID_MOTION_DET, step ? 1.0f : 0.0f, 0);
  if (!step) state.still = false;
 }
 if(changeWake||changeFall) recovery = {};
 const bool dedicated = wakeId == BHY2_SENSOR_ID_ANY_MOTION_LP_WU;
 const bool needRaw = gestures.needRaw(wake,fall,dedicated);
 if(changeWake||changeFall||(changeLatency&&wake&&!fall&&needRaw)){
  enabledFall=fall;detector.reset();scale=0;state.fall=false;scalePending=false;
  bool rangeOk=fall&&available(accId)&&bhy2_set_virt_sensor_range(accId,8,&dev)==BHY2_OK;
  // Use dedicated wake events when available. Keep raw fallback and fall detection.
  rawWake=needRaw&&(fall?sensor(accId,50.0f,200):startRawWake());
  if(!needRaw)sensor(accId,0,0);
  state.wake=gestures.ready(wake,rawWake);
  if(fall&&rangeOk&&rawWake){scalePending=true;refreshScale();}
  Serial.printf("[imu] motion wake=%d raw=%d fall=%d\n",state.wake,rawWake,state.fall);
 }
 configured=true;
}
void poll(uint32_t now){
 if (!state.ready) return;
 // A stuck IRQ must not hammer the shared I2C bus on every UI frame.
 const uint32_t elapsed = now - lastPoll;
 const bool high=digitalRead(IMU_INT);
 if (!high) irqHigh=false;
 const bool held=irqHigh && now-irqHighSince>=250u;
 if (!fifoDue(elapsed,rawWake?rawLatency:fifoLatency,enabledFall,enabledWake,rawWake,high,held,failures!=0)) return;
 lastPoll = now;
 power::wakeCounters.add(power::ImuRead);
 if(bhy2_get_and_process_fifo(work,sizeof work,&dev)!=BHY2_OK){
  if(++failures==5)Serial.println("[imu] FIFO read failed, polling recovery");
  if(failures>=5){state.steps=state.fall=state.wake=false;detector.reset();movement.reset();}
  if (failures >= 12) {
   Serial.println("[imu] repeated FIFO errors, requesting power cycle");
   state.ready = false;
   return;
  }
 }else {
  if(failures>=5){configured=false;Serial.println("[imu] FIFO recovered");}
  failures=0;if(scalePending&&enabledFall)refreshScale();
  if (enabledWake && (gestures.rearmMotion || gestures.rearmPickup)) {
   gestures.rearm([](bool pickup){return sensor(pickup ? pickupId : wakeId,1.0f,0);});
   if(!gestures.motion && !rawWake && !enabledFall){
    movement.reset();
    rawWake=startRawWake();
   }
  }
  const bool wasRaw = rawWake;
  const bool eligible = enabledWake && configured && !enabledFall && wakeId == BHY2_SENSOR_ID_ANY_MOTION_LP_WU;
  recovery.service(now, eligible, gestures.motion, rawWake,
    []{ return sensor(wakeId,1.0f,0); }, motionConfirmed,
    []{ return sensor(accId,0,0); }, startRawWake);
  if (wasRaw != rawWake) movement.reset();
  state.wake=gestures.ready(enabledWake,rawWake);
 }

 if(!digitalRead(IMU_INT)) irqHigh=false;
 else if(!irqHigh){irqHigh=true;irqHighSince=now;}
 else if(now-irqHighSince>=3000){
  // Keep the hold threshold satisfied while rate-limiting the log.
  irqHighSince=now-250u;
  Serial.println("[imu] IRQ high; polling FIFO");
 }
 if(counter.total!=lastSaved&&(counter.total-lastSaved>=100||now-lastPersist>=600000))saveCount();
}
// Only low-rate, interrupt-driven sensors may share the one-second
// FIFO safety check. An unrelated UI wake must not restart this timer.
uint32_t idleBudgetMs(uint32_t now) {
    if (!state.ready || !configured || failures || irqHigh || rawWake || enabledFall ||
        (!enabledSteps && !enabledWake) || (enabledSteps && !state.steps) ||
        (enabledWake && (fifoLatency < 500 || !gestures.motion ||
                         wakeId != BHY2_SENSOR_ID_ANY_MOTION_LP_WU))) return 0;
    const uint32_t elapsed = now - lastPoll;
    return elapsed < 1000 ? 1000 - elapsed : 1;
}
Reading reading(){return state;}
bool rawActive(){return state.ready && rawWake;}
void resetSteps(){counter.clear();state.count=0;saveCount();}
}
