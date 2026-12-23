#pragma once
#include "IrcMatch.h"
#include "IrcRoster.h"
#include <cstdlib>

namespace jacce::irc {
// Each bucket has its own numbering, newest item first. Only the displayed
// text is retained. Never feed an incoming string through the slash parser.
struct Recall {
    // Keep search output out of subsequent searches. The caller takes a
    // snapshot lazily, so windows that never search need no second buffer.
    static bool search(const Roster& r,const string& log,string args,string& out) {
        unsigned count=4096,offset=0,limit=0,number=0;
        bool reverse=false;
        string pattern;
        auto numeric=[](const string& s) {
            return !s.empty() && s.size()<=6 && s.find_first_not_of("0123456789")==s.npos;
        };
        auto next=[&]() {
            if(args.empty() || args[0]!='"') return word(args);
            auto end=args.find('"',1);
            if(end==args.npos) {args.clear();return string();}
            string value=args.substr(1,end-1);args.erase(0,end+1);trim(args);return value;
        };
        while(!args.empty()) {
            auto arg=next(),key=lower(arg);
            if(key=="-reverse") reverse=true;
            else if(key=="-max") {
                auto n=next();if(!numeric(n)) return false;
                limit=std::atoi(n.c_str());
            } else if(key=="-literal") {
                if(!pattern.empty() || (pattern=next()).empty()) return false;
            } else if(jacce::irc::oneOf(key,"-\000-time\000-all\000")) continue;
            else if(numeric(arg)) {
                if(number==2) return false;
                (number++?offset:count)=std::atoi(arg.c_str());
            } else if(arg.empty() || arg[0]=='-') return false;
            else pattern+=(pattern.empty()?"":" ")+arg;
        }
        out.clear();
        if(log.empty() || !count) return true;
        // Walk from the newest line, without materialising a vector of rows.
        size_t end=log.size();
        auto previous=[&]() {
            auto pos=end?log.rfind('\n',end-1):string::npos;
            auto start=pos==string::npos?0:pos+1;
            end=pos;return start;
        };
        if(!reverse) while(offset && end!=string::npos) {previous();--offset;}
        if(end==string::npos) return true;
        size_t stop=end,begin=0;
        if(!reverse) for(unsigned i=0;i<count && end!=string::npos;++i) begin=previous();
        unsigned hits=0;
        for(unsigned i=0;i<count;++i) {
            size_t first,last;
            if(reverse) {
                if(end==string::npos) break;
                last=end;first=previous();
            } else {
                if(begin>stop) break;
                first=begin;last=std::min(log.find('\n',first),stop);begin=last+1;
            }
            auto line=log.substr(first,last-first);
            if(!pattern.empty() && !r.matches(jacce::irc::compose("*",pattern,"*"),line)) continue;
            if(hits++) out+='\n';
            out+=line;
            if(limit && hits>=limit) break;
        }
        return true;
    }
    struct Entry {string code,peer,text;};
    std::vector<Entry> rows;
    void save(string code,string peer,string text) {
        if(text.empty() || code.empty() || service(peer) || text.size()>720) return;
        for(auto& c:text) if((unsigned char)c<32) c=' ';
        trim(text);
        if(text.empty()) return;
        unsigned n=0;
        for(auto i=rows.begin();i!=rows.end();++i) if(i->code==code && ++n==6) {rows.erase(i);break;}
        if(rows.size()>=48) rows.pop_back();
        rows.insert(rows.begin(),{code,peer,text});
    }
    static std::vector<string> paste(const string& log,string range,const string& dest) {
        if(!token(dest) || service(dest) || dest.find_first_of("*?,=$")!=dest.npos) return {};
        auto number=[](const string& s)->unsigned {
            if(s.empty() || s.size()>4 || s.find_first_not_of("0123456789")!=s.npos) return 0;
            return std::atoi(s.c_str());
        };
        auto dash=range.find('-');
        unsigned start=range.empty()?1:number(range.substr(0,dash));
        unsigned stop=dash==range.npos?start:number(range.substr(dash+1));
        if(!start || stop<start || stop-start>=8) return {};
        std::vector<string> rows;
        size_t end=log.size();
        for(unsigned n=1;n<=stop;++n) {
            if(!end) return {};
            size_t pos=log.rfind('\n',end-1);
            if(n>=start) {
                auto text=log.substr(pos+1,end-(pos+1));
                if(!text.empty()) {
                    auto line=jacce::irc::compose("PRIVMSG ",dest," :",text);
                    if(line.size()>510 || line.find_first_of("\r\001")!=line.npos) return {};
                    rows.push_back(line);
                }
            }
            end=pos==log.npos?0:pos;
        }
        std::reverse(rows.begin(),rows.end());
        return rows;
    }
    void incoming(const Event& e,const string& me) {
        if(e.sender.empty() || lower(e.sender)==lower(me)) return;
        auto& k=e.kind;
        if(!e.target.empty() && e.target[0]=='=') {
            save("d",e.sender,e.text);
        } else if(jacce::irc::oneOf(k,"msgs\000notices\000ctcp-reply\000ctcp\000invites\000topic\000wallops\000332\000")) {
            string code=k=="msgs"?"m":k=="notices"?(e.source.find('!')==e.source.npos?"s":"n"):
                k=="ctcp-reply"?"cr":k=="ctcp"?"req":k=="invites"?"i":k=="wallops"?"w":"t";
            save(code,e.sender,e.text);
        }
    }
    void outgoing(const string& wire) {
        Message m(wire);
        auto args=m.args;
        auto target=word(args);
        if(m.verb=="privmsg" && token(target) && !service(target) && target.find(',')==target.npos) {
            if(m.body[0]==1) save("c",target,m.body);
            else if(target.find_first_of("#!&+")!=0) save("sm",target,m.body);
        } else if(m.verb=="notice") save(target[0]=='@'?"sw":"sn",target,m.body);
        else if(m.verb=="topic") save("st",target,m.body);
        else if(m.verb=="wallops") save("sw","*",m.body);
    }
    bool command(const string& verb,string args,const string& room,string& output,string& wire) const {
        string code;
        bool lookup=true;
        if(verb=="/wilm") code="m";
        else if(verb=="/wiln") code="n";
        else if(verb=="/wilc") code="c";
        else if(verb=="/wilcr") code="req";
        else lookup=false;
        bool list=verb=="/rel";
        string mode="msg",dest;
        if(!lookup) {
            static constexpr char verbs[]=" /rel /relc /relcr /relcrt /relct /reld /reldt /reli /relit /relm /relmt /reln /relnt /rels /relsd /relsdt /relsm /relsmt /relsn /relsnt /relst /relstt /relsw /relswt /relt /reltt /relw /relwt ";
            if(verb.size()<4 || !std::strstr(verbs,(jacce::irc::compose(" ",verb," ")).c_str())) return false;
            code=list?"m":verb.substr(4);
            if(code.back()=='t' && code!="t" && code!="st") {code.pop_back();mode="topic";}
        }
        unsigned index=0;
        while(!args.empty()) {
            auto field=word(args);
            if(field=="-list") list=true;
            else if(field=="-num") {
                auto n=word(args);
                if(n.size()!=1 || n[0]<'0' || n[0]>'5') {output="-num 0..5";return true;}
                index=n[0]-'0';
            } else if(jacce::irc::oneOf(field,"-notice\000-msg\000-wall\000-topic\000")) mode=field.substr(1);
            else if(!dest.empty() || field[0]=='-' || !token(field) || field.find(',')!=field.npos || service(field)) {
                output="-list | -num 0 | -msg | -notice | -wall | -topic";return true;
            } else dest=field;
        }
        unsigned pos=0;
        for(auto& entry:rows) if(entry.code==code) {
            auto n=pos++;
            if(list) {
                if(output.size()<3000) output+=std::to_string(n)+" "+entry.peer+" "+entry.text+"\n";
                continue;
            }
            if(n!=index) continue;
            if(lookup) {
                if(token(entry.peer)) wire=jacce::irc::compose("WHOIS ",entry.peer," ",entry.peer);
            } else if(dest.empty()) output=entry.text;
            else if(jacce::irc::oneOf(mode,"topic\000wall\000")) {
                if(dest=="*") dest=room;
                if(dest.find_first_of("#&+!")==0)
                    wire=(mode=="topic"?"TOPIC ":"NOTICE @")+dest+" :"+entry.text;
            } else wire=(mode=="notice"?"NOTICE ":"PRIVMSG ")+dest+" :"+entry.text;
            break;
        }
        if(wire.empty() && output.empty()) output="-";
        return true;
    }
};
}
