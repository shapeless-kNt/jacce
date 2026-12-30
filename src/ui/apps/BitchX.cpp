#include "../IrcMatch.h"
#include "../ChatDrafts.h"
#include "Apps.h"
#include "../RetryWindow.h"
#include "Banner.h"
#include "TerminalInput.h"
#include "../IrcHooks.h"
#include "../IrcDisplay.h"
#include "../IrcChannel.h"
#include "../IrcSettings.h"
#include "../IrcRecall.h"
#include "../I18n.h"
#include "../Shell.h"
#include "../Theme.h"
#include "../Text.h"
#include "../Widgets.h"

namespace jacce::ui::apps {
namespace {
using std::string;
class BitchX final : public PagedApp {
    struct Window {
        string target, log, draft, question, name;
        unsigned serial=0;
        bool detached=false;
        bool searching=false;
        string lastlog;
        bool oneChar=false;
        irc::Display::Window display;
        unsigned unread=0, network=0;
        int scroll=-1;
        chatdraft::Snapshot snapshot;
    };
    irc::Roster roster[irc::networks];
    irc::Jobs jobs[irc::networks];
    irc::Settings library[irc::networks];
    irc::Config cfg;
    unsigned serverPort[irc::networks]={};
    struct Context {const BitchX* app=nullptr;unsigned id=0;} contexts[irc::networks];
    static string lookup(const void* ptr,const string& name,string args,const string& room) {
        const auto& ctx=*static_cast<const Context*>(ptr);
        const auto& app=*ctx.app;unsigned id=ctx.id;
        const auto& r=app.roster[id];
        if(name=="uptime") {
            unsigned seconds=(lv_tick_get()-app.started)/1000;
            return std::to_string(seconds/86400)+"d "+std::to_string(seconds/3600%24)+"h "+
                   std::to_string(seconds/60%60)+"m "+std::to_string(seconds%60)+"s";
        }
        if(name=="isdisplaying") return app.output && !lv_obj_has_flag(app.output,LV_OBJ_FLAG_HIDDEN)?"1":"0";
        if(name=="ajoinitem") {
            int index=irc::Variables::integer(args,-2);
            const auto& rooms=app.profile[id].rooms;
            string result;
            for(unsigned i=0;i<rooms.size();++i) if(index==-1 || int(i)==index)
                result+=(result.empty()?"":",")+rooms[i]+" <none>";
            return result;
        }
        if(name=="banwords") {
            string channel=args.empty()?room:irc::word(args),list;
            for(auto& rule:app.channels[id].words) if(r.matches(rule.room,channel))
                list+=(list.empty()?"":" ")+rule.word;
            return list;
        }
        if(name=="getset") {
            auto key=irc::lower(args);
            if(key=="num_of_whowas") return std::to_string(app.profile[id].numWhowas);
            if(key=="nick_completion_type") return std::to_string(app.profile[id].matchType);
            if(key=="auto_response") return app.profile[id].response?"ON":"OFF";
            return {};
        }
        if(jacce::irc::oneOf(name,"currchans\000iscurchan\000")) {
            bool check=name=="iscurchan";
            int server=check?int(id):args.empty()?-2:irc::Variables::integer(args,-3);
            if(server==-1) server=id;
            string result;
            for(auto& w:app.windows) {
                if(server!=-2 && server!=int(w.network)) continue;
                if(!app.roster[w.network].channel(w.target)) continue;
                if(check && r.eq(w.target,args)) return "1";
                if(!check) result+=(result.empty()?"\"":" \"")+std::to_string(w.network)+" "+w.target+"\"";
            }
            return check?"0":result;
        }
        if(name=="servernum") return std::to_string(id);
        if(jacce::irc::oneOf(name,"servername\000serverport\000isconnected\000") ||
           (name=="isaway" && (args.empty() || args.find_first_not_of("0123456789")==args.npos))) {
            int n=args.empty()?int(id):irc::Variables::integer(args,-1);
            if(n<0 || unsigned(n)>=irc::networks || app.servers[n].empty()) return name=="isconnected"?"0":"";
            if(name=="isconnected") return !app.closed[n] && !app.firstWelcome[n]?"1":"0";
            if(name=="isaway") return app.profile[n].away?"1":"0";
            return name=="servername"?app.servers[n]:std::to_string(app.serverPort[n]);
        }
        if(jacce::irc::oneOf(name,"myservers\000winrefs\000")) {
            string out;
            for(unsigned i=0;i<(name=="winrefs"?app.windows.size():irc::networks);++i) {
                if(name=="myservers" && (app.servers[i].empty() || app.closed[i])) continue;
                out+=(out.empty()?"":" ")+(name=="winrefs"?std::to_string(i+1):app.servers[i]);
            }
            return out;
        }
        if(jacce::irc::oneOf(name,"istimer\000timerexists\000")) {
            for(auto& task:app.jobs[id].rows) if(!task.queued && r.eq(task.ref,args)) return "1";
            return "0";
        }
        if(jacce::irc::oneOf(name,"igmask\000rigmask\000igtype\000rigtype\000"))
            return app.profile[id].ignoreLookup(r,name,args,lv_tick_get());
        if(name=="isignored") {
            for(auto& rule:app.profile[id].rules)
                if((!rule.ttl || lv_tick_get()-rule.start<rule.ttl) && r.matches(rule.pattern,args)) return "1";
            return "0";
        }
        if(jacce::irc::oneOf(name,"winnum\000winserv\000winvisible\000winchan\000winnam\000winlen\000winsize\000chanwin\000chanwindow\000querywin\000")) {
            auto ref=irc::Variables::integer(args,-1);
            bool target=jacce::irc::oneOf(name,"chanwin\000chanwindow\000querywin\000");
            for(unsigned i=0;i<app.windows.size();++i) {
                auto& w=app.windows[i];
                if(target) {
                    if(w.network!=id || w.target.empty() || (name=="querywin")==r.channel(w.target) ||
                       !r.eq(w.target,args.empty()?room:args)) continue;
                } else if(args.empty() || args=="0") {if(i!=app.current) continue;}
                else if(int(i+1)!=ref && !r.eq(app.titleOf(i),args)) continue;
                if(name=="winserv") return std::to_string(w.network);
                if(name=="winnam") return w.name;
                if(jacce::irc::oneOf(name,"winlen\000winsize\000")) {
                    if(!app.output || !app.body_) return {};
                    int height=lv_font_get_line_height(lv_obj_get_style_text_font(app.output,LV_PART_MAIN));
                    int gap=lv_obj_get_style_text_line_space(app.output,LV_PART_MAIN);
                    return std::to_string(std::max(0,(lv_obj_get_content_height(app.body_)+gap)/std::max(1,height+gap)));
                }
                if(name=="winvisible") return i==app.current?"1":"0";
                if(name=="winchan") return app.roster[w.network].channel(w.target)?w.target:"";
                return std::to_string(i+1);
            }
            return jacce::irc::oneOf(name,"winchan\000winnam\000winsize\000")?"":name=="winvisible"?"0":"-1";
        }
        return irc::Roster::lookup(&r,name,std::move(args),room);
    }
    unsigned passwordField=0,composeKey=0;
    string sedTarget,packTarget;
    unsigned packNetwork=0;
    string autoRoom[irc::networks];
    bool closed[irc::networks]{};
    irc::Config resume[irc::networks];
    RetryWindow retry[irc::networks];
    bool wanted[irc::networks]{};
    void privateDrafts(unsigned id,bool keep) {
        if(servers[id].empty()) return;
        for(unsigned i=0;i<windows.size();++i) {
            auto& w=windows[i];
            if(w.network!=id || w.detached || !w.question.empty() || w.oneChar ||
               (i==current && passwordField) || !chatdraft::ircMessage(w.target,w.draft)) continue;
            if(keep) w.snapshot.keep(shell::model(),chatdraft::key('1',servers[id]+":"+std::to_string(serverPort[id])+" "+w.target),w.draft);
            else w.snapshot.resume(shell::model(),w.draft);
        }
    }
    void forget(unsigned id){
        privateDrafts(id,true);
        wanted[id]=false;retry[id].reset();resume[id].forget();resume[id]={};
    }
    std::vector<Window> windows;
    unsigned current=0,previous=0;
    unsigned nextSerial=0;
    std::vector<unsigned> windowStack;
    unsigned bySerial(unsigned serial) const {
        for(unsigned i=0;i<windows.size();++i) if(windows[i].serial==serial) return i;
        return windows.size();
    }
    string servers[irc::networks];
    irc::ChannelTools channels[irc::networks];
    irc::Display display[irc::networks];
    irc::Hooks hooks[irc::networks];
    irc::Recall recalls[irc::networks];
    irc::Profile profile[irc::networks];
    bool firstWelcome[irc::networks]{};
    std::vector<std::pair<string,string>> macros[irc::networks];
    NickCompletion completion;
    irc::Variables vars[irc::networks];
    struct Saved {string kind,name,value;};
    std::vector<Saved> stack[irc::networks];
    string nicknames[irc::networks];
    std::vector<string> history[irc::networks];
    // Keep only commands with non-secret arguments. Never log /raw, service
    // authentication, aliases, messages, channel keys or passwords here.
    void remember(unsigned id,const string& verb,const string& args) {
        if(verb.size()<2 || verb[0]!='/' || verb.find(' ')!=string::npos) return;
        static constexpr char safe[]=" /names /who /whois /whowas /window /next /prev /time /list /help /version /motd /uptime /chathistory /notify /query /ping /ver /ison ";
        if(!std::strstr(safe,(jacce::irc::compose(" ",verb," ")).c_str())) return;
        auto& rows=history[id];
        string item=verb+(args.empty()?"":" "+args);
        if(item.size()>100 || (!rows.empty() && rows.back()==item)) return;
        if(rows.size()>=24) rows.erase(rows.begin());
        rows.push_back(item);
    }
    string lastSender[irc::networks];
    unsigned network() const { return windows[current].network; }
    string titleOf(unsigned i) const {
        const auto& w=windows[i];
        if(!w.name.empty()) return w.name;
        if(w.detached) return "BitchX";
        return w.target.empty()?(servers[w.network].empty()?"BitchX":servers[w.network]):w.target;
    }
    lv_obj_t *input=nullptr, *output=nullptr, *jump=nullptr, *status=nullptr;
    lv_obj_t* bannerImage=nullptr;
    bool bottom=false;
    uint32_t started=0;

