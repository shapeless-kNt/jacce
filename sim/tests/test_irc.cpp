#include "Irc.h"
#include "IrcSed.h"
#include "IrcHooks.h"
#include "IrcPtr.h"
#include "RrcSplit.h"
#include "IrcDisplay.h"
#include "IrcChannel.h"
#include "IrcSettings.h"
#include "IrcRecall.h"
#include "IrcPresence.h"
#include "../../src/core/protocol/RrcProofs.h"
#include "../../src/core/protocol/RrcResources.h"
#include "../../src/core/transport/AirTimeHour.h"
#include <cstdio>
#include <cstdlib>
using namespace jacce::irc;
#define CHECK(c) do { if(!(c)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#c); std::abort(); } } while(0)
int main() {
    {
        Profile p;Roster r;string result;
        CHECK(p.local(r,"/ignore","*!*@test all ^public",1,result));
        CHECK(p.local(r,"/ignore","Ada msgs,ctcps,joins",2,result));
        CHECK(p.ignoreLookup(r,"igmask","*@test",3)=="*!*@test");
        CHECK(p.ignoreLookup(r,"rigmask","a!u@test",3)=="*!*@test");
        CHECK(p.ignoreLookup(r,"igtype","ada",3)=="MSGS CTCPS JOINS");
        CHECK(p.ignoreLookup(r,"rigtype","msgs ctcps",3)=="*!*@test Ada");
        CHECK(p.ignoreLookup(r,"rigtype","public",3).empty());
        CHECK(p.ignoreLookup(r,"rigtype","^public",3)=="*!*@test");
        Event msg;msg.sender="Ada";msg.kind="ctcp";CHECK(p.hidden(r,msg,4));
        msg.sender="a";msg.source="a!u@test";msg.kind="public";CHECK(!p.hidden(r,msg,4));
        msg.kind="notices";CHECK(p.hidden(r,msg,4));
    }
    {
        Profile::Listing list;Roster r;Event e;
        CHECK(list.request("","#a").empty());
        CHECK(list.request("*","#a")=="LIST #a");
        CHECK(list.request("-ircu -mi 3 -ma 20","")=="LIST >2,<21");
        CHECK(list.request("-public -topic -min 2 -wide -users #a*","")=="LIST");
        e.kind="322";
        for(auto row:{"me * 20 private","me #away 1 small","me #abc 3","me #b 8 other",
                      "me #a1 3 topic","me #a2 5 topic"}) {
            e.payload=row;CHECK(!list.visible(r,e));
        }
        e.kind="323";CHECK(list.visible(r,e) && e.text=="#a2(5) #a1(3) \n" && !list.active);
        CHECK(list.request("-min invalid","").empty());
        CHECK(list.request("-yes","")=="LIST");
    }
    {
        Roster r;string result;
        auto search=[&](string args) {
            CHECK(Recall::search(r,"first\nsecond\nthird\nfourth",args,result));
            return result;
        };
        CHECK(search("2 1")=="second\nthird");
        CHECK(search("-reverse 2")=="fourth\nthird");
        CHECK(search("-reverse -max 1 -literal \"*I?*\"")=="third");
        CHECK(search("1 9").empty() && search("0").empty());
        CHECK(!Recall::search(r,"text","-literal",result));
        CHECK(!Recall::search(r,"text","-max -2",result));
        CHECK(plainText("\033[31mred\033[0m\00304,00!")== "red!");
        Membership m;
        m.update(Message(":a{ JOIN :#a["),"A[");
        CHECK(m.rooms.size()==1);
        m.update(Message(":op KICK #a{ a{ :reason"),"A[","ascii");
        CHECK(m.rooms.size()==1);
        m.update(Message(":op KICK #a{ a{ :reason"),"A[");
        CHECK(m.rooms.empty());
        Session s;s.nick="A[";s.ready=true;
        auto feed=[&](string line){return s.receive(Message(line),[](string){return true;},[](Event){});};
        CHECK(feed(":s 005 A[ CASEMAPPING=ascii CHANTYPES=$ STATUSMSG=@ :supported"));
        CHECK(feed(":a{ NICK :Bob") && s.nick=="A[");
        CHECK(feed(":s 005 A[ -CASEMAPPING -CHANTYPES -STATUSMSG :supported"));
        CHECK(s.channelTypes=="#&!+" && s.statusPrefixes.empty());
        CHECK(feed(":a{ NICK :Bob") && s.nick=="Bob");
    }
    {
        Profile p;Roster r;string result;
        auto query=[&](string op,string args="",string dest="#aq") {
            std::vector<string> lines;
            CHECK(p.queries(r,op,args,dest,"fox",lines));
            string all;
            for(auto& line:lines) all+=(all.empty()?"":"|")+line;
            return all;
        };
        CHECK(query("/whois")=="WHOIS fox" && query("/wi","","Ada")=="WHOIS Ada");
        CHECK(query("/whois","srv Bob")=="WHOIS srv Bob");
        CHECK(query("/wii","Ada Bob")=="WHOIS Ada Ada|WHOIS Bob Bob");
        CHECK(query("/wii","","Bob")=="WHOIS Bob Bob");
        CHECK(query("/ww","","Ada")=="WHOWAS fox 4");
        CHECK(query("/whowas","Bob 2 srv")=="WHOWAS Bob 2 srv");
        CHECK(p.routing(r,"/set","num_of_whowas 8","fox",result));
        CHECK(query("/whowas","Bob")=="WHOWAS Bob 8");
        CHECK(query("/ison")=="ISON fox");
        CHECK(query("/host","-direct A B C D E F")=="USERHOST A B C D E|USERHOST F");
        CHECK(query("/usrip","A")=="USRIP A" && query("/userip")=="USERIP fox");
        CHECK(query("/userhost","A B C D E F -cmd {echo secret}").empty());
        CHECK(query("/wi","Bob\r\nQUIT").empty());
        Settings saved;
        CHECK(saved.parse(Settings::pack("srv",p,r,{},false),"srv") && saved.profile.numWhowas==8);
        CHECK(!Settings().parse("BX1 srv\nW -1\n","srv"));
    }
    {
        Roster r;ChannelTools c;Jobs jobs;string out,ignore;std::vector<string> sent;
        auto send=[&](const string& line){sent.push_back(line);return true;};
        auto local=[&](string op,string args){
            out.clear();return c.local(op,args,"#a","me",r,jobs,10000,send,out,ignore);
        };
        r.update(Message(":srv 005 me MODES=2 :supported"),"me",0);
        r.update(Message(":srv 353 me = #a :@me Ada Bob Carol"),"me",0);
        r.update(Message(":srv 353 me = #b :@Bob"),"me",0);
        CHECK(r.query("/spam","#a #b","#a",0,out) && out=="Bob #b");
        CHECK(local("/mvoice","") && jobs.rows.size()==2);
        CHECK(jobs.run(10000,send) && sent.back()=="MODE #a +vv Ada Bob");
        CHECK(jobs.run(10700,send) && sent.back()=="MODE #a +v Carol");
        CHECK(local("/addidle","#a 5") && out.find("Ada")!=string::npos);
        CHECK(local("/unidle","#a") && c.idle.empty());
        CHECK(local("/addlamenick","Bob me *") && c.denied.size()==1);
        CHECK(local("/unlamenick","bob") && c.denied.empty());
        r.update(Message(":Ada!u@example PRIVMSG #a :hello"),"me",8000);
        auto before=sent.size();
        CHECK(local("/mult","Ada,Bob test") && sent.size()==before && c.review.masks.size()==1);
        r.update(Message(":Ada!u@example CHGHOST u other"),"me",9000);
        CHECK(local("/review","1") && sent.size()==before);
        CHECK(local("/fk","*!u@other test") && local("/review","1") && sent.back()=="KICK #a Ada :test");
        CHECK(local("/review","1") && sent.size()==before+1);
        CHECK(local("/tban",""));
        r.update(Message(":srv 367 me #a *!*@bad Oper 42"),"me",0);
        r.update(Message(":srv 368 me #a :end"),"me",0);
        CHECK(local("/mub","") && jobs.rows.size()==1 && jobs.rows[0].wire=="MODE #a -b *!*@bad");
        Script::Macros aliases={{"inner","{bless; call; echo $x $0; return; echo no}"},{"cycle","{cycle}"}};
        Script s({},"","#a","me");s.macros=&aliases;
        CHECK(s.block("local x OK; usleep 2500; inner Bob; echo end"));
        CHECK(s.actions.size()==3 && s.actions[1].text=="OK Bob" && s.actions[1].ms==3);
        CHECK(!s.block("cycle"));
        Hooks h;string log;
        CHECK(h.configure("msg \"Ada *\" {echo $1-}",out));
        CHECK(h.fire("msg","Ada hello","#a",r,{},"me",[&](string x){log=x;}) && log=="hello");
        Profile p;
        CHECK(p.redirect("Bob","whois Ada","#a",r,"me",100)=="whois Ada");
        Event e;e.text="*** 311 me Ada user host * Alice";e.kind="311";
        CHECK(p.redirected(e,r,110)=="PRIVMSG Bob :311 Ada user host * Alice");
        e.past=true;CHECK(p.redirected(e,r,112).empty());
        e.past=false;CHECK(p.redirected(e,r,17000).empty());
        CHECK(p.redirect("Bob","who *","#a",r,"me",17000).empty());
        CHECK(p.redirect("Bob","topic","#a",r,"me",17000)=="topic #a");
        e.kind="332";e.payload="me #b secret";CHECK(p.redirected(e,r,17001).empty());
        e.payload="me #a public";CHECK(p.redirected(e,r,17002)=="PRIVMSG Bob :332 #a public");
        CHECK(p.redirected(e,r,17003).empty());
        CHECK(p.redirect("Bob","who #a","#a",r,"me",18000)=="who #a");
        e.kind="352";e.payload="me #a u h s nick H 0 name";
        CHECK(p.redirected(e,r,18001)=="PRIVMSG Bob :352 #a u h s nick H 0 name");
        e.kind="315";CHECK(p.redirected(e,r,18002).empty() && p.redirectTo.empty());
    }
    {
        handheld::rrc::TextOffers offers;
        uint8_t key[16]={2},digest[32]={3};
        uint8_t body[49]={0xa4,0,0x41,1,1,0x64,'m','o','t','d',2,0x18,40,3,0x58,32,3};
        for(size_t n=0;n<48;++n) CHECK(!offers.add(body,n,key,42,3659));
        CHECK(!offers.add(body,49,key,42,3659));
        CHECK(!offers.add(body,48,key,42,30));
        CHECK(offers.add(body,48,key,42,3659));
        CHECK(!offers.find(41,43) && !offers.find(40,41) && offers.find(40,43,digest));
        digest[0]++;
        CHECK(!offers.find(40,43,digest) && offers.find(40,60042) && !offers.find(40,60043));
        // Originals accept announced blobs but never display their bytes.
        body[6]='x';CHECK(offers.add(body,48,key,42,3659));
        CHECK(offers.find(40,43) && !offers.find(40,43)->show);
        body[6]='m';body[10]=0;CHECK(!offers.add(body,48,key,42,3659));
    }
    {
        Script walk({},"","","");
        CHECK(walk.block("assign a.one 1;assign a.two 2;foreach a key {echo $key}"));
        CHECK(walk.actions.size()==2 && walk.actions.front().text=="one" && walk.actions.back().text=="two");
    }
    {
        Display d;Display::Window w;string out;
        CHECK(d.configure("/wset","joins off",w,out));
        Event e{"#aq","msg","Ada"};e.kind="join";CHECK(!d.visible(e,w));
        e.kind="public";e.payload="plain text";
        CHECK(d.configure("/fset","public [$1] $0 $2-",w,out));
        CHECK(d.format(e,{},"me")=="[#aq] Ada plain text");
        CHECK(d.configure("/bind","Q /query Ada",w,out));
        CHECK(*Display::find(d.keys,Display::keyName('#'))=="/query Ada");
    }
    {
        Config c;c.host="example.org";c.nick="n";c.external=true;CHECK(!c.valid());
        c.tls=true;CHECK(c.capabilities() && c.valid());
        Session s;s.external=true;s.extensions=false;s.auth="+";
        string sent;
        auto feed=[&](string line){return s.receive(Message(line),[&](string x){sent=x;return true;},[](Event){});};
        CHECK(feed(":serv CAP * LS :server-time batch sasl=EXTERNAL,PLAIN") && sent=="CAP REQ :sasl");
        CHECK(feed(":serv CAP * ACK :sasl") && sent=="AUTHENTICATE EXTERNAL");
        CHECK(feed("AUTHENTICATE +") && sent=="AUTHENTICATE +");
        CHECK(feed(":serv 903 n :ok") && sent=="CAP END");
        CHECK(feed(":serv 001 n :welcome") && s.ready);
        Session reject;reject.external=true;reject.auth="+";
        CHECK(!reject.receive(Message(":serv CAP * LS :sasl=PLAIN"),[](string){return true;},[](Event){}));
    }
    {
        Profile p;Roster r;string report;
        CHECK(p.local(r,"/fprot","on",0,report));
        Event e{"#x","hi","Ada"};e.kind="public";e.source="Ada!a@host";
        for(unsigned n=0;n<6;++n) CHECK(!p.excessive(r,e,n));
        CHECK(p.excessive(r,e,100));
        CHECK(!p.excessive(r,e,5000));
        CHECK(p.local(r,"/addnoflood","Ada",5100,report));
        for(unsigned n=0;n<9;++n) CHECK(!p.excessive(r,e,5200+n));
        CHECK(command("/request Joe VERSION","")=="PRIVMSG Joe :\001VERSION\001");
        CHECK(command("/rmap","")=="map");
        r.update(Message(":Ada!a@host JOIN #x"),"me",1);
        r.update(Message(":Bob!b@host JOIN #x"),"me",1);
        report.clear();CHECK(r.query("/clones","","#x",10,report) && report.find("Ada Bob")!=string::npos);
    }
    {
        Settings s; Profile p; Roster r;
        p.rooms={"#a","#b"};p.archive="secret";p.rules={{"Ada","msgs",0,0}};
        Settings::Aliases a={{"greet","/echo hi"}};
        auto file=Settings::pack("Example.Net",p,r,a,false);
        CHECK(file.find("secret")==string::npos && file.find("greet")==string::npos);
        CHECK(!Settings{}.parse(file,"other.net"));
        CHECK(!Settings{}.parse(file+"J #bad pass\n","example.net"));
        CHECK(s.parse(Settings::pack("Example.Net",p,r,a,true),"example.net"));
        CHECK(s.aliases==a && s.profile.rooms==p.rooms && s.profile.rules.size()==1);
        Display display;Hooks hooks;string out;
        display.keys.push_back({"q","/echo private"});
        display.formats.push_back({"public","<$0> $2-"});
        display.showModes=false;p.response=false;p.matchType=3;
        CHECK(hooks.configure("^msg \"Ada *\" {echo $1-}",out));
        auto normal=Settings::pack("server",p,r,a,false,nullptr,&display,&hooks);
        CHECK(normal.find("private")==string::npos && normal.find("H ^msg")==string::npos);
        Settings saved;
        CHECK(saved.parse(Settings::pack("server",p,r,a,true,nullptr,&display,&hooks),"server"));
        CHECK(saved.extended && saved.keys.size()==1 && saved.keys[0].value=="/echo private");
        CHECK(!saved.showModes && saved.showServer && !saved.profile.response && saved.profile.matchType==3);
        CHECK(saved.formats.size()==1 && saved.formats[0].value=="<$0> $2-");
        CHECK(saved.hooks.rows.size()==1 && saved.hooks.rows[0].quiet && saved.hooks.rows[0].pattern=="Ada *");
        CHECK(!Settings{}.parse("BX1 server\nV 32\n","server"));
        CHECK(!Settings{}.parse("BX1 server\nK q /echo hi\n","server"));
        CHECK(!Settings{}.parse("BX1 server\nX 1\nH msg xxx {\n","server"));
    }
    {
        ChannelTools channel;
        Roster r;Jobs jobs;
        r.update(Message(":srv 353 me = #a :@me @Ada!u@host Bob!b@other"),"me",1);
        std::vector<string> lines;
        string out,ignore;
        auto send=[&](string l){lines.push_back(l);return true;};
        auto local=[&](string op,string args){return channel.local(op,args,"#a","me",r,jobs,50,send,out,ignore);};
        CHECK(local("/tbk","Ada 30 reason"));
        CHECK(lines.size()==2 && lines[0]=="MODE #a -o+b Ada *!u@host" && lines[1]=="KICK #a Ada :reason");
        CHECK(jobs.run(30049,send) && lines.size()==2);
        CHECK(jobs.run(30050,send) && lines.back()=="MODE #a -b *!u@host");
        CHECK(local("/modelock","#a +nt"));
        Event e{"#a","","Ada"};e.kind="mode";e.update=":Ada MODE #a -n";
        channel.watch(e,"me",r,7000,send);
        CHECK(lines.size()==5 && lines.back()=="MODE #a +nt");
        CHECK(local("/tban",""));
        r.update(Message(":srv 367 me #a *!u@host op 42"),"me",1);
        r.update(Message(":srv 367 me #b *!bad@host op 43"),"me",1);
        r.update(Message(":srv 368 me #a :end"),"me",1);
        CHECK(r.lists[0].masks.size()==1 && local("/tban","1") && lines.back()=="MODE #a -b *!u@host");
        CHECK(local("/addword","#a forbidden"));
        e.sender="Bob";e.kind="public";e.payload="Forbidden";e.past=true;
        channel.watch(e,"me",r,8000,send);CHECK(lines.size()==7);
        e.past=false;channel.watch(e,"me",r,9000,send);CHECK(lines.back()=="KICK #a Bob :wordlist");
    }
    {
        CHECK(plainText("\00304,01Hello\017 \002world\002\003, ok")=="Hello world, ok");
        Hooks h;
        Roster r;Variables v;
        string out,shown;
        Event e{"#aq","hello","Bob"};
        e.kind="public";e.payload="hello; quit";
        auto show=[&](string line){shown+=line;};
        CHECK(h.configure("public \"* #aq *hello*\" {echo $0 $2-}",out));
        CHECK(h.run(e,r,v,"me",show) && shown=="Bob hello; quit");
        CHECK(h.configure("-public \"* #aq *hello*\"",out));
        CHECK(h.configure("^public * {msg Ada $2-}",out));
        CHECK(h.run(e,r,v,"me",show));
        CHECK(h.configure("^public * {}",out));
        CHECK(!h.run(e,r,v,"me",show));
        e.past=true; CHECK(h.run(e,r,v,"me",show));
    }
    {
        Recall r;
        string out,wire;
        r.outgoing("PRIVMSG NickServ :IDENTIFY secret");
        CHECK(r.rows.empty());
        r.outgoing("PRIVMSG Ada :hi there");
        CHECK(r.command("/relsm","Bob","#a",out,wire) && wire=="PRIVMSG Bob :hi there");
        wire.clear();
        r.save("m","Eve","/quit");
        CHECK(r.command("/relm","","#a",out,wire) && wire.empty() && out=="/quit");
        CHECK(r.command("/relmt","#a","#b",out,wire) && wire=="TOPIC #a :/quit");
        CHECK(r.command("/wilm","","",out,wire) && wire=="WHOIS Eve Eve");
    }
    {
        Script s({},"","#x","me");
        CHECK(s.block("for (local i 0,$i < 4,@ i++) {if ($i == 1) {continue}; echo $i}"));
        CHECK(s.actions.size()==3 && s.actions[1].text=="2");
        CHECK(s.block("do {@ i--} while ($i > 2); until ($i == 1) {@ i--}; switch ($i) {(1) {echo yes} (*) {echo no}}"));
        CHECK(s.actions.back().text=="yes");
        Script q({},"","","");
        CHECK(!q.block("while (1) {}"));
        Script t({},"","","");
        CHECK(t.block("assign a bb; unshift a aa; push a cc; pop a; shift a; echo $a; repeat 3 echo hi"));
        CHECK(t.actions.size()==4 && t.actions[0].text=="bb");
    }
    {
        Roster r;
        Profile p;
        string out;
        CHECK(p.local(r,"/ajoin","#one,#two #one",0,out) && p.join("#one")=="JOIN #two");
        CHECK(p.local(r,"/unajoin","#one",0,out) && p.join("")=="JOIN #two");
        Event e{"Ada","hi","Ada"};e.source="Ada!u@host";e.kind="msgs";
        CHECK(p.local(r,"/tignore","*!*@HOST 30 msgs",UINT32_MAX-100,out));
        CHECK(p.hidden(r,e,100));
        e.kind="public";CHECK(!p.hidden(r,e,100));
        e.kind="msgs";CHECK(!p.hidden(r,e,30001));
        r.update(Message(":Ada!u@host JOIN #one"),"me",1);
        CHECK(p.local(r,"/igh","Ada",0,out) && p.hidden(r,e,2));
        CHECK(p.local(r,"/unigh","Ada",3,out) && !p.hidden(r,e,4));
        p.away=true;p.log(e);CHECK(p.archive=="hi\n");
        e.kind="305";p.log(e);CHECK(!p.away);
    }
    {
        Presence p;
        string wire,log;
        auto send=[&](string l){wire=l;return true;};
        auto emit=[&](Event e){log+=e.text;};
        auto read=[&](string l,uint32_t t){return p.incoming(Message(l),"me",t,send,emit);};
        CHECK(p.local("notify Ada Bob","me",10,send,emit));
        CHECK(p.tick("me",15,send) && wire=="ISON Ada Bob");
        CHECK(read(":server 303 me :Ada",20));
        CHECK(log=="*** NOTIFY Ada +*** NOTIFY Bob -");
        CHECK(p.local("wait names #a","me",21,send,emit) && wire=="PING bxw-21");
        CHECK(!read(":srv PONG srv :other",23) && wire=="PING bxw-21");
        CHECK(read(":srv PONG srv :bxw-21",30) && wire=="names #a");
        p.reset(40);
        read(":server 005 me MONITOR=25 :support",50);
        CHECK(p.tick("me",60,send) && wire=="MONITOR + Ada,Bob");
        read(":server 730 me :Bob!u@host",70);
        CHECK(p.watched[1].state==1);
        CHECK(p.local("notify -Ada","me",100,send,emit) && wire=="MONITOR - Ada");
        CHECK(p.local("ping Bob","me",101,send,emit) && wire=="PRIVMSG Bob :\001PING 101\001");
        CHECK(read(":Bob NOTICE me :\001PING 101\001",121));
        CHECK(log.find("20 ms")!=string::npos);
        wire.clear();
        read(":Bob PRIVMSG me :\001VERSION\001",150);
        CHECK(wire.empty());
        CHECK(p.local("ctcp on","me",160,send,emit));
        read("@batch=old :Bob PRIVMSG me :\001VERSION\001",200);
        read(":Bob PRIVMSG #room :\001VERSION\001",240);
        CHECK(wire.empty());
        read(":Bob PRIVMSG me :\001PING 123\001",300);
        CHECK(wire=="NOTICE Bob :\001PING 123\001");
        wire.clear();
        read(":Bob PRIVMSG me :\001VERSION\001",301);
        CHECK(wire.empty());
        read(":Bob PRIVMSG me :\001CLIENTINFO ping\001",3300);
        CHECK(wire=="NOTICE Bob :\001CLIENTINFO PING returns the arguments it receives\001");
        read(":Bob PRIVMSG me :\001CLIENTINFO xyz\001",6300);
        CHECK(wire=="NOTICE Bob :\001ERRMSG CLIENTINFO: xyz is not a valid function\001");
        read(":Bob PRIVMSG me :\001ECHO "+string(61,'x')+"\001",9300);
        CHECK(wire=="NOTICE Bob :\001ECHO "+string(60,'x')+"\001");
        read(":Bob PRIVMSG me :\001ERRMSG hello\001",12300);
        CHECK(wire=="NOTICE Bob :\001ERRMSG hello\001");
        read(":Bob PRIVMSG me :\001TIME\001",15300);
        CHECK(wire.find("NOTICE Bob :\001TIME ")==0 && wire.find('\n')==wire.npos);
        read(":srv 005 me -MONITOR :removed",15400);
        CHECK(!p.monitor && !p.subscribed);
    }
    {
        Roster r;
        Session s;
        auto feed=[&](string line) {
            CHECK(s.receive(Message(line),[](string){return true;},[&](Event e) {
                if(!e.update.empty()) r.update(Message(e.update),"me",1000);
            }));
        };
        auto query=[&](string cmd,string args="") {
            string out; CHECK(r.query(cmd,args,"#a",2200,out)); return out;
        };
        feed(":srv 001 me :Hello");
        feed(":srv 005 me PREFIX=(qaohv)~&@%+ CHANMODES=beI,k,l,imnpst CASEMAPPING=rfc1459 :support");
        CHECK(r.eq("[a]^","{A}~"));
        feed(":srv 353 me = #a :~Root @Me +Ada!a@foo.org Bob");
        feed(":srv 366 me #a :end");
        CHECK(query("/scano").find("[2]")!=string::npos);
        CHECK(query("/scanv").find("+Ada")!=string::npos);
        feed(":srv MODE #a +kl-o+ov key 42 Me Ada Bob");
        CHECK(query("/scano").find("@Me")==string::npos);
        CHECK(query("/scanv").find("+Bob")!=string::npos);
        feed(":srv 352 me #a a foo.org irc Ada G*@ :0 Ada");
        CHECK(query("/scani").find("Ada")!=string::npos);
        feed("@account=test :Ada!a@foo.org PRIVMSG #a :hello");
        CHECK(query("/nwhois","Ada").find("[test]")!=string::npos);
        feed(":Ada!a@foo.org CHGHOST u other.org");
        feed(":Ada!u@other.org NICK :Eve");
        query("/adduser","*!u@*.org #a");
        CHECK(query("/scanf").find("Eve")!=string::npos);
        feed(":Bob!x@a JOIN #b");
        feed(":srv KICK #a Bob :bye");
        CHECK(r.get("#b","bob",0,false) && !r.get("#a","bob",0,false));
        CHECK(query("/wholeft").find("Bob")!=string::npos);
        feed(":Eve!u@other.org QUIT :bye");
        CHECK(query("/nwhowas","Eve").find("other.org")!=string::npos);
        feed("@batch=x :Ada!u@other.org PRIVMSG #a :history");
        CHECK(!r.get("#a","Ada",0,false));
        feed(":srv 353 me = #a :Me");
        feed(":srv 366 me #a :end");
        CHECK(query("/chanst").find("[1]")!=string::npos);
        feed(":me!a@host PART #a");
        CHECK(r.people.size()==1);
        r.expire(701000); CHECK(r.departed.empty());
        CHECK(command("/wii Ada","")=="WHOIS Ada Ada");
        CHECK(command("/mode","#a")=="MODE #a");
        CHECK(command("/banstat","#a")=="MODE #a +b");
        CHECK(command("/squery help text here","")=="squery help :text here");
        CHECK(command("/jnw #x -hide","")=="join #x");
        CHECK(command("/raw /dcc send Bob x","").empty());
    }
    {
        Script s({},"Leo; quit","#a","Ada");
        CHECK(s.block("local x $*; if ($C == #a) {echo $x} else {echo no}; unless (0) {assign ok yes}"));
        CHECK(s.actions.size()==1 && s.actions[0].text=="Leo; quit");
        CHECK(s.block("fe (Bob Eva) x {msg $x $ok}; repeat 2 {echo $N}; fec (aè) x {echo $x}"));
        CHECK(s.actions.size()==7 && s.actions[1].text=="PRIVMSG Bob :yes" && s.actions[6].text=="è");
        CHECK(s.block("if ($C != #a) {echo fail} {echo $x}") && s.actions.back().text=="Leo; quit");
        CHECK(!s.block("repeat 999 {echo x}"));
        CHECK(!s.block("if (1) {echo x"));
        CHECK(!s.block("raw PASS secret"));
        CHECK(!s.block("repeat 9 {echo x}"));
    }
    namespace proof=handheld::rrc::proofs;
    CHECK(proof::negotiated(proof::greeting,sizeof proof::greeting));
    for(size_t n=0;n<sizeof proof::greeting;++n) CHECK(!proof::negotiated(proof::greeting,n));
    const uint8_t legacy[]={0xa1,2,0xa1,1,0xf5};
    const uint8_t disabled[]={0xa1,2,0xa1,0x18,65,0xf4};
    const uint8_t duplicate[]={0xa1,2,0xa2,0x18,65,0xf5,0x18,65,0xf5};
    const uint8_t forged[]={0xa1,0,0x43,0x18,65,0xf5};
    CHECK(!proof::negotiated(legacy,sizeof legacy));
    CHECK(!proof::negotiated(disabled,sizeof disabled));
    CHECK(!proof::negotiated(duplicate,sizeof duplicate));
    CHECK(!proof::negotiated(forged,sizeof forged));
    CHECK(proof::timeout(0.1)==4000 && proof::timeout(2)==12000 && proof::timeout(8)==25000);
    proof::Pending pending;
    uint8_t packet[32]={9};
    CHECK(!pending.retry() && !pending.matches(packet));
    pending.hashes[0][0]=9; pending.sent[0]=true;
    CHECK(pending.matches(packet) && pending.retry() && !pending.retry());
    pending.hashes[1][0]=10; pending.sent[1]=true;
    CHECK(pending.matches(packet));
    packet[0]=10; CHECK(pending.matches(packet));
    packet[0]=11; CHECK(!pending.matches(packet));
    jacce::airtime::AirTimeHour hour;
    CHECK(hour.update(1,500)==500);
    CHECK(hour.update(59999,600)==600);
    CHECK(hour.update(61000,1000)==1000);
    CHECK(hour.update(3600000,1000)==400);
    CHECK(hour.update(3660000,1200)==200);
    CHECK(hour.update(9000000,1200)==0);
    Jobs jobs;
    string listing, wire;
    auto transmit=[&](const string& s){wire=s;return true;};
    CHECK(jobs.parse(false,"-refnum check -repeat 2 2 /who","#abc",0xffffff00,listing));
    CHECK(jobs.run(100,transmit) && wire.empty());
    CHECK(jobs.run(1800,transmit) && wire=="who #abc" && jobs.rows.size()==1);
    CHECK(jobs.parse(false,"-delete check","",0,listing) && jobs.rows.empty());
    CHECK(jobs.parse(true,"test {say hello}","#xyz",0,listing));
    CHECK(jobs.parse(true,"-do test","#abc",0,listing));
    CHECK(jobs.run(1,transmit) && wire=="PRIVMSG #xyz :hello" && jobs.rows.empty());
    CHECK(!jobs.parse(false,"1 /nickserv IDENTIFY secret","",0,listing));
    CHECK(!jobs.parse(false,"1 /timer 1 who","",0,listing));
    CHECK(!jobs.parse(false,"0 /who","#x",0,listing));
    CHECK(jobs.parse(false,"/ref tick -rep * .125 {echo local}","#x",0xfffffff0,listing,42));
    unsigned ticks=0;
    auto echo=[&](const string& text,unsigned window){CHECK(text=="local" && window==42);++ticks;};
    CHECK(jobs.run(108,transmit,echo) && !ticks);
    CHECK(jobs.run(109,transmit,echo) && ticks==1);
    CHECK(jobs.parse(false,"-update -ref tick -repeat 2 0.5","#x",110,listing));
    CHECK(!jobs.parse(false,"-update -ref tick 1.2.3 echo broken","#x",111,listing));
    CHECK(jobs.run(610,transmit,echo) && ticks==2);
    CHECK(jobs.run(1110,transmit,echo) && ticks==3 && jobs.rows.empty());
    CHECK(!jobs.parse(false,"-update -ref missing 1 echo no","#x",0,listing));
    CHECK(!jobs.parse(false,"-repeat * 1 /who","#x",0,listing));
    CHECK(jobs.parse(false,"-ref a 1.25 /who","#x",0,listing));
    CHECK(jobs.parse(false,"-delete all","#x",0,listing) && jobs.rows.empty());
    CHECK(jobs.parse(false,"-repeat * .1 echo local","#x",0,listing,42));
    CHECK(jobs.parse(false,".1 /who","#other",0,listing));
    CHECK(jobs.run(100,transmit,echo) && jobs.run(200,transmit,echo) && wire=="who #other");
    CHECK(jobs.parse(false,"-delete all","#x",0,listing) && jobs.rows.empty());
    Variables vars;
    CHECK(vars.set("greet","ciao"));
    CHECK(vars.expand("$0-2 $4- $~ $#* $@0","a b c d e f","","")=="a b c e f f 6 1");
    CHECK(vars.expand("$10","0 1 2 3 4 5 6 7 8 9 ten","","")=="ten");
    CHECK(vars.expand("$toupper($word(1 $*))","a hi x","","")=="HI");
    CHECK(vars.expand("$leftw(2 a b c) $mid(1 2 ABCD) $after(@ x@y)","","","")=="a b BC y");
    CHECK(vars.expand("$before(-1 . a.b.c) $findw(two one two) $sort(z a b)","","","")=="a.b 1 a b z");
    CHECK(vars.expand("$tolower($toupper($*))","$N; quit","","ME")=="$n; quit");
    CHECK(vars.expand("$jot(5 -1 -2)","","","")=="5 3 1 -1");
    CHECK(vars.expand("$jot(1 5 0)","","","").empty());
    CHECK(vars.expand("$jot(0 999999)","","","").empty());
    CHECK(vars.expand("$pad(4 ab)|$pad(-4 ab)|$center(6 ab)","","","")=="  ab|ab  |  ab");
    CHECK(vars.expand("$reverse(aé!) $strstr(Hi abHic)","","","")=="!éa Hic");
    CHECK(vars.expand("$insertw(1 y x z)","","","")=="x y z");
    CHECK(vars.expand("$common(A b c/b a a) $diff(A b c/b D)","","","")=="A A b A c D");
    CHECK(vars.expand("$toupper(unbalanced","","","").empty());
    Roster funcs;funcs.bind(vars);funcs.update(Message(":srv 353 me = #a :@Ada Bob +Carol"),"me",0);
    funcs.friends={"ada #a","carol #b"};funcs.blocked={"*!x@* #a"};
    CHECK(vars.expand("$isban(#a Bob!x@y) $isuser(#a ADA) $isuser(#b Ada)","","#a","me")=="1 1 0");
    string filtered;
    CHECK(funcs.query("/userlist","#a","#a",1,filtered) && filtered=="ada #a");
    CHECK(vars.expand("$ischanop(Ada $C) $numonchannel($C) $chops($C) $ischanvoice(Carol)","","#a","me")=="1 3 Ada 1");
    {
        Script s(vars,"0 || 1","#a","me");
        bool yes=false;
        CHECK(s.test("1 || 0 && 0",yes) && yes);
        CHECK(s.test("(1 || 0) && 0",yes) && !yes);
        CHECK(s.test("!($N == x || $numonchannel($C) < 3) && $ischanop(Ada)",yes) && yes);
        CHECK(s.test("$* == 0",yes) && !yes);
        CHECK(s.test("0 && bad < 3",yes) && !yes);
        CHECK(!s.test("1 && (0",yes) && !s.test("1 ||",yes));
        CHECK(!s.block("msg Ada $repeat(999999 abc)"));
        CHECK(s.actions.empty());
    }
    CHECK(vars.expand("$notw(1 a b c) $chngw(2 d a b c) $indextoword(4 a   beta)","","","")=="a c a b d 2");
    CHECK(vars.expand("$rmatch(Alice * A* Al?ce Alice)","","","")=="4");
    CHECK(vars.set("letters","alpha beta abracadabra") && vars.set("numbers","1 2 3"));
    CHECK(vars.expand("$copattern(a* letters numbers)","","","")=="1 3");
    CHECK(vars.set("letters","A* B* *e"));
    CHECK(vars.expand("$corpattern(Alice letters numbers)","","","")=="1 3");
    CHECK(vars.expand("$beforew(b a b c)|$tow(b a b c)|$afterw(b a b c)|$fromw(b a b c)","","","")=="a|a b|c|b c");
    CHECK(vars.expand("$split(,; x,y;z) $chop(2 hello) $remw(a a b a)","","","")=="x y z hel b a");
    CHECK(vars.expand("$rpattern(Ada B* A* *)|$rfilter(Ada B* A* *)","","","")=="A* *|B*");
    CHECK(vars.expand("$onchannel(Bob #a) $onchannel(Dan #a) $channelnicks(#a) $nochops(#a)","","#a","me")=="1 0 Ada,Bob,Carol Bob Carol");
    {
        Script a(vars,"","#a","me");
        auto eval=[&](string line){CHECK(a.expand(line));return line;};
        CHECK(eval("$push(q one two)|$unshift(q zero)|$q")=="one two|zero one two|zero one two");
        CHECK(eval("$shift(q)|$pop(q)|$q")=="zero|two|one");
        CHECK(eval("$splice(q 0 1 a b c)|$q")=="one|a b c");
        CHECK(eval("$splice(q -1 2 x)|$q")=="a|x b c");
        CHECK(eval("$sar(gi/a/b/Aa)|$sar(gr/b/B/q)|$q")=="bb|x B c|x B c");
        CHECK(eval("$msar(gi/a/b/b/c/Aa)")=="cc");
        CHECK(eval("$tr(/abc/xy/abczz)|$tr(/ae//aer)")=="xyyzz|r");
        CHECK(eval("$rword(single)|$rand(1)")=="single|0");
        CHECK(eval("$stripmirc(\00304,01red\003!)|$stripansicodes(\033[31mred\033[0m)")=="red!|red");
        CHECK(eval("$absstrlen(\002hi\002)|$printlen(\00305hi)")=="2|2");
        CHECK(a.locals.set("q","local name"));
        CHECK(eval("$pop(q)|$q")=="name|local");
        a.locals.values.clear();
        CHECK(eval("$q")=="x B c");
        string invalid="$sar(g//b/xx)";
        CHECK(!a.expand(invalid));
        CHECK(eval("$setitem(z 0 zoo) $setitem(Z 1 aba) $setitem(z 2 abc) $setitem(z 1 ab)")=="1 2 2 0");
        CHECK(eval("$numarrays() $numitems(Z) $getarrays(z*) $listarray(z)")=="1 3 Z zoo ab abc");
        CHECK(eval("$igetitem(z 0) $getitem(z 0) $indextoitem(z 0) $itemtoindex(z 0)")=="ab zoo 1 2");
        CHECK(eval("$finditem(z ab) $ifinditem(z ab) $ifindfirst(z ab) $finditem(z AB)")=="1 0 0 -2");
        CHECK(eval("$getmatches(z a*)|$igetmatches(z a*)|$matchitem(z z*)|$gettmatch(z a*)")=="1 2|0 1|0|ab");
        CHECK(eval("$setitem(z 3 ab*) $setitem(z 4 a*) $rmatchitem(z abc) $getrmatches(z abc) $igetrmatches(z abc)")=="2 2 2 2 3 4 3 2 0");
        Script separate(a.globals,"","#a","me");string mutate="$delarray(z)";
        CHECK(separate.expand(mutate) && mutate=="0" && eval("$numitems(z)")=="5");
        CHECK(eval("$delitem(z 0) $getitem(z 0) $setitem(z 8 no) $delarray(z) $numarrays()")=="0 ab -2 0 0");
        Roster r;Variables v;r.bind(v);
        r.update(Message(":srv 005 me WHOX PREFIX=(ohv)@%+ :supported"),"me",0);
        r.update(Message(":srv 354 me 427 #b user host server Ada G*% alice :Alice Example"),"me",1);
        r.update(Message(":srv 324 me #b +ntk hidden"),"me",1);
        r.update(Message(":srv 332 me #b :sample topic"),"me",1);
        CHECK(v.expand("$chanmode(#b) $topic(#b)","","","")=="+ntk sample topic");
        r.update(Message(":Ada MODE #b -k+i hidden"),"me",1);
        CHECK(v.expand("$chanmode()","","#b","")=="+nti");
        r.update(Message(":srv 331 me #b :no topic"),"me",1);
        CHECK(v.expand("$topic(#b)","","","").empty());
        CHECK(r.whox && v.expand("$account(Ada #b) $ishalfop(Ada #b) $isoper(Ada #b) $isaway(Ada #b)","","","")=="alice 1 1 1");
        r.update(Message(":srv 354 me 777 #b foo bad server Ada H 0 :other"),"me",2);
        CHECK(v.expand("$userhost(Ada #b)","","","")=="user@host");
        r.update(Message(":srv 005 me -WHOX :disabled"),"me",3);CHECK(!r.whox);
    }
    CHECK(vars.expand("$substr(Ab XabAB) $rsubstr(ab XabAB) $count(aa aaaa) $rstrstr(ab ABcdabE)","","","")=="1 3 3 abE");
    CHECK(vars.expand("$insert(2 Z abcd) $longcomma(-1234567) $numsort(9 -1 11 2)","","","")=="abZcd -1,234,567 -1 2 9 11");
    CHECK(vars.expand("$remws(B a/a B c A d) $rot13(Hello) $maxlen(aa ccc d)","","","")=="c d Uryyb 3");
    CHECK(vars.expand("$channicks(#a) $isvoice(#a Bob,Carol) $ischanop(#a Ada,Bob) $bmatch(Ada a* *)","","","")=="Ada,Bob,Carol 0,1 1,0 a*");
    CHECK(vars.expand("$pattern(A* Ada Bob Alex)","","","")=="Ada Alex");
    CHECK(vars.expand("/msg $0 $greet $1-","Bob come va","#room","neo")=="/msg Bob ciao come va");
    CHECK(vars.expand("/echo $N $C $$ $*","ok","#room","neo")=="/echo neo #room $ ok");
    CHECK(vars.expand("/msg Bob","test","#room","neo")=="/msg Bob test");
    CHECK(vars.expand("$*$*",string(260,'x'),"","").empty());
    Config cfg;
    cfg.host="irc.example"; cfg.nick="n";
    CHECK(cfg.valid());
    cfg.password="pw"; CHECK(!cfg.valid());
    cfg.account="account"; CHECK(!cfg.valid());
    cfg.tls=true; CHECK(cfg.valid() && cfg.capabilities());
    Config classic;
    classic.host=" irc.ircnet.com "; classic.nick="fox"; classic.channel="#aq";
    classic.normalize();
    CHECK(classic.valid() && classic.host=="irc.ircnet.com" && classic.channel=="#aq" &&
          !classic.tls && !classic.capabilities() && classic.port==6667);
    classic.channel="aq"; classic.normalize(); CHECK(classic.channel=="#aq");
    std::vector<string> registration;
    CHECK(classic.registration([&](string line){registration.push_back(line);return true;}));
    CHECK(registration.size()==2 && registration[0]=="NICK fox" && registration[1]=="USER jacce 0 * :fox");
    classic.serverPass="secret"; CHECK(!classic.valid());
    cfg.nick="x\r\nJOIN #bad"; CHECK(!cfg.valid());
    CHECK(command("hello","#x")=="PRIVMSG #x :hello");
    CHECK(command("hello","").empty());
    CHECK(command("/m nick hi there","#x")=="PRIVMSG nick :hi there");
    CHECK(command("/me smiles","#x")=="PRIVMSG #x :\001ACTION smiles\001");
    CHECK(command("/k nick no spam","#x")=="KICK #x nick :no spam");
    CHECK(command("/op #x nick","#y")=="MODE #x +o nick");
    CHECK(command("/t new topic","#x")=="topic #x :new topic");
    CHECK(command("/quote JOIN #x\nQUIT","").empty());
    CHECK(command("/ctcp nick VERSION","")=="PRIVMSG nick :\001VERSION\001");
    Session s;
    s.auth="encoded";
    std::vector<string> sent;
    Event e;
    auto receive=[&](string line) {
        return s.receive(Message(line),[&](string cmd){sent.push_back(cmd);return true;},[&](Event event){e=event;});
    };
    CHECK(!receive("AUTHENTICATE +") && sent.empty());
    CHECK(receive(":srv CAP * LS * :server-time invite-notify") && sent.empty());
    CHECK(receive(":srv CAP * LS :sasl=PLAIN account-notify"));
    CHECK(sent.back()=="CAP REQ :server-time account-notify invite-notify sasl");
    CHECK(receive(":srv CAP * ACK :server-time sasl") && sent.back()=="AUTHENTICATE PLAIN");
    CHECK(receive("AUTHENTICATE +") && sent.back()=="AUTHENTICATE encoded" && s.auth.empty());
    CHECK(receive(":srv 903 n :ok") && sent.back()=="CAP END");
    CHECK(receive(":srv 001 n :welcome") && s.ready);
    {
        auto n=sent.size();
        CHECK(receive(":srv CAP n NEW :draft/chathistory") && sent.size()==n);
        CHECK(receive(":srv CAP n NEW :batch unknown") && sent.back()=="CAP REQ :batch draft/chathistory");
        CHECK(receive(":srv CAP n ACK :batch draft/chathistory"));
        CHECK(receive(":srv CAP n NEW :batch") && sent.size()==n+1);
        CHECK(receive(":srv CAP n DEL :batch draft/chathistory"));
        CHECK(receive(":srv CAP n NEW :batch") && sent.back()=="CAP REQ :batch" && sent.size()==n+2);
        CHECK(receive("@batch=history :srv CAP n NEW :message-tags") && sent.size()==n+2);
        CHECK(receive("@batch=history :srv 001 stranger :hi") && s.nick=="n");
        s.extensions=false;
        CHECK(receive(":srv CAP n NEW :chghost") && sent.size()==n+2);
        s.extensions=true;
    }
    CHECK(receive(":srv BATCH +live netsplit a b"));
    CHECK(receive("@batch=live :peer!a@b QUIT :a b") && !e.past && !e.update.empty());
    CHECK(receive(":srv BATCH -live"));
    CHECK(receive("@batch=live :n!u@host NICK :old") && s.nick=="n" && e.past && e.update.empty());
    CHECK(receive(":srv BATCH +old chathistory #x"));
    CHECK(receive("@batch=old :srv BATCH +nested netjoin a b"));
    CHECK(receive("@batch=nested :peer!a@b JOIN #x") && e.past && e.update.empty());
    CHECK(command("/chathistory after #x msgid=abc 15","")=="CHATHISTORY after #x msgid=abc 15");
    CHECK(command("/chathistory between #x msgid=a msgid=b 0","").empty());
    CHECK(command("/chathistory before #x * 4","").empty());
    CHECK(receive("PING :123") && sent.back()=="PONG :123");
    CHECK(receive("@time=2026-01-02T03:04:05Z :n!u@host PRIVMSG #x :hello"));
    CHECK(e.target=="#x" && e.text=="03:04 <n> hello");
    CHECK(receive(":srv 353 n = #x :@op +voice n") && e.target=="#x");
    CHECK(receive(":x!u@host PRIVMSG n :secret") && e.target=="x");
    CHECK(receive(":n!u@host NICK :new") && s.nick=="new");
    CHECK(receive(":srv 005 new CHANTYPES=#& STATUSMSG=@+ :supported"));
    CHECK(receive(":op!u@host PRIVMSG @#x :\001ACTION waves\001"));
    CHECK(e.target=="#x" && e.text=="* op waves");
    {
        Hooks h;Roster r;Variables v;string output,log;
        auto show=[&](auto& value){output=value;};
        CHECK(h.configure("action * {echo $*}",log));
        CHECK(h.run(e,r,v,"new",show) && output=="op #x waves");
        CHECK(receive(":op!u@host MODE #x +o test") && e.payload=="+o test");
        CHECK(receive(":op!u@host KICK #x peer :bad reason") && e.payload=="peer bad reason");
        CHECK(receive(":srv 311 new user id host * :Real Name") && e.payload=="new user id host * Real Name");
        CHECK(receive(":peer!u@h NICK Bob") && e.payload=="Bob");
        CHECK(h.configure("^nickname * {echo $*}",log));
        CHECK(!h.run(e,r,v,"new",show) && output=="peer Bob");
        CHECK(receive(":Bob!u@h QUIT :offline"));
        CHECK(h.configure("signoff * {echo $*}",log));
        CHECK(h.run(e,r,v,"new",show) && output=="Bob offline");
    }
    CHECK(receive(":new!u@host PRIVMSG peer :from history") && e.target=="peer");
    CHECK(command("/op a b c","#x")=="MODE #x +ooo a b c");
    CHECK(command("/invite Bob #y","#x")=="INVITE Bob #y");
    CHECK(receive(":new!u@host NICK :renamed") && e.ownNick=="renamed");
    CHECK(command("/partall","#x")=="JOIN 0");
    CHECK(command("/back","#x")=="AWAY");
    CHECK(command("/say /text","#x")=="PRIVMSG #x :/text");
    CHECK(command("/loadtcl local-file","#x").empty());
    CHECK(service("NickServ@services.example") && !service("#NickServ"));
    CHECK(command("/nickserv HELP","")=="PRIVMSG nickserv :HELP");
    CHECK(!receive("ERROR :lost"));
    Membership membership;
    membership.update(Message(":me!u@host JOIN :#one"),"me");
    membership.update(Message(":ME!u@host JOIN #two account :Full Name"),"me");
    membership.update(Message(":you!u@host JOIN #three"),"me");
    CHECK(membership.rooms.size()==2);
    membership.update(Message(":op KICK #two me :reason"),"me");
    membership.update(Message(":me!u@host PART #one"),"me");
    CHECK(membership.rooms.empty());
    {
        Profile p;Roster r;string result;
        CHECK(p.routing(r,"/setar","d","_Ada42",result));
        Event e{"#x","bob","Bob"};e.payload="ada: hello";e.kind="public";
        CHECK(p.route(r,e,"_Ada42").empty() && p.replies.size()==1);
        CHECK(p.routing(r,"/clearauto","bob","_Ada42",result) && p.replies.empty());
        CHECK(p.routing(r,"/forward","other","me",result));
        e.kind="msgs";e.target="Bob";e.past=true;CHECK(p.route(r,e,"me").empty());
        e.past=false;CHECK(p.route(r,e,"me")=="NOTICE other :*Bob* ada: hello");
        e.target="NickServ";CHECK(p.route(r,e,"me").empty());
        e.kind="001";CHECK(p.route(r,e,"me").empty() && p.forward.empty());
    }
    auto pasted=Recall::paste("first\n/quit\nlast","1-2","#x");
    CHECK(pasted.size()==2 && pasted[0]=="PRIVMSG #x :/quit" && pasted[1]=="PRIVMSG #x :last");
    CHECK(Recall::paste("a","1-3","#x").empty() && Recall::paste("a","1","NickServ").empty());
    Display glyphs;
    CHECK(glyphs.compose("e'")=="\xc3\xa9");
    CHECK(glyphs.compose("zz Z").empty() && glyphs.compose("zz")=="Z");
    CHECK(glyphs.compose("-zz").empty() && glyphs.compose("zz").empty());
    {
        Sed sed;string wire;
        CHECK(sed.set("bob","ABC") && !sed.set("NickServ","x"));
        CHECK(sed.outgoing(Message("PRIVMSG Bob :ABC"),wire));
        CHECK(wire=="privmsg Bob :\001SED \\0A\003\001");
        Message m(":Bob!x@y "+wire);
        CHECK(sed.incoming(m,"Bob") && m.body=="[SED] ABC");
        CHECK(sed.outgoing(Message("PRIVMSG bob,Ada :no"),wire) && wire.empty());
        CHECK(sed.set("bob","") && !sed.outgoing(Message("PRIVMSG Bob :ABC"),wire));
        Message unknown(":Bob PRIVMSG Ada :\001SED aa\001");
        CHECK(sed.incoming(unknown,"Ada") && unknown.body=="[ENCRYPTED MESSAGE]");
        CHECK(sed.set("#room","x") && sed.outgoing(Message("PRIVMSG #room :"+string(510,'a')),wire) && wire.empty());
    }
    {
        Digraphs d;string result;
        for(auto& row:Digraphs::defaults) {
            auto k=Digraphs::pair(row[1],row[0]);
            CHECK(k && d.get(k)==Digraphs::utf(row[2]));
        }
        CHECK(d.command("-add a b 233",result) && d.get(Digraphs::pair('b','a'))=="\xc3\xa9");
        CHECK(d.command("-remove 97 98",result) && d.get(Digraphs::pair('b','a')).empty());
        CHECK(d.command("-clear",result) && d.list().empty());
        CHECK(d.command("-add a b c",result));
        CHECK(!d.command("-add a b 999",result));
        auto data=Settings::pack("test",Profile{},Roster{},{},false,&d);
        Settings restore;
        CHECK(restore.parse(data,"test") && restore.digraphs.list()=="ab=c ");
        CHECK(d.command("-reset",result) && !d.list().empty());
    }
    {
        using namespace jacce::rrcsplit;
        CHECK(pace(0)==1000 && pace(1.75)==1750 && pace(10)==4000);
        auto p=pieces("one two three four",10,8);
        CHECK(p.size()==2 && p[0]=="one two\xe2\x80\xa6" && p[1]=="three four");
        CHECK(pieces("one two three four",10,1).empty());
        CHECK(pieces("ok",8,0).empty());
        CHECK(pieces("hello",8,1).front()=="hello");
    }
    {
        Script calc({},"3","#room","me");
        CHECK(calc.block("local x 0; @ x = (2 + $0) * 4 - 1; @ x %= 10; @ x *= 3; @ x /= 2; if ($x + 1 == 7 * 2) {echo $x}"));
        CHECK(calc.actions.size()==1 && calc.actions.front().text=="13");
        int n;
        CHECK(Script::number("10 - 2*3 + (-9%4)",n) && n==3);
        CHECK(!Script::number("2147483647+1",n) && !Script::number("-2147483648/-1",n));
        CHECK(!calc.block("@ x /= 0") && !calc.block("@ x = 1 + (2 * 3"));
        CHECK(!Script::number("1 2",n) && !Script::number("2%0",n));
        Roster r;
        r.update(Message(":srv 005 me PREFIX=(ohv)!%? :features"),"me",0);
        r.update(Message(":srv 353 me = #c :!me %Bob ?Ada"),"me",1);
        CHECK(r.isOp(*r.get("#c","me",1,false)) && !r.isOp(*r.get("#c","Bob",1,false)));
        CHECK(r.hasMode(*r.get("#c","Ada",1,false),'v'));
        CHECK(r.describe("Bob","#c",4001).find("%Bob 0 MSG 4s")!=string::npos);
        r.lists[0].room="#c";
        r.update(Message(":me MODE #c +bb *!x@a *!x@b"),"me",2);
        r.update(Message(":me MODE #c -b+o *!x@a Ada"),"me",3);
        CHECK(r.lists[0].masks.size()==2 && r.lists[0].masks[0].empty() && r.lists[0].masks[1]=="*!x@b");
        CHECK(r.isOp(*r.get("#c","Ada",3,false)));
        r.update(Message(":me PART #c"),"me",4);
        CHECK(r.lists[0].room.empty() && r.lists[0].masks.empty());
        ChannelTools tools;Jobs jobs;string out,ignore,last;
        auto local=[&](string op,string args){
            return tools.local(op,args,"#c","me",r,jobs,10,[&](string line){last=line;return true;},out,ignore);
        };
        r.update(Message(":srv 005 me EXCEPTS=X INVEX=I :features"),"me",5);
        CHECK(local("/hop","#c Bob,Bob") && last=="MODE #c +h Bob");
        r.maxModes=2;
        CHECK(local("/voice","Bob Ada,Carol") && jobs.rows.size()==2);
        CHECK(jobs.rows[0].wire=="MODE #c +vv Bob Ada" && jobs.rows[1].wire=="MODE #c +v Carol");
        jobs.rows.clear();
        CHECK(local("/except","") && last=="MODE #c +X");
        CHECK(local("/invex","") && last=="MODE #c +I");
        r.update(Message(":srv 348 me #c *!x@a op 54"),"me",6);
        r.update(Message(":srv 346 me #c *!y@a op 56"),"me",6);
        r.update(Message(":srv 349 me #c :end"),"me",7);
        r.update(Message(":srv 347 me #c :end"),"me",7);
        CHECK(local("/except","1") && last=="MODE #c -X *!x@a");
        CHECK(local("/invex","1") && last=="MODE #c -I *!y@a");
        r.update(Message(":me MODE #c -X *!x@a"),"me",8);
        CHECK(r.lists[1].masks.front().empty() && r.lists[2].masks.front()=="*!y@a");
        r.update(Message(":srv 005 me -INVEX :off"),"me",9);
        CHECK(local("/invex","") && out=="-");
    }
    {
        PtrQuery ptr;
        uint8_t ip[16]={192,0,2,123};
        ptr.build(ip,false,12345);
        CHECK(ptr.wire.substr(12,4)==string("\003123",4));
        string response=ptr.wire;
        response[2]=char(0x81);response[3]=char(0x80);response[7]=1;
        response+=string("\300\014\000\014\000\001\000\000\000\036\000\013",12);
        response+=string("\003IRC\004test\300",10);
        response+=char(ptr.wire.size()-10);
        auto answer=[&](size_t n){return ptr.parse(reinterpret_cast<const uint8_t*>(response.data()),n);};
        CHECK(answer(response.size())=="irc.test.arpa");
        for(size_t n=0;n<response.size();++n) CHECK(answer(n).empty());
        response[0]^=1;CHECK(answer(response.size()).empty());response[0]^=1;
        response.back()=char(response.size()-2);CHECK(answer(response.size()).empty());
        ptr.build(ip,true,65535);
        CHECK(ptr.wire.size()==90 && ptr.wire.find("ip6")!=string::npos);
    }
    {
        Script::Macros fns={{"twice","{@ function_return = $0 * 2}"},
            {"greeting","{return $toupper($*)}"},{"bad","{msg Bob test;return ok}"},{"cycle","{return $cycle($0)}"}};
        Script s({},"4","#a","me");s.macros=&fns;
        CHECK(s.block("echo $greeting(test $twice($0)); if ($twice(3) == 6) {echo yes}"));
        CHECK(s.actions.size()==2 && s.actions[0].text=="TEST 8" && s.actions[1].text=="yes");
        CHECK(!s.block("echo $bad()") && !s.block("echo $cycle(42)") && s.actions.size()==2);
        CHECK(s.globals.values.empty());
        CHECK(vars.expand("$@10","0 1 2 3 4 5 6 7 8 9 ten","","")=="3");
    }
    Settings library;
    CHECK(library.define("alias greet lib.irc"));
    Variables stubVars; Settings::Aliases loaded;
    CHECK(Settings::definition(library.stubs[0],"/msg #x skip\n/alias greet {echo $0}\n",stubVars,loaded));
    CHECK(loaded.size()==1 && loaded[0].second=="{echo $0}");
    CHECK(!Settings::definition(library.stubs[0],"/alias other x",stubVars,loaded));
    CHECK(library.define("alias one,two main.irc extra.bx") && library.stubs.size()==3);
    CHECK(!library.define("alias three,bad! test.irc") && library.stubs.size()==3);
    CHECK(!library.define("alias three ../test.irc"));
    CHECK(Settings::resolve(library.stubs[1],[](string file,string& data){
        data=file=="main.irc"?"alias other /echo hello":"alias one {\r\n # ignore\r\n echo $0\r\n if ($N) {\n echo $N\n }\n}\n";
        return true;
    },stubVars,loaded));
    CHECK(loaded.back().second=="{echo $0;if ($N) {echo $N}}");
    CHECK(!Settings::definition(library.stubs[2],"alias two {\n echo bad",stubVars,loaded));
    CHECK(command("/xtra user text","")=="XTRA user :text");
    Config identity;identity.nick="a";
    CHECK(identity.identity("b user real name",true) && identity.nick=="b" && identity.realname=="real name");
    CHECK(!identity.identity("bad@user",false) && identity.username=="user");
    CHECK(identity.identity("other",false) && identity.nick=="b" && identity.username=="other");
    Display view;view.oper=true;Event serverNotice;serverNotice.kind="notices";serverNotice.source="irc.example";
    CHECK(view.operEvent(serverNotice));serverNotice.source="nick!u@irc.example";CHECK(!view.operEvent(serverNotice));
    CHECK(command("/chathistory 50","#x")=="CHATHISTORY LATEST #x * 50");
    CHECK(command("/history","#x").empty());
    CHECK(command("/hop Ada Bob","#x")=="MODE #x +hh Ada Bob");
    CHECK(command("/dehop Ada","#x")=="MODE #x -h Ada");
    CHECK(command("/untopic","#x")=="TOPIC #x :");
    CHECK(command("/unvoice Ada","#x")=="MODE #x -v Ada");
    CHECK(command("/ver Ada","")=="PRIVMSG Ada :\001VERSION\001");
    CHECK(command("/notify -Ada","")=="MONITOR - Ada");
    CHECK(command("/notify +Ada","")=="MONITOR + Ada");
    CHECK(command("/notify Ada","")=="MONITOR + Ada");
    CHECK(command("/chathistory -1","#x").empty());
    Session denied;
    denied.auth="secret";
    CHECK(!denied.receive(Message(":srv CAP * LS :server-time"),[](string){return true;},[](Event){}));
}
