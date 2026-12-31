#include "check.h"
#include "../../src/ui/UtilityCore.h"
#include "../../src/ui/ZipCore.h"
#include <random>
using namespace jacce::utility;
TEST(paths){
 CHECK(userPath("/"));CHECK(userPath("/Music/song.mp3"));CHECK(userPath("/Docs/é.txt"));
 for(auto p:{"","/jacce","/JACCE/keys","/x/../jacce","/x//y","/x/","/x/./a","/x\\a","/x~1","/x. ","/jacce.","/x:foo","x","/x?"})CHECK(!userPath(p));
}
TEST(scientific){
 Calc c;double x=0;
 CHECK(c.evaluate("sin(30)+2^3",x));CHECK(std::abs(x-8.5)<1e-10);
 CHECK(c.evaluate("-2^2",x));CHECK_EQ(x,-4.0);CHECK(c.evaluate("2^-2",x));CHECK_EQ(x,0.25);
 CHECK(c.evaluate("2^3^2",x));CHECK_EQ(x,512.0);
 CHECK(c.evaluate("sqrt(81)+log(100)+ln(e)",x));CHECK(std::abs(x-12)<1e-10);
 for(auto s:{"","1/0","sqrt(-1)","1+","2 3","((((((((((((((((((((((((((((((1))))))))))))))))))))))))))))))","sin(2","nan","2^99999","-","."})CHECK(!c.evaluate(s,x));
}
TEST(gregorian){
 CHECK(leap(2000));CHECK(!leap(1900));CHECK(!leap(2100));CHECK_EQ(days(2028,2),29);CHECK_EQ(days(2027,2),28);
 CHECK_EQ(weekday(2026,12,18),5);CHECK_EQ(weekday(2000,1,1),6);CHECK_EQ(weekday(1,1,1),1);
}
TEST(pbm_bounds){
 unsigned w=0,h=0;std::vector<uint8_t> v;
 auto pic=std::string("P4\n# test\n8 1\n")+char(0x80);
 CHECK(pbm(pic,w,h,v));CHECK_EQ(w,8u);CHECK_EQ(h,1u);CHECK_EQ(v.size(),1u);
 CHECK(!pbm("P4\n999 999\nX",w,h,v));CHECK(!pbm("P4\n8 1\n",w,h,v));CHECK(!pbm(pic+"x",w,h,v));
}
TEST(feed_bounds){
 auto titles=feedTitles("<rss><channel><title>Channel</title><item><title><![CDATA[Article]]></title></item></channel></rss>");
 CHECK_EQ(titles.size(),2u);CHECK_EQ(titles[1],"Article");CHECK(feedTitles("<!DOCTYPE x><title>x</title>").empty());CHECK(feedTitles(std::string(65537,'a')).empty());
}
TEST(zip_valid){
 std::vector<uint8_t> b(30+5+3+46+5+22,0);
 auto put16=[&](size_t o,uint16_t n){b[o]=n;b[o+1]=n>>8;};auto put32=[&](size_t o,uint32_t n){put16(o,n);put16(o+2,n>>16);};
 put32(0,0x04034b50);put16(4,20);put32(18,3);put32(22,3);put16(26,5);std::memcpy(b.data()+30,"a.txtabc",8);
 unsigned c=38;put32(c,0x02014b50);put16(c+4,20);put16(c+6,20);put32(c+20,3);put32(c+24,3);put16(c+28,5);std::memcpy(b.data()+c+46,"a.txt",5);
 unsigned e=c+51;put32(e,0x06054b50);put16(e+8,1);put16(e+10,1);put32(e+12,51);put32(e+16,c);
 auto read=[&](uint32_t off,uint8_t* d,size_t n){if(off>b.size()||n>b.size()-off)return false;std::memcpy(d,b.data()+off,n);return true;};
 std::vector<ZipEntry> entries;CHECK(zipList(b.size(),read,entries));CHECK_EQ(entries.size(),1u);
 std::vector<uint8_t> packed;CHECK(zipData(b.size(),read,entries[0],packed));CHECK_EQ(std::string(packed.begin(),packed.end()),"abc");b[30]='x';CHECK(!zipData(b.size(),read,entries[0],packed));
}
TEST(feed_items){auto v=feedItems("<rss><item><title>A</title><description><![CDATA[<b>Hello</b>]]></description><link>https://example.test/</link></item></rss>");CHECK_EQ(v.size(),1u);CHECK_EQ(v[0].title,"A");CHECK(v[0].summary.find("Hello")!=std::string::npos);auto a=feedItems("<feed><entry><title>B</title><link href='https://example.test/'/><summary>World</summary></entry></feed>");CHECK_EQ(a.size(),1u);CHECK_EQ(a[0].link,"https://example.test/");}
TEST(zip_malformed){
 std::vector<ZipEntry> entries;std::mt19937 gen(45);
 for(unsigned i=0;i<2000;++i){std::vector<uint8_t> b(gen()%512);for(auto& x:b)x=gen();auto read=[&](uint32_t off,uint8_t* d,size_t n){if(off>b.size()||n>b.size()-off)return false;std::memcpy(d,b.data()+off,n);return true;};CHECK(!zipList(b.size(),read,entries));}
}
int main(){return jacce_test::runAll();}

