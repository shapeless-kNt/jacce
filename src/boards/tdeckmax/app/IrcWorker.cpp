#include "IrcWorker.h"
#include "ui/Irc.h"
#include "ui/IrcPresence.h"
#include "ui/IrcPtr.h"
#include <esp_netif.h>
#include <esp_random.h>
#include "ui/IrcSed.h"
#include "IrcFiles.h"
#undef word
#include "ui/IrcParty.h"
#include "PowerManager.h"
#include <Arduino.h>
#include <atomic>
#include <mutex>
#include <lwip/sockets.h>
#include <lwip/netdb.h>
#include <fcntl.h>
#include <cerrno>
#include <esp_tls.h>
#include <esp_crt_bundle.h>
#include <mbedtls/base64.h>

namespace jacce::fw::ircworker {
namespace {
using namespace irc;
struct Job {
    Config c;
    ifreq iface{};
    Membership membership;
    Presence presence;
    bool registered=false, quit=false;
};
std::mutex guard;
struct Connection {
    std::atomic<bool> running{}, cancel{}, online{}, restart{};
    Sed sed;
    std::atomic<bool> processing{};
    std::vector<string> outgoing;
    void discard() {
        for(auto& line:outgoing) wipe(line);
        outgoing.clear();
    }
} links[networks];
pm::Hold power(unsigned id) { return id?pm::Hold::Irc2:pm::Hold::Irc; }
std::vector<Event> incoming;

// The caller owns the event until it is moved into the queue. No extra move of
// the eight string fields is needed while sanitising or checking cancellation.
void publish(unsigned id,Event&& e) {
    e.network=id;
    for(char& c:e.text) if((unsigned char)c<32) c=' ';
    if(e.text.size()>768) e.text.resize(768);
    if(e.target.size()>128) e.target.clear();
    std::lock_guard<std::mutex> l(guard);
    if(links[id].cancel) return;
    if(incoming.size()>=48) incoming.erase(incoming.begin());
    incoming.push_back(std::move(e));
}

bool retry(int rc,bool tls) {
    if(!tls) return rc<0 && (errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR);
    return rc==ESP_TLS_ERR_SSL_WANT_READ || rc==ESP_TLS_ERR_SSL_WANT_WRITE;
}

struct Reverse {
    int fd=-1;
    uint32_t started=0;
    PtrQuery query;
    string host;
    void closeSocket() {if(fd>=0) ::close(fd);fd=-1;}
    ~Reverse(){closeSocket();}
    bool begin(const string& ip,const uint8_t* data,bool v6,const ifreq& iface,uint32_t now) {
        if(fd>=0) return false;
        esp_netif_dns_info_t dns{};
        if(esp_netif_get_dns_info(nullptr,ESP_NETIF_DNS_MAIN,&dns)!=ESP_OK) return false;
        sockaddr_storage addr{};
        socklen_t len=0;
        if(dns.ip.type==ESP_IPADDR_TYPE_V4 && dns.ip.u_addr.ip4.addr) {
            auto* p=reinterpret_cast<sockaddr_in*>(&addr);
            p->sin_family=AF_INET;p->sin_port=htons(53);p->sin_addr.s_addr=dns.ip.u_addr.ip4.addr;len=sizeof(*p);
        }
#if LWIP_IPV6
        else if(dns.ip.type==ESP_IPADDR_TYPE_V6) {
            auto* p=reinterpret_cast<sockaddr_in6*>(&addr);
            p->sin6_family=AF_INET6;p->sin6_port=htons(53);
            memcpy(&p->sin6_addr,dns.ip.u_addr.ip6.addr,16);len=sizeof(*p);
        }
#endif
        if(!len) return false;
        query.build(data,v6,uint16_t(esp_random()));
        fd=::socket(addr.ss_family,SOCK_DGRAM,0);
        if(fd<0 || ::setsockopt(fd,SOL_SOCKET,SO_BINDTODEVICE,&iface,sizeof iface) ||
           ::fcntl(fd,F_SETFL,O_NONBLOCK)<0 || ::connect(fd,reinterpret_cast<sockaddr*>(&addr),len)<0 ||
           ::send(fd,query.wire.data(),query.wire.size(),0)!=int(query.wire.size())) {
            closeSocket();return false;
        }
        host=ip;started=now;return true;
    }
    string poll(uint32_t now) {
        if(fd<0) return {};
        uint8_t packet[512];
        int n=::recv(fd,packet,sizeof packet,0);
        if(now-started<4000 && ((n<0 && retry(n,false)) ||
           (n>=2 && std::memcmp(packet,query.wire.data(),2)))) return {};
        closeSocket();
        string result=n>0?query.parse(packet,size_t(n)):string();
        return "*** DNS "+host+" "+(result.empty()?"-":result);
    }
};

const char* connect(Job& j, esp_tls_t* tls) {
    auto& c=j.c;
    auto& link=links[c.network];
    auto& cancel=link.cancel;
    auto emit=[&](Event&& e){publish(c.network,std::move(e));};
    auto notice=[&](const char* text){emit({"",text});};
    esp_tls_cfg_t cfg{};
    cfg.is_plain_tcp=!c.tls;
    if(c.tls) cfg.crt_bundle_attach=esp_crt_bundle_attach;
    ClientPem pem;
    if(c.external) {
        if(!c.tls || !pem.load()) return "TLS / SD PEM";
        cfg.clientcert_buf=reinterpret_cast<const unsigned char*>(pem.cert.c_str());
        cfg.clientcert_bytes=pem.cert.size()+1;
        cfg.clientkey_buf=reinterpret_cast<const unsigned char*>(pem.key.c_str());
        cfg.clientkey_bytes=pem.key.size()+1;
    }
    cfg.timeout_ms=12000;
    cfg.if_name=&j.iface;
    int fd=-1;
    if(esp_tls_conn_new_sync(c.host.c_str(),c.host.size(),c.port,&cfg,tls)!=1 ||
       esp_tls_get_conn_sockfd(tls,&fd)!=ESP_OK || fcntl(fd,F_SETFL,O_NONBLOCK)<0)
        return c.tls?"TLS / DNS":"TCP / DNS";
    wipe(pem.key);
    bool skipped=false;
    auto write=[&](string line) {
        skipped=false;
        if(line.empty() || line.size()>510 || line.find_first_of("\r\n")!=string::npos) return false;
        if(line.compare(0,5,"PASS ")!=0 && (line[0]=='P' || line[0]=='p' || line[0]=='n' || line[0]=='N' || line[0]=='@')) {
            string encoded;
            bool keyed;
            {
                std::lock_guard<std::mutex> l(guard);
                keyed=link.sed.outgoing(Message(line),encoded);
            }
            if(keyed) {
                wipe(line);
                if(encoded.empty()) {skipped=true;notice("*** SED / 510");return true;}
                line=std::move(encoded);
            }
        }
        line+="\r\n";
        size_t pos=0;
        uint32_t start=millis();
        while(!cancel && pos<line.size() && millis()-start<6000) {
            int n=esp_tls_conn_write(tls,line.data()+pos,line.size()-pos);
            if(n>0) pos+=n;
            else if(retry(n,c.tls)) vTaskDelay(pdMS_TO_TICKS(20));
            else break;
        }
        bool ok=pos==line.size();
        wipe(line);
        return ok;
    };
    dcc::Party<IrcFiles> direct;
    direct.catalog.host=lower(c.host);
    direct.catalog.slot=c.network;
    sockaddr_in localAddress{};
    socklen_t localLength=sizeof localAddress;
    uint32_t address=0;
    if(::getsockname(fd,reinterpret_cast<sockaddr*>(&localAddress),&localLength)==0 && localAddress.sin_family==AF_INET)
        address=ntohl(localAddress.sin_addr.s_addr);
    Reverse reverse;
    Session s;
    s.nick=c.nick;
    s.extensions=c.extensions;
    if(c.external) {s.external=true;s.auth="+";}
    if(!c.account.empty()) {
        string plain=string(1,0)+c.account+char(0)+c.password;
        unsigned char encoded[1500];
        size_t n=0;
        int rc=mbedtls_base64_encode(encoded,sizeof encoded,&n,(const unsigned char*)plain.data(),plain.size());
        wipe(plain);
        if(rc) return "SASL";
        s.auth.assign((char*)encoded,n);
        std::fill_n((volatile unsigned char*)encoded,n,0);
    }
    notice(c.tls?"*** TLS OK":"*** TCP OK");
    if(!c.registration(write)) return "IRC";
    string line;
    uint32_t start=millis(), last=start, sent=start;
    j.presence.reset(start);
    bool ping=false;
    while(!cancel) {
        link.processing=false;
        if(link.restart) return "RECONNECT";
        uint32_t now=millis();
        if((!s.ready && now-start>60000) || now-last>210000) return "Timeout";
        if(!ping && now-last>120000) { if(!write("PING :jacce")) break; ping=true; }
        if(s.ready && !j.presence.tick(s.nick,now,write)) break;
        if(s.ready && !direct.catalog.timer(now,s.nick,write)) break;
        if(s.ready) direct.tick(now,emit);
        if(reverse.fd>=0) {
            auto answer=reverse.poll(now);
            if(!answer.empty()) emit({"",answer});
        }
        string out;
        if(s.ready && now-sent>=400) {
            std::lock_guard<std::mutex> l(guard);
            if(!link.outgoing.empty()) {
                link.processing=true;
                out.swap(link.outgoing.front());
                link.outgoing.erase(link.outgoing.begin());
            }
        }
        if(!out.empty()) {
            sent=now;
            if(out.compare(0,12,"/bx newnick ")==0 || out.compare(0,12,"/bx newuser ")==0) {
                if(!c.identity(out.substr(12),out[7]=='n')) {notice("*** /newnick nick user [name]");continue;}
                write("QUIT :Reconnecting");
                link.restart=true;
                return "RECONNECT";
            }
            if(out.compare(0,8,"/bx dns ")==0) {
                auto host=out.substr(8);
                alignas(4) uint8_t bytes[16]{};
                bool v6=host.find(':')!=host.npos;
                if(inet_pton(v6?AF_INET6:AF_INET,host.c_str(),bytes)==1) {
                    if(!reverse.begin(host,bytes,v6,j.iface,now)) emit({"","*** DNS "+host+" -"});
                    continue;
                }
                addrinfo hints{},*answer=nullptr;
                hints.ai_socktype=SOCK_STREAM;
                string result="*** DNS "+host;
                if(getaddrinfo(host.c_str(),nullptr,&hints,&answer)==0 && answer) {
                    for(auto* a=answer;a && result.size()<450;a=a->ai_next) {
                        char text[48]{};
                        const void* src=nullptr;
                        if(a->ai_family==AF_INET) src=&reinterpret_cast<sockaddr_in*>(a->ai_addr)->sin_addr;
#if LWIP_IPV6
                        if(a->ai_family==AF_INET6) src=&reinterpret_cast<sockaddr_in6*>(a->ai_addr)->sin6_addr;
#endif
                        if(src && inet_ntop(a->ai_family,src,text,sizeof text)) result+=" "+string(text);
                    }
                    freeaddrinfo(answer);
                } else result+=" -";
                emit({"",result});continue;
            }
            if(out=="/bx flush") {
                std::lock_guard<std::mutex> l(guard);
                incoming.erase(std::remove_if(incoming.begin(),incoming.end(),[&](const auto& e){
                    return e.network==c.network && e.update.empty() && !e.offline && e.ownNick.empty();
                }),incoming.end());
                continue;
            }
            if(out.compare(0,9,"/bx pack ")==0) {
                auto pos=out.find(' ',9);
                bool ok=false;
                if(pos!=string::npos) {
                    auto key=out.substr(pos+1);
                    ok=direct.catalog.protect(dcc::Catalog<IrcFiles>::index(out.substr(9,pos-9)),key);
                    wipe(key);
                }
                wipe(out);notice(ok?"*** CDCC SECURE":"*** CDCC SECURE ERROR");continue;
            }
            if(out.compare(0,4,"/bx ")==0) {
                bool ok=j.presence.local(out.substr(4),s.nick,now,write,emit);
                wipe(out); if(!ok) break;
                continue;
            }
            if(out.compare(0,5,"/dcc ")==0) {
                direct.command(out.substr(5),s.nick,now,address,write,emit);
                wipe(out); continue;
            }
            if(!write(out)) break;
            if(skipped) {wipe(out);continue;}
            Message local(out);
            if(local.verb=="ison" && !j.presence.waiting) j.presence.manual=true;
            if(local.verb=="quit") { j.quit=true; return "QUIT"; }
            if(local.verb=="privmsg" || local.verb=="notice") {
                if(service(local.args) || (local.body.size()>=6 && local.body[0]==1 &&
                    (lower(local.body.substr(1,5))=="cdcc " || lower(local.body.substr(1,5))=="xdcc "))) {
                    wipe(local.body);wipe(out);continue;
                }
                {
                    std::lock_guard<std::mutex> l(guard);
                    if(link.sed.get(local.args)) local.body="[SED] "+local.body;
                }
                local.from=s.nick;
                s.receive(local,write,[&](Event&& e){ e.target=local.args; emit(std::move(e)); });
            }
            wipe(out);
        }
        char buf[768];
        int n=esp_tls_conn_read(tls,buf,sizeof buf);
        if(retry(n,c.tls)) {
            if(direct.file.connected() || direct.download.connected()) vTaskDelay(1);
            else if(!s.ready || link.processing || reverse.fd>=0) vTaskDelay(pdMS_TO_TICKS(50));
            else pm::networkWait(power(c.network),50);
            continue;
        }
        if(n<=0) break;
        last=millis(); ping=false;
        for(int i=0;i<n;++i) {
            if(buf[i]=='\r') continue;
            if(buf[i]=='\n') {
                if(line.empty()) continue;
                bool before=s.ready;
                Message m(line);
                bool sed=false;
                if(before && m.body.compare(0,5,"\001SED ")==0) {
                    std::lock_guard<std::mutex> l(guard);
                    sed=link.sed.incoming(m,s.nick);
                }
                // Never echo or log CDCC requests, even when disabled or replayed by a bouncer.
                if(m.verb=="privmsg" && m.body.size()>=6 && m.body.front()==1 &&
                   (lower(m.body.substr(1,5))=="cdcc " || lower(m.body.substr(1,5))=="xdcc ")) {
                    if(before && !sed) direct.catalog.incoming(m,s.nick,now,write,emit);
                    wipe(m.body);wipe(line);line.clear();continue;
                }
                if(before && !sed && j.presence.incoming(m,s.nick,now,write,emit)) {line.clear();continue;}
                if(before && !sed && direct.incoming(m,s.nick,now,write,emit)) { line.clear(); continue; }
                if(before && s.live(m)) j.membership.update(m,s.nick,s.mapping);
                if(!s.receive(m,write,emit)) return !s.ready && (c.external || !c.account.empty())?"IRC / SASL":"IRC";
                line.clear();
                if(!before && s.ready) {
                    const bool resume=j.registered;
                    j.registered=true;
                    if(resume) {
                        for(const auto& room:j.membership.rooms) if(!write("JOIN "+room)) return "JOIN";
                    } else if(!c.channel.empty() && !write("JOIN "+c.channel)) return "JOIN";
                    link.online=true;
                }
            } else if(!buf[i] || line.size()>=8703) return "IRC";
            else line+=buf[i];
        }
        vTaskDelay(1);
    }
    return "IRC";
}

void task(void* ptr) {
    auto* job=static_cast<Job*>(ptr);
    const unsigned id=job->c.network;
    auto& link=links[id];
    const char* status="IRC";
    for(unsigned attempt=0;!link.cancel;) {
        auto* tls=esp_tls_init();
        status=tls?connect(*job,tls):"TLS";
        link.online=false;
        if(tls) esp_tls_conn_destroy(tls);
        // Never replay outgoing chat lines after the connection was lost.
        { std::lock_guard<std::mutex> l(guard); link.discard(); }
        if(!link.cancel && !job->quit && link.restart.exchange(false)) { attempt=0; continue; }
        if(link.cancel || job->quit || !job->registered || attempt>=3 || !strcmp(status,"IRC / SASL")) break;
        publish(id,{{},"*** reconnect "+std::to_string(attempt+1)+"/3"});
        for(unsigned t=0;t<(50u<<attempt) && !link.cancel;++t) pm::networkWait(power(id),100);
        ++attempt;
    }
    {std::lock_guard<std::mutex> l(guard);link.sed.clear();}
    delete job;
    // Destroy even a cancelled notification before vTaskDelete.
    {
        Event end{"",string("*** ")+status+" - offline"};
        end.offline=true;
        publish(id,std::move(end));
    }
    { std::lock_guard<std::mutex> l(guard); link.discard(); }
    pm::hold(power(id),false);
    link.running=false;
    vTaskDelete(nullptr);
}
}
bool active(unsigned id) {
    if(id<irc::networks) return links[id].running;
    for(auto& link:links) if(link.running) return true;
    return false;
}
bool start(const irc::Config& c,const char* iface) {
    if(!c.valid()) return false;
    auto& link=links[c.network];
    if(link.running.exchange(true)) return false;
    auto* job=new(std::nothrow) Job;
    if(job) {
        job->c=c;
        strlcpy(job->iface.ifr_name,iface,sizeof job->iface.ifr_name);
        {
            std::lock_guard<std::mutex> l(guard);
            incoming.erase(std::remove_if(incoming.begin(),incoming.end(),
                [&](const auto& e){return e.network==c.network;}),incoming.end());
            link.restart=false;
            link.cancel=false;
        }
        pm::hold(power(c.network),true);
        if(xTaskCreate(task,"irc",stackBytes,job,1,nullptr)==pdPASS) return true;
        pm::hold(power(c.network),false);
        delete job;
    }
    link.running=false;
    return false;
}
void stop(unsigned id) {
    std::lock_guard<std::mutex> l(guard);
    for(unsigned i=0;i<irc::networks;++i) if(id==i || id>=irc::networks) {
        links[i].cancel=true;
        links[i].discard();
    }
    incoming.erase(std::remove_if(incoming.begin(),incoming.end(),
        [id](const auto& e){return id>=irc::networks || e.network==id;}),incoming.end());
}
bool cycle(unsigned id,const std::string& room) {
    if(id>=irc::networks || !irc::token(room) || room.size()>128) return false;
    auto& link=links[id];
    std::lock_guard<std::mutex> l(guard);
    if(!link.online || link.cancel || link.outgoing.size()>6) return false;
    link.outgoing.push_back("PART "+room);
    link.outgoing.push_back("JOIN "+room);
    return true;
}
bool reconnect(unsigned id) {
    if(id>=irc::networks) return false;
    auto& link=links[id];
    std::lock_guard<std::mutex> l(guard);
    if(!link.online || link.cancel || !link.outgoing.empty()) return false;
    link.restart=true;
    link.online=false;
    return true;
}
bool send(unsigned id,const std::string& line) {
    if(id>=irc::networks || line.empty() || line.size()>510 || line.find_first_of("\r\n\0",0,3)!=string::npos) return false;
    std::lock_guard<std::mutex> l(guard);
    auto& link=links[id];
    if(!link.online || link.cancel || link.outgoing.size()>=8) return false;
    if(line.compare(0,8,"/bx sed ")==0) {
        auto key=line.substr(8);
        auto target=irc::word(key);
        if(target.empty()) {
            irc::Event e{"","*** SED "+link.sed.list()};
            e.network=id;
            if(incoming.size()>=48) return false;
            incoming.push_back(std::move(e));
            return true;
        }
        bool ok=!link.processing && link.outgoing.empty() && link.sed.set(target,key);
        irc::wipe(key);return ok;
    }
    link.outgoing.push_back(line);
    return true;
}
bool pendingEvents() {
    std::lock_guard<std::mutex> l(guard);
    return !incoming.empty();
}
bool read(irc::Event& e) {
    std::lock_guard<std::mutex> l(guard);
    if(incoming.empty()) return false;
    e=std::move(incoming.front());
    incoming.erase(incoming.begin());
    return true;
}
}
