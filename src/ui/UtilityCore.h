#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cstdint>
#include <algorithm>
namespace jacce::utility {
enum class Error : uint8_t { None, MicrophoneOff, NoSd, SdFull, SdWrite, AudioBusy, AudioUnavailable, CaptureFailed, NetworkDisabled, NetworkTimeout, Busy, NoMemory, Invalid, Dns, ProbeSocket };
inline bool validHost(const std::string& host){
 if(host.empty()||host.size()>253)return false;
 unsigned len=0,labels=0,value=0;bool numeric=true,ipv4=true;
 char prev=0;
 for(unsigned char c:host){
  if(c=='.'){
   if(!len||prev=='-')return false;
   ++labels;len=value=0;
  }else{
   if(c>127||(!std::isalnum(c)&&c!='-')||(!len&&c=='-')||++len>63)return false;
   if(!std::isdigit(c))numeric=false;
   else if(len>3||(len==2&&prev=='0')||(value=value*10+c-'0')>255)ipv4=false;
  }
  prev=c;
 }
 return len&&prev!='-'&&(!numeric||(ipv4&&labels==3));
}
enum class SaveLocation : uint8_t { Flash, Sd, NoStorage, Invalid, Busy, Missing, NoSd, SdFull };

struct Entry{std::string name;uint32_t size=0;bool directory=false;int64_t modified=0;};
inline std::string leaf(const std::string& path){return path.substr(path.find_last_of('/')+1);}
inline std::string joinPath(const std::string& dir,const std::string& name){
 return dir+(dir.empty()||dir.back()=='/'?"":"/")+name;
}
inline bool validLeaf(const std::string& name){
 return !name.empty()&&name!="."&&name!=".."&&name.find_first_of("/\\:")==name.npos;
}

inline bool userPath(const std::string& p){
 if(p.empty()||p.size()>240||p[0]!='/')return false;if(p=="/")return true;
 for(size_t a=1;a<p.size();){auto b=p.find('/',a);if(b==std::string::npos)b=p.size();
  auto n=p.substr(a,b-a);if(n.empty()||n=="."||n==".."||n.back()=='.'||n.back()==' ')return false;
  std::string lower;for(unsigned char c:n){if(c<32||c==127||c=='\\'||c==':'||c=='~'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return false;lower+=char(std::tolower(c));}
  if(a==1&&lower=="jacce")return false;if(b==p.size())return true; a=b+1;
 }return false;
}
inline bool internalPath(const std::string& p){return p.compare(0,5,"int:/")==0;}
inline bool volumeRoot(const std::string& p){return p=="/" || p=="int:/";}
inline bool storagePath(const std::string& p){return internalPath(p)?userPath(p.substr(4)):userPath(p);}
inline bool leap(int y){return y%4==0&&(y%100!=0||y%400==0);}
inline int days(int y,int m){static constexpr int d[]={31,28,31,30,31,30,31,31,30,31,30,31};return m>=1&&m<=12?d[m-1]+(m==2&&leap(y)):0;}
inline int weekday(int y,int m,int d){static constexpr int t[]={0,3,2,5,0,3,5,1,4,6,2,4};if(m<3)y--;return (y+y/4-y/100+y/400+t[m-1]+d)%7;}
struct Calc{
 std::string s;size_t p=0;unsigned depth=0;bool ok=true,deg=true;double ans=0;
 void ws(){while(p<s.size()&&std::isspace((unsigned char)s[p]))++p;}
 bool eat(char c){ws();if(p<s.size()&&s[p]==c){++p;return true;}return false;}
 double atom(){ws();if(++depth>24){ok=false;--depth;return 0;}double v=0;
  if(eat('(')){v=expr();if(!eat(')'))ok=false;}
  else if(p<s.size()&&std::isalpha((unsigned char)s[p])){
   size_t b=p;while(p<s.size()&&std::isalpha((unsigned char)s[p]))++p;auto f=s.substr(b,p-b);
   constexpr double pi=3.14159265358979323846;
   if(f=="pi")v=pi;else if(f=="e")v=std::exp(1.0);else if(f=="ans")v=ans;
   else if(eat('(')){double x=expr();if(!eat(')'))ok=false;double a=deg?x*pi/180:x;
    if(f=="sin")v=std::sin(a);else if(f=="cos")v=std::cos(a);else if(f=="tan")v=std::tan(a);
    else if(f=="sqrt")v=std::sqrt(x);else if(f=="ln")v=std::log(x);else if(f=="log")v=std::log10(x);else if(f=="abs")v=std::abs(x);else if(f=="exp")v=std::exp(x);else ok=false;
   }else ok=false;
  }else if(p<s.size()&&(std::isdigit((unsigned char)s[p])||s[p]=='.')){char* e=nullptr;v=std::strtod(s.c_str()+p,&e);if(e==s.c_str()+p)ok=false;else p=e-s.c_str();}
  else ok=false;--depth;return v;
 }
 double power(){if(++depth>24){ok=false;--depth;return 0;}double v=atom();if(ok&&eat('^'))v=std::pow(v,unary());--depth;return v;}
 double unary(){if(++depth>24){ok=false;--depth;return 0;}double v;if(eat('+'))v=unary();else if(eat('-'))v=-unary();else v=power();--depth;return v;}
 double product(){double v=unary();while(ok){if(eat('*'))v*=unary();else if(eat('/'))v/=unary();else break;}return v;}
 double expr(){double v=product();while(ok){if(eat('+'))v+=product();else if(eat('-'))v-=product();else break;}return v;}
 bool evaluate(const std::string& x,double& out){if(x.empty()||x.size()>128)return false;s=x;p=depth=0;ok=true;double v=expr();ws();if(!ok||p!=s.size()||!std::isfinite(v))return false;out=ans=v;return true;}
};
inline std::vector<std::string> lines(const std::string& s){std::vector<std::string> out;size_t a=0;while(a<s.size()&&out.size()<64){auto b=s.find('\n',a);if(b==std::string::npos)b=s.size();if(b>a)out.push_back(s.substr(a,b-a));a=b+1;}return out;}
inline std::string join(const std::vector<std::string>& v){std::string s;for(auto& x:v)s+=x+"\n";return s;}

inline std::vector<std::string> feedTitles(const std::string& xml){
 std::vector<std::string> result;if(xml.size()>65536||xml.find("<!DOCTYPE")!=std::string::npos)return result;
 size_t pos=0;while(result.size()<40){auto a=xml.find("<title",pos);if(a==std::string::npos)break;auto b=xml.find('>',a+6);if(b==std::string::npos)break;auto c=xml.find("</title>",b+1);if(c==std::string::npos)break;auto title=xml.substr(b+1,std::min<size_t>(c-b-1,240));pos=c+8;
 if(title.rfind("<![CDATA[",0)==0&&title.size()>=12&&title.substr(title.size()-3)=="]]>")title=title.substr(9,title.size()-12);
 std::string cleaned;bool tag=false;for(char x:title){if(x=='<')tag=true;else if(x=='>')tag=false;else if(!tag)cleaned+=x;}if(!cleaned.empty())result.push_back(cleaned);
 }return result;
}

inline bool pbm(const std::string& raw,unsigned& w,unsigned& h,std::vector<uint8_t>& out){
 if(raw.size()<8||raw.compare(0,2,"P4"))return false;size_t p=2;
 auto number=[&](unsigned& n){while(p<raw.size()){if(raw[p]=='#'){while(p<raw.size()&&raw[p]!='\n')++p;}else if(std::isspace((unsigned char)raw[p]))++p;else break;}n=0;size_t begin=p;while(p<raw.size()&&std::isdigit((unsigned char)raw[p])){n=n*10+unsigned(raw[p++]-'0');if(n>1000)return false;}return p>begin;};
 if(!number(w)||!number(h)||!w||!h||w>224||h>240||p>=raw.size()||!std::isspace((unsigned char)raw[p]))return false;
 ++p;size_t n=((w+7)/8)*h;if(raw.size()-p!=n)return false;out.assign(raw.begin()+p,raw.end());return true;
}
inline std::string stripMarkup(std::string_view s){std::string o;bool tag=false;for(char c:s){if(c=='<')tag=true;else if(c=='>'){tag=false;o+=' ';}else if(!tag)o+=c;}return o;}
struct FeedItem{std::string title,summary,link;};
inline std::string xmlField(std::string_view xml,std::string_view open,std::string_view close,size_t cap){
 const auto a=xml.find(open);
 if(a==xml.npos)return {};
 const auto start=xml.find('>',a+open.size());
 if(start==xml.npos)return {};
 const auto end=xml.find(close,start+1);
 if(end==xml.npos)return {};
 auto v=xml.substr(start+1,end-start-1);
 if(v.size()>=12&&v.substr(0,9)=="<![CDATA["&&v.substr(v.size()-3)=="]]>")v=v.substr(9,v.size()-12);
 return stripMarkup(v.substr(0,cap));
}

// Views never escape the current read. The list needs only one title at a
// time, and only the selected entry needs its summary and link decoded.
struct FeedCursor {
 static constexpr size_t limit=65536;
 std::string_view remaining, item;
 bool atom=false;
 unsigned count=0;
 explicit FeedCursor(std::string_view xml){
  if(xml.size()<=limit&&xml.find("<!DOCTYPE")==xml.npos)remaining=xml;
 }
 bool next(std::string& title){
  while(count<32){
   auto a=remaining.find("<item"),b=remaining.find("<entry");
   atom=b<a;
   auto start=std::min(a,b);
   if(start==remaining.npos)break;
   std::string_view close=atom?"</entry>":"</item>";
   auto end=remaining.find(close,start);
   if(end==remaining.npos)break;
   item=remaining.substr(start,end-start);
   remaining.remove_prefix(end+close.size());
   title=xmlField(item,"<title","</title>",240);
   if(!title.empty()){++count;return true;}
  }
  return false;
 }
 FeedItem read(std::string title)const{
  FeedItem f;
  f.title=std::move(title);
  f.summary=atom?xmlField(item,"<summary","</summary>",2048):xmlField(item,"<description","</description>",2048);
  if(f.summary.empty()&&atom)f.summary=xmlField(item,"<content","</content>",2048);
  f.link=xmlField(item,"<link","</link>",512);
  if(atom&&f.link.empty()){
   auto l=item.find("<link ");
   if(l!=item.npos){
    auto r=item.find('>',l),h=item.find("href=",l);
    if(r!=item.npos&&h<r&&h+5<item.size()){
     char q=item[h+5];
     if(q=='"'||q=='\''){
      auto z=item.find(q,h+6);
      if(z<r)f.link=item.substr(h+6,std::min<size_t>(z-h-6,512));
     }
    }
   }
  }
  return f;
 }
};
inline std::vector<FeedItem> feedItems(std::string_view xml){
 std::vector<FeedItem> items;
 FeedCursor cursor(xml);
 std::string title;
 while(cursor.next(title))items.push_back(cursor.read(std::move(title)));
 return items;
}
}
