#pragma once
#include <string>
#include <vector>

namespace jacce::rrcsplit {
inline bool active(const std::string& mode,bool radio) {
    return mode=="always" || (mode=="auto" && radio);
}
// One hour of airtime, in milliseconds. Use separate stop/resume thresholds
// so a reading oscillating near 1% does not repeatedly empty the outbox.
inline bool blocking(bool radio,unsigned airMs,bool held) {
    return radio && airMs >= (held ? 32400u : 36000u);
}
inline bool tooLong(size_t bytes,size_t bodyLimit,bool split) {
    return bytes > bodyLimit*(split ? 3u : 1u);
}
inline unsigned pace(double seconds) {
    return !(seconds>1)?1000:seconds>=4?4000:unsigned(seconds*1000+0.5);
}
// Use byte budgets for radio packets and character counts when shortening
// an individual word. Never enqueue only the first part of a message.
inline std::vector<std::string> pieces(const std::string& text,size_t limit,size_t slots) {
    if(!slots || limit<8 || text.empty()) return {};
    if(text.size()<=limit) return {text};
    std::vector<std::string> out;
    std::string pending;
    auto emit=[&](const std::string& s) {
        if(out.size()>=slots || s.size()>limit-3) return false;
        out.push_back(s+"\xe2\x80\xa6");
        return true;
    };
    for(size_t start=0;;) {
        auto end=text.find(' ',start);
        auto word=text.substr(start,end-start);
        auto candidate=pending.empty()?word:pending+" "+word;
        if(candidate.size()+(end==text.npos?0:text.size()-end)<=limit) {
            pending=std::move(candidate);
            if(end!=text.npos) pending.append(text,end,text.npos);
            break;
        }
        if(candidate.size()<=limit-3) pending=std::move(candidate);
        else {
            if(!pending.empty() && !emit(pending)) return {};
            pending=std::move(word);
            while(pending.size()>limit-3) {
                size_t chars=0;
                for(unsigned char c:pending) if((c&192)!=128) ++chars;
                size_t bytes=pending.size();
                while(bytes>limit-3 && chars>1) {
                    size_t keep=chars*3/4;
                    while(chars>keep) {
                        do {--bytes;} while(bytes && (pending[bytes]&192)==128);
                        --chars;
                    }
                }
                if(!bytes || !emit(pending.substr(0,bytes))) return {};
                pending.erase(0,bytes);
            }
        }
        if(end==text.npos) break;
        start=end+1;
    }
    if(!pending.empty()) {
        if(out.size()>=slots) return {};
        out.push_back(std::move(pending));
    }
    return out;
}
}
