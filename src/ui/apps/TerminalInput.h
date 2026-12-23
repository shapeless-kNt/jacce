#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>

namespace jacce::ui::apps {
// Keep the initial prefix during repeated Tab presses. Rebuild candidates
// from the active conversation rather than carrying names between networks.
struct NickCompletion {
    std::string prefix, before, previous;
    unsigned cursor=0;
    template<class Collect>
    std::string complete(std::string line, Collect collect,bool sorted=false) {
        if(previous.empty() || line!=previous) {
            auto pos=line.find_last_of(" \t\n");
            before=line.substr(0,pos==line.npos?0:pos+1);
            prefix=line.substr(before.size());
            if(sorted && !prefix.empty() && prefix.front()=='@') {
                before+='@';prefix.erase(0,1);
            }
            cursor=0;
        }
        std::vector<std::string> hits;
        collect([&](std::string nick) {
            if(nick.empty() || nick.size()>64 || nick.size()<prefix.size() || hits.size()>=64) return;
            if(!std::equal(prefix.begin(),prefix.end(),nick.begin(),[](unsigned char a,unsigned char b){
                return std::tolower(a)==std::tolower(b);
            })) return;
            if(std::find(hits.begin(),hits.end(),nick)==hits.end()) hits.push_back(nick);
        });
        if(hits.empty()) return line;
        if(sorted) std::sort(hits.begin(),hits.end(),[](const auto& a,const auto& b) {
            return std::lexicographical_compare(a.begin(),a.end(),b.begin(),b.end(),
                [](unsigned char x,unsigned char y){return std::tolower(x)<std::tolower(y);});
        });
        previous=before+hits[cursor++%hits.size()]+(before.empty()?": ":" ");
        return previous;
    }
};
}
