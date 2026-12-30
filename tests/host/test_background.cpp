#include "core/storage/ColdBlock.h"
#include "ui/RetryWindow.h"
#include "ui/UtilityJobs.h"
#include "ui/VoiceSpace.h"
#include <cassert>
#include <random>
#include "ui/CallRecording.h"
int main(){
 using namespace jacce;
 using namespace jacce::calls;
 Policy p;
 assert(!p.mode&&p.confirm&&p.exclude&&!p.beep);
 assert(p.decide(true,true,0,"12345")==Decision::Block);
 p.accepted=true;p.mode=2;p.rules.push_back({2,"+3930000000",true,true});
 assert(p.decide(true,true,2,"+3930000000")==Decision::Ask);
 p.confirm=false;
 for(unsigned i=0;i<6;i++){
  p.filter=i;
  auto saved=p.encode();auto q=Policy::decode(saved);assert(q.encode()==saved);
  assert(q.decide(true,true,2,"+3930000000")==((i==2||i==3||i==5)?Decision::Block:Decision::Allow));
  assert(q.decide(true,false,0,"39000123")==((i==1||i==4)?Decision::Block:Decision::Ask));
  assert(q.decide(false,false,2,"+3930000001")==Decision::Ask);
  assert(q.decide(false,false,2,"112")==Decision::Block);
  assert(q.decide(false,false,2,"+3930000000",false)==Decision::Ask);
  assert(!Policy::decode(saved.substr(0,saved.size()-1)).mode);
 }
 assert(!validId("../private"));
 assert(exact("+39 123-456")=="+39123456"&&exact("123x").empty());
 std::mt19937 rnd(18);
 for(int n=0;n<8193;n+=17){
  std::string in;
  for(int j=0;j<n;++j)in+=char(rnd()%(n%3==0?256:4));
  auto blob=cold::pack(in);
  if(blob==in)continue;
  std::string out;
  assert(cold::unpack(blob,out,8192)&&out==in);
  assert(!cold::unpack(blob,out,n-1));
  assert(!cold::unpack(blob.substr(0,blob.size()-1),out,8192));
  blob[6]^=1;assert(!cold::unpack(blob,out,8192));
 }
 std::string test(4096,'x'),raw;
 auto compressed=cold::pack(test);
 assert(compressed.size()<150&&cold::unpack(compressed,raw,4096)&&raw==test);
 assert(!cold::old(10,1800000000));
 assert(!cold::old(1700000000,1700086400));
 assert(cold::old(1700000000,1700086401));
 uint8_t header[note::headerSize];
 note::header(header,8000);
 uint32_t offset=0,bytes=0;
 assert(note::parse(header,8024,offset,bytes)&&offset==24&&bytes==8000);
 assert(!note::parse(header,8023,offset,bytes));
 header[15]=2;assert(!note::parse(header,8024,offset,bytes));
 note::header(header,UINT32_MAX);
 assert(note::parse(header,8024,offset,bytes)&&offset==24&&bytes==8000);
 assert(!note::parse(header,24,offset,bytes));
 note::SpeechLevel level;
 int16_t soft[]={0,300,-300};
 level.apply(soft,3);
 assert(soft[0]==0&&soft[1]==4800&&soft[2]==-4800);
 int16_t loud[]={32767,-32768,0};
 level.apply(loud,3);
 assert(loud[0]>25000&&loud[0]<=26000&&loud[1]>=-26000&&loud[2]==0);
 const int after=level.gain;
 int16_t quiet[]={0,8,-8};
 level.apply(quiet,3);assert(level.gain==after);
 level.apply(soft,3);assert(level.gain>after&&level.gain<=after*6/5);
 assert(note::decode(0xff)==0&&note::decode(0x7f)==0);
 assert(note::decode(0)==-32124&&note::decode(128)==32124);
 for(unsigned n=0;n<256;n++)assert(note::encode(note::decode(n))==(n==127?255:n));
 assert(note::jump(20,-10,400)==0 && note::jump(100,60,400)==399);
 assert(note::jump(0,10,5000)==500 && note::jump(3500,-60,5000)==500);
 utility::VoiceSpace space{960000,1920000};
 assert(space.minutes(space.bytes(0))=="6 min 0 s");
 assert(space.minutes(space.bytes(1))=="2 min 0 s");
 assert(space.minutes(space.bytes(2))=="4 min 0 s");
 assert(space.minutes(8000)=="1 s");
 int16_t inputA[160],inputB[160],out[160],alarm[160];
 for(int i=0;i<160;i++){inputA[i]=i%2?32767:-32768;inputB[i]=i<80?32767:-32768;alarm[i]=123;}
 utility::mix(out,inputA,inputB,nullptr);
 assert(out[1]==32767&&out[0]==0&&out[80]==-32768);
 utility::mix(out,nullptr,inputB,nullptr);assert(out[15]==32767&&out[100]==-32768);
 utility::mix(out,inputA,inputB,alarm);assert(out[0]==123&&out[159]==123);
 utility::mix(out,nullptr,nullptr,nullptr);assert(out[42]==0);
 for(unsigned m:{0,1,2,5})for(unsigned n:{3,4,6,7})
  assert(utility::mixPriority>utility::priority(m)&&utility::priority(m)>utility::priority(n));
 for(uint32_t requested:{17u,0u,0xffffff00u})for(int32_t timeout:{3000,90000}){
  const uint32_t deadline=requested+uint32_t(timeout);
  assert(!utility::networkTimedOut(requested-1,requested,timeout));
  assert(!utility::networkTimedOut(requested,requested,timeout));
  assert(!utility::networkTimedOut(deadline-1,requested,timeout));
  assert(utility::networkTimedOut(deadline,requested,timeout));
  assert(utility::networkTimedOut(deadline+1,requested,timeout));
 }
 ui::RetryWindow r;uint32_t t=0xffffff00u;
 r.lost(t);
 assert(!r.due(t+2999)&&r.due(t+3000)&&!r.due(t+3001));
 r.lost(t+6000);
 assert(r.due(t+6000)&&!r.expired(t+899999)&&r.expired(t+900000));
 assert(!r.due(t+900000));r.reset();assert(!r.expired(t+910000));
}
