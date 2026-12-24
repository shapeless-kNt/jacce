#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>
namespace jacce::calls {
enum class Phase:uint8_t {Idle,Preparing,Recording,Saving,Saved,Failed,Residual,MixedUnavailable};
enum class Decision:uint8_t {Block,Ask,Allow};
enum class Action:uint8_t {List,Verify,Remove,Export,Play,Maintain,Recover,ModemList,ModemCopy,ModemDelete};
struct ModemDrive {
 enum State:uint8_t {Idle,Loading,Ready,Copying,Saved,Failed,Exists,Deleting,Deleted};
 State state=Idle;
 uint32_t free=0;
 std::vector<std::string> files,folders;
 std::vector<uint32_t> sizes;
 std::string target;
};
struct Item {
 std::string id,number;
 int64_t time=0;
 uint32_t bytes=0,seconds=0;
 bool incoming=false,amr=false,complete=false,verified=false,damaged=false,recovered=false;
};
struct Status {
 Phase phase=Phase::Idle;
 uint32_t seconds=0,leg=0;
 bool incoming=false,supported=false,busy=false,failed=false,playing=false,paused=false;
 uint64_t available=0;
};
struct Rule {uint32_t id;std::string number;bool selected,authorized;};
struct Policy {
 uint8_t mode=0,filter=0,retention=0,quota=1;
 bool exclude=true,confirm=true,beep=false,accepted=false,amr=true;
 std::vector<Rule> rules;
 static bool emergency(std::string n){
  if(!n.empty()&&n[0]=='+')n.erase(0,1);
  // Conservative default also excludes unrecognised short service codes.
  if(!n.empty()&&n.size()<=4)return true;
  return false;
 }
 unsigned days()const{constexpr unsigned v[]={0,7,30,90,365};return v[retention%5];}
 uint64_t limit()const{constexpr unsigned mb[]={16,64,256,1024,4096};return uint64_t(mb[quota%5])<<20;}
 const Rule* find(uint32_t id,const std::string& n)const{
  for(auto& r:rules)if(id&&r.id==id&&r.number==n)return &r;
  return nullptr;
 }
 Decision decide(bool automatic,bool incoming,uint32_t id,const std::string& number,bool unique=true)const{
  if(!accepted||!mode||mode>2||filter>5||(exclude&&emergency(number)))return Decision::Block;
  const auto* r=unique?find(id,number):nullptr;
  const bool selected=r&&r->selected;
  if(automatic&&(mode!=2||(filter==1&&!incoming)||(filter==2&&incoming)||(filter==3&&id)||
    (filter==4&&!selected)||(filter==5&&(selected||!unique))))return Decision::Block;
  return confirm||!r||!r->authorized||number.empty()?Decision::Ask:Decision::Allow;
 }
 std::string encode()const{
  std::string s="CR1";
  for(unsigned n:{unsigned(mode),unsigned(filter),unsigned(retention),unsigned(quota),unsigned(exclude),
      unsigned(confirm),unsigned(beep),unsigned(accepted),unsigned(amr)})s+=char('0'+n);
  for(auto& r:rules){
   if(!r.id||r.number.empty()||r.number.size()>32||r.number.find_first_not_of("+0123456789")!=std::string::npos)return {};
   s+=char('0'+r.selected+2*r.authorized);
   for(int i=0;i<4;i++)s+=char(r.id>>(8*i));
   s+=char(r.number.size());s+=r.number;
  }
  return s;
 }
 static Policy decode(const std::string& s){
  Policy p;
  if(s.size()<12||s.substr(0,3)!="CR1")return {};
  for(int i=3;i<12;i++)if(s[i]<'0'||s[i]>"000254411111"[i])return {};
  p.mode=s[3]-48;p.filter=s[4]-48;p.retention=s[5]-48;p.quota=s[6]-48;
  p.exclude=s[7]=='1';p.confirm=s[8]=='1';p.beep=s[9]=='1';p.accepted=s[10]=='1';p.amr=s[11]=='1';
  for(size_t i=12;i<s.size();){
   if(s.size()-i<7||s[i]<'1'||s[i]>'3')return {};
   unsigned f=s[i++]-48;uint32_t id=0;
   for(int j=0;j<4;j++)id|=uint32_t(uint8_t(s[i++]))<<(8*j);
   unsigned n=uint8_t(s[i++]);if(!n||n>32||n>s.size()-i||!id)return {};
   p.rules.push_back({id,s.substr(i,n),bool(f&1),bool(f&2)});i+=n;
  }
  return !p.accepted||p.encode()!=s?Policy{}:p;
 }
};
inline std::string exact(const std::string& raw){
 std::string n;
 for(char c:raw){
  if((c>='0'&&c<='9')||(c=='+'&&n.empty()))n+=c;
  else if(c!=' '&&c!='-'&&c!='('&&c!=')')return {};
 }
 return n.size()<=32?n:std::string();
}
template<class Contacts> Decision decide(const Policy& p,bool automatic,bool incoming,const Contacts& contacts,const std::string& raw){
 const auto n=exact(raw);
 uint32_t id=0;unsigned matches=0;
 for(auto& c:contacts)if(!n.empty()&&exact(c.phone)==n){id=c.id;++matches;}
 if(p.exclude&&n.empty()&&!raw.empty())return Decision::Block;
 if(automatic&&(n.empty()||matches>1)&&p.filter>=4)return Decision::Block;
 return p.decide(automatic,incoming,id,n,matches<=1);
}
inline bool validId(const std::string& s){return s.size()==32&&s.find_first_not_of("0123456789abcdef")==s.npos;}
}
