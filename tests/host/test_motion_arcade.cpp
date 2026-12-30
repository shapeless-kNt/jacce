#include "../../src/motion/MotionPolicy.h"
#include "../../src/boards/tdeckmax/hal/MotionSchedule.h"
#include "../../src/games/Arcade.h"
#include "check.h"
#include <functional>
#include "../../src/boards/tdeckmax/app/RrcProvision.h"
#include "../../src/ui/UsbConfiguration.h"
#include "../../src/ui/EspNowChat.h"
using namespace jacce;
TEST(motion_gesture_fallback_and_rearm) {
 using hal::motion::Gestures;
 for (unsigned bits=0;bits<32;++bits) {
  const bool primary=bits&1, pickup=bits&2, wake=bits&4, fall=bits&8, dedicated=bits&16;
  Gestures g{primary,pickup};
  CHECK(g.needRaw(wake,fall,dedicated)==(fall || (wake && (!primary || !dedicated))));
  CHECK(g.ready(wake,false)==(wake && (primary || pickup)));
  CHECK(g.ready(wake,true)==wake);
 }
 Gestures g{true,true};
 unsigned motion=0,pickup=0;
 auto arm=[&](bool isPickup){if(isPickup)++pickup;else ++motion;return isPickup;};
 g.rearm(arm);
 CHECK(!motion && !pickup);
 g.rearmPickup=true;
 g.rearm(arm);
 CHECK(motion==0 && pickup==1 && g.motion && g.pickup);
 g.rearmMotion=g.rearmPickup=true;
 g.rearm(arm);
 g.rearm(arm);
 CHECK(motion==1 && pickup==2 && !g.motion && g.pickup);
 CHECK(g.needRaw(true,false,true));
 CHECK(g.ready(true,true));
}

TEST(motion_dedicated_recovery) {
 for(uint32_t origin : {0u,UINT32_MAX-900u}) {
  hal::motion::MotionRecovery r;
  bool motion=false,raw=true;
  unsigned arms=0,reads=0,stops=0,starts=0;
  bool accept=false,verified=false,off=false;
  auto pass=[&](uint32_t t,bool eligible=true){
   r.service(origin+t,eligible,motion,raw,
     [&]{++arms;return accept;},[&]{++reads;return verified;},
     [&]{++stops;return off;},[&]{++starts;return true;});
  };
  pass(0);pass(1999);CHECK(!arms && raw);
  pass(2000);CHECK(arms==1 && !reads && !motion && raw);
  accept=true;pass(5999);CHECK(arms==1);
  pass(6000);CHECK(arms==2 && reads==1 && !stops && raw && !motion);
  verified=true;pass(14000);CHECK(motion && raw && stops==1);
  off=true;pass(30000);CHECK(motion && !raw && stops==2 && arms==3 && reads==3);
  pass(100000);CHECK(!starts && arms==3 && reads==3 && stops==2);
  motion=false;accept=false;
  pass(110000);pass(112000);CHECK(raw && starts==1 && !motion);
  for(unsigned i=0;i<200;++i)pass(120000+1000*i,false);
  CHECK(!r.wait && arms==4 && starts==1 && raw);
  pass(320000);pass(321999);CHECK(arms==4);
  for(unsigned i=0;i<600;++i)pass(322000+i*1000);
  CHECK(r.wait==60000 && arms<21 && raw && starts==1);
 }
}

TEST(motion_polling_respects_irq_fallback_and_falls) {
 using hal::motion::fifoDue;
 for(unsigned elapsed=0;elapsed<=1100;++elapsed){
  CHECK(fifoDue(elapsed,500,false,true,false,false,false,false)==(elapsed>=1000));
  CHECK(fifoDue(elapsed,500,false,true,true,false,false,false)==(elapsed>=500));
  CHECK(fifoDue(elapsed,250,false,true,false,false,false,false)==(elapsed>=250));
  CHECK(fifoDue(elapsed,500,false,false,false,false,false,false)==(elapsed>=1000));
  CHECK(fifoDue(elapsed,200,true,true,true,false,false,false)==(elapsed>=250));
  CHECK(fifoDue(elapsed,200,true,true,true,true,true,false));
  CHECK(fifoDue(elapsed,500,false,true,false,true,false,false));
  CHECK(fifoDue(elapsed,500,false,true,false,true,true,false)==(elapsed>=40));
  CHECK(fifoDue(elapsed,200,true,true,true,true,true,true)==(elapsed>=250));
 }
}

