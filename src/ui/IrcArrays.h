#pragma once
#include "IrcMatch.h"
#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace jacce::irc {
// Stable item numbers are distinct from the positions in the sorted view.
struct Arrays {
    using Str=std::string;
    struct Row {Str name;std::vector<Str> data;};
    std::vector<Row> rows;
    static unsigned score(const Str& pattern,const Str& text) {
        size_t i=0,j=0,star=Str::npos,retry=0;
        auto fold=[](char c){return c>='A' && c<='Z'?c+32:int(c);};
        while(j<text.size()) {
            if(i<pattern.size() && pattern[i]=='*') {star=i++;retry=j;}
            else if(i<pattern.size() && (pattern[i]=='?' || fold(pattern[i])==fold(text[j]))) {++i;++j;}
            else if(star!=Str::npos) {i=star+1;j=++retry;}
            else return 0;
        }
        if(pattern.find_first_not_of('*',i)!=Str::npos) return 0;
        unsigned rank=1;
        for(char c:pattern) if(c!='*' && c!='?') ++rank;
        return rank;
    }
    static bool invoke(std::shared_ptr<Arrays>& state,const Str& op,Str args,Str& out,bool& ok) {
        static constexpr char functions[]=" numarrays getarrays setitem delarray delitem numitems listarray getitem igetitem finditem ifinditem ifindfirst itemtoindex indextoitem matchitem rmatchitem getmatches getrmatches igetmatches igetrmatches gettmatch ";
        if(op.empty() || !std::strstr(functions,(jacce::irc::compose(" ",op," ")).c_str())) return false;
        const bool write=jacce::irc::oneOf(op,"setitem\000delarray\000delitem\000");
        if(!state) state=std::make_shared<Arrays>();
        else if(write && !state.unique()) state=std::make_shared<Arrays>(*state);
        auto& table=state->rows;
        auto number=[&](int n){out=std::to_string(n);return true;};
        auto append=[&](const Str& s) {
            if(!ok) return;
            if(!out.empty()) out+=' ';
            out+=s;
            if(out.size()>510) ok=false;
        };
        if(op=="numarrays") return number(table.size());
        if(op=="getarrays") {
            for(auto& row:table) if(args.empty() || score(args,row.name)) append(row.name);
            return true;
        }
        auto take=[&]() {
            auto pos=args.find(' ');
            auto value=args.substr(0,pos);
            args.erase(0,pos==args.npos?args.size():args.find_first_not_of(' ',pos));
            return value;
        };
        auto key=take();
        for(char& c:key) if(c>='a' && c<='z') c+='A'-'a';
        auto it=std::lower_bound(table.begin(),table.end(),key,[](auto& row,const Str& s){return row.name<s;});
        bool known=it!=table.end() && it->name==key;
        if(op=="numitems") return number(known?it->data.size():0);
        if(op=="delarray") {
            if(!known) return number(-1);
            table.erase(it);return number(0);
        }
        bool get=jacce::irc::oneOf(op,"getitem\000igetitem\000");
        bool indexed=get || jacce::irc::oneOf(op,"indextoitem\000itemtoindex\000delitem\000setitem\000");
        int pos=-1;
        if(indexed) {
            auto n=take();
            if(!n.empty() && n.size()<=5 && n.find_first_not_of("0123456789")==n.npos) {
                pos=0;for(char c:n) pos=pos*10+c-'0';
            }
        }
        if(op=="setitem") {
            if(pos<0 || key.empty() || key.size()>32 || (!known && pos)) return number(-1);
            if(known && size_t(pos)>it->data.size()) return number(-2);
            size_t bytes=args.size(),count=0;
            for(auto& row:table) {
                count+=row.data.size();
                for(auto& item:row.data) bytes+=item.size();
            }
            bool replace=known && size_t(pos)<it->data.size();
            if(replace) bytes-=it->data[pos].size();
            if(bytes>16384 || (!known && table.size()>=32) || (!replace && count>=256)) {ok=false;return true;}
            if(!known) it=table.insert(it,Row{key,{}});
            if(replace) it->data[pos]=std::move(args);
            else it->data.push_back(std::move(args));
            return number(replace?0:known?2:1);
        }
        bool multi=jacce::irc::oneOf(op,"getmatches\000getrmatches\000igetmatches\000igetrmatches\000");
        if(!known) return get || multi || jacce::irc::oneOf(op,"listarray\000gettmatch\000")?true:number(-1);
        auto& data=it->data;
        if(indexed && (pos<0 || size_t(pos)>=data.size())) return get?true:number(-2);
        if(op=="delitem") {
            data.erase(data.begin()+pos);
            if(data.empty()) table.erase(it);
            return number(0);
        }
        if(op=="getitem") {out=data[pos];return true;}
        if(op=="listarray") {for(auto& item:data) append(item);return true;}
        std::vector<unsigned> order;
        for(unsigned i=0;i<data.size();++i) order.push_back(i);
        std::sort(order.begin(),order.end(),[&](unsigned a,unsigned b){
            return data[a]==data[b]?a<b:data[a]<data[b];
        });
        auto index=[&](unsigned i){return int(std::find(order.begin(),order.end(),i)-order.begin());};
        if(op=="igetitem") {out=data[order[pos]];return true;}
        if(op=="indextoitem") return number(order[pos]);
        if(op=="itemtoindex") return number(index(pos));
        if(jacce::irc::oneOf(op,"finditem\000ifinditem\000ifindfirst\000")) {
            if(args.empty()) return number(-1);
            auto found=std::find(data.begin(),data.end(),args);
            if(found==data.end()) return number(-2);
            unsigned i=found-data.begin();
            return number(op=="finditem"?int(i):index(i));
        }
        bool reverse=jacce::irc::oneOf(op,"rmatchitem\000getrmatches\000igetrmatches\000");
        unsigned best=0;
        int which=-2;
        for(unsigned i=0;!args.empty() && i<data.size();++i) {
            unsigned rank=reverse?score(data[i],args):score(args,data[i]);
            if(!rank) continue;
            if(multi) append(std::to_string(op[0]=='i'?index(i):int(i)));
            else if(rank>best) {which=i;best=rank;}
        }
        if(op=="gettmatch") {if(which>=0) out=data[which];return true;}
        return multi?true:number(which);
    }
};
}
