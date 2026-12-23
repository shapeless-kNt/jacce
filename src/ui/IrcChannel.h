#pragma once
#include "IrcMatch.h"
#include "IrcRoster.h"
#include "IrcJobs.h"

namespace jacce::irc {
struct ChannelTools {
    struct Lock {string room,modes,topic;bool fixed=false;uint32_t changed=0;};
    struct Rule {string room,word;};
    std::vector<Lock> locks;
    std::vector<Rule> words;
    string banType="normal";
    struct Idle {string room;unsigned seconds;};
    std::vector<Idle> idle;
    std::vector<string> denied;
    struct Review {
        string room,op,reason;
        std::vector<string> masks;
        uint32_t created=0;
    } review;
    // Prepare all MODE lines before scheduling. Never silently truncate a selection.
    static bool schedule(const string& room,const string& flag,const std::vector<string>& selected,
                         unsigned limit,Jobs& jobs,uint32_t now,string& out) {
        std::vector<string> lines;
        string values;
        unsigned n=0;
        auto flush=[&]() {
            if(n) lines.push_back(jacce::irc::compose("MODE ",room," ")+flag[0]+string(n,flag[1])+values);
            n=0;values.clear();
        };
        for(auto& name:selected) {
            if(!token(name) || name.find(',')!=name.npos || room.size()+name.size()+10>510) return false;
            if(n>=limit || room.size()+values.size()+name.size()+n+10>510) flush();
            values+=" "+name;++n;
        }
        flush();
        if(lines.size()+jobs.rows.size()>12) {out="/timer";return false;}
        unsigned i=0;
        for(auto& wire:lines) jobs.rows.push_back({"mode"+std::to_string(++jobs.serial),wire,now+700*i++,0,1,false});
        out=flag+" "+std::to_string(selected.size());
        return true;
    }
    uint32_t lastKick=0;
    static string hostMask(string host,const string& style) {
        auto sep=host.find('@');
        if(!sep || sep==string::npos || sep+1==host.size() || !token(host) ||
           host.find_first_of("*?!,")!=host.npos) return {};
        string user=host.substr(0,sep),domain=host.substr(sep+1);
        if(style=="domain") {
            auto dot=domain.find('.');
            if(dot!=string::npos && dot!=domain.rfind('.') &&
               domain.find_first_not_of("0123456789.")!=domain.npos) domain="*"+domain.substr(dot);
        }
        if(style=="host" || style=="domain") user="*";
        if(style=="better" && user[0]=='~') user[0]='*';
        return jacce::irc::compose("*!",user,"@",domain);
    }
    template<class Send>
    bool local(const string& op,string args,const string& target,const string& me,Roster& r,
               Jobs& jobs,uint32_t now,Send send,string& out,string& ignore) {
        static constexpr char verbs[]=" /op /deop /dop /hop /dehop /voice /devoice /unvoice /review /mult /fk /kickidle /lk /mk /mb /mkb /mknu /4op /mop /mvoice /md /mdop /mdvoice /dban /mub /addidle /unidle /addlamenick /unlamenick /lamenicklist /tban /except /invex /fuck /bantype /bk /kb /bki /kbi /tkb /tbk /ban /b /unban /ub /modelock /clearlock /showlock /tlock /addword /banwords /wordlist /showwordkick /unbanword /unwordkick ";
        if(op.size()<2 || op[0]!='/' || !std::strstr(verbs,(jacce::irc::compose(" ",op," ")).c_str())) return false;
        if(jacce::irc::oneOf(op,"/addlamenick\000/unlamenick\000/lamenicklist\000")) {
            while(!args.empty() && op!="/lamenicklist") {
                auto name=r.fold(word(args));
                if(!token(name) || name.size()>32 || name.find_first_of("*!@?,.#&")!=name.npos || r.eq(me,name)) continue;
                denied.erase(std::remove(denied.begin(),denied.end(),name),denied.end());
                if(op=="/addlamenick" && denied.size()<32) denied.push_back(name);
            }
            for(auto& name:denied) out+=name+" ";
            if(out.empty()) out="0";
            return true;
        }
        if(op=="/bantype") {
            args=lower(args);
            if(jacce::irc::oneOf(args,"normal\000host\000domain\000better\000")) banType=args;
            out="/bantype "+banType;return true;
        }
        auto rest=args;
        auto first=word(rest);
        bool explicitRoom=r.channel(first) || (first=="*" && (jacce::irc::oneOf(op,"/addword\000/unbanword\000/clearlock\000/banwords\000/unwordkick\000")));
        auto room=explicitRoom?first:target;
        if(explicitRoom) args=rest;
        if(jacce::irc::oneOf(op,"/wordlist\000/showwordkick\000/addword\000/banwords\000/unbanword\000/unwordkick\000")) {
            if(!args.empty() && (room=="*" || r.channel(room)) && op!="/wordlist" && op!="/showwordkick") {
                words.erase(std::remove_if(words.begin(),words.end(),[&](auto& w){
                    return r.eq(room,w.room) && lower(args)==w.word;
                }),words.end());
                if(op.substr(0,3)!="/un" && words.size()<24 && args.size()<=80) words.push_back({room,lower(args)});
            }
            for(auto& w:words) out+=jacce::irc::compose(w.room," ",w.word,"\n");
            if(out.empty()) out="-";
            return true;
        }
        if(jacce::irc::oneOf(op,"/showlock\000/clearlock\000")) {
            if(op=="/clearlock") locks.erase(std::remove_if(locks.begin(),locks.end(),
                [&](auto& l){return room=="*" || r.eq(room,l.room);}),locks.end());
            for(auto& l:locks) out+=jacce::irc::compose(l.room," ",l.modes)+(l.fixed?" "+l.topic:"")+"\n";
            if(out.empty()) out="-";
            return true;
        }
        if(!r.channel(room) || !token(room) || room.find(',')!=room.npos) {out="/join #room";return true;}
        if(jacce::irc::oneOf(op,"/op\000/deop\000/dop\000/hop\000/dehop\000/voice\000/devoice\000/unvoice\000")) {
            string flag=(jacce::irc::oneOf(op,"/op\000/hop\000/voice\000"))?"+":"-";
            flag+=op.find("voice")!=op.npos?'v':op.find("hop")!=op.npos?'h':'o';
            std::vector<string> names;
            std::replace(args.begin(),args.end(),',',' ');
            while(!args.empty()) {
                auto name=word(args);
                if(name.empty()) continue;
                if(!token(name) || name.size()>64 || name.find_first_of("*!@?:")!=name.npos || names.size()>=12) {
                    out="-";return true;
                }
                if(std::none_of(names.begin(),names.end(),[&](auto& n){return r.eq(name,n);})) names.push_back(name);
            }
            if(names.empty()) {out=op+" nick";return true;}
            if(names.size()<=r.maxModes) {
                string wire=jacce::irc::compose("MODE ",room," ")+flag[0]+string(names.size(),flag[1]);
                for(auto& n:names) wire+=" "+n;
                if(wire.size()<=510) {if(!send(wire)) out="-";return true;}
            }
            if(!schedule(room,flag,names,r.maxModes,jobs,now,out) && out.empty()) out="-";
            return true;
        }
        if(jacce::irc::oneOf(op,"/review\000/mult\000/fk\000/kickidle\000/lk\000/mk\000/mb\000/mkb\000/mknu\000")) {
            auto* self=r.get(room,me,now,false);
            if(!self || !r.isOp(*self) || r.full) {
                review={};out="/names "+room;return true;
            }
            if(op=="/review" && args=="clear") {review={};out="0";return true;}
            if(op!="/review") {
                review={};review.room=room;review.created=now;review.op=op;
                string spec;
                if(jacce::irc::oneOf(op,"/mult\000/fk\000")) spec=word(args);
                review.reason=args.empty()?me:args;
                unsigned seconds=300;
                for(auto& rule:idle) if(r.eq(rule.room,room)) seconds=rule.seconds;
                bool needWho=false;
                for(auto& p:r.people) {
                    if(!r.eq(p.room,room) || r.eq(p.nick,me) || r.isOp(p)) continue;
                    if(op=="/mult" && (","+r.fold(spec)+",").find(","+r.fold(p.nick)+",")==string::npos) continue;
                    if(op=="/kickidle" && now-p.seen<seconds*1000) continue;
                    if(p.host.empty()) {needWho=true;continue;}
                    if(op=="/fk" && !r.matches(spec,p.mask())) continue;
                    if(op=="/mknu") {
                        bool listed=false;
                        for(auto key:r.friends) {
                            auto pat=word(key);
                            if(r.matches(key,room) && (r.matches(pat,p.nick) || r.matches(pat,p.mask()))) listed=true;
                        }
                        if(listed) continue;
                    }
                    if(review.masks.size()==24) break;
                    review.masks.push_back(p.mask());
                }
                if(needWho) out=jacce::irc::compose("/who ",room,"\n");
            } else if(!args.empty()) {
                auto i=Jobs::number(args);
                if(!r.eq(review.room,room) || !i || i>review.masks.size() || now-review.created>=60000) {out="-";return true;}
                auto& mask=review.masks[i-1];
                auto nick=mask.substr(0,mask.find('!'));
                auto* p=r.get(room,nick,now,false);
                if(!p || p->mask()!=mask || r.eq(me,nick) || r.isOp(*p) ||
                   nick.find_first_of("*,?!@")!=nick.npos) {out="-";return true;}
                const auto kick=jacce::irc::compose("KICK ",room," ",nick," :")+review.reason;
                bool ban=review.op=="/mb" || review.op=="/mkb" || review.op=="/mknu";
                if(kick.size()>510 || (ban && !send(jacce::irc::compose("MODE ",room," +b ",mask)))) {out="-";return true;}
                if(review.op!="/mb" && !send(kick)) {out="-";return true;}
                mask.clear();out=jacce::irc::compose(review.op," ",nick);return true;
            }
            if(!r.eq(review.room,room) || now-review.created>=60000) {review={};out="0";return true;}
            for(unsigned i=0;i<review.masks.size();++i) if(!review.masks[i].empty())
                out+=std::to_string(i+1)+" "+review.masks[i]+"\n";
            out+=jacce::irc::compose(review.op," ",room," /review N | /review clear");
            return true;
        }
        if(jacce::irc::oneOf(op,"/addidle\000/unidle\000")) {
            if(!first.empty()) {
                auto n=args.empty()?300:Jobs::number(args);
                if(!explicitRoom || !n || n>86400) {out="/addidle #room [seconds]";return true;}
                idle.erase(std::remove_if(idle.begin(),idle.end(),[&](auto& i){return r.eq(i.room,room);}),idle.end());
                if(op=="/addidle" && idle.size()<16) idle.push_back({room,n});
            }
            for(auto& i:idle) {
                out+=i.room+" "+std::to_string(i.seconds)+"s";
                for(auto& p:r.people) if(r.eq(p.room,i.room) && !r.eq(p.nick,me) && now-p.seen>=i.seconds*1000 && out.size()<3000)
                    out+=" "+p.nick;
                out+="\n";
            }
            if(out.empty()) out="0";
            return true;
        }
        if(jacce::irc::oneOf(op,"/4op\000/mop\000/mvoice\000/md\000/mdop\000/mdvoice\000/dban\000/mub\000")) {
            const bool bans=jacce::irc::oneOf(op,"/dban\000/mub\000");
            const bool voice=jacce::irc::oneOf(op,"/mvoice\000/mdvoice\000");
            const bool grant=jacce::irc::oneOf(op,"/mop\000/mvoice\000/4op\000");
            auto* self=r.get(room,me,now,false);
            if(!self || !r.isOp(*self)) {out="/names "+room;return true;}
            std::vector<string> selected;
            string flag=bans?"-b":string(grant?"+":"-")+(voice?"v":"o");
            if(bans) {
                if(r.lists[0].listing || r.lists[0].overflow || !r.eq(room,r.lists[0].room)) {out="/tban "+room;return true;}
                for(auto& mask:r.lists[0].masks) if(!mask.empty() && (args.empty() || r.matches(args,mask))) selected.push_back(mask);
            } else {
                if(op=="/4op" && !r.get(room,args,now,false)) {out="/4op nick";return true;}
                auto pos=r.modes.find(flag[1]);
                if(pos==r.modes.npos || r.full) {out="/names "+room;return true;}
                for(auto& p:r.people) {
                    if(!r.eq(room,p.room) || r.eq(me,p.nick)) continue;
                    if(!args.empty() && !r.matches(args,p.nick) && !r.matches(args,p.mask())) continue;
                    if(op=="/4op") {
                        if(r.eq(args,p.nick)) selected.assign(4,p.nick);
                    } else if((p.rank.find(r.symbols[pos])==string::npos)==grant) selected.push_back(p.nick);
                }
            }
            if(!schedule(room,flag,selected,r.maxModes,jobs,now,out) && out.empty()) out="-";
            return true;
        }
        if(jacce::irc::oneOf(op,"/tban\000/except\000/invex\000")) {
            int index=op=="/tban"?0:op=="/except"?1:2;
            auto& list=r.lists[index];
            char flag=r.listModes[index];
            if(!flag) {out="-";return true;}
            string prefix=jacce::irc::compose("MODE ",room," ");
            if(args.empty()) {
                if(!send(prefix+"+"+flag)) {out="-";return true;}
                list={};list.room=room;list.listing=true;
                out=jacce::irc::compose(op," -list | ",op," N");return true;
            }
            if(index && (args[0]=='+' || args[0]=='-') && args.compare(0,5,"-list")!=0) {
                auto mask=args.substr(1);trim(mask);
                auto wire=prefix+args[0]+flag+" "+mask;
                if(!token(mask) || mask.find(',')!=mask.npos || wire.size()>510 || !send(wire)) out="-";
                return true;
            }
            if(!r.eq(room,list.room) || list.listing) {out=op;return true;}
            if(args=="-list" || args.compare(0,6,"-list ")==0) {
                word(args);
                unsigned start=args.empty()?1:Jobs::number(args);
                if(!start) {out=op+" -list 1";return true;}
                for(unsigned i=start-1;i<list.masks.size();++i) {
                    if(out.size()>2400) {out+=op+" -list "+std::to_string(i+1);break;}
                    if(!list.masks[i].empty()) out+=std::to_string(i+1)+" "+list.masks[i]+"\n";
                }
                if(list.overflow) out+=jacce::irc::compose("128+ ",op,"\n");
                if(out.empty()) out="0";
                return true;
            }
            unsigned n=Jobs::number(args);
            if(n && n<=list.masks.size() && !list.masks[n-1].empty()) {
                out=string("-")+flag+" "+list.masks[n-1];
                if(prefix.size()+out.size()>510 || !send(prefix+out)) out="-";
            } else out="-";
            return true;
        }
        if(jacce::irc::oneOf(op,"/modelock\000/tlock\000")) {
            auto i=std::find_if(locks.begin(),locks.end(),[&](auto& l){return r.eq(l.room,room);});
            if(i==locks.end()) {
                if(locks.size()>=16) {out="/clearlock";return true;}
                locks.emplace_back();i=locks.end()-1;i->room=room;
            }
            if(op=="/tlock") {
                if(args=="off") {i->fixed=false;i->topic.clear();}
                else if(!args.empty() && args!="on") {i->topic=args;i->fixed=true;}
                else {out="/tlock #room <topic> | off";return true;}
                if(i->fixed && !send(jacce::irc::compose("TOPIC ",room," :",i->topic))) out="-";
            } else {
                if(args.size()<2 || (args[0]!='+' && args[0]!='-') ||
                   args.find_first_not_of("+-imnpst")!=args.npos) {out="/modelock #room +imnpst";return true;}
                if(!send(jacce::irc::compose("MODE ",room," ",args))) {out="-";return true;}
                i->modes=args;
            }
            i->changed=now;return true;
        }
        bool plain=jacce::irc::oneOf(op,"/ban\000/b\000/unban\000/ub\000");
        auto nick=word(args);
        if(plain && (nick.empty() || !args.empty() || nick.find_first_of("*!@?$")!=nick.npos)) return false;
        if(!token(nick) || nick.find_first_of(",!*?@")!=nick.npos || r.eq(nick,me)) {out="-";return true;}
        auto* member=r.get(room,nick,now,false);
        auto mask=member?hostMask(member->host,banType):string();
        if(mask.empty()) {out="/who "+room;return true;}
        const string mode="MODE "+room;
        string undo=jacce::irc::compose(mode," -b ",mask);
        if(plain) {
            if(!send(jacce::irc::oneOf(op,"/unban\000/ub\000")?undo:mode+" +b "+mask)) out="-";
            return true;
        }
        unsigned duration=0;
        if(jacce::irc::oneOf(op,"/tbk\000/tkb\000")) {
            duration=args.empty()?60:Jobs::number(word(args));
            if(!duration || duration>86400 || jobs.rows.size()>=12) {out="/timer";return true;}
        }
        auto kick=jacce::irc::compose("KICK ",room," ",nick," :")+(args.empty()?me:args);
        auto grant=r.hasMode(*member,'o')?mode+" -o+b "+nick+" "+mask:mode+" +b "+mask;
        if(kick.size()>510 || grant.size()>510) {out="-";return true;}
        if(!send(grant)) {out="-";return true;}
        if(duration) jobs.rows.push_back({"unban"+std::to_string(++jobs.serial),undo,now+duration*1000,0,1,false});
        if(!send(kick)) {out="-";return true;}
        if(jacce::irc::oneOf(op,"/bki\000/kbi\000")) ignore=mask;
        return true;
    }
    template<class Send>
    void watch(const Event& e,const string& me,Roster& r,uint32_t now,Send send) {
        if(e.past || e.sender.empty() || r.eq(e.sender,me) || !r.channel(e.target)) return;
        if(locks.empty() && words.empty() && denied.empty()) return;
        auto* self=r.get(e.target,me,now,false);
        if(!self || !r.isOp(*self)) return;
        if(e.kind=="join" && !denied.empty() && now-lastKick>=5000 &&
           std::find(denied.begin(),denied.end(),r.fold(e.sender))!=denied.end() &&
           token(e.sender) && e.sender.find_first_of("*!@?,.")==e.sender.npos) {
            lastKick=now;send(jacce::irc::compose("MODE ",e.target," +b ",e.sender,"!*@*"));return;
        }
        if(e.kind=="public" && now-lastKick>=5000) {
            auto* sender=r.get(e.target,e.sender,now,false);
            if(!sender || r.isOp(*sender)) return;
            for(auto& w:words) if((w.room=="*" || r.eq(e.target,w.room)) &&
                lower(e.payload).find(w.word)!=string::npos) {
                lastKick=now;send(jacce::irc::compose("KICK ",e.target," ",e.sender," :wordlist"));return;
            }
        }
        for(auto& l:locks) if(r.eq(l.room,e.target) && now-l.changed>=5000) {
            if(e.kind=="topic" && l.fixed && l.topic!=e.payload) {
                l.changed=now;send(jacce::irc::compose("TOPIC ",l.room," :",l.topic));
            } else if(e.kind=="mode" && !l.modes.empty() && !e.update.empty()) {
                auto args=Message(e.update).args;word(args);
                bool plus=true;
                for(char c:word(args)) {
                    if(c=='+' || c=='-') {plus=c=='+';continue;}
                    auto pos=l.modes.rfind(c);
                    if(pos==string::npos) continue;
                    auto sign=l.modes.find_last_of("+-",pos);
                    if(sign!=string::npos && plus!=(l.modes[sign]=='+')) {
                        l.changed=now;send(jacce::irc::compose("MODE ",l.room," ",l.modes));break;
                    }
                }
            }
        }
    }
};
}
