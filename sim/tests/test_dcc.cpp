#include "IrcParty.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace jacce::irc;
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"DCC check failed at %d\n",__LINE__);std::abort();} } while(0)
struct Files {
    inline static string src, dst, saved;
    static bool catalog(unsigned,string& data,bool save) {
        if(save) saved=data;else data=saved;
        return true;
    }
    inline static bool committed=false;
    size_t off=0;
    bool open(string name,uint32_t& n){ n=src.size(); return name=="test.bin"; }
    bool create(string name,uint32_t n){ return name=="test.bin" && n==src.size() && !committed; }
    bool seek(uint32_t n){off=n;return true;}
    bool resume(string name,uint32_t size,uint32_t& n){
        if(name!="test.bin" || dst.empty() || dst.size()>=size) return false;
        n=dst.size();return true;
    }
    bool read(char* buf,size_t n){src.copy(buf,n,off); off+=n;return true;}
    bool write(const char* buf,size_t n){dst.append(buf,n);return true;}
    bool commit(){committed=true;return true;}
    void cancel(){}
};
int main(){
    using namespace dcc;
    CHECK(!basenameOK("../bad") && !basenameOK(".env") && !basenameOK("a/b") && !basenameOK("a\\b"));
    CHECK(!number("4294967296") && number("4294967295")==UINT32_MAX);
    Offer test;
    CHECK(!test.parse(Message(":a PRIVMSG #room :\001DCC CHAT chat 2130706433 4242\001"),"b"));
    CHECK(!test.parse(Message(":a PRIVMSG b :\001DCC SEND ../f 2130706433 4242 1\001"),"b"));
    CHECK(!test.parse(Message(":a PRIVMSG b :\001DCC CHAT chat 2130706433 0\001"),"b"));
    CHECK(!test.parse(Message(":a PRIVMSG b :\001DCC SEND f 2130706433 4242 999999999\001"),"b"));
    CHECK(test.parse(Message(":a PRIVMSG b :\001DCC SEND \"some file.txt\" 2130706433 4242 25\001"),"b"));
    CHECK(test.name=="some file.txt" && quotedName(test.name)=="\"some file.txt\"");
    CHECK(!test.parse(Message(":a PRIVMSG b :\001DCC SEND \"../bad file\" 2130706433 4242 25\001"),"b"));
    CHECK(!test.parse(Message(":a PRIVMSG b :\001DCC SEND \"bad file 2130706433 4242 25\001"),"b"));
    for(int i=0;i<33753;++i) Files::src.push_back(char(i));
    uint32_t offset=0;
    CHECK(resendHeader(0x1020304)==string("\xab\xfe\x01\0\x04\x03\x02\x01",8));
    CHECK(resendOffset(string("\xfe\xab\0\x33\x01\x02\x03\x04",8),limit,offset) && offset==0x1020304);
    CHECK(!resendOffset(resendHeader(15),15,offset));
    CHECK(!resendOffset("abc",15,offset) && !resendOffset(string(8,0),15,offset));
    {
        Catalog<Files> packs;Peer<Files> file;
        string wire,logs;
        auto send=[&](string line){wire=line;return true;};
        auto emit=[&](Event e){logs+=e.text;};
        auto local=[&](string line){packs.local(line,file,0,0x7f000001,send,emit);};
        auto request=[&](string key,uint32_t now) {
            return packs.incoming(Message(":b!u@host PRIVMSG a :\001CDCC RESEND #1 "+key+"\001"),"a",now,send,emit);
        };
        packs.host="one.example";local("offer test.bin sample");local("on");
        CHECK(!packs.protect(1,"") && !packs.protect(1,"two words"));
        CHECK(packs.protect(1,"AbC.234"));
        CHECK(request("abc.234",0) && packs.requests.empty() && wire=="NOTICE b :CDCC DENIED");
        local("resend b #1");CHECK(file.idle());
        CHECK(request("AbC.234",3100) && packs.requests.size()==1);
        CHECK(packs.save() && Files::saved.find("AbC.234")==string::npos && logs.find("AbC.234")==string::npos);
        CHECK(packs.load() && packs.packs[0].locked && !packs.packs[0].key);
        local("on");CHECK(request("AbC.234",6200) && packs.requests.empty());
        CHECK(packs.protect(1,"AbC.234") && request("AbC.234",9300) && packs.requests.size()==1);
        packs.incoming(Message(":b!u@host QUIT :bye"),"a",9301,send,emit);
        CHECK(packs.requests.empty());
        CHECK(request("AbC.234",12400) && packs.requests.size()==1);
        CHECK(packs.protect(1,"another") && packs.requests.empty());
        local("unsecure #1");CHECK(!packs.packs[0].locked);
    }
    // A reference peer sends the native header one byte at a time.
    for(bool valid:{false,true}) {
        Peer<Files> tx;
        string wire,log;
        auto sendLine=[&](string line){wire=line;return true;};
        auto emit=[&](Event e){log+=e.text;};
        tx.command("resend Bob test.bin",0,0x7f000001,sendLine,emit);
        Offer offer;
        CHECK(offer.parse(Message(":Ada "+wire),"Bob") && offer.resend);
        int fd=::socket(AF_INET,SOCK_STREAM,0);
        sockaddr_in dest{};dest.sin_family=AF_INET;
        dest.sin_addr.s_addr=htonl(offer.address);dest.sin_port=htons(offer.port);
        CHECK(fd>=0 && ::connect(fd,reinterpret_cast<sockaddr*>(&dest),sizeof dest)==0);
        tx.tick(1,emit);
        tx.command("accept Bob",2,0,sendLine,emit);
        const auto start=Files::src.size()-17;
        auto header=resendHeader(valid?start:Files::src.size());
        char bytes[64];
        for(unsigned i=0;i<8;i++) {
            CHECK(::send(fd,&header[i],1,0)==1);
            tx.tick(i+3,emit);
            if(i<7) CHECK(::recv(fd,bytes,sizeof bytes,MSG_DONTWAIT)<0 && blocked());
        }
        for(unsigned i=0;i<250 && !tx.idle();++i) {tx.tick(i+11,emit);usleep(250);}
        if(valid) {
            CHECK(::recv(fd,bytes,sizeof bytes,MSG_DONTWAIT)==17 && string(bytes,17)==Files::src.substr(start));
            uint32_t ack=htonl(17);
            CHECK(::send(fd,&ack,4,0)==4);
            for(unsigned i=0;i<250 && !tx.idle();++i) {tx.tick(i+270,emit);usleep(250);}
            CHECK(tx.idle() && log.find("SEND OK")!=log.npos);
        } else CHECK(tx.idle() && log.find("RESEND ERROR")!=log.npos);
        ::close(fd);
    }
    for(int trial=0;trial<6;++trial) {
        bool historic=trial>=4;
        bool turbo=trial==3 || trial==5;
        if(turbo) {Files::dst.clear();Files::committed=false;}
        bool chat=trial==0;
        bool resume=trial==2 || historic;
        if(resume){Files::dst=Files::src.substr(0,1643);Files::committed=false;}
        Peer<Files> a,b;
        string wire,logs;
        auto send=[&](string line){wire=line;return true;};
        auto emit=[&](Event e){ logs+=e.text+"\n"; };
        constexpr uint32_t loop=0x7f000001;
        Catalog<Files> packs;
        auto local=[&](string line){packs.local(line,a,0,loop,send,emit);};
        Message request(":b!u@host PRIVMSG a :\001CDCC SEND #1\001");
        local("offer ../test.bin");
        CHECK(packs.packs.empty());
        local("offer test.bin sample");
        CHECK(packs.packs.size()==1 && !packs.incoming(request,"a",0,send,emit));
        packs.host="one.example";packs.owner="Ada";
        local("note #1 first note");
        CHECK(packs.packs[0].description=="sample" && packs.packs[0].note=="first note");
        local("save");
        CHECK(!Files::saved.empty());
        auto saved=Files::saved;
        packs.host="other.example";CHECK(!packs.load());
        packs.host="one.example";Files::saved+="bad\n";
        CHECK(!packs.load() && packs.packs.size()==1);
        Files::saved=saved;local("doffer #1");local("load");
        CHECK(packs.packs.size()==1 && !packs.enabled);
        CHECK(packs.packs[0].description=="sample" && packs.packs[0].note=="first note");
        Files::saved="CDCC1 one.example\n1 "+std::to_string(packs.packs[0].size)+" test.bin legacy\n";
        CHECK(packs.load() && packs.packs[0].description=="legacy" && packs.packs[0].note.empty());
        local("on");
        local("minspeed 1.25 20");CHECK(packs.minRate==1280 && packs.minTime==20);
        local("minspeed 2.5 0");CHECK(packs.minRate==1280);
        local("minspeed 0");CHECK(!packs.minRate);
        local("channel #a");local("notice");
        CHECK(wire=="NOTICE #a :CDCC 1 /ctcp Ada CDCC LIST");
        local("timer 2");wire.clear();
        CHECK(packs.timer(119999,"Ada",send) && wire.empty());
        CHECK(packs.timer(120000,"Eve",send) && wire=="NOTICE #a :CDCC 1 /ctcp Eve CDCC LIST");
        local("timer 0");CHECK(!packs.minutes);
        local("type public");local("plist");
        CHECK(wire=="PRIVMSG #a :CDCC 1 #1 test.bin");
        CHECK(!packs.incoming(request,"c",0,send,emit));
        CHECK(packs.incoming(request,"a",0,send,emit) && packs.requests.size()==1 && a.idle());
        CHECK(packs.incoming(request,"a",3200,send,emit) && packs.requests.size()==1);
        CHECK(packs.incoming(Message(":b!u@host PRIVMSG a :\001CDCC QUEUE\001"),"a",6500,send,emit));
        CHECK(wire=="NOTICE b :CDCC QUEUE 1/1 #1");
        packs.expire(600000);
        CHECK(packs.requests.empty());
        packs.answered=false;
        CHECK(packs.incoming(request,"a",0,send,emit));
        if(chat) {
            local("doffer #1");
            CHECK(packs.packs.empty() && packs.requests.empty());
        }
        if(!chat) {packs.local(historic?(turbo?"tresend b #1":"resend b #1"):turbo?"tsend b #1":"send b #1",a,0,loop,send,emit);CHECK(packs.requests.empty() && packs.offers==1);}
        else a.command("chat b",0,loop,send,emit);
        CHECK(b.receive(Message(":a!u@host "+wire),"b",0,emit));
        const auto initial=wire;
        if(historic) CHECK(wire.find(turbo?"DCC TRESEND test.bin":"DCC RESEND test.bin")!=wire.npos);
        else if(turbo) CHECK(wire.find("DCC TSEND test.bin")!=wire.npos);
        CHECK(logs.find("/dcc accept")==string::npos);
        if(historic) {
            b.command(turbo?"treget a":"reget a",1,loop,send,emit);
            CHECK(wire==initial);
        } else if(resume) {
            b.command("resume a",1,loop,send,emit);
            CHECK(wire.find("DCC RESUME test.bin")!=string::npos);
            CHECK(!a.control(Message(":c!u@host "+wire),"a",1,send,emit));
            CHECK(a.control(Message(":b!u@host "+wire),"a",1,send,emit));
            CHECK(wire.find("DCC ACCEPT test.bin")!=string::npos);
            CHECK(b.control(Message(":a!u@host "+wire),"b",1,send,emit));
        } else b.command(chat?"chat a":turbo?"tget a":"get a",1,loop,send,emit);
        for(int i=0;i<50;++i){ a.tick(2,emit); b.tick(2,emit); usleep(100); }
        CHECK(logs.find("/dcc accept b")!=string::npos && Files::dst.size()==(resume?1643u:0u));
        a.command("accept b",3,loop,send,emit);
        if(chat) a.command("msg b test message",4,loop,send,emit);
        for(int i=0;i<1000;++i){
            a.tick(5+i,emit); b.tick(5+i,emit);
            if(turbo ? Files::committed && a.idle() : logs.find(chat?"<a> test message":"SEND OK")!=string::npos) break;
            usleep(100);
        }
        if(chat) {
            CHECK(logs.find("<a> test message")!=string::npos);
            a.command("dcg b",1010,loop,send,emit);
            a.command("action b waves",1011,loop,send,emit);
            for(int i=0;i<200;++i) {a.tick(1012,emit);b.tick(1012,emit);usleep(100);}
            CHECK(logs.find("* a waves")!=string::npos);
            a.command("dcx b",1020,loop,send,emit);
        }
        else CHECK(Files::committed && Files::src==Files::dst && logs.find(turbo?"TSEND TCP OK":"SEND OK")!=string::npos);
        b.command("close",1100,loop,send,emit);
        CHECK(b.receive(Message(":a!u@host "+initial),"b",2000,emit));
        b.tick(93000,emit);
        CHECK(logs.find("TIMEOUT")!=string::npos);
    }
    {
        Party<Files> group;
        Files::dst="abc";Files::committed=false;
        string wire;
        auto send=[&](string line){wire=line;return true;};
        auto emit=[](Event){};
        CHECK(group.incoming(Message(":Bob PRIVMSG Ada :\001DCC SEND \"remote file.bin\" 2130706433 4242 33753\001"),"Ada",0,send,emit));
        group.command("rename Bob test.bin","Ada",0,0,send,emit);
        group.command("resume Bob","Ada",1,0,send,emit);
        CHECK(wire.find("DCC RESUME \"remote file.bin\" 4242 3")!=string::npos);
    }
    {
        Party<Files> group;
        Files::dst.clear();Files::committed=false;
        string wire,log;
        auto send=[&](string line){wire=line;return true;};
        auto emit=[&](Event e){log+=e.text+"\n";};
        auto command=[&](string line){group.command(line,"Ada",20,0x7f000001,send,emit);};
        command("send Bob test.bin");
        CHECK(group.incoming(Message(":Bob PRIVMSG Ada :"+Message(wire).body),"Ada",20,send,emit));
        CHECK(!group.file.idle() && !group.download.idle());
        command("close Bob");
        CHECK(!group.file.idle() && !group.download.idle());
        command("get Bob");
        for(unsigned i=0;i<30;++i) {group.tick(20,emit);usleep(100);}
        CHECK(Files::dst.empty());
        command("accept Bob send");
        command("status Bob");
        CHECK(log.find("LIVE SEND")!=string::npos && log.find("LIVE GET")!=string::npos);
        for(unsigned i=0;i<1500 && (!group.file.idle() || !group.download.idle());++i) {
            group.tick(25+i,emit);usleep(100);
        }
        CHECK(group.file.idle() && group.download.idle() && Files::committed && Files::dst==Files::src);
        CHECK(log.find("SEND OK")!=string::npos && log.find("GET OK")!=string::npos);
    }
    {
        Party<Files> group;
        Peer<Files> bob,carol,dan,eve;
        string d,eveLog;
        string wire,b,c;
        auto send=[&](string line){wire=line;return true;};
        auto emit=[](Event){};
        auto command=[&](string line){group.command(line,"Ada",20,0x7f000001,send,emit);};
        auto pump=[&](){
            for(int i=0;i<450;++i) {
                group.tick(20,emit);
                bob.tick(20,[&](Event e){b+=e.text;});
                carol.tick(20,[&](Event e){c+=e.text;});
                dan.tick(20,[&](Event e){d+=e.text;});
                eve.tick(20,[&](Event e){eveLog+=e.text;});
                usleep(100);
            }
        };
        command("chat Bob");
        CHECK(bob.receive(Message(":Ada PRIVMSG Bob :"+Message(wire).body),"Bob",20,emit));
        bob.command("chat Ada",20,0,send,emit);
        command("chat Carol");
        CHECK(carol.receive(Message(":Ada PRIVMSG Carol :"+Message(wire).body),"Carol",20,emit));
        carol.command("chat Ada",20,0,send,emit);
        pump();command("accept Bob");command("accept Carol");
        command("party Bob");command("csay hello");pump();
        CHECK(b.find("[Ada@Ada] hello")!=b.npos && c.find("hello")==c.npos);
        command("party Carol");command("csay both");pump();
        CHECK(b.find("[Ada@Ada] both")!=b.npos && c.find("[Ada@Ada] both")!=c.npos);
        bob.command("msg Ada private",20,0,send,emit);pump();
        CHECK(c.find("private")==c.npos);
        command("bridge on");CHECK(group.bridge);
        bob.command("msg Ada hello carol",20,0,send,emit);pump();
        CHECK(c.find("[Bob] hello carol")!=c.npos);
        carol.command("msg Ada hello bob",20,0,send,emit);pump();
        CHECK(b.find("[Carol] hello bob")!=b.npos);
        bob.command("msg Ada .who",20,0,send,emit);
        bob.command("msg Ada [Alice] loop",20,0,send,emit);pump();
        CHECK(c.find(".who")==c.npos && c.find("loop")==c.npos);
        CHECK(b.find("[party] Bob Carol")!=b.npos);
        command("cmsg Carol forCarol");pump();
        CHECK(c.find("forCarol")!=c.npos && b.find("forCarol")==b.npos);
        bob.command("msg Ada .act waves",20,0,send,emit);
        bob.command("msg Ada .cmsg Carol hiCarol",20,0,send,emit);
        bob.command("msg Ada .cmsg Dan forDan",20,0,send,emit);pump();
        CHECK(c.find("* Bob waves")!=c.npos && c.find("[PM Bob] hiCarol")!=c.npos && c.find("forDan")==c.npos);
        bob.command("msg Ada .quit",20,0,send,emit);pump();
        CHECK(!group.bridge && !group.chat[0].group);
        command("party Bob");command("bridge on");CHECK(group.bridge);
        command("chat Dan");
        CHECK(dan.receive(Message(":Ada PRIVMSG Dan :"+Message(wire).body),"Dan",20,emit));
        dan.command("chat Ada",20,0,send,emit);
        command("chat Eve");
        CHECK(eve.receive(Message(":Ada PRIVMSG Eve :"+Message(wire).body),"Eve",20,emit));
        eve.command("chat Ada",20,0,send,emit);
        pump();command("accept Dan");command("accept Eve");
        command("party Dan");CHECK(!group.bridge);
        command("party Eve");command("bridge on");CHECK(group.bridge);
        eve.command("msg Ada hiAll",20,0,send,emit);
        eve.command("msg Ada .cmsg Dan onlyDan",20,0,send,emit);
        eve.command("msg Ada .whom",20,0,send,emit);pump();
        CHECK(b.find("[Eve] hiAll")!=b.npos && c.find("[Eve] hiAll")!=c.npos && d.find("[Eve] hiAll")!=d.npos);
        CHECK(b.find("onlyDan")==b.npos && c.find("onlyDan")==c.npos && d.find("[PM Eve] onlyDan")!=d.npos);
        CHECK(eveLog.find("[party] Bob Carol Dan Eve")!=eveLog.npos);
        command("close Dan");CHECK(!group.bridge && group.chat[2].idle());
        command("party Carol off");CHECK(!group.bridge);
        command("ctoggle");CHECK(group.xlink);
        command("ctoggle");CHECK(!group.xlink);
        command("close");CHECK(group.chat[0].connected() && group.chat[1].connected());
        command("close Bob");CHECK(group.chat[0].idle() && !group.chat[0].group && group.chat[1].connected());
        command("clink Test");CHECK(wire=="PRIVMSG Test :\001XLINK\001");
    }
    puts("DCC loopback chat and binary SEND/GET PASS");
}
