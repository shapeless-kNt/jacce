#pragma once
#include "RrcTypes.h"
#include <cstring>
#include <string_view>

namespace handheld::rrc::members {
using View=std::string_view;

inline void leave(PersonView& p,uint8_t mask) {
    p.rooms &= ~mask;
    p.operators &= ~mask;
    p.voices &= ~mask;
}

inline bool consume(View& s,View prefix) {
    if(s.substr(0,prefix.size())!=prefix) return false;
    s.remove_prefix(prefix.size());
    return true;
}

inline bool hex(View hash) {
    return hash.size()>=6 && hash.size()<=32 &&
        hash.find_first_not_of("0123456789abcdef")==View::npos;
}

// A prefix may only refer to an identity already known in this room.
// Never expand a prefix to an address or select a colliding recipient.
inline PersonView* lookup(PersonView* rows,size_t count,uint8_t mask,View hash) {
    if(!hex(hash)) return nullptr;
    PersonView* found=nullptr;
    for(size_t i=0;i<count;++i) {
        auto& p=rows[i];
        if(!(p.rooms&mask)) continue;
        size_t j=0;
        for(;j<hash.size();++j) {
            unsigned byte=p.identity[j/2];
            if("0123456789abcdef"[j%2 ? byte&15 : byte>>4]!=hash[j]) break;
        }
        if(j!=hash.size()) continue;
        if(found) return nullptr;
        found=&p;
    }
    return found;
}

inline View identity(View s) {
    if(!s.empty() && s.back()==')') {
        size_t pos=s.rfind(" (");
        if(pos==View::npos) return {};
        s.remove_prefix(pos+2);
        s.remove_suffix(1);
    }
    return s;
}

inline bool apply(View line,View room,uint8_t mask,PersonView* rows,size_t count) {
    if(room.empty() || !mask || line.find_first_of("\r\n")!=View::npos) return false;
    if(consume(line,"members in ")) {
        consume(line,"#");
        if(!consume(line,room) || !consume(line,": ")) return false;
        bool changed=false;
        while(!line.empty()) {
            auto end=line.find(',');
            auto item=line.substr(0,end);
            line=end==View::npos ? View{} : line.substr(end+1);
            while(consume(item," ")) {}
            bool op=consume(item,"@"),voice=!op && consume(item,"+");
            const auto open=item.rfind(" (");
            if(open==View::npos || !open || open>32) continue;
            auto* p=lookup(rows,count,mask,identity(item));
            if(!p) continue;
            if(!p->nickname[0] || p->listedOnly) {
                std::memcpy(p->nickname,item.data(),open);
                p->nickname[open]=0;
                p->listedOnly=true;
            }
            p->operators=(p->operators&~mask)|(op?mask:0);
            p->voices=(p->voices&~mask)|(voice?mask:0);
            changed=true;
        }
        return changed;
    }
    if(consume(line,"mode for ")) {
        consume(line,"#");
        if(!consume(line,room) || !consume(line," is now: ") || line.size()<3 || line[2]!=' ') return false;
        auto flag=line.substr(0,2);
        line.remove_prefix(3);
        auto hash=identity(line.substr(0,line.find(" by ")));
        if(hash.size()!=12) return false;
        auto* p=lookup(rows,count,mask,hash);
        if(!p) return false;
        if(flag=="+o") {p->operators|=mask;p->voices&=~mask;}
        else if(flag=="-o") p->operators&=~mask;
        else if(flag=="+v") p->voices|=mask&~p->operators;
        else if(flag=="-v") p->voices&=~mask;
        else return false;
        return true;
    }
    auto was=line.find(" was ");
    if(was==View::npos) return false;
    auto hash=identity(line.substr(0,was));
    line.remove_prefix(was+5);
    if(hash.size()!=12 || (!consume(line,"kicked from ") && !consume(line,"banned from "))) return false;
    consume(line,"#");
    if(!consume(line,room) || !consume(line," by ") || line.empty()) return false;
    auto* p=lookup(rows,count,mask,hash);
    if(!p) return false;
    leave(*p,mask);
    return true;
}
}