TEST(rrc_provision){
 struct Bridge{
  unsigned requests=0,saves=0;
  std::function<void(bool)> reply;
  void connect(const std::string&,std::function<void(bool)> cb){++requests;reply=cb;}
  void saveHub(const std::string&,bool,std::function<void(bool)> cb){++saves;reply=cb;}
 } bridge;
 fw::RrcProvision job;
 job.poll(bridge,0,false);CHECK(!bridge.requests);
 job.start("first",10);job.poll(bridge,10,false);
 job.poll(bridge,1510,false);CHECK(bridge.requests==1&&!bridge.saves);
 bridge.reply(false);job.poll(bridge,1511,false);CHECK(bridge.requests==2);
 auto stale=bridge.reply;
 job.start("second",1512);stale(true);job.poll(bridge,1512,false);
 CHECK(bridge.requests==3&&!bridge.saves);
 bridge.reply(true);job.poll(bridge,3012,true);CHECK(bridge.saves==1);
 bridge.reply(false);job.poll(bridge,4512,true);CHECK(bridge.saves==2&&bridge.requests==3);
 job.cancel();bridge.reply(true);job.poll(bridge,6512,false);CHECK(bridge.requests==3);
 job.start("active",6513);job.poll(bridge,6513,true);CHECK(bridge.saves==3&&bridge.requests==3);
 bridge.reply(true);job.poll(bridge,9012,false);CHECK(bridge.requests==3);
}
TEST(motion_arcade){
 motion::MotionWake w;CHECK(!w.sample(0,0,4096));for(int i=1;i<200;++i)CHECK(!w.sample(i%31-15,i%37-18,4096));CHECK(w.sample(600,0,4060));CHECK(!w.sample(601,0,4060));w.reset();CHECK(!w.sample(0,0,4096));bool raised=false;for(int i=1;i<18;++i)raised|=w.sample(i*40,0,4096);CHECK(raised);
 motion::FallDetector d;
 for(unsigned i=0;i<100;i++)CHECK(!d.sample(0,0,1,i*20));
 for(unsigned i=100;i<104;i++)CHECK(!d.sample(0,0,.2f,i*20));
 CHECK(!d.sample(0,0,3.2f,2080));
 int falls=0;for(unsigned i=105;i<210;i++)falls+=d.sample(0,0,1,i*20);CHECK(falls==1);
 for(unsigned i=210;i<400;i++)CHECK(!d.sample(0,0,1,i*20));
 d.reset();CHECK(!d.sample(0,0,4,0));for(unsigned i=1;i<200;i++)CHECK(!d.sample(0,0,1,i*20));
 d.reset();for(unsigned i=0;i<4;i++)CHECK(!d.sample(0,0,.2f,i*20));CHECK(!d.sample(0,0,4,5000));
 motion::Steps steps;steps.update(100);steps.update(103);CHECK(steps.total==3);steps.update(0);steps.update(4);CHECK(steps.total==7);steps.clear();CHECK(steps.total==0);
 motion::Countdown cd;cd.start(UINT32_MAX-4000);CHECK(cd.remaining(UINT32_MAX-4000)==10);CHECK(!cd.expired(5998));CHECK(cd.expired(5999));cd.cancel();CHECK(!cd.expired(100000));
 CHECK(motion::validLxmf("0123456789abcdef0123456789abcdef"));CHECK(!motion::validLxmf("0"));
 CHECK(motion::message("Name",{45.5,9.25,1760000000,true}).find("45.50000 9.25000")!=std::string::npos);CHECK(motion::message("Name",{}).find("No GPS")!=std::string::npos);
 games::Trail t;t.reset(1);t.food={9,10};t.tick();CHECK(t.length==4&&t.score==10);t.steer(-1,0);CHECK(t.nx==1);for(int i=0;i<20;i++)t.tick();CHECK(t.over);
 games::Trail instant;instant.reset(3);instant.food={0,0};CHECK(instant.turnNow(0,-1));CHECK(instant.body[0].x==8&&instant.body[0].y==9);CHECK(!instant.turnNow(0,1));CHECK(instant.turnNow(-1,0));CHECK(instant.body[0].x==7&&instant.body[0].y==9);
 ui::usbconfig::Session usb;model::Settings base;std::string hub;
 auto feed=[&](const std::string& str){for(char c:str)usb.feed(c,base);};
 usb.start(1);feed("JACCE-CONFIG/1\ndevice_name=Field\nlxmf_name=Alias\nhub_host=hub.example.org\nhub_port=4242\nrrc_hub=0123456789abcdef0123456789abcdef\n.\n");
 CHECK(usb.phase==ui::usbconfig::Phase::Review&&base.display_name=="jacceOS");
 auto copy=base;CHECK(usb.validate(copy,hub)&&copy.display_name=="Field"&&copy.nameFor(copy.lxmf_name)=="Alias"&&hub.size()==32);copy.display_name="New";CHECK(copy.nameFor(copy.lxmf_name)=="Alias");
 CHECK(copy.rrc_hub==hub&&base.rrc_hub.empty());
 usb.start(0);feed("JACCE-CONFIG/1\nrrc_hub=00000000000000000000000000000000\n.\n");CHECK(usb.phase==ui::usbconfig::Phase::Invalid);
 usb.start(0);feed("JACCE-CONFIG/1\naudio_volume=35\n.\n");CHECK(usb.phase==ui::usbconfig::Phase::Review);
 {auto proposed=copy;CHECK(usb.validate(proposed,hub)&&hub.empty()&&proposed.rrc_hub==copy.rrc_hub&&proposed.audio_volume==35&&base.audio_volume==100);}
 usb.start(0);feed("JACCE-CONFIG/1\naudio_volume=101\n.\n");CHECK(usb.phase==ui::usbconfig::Phase::Invalid);
 usb.start(0);feed("JACCE-CONFIG/1\nauto_lock_s=0\n.\n");CHECK(usb.phase==ui::usbconfig::Phase::Invalid);
 usb.start(0);feed("JACCE-CONFIG/1\nhub_port=0\n.\n");CHECK(usb.phase==ui::usbconfig::Phase::Invalid);
 usb.start(0);feed("JACCE-CONFIG/1\ndevice_name=A\ndevice_name=B\n.\n");CHECK(usb.phase==ui::usbconfig::Phase::Invalid);
 usb.start(0);feed("JACCE-CONFIG/1\nwifi_ssid=one\n.\n");CHECK(usb.phase==ui::usbconfig::Phase::Invalid);
 usb.start(0);feed("JACCE-CONFIG/1\nwifi_ssid=one\nwifi_password=12345678\n.\n");CHECK(usb.phase==ui::usbconfig::Phase::Review);usb.tick(120000);CHECK(usb.phase==ui::usbconfig::Phase::Expired&&usb.fields.empty());
 usb.start(0);feed(std::string(321,'X'));CHECK(usb.phase==ui::usbconfig::Phase::Invalid);
 std::array<uint8_t,16> key{};CHECK(espchat::key("0123456789abcdef0123456789abcdef",key));CHECK(key[0]==1&&key[15]==239);CHECK(!espchat::key("00000000000000000000000000000000",key));CHECK(!espchat::key("bad",key));
 games::Rebound b;b.reset();b.move(-999);CHECK(b.px==21);b.move(999);CHECK(b.px==175);b.launch();for(int i=0;i<500;i++){b.move(b.bx>b.px?15:-15);b.tick();}CHECK(b.score>=0);
 games::Stack hold;hold.reset(42);int initial=hold.kind,upcoming=hold.next;hold.hold();CHECK(hold.held==initial&&hold.kind==upcoming&&!hold.canHold);hold.hold();CHECK(hold.kind==upcoming);hold.drop(0);CHECK(hold.canHold);hold.hold();CHECK(hold.kind==initial);
 games::Stack s;s.reset(5);CHECK(s.fits(s.x,s.y,s.rot));for(int i=0;i<30&&!s.over;i++){s.turn(1,i*20);s.move((i%3)-1,0,i*20);s.drop(i*20);}CHECK(s.score>0);
 for(unsigned seed=1;seed<100;seed++){games::Stack x;x.reset(seed);for(int i=0;i<200&&!x.over;i++){x.turn(i%2?1:-1,i*500);x.move(int(i%3)-1,0,i*500);if(i%5==0)x.drop(i*500);else x.tick(i*500);}}
}
TEST(usb_preferences_are_validated_as_one_review) {
    using namespace jacce;
    using P=ui::usbconfig::Phase;
    model::Settings current;
    ui::usbconfig::Session usb;
    std::string destination;
    auto frame=[&](const std::string& data){
        usb.start(1);
        for(char c:"JACCE-CONFIG/1\n"+data+".\n")usb.feed(c,current);
        return usb.phase;
    };
    CHECK(frame("energy_profile=2\nlte_mode=3\nlte_data=2\nstep_counter=0\n"
                "gravity_wifi=+2147483647\ngravity_lte=-2147483648\ngravity_lora=0\n"
                "auto_lock_s=30\nkey_left=10\nkey_center=0\nkey_right=3\nvibration_on=0\n"
                "banners=1\nlock_preview=1\nside_action=2\nmic=0\n"
                "wifi_ssid=Test\nwifi_password=12345678\nwifi_address=10.4.0.2\n"
                "wifi_mask=255.255.255.0\nwifi_gateway=10.4.0.1\nwifi_dns=10.4.0.1\n"
                "lte_sync_min=30\nfrontlight=1\naudio_volume=60\nshow_shortcuts=1\n"
                "lora_power=1\npropagation=1\nlora_tx_power_dbm=14\nstamps_enforced=1\n"
                "motion_wake=0\nntp_enabled=1\nlanguage=2\ndisplay_inverted=1\n")==P::Review);
    CHECK(usb.fields.size()>32);
    CHECK(current.wifi_networks.empty()&&current.energy_profile==model::EnergyProfile::Balanced);
    auto outcome=current;
    CHECK(usb.validate(outcome,destination));
    CHECK(outcome.energy_profile==model::EnergyProfile::Maximum&&!outcome.step_counter);
    CHECK(outcome.lteMode()==model::LteMode::Both&&outcome.lte_data==model::LteData::Always);
    CHECK(outcome.gravity_lte==INT32_MIN&&outcome.gravity_wifi==INT32_MAX);
    CHECK(outcome.auto_lock_s==30&&outcome.touch_keys[0]==model::KeyAction::None);
    CHECK(outcome.wifi_networks.size()==1&&outcome.wifi_networks[0].ip.manual);
    CHECK(usb.preview("wifi_password","12345678")!="12345678");
    CHECK(usb.preview("lora_ifac_passphrase","12345678")!="12345678");
    CHECK(frame("lte_data=1\nlte_mode=1\n")==P::Review);
    CHECK(usb.validate(outcome,destination));
    CHECK(outcome.lteMode()==model::LteMode::Data&&outcome.lte_data==model::LteData::OnDemand);
    CHECK(frame("lte_mode=2\n")==P::Review);
    CHECK(usb.validate(outcome,destination)&&outcome.lteMode()==model::LteMode::Voice);
    for(const char* line:{"lte_data=1\nlte_mode=2","lte_mode=1\nmodem_power=0","lte_mode=4",
             "lte_mode=3\nlte_data=0","banners=7","energy_profile=3","auto_lock_s=15",
             "gravity_wifi=2147483648","gravity_lora=-2147483649","gravity_lte=1e2",
             "gravity_lte=-","key_center=11","lora_tx_power_dbm=21","lock_preview=3",
             "emergency_contact=112","device_name=test\xe2\x80\xae","usb_password=123456",
             "usb_default=1","usb_timeout=1","pin=123456","fall_detection=1"}) {
        CHECK(frame(std::string("device_name=Test\n")+line+"\n")==P::Invalid);
        CHECK(usb.fields.empty()&&current.display_name=="jacceOS");
    }
    current.fall_detection=true;
    CHECK(frame("emergency_contact=+391234567890\n")==P::Invalid);
}

int main(){return jacce_test::runAll();}
