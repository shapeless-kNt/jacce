#pragma once
#include "IrcMatch.h"
#include "Irc.h"
#include <cstdint>
#include <cstdlib>
#include <type_traits>

namespace jacce::irc {
// Each instance belongs to one network. Capture the target at definition
// time so switching windows cannot redirect a command.
struct Jobs {
    struct Entry {
        string ref, wire;
        uint32_t due, period;
        unsigned count;
        bool queued;
        bool local=false;
        unsigned window=0;
    };
    std::vector<Entry> rows;
    unsigned serial=0;
    static unsigned number(const string& s) {
        if(s.empty() || s.size()>6 || s.find_first_not_of("0123456789")!=s.npos) return 0;
        return std::atoi(s.c_str());
    }
    static unsigned milliseconds(const string& s) {
        if(s.empty() || s.find_first_not_of("0123456789.")!=s.npos) return 0;
        auto dot=s.find('.');
        auto whole=s.substr(0,dot);
        if(whole.size()>6) return 0;
        unsigned value=number(whole)*1000u;
        if(dot!=s.npos) {
            auto fraction=s.substr(dot+1);
            if(fraction.size()>3 || fraction.find('.')!=fraction.npos) return 0;
            fraction.resize(3,'0');value+=number(fraction);
        }
        return value<=86400000u?value:0;
    }
    static string compile(string text,const string& target) {
        if(text.size()>1 && text.front()=='{' && text.back()=='}') text=text.substr(1,text.size()-2);
        if(text.empty()) return {};
        if(text.front()!='/') text="/"+text;
        auto wire=command(text,target);
        auto args=wire;
        auto op=lower(word(args));
        if(jacce::irc::oneOf(op,"privmsg\000notice\000")) {
            if(service(args)) return {};
        } else if(op!="names" && op!="who" && op!="whois" && op!="time" &&
                  op!="away" && op!="ison" && op!="topic" && op!="join" && op!="part") return {};
        if(op=="join" && args.find(' ')!=args.npos) return {};
        return wire.size()<=510 ? wire : string();
    }
    bool parse(bool queue,string args,const string& target,uint32_t now,string& output,unsigned window=0) {
        string ref,action;
        unsigned repeat=1;
        bool update=false,explicitCount=false;
        while(!args.empty() && (args[0]=='-' || (!queue && args[0]=='/'))) {
            auto opt=lower(word(args));
            opt[0]='-';
            if(!queue && (opt=="-repeat" || opt=="-rep")) {
                auto value=word(args);
                repeat=value=="*" || value=="-1"?0:number(value);
                if(!repeat && value!="*" && value!="-1") return false;
                explicitCount=true;
            }
            else if(!queue && (opt=="-refnum" || opt=="-ref")) {
                ref=lower(word(args));if(ref.empty()) return false;
            }
            else if(!queue && opt=="-update") update=true;
            else { action=opt; break; }
        }
        if(!queue && action=="-delete" && args.find(' ')!=args.npos) return false;
        if(queue || action=="-delete") ref=lower(word(args));
        if(!queue && action=="-delete" && ref=="all" &&
            std::none_of(rows.begin(),rows.end(),[](auto& e){return !e.queued && e.ref=="all";})) ref="*";
        if(ref.size()>24 || ref.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-*")!=ref.npos) return false;
        auto match=[&](const Entry& e){return queue==e.queued && (e.ref==ref || ref.empty() || ref=="*");};
        if(action=="-delete" || (queue && action=="-flush")) {
            if(ref.empty()) return false;
            unsigned n=number(args),seen=0;
            if(queue && action=="-delete" && !n) return false;
            rows.erase(std::remove_if(rows.begin(),rows.end(),[&](const Entry& e){
                return match(e) && (!n || ++seen==n);
            }),rows.end());
            return true;
        }
        if(queue && action=="-do") {
            if(ref.empty()) return false;
            unsigned i=0;
            for(auto& row:rows) if(match(row)) {
                row.queued=false; row.due=now+500*i++; row.ref=std::to_string(++serial);
            }
            return i!=0;
        }
        if(jacce::irc::oneOf(action,"-show\000-list\000") || (!update && action.empty() && args.empty())) {
            for(const auto& e:rows) if(match(e)) output+=jacce::irc::compose(e.ref," ",e.wire,"\n");
            if(output.empty()) output="-";
            return true;
        }
        if(!action.empty() || repeat>99 || (!update && rows.size()>=12) || ref=="*") return false;
        auto existing=std::find_if(rows.begin(),rows.end(),match);
        if(update && (ref.empty() || existing==rows.end() || !existing->period)) return false;
        if(!queue && !update && !ref.empty() && existing!=rows.end()) return false;
        if(queue && ref.empty()) return false;
        bool keepTime=update && args.empty();
        unsigned period=queue?0:keepTime?existing->period:milliseconds(word(args));
        if(!queue && !period) return false;
        if(update && !explicitCount) repeat=existing->count;
        bool keepBody=update && args.empty();
        if(args.size()>1 && args.front()=='{' && args.back()=='}') args=args.substr(1,args.size()-2);
        auto text=args;
        auto op=lower(word(text));
        bool local=keepBody?existing->local:jacce::irc::oneOf(op,"echo\000/echo\000");
        auto wire=keepBody?existing->wire:local?text:compile(args,target);
        if(wire.empty() || wire.size()>510 || wire.find_first_of("\r\n\0",0,3)!=wire.npos) return false;
        // A repeating network command must remain finite and rate-limited.
        if(!local && (!repeat || (repeat>1 && period<1000))) return false;
        if(local && !repeat && period<100) return false;
        if(ref.empty()) do {ref=std::to_string(++serial);} while(std::any_of(rows.begin(),rows.end(),match));
        Entry entry{ref,wire,keepTime?existing->due:now+period,period,repeat,queue,local,
                    keepBody?existing->window:window};
        if(update) *existing=std::move(entry);
        else rows.push_back(std::move(entry));
        return true;
    }
    template<class Send>
    bool run(uint32_t now,Send send) {return run(now,send,[](const string&){});}
    template<class Send,class Echo>
    bool run(uint32_t now,Send send,Echo echo) {
        for(auto it=rows.begin();it!=rows.end();++it) {
            if(it->queued || int32_t(now-it->due)<0) continue;
            bool ok=true;
            if(it->local) {
                if constexpr(std::is_invocable_v<Echo,const string&,unsigned>) echo(it->wire,it->window);
                else echo(it->wire);
            } else ok=send(it->wire);
            if(!ok || (it->count && --it->count==0)) rows.erase(it);
            else {
                it->due=now+it->period;
                // A fast recurring local timer must not starve other due jobs.
                std::rotate(it,it+1,rows.end());
            }
            return ok;
        }
        return true;
    }
};
}
