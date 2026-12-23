#pragma once
#include "Model.h"
#include "ClockSettings.h"
#include "../core/util/DisplayName.h"
#include <algorithm>
#include <utility>
namespace jacce::ui::usbconfig {

enum class Phase:uint8_t {Idle,Listening,Review,Invalid,Expired,Applied};
inline bool hex(const std::string& s,size_t n){return s.size()==n&&s.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos;}
inline bool name(const std::string& s){return s.size()<=32&&handheld::validNewDisplayName(s.data(),s.size());}
// RRC uses a byte limit negotiated with the hub. Other display names
// retain their independent character limit.
inline std::string rrcNick(const std::string& raw,size_t limit=32) {
    std::string out;
    bool space=false;
    limit=std::min<size_t>(limit,32);
    for(size_t i=0;i<raw.size();) {
        if(raw[i]==' ' || raw[i]=='\t') {space=!out.empty();++i;continue;}
        size_t n=handheld::displayNameCodepoint(raw.data()+i,raw.size()-i);
        if(!n) return {};
        if(out.size()+space+n>limit) break;
        if(space) out+=' ';
        out.append(raw,i,n);i+=n;space=false;
    }
    return out;
}
inline bool host(const std::string& s){return s.empty()||net::validNtpServer(s);}
inline bool number(const std::string& s,unsigned lo,unsigned hi,unsigned& v){
 v=0;if(s.empty()||s.size()>5)return false;for(char c:s){if(c<'0'||c>'9')return false;v=v*10+unsigned(c-'0');}return v>=lo&&v<=hi;
}
// These are local preferences only. Storage access and unlock credentials
// cannot be changed through this protocol. The same list drives the review.
struct Toggle {
    const char* wire;
    const char* label;
    bool model::Settings::*member;
};
inline const Toggle* toggle(const std::string& k) {
    using S = model::Settings;
    static constexpr Toggle options[] = {
        {"wifi_on","Wi-Fi",&S::wifi_on},
        {"modem_power","LTE",&S::modem_power},
        {"ntp_enabled","Automatic NTP",&S::ntp_enabled},
        {"propagation","Use a propagation node",&S::propagation},
        {"show_shortcuts","Show shortcuts",&S::show_shortcuts},
        {"touch_feedback","Key feedback",&S::touch_feedback},
        {"key_sound","Key sound",&S::key_sound},
        {"bluetooth_on","Bluetooth",&S::bluetooth_on},
        {"gnss_on","GNSS",&S::gnss_on},
        {"lora_power","LoRa",&S::lora_power},
        {"lora_tx","Transmit",&S::lora_tx},
        {"kbd_backlight","Keyboard light",&S::kbd_backlight},
        {"motion_wake","Motion wake",&S::motion_wake},
        {"step_counter","Steps",&S::step_counter},
        {"mute_audio","Mute",&S::mute_audio},
        {"vibration_on","Vibration",&S::vibration_on},
        {"power_log","Power log",&S::power_log},
        {"display_inverted","Invert",&S::display_inverted},
        {"banners","Message banners",&S::banners},
        {"mic","Voice-note microphone",&S::mic},
        {"stamps_enforced","Require stamps",&S::stamps_enforced},
        {"ratchets_enforced","Require ratchets",&S::ratchets_enforced},
        {"radio_silence","Radio silence",&S::radio_silence}
    };
    for (const auto& opt : options) if (k == opt.wire) return &opt;
    return nullptr;
}

inline bool gravity(const std::string& v, int32_t& result) {
    size_t i = !v.empty() && (v[0]=='-' || v[0]=='+') ? 1 : 0;
    if (i == v.size() || v.size() - i > 10) return false;
    int64_t value = 0;
    for (; i < v.size(); ++i) {
        if (v[i] < '0' || v[i] > '9') return false;
        value = value * 10 + (v[i] - '0');
    }
    if (v[0]=='-') value = -value;
    if (value < INT32_MIN || value > INT32_MAX) return false;
    result = int32_t(value);
    return true;
}

struct Session {
 Phase phase=Phase::Idle;uint32_t began=0,revision=0;std::string line;bool header=false;
 std::vector<std::pair<std::string,std::string>> fields;size_t bytes=0;
 void clear(){for(auto& x:fields)std::fill(x.second.begin(),x.second.end(),0);fields.clear();std::fill(line.begin(),line.end(),0);line.clear();bytes=0;header=false;}
 void stop(Phase p=Phase::Idle){clear();phase=p;++revision;}
 void start(uint32_t now){stop(Phase::Listening);began=now;}
 static bool secret(const std::string& k){return k.find("password")!=std::string::npos||k.find("passphrase")!=std::string::npos||k=="espnow_key";}
 static std::string label(const std::string& k) {
    if(const auto* t=toggle(k))return TR(t->label);
    static constexpr struct {const char* key;const char* title;} labels[] = {
        {"device_name","Device name"},{"lxmf_name","LXMF name"},{"rrc_name","Nickname"},
        {"bt_name","Bluetooth"},{"espnow_name","ESP-NOW"},
        {"hub_host","Host"},{"hub_port","Port"},{"rrc_hub","RRC hub address"},
        {"wifi_ssid","SSID"},{"wifi_password","Wi-Fi password"},{"wifi_address","IP address"},
        {"wifi_mask","Subnet mask"},{"wifi_gateway","Gateway"},{"wifi_dns","DNS 1"},{"wifi_dns2","DNS 2 (optional)"},
        {"ntp_server","NTP server"},{"announce_min","Announce every"},{"timezone","Time zone"},
        {"frontlight","Front light"},{"wallpaper","Wallpaper"},{"lte_sync_min","Timed sync"},
        {"language","Language"},{"audio_volume","Volume"},{"font_pack","Font family"},{"font_size","Text size"},
        {"uplink_priority","IP transport"},{"lte_data","Mobile data"},{"lte_mode","LTE mode"},
        {"energy_profile","Power profile"},{"lora_tx_power_dbm","Transmit power"},
        {"auto_lock_s","Auto-lock"},{"lock_preview","Home & lock screen"},
        {"side_action","Side button"},{"key_left","Left (heart)"},{"key_center","Centre (circle)"},{"key_right","Right (send)"},
        {"emergency_contact","Emergency contact"},{"emergency_lxmf","LXMF recipient"}
    };
    for(const auto& row:labels)if(k==row.key)return TR(row.title);
    if(k.find("gravity_")==0)return std::string(TR("Gravity"))+" · "+(k=="gravity_wifi"?"Wi-Fi":k=="gravity_lte"?"LTE":"LoRa");
    if(k.find("_ifac_")!=k.npos)return std::string(k[0]=='l'?"LoRa":"TCP")+" · "+(secret(k)?TR("Passphrase"):TR("Network name"));
    return k;
 }
 static std::string preview(const std::string& k,const std::string& v){
    if(v.empty())return TR("Clear value");
    if(secret(k))return TR("Configured");
    if(toggle(k))return v=="1"?TR("On"):TR("Off");
    unsigned n=0;
    if(!number(v,0,65535,n))return v;
    if(k=="timezone"){const auto* z=clock::zone(uint8_t(n));if(z)return TR(z->name);}
    if(k=="announce_min"||k=="lte_sync_min")return n?v+" min":TR("Off");
    if(k=="auto_lock_s")return v+" s";
    if(k=="lora_tx_power_dbm")return v+" dBm";
    if(k=="audio_volume")return v+"%";
    static constexpr const char* values[][5]={
        {"language","English","Italiano","Español"},
        {"energy_profile","Performance","Balanced","Maximum savings"},
        {"lte_mode","LTE off","LTE data","LTE voice","LTE v+d"},
        {"lte_data","Off","On demand","Always on"},
        {"uplink_priority","Wi-Fi, then LTE","LTE, then Wi-Fi","Wi-Fi only","LTE only"},
        {"frontlight","Off","Low","Medium","High"},
        {"font_pack","Open Sans","Atkinson","DejaVu Mono","ProgCleanCo"},
        {"font_size","Compact","Standard","Large"},
        {"wallpaper","jacceOS","Radio dish","Cyberdeck"},
        {"lock_preview","No message icons","Counts","Counts and newest text"},
        {"side_action","Lock / PIN","Home / apps","None"}
    };
    for(const auto& row:values)if(k==row[0]&&n<4&&row[n+1])return TR(row[n+1]);
    static constexpr const char* keys[]={"Back","Home / apps","Main action","Page down","Page up","LXMF","LXMF node","Sync now","Lock","Voice note","Nothing"};
    static_assert(sizeof keys/sizeof *keys==model::kKeyActionCount,"USB key names");
    if(k.find("key_")==0&&n<model::kKeyActionCount)return TR(keys[n]);
    return v;
 }
 bool validate(model::Settings& s,std::string& rrcHub)const {
   rrcHub.clear();
   int mode=-1;bool hasPower=false,hasData=false;
   unsigned n=0;std::string ssid,pwd;bool hasSsid=false,hasPwd=false,hasIp=false;net::IPv4Config ip;
   for(const auto& [k,v]:fields){
    for(size_t at=0;at<v.size();){auto n=handheld::displayNameCodepoint(v.data()+at,v.size()-at);if(!n)return false;
       const auto* u=reinterpret_cast<const uint8_t*>(v.data()+at);
       if((n==2&&u[0]==0xc2&&u[1]<=0x9f)||(n==3&&u[0]==0xe2&&
          ((u[1]==0x80&&u[2]>=0xa8&&u[2]<=0xae)||(u[1]==0x81&&u[2]>=0xa6&&u[2]<=0xa9))))return false;
       at+=n;}
    if(k=="device_name"||k=="lxmf_name"||k=="rrc_name"||k=="bt_name"||k=="espnow_name"){
     if((k=="rrc_name"?rrcNick(v)!=v:!name(v))||(k=="device_name"&&v.empty()))return false;
     (k=="device_name"?s.display_name:k=="lxmf_name"?s.lxmf_name:k=="rrc_name"?s.rrc_name:k=="bt_name"?s.bt_name:s.espnow_name)=v;
    }else if(k=="hub_host"){if(!host(v))return false;s.hub_host=v;}
    else if(k=="hub_port"){if(!number(v,1,65535,n))return false;s.hub_port=n;}
    else if(k=="rrc_hub"){
     if(!hex(v,32)||v.find_first_not_of('0')==std::string::npos)return false;
     rrcHub=v;
     for(char& c:rrcHub)if(c>='A'&&c<='F')c+='a'-'A';
     s.rrc_hub=rrcHub;
    }
    else if(k=="lora_ifac_name"||k=="lora_ifac_passphrase"||k=="hub_ifac_name"||k=="hub_ifac_passphrase"){
     if(v.size()>63)return false;
     (k=="lora_ifac_name"?s.lora_ifac.network:k=="lora_ifac_passphrase"?s.lora_ifac.passphrase:k=="hub_ifac_name"?s.hub_ifac.network:s.hub_ifac.passphrase)=v;
    }else if(k=="wifi_ssid"){if(v.empty()||v.size()>32)return false;ssid=v;hasSsid=true;}
    else if(k=="wifi_password"){if(!v.empty()&&(v.size()<8||v.size()>63))return false;pwd=v;hasPwd=true;}
    else if(k=="wifi_address"||k=="wifi_mask"||k=="wifi_gateway"||k=="wifi_dns"||k=="wifi_dns2"){
     hasIp=true;ip.manual=true;(k=="wifi_address"?ip.address:k=="wifi_mask"?ip.mask:k=="wifi_gateway"?ip.gateway:k=="wifi_dns"?ip.dns:ip.dns2)=v;
    }
    else if(k=="ntp_server"){if(v.empty()||!host(v))return false;s.ntp_server=v;}
    else if(k=="announce_min"){if(!number(v,0,360,n)||(n!=0&&n<30))return false;s.announce_min=n;}
    else if(k=="timezone"){if(!number(v,0,255,n)||!jacce::clock::zone(n))return false;s.timezone_idx=n;}
    else if(k=="frontlight"){if(!number(v,0,3,n))return false;s.frontlight=n;}
    else if(k=="wallpaper"){if(!number(v,0,2,n))return false;s.builtin_wallpaper=n;s.custom_wallpaper=false;}
    else if(k=="lte_sync_min"){if(!number(v,0,1440,n))return false;s.lte_sync_min=n;}
    else if(k=="language"){if(!number(v,0,2,n))return false;s.language=i18n::Language(n);}
    else if(k=="audio_volume"){if(!number(v,0,100,n))return false;s.audio_volume=uint8_t(n);}
    else if(k=="font_pack"){if(!number(v,0,3,n))return false;s.font_pack=n;}
    else if(k=="font_size"){if(!number(v,0,2,n))return false;s.font_size=n;}
    else if(k=="uplink_priority"){if(!number(v,0,3,n))return false;s.uplink_priority=model::UplinkPriority(n);}
    else if(k=="lte_data"){if(!number(v,0,2,n))return false;hasData=true;s.lte_data=model::LteData(n);}
    else if(k=="lte_mode"){if(!number(v,0,3,n))return false;mode=int(n);}
    else if(k=="energy_profile"){if(!number(v,0,2,n))return false;s.energy_profile=model::EnergyProfile(n);}
    else if(k=="gravity_wifi"||k=="gravity_lte"||k=="gravity_lora"){
        if(!gravity(v, k=="gravity_wifi"?s.gravity_wifi:k=="gravity_lte"?s.gravity_lte:s.gravity_lora))return false;
    }else if(k=="lora_tx_power_dbm"){
        if(!number(v,10,22,n)||(n!=10&&n!=14&&n!=17&&n!=20&&n!=22))return false;
        s.lora_tx_power_dbm=int8_t(n);
    }else if(k=="auto_lock_s"){
        if(!number(v,30,300,n)||(n!=30&&n!=60&&n!=300))return false;
        s.auto_lock_s=uint16_t(n);
    }else if(k=="lock_preview"){if(!number(v,0,2,n))return false;s.lock_preview=model::LockPreview(n);}
    else if(k=="side_action"){if(!number(v,0,2,n))return false;s.side_action=uint8_t(n);}
    else if(k=="key_left"||k=="key_center"||k=="key_right"){
        if(!number(v,0,model::kKeyActionCount-1,n))return false;
        s.touch_keys[k=="key_left"?0:k=="key_center"?1:2]=model::KeyAction(n);
    }else if(k=="emergency_contact"){
        if(s.fall_detection||!net::validEmergencyContact(v))return false;
        s.emergency_contact=v;
    }else if(k=="emergency_lxmf"){
        if(s.fall_detection||!motion::validLxmf(v)||v.find_first_not_of('0')==std::string::npos)return false;
        s.emergency_lxmf=v;
        for(char& c:s.emergency_lxmf)if(c>='A'&&c<='F')c+='a'-'A';
    }else if(const auto* option=toggle(k)){
        if(v!="0"&&v!="1")return false;
        if(k=="modem_power")hasPower=true;
        s.*(option->member)=v=="1";
    }else return false;
   }
   if(hasSsid!=hasPwd||(hasIp&&(!hasSsid||!ip.valid())))return false;
   if(mode>=0) {
       // Resolve mode and the data policy together, independent of wire order.
       const bool data=mode==int(model::LteMode::Data)||mode==int(model::LteMode::Both);
       if(hasPower||(hasData&&(!data||s.lte_data==model::LteData::Off)))return false;
       s.setLteMode(model::LteMode(mode));
   }else s.normalizeLte();
   if(hasSsid){auto& a=s.wifi_networks;a.erase(std::remove_if(a.begin(),a.end(),[&](const auto& w){return w.ssid==ssid;}),a.end());a.insert(a.begin(),model::WifiNetwork{ssid,pwd,ip});if(a.size()>8)a.resize(8);}
   return !fields.empty();
 }
 void feed(char c,const model::Settings& current){
  if(phase!=Phase::Listening)return;
  if(++bytes>4096||(static_cast<unsigned char>(c)<32&&c!='\n'&&c!='\r')||c==127){stop(Phase::Invalid);return;}
  if(c=='\r')return;
  if(c!='\n'){if(line.size()>=320){stop(Phase::Invalid);return;}line+=c;return;}
  if(!header){if(line!="JACCE-CONFIG/1"){stop(Phase::Invalid);return;}header=true;}
  else if(line=="."){auto proposed=current;std::string hub;if(!validate(proposed,hub)){stop(Phase::Invalid);return;}phase=Phase::Review;++revision;}
  else {auto eq=line.find('=');if(eq==std::string::npos||eq==0||fields.size()>=80){stop(Phase::Invalid);return;}
   auto key=line.substr(0,eq);for(auto& f:fields)if(f.first==key){stop(Phase::Invalid);return;}fields.emplace_back(std::move(key),line.substr(eq+1));}
  std::fill(line.begin(),line.end(),0);line.clear();
 }
 void tick(uint32_t now){if((phase==Phase::Listening||phase==Phase::Review)&&now-began>=120000)stop(Phase::Expired);}
};
}