    unsigned window(const string& target,unsigned id) {
        for(unsigned i=0;i<windows.size();++i)
            if(!windows[i].detached && windows[i].network==id && roster[id].eq(windows[i].target,target)) return i;
        if(windows.size()>=16) return 16;
        windows.emplace_back();
        windows.back().serial=++nextSerial;
        windows.back().target=target;
        windows.back().network=id;
        return windows.size()-1;
    }
    static void appendLog(string& log,const string& line) {
        if(!log.empty()) log+='\n';
        log+=line;
        if(log.size()>4096) {
            auto pos=log.find('\n',log.size()-4097);
            log.erase(0,pos==string::npos?log.size():pos+1);
        }
    }
    void append(unsigned i,const string& line) {
        auto& w=windows[i];
        if(i!=current && w.display.notify) ++w.unread;
        auto folded=text::foldForFont(line);
        appendLog(w.log,folded);
        if(w.searching) appendLog(w.lastlog,folded);
    }
    void render(bool follow) {
        if(!input||!body_||!output)return;
        auto& w=windows[current];
        string title="["+std::to_string(current+1)+"] "+titleOf(current);
        if(!w.display.status.empty()) {
            auto custom=vars[network()].expand(w.display.status,"",titleOf(current),nicknames[network()],false);
            if(!custom.empty()) title=std::move(custom);
        }
        if(!servers[0].empty() && !servers[1].empty()) title=std::to_string(network()+1)+"/"+title;
        unsigned unread=0;
        for(auto& win:windows) unread+=win.unread;
        if(unread) title="+"+std::to_string(unread)+" "+title;
        lv_label_set_text(status,title.c_str());
        if(w.log!=lv_label_get_text(output)) lv_label_set_text(output,w.log.c_str());
        if(bannerImage) {
            if(servers[0].empty() && servers[1].empty()) lv_obj_clear_flag(bannerImage,LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(bannerImage,LV_OBJ_FLAG_HIDDEN);
        }
        if(follow) w::scrollEnd(body_);
    }
    void select(unsigned n) {
        composeKey=0;
        if(n>=windows.size()||!input) return;
        if(!passwordField) windows[current].draft=lv_textarea_get_text(input);
        if(current!=n) {
            previous=windows[current].serial;
            windows[current].scroll=lv_obj_get_scroll_bottom(body_)>2?lv_obj_get_scroll_y(body_):-1;
        }
        completion={}; current=n;
        windows[n].unread=0;
        lv_textarea_set_text(input,windows[n].draft.c_str());
        auto y=windows[n].scroll;
        render(y<0);
        if(y>=0) {
            lv_obj_update_layout(body_);
            lv_obj_scroll_to_y(body_,y,LV_ANIM_OFF);
        }
        lv_group_focus_obj(input);
    }
    static bool transmit(unsigned id,const string& text) {return shell::backend().ircSend(id,text);}
    void print(const string& text) { append(current,text); render(true); }
    // One conversion path for all literal help and diagnostic messages.
    __attribute__((noinline)) void print(const char* text) {print(string(text));}
    void menu() {
        string lines;
        for(unsigned i=0;i<windows.size();++i) {
            const auto& w=windows[i];
            lines+="["+std::to_string(i+1)+"] "+titleOf(i);
            if(w.unread) lines+=" ("+std::to_string(w.unread)+")";
            lines+="\n";
        }
        print(lines+"/window N");
    }
    void welcome() {
        windows.clear(); current=window("",0);
        append(current,"*** BitchX  /help  /quit\n/server irc.ircnet.com 6667 nick #room\n"+string(TR("Plain IRC by default. Use +host for TLS.")));
    }
    void connect(string args) {
        const auto id=network();
        irc::Config next=cfg;
        next.network=servers[id].empty() || closed[id]?id:1-id;
        next.host=irc::word(args);
        if(next.host[0]=='+') { next.tls=true; next.host.erase(0,1); }
        auto service=irc::word(args);
        if(service[0]=='+') { next.tls=true; service.erase(0,1); }
        if(service.empty()) next.port=next.tls?6697:6667;
        else next.port=service.size()<=5 && service.find_first_not_of("0123456789")==service.npos?std::atoi(service.c_str()):0;
        if(!args.empty()) next.nick=irc::word(args);
        if(!args.empty()) next.channel=irc::word(args);
        next.normalize();
        if(!args.empty()) { print("/server host [port] [nick] [#room]"); return; }
        if(!irc::token(next.host) || next.host.size()>253) { print(TR("Invalid server")); return; }
        if(next.port<=0 || next.port>65535) { print(TR("Invalid port")); return; }
        if(!next.validNick()) { print("/nick <nick>"); return; }
        if(!next.validRoom()) { print("/join #room"); return; }
        if(!next.valid()) { print(TR("SASL and server passwords require TLS.")); return; }
        if((!servers[next.network].empty() && !closed[next.network]) || (next.network!=id && windows.size()>=16)) { print("/disconnect"); return; }
        if(!shell::backend().ircStart(next)) {
            using E=irc::StartError;
            auto e=shell::backend().ircStartError();
            print(e==E::Disabled?TR("Enable Wi-Fi or LTE data in Connections."):
                  e==E::Silence?TR("Radio silence is active. Change it in Privacy."):
                  e==E::Busy?TR("Busy; try again"):e==E::Active?TR("IRC connection still busy. Try again shortly."):
                  TR("Network unavailable"));
            return;
        }
        forget(next.network);
        resume[next.network]=next;
        wanted[next.network]=true;
        if(closed[next.network]) {
            // A new connection can have different users and channels even
            // when the same slot is reused. Drop the old session completely.
            auto sid=next.network;
            windows.erase(std::remove_if(windows.begin(),windows.end(),[sid](const Window& w){return w.network==sid;}),windows.end());
            current=window("",sid);
            library[sid]={};profile[sid]={}; display[sid]={};hooks[sid]={};channels[sid]={}; stack[sid].clear();vars[sid]={}; macros[sid].clear();
            history[sid].clear(); lastSender[sid].clear(); jobs[sid].rows.clear();
            closed[sid]=false;
        }
        cfg.forget(); cfg.account.clear(); cfg.nick=next.nick; cfg.channel.clear();
        recalls[next.network]={};
        firstWelcome[next.network]=true;
        roster[next.network]={};
        nicknames[next.network]=next.nick;
        servers[next.network]=next.host;serverPort[next.network]=next.port;
        autoRoom[next.network]=next.channel;
        auto n=window("",next.network);
        select(n);
        print("*** "+string(TR("Connecting"))+" "+next.host+" "+std::to_string(next.port)+(next.tls?" TLS":" TCP"));
    }
    void submit() {
        string line=lv_textarea_get_text(input);
        if(passwordField) {
            lv_textarea_set_text(input,"");
            lv_textarea_set_password_mode(input,false);
            if(passwordField==4) {
                string cmd=packTarget+line;
                if(packTarget[0]=='P') cmd+='\001';
                bool ok=network()==packNetwork && !line.empty() && line.size()<=64 &&
                    line.find_first_of(" \t\r\n\001")==line.npos && transmit(packNetwork,cmd);
                irc::wipe(cmd);irc::wipe(line);passwordField=0;packTarget.clear();
                if(!ok) print(TR("Not sent"));
                return;
            }
            if(passwordField==3) {
                string cmd=jacce::irc::compose("/bx sed ",sedTarget," ",line);
                bool ok=shell::backend().ircSend(network(),cmd);
                irc::wipe(cmd);irc::wipe(line);passwordField=0;
                print(ok?"SED "+sedTarget:TR("Not sent"));sedTarget.clear();return;
            }
            if(passwordField==1) { cfg.password=line; if(line.empty()) cfg.account.clear(); }
            else cfg.serverPass=line;
            passwordField=0;
            irc::wipe(line);
            print("/server +host 6697");
            return;
        }
        if(line.empty()) return;
        if(line[0]=='/') irc::trim(line);
        string args=line;
        string verb=irc::lower(irc::word(args));
        const auto id=network();
        contexts[id]={this,id};
        vars[id].context=&contexts[id];vars[id].lookup=lookup;

        auto runBlock=[&](const string& code,const string& params) {
            irc::Script script(vars[id],params,windows[current].target,nicknames[id]);
            script.macros=&macros[id];
            script.trace=" "+verb;
            if(!script.block(code) || script.flow==irc::Script::Break || script.flow==irc::Script::Continue) {print(TR("Invalid command. Try /help."));return;}
            lv_textarea_set_text(input,""); windows[current].draft.clear();
            if(jobs[id].rows.size()+std::count_if(script.actions.begin(),script.actions.end(),
                [](auto& a){return a.ms!=0;})>12) {print("/timer");return;}
            vars[id]=std::move(script.globals);
            for(const auto& action:script.actions) {
                if(action.ms) jobs[id].rows.push_back({std::to_string(++jobs[id].serial),action.text,
                    lv_tick_get()+action.ms,0,1,false,action.echo});
                else if(action.echo) append(current,action.text);
                else if(!transmit(id,action.text)) {print(TR("Not sent"));return;}
            }
            render(true);
        };
        if(!windows[current].question.empty()) {
            auto code=std::move(windows[current].question);
            windows[current].question.clear();windows[current].oneChar=false;
            lv_textarea_set_text(input,"");
            if(line!="/cancel") runBlock(code,line);
            return;
        }
        if(verb=="/#" || verb=="/:") {lv_textarea_set_text(input,"");return;}
        auto& files=library[id];
        if(verb=="/stub") {
            if(!files.define(args)) {print("/stub alias|assign name file.irc");return;}
            lv_textarea_set_text(input,"");return;
        }
        if(verb=="/more") {
            if(!args.empty()) {
                if(!irc::Settings::validFiles(args)) {print("/more file.txt");return;}
                files.page=irc::word(args);files.following=args;files.offset=0;
            }
            string text;
            if(!shell::backend().ircText(files.page,files.offset,text)) {print("/more file.txt");return;}
            size_t end=0;
            for(int n=0;n<8 && end<text.size();++n) {
                auto i=text.find('\n',end);
                end=i==text.npos?text.size():i+1;
                if(end>=600) break;
            }
            if(end>800) {end=800;while(end && (text[end]&0xc0)==0x80) --end;}
            if(!end) {print("-");return;}
            files.offset+=end;
            if(end==text.size()) {files.page=irc::word(files.following);files.offset=0;}
            auto page=text.substr(0,end);
            page.erase(std::remove(page.begin(),page.end(),'\r'),page.end());
            lv_textarea_set_text(input,"");print(page+(files.page.empty()?"":"\n/more"));return;
        }
        for(auto i=files.stubs.begin();i!=files.stubs.end();) {
            if(i->kind=="alias"?verb!="/"+i->name:irc::lower(line).find("$"+i->name)==line.npos) {++i;continue;}
            if(!irc::Settings::resolve(*i,[](const string& file,string& text){
                return shell::backend().ircText(file,0,text);
            },vars[id],macros[id])) {
                print(jacce::irc::compose("/stub ",i->name," ",i->file));return;
            }
            i=files.stubs.erase(i);
        }
        remember(id,verb,args);
        if(jacce::irc::oneOf(verb,"/input\000/input_char\000")) {
            if(args[0]!='"') return;
            size_t end=args.find('"',1);
            if(end==string::npos) return;
            string prompt=args.substr(1,end-1),body;
            args.erase(0,end+1);
            if(!irc::Script::group(args,body) || !args.empty() || body.empty()) return;
            windows[current].question=body;
            windows[current].oneChar=verb=="/input_char";
            lv_textarea_set_text(input,"");print(prompt+" [/cancel]");return;
        }
        if(jacce::irc::oneOf(verb,"/call\000/foreach\000/for\000/do\000/while\000/until\000/switch\000") ||
           verb=="/@" || jacce::irc::oneOf(verb,"/push\000/pop\000/shift\000/unshift\000/if\000/unless\000/repeat\000/fe\000/fec\000")) {
            runBlock(line,""); return;
        }
        auto& aliases=macros[id];
        if(!verb.empty() && verb[0]=='/') for(const auto& a:aliases) {
            if(verb!="/"+a.first) continue;
            if(profile[id].traceAlias) append(current,"*** ALIAS "+a.first);
            if(a.second[0]=='{') {
                auto source=a.second;
                string body;
                if(!irc::Script::group(source,body) || !source.empty()) print(TR("Invalid command. Try /help."));
                else runBlock(body,args);
                return;
            }
            irc::Script expansion(vars[id],args,windows[current].target,nicknames[id]);
            expansion.macros=&aliases;
            line=a.second;
            if(!expansion.expand(line,true) || line.empty()) {print(TR("Invalid command. Try /help."));return;}
            vars[id]=std::move(expansion.globals);
            args=line;
            verb=irc::lower(irc::word(args));
            break;
        }
        auto clear=[&]{ lv_textarea_set_text(input,""); windows[current].draft.clear(); };
        const auto& destWindow=windows[current].target;
        if(jacce::irc::oneOf(verb,"/newnick\000/newuser\000")) {
            irc::Config next;
            next.nick=nicknames[id].empty()?cfg.nick:nicknames[id];
            if(!next.identity(args,verb=="/newnick")) {print("/newnick nick user [name] | /newuser user [name]");return;}
            if(servers[id].empty() || closed[id]) {
                cfg.username=next.username; cfg.nick=next.nick;
                if(!next.realname.empty()) cfg.realname=next.realname;
            } else if(!transmit(id,"/bx "+verb.substr(1)+" "+args)) {print(TR("Not sent"));return;}
            clear();print(jacce::irc::compose(next.nick," / ",next.username));return;
        }
        if(verb=="/ov") {
            auto& view=display[id].oper;
            if(args=="off") {view=false;clear();print("/ov off");return;}
            if(args.empty()) {clear();print(view?"/ov on":"/ov off");return;}
            if(args!="on" && args!="on hide" && args!="hide") {print("/ov on [hide] | off");return;}
            unsigned w=window("*oper*",id);
            if(w>=windows.size()) {print("/close");return;}
            clear();view=true;windows[w].display.notify=args=="on";
            if(args=="on") select(w);
            else print("/ov on hide");
            return;
        }
        if(verb=="/usershow") verb="/userinfo";
        if(jacce::irc::oneOf(verb,"/wait\000/flush\000")) {
            if(args.compare(0,3,"-c ")==0) args.erase(0,3);
            auto request=irc::Jobs::compile(args,destWindow);
            if(verb=="/wait" && !args.empty() && request.empty()) {print(TR("Invalid command. Try /help."));return;}
            if(transmit(id,verb=="/wait"?"/bx wait "+request:"/bx flush")) clear();
            else print(TR("Not sent"));
            return;
        }
        if(verb=="/oops") {
            if(!irc::token(args) || args.find_first_of(",!*?@#&+")==0 || args.find(',')!=args.npos || irc::service(args)) return;
            for(auto& row:recalls[id].rows) if(row.code=="sm") {
                auto msg=jacce::irc::compose("PRIVMSG ",args," :",row.text);
                if(msg.size()<=510 && transmit(id,jacce::irc::compose("PRIVMSG ",row.peer," :Oops, wrong recipient.")) &&
                   transmit(id,msg)) clear();
                else print(TR("Not sent"));
                return;
            }
            print(TR("No messages yet."));return;
        }
        if(jacce::irc::oneOf(verb,"/msay\000/mtopic\000")) {
            if(args.empty()) return;
            string rooms;
            for(auto& member:roster[id].people) {
                if(!roster[id].eq(member.nick,nicknames[id]) || (verb=="/mtopic" && member.rank.find_first_of("@~&")==member.rank.npos)) continue;
                if(verb=="/mtopic") {
                    if(!transmit(id,jacce::irc::compose("TOPIC ",member.room," :",args))) {print(TR("Not sent"));return;}
                }
                rooms+=(rooms.empty()?"":",")+member.room;
            }
            if(rooms.empty() || (verb=="/msay" && !transmit(id,jacce::irc::compose("PRIVMSG ",rooms," :",args)))) print(TR("Not sent"));
            else clear();
            return;
        }
        if(jacce::irc::oneOf(verb,"/msg\000/m\000/notice\000/xtra\000/privmsg\000")) {
            auto text=args;
            auto dest=irc::word(text);
            if(dest==".") {
                dest.clear();
                for(auto& row:recalls[id].rows) if(row.code=="sm") {dest=row.peer;break;}
            } else if(dest==",") dest=lastSender[id];
            else if(dest=="*") dest=roster[id].channel(destWindow)?destWindow:"";
            if(!irc::token(dest)) {print(TR("Not sent"));return;}
            args=jacce::irc::compose(dest," ",text);line=jacce::irc::compose(verb," ",args);
        }
        if(verb=="/cdcc" && (irc::lower(args.substr(0,7))=="secure " || irc::lower(args.substr(0,8))=="request ")) {
            clear();
            bool remote=irc::lower(irc::word(args))=="request";
            auto peer=remote?irc::word(args):string();
            auto num=irc::word(args);
            if(num[0]=='#') num.erase(0,1);
            if(num.empty() || num.size()>5 || num.find_first_not_of("0123456789")!=num.npos ||
               !std::atoi(num.c_str()) || std::atoi(num.c_str())>65535 || (!remote && !args.empty())) {
                irc::wipe(args);irc::wipe(line);print("/cdcc secure #N");return;
            }
            if(remote) {
                if(args.empty()) args="SEND";
                for(auto& c:args) if(c>='a' && c<='z') c+='A'-'a';
                if(!irc::token(peer) || peer.size()>64 || roster[id].channel(peer) ||
                   peer.find_first_of(",#!&+*?@%$:\001")!=peer.npos ||
                   (args!="SEND" && args!="TSEND" && args!="RESEND" && args!="TRESEND" && args!="RESUME")) {
                    print("/cdcc request nick #N [SEND]");return;
                }
                packTarget="PRIVMSG "+peer+" :\001CDCC "+args+" #"+num+" ";
                print(jacce::irc::compose("CDCC > ",peer," #",num," | IRC / CTCP"));
            } else packTarget=jacce::irc::compose("/bx pack ",num," ");
            packNetwork=id;passwordField=4;
            lv_textarea_set_password_mode(input,true);
            print(TR("Password"));return;
        }
        if(verb=="/encrypt") {
            clear();
            if(args.empty()) {
                if(!transmit(id,"/bx sed ")) print(TR("Not sent"));
                return;
            }
            auto target=irc::word(args);
            if(args=="-key") {
                sedTarget=target;passwordField=3;
                lv_textarea_set_password_mode(input,true);
                print(TR("Password"));return;
            }
            string cmd=jacce::irc::compose("/bx sed ",target," ",args);
            bool ok=transmit(id,cmd);
            print(ok?"SED "+target+(args.empty()?" OFF":" ON"):TR("Not sent"));
            irc::wipe(cmd);irc::wipe(line);irc::wipe(args);return;
        }
        if(jacce::irc::oneOf(verb,"/dns\000/nslookup\000")) {
            if(verb=="/dns") for(auto& row:roster[id].people) if(roster[id].eq(row.nick,args)) {
                auto at=row.host.find('@');
                if(at==row.host.npos) continue;
                args=row.host.substr(at+1);break;
            }
            if(args.empty() || args.size()>253 ||
               args.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.:")!=args.npos) {
                print("/dns nick | /nslookup host");return;
            }
            if(transmit(id,"/bx dns "+args)) clear();else print(TR("Not sent"));
            return;
        }
        if(verb=="/sping") {
            if(transmit(id,"/bx sping "+args)) clear(); else print(TR("Not sent"));
            return;
        }
        if(jacce::irc::oneOf(verb,"/notify\000/unnotify\000/orignick\000/userinfo\000/ping\000/p\000/uping\000") || (verb=="/set" && args.substr(0,5)=="ctcp ")) {
            string cmd=verb=="/set"?args:verb=="/userinfo"?"info "+args:verb=="/orignick"?"orignick "+args:
                verb=="/notify"?"notify "+args:verb=="/unnotify"?"notify -"+args:"ping "+args;
            if(transmit(id,"/bx "+cmd)) clear(); else print(TR("Not sent"));
            return;
        }
        if(verb=="/whox") {
            auto room=args.empty()?destWindow:args;
            if(!roster[id].channel(room) || !irc::token(room) || room.find(',')!=room.npos ||
               !transmit(id,"WHO "+room+(roster[id].whox?" %tcuhsnfar,427":""))) print(TR("Not sent"));
            else clear();
            return;
        }
        if(jacce::irc::oneOf(verb,"/ctoggle\000/cdcc\000/clink\000/cwho\000/cwhom\000/cboot\000/cmsg\000/csay\000")) {args=verb.substr(1)+" "+args;verb="/dcc";}
        if(jacce::irc::oneOf(verb,"/ds\000/offers\000")) {verb="/dcc";args="list";}
        if(verb=="/nochat") verb="/dcx";
        if(verb=="/dme" && destWindow[0]!='=') { print("/query =nick"); return; }
        if(jacce::irc::oneOf(verb,"/dcc\000/chat\000/dc\000/dca\000/dcg\000/dcs\000/dcx\000") ||
           (destWindow[0]=='=' && (jacce::irc::oneOf(verb,"/me\000/dme\000"))) ||
           (destWindow[0]=='=' && line[0]!='/') ||
           ((jacce::irc::oneOf(verb,"/msg\000/m\000")) && args[0]=='=')) {
            string cmd;
            if(verb=="/dcc") cmd=args;
            else if(verb=="/chat") cmd="chat "+args;
            else if(jacce::irc::oneOf(verb,"/dc\000/dca\000")) cmd="close";
            else if(jacce::irc::oneOf(verb,"/dcg\000/dcs\000/dcx\000")) cmd=verb.substr(1)+" "+args;
            else if(jacce::irc::oneOf(verb,"/me\000/dme\000")) cmd="action "+destWindow.substr(1)+" "+args;
            else if(line[0]=='/') cmd="msg "+args.substr(1);
            else cmd="msg "+destWindow.substr(1)+" "+line;
            if(!transmit(id,"/dcc "+cmd)) {print(TR("Not sent"));return;}
            if(cmd.substr(0,4)=="msg ") {
                auto body=cmd.substr(4);
                auto peer=irc::word(body);
                recalls[id].save("sd",peer,body);
            }
            clear(); return;
        }
        string report,relay;
        if(verb=="/abort") {
            auto data=irc::Settings::pack(servers[id],profile[id],roster[id],aliases,false,&display[id].digraphs,&display[id]);
            if(!servers[id].empty() && (data.empty() || !shell::backend().ircSettings(id,data,true))) {
                print(TR("Try again"));return;
            }
            clear();shell::back();return;
        }
        if(jacce::irc::oneOf(verb,"/save\000/saveirc\000/savelist\000/load\000/reload\000")) {
            if(servers[id].empty() || (args!="" && args!="1" && args!="2")) {
                print("/server host [port] [nick] [#room]");return;
            }
            unsigned slot=args.empty()?id:unsigned(args[0]-'1');
            bool save=verb!="/load" && verb!="/reload";
            string data;
            if(save) data=irc::Settings::pack(servers[id],profile[id],roster[id],aliases,verb=="/saveirc",&display[id].digraphs,&display[id],&hooks[id]);
            if((save && data.empty()) || !shell::backend().ircSettings(slot,data,save)) {
                print(TR("Try again"));return;
            }
            if(!save) {
                irc::Settings result;
                if(!result.parse(data,servers[id])) {print(TR("Invalid server"));return;}
                auto& p=profile[id];
                p.rooms=std::move(result.profile.rooms);
                p.numWhowas=result.profile.numWhowas;
                p.response=result.profile.response;p.matchType=result.profile.matchType;
                display[id].showServer=result.showServer;display[id].showModes=result.showModes;
                display[id].formats=std::move(result.formats);
                if(result.extended) {
                    display[id].keys=std::move(result.keys);
                    hooks[id]=std::move(result.hooks);
                }
                p.rules=std::move(result.profile.rules);
                roster[id].friends=std::move(result.friends);
                roster[id].blocked=std::move(result.blocked);
                aliases=std::move(result.aliases);
                display[id].digraphs=std::move(result.digraphs);
                auto join=p.join("");
                if(!join.empty() && !transmit(id,join)) {print(TR("Not sent"));return;}
            }
            clear();print(verb+" "+std::to_string(slot+1)+" "+servers[id]);return;
        }
        if(verb=="/cset" && roster[id].channel(args)) {
            auto name=irc::word(args);
            for(auto& win:windows) if(win.network==id && roster[id].eq(win.target,name)) {
                display[id].configure(verb,args,win.display,report);
                clear();print(report);return;
            }
            print("/window");return;
        }
        if(profile[id].routing(roster[id],verb,args,nicknames[id],report)) {
            clear();print(report);return;
        }
        if(display[id].configure(verb,args,windows[current].display,report)) {
            clear();print(report);return;
        }
        if(verb=="/shook") {
            auto type=irc::lower(irc::word(args));
            clear();hooks[id].fire(type,args,destWindow,roster[id],vars[id],nicknames[id],
                [&](auto& value){append(current,value);});render(true);return;
        }
        if(verb=="/pretend") {
            irc::Session parser;parser.ready=true;parser.nick=nicknames[id];
            clear();
            parser.receive(irc::Message(args),[&](const string& text){append(current,"*** "+text);return true;},
                [&](irc::Event e){
                    if(hooks[id].run(e,roster[id],vars[id],nicknames[id],[&](auto& value){append(current,value);}))
                        append(current,display[id].format(e,vars[id],nicknames[id]));
                });
            render(true);return;
        }
        if(verb=="/redirect") {
            if(irc::lower(args)=="off") {profile[id].redirectTo.clear();clear();return;}
            auto dest=irc::word(args);
            auto wire=profile[id].redirect(dest,args,destWindow,roster[id],nicknames[id],lv_tick_get());
            if(wire.empty()) {print("/redirect nick whois|whowas|names|who|topic|list target | /redirect off");return;}
            if(!transmit(id,wire)) {profile[id].redirectTo.clear();print(TR("Not sent"));return;}
            clear();return;
        }
        if(jacce::irc::oneOf(verb,"/debug\000/xdebug\000/debugmsg\000")) {
            auto& p=profile[id];
            if(verb=="/debugmsg") args=p.traceMsg?"-msg":"msg";
            while(!args.empty()) {
                auto k=irc::lower(irc::word(args));bool on=k[0]!='-';
                if(!on || k[0]=='+') k.erase(0,1);
                if(jacce::irc::oneOf(k,"alias\000all\000")) p.traceAlias=on;
                if(jacce::irc::oneOf(k,"hook\000all\000")) p.traceHook=on;
                if(jacce::irc::oneOf(k,"msg\000all\000")) p.traceMsg=on;
            }
            clear();print(string("/debug")+(p.traceAlias?" +alias":" -alias")+(p.traceHook?" +hook":" -hook")+(p.traceMsg?" +msg":" -msg"));return;
        }
        if(verb=="/debuguser") {
            auto name=irc::word(args);
            if(roster[id].channel(name)) {args=name;name.clear();}
            clear();print(roster[id].describe(name,args.empty() && name.empty()?destWindow:args,lv_tick_get()));return;
        }
        if(verb=="/debugfunc") {clear();print("/alias "+std::to_string(aliases.size())+" /on "+std::to_string(hooks[id].rows.size())+" /assign "+std::to_string(vars[id].values.size()));return;}
        if(verb=="/debughash") {
            const auto& r=roster[id];
            clear();print(jacce::irc::compose("PREFIX=(",r.modes,")",r.symbols," MODES=")+std::to_string(r.maxModes)+
                " CASEMAPPING="+r.mapping+" CHANTYPES="+r.types+"\n/names "+std::to_string(r.people.size())+
                "/768 /window "+std::to_string(windows.size())+"/16 /timer "+std::to_string(jobs[id].rows.size())+
                "/12 /tban "+r.lists[0].room+" "+std::to_string(r.lists[0].masks.size())+(r.lists[0].listing?" ...":r.lists[0].overflow?"+":""));return;
        }
        if(jacce::irc::oneOf(verb,"/on\000/hook\000")) {
            if(!hooks[id].configure(args,report)) {print(TR("Invalid command. Try /help."));return;}
            clear();print(report);return;
        }
        if(verb=="/parsekey") {
            auto* bound=irc::Display::find(display[id].keys,irc::lower(args));
            if(bound) {clear();auto value=vars[id].expand(*bound,"",destWindow,nicknames[id],false);lv_textarea_set_text(input,value.c_str());}
            return;
        }
        if(verb=="/url") {
            auto text=windows[current].log;
            size_t pos=0;
            while((pos=text.find("http",pos))!=string::npos) {
                if(text.compare(pos,7,"http://")==0 || text.compare(pos,8,"https://")==0) {
                    auto end=text.find_first_of(" \\<>\t\n",pos);
                    report+=text.substr(pos,end-pos)+"\n";
                    if(end==string::npos || report.size()>3000) break;
                    pos=end;
                } else pos+=4;
            }
            clear();print(report.empty()?"-":report);return;
        }
        if(verb=="/which") {
            auto name=irc::lower(args);
            for(auto& item:aliases) if(item.first==name) {clear();print(jacce::irc::compose("/alias ",name," ",item.second));return;}
            clear();print("-");return;
        }
        if(verb=="/digraph") {
            auto& table=display[id].digraphs;
            string result;
            clear();
            if(args.empty()) print("/digraph -add a b c | -remove a b | -clear | -reset\n/bind Q ENTER_DIGRAPH\n"+table.list());
            else if(!table.command(args,result)) print(TR("Invalid command. Try /help."));
            else if(!result.empty()) lv_textarea_set_text(input,result.c_str());
            return;
        }
        if(verb=="/obits") {
            clear();print("BitchX / RIP\nJason Higham (ssshooter)\nMiles Wilson (sellfone)\nAmy Elizabeth Haskew (turtlex)\nMarc Casillo (frash)\nMatthew Luberto (void)");return;
        }
        if(jacce::irc::oneOf(verb,"/about\000/revisions\000")) {
            clear();print("BitchX 1.2.1 / jacceOS - Colten Edwards (panasync), Kevin Easton (caf)");return;
        }
        if(verb=="/cleartab") {
            clear();completion={};
            return;
        }
        string ignore;
        if(channels[id].local(verb,args,destWindow,nicknames[id],roster[id],jobs[id],lv_tick_get(),
            [id](const string& text){return transmit(id,text);},report,ignore)) {
            if(!ignore.empty()) profile[id].local(roster[id],"/ignore",ignore,lv_tick_get(),report);
            clear();
            if(report=="-") print(TR("Not sent"));
            else if(!report.empty()) print(report);
            return;
        }
        if(recalls[id].command(verb,args,destWindow,report,relay)) {
            if(!relay.empty() && !transmit(id,relay)) {print(TR("Not sent"));return;}
            clear();if(!report.empty()) print(report);
            return;
        }
        if(roster[id].query(verb,args,destWindow,lv_tick_get(),report)) {
            clear(); print(report); return;
        }
        if(jacce::irc::oneOf(verb,"/ircuser\000/ircname\000")) {
            auto& field=verb=="/ircuser"?cfg.username:cfg.realname;
            if(!args.empty()) {
                if(verb=="/ircuser" && (!irc::token(args) || args.size()>32 || args.find_first_of("@!")!=args.npos)) {
                    print(TR("Invalid command. Try /help."));return;
                }
                if(args.size()>128) { print(TR("Too long"));return; }
                field=args;
            }
            clear();print(jacce::irc::compose(verb," ",field));return;
        }
        if(jacce::irc::oneOf(verb,"/server\000/connect\000")) {
            clear();
            if(args.empty()) print("/server host [port] [nick] [#room]");
            else connect(args);
            return;
        }
        if(jacce::irc::oneOf(verb,"/tls\000/ircv3\000")) {
            clear();
            auto& flag=verb=="/tls"?cfg.tls:cfg.extensions;
            if(args=="on") flag=true;
            else if(args=="off") flag=false;
            print(verb+(flag?" on":" off"));
            return;
        }
        if(jacce::irc::oneOf(verb,"/sasl\000/pass\000")) {
            clear();
            if(args=="off") {
                if(verb=="/sasl") { cfg.external=false; cfg.account.clear(); irc::wipe(cfg.password); }
                else irc::wipe(cfg.serverPass);
                return;
            }
            if(verb=="/sasl") {
                cfg.external=irc::lower(args)=="external";
                if(cfg.external) {cfg.account.clear();irc::wipe(cfg.password);print("/server +host 6697");return;}
            }
            if(verb=="/sasl" && !irc::token(args)) { print("/sasl <user>"); return; }
            if(verb=="/sasl") cfg.account=args;
            passwordField=verb=="/sasl"?1:2;
            lv_textarea_set_password_mode(input,true);
            print(TR("Password")); return;
        }
        if(servers[id].empty() || closed[id]) {
            if(verb=="/nick") { clear(); cfg.nick=args; print("/nick "+args); return; }
            if(jacce::irc::oneOf(verb,"/join\000/j\000")) { clear(); cfg.channel=args; print("/join "+args); return; }
            if(jacce::irc::oneOf(verb,"/quit\000/exit\000/bye\000")) { clear(); shell::back(); return; }
        }
        if(jacce::irc::oneOf(verb,"/quit\000/exit\000/bye\000")) {clear();stop();shell::back();return;}
        if(verb=="/disconnect") {
            forget(id);
            if(servers[1-id].empty()) { clear(); stop(); welcome(); render(true); return; }
            roster[id]={}; recalls[id]={}; display[id]={};hooks[id]={};channels[id]={};
            shell::backend().ircStop(id);
            clear();
            jobs[id].rows.clear(); history[id].clear(); servers[id].clear(); aliases.clear();stack[id].clear(); vars[id]={}; completion={}; library[id]={};profile[id]={}; lastSender[id].clear();
            windows.erase(std::remove_if(windows.begin(),windows.end(),[id](const Window& w){return w.network==id;}),windows.end());
            current=window("",1-id);
            windows[current].unread=0;
            lv_textarea_set_text(input,windows[current].draft.c_str());
            render(true); return;
        }
        if(verb=="/usleep") {
            auto delay=irc::word(args);
            runBlock(jacce::irc::compose("usleep ",delay,";",args),"");return;
        }
        if(jacce::irc::oneOf(verb,"/sleep\000/pause\000")) verb="/timer";
        if(jacce::irc::oneOf(verb,"/timer\000/queue\000")) {
            string listing;
            if(!jobs[id].parse(verb=="/queue",args,windows[current].target,lv_tick_get(),listing,windows[current].serial)) {
                print(TR("Invalid command. Try /help.")); return;
            }
            clear();
            if(!listing.empty()) print(listing);
            return;
        }
        if(verb=="/history") {
            if(args.size()>2 || args.find_first_not_of("0123456789")!=args.npos) return;
            const auto& rows=history[id];
            size_t count=args.empty()?rows.size():std::min<size_t>(rows.size(),std::atoi(args.c_str()));
            string shown;
            for(size_t n=rows.size()-count;n<rows.size();++n) shown+=std::to_string(n+1)+" "+rows[n]+"\n";
            clear(); print(shown.empty()?TR("No messages yet."):shown); return;
        }
        if(verb=="/uptime") {
            clear(); append(current,"*** "+std::to_string((lv_tick_get()-started)/1000)+" s"); render(true); return;
        }
        {
            std::vector<string> lines;
            if(profile[id].queries(roster[id],verb,args,windows[current].target,nicknames[id],lines)) {
                if(lines.empty()) {print(TR("Invalid command. Try /help."));return;}
                for(auto& request:lines) if(!transmit(id,request)) {print(TR("Not sent"));return;}
                clear();return;
            }
        }
        if(verb=="/list") {
            irc::Profile::Listing listing;
            auto wire=listing.request(args,roster[id].channel(destWindow)?destWindow:"");
            if(wire.empty()) {print("/list -yes | -min N -max N -public -topic -wide -users #mask*");return;}
            if(!transmit(id,wire)) {print(TR("Not sent"));return;}
            profile[id].listing=std::move(listing);clear();return;
        }
        if(verb=="/deoper") line="/deoper "+nicknames[id];
        if(verb=="/randomnick") {
            if(args.empty()) args="bx";
            if(!irc::token(args) || args.size()>23 || args.find_first_of(",!*@#")!=args.npos) return;
            line="/nick "+args+std::to_string(lv_rand(1000,9999));
        }
        if(verb=="/umode") line="/mode "+nicknames[id]+(args.empty()?"":" "+args);
        if(verb=="/cycle") {
            string room=args.empty()?windows[current].target:args;
            if(!irc::token(room) || room.find(',')!=string::npos ||
               (room[0]!='#' && room[0]!='&' && room[0]!='!' && room[0]!='+')) return;
            if(!shell::backend().ircCycle(id,room)) { print(TR("Not sent")); return; }
            clear(); return;
        }
        if(verb=="/reconnect") {
            if(!shell::backend().ircReconnect(id)) { print(TR("Try again")); return; }
            clear(); return;
        }
        if(verb=="/stack") {
            auto action=irc::lower(irc::word(args));
            auto kind=irc::lower(irc::word(args));
            auto name=irc::lower(irc::word(args));
            auto& saved=stack[id];
            if(action=="list" || action.empty()) {
                clear();for(auto& x:saved) append(current,jacce::irc::compose(x.kind," ",x.name));render(true);return;
            }
            if((kind!="assign" && kind!="alias") || name.empty()) return;
            auto& list=kind=="alias"?aliases:vars[id].values;
            auto at=std::find_if(list.begin(),list.end(),[&](auto& x){return x.first==name;});
            if(action=="push" && saved.size()<16 && at!=list.end()) saved.push_back({kind,name,at->second});
            else if(action=="pop") {
                for(size_t n=saved.size();n>0;--n) {
                    auto& x=saved[n-1];if(x.kind!=kind || x.name!=name) continue;
                    if(at!=list.end()) at->second=x.value;
                    else if(list.size()<16) list.emplace_back(name,x.value);else return;
                    saved.erase(saved.begin()+n-1);break;
                }
            } else return;
            clear();return;
        }
        if(jacce::irc::oneOf(verb,"/assign\000/unassign\000")) {
            auto name=irc::word(args);
            if(name.empty()) {
                for(const auto& v:vars[id].values) append(current,jacce::irc::compose(v.first," = ",v.second));
                render(true);
            } else if(!vars[id].set(name,verb=="/assign"?args:"")) return;
            clear(); return;
        }
        if(jacce::irc::oneOf(verb,"/type\000/xtype\000")) {
            clear();lv_textarea_set_text(input,args.c_str());return;
        }
        if(verb=="/beep") {
            clear();auto& b=shell::backend();
            b.previewAlert(b.notificationProfiles().get(notify::Event::Rrc),notify::Event::Rrc);
            return;
        }
        if(verb=="/reset") {clear();render(true);lv_obj_invalidate(lv_scr_act());return;}
        if(jacce::irc::oneOf(verb,"/eval\000/xeval\000")) {runBlock(args,"");return;}
        if(verb=="/evalserver") {
            auto slot=irc::word(args);
            if(slot!="1" && slot!="2") return;
            unsigned dest=slot[0]-'1';
            auto wire=irc::Jobs::compile(args,"");
            if(wire.empty() || !shell::backend().ircSend(dest,wire)) print(TR("Not sent"));else clear();
            return;
        }
        if(verb=="/unload") {
            clear();hooks[id]={};aliases.clear();vars[id]={};return;
        }
        if(verb=="/purge") {
            clear();auto& values=vars[id].values;
            values.erase(std::remove_if(values.begin(),values.end(),[&](const auto& pair){
                return roster[id].matches(args,pair.first);
            }),values.end());return;
        }
        if(verb=="/dump") {
            clear();
            for(auto& item:aliases) append(current,jacce::irc::compose("/",item.first," ",item.second));
            for(auto& item:vars[id].values) append(current,jacce::irc::compose(item.first," = ",item.second));
            for(auto& item:hooks[id].rows) append(current,jacce::irc::compose(item.type," ",item.pattern));
            for(auto& item:jobs[id].rows) append(current,item.ref);
            render(true);return;
        }
        if(jacce::irc::oneOf(verb,"/echo\000/xecho\000")) {
            irc::Script expansion(vars[id],"",destWindow,nicknames[id]);
            expansion.macros=&aliases;
            if(!expansion.expand(args)) {print(TR("Invalid command. Try /help."));return;}
            vars[id]=std::move(expansion.globals);
            clear();print(args);return;
        }
        if(jacce::irc::oneOf(verb,"/alias\000/unalias\000")) {
            auto name=irc::lower(irc::word(args));
            clear();
            if(name.empty()) {
                for(const auto& a:aliases) append(current,jacce::irc::compose("/",a.first," ",a.second));
                render(true); return;
            }
            if(name.size()>24 || name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=name.npos) return;
            aliases.erase(std::remove_if(aliases.begin(),aliases.end(),[&](const auto& a){return a.first==name;}),aliases.end());
            if(verb=="/alias" && aliases.size()<16 && !args.empty())
                aliases.emplace_back(name,(args[0]=='/' || args[0]=='{')?args:"/"+args);
            return;
        }
        if(profile[id].local(roster[id],verb,args,lv_tick_get(),report)) {
            clear();print(report);return;
        }
        if(verb=="/away" && args.empty() && !profile[id].away && !profile[id].awayText.empty())
            line="/away "+profile[id].awayText;
        if(verb=="/paste") {
            auto range=irc::word(args);
            auto rows=irc::Recall::paste(windows[current].log,range,args.empty()?destWindow:args);
            if(rows.empty()) {print("/paste 1-3 [#room]");return;}
            clear();
            for(auto& row:rows) if(!transmit(id,row)) {print(TR("Not sent"));break;}
            return;
        }
        if(verb=="/lastlog") {
            auto& w=windows[current];
            if(!w.searching) {w.lastlog=w.log;w.searching=true;}
            if(irc::lower(args)=="-clear") {clear();w.lastlog.clear();return;}
            string match;
            if(!irc::Recall::search(roster[id],w.lastlog,args,match)) {print(TR("Invalid command. Try /help."));return;}
            clear();appendLog(w.log,match.empty()?TR("No messages yet."):match);render(true);return;
        }
        if(jacce::irc::oneOf(verb,"/reply\000/r\000")) {
            if(lastSender[id].empty() || args.empty()) return;
            line=jacce::irc::compose("/msg ",lastSender[id]," ",args);
            args=jacce::irc::compose(lastSender[id]," ",args); verb="/msg";
        }
        if(jacce::irc::oneOf(verb,"/next\000/prev\000")) {
            clear(); select((current+(verb=="/next"?1:windows.size()-1))%windows.size()); return;
        }
        if(verb=="/cdhelp") {verb="/help";args="dcc";}
        if(jacce::irc::oneOf(verb,"/help\000/bhelp\000/ehelp\000")) {
            clear();
            if(args=="rel") {
                print("/rel | /relm -list | /relm -num 0 nick\n/relm -notice nick | /relmt #room\n/relc /relcr /reld /reli /reln /rels /relt /relw\n/relsd /relsm /relsn /relst /relsw\n/wilm /wiln /wilc /wilcr");
                return;
            }
            if(args=="set") {
                print("/more file.txt | /stub alias name file.irc\n/dns nick | /nslookup host | /digraph e'\n/ircuser user | /ircname name\n/newnick nick user [name] | /newuser user [name]\n/ov on [hide] | off\n/ajoin #a,#b /ajoinlist /unajoin #b\n/notify +nick /notify -nick /orignick nick\n/set ctcp on | /userinfo text\n/awaymsg text /awaylog msgs,notices /back\n/ignore mask [public,msgs,notices,ctcp] /tignore nick 300 /unignore nick\n/ig /igt /igh /ight /unig /unigh");
                return;
            }
            if(args=="forward") {
                print("/forward nick | /forward #room | /unforward\nPRIVMSG -> NOTICE\n/setar d | /setar pattern | /setar - | /clearauto\n/set auto_response on | /set nick_completion_type 0-3");return;
            }
            if(args=="chathistory") {
                print("/chathistory 30 | latest #room * 30\n/chathistory before|after|around #room msgid=ID 30\n/chathistory between #room timestamp=A timestamp=B 30\n/chathistory targets timestamp=A timestamp=B 30");return;
            }
            if(args=="scan") {
                print("/scan [#room] [mask] | /u | /scano /scann /scanv /scani /scanf /scans\n/chops /nops /chanst /ostat /showidle /nwhois /nwhowas /wholeft\n/adduser /unuser /userlist [mask] [#room] /shit /unshit /shitlist\n/who #room | /whox #room | /names #room");
                return;
            }
            if(args=="cdcc") {
                print("/cdcc secure #N | unsecure #N\n/cdcc request nick #N [SEND|TSEND|RESEND|TRESEND]\n/cdcc save | load | minspeed KB/s [s]\n/cdcc note #N text | timer 0-1440\n/cdcc channel #room | notice | plist | type public|notice | echo on|off\n/cdcc offer file [text] | list | doffer #N | describe #N text\n/cdcc on | off | stats | queue list | queue remove nick\n/ctcp nick CDCC LIST | QUEUE | HELP | /ctcp nick CDCC SEND #N\n/cdcc send nick #N | /cdcc tsend nick #N\n/cdcc resend nick #N | /cdcc tresend nick #N | /dcc accept nick");
                return;
            }
            if(args=="dcc") {
                print("DCC TCP IPv4 | TLS OFF | /help cdcc\n/dcc party nick [off] | /dcc bridge on|off (2-4)\n.act .who .whom .cmsg .quit | /clink nick | /ctoggle\n/cwho /cwhom /csay text /cmsg nick text /cboot nick\n/dcc close nick [chat|send|get]\n/dcc chat nick | /query =nick\n/dcc send nick file | /dcc get nick\n/dcc tsend nick file | /dcc tget nick\n/dcc resend nick file | /dcc reget nick\n/dcc tresend nick file | /dcc treget nick\n/dcc rename nick file | /dcc resume nick\n/dcc accept nick | /dcc reject\n/dcc list [nick] | /dcc status | /dcc close\nSD /jacce/dcc-outbox/ /jacce/dcc-inbox/");
                return;
            }
            if(args=="encrypt") {
                print("SED / BitchX 1.2.1 / LEGACY\n/encrypt nick -key\n/encrypt #room -key\n/encrypt nick (OFF) | /encrypt");return;
            }
            if(args=="sasl") {
                print("/sasl user | /sasl external | /sasl off\n/server +host 6697 nick\nEXTERNAL PEM SD /jacce/irc/client.crt /jacce/irc/client.key");
                return;
            }
            if(args=="mode") {
                print("/mult Ada,Bob reason | /fk mask reason\n/kickidle /lk /mk /mb /mkb /mknu\n/review N | /review clear (60s)\n/mop /mdop /mvoice /mdvoice [#room] [mask]\n/4op nick | /tban #room /mub [mask] /dban\n/except /invex [#room] [-list | N | +mask | -mask]\n/addidle #room 300 /unidle #room\n/addlamenick nick /lamenicklist /unlamenick nick\n/spam #a #b\n/who #room | /bantype normal|better|host|domain\n/bk nick reason | /kb /bki /kbi\n/tbk nick 60 | /tkb nick 60\n/modelock #room +nt | /tlock #room text\n/showlock /clearlock #room\n/addword #room text | /wordlist /unbanword #room text");
                return;
            }
            if(args=="on") {
                print("/on public \"* #room *hello*\" {echo $0 $2-}\n/on msg \"Ada *\" {echo $0 $1-}\n/on -msg \"Ada *\"\n/on ^notice \"* spam*\" {}");
                return;
            }
            if(args=="functions") {
                print("$N $C $* $0-2 $10 $~ $#* $@0\n$toupper($word(1 one two)) $tolower $strlen $ascii $chr\n$left $right $mid $rest $repeat $before $after $strip $index $rindex\n$numwords $leftw $rightw $midw $restw $revw $findw $remw $sort $uniq\n$jot $pad $center $reverse $strstr $insertw $common $diff\n$setitem $getitem $igetitem $delitem $delarray $numitems $listarray $numarrays $getarrays\n$finditem $ifinditem $ifindfirst $indextoitem $itemtoindex\n$matchitem $rmatchitem $getmatches $getrmatches $igetmatches $igetrmatches $gettmatch\n$indextoword $chngw $notw $copattern $corpattern $rmatch\n$isnumber $isalpha $isdigit $match $pattern $filter\n$onchannel($C) $numonchannel $chops $mychannels $ischannel $ischanop $ischanvoice $userhost\n$servernum $servername $serverport $isconnected $myservers $istimer $timerexists\n$winrefs $winnum $winserv $winchan $winvisible $chanwin $querywin\n$chanmode $topic $banonchannel $isvoice $isignored $bmatch $gethost\n$ishalfop $account $channelnicks $nochops $channels\n$split $chop $beforew $tow $afterw $fromw $rpattern $rfilter\n$ischanhalfop $isoper $isaway $isban $isuser");return;
            }
            if(args=="script") {
                print("/alias twice {@ function_return = $0 * 2}\n/echo $twice(21)\n/help functions /call /bless /usleep 100000 /shook msg Ada hello\n/pretend :Ada PRIVMSG #room :test\n/redirect nick whois target\n/alias hi {local x $0; if ($x) {msg $x Hi} {echo /hi nick}}\n/unless ($C == #room) {echo $C}\n/fe (a b) x {echo $x}\n/fec (abc) x {echo $x}\n/repeat 2 {echo $N}\n/for (local i 0,$i < 3,@ i++) {echo $i}\n/while /until /do /switch /break /continue /return");
                return;
            }
            print(TR("Independent port of the original BitchX. /server host 6667 nick #room (TCP), /server +host 6697 nick (TLS). /sasl user, /pass, /ircv3 on, /tls on. /join #room, /query nick, /window N, /msg, /me, /topic, /names, /whois, /mode, /op, /kick, /ban, /part, /away, /help dcc, /help script, /help scan, /help set, /help rel, /help on, /help mode, /help sasl, /disconnect, /alias, /assign, /timer 5 /who, /queue q {names}, /queue -do q, /ignore, /reply, /history, /chathistory, /notify, /lastlog, /next, /prev, /cycle, /partall, /reconnect, /raw, /quit. Alt+Sym+N/P/I/O/L/1-9, Alt+Sym+Space (Tab)."));
            return;
        }
        if(verb=="/clear") { clear(); windows[current].scroll=-1; windows[current].log.clear(); windows[current].lastlog.clear();render(true);return; }
        if(verb=="/window" && irc::lower(args)=="kill") verb="/close";
        if(verb=="/window") {
            auto action=irc::lower(args);
            auto param=args;
            auto op=irc::lower(irc::word(param));
            if(jacce::irc::oneOf(action,"new\000new_hide\000")) {
                if(windows.size()>=16) {print("/close");return;}
                clear();
                windows.emplace_back();
                auto& w=windows.back();
                w.detached=true;w.network=id;w.serial=++nextSerial;
                if(action=="new") select(windows.size()-1);
                return;
            }
            if(op=="name") {
                if(!irc::token(param) || param.size()>48) {print("/window name");return;}
                for(auto& w:windows) if(!w.name.empty() && roster[id].eq(w.name,param)) {print("/window name");return;}
                clear();windows[current].name=param;render(false);return;
            }
            if(op=="echo") {
                if(param.size()>=2 && param.front()=='"' && param.back()=='"') param=param.substr(1,param.size()-2);
                clear();print(param);return;
            }
            if(op=="notify") {
                auto& flag=windows[current].display.notify;
                auto arg=irc::lower(param);
                if(jacce::irc::oneOf(arg,"on\000off\000")) flag=arg=="on";
                else if(arg.empty() || arg=="toggle") flag=!flag;
                else {print("/window notify on|off|toggle");return;}
                clear();print(flag?"/window notify on":"/window notify off");return;
            }
            if(action=="push") {
                if(windowStack.size()>=64) {print("/window pop");return;}
                windowStack.push_back(windows[current].serial);clear();return;
            }
            if(jacce::irc::oneOf(action,"pop\000stack\000")) {
                clear();string text;
                for(size_t j=windowStack.size();j;--j) {
                    unsigned index=bySerial(windowStack[j-1]);
                    if(action=="pop") windowStack.pop_back();
                    if(index==windows.size()) continue;
                    if(action=="pop") {select(index);return;}
                    text+=std::to_string(index+1)+" "+titleOf(index)+"\n";
                }
                print(text.empty()?"/window push":text);return;
            }
            if(action=="refresh") {clear();render(false);lv_obj_invalidate(body_);return;}
            if(action=="describe") {
                const auto& w=windows[current];
                clear();print(std::to_string(current+1)+" "+titleOf(current)+" "+servers[id]+" "+w.target+
                    (w.display.notify?" notify on":" notify off"));return;
            }
            if(jacce::irc::oneOf(action,"activity\000unread\000")) {
                clear();
                for(unsigned j=1;j<windows.size();++j) {
                    auto i=(current+j)%windows.size();
                    if(windows[i].unread) {select(i);return;}
                }
                menu();return;
            }
            if(jacce::irc::oneOf(action,"end\000home\000")) {
                clear();
                if(action=="end") w::scrollEnd(body_);
                else lv_obj_scroll_to_y(body_,0,LV_ANIM_OFF);
                return;
            }
            if(action.empty() || action=="list") { clear(); menu(); return; }
            if(jacce::irc::oneOf(action,"next\000previous\000prev\000")) {
                clear();select((current+(action=="next"?1:windows.size()-1))%windows.size());return;
            }
            if(jacce::irc::oneOf(action,"last\000back\000")) {clear();auto i=bySerial(previous);select(i<windows.size()?i:0);return;}
            if(action=="clear") {clear();windows[current].log.clear();windows[current].lastlog.clear();render(true);return;}
            if(jacce::irc::oneOf(op,"goto\000refnum\000")) args=param;
            if(!args.empty()) for(unsigned i=0;i<windows.size();++i)
                if(!windows[i].name.empty() && roster[id].eq(windows[i].name,args)) {clear();select(i);return;}
            if(action.substr(0,6)=="query ") {
                auto peer=args.substr(6);
                if(irc::token(peer)) {clear();select(window(peer,id));}
                return;
            }
            if(args.size()>2 || args.find_first_not_of("0123456789")!=args.npos) return;
            unsigned n=std::atoi(args.c_str());
            if(n && n<=windows.size()) { clear(); select(n-1); }
            return;
        }
        if(verb=="/close" && windows[current].target.empty() && !windows[current].detached) { clear(); menu(); return; }
        if(verb=="/close" && current) {
            unsigned old=current;
            clear(); select(window("",id)); windows.erase(windows.begin()+old); if(old<current) --current; render(true); return;
        }
        string dest=irc::word(args);
        if((jacce::irc::oneOf(verb,"/query\000/q\000")) && irc::token(dest) && args.empty()) {
            auto i=window(dest,id);
            if(i<windows.size()) { clear(); select(i); }
            else print("/close");
            return;
        }
        if(verb=="/lkw") {
            auto room=dest.empty()?windows[current].target:dest;
            if(!roster[id].channel(room) || !irc::token(room) || !transmit(id,"PART "+room)) {
                print(TR("Not sent"));return;
            }
            clear();
            for(unsigned n=0;n<windows.size();++n) if(windows[n].network==id && roster[id].eq(windows[n].target,room)) {
                if(current==n) select(window("",id));
                windows.erase(windows.begin()+n);
                if(n<current) --current;
                break;
            }
            render(true);return;
        }
        auto wire=irc::command(line,windows[current].target=="*oper*"?string():windows[current].target);
        if(wire.empty() || !transmit(id,wire)) {
            print(servers[id].empty()?"/server host [port] [nick] [#room]":wire.size()>510?TR("Too long"):TR("Not sent")); return;
        }
        if(verb!="/raw" && verb!="/quote" && verb!="/xquote") recalls[id].outgoing(wire);
        clear();
        if((verb=="/jnw" && line.find(" -hide")==string::npos) || jacce::irc::oneOf(verb,"/join\000/channel\000/j\000/msg\000/m\000")) {
            dest=dest.substr(0,dest.find(','));
            if(irc::token(dest)) select(window(dest,id));
        }
    }
    void stop() {
        composeKey=0;
        shell::backend().ircStop();
        for(unsigned i=0;i<irc::networks;++i) forget(i);
        passwordField=0;
        cfg.forget(); cfg.account.clear();
        windows.clear(); windowStack.clear();previous=0; completion={};
        for(unsigned i=0;i<irc::networks;++i) {
            roster[i]={}; recalls[i]={}; display[i]={};hooks[i]={};channels[i]={};
            jobs[i].rows.clear(); history[i].clear(); stack[i].clear();vars[i]={};
            closed[i]=false; servers[i].clear(); autoRoom[i].clear(); library[i]={};profile[i]={};
            macros[i].clear(); lastSender[i].clear();
        }
    }
public:
    const char* id() const override { return "bitchx"; }
    bool taskRunning() const override { return wanted[0] || wanted[1]; }
    size_t cacheSize() const override {
        size_t n=windows.capacity()*sizeof(Window);
        for(const auto& w:windows) n+=tasks::bytes(w.log)+tasks::bytes(w.draft);
        return n;
    }
    void endTask() override {
        stop();
        std::vector<Window>().swap(windows);
        current=0;
    }
    const char* name() const override { return "BitchX"; }
    const char* icon() const override { return LV_SYMBOL_RIGHT; }
    char shortcut() const override { return 'x'; }
    void onStop() override {
        if(input&&!passwordField&&!windows.empty())windows[current].draft=lv_textarea_get_text(input);
        for(unsigned i=0;i<irc::networks;++i) privateDrafts(i,true);
        input=output=jump=status=bannerImage=nullptr;
        passwordField=0;cfg.forget();
        if(!wanted[0]&&!wanted[1])stop();
        PagedApp::onStop();
    }
    void onPause() override {
        if(input&&passwordField)lv_textarea_set_text(input,"");
    }
    bool onKey(uint32_t key) override {
        if(!input || windows.empty()) return false;
        if(composeKey) {
            if(passwordField || key<32 || key>126) {
                composeKey=0;
                if(key==LV_KEY_ESC || key==LV_KEY_BACKSPACE) return true;
            } else {
                if(composeKey==1) composeKey=key;
                else {
                    auto glyph=display[network()].digraphs.get(irc::Digraphs::pair(composeKey,key));
                    composeKey=0;
                    if(!glyph.empty()) lv_textarea_add_text(input,glyph.c_str());
                }
                return true;
            }
        }
        if(passwordField && key==LV_KEY_ESC) {
            lv_textarea_set_text(input,"");lv_textarea_set_password_mode(input,false);
            passwordField=0;packTarget.clear();sedTarget.clear();return true;
        }
        if(passwordField && (key==14 || key==16 || key==LV_KEY_NEXT || (key & shell::kTerminalChord))) return true;
        if(key & shell::kTerminalChord) {
            auto c=key&255;
            if(c=='-' || c=='+') lv_obj_scroll_by(body_,0,(c=='-'?1:-1)*lv_obj_get_height(body_)*4/5,LV_ANIM_OFF);
            else if(c=='"') { render(false);lv_obj_invalidate(lv_scr_act()); }
            else if(c>='1' && c<='9') select(c-'1');
            else {
                auto name=irc::Display::keyName(c);
                if(auto* text=irc::Display::find(display[network()].keys,name)) {
                    if(irc::lower(*text)=="enter_digraph") {
                        composeKey=1;lv_group_focus_obj(input);return true;
                    }
                    auto line=vars[network()].expand(*text,"",windows[current].target,nicknames[network()],false);
                    lv_textarea_set_text(input,line.c_str());
                    lv_group_focus_obj(input);
                } else if(c>=32 && c<127) lv_textarea_add_char(input,c);
            }
            return true;
        }
        if(key==14 || key==16) {
            select((current+(key==14?1:windows.size()-1))%windows.size()); return true;
        }
        if(key==LV_KEY_NEXT) {
            auto result=completion.complete(lv_textarea_get_text(input),[&](auto add){
                const auto& w=windows[current];
                auto& r=roster[w.network];
                for(auto& row:profile[w.network].replies)
                    if(r.eq(row.first,w.target) && r.get(w.target,row.second,lv_tick_get(),false)) add(row.second);
                bool known=false;
                for(auto& p:r.people) if(r.eq(p.room,w.target)) { add(p.nick); known=true; }
                if(known) return;
                const auto& log=w.log;
                size_t end=log.size();
                while(end) {
                    auto start=log.rfind('\n',end-1);
                    auto row=log.substr(start+1,end-(start+1));
                    if(row.size()>6 && row[2]==':') row.erase(0,6);
                    if(row[0]=='<' && row.find('>')!=string::npos) add(row.substr(1,row.find('>')-1));
                    if(row.compare(0,8,"*** 353 ")==0) {
                        for(int i=0;i<5;++i) irc::word(row);
                        while(!row.empty()) {
                            auto n=irc::word(row);
                            n.erase(0,n.find_first_not_of("~&@%+"));
                            add(n.substr(0,n.find('!')));
                        }
                    }
                    if(start==string::npos) break;
                    end=start;
                }
            });
            lv_textarea_set_text(input,result.c_str()); return true;
        }
        if(!passwordField && windows[current].oneChar && key>=32 && key<127 && w::focused()==input) {
            char answer[2]={char(key),0};lv_textarea_set_text(input,answer);submit();return true;
        }
        if(key==LV_KEY_ENTER && w::focused()==input) { submit(); return true; }
        if(key>=32 && key<127 && w::focused()!=input) lv_group_focus_obj(input);
        return false;
    }
    void tick(uint32_t now) override {
        PagedApp::tick(now);
    }
    void background(uint32_t now,bool visible)override{
        if(windows.empty())return;
        for(unsigned i=0;i<irc::networks;++i){
            if(!wanted[i])continue;
            if(retry[i].expired(now)){
                shell::backend().ircStop(i);closed[i]=true;forget(i);continue;
            }
            if(closed[i]&&retry[i].due(now)&&shell::backend().ircStart(resume[i])){
                closed[i]=false;firstWelcome[i]=true;roster[i]={};autoRoom[i]=resume[i].channel;
            }
        }
        for(unsigned id=0;id<irc::networks;++id)
            if(!jobs[id].run(lv_tick_get(),[id](const string& wire){return transmit(id,wire);},
                [&](const string& line,unsigned serial){
                    auto i=serial?bySerial(serial):network()==id?current:window("",id);
                    if(i>=windows.size()) i=window("",id);
                    if(i<windows.size()) {append(i,line);if(i==current) bottom=true;}
                }))
                print(TR("Not sent"));
        bool changed=false;
        irc::Event e;
        for(int i=0;i<16 && shell::backend().ircRead(e);++i) {
            if(e.network>=irc::networks || servers[e.network].empty()) continue;
            if(e.offline) {
                closed[e.network]=true;if(wanted[e.network])retry[e.network].lost(now);
                jobs[e.network].rows.clear();
                autoRoom[e.network].clear();
                if(network()==e.network && !passwordField) select(window("",e.network));
            }
            unsigned affected=0;
            if(!e.update.empty()) {
                irc::Message m(e.update);
                auto& r=roster[e.network];
                // Membership disappears on QUIT and changes on NICK. Remember
                // only the open windows on this network before applying it.
                if(jacce::irc::oneOf(m.verb,"quit\000nick\000")) {
                    for(unsigned j=0;j<windows.size();++j) {
                        auto& win=windows[j];
                        if(win.network==e.network && !win.target.empty() &&
                           (r.eq(win.target,m.from) || r.get(win.target,m.from,0,false))) affected|=1u<<j;
                    }
                }
                r.update(m,nicknames[e.network],lv_tick_get());
                if(m.verb=="nick") {
                    auto name=m.body.empty()?m.args:m.body;
                    for(auto& win:windows) if(win.network==e.network && r.eq(win.target,m.from) && !win.target.empty()) win.target=name;
                    if(r.eq(lastSender[e.network],m.from)) lastSender[e.network]=name;
                }
            }
            if(!e.ownNick.empty()) nicknames[e.network]=e.ownNick;
            auto& preferences=profile[e.network];
            if(!preferences.listing.visible(roster[e.network],e)) continue;
            if(!e.past && (e.kind=="368" || e.kind=="349" || e.kind=="347")) {
                auto index=irc::accessIndex(e.kind);
                auto& r=roster[e.network];
                if(!e.target.empty() && r.eq(e.target,r.lists[index].room))
                    e.text+=" "+string(irc::Roster::listVerb(index))+" -list";
            }
            if(e.kind=="001") {
                retry[e.network].reset();
                channels[e.network].review={};
                preferences.away=false;
                if(firstWelcome[e.network]) {
                    firstWelcome[e.network]=false;
                    auto join=preferences.join(autoRoom[e.network]);
                    if(!join.empty() && !shell::backend().ircSend(e.network,join)) print(TR("Not sent"));
                }
            }
            if(preferences.excessive(roster[e.network],e,lv_tick_get())) continue;
            if(preferences.hidden(roster[e.network],e,lv_tick_get())) continue;
            if(preferences.traceMsg || (preferences.traceHook && !hooks[e.network].rows.empty())) {
                auto index=window("",e.network);
                if(index<windows.size()) append(index,jacce::irc::compose("*** DEBUG ",e.kind," ")+std::to_string(e.text.size()));
            }
            auto reply=preferences.redirected(e,roster[e.network],lv_tick_get());
            if(!reply.empty() && !shell::backend().ircSend(e.network,reply)) print(TR("Not sent"));
            auto forwarded=preferences.route(roster[e.network],e,nicknames[e.network]);
            if(!forwarded.empty() && !shell::backend().ircSend(e.network,forwarded)) print(TR("Not sent"));
            channels[e.network].watch(e,nicknames[e.network],roster[e.network],lv_tick_get(),
                [&](const string& text){return shell::backend().ircSend(e.network,text);});
            recalls[e.network].incoming(e,nicknames[e.network]);
            if(!roster[e.network].eq(e.sender,nicknames[e.network])) preferences.log(e);
            if(!e.past && e.kind=="msgs" && !e.sender.empty() && e.sender==e.target) lastSender[e.network]=e.sender;
            if(display[e.network].operEvent(e)) e.target="*oper*";
            if((e.text.compare(0,8,"*** SED ")==0 || e.text.compare(0,8,"*** DNS ")==0 || e.text.compare(0,8,"*** DCC ")==0 || e.text.compare(0,11,"*** NOTIFY ")==0 ||
                e.text.compare(0,9,"*** WAIT ")==0 || e.text.compare(0,9,"*** PING ")==0 || e.text.compare(0,9,"*** CTCP ")==0) && network()==e.network) {
                append(current,e.text); changed=true; continue;
            }
            unsigned n=window(e.target,e.network);
            if(n>=windows.size()) {
                n=window("",e.network);
                e.text=jacce::irc::compose("[",e.target,"] ",e.text);
            }
            if(!display[e.network].visible(e,windows[n].display)) continue;
            if(!e.past&&(e.kind=="msgs"||e.kind=="public")&&(!visible||n!=current)){
                if(shell::ownerUnlocked())shell::toast("BitchX · "+e.sender,e.payload.substr(0,120));
                shell::backend().alertRoom(servers[e.network],e.target);
            }
            if(hooks[e.network].run(e,roster[e.network],vars[e.network],nicknames[e.network],
                [&](const string& text){append(n,text);})) {
                auto line=display[e.network].format(e,vars[e.network],nicknames[e.network]);
                if(e.kind=="msgs"||e.kind=="public")shell::backend().logLine(1,e.target+" "+line);
                append(n,line);
                for(unsigned j=0;affected && j<windows.size();++j)
                    if(j!=n && (affected&(1u<<j)) && display[e.network].visible(e,windows[j].display)) append(j,line);
            }
            if(!autoRoom[e.network].empty() && irc::lower(e.target)==irc::lower(autoRoom[e.network])) {
                autoRoom[e.network].clear();
                if(!passwordField && network()==e.network && windows[current].target.empty()) select(n);
            }
            changed=true;
        }
        if(!input||!body_)return;
        if(changed || bottom) render(bottom || lv_obj_get_scroll_bottom(body_)<=2);
        bottom=false;
        w::showLatest(jump,body_);
    }
protected:
    void build(lv_obj_t* root,const Page&) override {
        if(windows.empty()) { welcome(); started=lv_tick_get(); }
        else for(unsigned i=0;i<irc::networks;++i) privateDrafts(i,false);
        auto* pg=w::page(root);
        body_=w::scrollBody(pg);
        showBanner(body_);
        bannerImage=lv_obj_get_child(body_,-1);
        output=w::label(body_,"",theme::fontFor(2,theme::FontRole::Body,theme::selectedFontSize()));
        status=w::label(pg,"",theme::kFontEmphasis,false);
        lv_obj_add_flag(status,LV_OBJ_FLAG_CLICKABLE);
        w::onClick(status,[this]{ if(!passwordField) menu(); });
        auto* bar=w::buttonRow(pg);
        input=w::textarea(bar,">",false);
        lv_obj_set_height(input,LV_SIZE_CONTENT);
        lv_obj_set_style_max_height(input,62,0);
        lv_textarea_set_max_length(input,510);
        lv_textarea_set_text(input,windows[current].draft.c_str());
        lv_obj_set_width(input,10);
        lv_obj_set_flex_grow(input,1);
        jump=w::latestButton(bar,[this]{w::scrollEnd(body_);});
        w::button(bar,LV_SYMBOL_RIGHT,[this]{submit();},true);
        lv_group_focus_obj(input);
        bottom=true;
    }
};
}
App* makeBitchX() { return new BitchX; }
}
