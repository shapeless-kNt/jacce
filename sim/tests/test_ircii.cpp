#ifdef NDEBUG
#undef NDEBUG
#endif
#include "IrcScript.h"
#include <cassert>
#include <cstdlib>
using namespace jacce::irc;
int main() {
    setenv("TZ","UTC0",1);
    tzset();
    Variables v;
    auto eval=[&](string s){return v.expand(s,"","","",false);};
    assert(eval("$epic() $bitchx() $gtkbitchx() $pmbitchx()")=="1 1 1 1");
    assert(eval("$prefix(Hello helP HeLLo)")=="Hel");
    assert(eval("$prefix(no yes)").empty());
    assert(eval("$deuhc(*!*@host) $deuhc(*!a@b) $deuhc(x!a@b)")=="host a@b x!a@b");
    assert(eval("$deuhc(x@y)").empty());
    assert(eval("$nohighlight(a\002b)")=="a\026B\026b");
    assert(eval("$hash_32bit(Ab 1)")=="777");
    assert(eval("$hash_32bit(Ab)")==eval("$hash_32bit(ab)"));
    assert(eval("$iplong(127.0.0.1) $longip(16777343)")=="2130706433 127.0.0.1");
    assert(eval("$iplong(127.1) $iplong(0xffffffff)")=="2130706433 4294967295");
    assert(eval("$iplong(1.2.3.256)$iplong(1.2.3.4.5)$iplong(4.)").empty());
    assert(eval("$stime(0)")=="Thu Jan  1 00:00:00 1970");
    assert(eval("$strftime(0 %Y-%m-%d)")=="1970-01-01");
    assert(eval("$utime()").find(' ')!=string::npos);
    assert(eval("$tdiff(90061.05)")=="1 day 1 hour 1 minute 1.05 seconds");
    assert(eval("$tdiff(0)|$tdiff2(0)|$tdiff(120)|$tdiff2(90061)")=="|0s|2 minutes|1d 1h 1m 1s");
    assert(eval("$trunc(2 2.5) $trunc(-2 2.481)")=="2.50 2.5");
    Script s({},"","","");
    Script::Macros fns={{"inside","{return $functioncall()}"}};
    s.macros=&fns;
    string f="$functioncall() $inside()";
    assert(s.expand(f) && f=="0 1");
    int n;
    assert(Script::number("2**3**2",n) && n==512);
    assert(Script::number("~(1+2)&15",n) && n==12);
    assert(Script::number("-(2+3)*-2",n) && n==10);
    assert(Script::number("3+!0",n) && n==4);
    assert(!Script::number("-(-2147483648)",n));
    assert(!Script::number("~",n) && !Script::number("2+()",n));
    assert(Script::number("2+1<<2|3^1&1",n) && n==14);
    assert(!Script::number("4<<32",n) && !Script::number("4>>-1",n));
    assert(!Script::number("2**31",n) && !Script::number("1**",n));
    assert(s.block("@ a=3; @ a **= 2; @ a <<= 2; @ a >>=1; @ a ^=2; @ a |=1; @ a &=3"));
    assert(s.globals.expand("$a","","","")=="1");
    assert(s.block("@ b=one; @ b ##=two; @ b #~zero"));
    assert(s.globals.expand("$b","","","")=="zeroonetwo");
    bool value;
    assert(s.test("Ada == aDA",value) && value);
    assert(s.test("Alpha < beta",value) && value);
    assert(s.test("Ada =~ a?*",value) && value);
    assert(s.test("Ada !~ B*",value) && value);
    {
        Script branch({},"","#aq","fox");
        assert(branch.block("if (0) {echo no} ELSIF ($N =~ fo*) {echo match} ELSE echo no"));
        assert(branch.block("unless (1) {echo no} elsif (0) echo inverted"));
        assert(branch.block("if (0) {echo no} else echo fallback"));
        assert(branch.block("if (1) echo simple"));
        assert(branch.block("if (1) {echo ok} elsif ($aliasctl(assign set wrong 1)) {echo no}"));
        assert(branch.actions.size()==5 && branch.actions[0].text=="match" &&
               branch.actions[1].text=="inverted" && branch.actions[2].text=="fallback" &&
               branch.actions[3].text=="simple" && branch.actions[4].text=="ok");
        assert(branch.globals.values.empty());
        assert(!branch.block("if (0) {echo no} elsif missing"));
    }
    assert(s.block("@ truth=3; @ truth &&= 9; @ truth ^^= 1; @ truth ||= 0"));
    assert(s.globals.expand("$truth","","","")=="0");
    assert(s.test("1 << 2 == 4 ^^ 0",value) && value);
    assert(s.test("1 ^^ 1",value) && !value);
    assert(s.test("$* == 0",value) && !value);
    assert(s.block("switch (Hello) {(default){echo wrong};(bad);(he?lo){echo ok}}"));
    assert(s.actions.back().text=="ok");
    assert(s.block("switch (no) {(x){echo x};(default){echo fallback}}"));
    assert(s.actions.back().text=="fallback");
    assert(s.block("assign y global; fe (\"one two\" three four) x y {echo $x/$y}"));
    assert(s.actions[s.actions.size()-2].text=="one two/three" && s.actions.back().text=="four/");
    assert(s.block("fec (abc) x y {echo $x/$y}"));
    assert(s.actions.back().text=="c/");
    assert(s.block("echo $y") && s.actions.back().text=="global");
    assert(eval("$isnumber(b16 ff) $isnumber(101 b2) $isnumber(9 b8) $isnumber(-2.01)")=="1 1 0 1");
    assert(eval("$isnumber()$isnumber(b8)").empty());
    assert(eval("$sort(Z a B) $uniq(x X y) $numsort(a10 a2 a1)")=="a B Z x y a1 a2 a10");
    assert(eval("$word(1 a \"b c\" d)")=="b c");
    assert(eval("$numdiff(10000000 1)|$numdiff(1)")=="9999999|");
    assert(eval("$left(-2 text)$right(-2 text)").empty());
    assert(v.set("list","abc de"));
    assert(eval("$#list/$@list/$@toupper(abc)")=="2/6/3");
    assert(v.expand("$-1|$#1-|$@~","one two three","","")=="one two|2|5");
    assert(v.expand("$-0","   one two","","")=="   one");
    auto call=[&](string text){assert(s.expand(text));return text;};
    assert(call("$aliasctl(assign set Item ZZ) $item")=="1 ZZ");
    assert(call("$aliasctl(local set ITEM YY) $item")=="1 YY");
    assert(call("$aliasctl(lo g item)/$aliasctl(as g item)")=="YY/ZZ");
    assert(call("$aliasctl(alias get Inside)")=="{return $functioncall()}");
    assert(call("$aliasctl(alias match in)")=="INSIDE");
    assert(call("$aliasctl(as set item.b 2)$aliasctl(as set item.a 1)")=="11");
    assert(call("$aliasctl(as match it)")=="ITEM");
    assert(call("$aliasctl(as match item.)")=="ITEM.A ITEM.B");
    assert(call("$aliasctl(as pmatch i*.?)")=="ITEM.A ITEM.B");
    assert(call("$aliasctl(lo match *)$aliasctl(foo g item)$aliasctl(Al set abc echo)")=="");
    assert(s.modify("item = ") && call("$item|$aliasctl(as g item)")=="|ZZ");
}
