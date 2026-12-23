#pragma once
#include "IrcMatch.h"
#include "IrcArrays.h"
#include <algorithm>
#include <string>
#include <vector>
#include <utility>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <sys/time.h>
#include <cstdio>
#include <cstdint>
#include <cstring>

namespace jacce::irc {
using std::string;

inline void wipe(string& s) {
    if (!s.empty()) std::fill_n(static_cast<volatile char*>(&s[0]), s.size(), 0);
    s.clear();
}
inline bool token(const string& s) {
    return !s.empty() && s[0]!=':' && s.find_first_of(" \t\r\n\0",0,5)==string::npos;
}
inline string word(string& s) {
    auto i=s.find(' ');
    string out=s.substr(0,i);
    s.erase(0,i==string::npos ? s.size() : s.find_first_not_of(' ',i));
    return out;
}
inline string lower(string s) {
    for(char& c:s) if(c>='A'&&c<='Z') c+='a'-'A';
    return s;
}
// ircII positional arguments are zero-based. Never evaluate substituted
// text as a second command or expand variables recursively.
struct Variables {
    std::shared_ptr<Arrays> arrays;
    std::vector<std::pair<string,string>> values;
    using Lookup=string (*)(const void*,const string&,string,const string&);
    const void* context=nullptr;
    Lookup lookup=nullptr;
    using Call=bool (*)(void*,const string&,const string&,string&,bool&);
    void* frame=nullptr;
    Call call=nullptr;
    static int integer(const string& s,int fallback=0) {
        size_t start=s[0]=='-'?1:0;
        if(s.size()>6 || s.size()==start || s.find_first_not_of("0123456789",start)!=s.npos) return fallback;
        return std::atoi(s.c_str());
    }
    static string slice(const string& s,int start,int length) {
        if(start<0 || length<=0 || size_t(start)>=s.size()) return {};
        size_t i=start,j=std::min(s.size(),i+length);
        while(i<j && (s[i]&0xc0)==0x80) ++i;
        while(j>i && j<s.size() && (s[j]&0xc0)==0x80) --j;
        return s.substr(i,j-i);
    }
    string function(const string& name,string text,const string& channel,const string& nick,bool& ok) const {
        if(jacce::irc::oneOf(name,"epic\000bitchx\000gtkbitchx\000pmbitchx\000")) return "1";
        if(name=="functioncall" && !call) return "0";
        if(name=="deuhc") {
            if(text.find('!')==text.npos || text.find('@')==text.npos) return {};
            return text.substr(text.compare(0,4,"*!*@")==0?4:text.compare(0,2,"*!")==0?2:0);
        }
        if(name=="prefix") {
            string common=word(text);
            auto first=lower(common);
            while(!text.empty() && !common.empty()) {
                auto next=lower(word(text));
                size_t n=0;
                while(n<common.size() && n<next.size() && first[n]==next[n]) ++n;
                common=slice(common,0,int(n));
            }
            return common;
        }
        if(name=="nohighlight") {
            string result;
            for(char c:text) {
                if(c && std::strchr("\026\037\002\006\017\003\033",c)) {
                    result+='\026';result+=char(c|64);result+='\026';
                } else result+=c;
                if(result.size()>510) {ok=false;return {};}
            }
            return result;
        }
        if(name=="hash_32bit") {
            auto key=lower(word(text));
            if(key.empty()) return {};
            int len=integer(text);
            if(len<1 || len>64) len=20;
            unsigned hi=0;
            int lo=0;
            for(signed char c:key) {
                if(!len--) break;
                hi=(hi<<1)+c;lo=(lo>>1)+c;
            }
            return std::to_string(((hi&2047)<<3)+(lo&7));
        }
        if(jacce::irc::oneOf(name,"longip\000iplong\000")) {
            auto addr=word(text);
            if(addr.empty()) return {};
            if(name=="longip") {
                // BitchX assigns the integer directly to in_addr on little-endian hosts.
                uint32_t v=uint32_t(std::strtoll(addr.c_str(),nullptr,10));
                string result;
                for(int i=0;i<4;i++,v>>=8) {
                    if(i) result+='.';
                    result+=std::to_string(v&255);
                }
                return result;
            }
            uint32_t v=0;
            auto p=addr.c_str();
            for(unsigned shift=24;;shift-=8) {
                if(*p<'0' || *p>'9') return {};
                char* end;
                auto part=std::strtoull(p,&end,0);
                if(!*end) return part<=(0xffffffffu>>(24-shift))?std::to_string(v|uint32_t(part)):string();
                if(*end!='.' || !shift || part>255) return {};
                v|=uint32_t(part)<<shift;p=end+1;
            }
        }
        if(name=="utime") {
            timeval tv{};
            if(gettimeofday(&tv,nullptr)) return {};
            return std::to_string(tv.tv_sec)+" "+std::to_string(tv.tv_usec);
        }
        if(jacce::irc::oneOf(name,"stime\000strftime\000")) {
            if(text.empty()) return {};
            char buf[128];
            if(name=="stime") {
                time_t t=std::strtoll(text.c_str(),nullptr,10);
                if(!ctime_r(&t,buf)) return {};
                return string(buf,std::strcspn(buf,"\n"));
            }
            auto fmt=text.c_str();
            time_t t=std::time(nullptr);
            if(*fmt>='0' && *fmt<='9') {
                char* end;
                t=std::strtoull(fmt,&end,10);fmt=end;
            }
            while(*fmt && std::isspace((unsigned char)*fmt)) ++fmt;
            std::tm tm{};
            if(!*fmt || !localtime_r(&t,&tm) || !std::strftime(buf,sizeof buf,fmt,&tm)) return {};
            return buf;
        }
        if(jacce::irc::oneOf(name,"tdiff\000tdiff2\000")) {
            bool compact=name=="tdiff2";
            if(compact && text.empty()) return {};
            char* end;
            auto n=std::strtoll(text.c_str(),&end,10);
            const long long fields[]={n/86400,n/3600%24,n/60%60,n%60};
            const char* const names[]={"day","hour","minute","second"};
            bool fraction=!compact && *end=='.' && std::strtoll(end+1,nullptr,10);
            string out;
            for(int i=0;i<4;++i) {
                auto v=fields[i];
                if(!v && !(i==3 && (fraction || (compact && out.empty())))) continue;
                if(!out.empty()) out+=' ';
                out+=std::to_string(v);
                if(compact) out+=names[i][0];
                else {
                    if(i==3 && fraction) out+=end;
                    out+=' ';out+=names[i];
                    if(v!=1 || (i==3 && fraction)) out+='s';
                }
            }
            if(!compact && !fields[3] && !fraction && *end=='.' && !out.empty()) out+=' ';
            return out;
        }
        if(name=="trunc") {
            int digits=integer(word(text));
            if(!digits || digits>64 || digits< -64 || text.empty()) return {};
            double value=std::strtod(text.c_str(),nullptr);
            char buf[128];
            int len=digits<0?std::snprintf(buf,sizeof buf,"%.*e",-digits-1,value)
                            :std::snprintf(buf,sizeof buf,"%.*f",digits,value);
            if(len<0 || len>=int(sizeof buf)) return {};
            if(digits<0) {
                float rounded=std::strtof(buf,nullptr);
                len=std::snprintf(buf,sizeof buf,"%f",double(rounded));
                if(len<0 || len>=int(sizeof buf)) return {};
                while(len && buf[len-1]=='0') --len;
                if(len && buf[len-1]=='.') --len;
            }
            return string(buf,len);
        }
        if(name=="tr" && !text.empty()) {
            auto a=text.find(text[0],1);
            auto b=a==text.npos?a:text.find(text[0],a+1);
            if(b==text.npos) return {};
            auto from=text.substr(1,a-1),to=text.substr(a+1,b-a-1);
            string out;
            for(size_t i=b+1;i<text.size();++i) {
                auto j=from.find(text[i]);
                if(j==from.npos) out+=text[i];
                else if(!to.empty()) out+=to[std::min(j,to.size()-1)];
            }
            return out;
        }
        if(name=="rand") {
            int n=integer(text);
            int r=std::rand();
            return std::to_string(n?r%n:r);
        }
        if(name=="rword") {
            string chosen;
            unsigned n=0;
            while(!text.empty()) {
                auto item=word(text);
                if(std::rand()%++n==0) chosen=std::move(item);
            }
            return chosen;
        }
        if(name=="stripansi") {
            for(char& c:text) if(c>13 && c<31 && c!=15 && c!=22) c|=64;
            return text;
        }
        if(jacce::irc::oneOf(name,"stripc\000stripmirc\000stripansicodes\000absstrlen\000printlen\000countansi\000")) {
            bool onlyColor=jacce::irc::oneOf(name,"stripc\000stripmirc\000");
            string out;
            size_t columns=0;
            for(size_t i=0;i<text.size();) {
                unsigned char c=text[i++];
                if(c==3) {
                    auto digit=[&](){return i<text.size() && text[i]>='0' && text[i]<='9';};
                    for(int j=0;j<2 && digit();++j) ++i;
                    if(i+1<text.size() && text[i]==',' && text[i+1]>='0' && text[i+1]<='9') {
                        ++i;
                        for(int j=0;j<2 && digit();++j) ++i;
                    }
                } else if(!onlyColor && c==27 && i<text.size() && text[i]=='[') {
                    ++i;
                    while(i<text.size() && text[i]>=' ' && text[i]<='?') ++i;
                    if(i<text.size() && text[i]>='@' && text[i]<='~') ++i;
                } else if(onlyColor || c>=32 || c=='\t') {
                    out+=char(c);
                    if((c&0xc0)!=0x80) ++columns;
                }
            }
            if(name=="absstrlen") return std::to_string(out.size());
            if(jacce::irc::oneOf(name,"printlen\000countansi\000")) return std::to_string(columns);
            return out;
        }
        if(name=="toupper") {
            for(auto& c:text) if(c>='a' && c<='z') c+='A'-'a';
            return text;
        }
        if(name=="tolower") return lower(text);
        if(jacce::irc::oneOf(name,"strlen\000length\000")) return std::to_string(text.size());
        if(name=="channel") return channel;
        if(name=="servernick") return nick;
        if(!lookup && name=="ischannel") return text.find_first_of("#!&+")==0?"1":"0";
        if(name=="isnumber") {
            string value=word(text),radix=word(text);
            if(value[0]=='b' && value.size()>1 && value.find_first_not_of("0123456789",1)==value.npos)
                value.swap(radix);
            if(value.empty()) return {};
            int base=radix[0]=='b'?integer(radix.substr(1)):0;
            if(base<0 || base>36) base=0;
            if(base==1) return "0";
            char* end;
            std::strtol(value.c_str(),&end,base);
            if(*end=='.') std::strtol(end+1,&end,base);
            return *end?"0":"1";
        }
        unsigned char ch=text[0];
        if(name=="isalpha") return std::isalpha(ch)?"1":"0";
        if(name=="isdigit") return std::isdigit(ch)?"1":"0";
        if(name=="isalnum") return std::isalnum(ch)?"1":"0";
        if(name=="isxdigit") return std::isxdigit(ch)?"1":"0";
        if(name=="isspace") return std::isspace(ch)?"1":"0";
        if(name=="time") return std::to_string(std::time(nullptr));
        if(name=="rot13") {
            for(char& c:text) {
                if(c>='A' && c<='Z') c=char('A'+(c-'A'+13)%26);
                else if(c>='a' && c<='z') c=char('a'+(c-'a'+13)%26);
            }
            return text;
        }
        if(name=="getvar") {
            auto key=lower(text);
            for(auto& row:values) if(row.first==key) return row.second;
            return {};
        }
        if(name=="maxlen") {
            size_t longest=0;
            while(!text.empty()) longest=std::max(longest,word(text).size());
            return std::to_string(longest);
        }
        if(name=="remws") {
            auto sep=text.find('/');
            if(sep==text.npos) return {};
            auto deny=lower(" "+text.substr(0,sep)+" ");
            text.erase(0,sep+1);
            string out;
            while(!text.empty()) {
                auto w=word(text);
                if(!w.empty() && deny.find(" "+lower(w)+" ")==deny.npos) out+=(out.empty()?"":" ")+w;
            }
            return out;
        }
        if(name=="ascii") {
            string out;
            for(unsigned char c:text) {
                if(!out.empty()) out+=' ';
                out+=std::to_string(c);
                if(out.size()>510) break;
            }
            return out;
        }
        if(name=="chr") {
            string out;
            while(!text.empty()) {
                auto c=integer(word(text));
                if(c>=32 && c<127) out+=char(c);
            }
            return out;
        }
        auto tail=text;
        auto first=word(tail);
        int n=integer(first);
        if(name=="numdiff") {
            if(first.empty() || tail.empty()) return {};
            const auto a=uint32_t(std::strtoll(first.c_str(),nullptr,10));
            return std::to_string(int32_t(a-uint32_t(std::strtoll(tail.c_str(),nullptr,10))));
        }
        if(name=="longcomma") {
            auto value=std::to_string(std::strtoll(first.c_str(),nullptr,10));
            for(int i=int(value.size())-3;i>int(value[0]=='-');i-=3) value.insert(i,",");
            return value;
        }
        if(name=="insert") {
            auto item=word(tail);
            auto at=std::min(tail.size(),size_t(std::max(0,n)));
            while(at && at<tail.size() && (tail[at]&0xc0)==0x80) --at;
            tail.insert(at,item);return tail;
        }
        if(jacce::irc::oneOf(name,"strchr\000strrchr\000")) {
            auto pos=name=="strchr"?tail.find(first[0]):tail.rfind(first[0]);
            return pos==tail.npos?string():tail.substr(pos);
        }
        if(jacce::irc::oneOf(name,"count\000substr\000rsubstr\000rstrstr\000")) {
            if(first.empty()) return name=="count"?"0":name=="rstrstr"?"":"-1";
            auto key=lower(first),body=lower(tail);
            if(name=="count") {
                unsigned count=0;
                for(size_t p=0;(p=body.find(key,p))!=body.npos;++p) ++count;
                return std::to_string(count);
            }
            auto pos=name[0]=='r'?body.rfind(key):body.find(key);
            if(name=="rstrstr") return pos==tail.npos?string():tail.substr(pos);
            return pos==body.npos?"-1":std::to_string(pos);
        }
        if(name=="indextoword") {
            if(n<0 || size_t(n)>=tail.size()) return {};
            unsigned count=0;bool inside=false;
            for(int i=0;i<=n;++i) {
                bool current=!std::isspace(static_cast<unsigned char>(tail[i]));
                if(current && !inside) ++count;
                inside=current;
            }
            return std::to_string(count);
        }
        if(jacce::irc::oneOf(name,"copattern\000corpattern\000")) {
            auto a=lower(word(tail)),b=lower(word(tail));
            if(!lookup || first.empty() || a.empty() || b.empty()) return {};
            string keys,items,out;
            for(auto& row:values) {
                if(row.first==a) keys=row.second;
                if(row.first==b) items=row.second;
            }
            while(!keys.empty() && !items.empty()) {
                auto k=word(keys),v=word(items);
                auto match=name=="copattern"?jacce::irc::compose(first," ",k):k+" "+first;
                if(lookup(context,"match",match,channel)=="1") out+=(out.empty()?"":" ")+v;
            }
            return out;
        }
        if(name=="jot") {
            auto stop=word(tail);
            if(first.empty() || stop.empty()) return {};
            int end=integer(stop),step=tail.empty()?1:std::abs(integer(tail));
            if(!step) return {};
            if(end<n) step=-step;
            string out;
            for(int i=n;step>0?i<=end:i>=end;i+=step) {
                if(!out.empty()) out+=' ';
                out+=std::to_string(i);
                if(out.size()>510) {ok=false;return {};}
            }
            return out;
        }
        if(jacce::irc::oneOf(name,"pad\000center\000")) {
            if(name=="center" && (tail.empty() || n<=0)) return tail;
            if(std::abs(n)>510) {ok=false;return {};}
            int gap=std::max(0,std::abs(n)-int(tail.size()));
            string spaces(name=="center"?gap/2:gap,' ');
            return n<0?tail+spaces:spaces+tail;
        }
        if(name=="reverse") {
            string out;
            for(size_t end=text.size();end;) {
                size_t start=end-1;
                while(start && (text[start]&0xc0)==0x80) --start;
                out.append(text,start,end-start);end=start;
            }
            return out;
        }
        if(name=="strstr") {
            auto pos=lower(tail).find(lower(first));
            return pos==tail.npos?string():tail.substr(pos);
        }
        if(jacce::irc::oneOf(name,"common\000diff\000")) {
            auto sep=text.find('/');
            if(sep==text.npos) return {};
            string right=text.substr(sep+1),out;
            text.resize(sep);
            std::vector<string> items;
            while(!right.empty()) items.push_back(word(right));
            auto append=[&](const string& value) {
                if(value.empty()) return;
                if(!out.empty()) out+=' ';
                out+=value;
            };
            while(!text.empty()) {
                auto item=word(text);
                if(item.empty()) continue;
                auto key=lower(item);
                bool found=false;
                for(auto& other:items) if(lower(other)==key) {
                    if(name=="common") append(item);
                    found=true;other.clear();
                }
                if(!found && name=="diff") append(item);
            }
            if(name=="diff") for(auto& item:items) append(item);
            return out;
        }
        if(jacce::irc::oneOf(name,"left\000right\000")) {
            if(n<0) return {};
            return slice(tail,name=="left"?0:std::max(0,int(tail.size())-n),n);
        }
        if(name=="mid") {int count=integer(word(tail));return slice(tail,n,count);}
        if(name=="rest") return slice(tail,n,510);
        if(name=="repeat") {
            if(n<=0 || tail.empty()) return {};
            if(size_t(n)>510/tail.size()) {ok=false;return {};}
            string out;
            while(n-->0) out+=tail;
            return out;
        }
        if(jacce::irc::oneOf(name,"index\000rindex\000")) {
            auto pos=name=="index"?tail.find_first_of(first):tail.find_last_of(first);
            return pos==tail.npos?"-1":std::to_string(pos);
        }
        if(name=="split") {
            for(char& c:tail) if(first.find(c)!=first.npos) c=' ';
            return tail;
        }
        if(name=="chop") {
            if(!n) {n=1;tail=text;}
            return slice(tail,0,std::max(0,int(tail.size())-std::max(n,0)));
        }
        if(jacce::irc::oneOf(name,"beforew\000tow\000fromw\000afterw\000")) {
            if(!lookup) return {};
            int where=integer(lookup(context,"rmatch",text,channel));
            if(where<=0) return {};
            bool before=jacce::irc::oneOf(name,"beforew\000tow\000");
            int boundary=where-((jacce::irc::oneOf(name,"beforew\000fromw\000"))?1:0);
            string out;
            for(int i=1;!tail.empty();++i) {
                auto w=word(tail);
                if((i<=boundary)==before) out+=(out.empty()?"":" ")+w;
            }
            return out;
        }
        if(name=="strip") {
            tail.erase(std::remove_if(tail.begin(),tail.end(),[&](char c){return first.find(c)!=first.npos;}),tail.end());
            return tail;
        }
        if(jacce::irc::oneOf(name,"before\000after\000")) {
            auto sep=first;
            if(n) sep=word(tail);else n=1;
            if(sep.empty()) return {};
            size_t pos=n>0?tail.npos:tail.size();
            int step=n>0?1:-1;
            for(;n!=0;n-=step) {
                if(step<0 && !pos) return {};
                pos=step>0?tail.find_first_of(sep,pos+1):tail.find_last_of(sep,pos-1);
                if(pos==tail.npos) return {};
            }
            return name=="before"?tail.substr(0,pos):tail.substr(pos+1);
        }
        bool whole=jacce::irc::oneOf(name,"numwords\000revw\000sort\000numsort\000uniq\000");
        if(whole || jacce::irc::oneOf(name,"word\000leftw\000rightw\000restw\000notw\000chngw\000insertw\000midw\000findw\000remw\000")) {
            if(name=="restw" && n<0) return {};
            bool removed=false;
            int amount=name=="midw"?integer(word(tail)):510;
            auto extra=(jacce::irc::oneOf(name,"insertw\000chngw\000"))?word(tail):string();
            auto& list=whole?text:tail;
            std::vector<string> words;
            auto compare=[](const string& a,const string& b){
                for(size_t i=0;i<std::min(a.size(),b.size());++i) {
                    int diff=std::tolower((unsigned char)a[i])-std::tolower((unsigned char)b[i]);
                    if(diff) return diff;
                }
                return int(a.size())-int(b.size());
            };
            while(!list.empty()) {
                string item;
                if((jacce::irc::oneOf(name,"word\000findw\000")) && list[0]=='"') {
                    auto end=list.find('"',1);
                    item=list.substr(1,end-1);
                    list.erase(0,end==list.npos?list.size():list.find_first_not_of(' ',end+1));
                } else item=word(list);
                if(item.empty()) continue;
                if(name=="remw" && !removed && lower(item)==lower(first)) {removed=true;continue;}
                if(name=="uniq" && std::any_of(words.begin(),words.end(),[&](const string& v){return !compare(v,item);})) continue;
                if(name=="findw" && lower(item)==lower(first)) return std::to_string(words.size());
                words.push_back(std::move(item));
            }
            if(n>=0 && size_t(n)<words.size() && (jacce::irc::oneOf(name,"notw\000chngw\000"))) words.erase(words.begin()+n);
            if(name=="chngw" && n<0) extra.clear();
            if(!extra.empty()) words.insert(words.begin()+std::min(int(words.size()),std::max(0,n)),extra);
            int size=int(words.size());
            if(name=="findw") return "-1";
            if(name=="numwords") return std::to_string(size);
            if(name=="word") return n>=0 && n<size?words[n]:string();
            if(name=="revw") std::reverse(words.begin(),words.end());
            if(name=="sort") std::sort(words.begin(),words.end(),[&](auto& a,auto& b){return compare(a,b)<0;});
            if(name=="numsort") std::sort(words.begin(),words.end(),[](auto& a,auto& b){
                auto x=a.c_str(),y=b.c_str();
                auto numeric=[](const char* p) {
                    return std::isdigit((unsigned char)*p) ||
                        ((*p=='-' || *p=='+') && std::isdigit((unsigned char)p[1]));
                };
                while(*x && *y) {
                    bool nx=numeric(x),ny=numeric(y);
                    if(nx!=ny) return nx;
                    if(nx) {
                        char *xe,*ye;
                        auto left=std::strtoll(x,&xe,10),right=std::strtoll(y,&ye,10);
                        if(left!=right) return left<right;
                        x=xe;y=ye;
                    } else {
                        if(*x!=*y) return (unsigned char)*x<(unsigned char)*y;
                        ++x;++y;
                    }
                }
                return !*x && *y;
            });
            int start=name=="rightw"?size-n:jacce::irc::oneOf(name,"restw\000midw\000")?n:0;
            if(name=="leftw") amount=n;
            string out;
            for(int j=std::max(0,start);j<size && amount-->0;++j) {
                if(!out.empty()) out+=' ';
                out+=words[j];
            }
            return out;
        }
        string result;
        if(call && call(frame,name,text,result,ok)) return result;
        return lookup?lookup(context,name,std::move(text),channel):string();
    }
    bool set(string name,string value,bool keepEmpty=false) {
        name=lower(name);
        if(name.empty() || name.size()>24 || name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.")!=name.npos) return false;
        for(auto it=values.begin();it!=values.end();++it) if(it->first==name) {
            if(value.empty() && !keepEmpty) values.erase(it); else it->second=std::move(value);
            return true;
        }
        if((value.empty() && !keepEmpty) || values.size()>=16) return false;
        values.emplace_back(name,std::move(value));
        return true;
    }
    string expand(const string& pattern,const string& args,const string& channel,const string& nick,bool appendArgs=true) const {
        bool ok=true;
        auto out=expandInner(pattern,args,channel,nick,appendArgs,0,ok);
        return ok?out:string();
    }
    string expandInner(const string& pattern,const string& args,const string& channel,const string& nick,
                       bool appendArgs,unsigned depth,bool& ok) const {
        if(depth>4 || pattern.size()>510) {ok=false;return {};}
        string out;
        bool used=false;
        for(size_t i=0;i<pattern.size();++i) {
            if(out.size()>510) {ok=false;return {};}
            if(pattern[i]!='$' || i+1==pattern.size()) { out+=pattern[i]; continue; }
            char c=pattern[++i];
            char measure=0;
            const size_t startOut=out.size();
            if(c=='#' || c=='@') {
                measure=c;
                const char next=pattern[i+1];
                if(std::isalnum((unsigned char)next) || next=='_' || next=='~' || next=='*' || next=='-')
                    c=pattern[++i];
                else c='*';
            }
            if(c=='*') { used=true; out+=args; }
            else if(c=='~') {used=true;out+=args.substr(args.rfind(' ')+1);}
            else if(c=='$') out+='$';
            else if(c=='-' && std::isdigit((unsigned char)pattern[i+1])) {
                used=true;
                int last=0;
                while(i+1<pattern.size() && std::isdigit((unsigned char)pattern[i+1]))
                    last=std::min(511,last*10+pattern[++i]-'0');
                size_t pos=args.find_first_not_of(' ');
                while(pos!=args.npos) {
                    pos=args.find(' ',pos);
                    if(!last-- || pos==args.npos) break;
                    pos=args.find_first_not_of(' ',pos);
                }
                out+=args.substr(0,pos);
            }
            else if(c>='0' && c<='9') {
                used=true;
                auto rest=args;
                int index=c-'0';
                while(i+1<pattern.size() && std::isdigit((unsigned char)pattern[i+1]))
                    index=std::min(511,index*10+pattern[++i]-'0');
                for(int n=index;n>0 && !rest.empty();--n) word(rest);
                if(i+1<pattern.size() && pattern[i+1]=='-') {
                    ++i;
                    if(i+1<pattern.size() && std::isdigit((unsigned char)pattern[i+1])) {
                        int last=0;
                        while(i+1<pattern.size() && std::isdigit((unsigned char)pattern[i+1]))
                            last=std::min(511,last*10+pattern[++i]-'0');
                        out+=function("leftw",std::to_string(last-index+1)+" "+rest,channel,nick,ok);
                    } else out+=rest;
                } else out+=word(rest);
            } else {
                size_t start=i;
                while(i+1<pattern.size() && (std::isalnum((unsigned char)pattern[i+1]) || pattern[i+1]=='_' || pattern[i+1]=='.')) ++i;
                auto name=lower(pattern.substr(start,i-start+1));
                if(i+1<pattern.size() && pattern[i+1]=='(') {
                    size_t begin=i+2;
                    unsigned level=1;
                    i=begin;
                    for(;i<pattern.size();++i) {
                        if(pattern[i]=='(') ++level;
                        else if(pattern[i]==')' && !--level) break;
                    }
                    if(level) {ok=false;return {};}
                    auto raw=pattern.substr(begin,i-begin);
                    if(raw.find('$')!=raw.npos) used=true;
                    auto inner=expandInner(raw,args,channel,nick,false,depth+1,ok);
                    if(!ok) return {};
                    out+=function(name,std::move(inner),channel,nick,ok);
                    if(!ok) return {};
                } else if(name=="c" && c=='C') out+=channel;
                else if(name=="n" && c=='N') out+=nick;
                else for(const auto& v:values) if(v.first==name) { out+=v.second; break; }
            }
            if(measure) {
                auto count=measure=='#'?function("numwords",out.substr(startOut),channel,nick,ok)
                                       :std::to_string(out.size()-startOut);
                out.resize(startOut);
                out+=count;
            }
        }
        if(appendArgs && !used && !args.empty()) out+=" "+args;
        if(out.size()>510) ok=false;
        return out;
    }
};
}
