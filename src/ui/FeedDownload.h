#pragma once
#include "UtilityCore.h"
#include "FavoriteRecord.h"
namespace jacce::utility {
inline std::string feedRedirect(const std::string& base,std::string url) {
    if(url.empty() || url.size()>512)return {};
    if(url[0]=='/' && url.rfind("//",0)!=0)
        url=base.substr(0,base.find('/',base.find("://")+3))+url;
    if(!validFavoriteUrl(url) || (base.rfind("https://",0)==0 && url.rfind("https://",0)!=0))return {};
    return url;
}
// Bound the retained XML, accepting only fully closed items from a large feed.
// The final Content-Length byte is sufficient. Do not wait for a keep-alive
// server to close the socket or interpret a subsequent TLS EOF as an error.
struct FeedDownload {
    static constexpr size_t limit=65536;
    std::string data;
    bool complete(int64_t length)const {
        return data.size()==limit || (length>0 && data.size()==uint64_t(length));
    }
    size_t next(int64_t length)const {
        const size_t goal=length>0 && length<int64_t(limit)?size_t(length):limit;
        return data.size()<goal?std::min<size_t>(2048,goal-data.size()):0;
    }
    bool usable()const {return !feedItems(data).empty();}
};
}
