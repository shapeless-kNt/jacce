#pragma once
#include "IrcMatch.h"
#include "IrcJobs.h"

namespace jacce::irc {
// Parse structural delimiters before expansion. Only literal verbs can
// produce network output. Stage all actions until the whole block succeeds.
struct Script {
    Variables globals,locals;
    string args,channel,nick;
    using Macros=std::vector<std::pair<string,string>>;
    const Macros* macros=nullptr;
    Variables* caller=nullptr;
    string trace;
    unsigned delay=0;
    struct Action { bool echo; string text; unsigned ms=0; };
    std::vector<Action> actions;
    unsigned budget=48;
    Script(const Variables& v,string a,string c,string n):globals(v),args(a),channel(c),nick(n){}
    static bool group(string& s,string& body,char open='{',char close='}') {
        trim(s);
        if(s.empty() || s.front()!=open) return false;
        int level=1;
        for(size_t i=1;i<s.size();++i) {
            if(s[i]==open) ++level;
            if(s[i]==close && !--level) {
                body=s.substr(1,i-1); s.erase(0,i+1); trim(s);
                return true;
            }
        }
        return false;
    }
    string returned;
    bool inFunction=false;
    // Functions run with a private scope, one shared statement budget and
    // no network access. Never retain the frame pointer in global variables.
    struct Frame {Script& owner; Variables& view;};
    void refresh(Variables& view) const {
        view.values=locals.values;
        view.values.insert(view.values.end(),globals.values.begin(),globals.values.end());
    }
    // BitchX alias.c: glob searches one level, pmatch includes descendants.
    // The command registry belongs to the caller. A script may inspect it
    // but cannot replace definitions using data expanded from an IRC event.
    string aliasControl(string input,Variables& view) {
        auto type=lower(word(input)).substr(0,2);
        char op=lower(word(input))[0];
        auto key=lower(word(input));
        if(key.empty() || (type!="as" && type!="lo" && type!="al")) return {};
        auto& table=type=="lo"?locals:globals;
        if(op=='s') {
            if(type=="al" || !table.set(key,input,type=="lo")) return {};
            refresh(view);
            return "1";
        }
        auto rows=type=="al"?macros:&table.values;
        if(!rows) return {};
        if(op=='g') {
            for(const auto& row:*rows) if(row.first==key) return row.second;
            return {};
        }
        if(type=="lo" || (op!='m' && op!='p')) return {};
        if(op=='m' && key=="*") key.clear();
        std::vector<string> matches;
        for(const auto& row:*rows) {
            const auto& id=row.first;
            if(op=='m' ? id.compare(0,key.size(),key)!=0 || id.find('.',key.size())!=id.npos
                       : !Arrays::score(key,id)) continue;
            matches.push_back(id);
        }
        std::sort(matches.begin(),matches.end());
        string out;
        for(auto& id:matches) {
            if(!out.empty()) out+=' ';
            for(char c:id) out+=char(c>='a' && c<='z'?c-32:c);
        }
        return out;
    }
    bool mutate(const string& name,string text,string& result,bool& ok,Variables& view) {
        bool sar=jacce::irc::oneOf(name,"sar\000msar\000");
        if(!sar && name!="push" && name!="unshift" && name!="shift" && name!="pop" && name!="splice") return false;
        string pattern,replacement,pairs;
        char sep=0;
        bool global=false,ignore=false,store=!sar;
        if(sar) {
            size_t i=0;
            for(;i<text.size();++i) {
                char c=text[i];
                if(c=='g'||c=='G') global=true;
                else if(c=='i'||c=='I') ignore=true;
                else if(c=='r'||c=='R') store=true;
                else break;
            }
            if(i==text.size()) {ok=false;return true;}
            sep=text[i];
            auto j=text.find(sep,i+1),k=j==text.npos?j:text.find(sep,j+1);
            if(j==text.npos || k==text.npos || j==i+1) {ok=false;return true;}
            pattern=text.substr(i+1,j-i-1);
            replacement=text.substr(j+1,k-j-1);
            text.erase(0,k+1);
            if(name=="msar") {
                auto last=text.rfind(sep);
                if(last!=text.npos) {pairs=text.substr(0,last+1);text.erase(0,last+1);}
            }
        }
        string key=store?lower(word(text)):string(),value;
        auto& table=scope(key);
        if(store) {
            if(key.empty()) {ok=false;return true;}
            for(auto& row:table.values) if(row.first==key) {value=row.second;break;}
        } else value=text;
        auto append=[](string& list,const string& part) {
            if(!list.empty() && !part.empty()) list+=' ';
            list+=part;
        };
        if(sar) {
            for(;;) {
                result.clear();
                auto haystack=ignore?lower(value):value;
                if(ignore) pattern=lower(pattern);
                size_t start=0;
                do {
                    auto p=haystack.find(pattern,start);
                    if(p==string::npos) break;
                    if(result.size()+p-start+replacement.size()>510) {ok=false;return true;}
                    result.append(value,start,p-start);
                    result+=replacement;
                    start=p+pattern.size();
                } while(global);
                result.append(value,start,string::npos);
                value=result;
                if(value.size()>510) {ok=false;return true;}
                if(pairs.empty()) break;
                auto next=pairs.find(sep);
                auto end=pairs.find(sep,next+1);
                if(!next || end==pairs.npos) {ok=false;return true;}
                pattern=pairs.substr(0,next);
                replacement=pairs.substr(next+1,end-next-1);
                pairs.erase(0,end+1);
            }
        } else if(jacce::irc::oneOf(name,"push\000unshift\000")) {
            if(name=="unshift") text.swap(value);
            append(value,text);
            result=value;
        } else if(name=="splice") {
            int start=Variables::integer(word(text)),count=Variables::integer(word(text));
            string list;
            int index=0;
            while(!value.empty()) {
                auto part=word(value);
                if(index>=start && index<start+count) append(result,part);
                else if(index<start) append(list,part);
                else {append(list,text);text.clear();append(list,part);}
                ++index;
            }
            append(list,text);
            value=std::move(list);
        } else {
            trim(value);
            if(name=="shift") result=word(value);
            else {
                auto i=value.rfind(' ');
                result=i==value.npos?value:value.substr(i+1);
                if(i==value.npos) value.clear();else value.resize(i);
                trim(value);
            }
        }
        if(value.size()>510) ok=false;
        else if(store) {
            ok=table.set(key,value) || value.empty();
            if(ok) refresh(view);
        }
        return true;
    }
    static bool callFunction(void* frame,const string& name,const string& parameters,string& result,bool& ok) {
        auto& current=*static_cast<Frame*>(frame);
        auto& self=current.owner;
        if(name=="aliasctl") {result=self.aliasControl(parameters,current.view);return true;}
        if(name=="functioncall") {result=self.inFunction?"1":"0";return true;}
        if(self.mutate(name,parameters,result,ok,current.view)) return true;
        if(Arrays::invoke(self.globals.arrays,name,parameters,result,ok)) return true;
        if(!self.macros) return false;
        for(const auto& row:*self.macros) if(row.first==name) {
            if(self.inFunction || !self.budget) {ok=false;return true;}
            string source=row.second,body;
            if(source[0]=='{') {
                if(!group(source,body) || !source.empty()) {ok=false;return true;}
            } else body=std::move(source);
            Script child(self.globals,parameters,self.channel,self.nick);
            child.macros=self.macros;
            child.inFunction=true;
            child.caller=&self.locals;
            child.budget=self.budget;
            ok=child.block(body,1) && child.actions.empty() && !child.delay &&
                (child.flow==Next || child.flow==Return);
            self.budget=child.budget;
            if(ok) result=std::move(child.returned);
            return true;
        }
        return false;
    }
    bool expand(string& s,bool appendArgs=false) {
        Variables v;
        v.context=globals.context;v.lookup=globals.lookup;
        Frame frame{*this,v};
        v.frame=&frame;v.call=callFunction;
        refresh(v);
        bool ok=true;
        auto result=v.expandInner(s,args,channel,nick,appendArgs,0,ok);
        if(!ok) return false;
        s=std::move(result);
        return true;
    }
    enum Flow {Next,Break,Continue,Return};
    Flow flow=Next;
    bool test(string expr,bool& value,unsigned depth=0) {
        trim(expr);
        if(expr.empty() || depth>5) return false;
        // Parse operators before expansion so an argument is always data.
        size_t split=string::npos,comparison=string::npos,outerEnd=string::npos;
        unsigned level=0;
        for(size_t i=0;i<expr.size();++i) {
            char c=expr[i];
            if(c=='(') {++level;continue;}
            if(c==')') {
                if(!level) return false;
                if(!--level && outerEnd==string::npos) outerEnd=i;
                continue;
            }
            if(level) continue;
            if((c=='<' || c=='>') && expr[i+1]==c) {++i;continue;}
            if((c=='|' || c=='&' || c=='^') && expr[i+1]==c) {
                auto rank=[](char op){return op=='|'?1:op=='^'?2:3;};
                if(split==string::npos || rank(c)<rank(expr[split])) split=i;
                ++i;
            } else if(c=='<' || c=='>' || ((c=='!' || c=='=') && (expr[i+1]=='=' || expr[i+1]=='~'))) {
                if(comparison==string::npos) comparison=i;
                if(expr[i+1]=='=' || ((c=='!' || c=='=') && expr[i+1]=='~')) ++i;
            }
        }
        if(level) return false;
        if(split!=string::npos) {
            auto rhs=expr.substr(split+2);trim(rhs);
            if(rhs.empty() || !test(expr.substr(0,split),value,depth+1)) return false;
            if(expr[split]=='^') {
                bool left=value;
                if(!test(std::move(rhs),value,depth+1)) return false;
                value=value!=left;return true;
            }
            if(value==(expr[split]=='|')) return true;
            return test(std::move(rhs),value,depth+1);
        }
        if(expr.front()=='(' && outerEnd==expr.size()-1)
            return test(expr.substr(1,expr.size()-2),value,depth+1);
        if(comparison!=string::npos) {
            auto pos=comparison;
            auto op=expr.substr(pos,expr[pos+1]=='=' || ((expr[pos]=='!' || expr[pos]=='=') && expr[pos+1]=='~')?2:1);
            auto rhs=expr.substr(pos+op.size());expr.resize(pos);
            trim(expr);trim(rhs);
            if(!expand(expr) || !expand(rhs)) return false;
            if(op[1]=='~') value=(Arrays::score(rhs,expr)!=0)==(op[0]=='=');
            else if(op[0]=='=' || op[0]=='!') {
                if(numeric(expr) && numeric(rhs)) {
                    int a,b;
                    if(!number(expr,a) || !number(rhs,b)) return false;
                    value=(a==b)==(op[0]=='=');
                } else value=(lower(expr)==lower(rhs))==(op[0]=='=');
            }
            else {
                int a,b=0;
                if(numeric(expr) && numeric(rhs)) {
                    if(!number(expr,a) || !number(rhs,b)) return false;
                } else a=lower(expr).compare(lower(rhs));
                value=(op[0]=='>'?a>b:a<b) || (op[1]=='=' && a==b);
            }
            return true;
        }
        if(expr[0]=='!') {
            if(!test(expr.substr(1),value,depth+1)) return false;
            value=!value;return true;
        }
        if(!expand(expr)) return false;
        trim(expr);
        if(numeric(expr)) {int n;if(!number(expr,n)) return false;value=n!=0;}
        else value=!expr.empty();
        return true;
    }
    // Integer-only expressions. Bounded stacks avoid recursive evaluation
    // of arithmetic on the display task. Never evaluate expanded commands.
    static bool calculate(int a,char op,int b,int& out) {
        int64_t n=a;
        if(op=='+') n+=b;
        else if(op=='-') n-=b;
        else if(op=='*') n*=b;
        else if(op=='/' && b) n/=b;
        else if(op=='%' && b) n%=b;
        else if(op=='&') n&=b;
        else if(op=='|') n|=b;
        else if(op=='^') n^=b;
        else if(op=='<' && b>=0 && b<32) n=int32_t(uint32_t(a)<<b);
        else if(op=='>' && b>=0 && b<32) n>>=b;
        else if(op=='P' && b>=0) {
            n=1;
            for(;b;b>>=1) {
                if(b&1) {
                    n*=a;
                    if(n<INT32_MIN || n>INT32_MAX) return false;
                }
                if(b>1 && !calculate(a,'*',a,a)) return false;
            }
        }
        else return false;
        if(n<INT32_MIN || n>INT32_MAX) return false;
        out=int(n);return true;
    }
    static bool number(const string& s,int& n) {
        if(s.empty() || s.size()>510) return false;
        int values[24];
        char ops[24];
        unsigned count=0,used=0;
        auto reduce=[&](){
            if(!used || !count) return false;
            char top=ops[used-1];
            if(top=='~' || top=='N' || top=='!') {
                --used;
                auto& n=values[count-1];
                if(top=='N') return calculate(0,'-',n,n);
                n=top=='~'?~n:!n;
                return true;
            }
            if(count<2) return false;
            --count;
            return calculate(values[count-1],ops[--used],values[count],values[count-1]);
        };
        auto order=[](char c){
            if(c=='(') return 0;
            if(c=='~' || c=='N' || c=='!') return 8;
            if(c=='|') return 1;
            if(c=='^') return 2;
            if(c=='&') return 3;
            if(c=='<' || c=='>') return 4;
            if(c=='+' || c=='-') return 5;
            return c=='P'?7:6;
        };
        bool operand=true;
        for(size_t i=0;i<s.size();) {
            char c=s[i++];
            if(c==' ' || c=='\t') continue;
            if(operand) {
                if(c=='(') {if(used>=24) return false;ops[used++]=c;continue;}
                if(c=='~' || c=='!' || ((c=='-' || c=='+') && (s[i]<'0' || s[i]>'9'))) {
                    if(used>=24) return false;
                    if(c!='+') ops[used++]=c=='-'?'N':c;
                    continue;
                }
                bool neg=c=='-';
                if(neg || c=='+') c=s[i++];
                if(c<'0' || c>'9' || count>=24) return false;
                int64_t v=c-'0';
                while(i<s.size() && s[i]>='0' && s[i]<='9') {
                    v=v*10+(s[i++]-'0');
                    if(v>int64_t(INT32_MAX)+neg) return false;
                }
                values[count++]=int(neg?-v:v);operand=false;
            } else if(c==')') {
                while(used && ops[used-1]!='(') if(!reduce()) return false;
                if(!used) return false;
                --used;
            } else {
                if(c=='<' || c=='>') {
                    if(s[i]!=c) return false;
                    ++i;
                } else if(c=='*' && s[i]=='*') {++i;c='P';}
                else if(!c || !std::strchr("+-*/%&|^",c)) return false;
                while(used && order(ops[used-1])>=order(c) && c!='P') if(!reduce()) return false;
                if(used>=24) return false;
                ops[used++]=c;operand=true;
            }
        }
        if(operand) return false;
        while(used) if(!reduce()) return false;
        if(count!=1) return false;
        n=values[0];return true;
    }
    static bool numeric(const string& s) {
        return s.find("||")==s.npos && s.find("&&")==s.npos && s.find("^^")==s.npos &&
            !s.empty() && s.find_first_of("0123456789")!=string::npos &&
            s.find_first_not_of("0123456789 \t()+-*/%&|^<>~!")==string::npos;
    }
    Variables& scope(const string& key) {
        for(auto& v:locals.values) if(v.first==lower(key)) return locals;
        return globals;
    }
    bool modify(string stmt) {
        auto pos=stmt.find_first_of("=+-*/%&|^<>#");
        if(pos==stmt.npos) return false;
        auto name=stmt.substr(0,pos);trim(name);
        char code=stmt[pos];
        bool wide=std::strchr("<>*#&|^",code) && stmt[pos+1]==code;
        string op=stmt.substr(pos,code=='='?1:wide?3:2);
        auto rhs=stmt.substr(pos+op.size());trim(rhs);
        if(op=="&&=" || op=="||=" || op=="^^=") {
            bool a,b;
            if(!test("$"+name,a) || !test(rhs,b)) return false;
            bool result=code=='&'?a&&b:code=='|'?a||b:a!=b;
            return scope(name).set(name,result?"1":"0");
        }
        if(!expand(rhs)) return false;
        if(op=="=") {
            if(numeric(rhs)) {
                int n;
                if(!number(rhs,n)) return false;
                rhs=std::to_string(n);
            }
            if(inFunction && lower(name)=="function_return") {returned=rhs;return true;}
            auto& table=scope(name);
            return table.set(name,rhs,&table==&locals);
        }
        string current="$"+name;
        int n,delta=1;
        if(!expand(current)) return false;
        if(op=="#=" || op=="##=" || op=="#~") {
            if(current.size()+rhs.size()>510) return false;
            return scope(name).set(name,op=="#~"?rhs+current:current+rhs);
        }
        if(op=="**=") code='P';
        else if(op!="<<=" && op!=">>=" && op!="++" && op!="--" &&
            (op.size()!=2 || op[1]!='=' || !std::strchr("+-*/%&|^",code))) return false;
        if(!number(current,n)) return false;
        if(op.back()=='='?!number(rhs,delta):!rhs.empty()) return false;
        return calculate(n,code,delta,n) && scope(name).set(name,std::to_string(n));
    }
    bool loop(const string& op,string stmt,unsigned depth) {
        string expr,body,init,step;
        if(op=="do") {
            if(!group(stmt,body)) return false;
            if(stmt.empty()) return block(body,depth+1);
            if(lower(word(stmt))!="while" || !group(stmt,expr,'(',')') || !stmt.empty()) return false;
        } else {
            if(!group(stmt,expr,'(',')') || !group(stmt,body) || !stmt.empty()) return false;
            if(op=="for") {
                auto i=expr.find(','),j=expr.rfind(',');
                if(i==j) return false;
                init=expr.substr(0,i);step=expr.substr(j+1);expr=expr.substr(i+1,j-i-1);
                if(!block(init,depth+1)) return false;
            }
        }
        for(unsigned n=0;;++n) {
            bool yes=true;
            if(op!="do" || n) {
                if(!test(expr,yes)) return false;
                if(yes==(op=="until")) return true;
            }
            if(n>=16 || !budget) return false;
            --budget;
            if(!block(body,depth+1)) return false;
            if(flow==Return) return true;
            if(flow==Break) {flow=Next;return true;}
            flow=Next;
            if(!step.empty() && !block(step,depth+1)) return false;
        }
    }
    bool invoke(const string& name,string params,unsigned depth) {
        if(!macros || depth>=3) return false;
        for(auto& row:*macros) if(row.first==name) {
            if(!expand(params)) return false;
            auto source=row.second;
            if(source[0]=='{') {
                string body;
                if(!group(source,body) || !source.empty()) return false;
                source=std::move(body);
            } else if(source.find('$')==source.npos) source+=" $*";
            Variables saved=std::move(locals);
            locals={};
            auto* previous=caller;
            caller=&saved;
            auto outer=std::move(args);
            args=std::move(params);
            auto size=trace.size();
            trace+=" /"+name;
            bool ok=block(source,depth+1);
            trace.resize(size);
            args=std::move(outer);
            caller=previous;
            locals=std::move(saved);
            if(flow==Return) flow=Next;
            return ok;
        }
        return false;
    }
    bool block(string code,unsigned depth=0) {
        if(depth>3 || code.size()>510) return false;
        trim(code);
        while(!code.empty() && flow==Next) {
            if(!budget) return false;
            --budget;
            int level=0;
            size_t i=0;
            for(;i<code.size();++i) {
                if(code[i]=='{') ++level;
                if(code[i]=='}' && --level<0) return false;
                if(code[i]==';' && !level) break;
            }
            if(level) return false;
            auto stmt=code.substr(0,i);
            code.erase(0,i+1); trim(code); trim(stmt);
            if(stmt.empty()) continue;
            if(stmt.front()=='/') stmt.erase(0,1);
            auto op=lower(word(stmt));
            string expr,body,other;
            if(op=="#" || op==":") continue;
            if(op=="call") {
                if(actions.size()>=12) return false;
                actions.push_back({true,"BitchX"+trace,delay});
            } else if(op=="bless") {
                if(caller) for(auto& row:caller->values) {
                    if(std::none_of(locals.values.begin(),locals.values.end(),[&](auto& p){return p.first==row.first;}) &&
                       !locals.set(row.first,row.second)) return false;
                }
            } else if(jacce::irc::oneOf(op,"usleep\000sleep\000")) {
                int n;
                if(!expand(stmt) || !number(stmt,n) || n<0 || (op=="sleep" && n>3600)) return false;
                delay+=op=="sleep"?unsigned(n)*1000:(unsigned(n)+999)/1000;
                if(delay>3600000) return false;
            } else if(jacce::irc::oneOf(op,"break\000continue\000return\000")) {
                if(op=="return" && !stmt.empty()) {
                    if(!expand(stmt)) return false;
                    returned=std::move(stmt);
                }
                flow=op=="return"?Return:op=="break"?Break:Continue;
            } else if(op=="@") {
                if(!modify(stmt)) return false;
            } else if(jacce::irc::oneOf(op,"for\000while\000until\000do\000")) {
                if(!loop(op,stmt,depth)) return false;
            } else if(op=="switch") {
                if(!group(stmt,expr,'(',')') || !expand(expr) || !group(stmt,body) || !stmt.empty()) return false;
                string selected;
                bool found=false,hasDefault=false;
                while(!body.empty() && !found) {
                    string key,part;
                    bool fallback=false;
                    do {
                        if(!group(body,key,'(',')')) return false;
                        if(key=="default") {
                            if(hasDefault) return false;
                            fallback=hasDefault=true;
                        }
                        if(!expand(key)) return false;
                        if(Arrays::score(key,expr)) found=true;
                        if(body[0]==';') {body.erase(0,1);trim(body);}
                    } while(body[0]=='(');
                    if(!group(body,part)) return false;
                    if(found) selected=part;
                    else if(fallback) other=part;
                    if(body[0]==';') {body.erase(0,1);trim(body);}
                }
                if(!block(found?selected:other,depth+1)) return false;
            } else if(jacce::irc::oneOf(op,"if\000unless\000")) {
                // Match if.c: ELSIF uses the polarity of the original verb.
                // Unselected branches must not evaluate mutating functions.
                bool selected=false;
                for(;;) {
                    if(!group(stmt,expr,'(',')') || stmt.empty()) return false;
                    if(stmt.front()=='{') {if(!group(stmt,body)) return false;}
                    else {body=std::move(stmt);stmt.clear();}
                    if(!selected) {
                        bool truth;
                        if(!test(expr,truth)) return false;
                        if(truth!=(op=="unless")) {selected=true;other=std::move(body);}
                    }
                    if(stmt.empty()) break;
                    if(lower(stmt.substr(0,6))=="elsif ") {
                        if(!budget) return false;
                        --budget;stmt.erase(0,6);continue;
                    }
                    if(lower(stmt.substr(0,5))=="else ") {stmt.erase(0,5);trim(stmt);}
                    if(stmt[0]=='{') {
                        if(!group(stmt,body) || !stmt.empty()) return false;
                    } else body=std::move(stmt);
                    if(!selected) other=std::move(body);
                    break;
                }
                if(!other.empty() && !block(other,depth+1)) return false;
            } else if(op=="repeat") {
                if(stmt[0]=='(') { if(!group(stmt,expr,'(',')')) return false; }
                else expr=word(stmt);
                if(!expand(expr)) return false;
                unsigned n=Jobs::number(expr);
                if(!n || n>16 || stmt.empty()) return false;
                if(stmt[0]=='{') { if(!group(stmt,body) || !stmt.empty()) return false; }
                else body=stmt;
                while(n--) {
                    if(!block(body,depth+1)) return false;
                    if(flow==Return) return true;
                    if(flow==Break) {flow=Next;break;}
                    flow=Next;
                }
            } else if(op=="foreach") {
                auto prefix=lower(word(stmt))+".";
                auto name=word(stmt);
                if(!group(stmt,body) || !stmt.empty()) return false;
                auto saved=locals;
                std::vector<string> keys;
                for(auto& row:globals.values) if(row.first.compare(0,prefix.size(),prefix)==0)
                    keys.push_back(row.first.substr(prefix.size()));
                for(auto& key:keys) {
                    if(!budget || !locals.set(name,key)) return false;
                    --budget;
                    if(!block(body,depth+1)) return false;
                    if(flow==Return) break;
                    if(flow==Break) {flow=Next;break;}
                    flow=Next;
                }
                locals=std::move(saved);
            } else if(jacce::irc::oneOf(op,"fe\000fec\000")) {
                if(!group(stmt,expr,'(',')') || !expand(expr)) return false;
                auto brace=stmt.find('{');
                if(brace==stmt.npos) return false;
                string names=stmt.substr(0,brace);trim(names);
                stmt.erase(0,brace);
                if(names.empty() || !group(stmt,body) || !stmt.empty()) return false;
                auto saved=locals;
                if(op=="fe") trim(expr);
                while(!expr.empty()) {
                    if(!budget) return false;
                    --budget;
                    string remaining=names;
                    while(!remaining.empty()) {
                        auto name=word(remaining);
                        string item;
                        if(!expr.empty() && op=="fec") {
                            size_t n=1;
                            while(n<expr.size() && (expr[n]&0xc0)==0x80) ++n;
                            item=expr.substr(0,n); expr.erase(0,n);
                        } else if(expr[0]=='"') {
                            auto end=expr.find('"',1);
                            if(end==expr.npos) return false;
                            item=expr.substr(1,end-1);expr.erase(0,end+1);trim(expr);
                        } else item=word(expr);
                        if(!locals.set(name,item,true)) return false;
                    }
                    if(!block(body,depth+1)) return false;
                    if(flow==Return) break;
                    if(flow==Break) {flow=Next;break;}
                    flow=Next;
                }
                locals=std::move(saved);
            } else if(jacce::irc::oneOf(op,"push\000unshift\000pop\000shift\000")) {
                auto name=word(stmt);
                string value="$"+name;
                if(!expand(value) || !expand(stmt)) return false;
                if(op=="push") value+=" "+stmt;
                if(op=="unshift") value=jacce::irc::compose(stmt," ",value);
                if(op=="pop") {auto end=value.rfind(' ');value=end==value.npos?"":value.substr(0,end);}
                if(op=="shift") word(value);
                trim(value);
                if(!scope(name).set(name,value)) return false;
            } else if(jacce::irc::oneOf(op,"assign\000local\000")) {
                auto name=word(stmt);
                if(!expand(stmt) || !(op=="local"?locals:globals).set(name,stmt,op=="local")) return false;
            } else {
                if(macros && std::any_of(macros->begin(),macros->end(),[&](auto& a){return a.first==op;})) {
                    if(inFunction || !invoke(op,stmt,depth)) return false;
                    continue;
                }
                if(op.empty() || op.find_first_not_of("abcdefghijklmnopqrstuvwxyz")!=string::npos ||
                   !expand(stmt) || actions.size()>=12) return false;
                if(op=="echo") actions.push_back({true,stmt,delay});
                else {
                    auto wire=Jobs::compile(jacce::irc::compose("/",op," ",stmt),channel);
                    if(wire.empty()) return false;
                    actions.push_back({false,std::move(wire),delay});
                }
            }
        }
        return true;
    }
};
}
