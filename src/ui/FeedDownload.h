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
    static constexpr size_t limit=FeedCursor::limit;
    static constexpr size_t block=2048;
    std::string data;
    static size_t goal(int64_t length) {
        return length>0 && length<int64_t(limit)?size_t(length):limit;
    }
    bool complete(int64_t length)const {
        return data.size()==limit || (length>0 && data.size()==uint64_t(length));
    }
    size_t next(int64_t length)const {
        const auto size=goal(length);
        return data.size()<size?std::min(block,size-data.size()):0;
    }
    bool usable()const {
        std::string title;
        return FeedCursor(data).next(title);
    }
};
// A local diagnostic fills one item per read. No input, URLs or feed cache
// are needed to exercise a maximum-sized transfer and the reader.
inline int feedSample(char* dest,size_t size,size_t offset) {
    if(size!=FeedDownload::block||offset%size||offset>=FeedDownload::limit)return 0;
    constexpr char open[]="<rss><channel>";
    constexpr char item[]="<item><title>A</title><description>B</description></item>";
    constexpr char close[]="</channel></rss>";
    static_assert(sizeof open+sizeof item+sizeof close<FeedDownload::block);
    std::memset(dest,' ',size);
    if(!offset)std::memcpy(dest,open,sizeof open-1);
    std::memcpy(dest+sizeof open,item,sizeof item-1);
    if(offset+size==FeedDownload::limit)std::memcpy(dest+size-(sizeof close-1),close,sizeof close-1);
    return int(size);
}
inline int countSample(const FeedDownload& feed) {
    if(feed.data.size()!=FeedDownload::limit||!feed.usable())return 0;
    FeedCursor cursor(feed.data);
    std::string title;
    while(cursor.next(title))if(title!="A"||cursor.read(title).summary!="B")return 0;
    return int(cursor.count);
}
inline size_t feedAllocation(const std::string& data) {
    return data.capacity()>std::string{}.capacity()?data.capacity()+1:0;
}

// Each payload is at most 64 KiB. Keep the newly received feed, the one
// being read, and one recent result. Eviction never erases a subscription.
struct CachedFeed {
    unsigned minutes=0;
    uint32_t last=0;
    std::string cache,error;
};
template<class Feeds>
void trimFeeds(Feeds& feeds,const CachedFeed& received,const std::string& selected,uint32_t now) {
    CachedFeed* oldest=nullptr;
    unsigned count=0;
    for(auto& row:feeds){
        auto& current=row.second;
        if(current.cache.empty())continue;
        ++count;
        if(&current==&received || row.first==selected)continue;
        if(!oldest || now-current.last>now-oldest->last)oldest=&current;
    }
    if(count>3 && oldest)std::string{}.swap(oldest->cache);
}
}
