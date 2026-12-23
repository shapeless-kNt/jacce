#pragma once
#include "Irc.h"

namespace jacce::irc {
// BitchX 1.2.1 CTCP SED compatibility only. No authentication or integrity.
// Decrypted text never enters the CTCP, DCC or command handlers.
struct Sed {
    struct Entry {string name,key;};
    Entry entries[8];
    Sed()=default;
    Sed(const Sed&)=delete;
    Sed& operator=(const Sed&)=delete;
    ~Sed(){clear();}
    void clear(){for(auto& e:entries) {wipe(e.key);e.name.clear();}}
    static bool valid(const string& target) {
        return token(target) && target.size()<=100 && target.find_first_of(",*?=$%@\001")==target.npos && !service(target);
    }
    const string* get(string name) const {
        name=lower(name);
        for(auto& e:entries) if(!e.name.empty() && e.name==name) return &e.key;
        return nullptr;
    }
    string list() const {
        string names;
        for(auto& e:entries) if(!e.name.empty()) names+=" "+e.name;
        return names.empty()?"-":names;
    }
    bool set(string target,const string& key) {
        if(!valid(target) || key.size()>120) return false;
        target=lower(target);
        Entry* slot=nullptr;
        for(auto& e:entries) {
            if(e.name==target) {slot=&e;break;}
            if(e.name.empty()) slot=&e;
        }
        if(!slot) return false;
        wipe(slot->key);
        slot->name=key.empty()?"":target;
        slot->key=key;
        return true;
    }
    static string frame(const string& key,const string& text) {
        if(key.empty()) return {};
        string out="\001SED ";
        unsigned char mix=0;
        for(size_t i=0;i<text.size();++i) {
            mix^=text[i];
            unsigned char c=mix^key[i%key.size()];
            switch(c) {
                case 0:out+="\\0";break;
                case 1:out+="\\a";break;
                case '\r':out+="\\r";break;
                case '\n':out+="\\n";break;
                case '\\':out+="\\\\";break;
                default:out+=char(c);
            }
        }
        return out+'\001';
    }
    static string unpack(const string& key,const string& frame) {
        if(key.empty() || frame.size()<7 || frame.back()!=1) return {};
        string out;unsigned char previous=0;
        for(size_t i=5;i+1<frame.size();++i) {
            unsigned char c=frame[i];
            if(c=='\\') {
                if(++i+1>=frame.size()) return {};
                switch(frame[i]) {
                    case '0':c=0;break;case 'a':c=1;break;
                    case 'r':c='\r';break;case 'n':c='\n';break;
                    case '\\':c='\\';break;default:return {};
                }
            }
            c^=key[out.size()%key.size()];
            out+=char(previous^c);
            previous=c;
        }
        return out;
    }
    bool outgoing(const Message& m,string& line) const {
        if(m.verb!="privmsg" && m.verb!="notice") return false;
        string rest=m.args;
        auto dest=word(rest);
        if(dest.find(',')!=dest.npos) {
            std::replace(dest.begin(),dest.end(),',',' ');
            while(!dest.empty()) if(get(word(dest))) {line.clear();return true;}
            return false;
        }
        auto* key=get(dest);
        if(!key) return false;
        const auto& text=rest.empty()?m.body:rest;
        auto body=text[0]==5?text.substr(1):frame(*key,text);
        line=m.verb+" "+dest+" :"+body;
        if(body.empty() || line.size()>510) line.clear();
        return true;
    }
    bool incoming(Message& m,const string& me) const {
        if((m.verb!="privmsg" && m.verb!="notice") || m.body.compare(0,5,"\001SED ")!=0) return false;
        auto* key=get(lower(m.args)==lower(me)?m.from:m.args);
        auto text=key?plainText(unpack(*key,m.body)):string();
        m.body=text.empty()?"[ENCRYPTED MESSAGE]":"[SED] "+text;
        return true;
    }
};
}