#include "../../src/ui/FeedDownload.h"
#include <map>
TEST(feed_download){
 const std::string url="https://example.net/sito/news.xml";
 CHECK_EQ(feedRedirect(url,"/rss.xml"),"https://example.net/rss.xml");
 CHECK(feedRedirect(url,"http://example.net/unsafe").empty());
 CHECK(feedRedirect(url,"https://a@b").empty());
 FeedDownload f;
 CHECK_EQ(f.next(7042),2048u);
 f.data="<rss><item><title>A</title></item>";
 CHECK(f.usable());CHECK(!f.complete(7042));
 f.data.resize(7041,' ');CHECK_EQ(f.next(7042),1u);
 f.data+=" ";CHECK(f.complete(7042));CHECK_EQ(f.next(7042),0u);
 CHECK(!f.complete(0));f.data.resize(65536,' ');CHECK(f.complete(0));CHECK(f.usable());
 f.data="<html>bad gateway</html>";CHECK(!f.usable());
}
TEST(feed_large_entries){
 CHECK_EQ(FeedDownload::goal(-1),65536u);
 CHECK_EQ(FeedDownload::goal(0),65536u);
 CHECK_EQ(FeedDownload::goal(4095),4095u);
 CHECK_EQ(FeedDownload::goal(INT64_MAX),65536u);
 FeedDownload f;
 f.data="<rss><item><title>First</title><description><![CDATA["+std::string(50000,'x')+"]]></description></item>"
        "<item><title>Second</title><description>unfinished";
 CHECK(f.usable());
 FeedCursor cursor(f.data);
 std::string title;
 CHECK(cursor.next(title));CHECK_EQ(title,"First");
 CHECK(cursor.item.data()>=f.data.data()&&cursor.item.data()<f.data.data()+f.data.size());
 auto item=cursor.read(title);
 CHECK_EQ(item.summary,std::string(2048,'x'));
 CHECK(!cursor.next(title));CHECK_EQ(cursor.count,1u);
 f.data.assign(65537,' ');CHECK(!f.usable());
 f.data="<!DOCTYPE x><item><title>rejected</title></item>";CHECK(!f.usable());
 CHECK_EQ(item.title,"First");CHECK_EQ(item.summary.size(),2048u);
}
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
TEST(feed_self_test){
 FeedDownload f;
 char b[FeedDownload::block];
 CHECK_EQ(feedSample(b,0,0),0);
 CHECK_EQ(feedSample(b,sizeof b-1,0),0);
 CHECK_EQ(feedSample(b,sizeof b,1),0);
 CHECK_EQ(feedSample(b,sizeof b,f.limit),0);
 f.data.reserve(f.goal(f.limit));
 const auto* start=f.data.data();
 for(size_t offset=0;offset<f.limit;offset+=sizeof b){
  CHECK_EQ(countSample(f),0);
  int n=feedSample(b,f.next(f.limit),offset);
  CHECK_EQ(n,int(sizeof b));
  if(n!=sizeof b)return;
  f.data.append(b,n);
  CHECK(f.data.data()==start);
 }
 CHECK(f.complete(f.limit));
 CHECK_EQ(countSample(f),32);
 f.data.at(f.data.rfind('B'))='X';
 CHECK_EQ(countSample(f),0);
}
TEST(feed_title_cursor){
 FeedDownload f;
 f.data="<feed><entry><title></title></entry>";
 for(int i=1;i<=38;++i)
  f.data+="<entry><title>"+std::to_string(i)+"</title><content>body</content>"
          "<link href=\"https://example.test/a\"/></entry>";
 CHECK(f.usable());
 FeedCursor cursor(f.data);
 std::string title;
 for(unsigned i=1;i<=32;++i){
  CHECK(cursor.next(title));CHECK_EQ(cursor.count,i);CHECK_EQ(title,std::to_string(i));
 }
 auto selected=cursor.read(title);
 CHECK_EQ(selected.summary,"body");CHECK_EQ(selected.link,"https://example.test/a");
 CHECK(!cursor.next(title));CHECK_EQ(feedItems(f.data).size(),32u);
}
TEST(feed_cache_preserves_settings_and_selected){
 std::map<std::string,CachedFeed> feeds;
 for(unsigned i=0;i<16;++i){
  auto& feed=feeds[std::to_string(i)];
  feed.minutes=15;
  feed.last=uint32_t(UINT32_MAX-8+i);
  feed.cache.assign(FeedDownload::limit,'x');
  trimFeeds(feeds,feed,"0",feed.last);
  CHECK(!feed.cache.empty());CHECK(!feeds.at("0").cache.empty());
  unsigned retained=0;
  for(auto& row:feeds){
   auto& f=row.second;
   CHECK_EQ(f.minutes,15u);
   if(!f.cache.empty())++retained;
   else CHECK_EQ(feedAllocation(f.cache),0u);
  }
  CHECK_EQ(retained,std::min(i+1,3u));
 }
 CHECK_EQ(feeds.size(),16u);
 CHECK(!feeds.at("14").cache.empty());CHECK(feeds.at("13").cache.empty());
}
