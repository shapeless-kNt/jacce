#pragma once
#include "IrcMatch.h"
#include "Irc.h"

namespace jacce::irc {
// Unordered Latin-1 input pair and resulting byte. The UI always uses UTF-8.
// BitchX 1.2.1 / VT300 and VT400 mappings plus jacceOS colon shortcuts.
struct Digraphs {
    static constexpr unsigned char defaults[][3]={
        {32,168,34},{32,180,39},{33,33,161},{33,80,182},{33,83,167},{33,94,166},
        {33,126,161},{34,34,168},{34,60,187},{34,62,171},{34,65,196},{34,69,203},
        {34,73,207},{34,79,214},{34,85,220},{34,97,228},{34,101,235},{34,105,239},
        {34,111,246},{34,117,252},{34,121,255},{39,39,180},{39,65,193},{39,69,201},
        {39,73,205},{39,79,211},{39,85,218},{39,89,221},{39,97,225},{39,101,233},
        {39,105,237},{39,111,243},{39,117,250},{40,40,91},{40,45,123},{41,41,93},
        {41,45,125},{42,65,197},{42,97,229},{43,43,35},{43,45,177},{44,44,184},
        {44,45,172},{44,67,199},{44,99,231},{45,45,173},{45,58,247},{45,68,208},
        {45,76,163},{45,89,165},{45,94,175},{45,97,170},{45,100,240},{45,111,186},
        {46,94,183},{47,47,92},{47,60,92},{47,67,162},{47,79,216},{47,85,181},
        {47,94,124},{47,111,248},{48,67,169},{48,83,167},{48,88,164},{48,94,176},
        {49,50,189},{49,52,188},{49,94,185},{50,94,178},{51,52,190},{51,94,179},
        {58,97,228},{58,101,235},{58,105,239},{58,111,246},{58,117,252},{60,60,171},
        {61,76,163},{61,89,165},{62,62,187},{63,63,191},{63,126,191},{64,65,197},
        {64,97,229},{65,65,64},{65,69,198},{65,94,194},{65,95,170},{65,96,192},
        {65,126,195},{65,168,196},{65,176,197},{65,180,193},{67,79,169},{67,124,162},
        {67,184,199},{69,94,202},{69,96,200},{69,168,203},{69,180,201},{72,84,222},
        {73,94,206},{73,96,204},{73,168,207},{73,180,205},{78,126,209},{79,82,174},
        {79,83,167},{79,88,164},{79,94,212},{79,95,186},{79,96,210},{79,126,213},
        {79,168,214},{79,180,211},{85,94,219},{85,96,217},{85,168,220},{85,180,218},
        {89,180,221},{94,97,226},{94,101,234},{94,105,238},{94,111,244},{94,117,251},
        {96,97,224},{96,101,232},{96,105,236},{96,111,242},{96,117,249},{97,101,230},
        {97,126,227},{97,168,228},{97,176,229},{97,180,225},{99,184,231},{101,168,235},
        {101,180,233},{104,116,254},{105,168,239},{105,180,237},{110,126,241},{111,126,245},
        {111,168,246},{111,180,243},{115,115,223},{117,168,252},{117,180,250},{120,120,215},
        {121,168,255},{124,124,166},
    };
    struct Entry {unsigned key;string value;};
    std::vector<Entry> edits;
    bool cleared=false;
    static string utf(unsigned c) {
        if(c<32 || (c>=127 && c<160) || c>255) return {};
        if(c<128) return string(1,char(c));
        return string{char(192|(c>>6)),char(128|(c&63))};
    }
    static unsigned code(const string& s) {
        if(s.size()==1) return (unsigned char)s.front();
        if(s.size()==2 && ((unsigned char)s[0]==194 || (unsigned char)s[0]==195) &&
           (s[1]&192)==128) return ((s[0]&3)<<6)|(s[1]&63);
        if(s.empty() || s.size()>3 || s.find_first_not_of("0123456789")!=s.npos) return 0;
        return unsigned(std::atoi(s.c_str()));
    }
    static unsigned pair(unsigned a,unsigned b) {
        if(utf(a).empty() || utf(b).empty()) return 0;
        return a<b?(a<<8)|b:(b<<8)|a;
    }
    string get(unsigned key) const {
        for(auto& d:edits) if(d.key==key) return d.value;
        if(!cleared) for(auto& d:defaults) if(unsigned(d[0]*256+d[1])==key) return utf(d[2]);
        return {};
    }
    bool replace(unsigned key,const string& value) {
        if(!key || key!=pair(key>>8,key&255)) return false;
        for(auto& e:edits) if(e.key==key) {e.value=value;return true;}
        if(edits.size()>=256) return false;
        edits.push_back({key,value});return true;
    }
    string list() const {
        string out;
        auto show=[&](unsigned k,const string& v){
            if(!v.empty()) out+=utf(k>>8)+utf(k&255)+"="+v+" ";
        };
        if(!cleared) for(auto& d:defaults) {
            unsigned k=d[0]*256+d[1];
            if(std::none_of(edits.begin(),edits.end(),[&](auto& e){return e.key==k;})) show(k,utf(d[2]));
        }
        for(auto& e:edits) show(e.key,e.value);
        return out;
    }
    bool command(string args,string& result) {
        auto key=word(args),op=lower(key);
        if((jacce::irc::oneOf(op,"-clear\000-\000-reset\000")) && args.empty()) {
            edits.clear();cleared=op!="-reset";return true;
        }
        if(jacce::irc::oneOf(op,"-add\000-remove\000")) {
            unsigned a=code(word(args)),b=code(word(args));
            if(op=="-remove") return args.empty() && replace(pair(a,b),"");
            auto val=utf(code(args));
            return !val.empty() && replace(pair(a,b),val);
        }
        if(key.size()==3 && key[0]=='-' && args.empty()) return replace(pair(key[1],key[2]),"");
        if(key.size()!=2) return false;
        auto k=pair((unsigned char)key[0],(unsigned char)key[1]);
        if(args.empty()) {result=get(k);return !result.empty();}
        if(args.size()>4 || (unsigned char)args.front()<32 || args[0]==127) return false;
        unsigned lead=(unsigned char)args.front();
        if(args.size()!=(lead<128?1u:lead<194?0u:lead<224?2u:lead<240?3u:lead<=244?4u:0u)) return false;
        for(size_t j=1;j<args.size();++j) if((args[j]&192)!=128) return false;
        return replace(k,args);
    }
};
}
