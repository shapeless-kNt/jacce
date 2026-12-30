#include "ui/FavoriteRecord.h"
#include "ui/MasterVolume.h"
#include "ui/IcyReader.h"
#include "ui/ProbeReply.h"
#include "ui/CalendarTasks.h"
#include "ui/DataUsage.h"
#include "net/TrafficMonth.h"
#include "boards/tdeckmax/app/BluetoothStartup.h"
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <vector>
#define CHECK(v) do {if(!(v)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#v);std::exit(1);}}while(0)
using namespace jacce::utility;
static void checkTrafficMonth() {
    jacce::net::TrafficMonth window;
    unsigned calls=0;
    int offset=0;
    auto convert=[&](const std::time_t* epoch,std::tm* local) {
        ++calls;
        std::time_t adjusted=*epoch+offset;
        return gmtime_r(&adjusted,local);
    };
    CHECK(window.resolve(0,convert)==0 && !calls);
    constexpr int64_t midJanuary=1736899200; // 2025-01-15 UTC
    for(int i=0;i<1000;++i)CHECK(window.resolve(midJanuary+i,convert)==202501);
    CHECK(calls==1);
    // Include leap day, shorter months, offset changes on a cached day,
    // corrections backwards and jumps near UTC midnight.
    for(int direction : {1,-1})for(int day=0;day<=820;++day) {
        for(int shift : {-86400,86400,19800,-36000,46800,0}) {
            offset=shift;
            for(int second : {-1,0,1,43199,86399}) {
                std::time_t epoch=midJanuary+direction*day*86400LL+second;
                if(epoch<1700000000) {
                    CHECK(window.resolve(epoch,convert)==0);
                    continue;
                }
                std::time_t adjusted=epoch+offset;
                std::tm expected{};
                CHECK(gmtime_r(&adjusted,&expected));
                CHECK(window.resolve(epoch,convert)==uint32_t(expected.tm_year+1900)*100+expected.tm_mon+1);
            }
        }
    }
}
int main(){
 checkTrafficMonth();
 using namespace jacce::probe;
 for(auto h:{"example.org","a-b.test","192.0.2.1","localhost"})CHECK(validHost(h));
 for(auto h:{"","-foo","a..b","a-","host:80","256.1.2.3","1.2.3","https://example.org","01.0.0.1"})CHECK(!validHost(h));
 unsigned char ip[]={192,0,2,1},req[]={8,0,0,0,22,44,0,1},p[56]{};
 p[0]=p[28]=0x45;p[9]=p[37]=1;
 memcpy(p+12,ip,4);memcpy(p+24,req+4,4);
 CHECK(match(p,28,ip,req)==Reply::Echo);
 p[20]=11;memcpy(p+44,ip,4);memcpy(p+48,req,8);
 for(unsigned n=0;n<56;n++)CHECK(match(p,n,ip,req)==Reply::Ignore);
 CHECK(match(p,56,ip,req)==Reply::Hop);
 p[20]=3;CHECK(match(p,56,ip,req)==Reply::Unreachable);
 p[55]++;CHECK(match(p,56,ip,req)==Reply::Ignore);
 p[55]--;p[44]++;CHECK(match(p,56,ip,req)==Reply::Ignore);
 p[28]=0x4f;CHECK(match(p,56,ip,req)==Reply::Ignore);
 using namespace jacce::fw::btchat;
 for (unsigned v=0;v<=255;v++) {
    using namespace jacce::audio;
    CHECK(volumeClamp(v)<=100);
    CHECK(volumeChange(v,true)<=100&&volumeChange(v,false)<=100);
    CHECK(volumeScale(v,100)==volumeClamp(v));CHECK(volumeScale(v,0)==0);
    for(unsigned m=0;m<=100;m++){
       CHECK(volumeScale(v,m)<=volumeClamp(v));if(m)CHECK(volumeScale(v,m)>=volumeScale(v,m-1));
    }
 }
 CHECK(jacce::audio::volumeChange(100,true)==100);
 CHECK(jacce::audio::volumeChange(0,false)==0);
 CHECK(jacce::audio::volumeScale(75,50)==38);

 CHECK(!sufficientStartupHeap(22419,9716));CHECK(!sufficientStartupHeap(50000,9716));CHECK(sufficientStartupHeap(50000,18000));
 CHECK(!quarantinedAttempt(0,true));CHECK(!quarantinedAttempt(46,true));CHECK(quarantinedAttempt(guardGeneration,true));CHECK(!quarantinedAttempt(guardGeneration,false));
 CHECK(validFavoriteUrl("http://radio.example/stream.mp3"));
 CHECK(validFavoriteUrl("https://radio.example/a?b=1"));CHECK(!validFavoriteUrl("http://"));CHECK(!validFavoriteUrl("http://user@host/"));CHECK(!validFavoriteUrl("https://a\nhttps://b"));CHECK(!validFavoriteUrl("file:///etc/passwd"));
 std::string list;
 for(unsigned i=0;i<16;i++)list+="https://example.net/"+std::to_string(i)+std::string(460,'x')+"\n";
 CHECK(list.size()>3900&&validFavorites(list));CHECK(!validFavorites(list+"https://example.net/17\n"));
 auto bytes=favoriteEncode(123,list);auto r=favoriteDecode(bytes);CHECK(r.valid&&r.revision==123&&r.data==list);
 for(unsigned i=0;i<bytes.size();i+=37){auto damaged=bytes;damaged[i]^=1;CHECK(!favoriteDecode(damaged).valid);}
 CHECK(!favoriteDecode(bytes.substr(0,bytes.size()-1)).valid);
 auto deleted=favoriteDecode(favoriteEncode(124,""));CHECK(deleted.valid&&deleted.revision==124&&deleted.data.empty());

 std::string input="abcd";input+=char(1);input+=std::string(16,'M');input+="efgh";input+=char(0);input+="ijkl";
 size_t pos=0;auto read=[&](uint8_t* out,unsigned n){n=std::min<unsigned>(n,std::min<size_t>(2,input.size()-pos));std::memcpy(out,input.data()+pos,n);pos+=n;return int(n);};
 IcyReader icy(4);std::string actual;uint8_t buf[8];while(actual.size()<12){auto n=icy.read(buf,sizeof buf,read);CHECK(n>0);actual.append(reinterpret_cast<char*>(buf),n);}CHECK(actual=="abcdefghijkl");
 pos=0;IcyReader noIcy(0);CHECK(noIcy.read(buf,2,read)==2&&buf[0]=='a'&&buf[1]=='b');
 IcyReader truncated(4);input="abcd";input+=char(1);input+="short";pos=0;CHECK(truncated.read(buf,4,read)==2);CHECK(truncated.read(buf,4,read)==2);CHECK(truncated.read(buf,4,read)==-1);

 auto event=calendarEvent("2028-02-29|Planning | @1");CHECK(event.date=="2028-02-29"&&event.title=="Planning | @1"&&event.task==0);
 event.task=1;auto linked=calendarEvent(calendarRecord(event));CHECK(linked.task==1&&linked.title==event.title&&linked.date==event.date);
 linked.task=2;CHECK(calendarEvent(calendarRecord(linked)).task==2);
 CHECK(calendarEvent("2026-02-29|Bad").date.empty());CHECK(calendarEvent("@1|3|2026-01-01|bad").date.empty());
 CHECK(icyField("StreamUrl='https://station';StreamTitle='Guns N' Roses - Test';","StreamTitle")=="Guns N' Roses - Test");
 CHECK(icyField("StreamTitle='missing terminator","StreamTitle").empty());
 std::string wire="ABCD";std::string block="StreamTitle='Track';";block.resize(32,'\0');wire+=char(2);wire+=block;wire+="EFGH";pos=0;
 IcyReader meta(4);std::string captured;auto fragmented=[&](uint8_t* b,unsigned n){auto k=std::min<size_t>({size_t(n),size_t(3),wire.size()-pos});std::memcpy(b,wire.data()+pos,k);pos+=k;return int(k);};std::string audio;
 while(pos<wire.size()){int got=meta.read(buf,4,fragmented,[&](const std::string& m){captured=icyField(m,"StreamTitle");});CHECK(got>0);audio.append(reinterpret_cast<char*>(buf),got);}
 CHECK(audio=="ABCDEFGH"&&captured=="Track");
 DataUsage usage;CHECK(usage.update({10,20},0));CHECK(usage.lifetime.total()==30&&usage.unassigned.total()==30);
 CHECK(usage.update({5,5},202612));CHECK(usage.month.total()==40&&usage.trip.total()==40);
 CHECK(usage.update({11,9},202701));CHECK(usage.month.total()==20&&usage.lifetime.total()==60);
 CHECK(usage.update({2,3},0));CHECK(usage.unassigned.total()==5&&usage.month.total()==20);
 CHECK(usage.update({},202701));CHECK(usage.month.total()==25&&usage.unassigned.total()==0);
 CHECK(usage.update({1,1},202612));CHECK(usage.monthKey==202701&&usage.month.total()==25&&usage.unassigned.total()==2);
 usage.trip={};CHECK(usage.trip.total()==0&&usage.lifetime.total()==67);
 CHECK(saturatingAdd(UINT64_MAX,1)==UINT64_MAX);CHECK(byteCount(1024)=="1.00 KiB");
 std::puts("PASS BLE low heap / generation guard, 16 long favorites, corruption and deletion, ICY fragmented metadata.");
}
