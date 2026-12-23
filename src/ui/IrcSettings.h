#pragma once
#include "IrcProfile.h"
#include "IrcDisplay.h"
#include "IrcHooks.h"

namespace jacce::irc {
// Fixed internal slots. No connection secrets, timers, messages, live
// channel moderation or command history. A profile never connects itself.
struct Settings {
    using Aliases=std::vector<std::pair<string,string>>;
    struct Stub {string kind,name,file;};
    std::vector<Stub> stubs;
    string page,following;
    unsigned offset=0;
    static bool validFiles(string files) {
        unsigned n=0;
        while(!files.empty()) {
            auto f=word(files);
            if(++n>8 || f.empty() || f.size()>64 || f[0]=='.' ||
               f.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")!=f.npos) return false;
            auto dot=f.rfind('.');
            if(dot==f.npos || (f.substr(dot)!=".irc" && f.substr(dot)!=".txt" && f.substr(dot)!=".bx")) return false;
        }
        return n>0;
    }
    bool define(string args) {
        auto kind=lower(word(args)),names=lower(word(args));
        if((kind!="assign" && kind!="alias") || names.empty() || names.back()==',' || !validFiles(args)) return false;
        auto next=stubs;
        while(!names.empty()) {
            auto comma=names.find(',');
            auto key=names.substr(0,comma);
            names.erase(0,comma==names.npos?comma:comma+1);
            if(key.empty() || key.size()>24 ||
               key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=key.npos) return false;
            auto it=std::find_if(next.begin(),next.end(),[&](auto& row){return row.kind==kind && row.name==key;});
            if(it!=next.end()) it->file=args;
            else if(next.size()<32) next.push_back({kind,key,args});
            else return false;
        }
        stubs.swap(next);return true;
    }
    static bool definition(const Stub& wanted,const string& src,Variables& vars,Aliases& macros) {
        if(src.size()>8192 || src.find('\0')!=src.npos) return false;
        size_t pos=0;
        auto read=[&](){
            auto end=src.find('\n',pos);
            auto line=src.substr(pos,end-pos);
            pos=end==src.npos?src.size():end+1;
            trim(line);
            for(auto& c:line) if(c=='\t') c=' ';
            return line;
        };
        while(pos<src.size()) {
            auto line=read();
            if(line[0]=='/') line.erase(0,1);
            auto kind=lower(word(line));
            if(kind!="alias" && kind!="assign") continue;
            auto key=lower(word(line));
            bool wantedHere=kind==wanted.kind && key==wanted.name;
            if(kind=="alias" && line[0]=='{') {
                int level=0;
                for(size_t start=0;;) {
                    for(size_t j=start;j<line.size();++j) {
                        if(line[j]=='{') ++level;
                        if(line[j]=='}' && --level<0) return false;
                    }
                    if(!level) break;
                    if(pos==src.size()) return false;
                    start=line.size();
                    auto part=read();
                    if(part.empty() || part[0]=='#') continue;
                    if(line.back()!='{' && line.back()!=';' && part.front()!='}' &&
                       !(line.back()=='}' && part.front()=='{')) line+=';';
                    line+=part;
                    if(line.size()>510 && wantedHere) return false;
                }
            }
            if(!wantedHere) continue;
            if(line.empty() || line.size()>510 || line.find_first_of("\r\n")!=line.npos) return false;
            if(wanted.kind=="assign") return vars.set(wanted.name,line);
            if(line[0]!='/' && line[0]!='{') line="/"+line;
            for(auto& m:macros) if(m.first==wanted.name) {m.second=line;return true;}
            if(macros.size()>=16) return false;
            macros.emplace_back(wanted.name,line);return true;
        }
        return false;
    }
    template<class Read>
    static bool resolve(const Stub& wanted,Read read,Variables& vars,Aliases& macros) {
        auto files=wanted.file;
        while(!files.empty()) {
            string src;
            if(read(word(files),src) && definition(wanted,src,vars,macros)) return true;
        }
        return false;
    }
    Digraphs digraphs;
    std::vector<Display::Format> formats,keys;
    Hooks hooks;
    bool extended=false,showServer=true,showModes=true;
    string server;
    Profile profile;
    Aliases aliases;
    std::vector<string> friends,blocked;
    static constexpr size_t limit=8192;
    static string pack(const string& host,const Profile& p,const Roster& r,const Aliases& macros,bool includeAliases,
                       const Digraphs* table=nullptr,const Display* display=nullptr,const Hooks* hooks=nullptr) {
        string data="BX1 "+lower(host)+"\n";
        if(display) {
            data+="V "+std::to_string((display->showServer?1:0)|(display->showModes?2:0)|
                                      (p.response?4:0)|(p.matchType<<3))+"\n";
            for(auto& row:display->formats) data+="T "+row.name+" "+row.value+"\n";
            if(includeAliases) {
                data+="X 1\n";
                for(auto& row:display->keys) data+="K "+row.name+" "+row.value+"\n";
                if(hooks) for(auto& h:hooks->rows)
                    data+=string("H ")+(h.quiet?"^":"")+h.type+" \""+h.pattern+"\" {"+h.body+"}\n";
            }
        }
        if(p.numWhowas!=4) data+="W "+std::to_string(p.numWhowas)+"\n";
        for(auto& room:p.rooms) data+="J "+room+"\n";
        for(auto& rule:p.rules) if(!rule.ttl) data+="I "+rule.pattern+" "+rule.types+"\n";
        for(auto& key:r.friends) data+="F "+key+"\n";
        for(auto& key:r.blocked) data+="B "+key+"\n";
        if(table) {
            if(table->cleared) data+="D clear\n";
            for(auto& d:table->edits) data+="D "+std::to_string(d.key)+" "+(d.value.empty()?"-":"+"+d.value)+"\n";
        }
        if(includeAliases) for(auto& a:macros) data+="A "+a.first+" "+a.second+"\n";
        if(data.size()>limit || data.find_first_of("\r\0",0,2)!=string::npos) return {};
        // Never overwrite a working slot with a profile the loader would reject.
        if(display && !Settings{}.parse(data,host)) return {};
        return data;
    }
    bool parse(const string& data,const string& host) {
        if(data.empty() || data.size()>limit || data.back()!='\n' || data.find_first_of("\r\0",0,2)!=string::npos) return false;
        size_t pos=0;
        while(pos<data.size()) {
            auto end=data.find('\n',pos);
            string line=data.substr(pos,end-pos);
            bool first=!pos;
            pos=end+1;
            auto kind=word(line);
            if(first) {
                if(kind!="BX1" || !token(line) || line!=lower(host)) return false;
                server=line;
                continue;
            }
            if(line.size()>540) return false;
            auto key=word(line);
            if(!token(key)) return false;
            if(kind=="V" && line.empty() && key.size()<=2 && key.find_first_not_of("0123456789")==key.npos) {
                unsigned flags=std::atoi(key.c_str());
                if(flags>31) return false;
                showServer=flags&1;showModes=flags&2;profile.response=flags&4;profile.matchType=flags>>3;
            }
            else if(kind=="X" && key=="1" && line.empty()) extended=true;
            else if(kind=="T" && formats.size()<16 && !line.empty()) formats.push_back({key,line});
            else if(kind=="K" && extended && keys.size()<16 && !line.empty() && key.size()==1 &&
                    key.find_first_of("qtyuhjkvbmga")!=key.npos) keys.push_back({key,line});
            else if(kind=="H" && extended && !line.empty() && key[0]!='-') {
                auto before=hooks.rows.size();
                string report;
                if(!hooks.configure(key+" "+line,report) || hooks.rows.size()!=before+1) return false;
            }
            else if(kind=="W" && line.empty() && key.size()<=9 && key.find_first_not_of("0123456789")==key.npos)
                profile.numWhowas=std::atoi(key.c_str());
            else if(kind=="D") {
                if(key=="clear" && line.empty()) {digraphs.cleared=true;continue;}
                int k=Variables::integer(key);
                if(k<1 || k>65535 || (line!="-" && (line.size()<2 || line.size()>5 || line[0]!='+'))) return false;
                if(!digraphs.replace(unsigned(k),line.substr(1))) return false;
            }
            else if(kind=="J" && profile.rooms.size()<16 && key.find_first_of("#&+!")==0 &&
               key.find(',')==key.npos && key.size()<=64 && line.empty()) profile.rooms.push_back(key);
            else if(kind=="I" && profile.rules.size()<64 && !line.empty()) profile.rules.push_back({key,line,0,0});
            else if(kind=="F" && friends.size()<64 && token(line)) friends.push_back(key+" "+line);
            else if(kind=="B" && blocked.size()<64 && token(line)) blocked.push_back(key+" "+line);
            else if(kind=="A" && aliases.size()<16 && key.size()<=24 &&
                    key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")==string::npos &&
                    (line[0]=='/' || line[0]=='{')) aliases.emplace_back(key,line);
            else return false;
        }
        return !server.empty() && profile.join("").size()<=510;
    }
};
}
