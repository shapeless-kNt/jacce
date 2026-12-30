#include "boards/tdeckmax/hal/KeyboardMap.h"
#include "boards/tdeckmax/hal/KeyboardRecovery.h"
#include <cstdio>
#include <cstdlib>
using namespace jacce::hal::keymap;
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); std::exit(1); } } while(0)
constexpr uint8_t event(int row,int col,bool pressed=true) {return uint8_t((pressed?0x80:0)|(row*kCols+(kCols-1-col)+1));}
int main(){
 jacce::hal::KeyboardRecovery recovery;
 CHECK(!recovery.proven && !recovery.polling);
 recovery.proven=true;
 const uint32_t start=UINT32_MAX-500;
 recovery.fault(start);
 CHECK(!recovery.proven && recovery.polling);
 CHECK(recovery.pollMs(start+999,false,true,true)==10);
 CHECK(recovery.pollMs(start+1000,false,true,true)==40);
 CHECK(recovery.pollMs(start+2000,false,false,true)==40);
 CHECK(recovery.pollMs(start+2000,false,true,false)==40);
 CHECK(recovery.polling);
 CHECK(recovery.pollMs(start+2010,true,true,true)==10);
 CHECK(recovery.pollMs(start+4009,false,true,true)==40);
 CHECK(recovery.polling);
 CHECK(recovery.pollMs(start+4010,false,true,true)==0);
 CHECK(!recovery.polling && !recovery.proven);
 recovery.fault(start,true);
 CHECK(recovery.pollMs(start,false,true,true)==40);
 CHECK(recovery.pollMs(start+1999,false,true,true)==40);
 CHECK(recovery.pollMs(start+2000,false,true,true)==0);
 recovery.fault(start,true);
 CHECK(recovery.pollMs(start+800,true,true,true)==10);
 CHECK(recovery.pollMs(start+1799,false,true,true)==10);
 CHECK(recovery.pollMs(start+1800,false,true,true)==40);
 CHECK(recovery.pollMs(start+2800,false,true,true)==0);
 recovery.fault(start);
 CHECK(recovery.pollMs(start,false,true,true)==10);
 Decoder d;
 auto key=[&](int row,int col){auto c=d.feed(event(row,col));CHECK(d.feed(event(row,col,false))==kNone);return c;};
 CHECK(key(3,6)==kMic);
 CHECK(d.feed(event(3,5))==kNone);
 CHECK(key(0,1)=='W');CHECK(key(1,2)=='D');CHECK(key(3,6)=='0');
 CHECK(d.feed(event(3,9))==kNone);CHECK(d.feed(event(3,5,false))==kNone);
 CHECK(key(0,0)=='Q');CHECK(d.feed(event(3,9,false))==kNone);CHECK(key(0,0)=='q');
 CHECK(key(3,5)==kNone);CHECK(key(2,1)=='Z');CHECK(key(2,1)=='z');
 CHECK(key(3,8)==kNone);CHECK(key(3,6)=='0');CHECK(key(3,6)==kMic);
 CHECK(d.feed(event(3,8))==kNone);
 const int row[]={3,0,0,0,1,1,1,2,2,2}, col[]={6,1,2,3,1,2,3,1,2,3};
 for(int i=0;i<10;i++)CHECK(key(row[i],col[i])=='0'+i);
 CHECK(d.feed(event(3,8,false))==kNone);CHECK(key(0,1)=='w');
 CHECK(key(2,0)==kNone);CHECK(key(0,0)=='#');CHECK(key(0,0)=='q');
 CHECK(d.feed(event(2,0))==kNone);CHECK(key(0,2)=='2');CHECK(key(3,6)=='0');CHECK(d.feed(event(2,0,false))==kNone);
 CHECK(key(2,9)==kEnt);CHECK(key(1,9)==kDel);
 CHECK(d.feed(0)==kNone&&d.feed(0xff)==kNone);
 CHECK(d.feed(event(3,8))==kNone);
 CHECK(key(0,2)=='2'&&key(3,6)=='0'&&key(0,2)=='2'&&key(1,3)=='6');CHECK(d.feed(event(3,8,false))==kNone);
 Decoder chord;
 CHECK(!chord.bothSymbolsHeld());
 chord.feed(event(2,0)); chord.feed(event(3,8));
 CHECK(chord.bothSymbolsHeld() && chord.feed(event(2,6))==',');
 chord.feed(event(3,8,false)); CHECK(!chord.bothSymbolsHeld());
 Decoder multi;CHECK(multi.feed(event(1,1))=='s');CHECK(multi.feed(event(1,0))=='a');CHECK(multi.feed(event(0,9))=='p');
 auto mask=[](char c){return 1u<<(c-'a');};
 CHECK(multi.heldMask()==(mask('s')|mask('a')|mask('p')));
 multi.feed(event(0,9,false));CHECK(multi.heldMask()==(mask('s')|mask('a')));
 multi.feed(event(1,0,false));multi.feed(event(1,1,false));CHECK(multi.heldMask()==0);
 std::puts("PASS TCA8418: both Shift keys uppercase, sticky Shift, SYM/Alt symbols and digits, MIC/0, held keys.");
}
