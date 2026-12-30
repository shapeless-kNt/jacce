"""Exercise the actual inbox admission code without hardware or live traffic."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src/core/protocol'
s=(src/'RustPropagationInbox.cpp').read_text()
poll=s[s.index('void RustPropagationInbox::poll()'):s.index('    if (!allowed())',s.index('void RustPropagationInbox::poll()'))]
request=s[s.index('bool RustPropagationInbox::requestSync()'):s.index('bool RustPropagationInbox::allowed()')]
code=r'''
#include <cstdint>
#include <cassert>
#include <cstdio>
struct Clock{uint64_t t=10; uint64_t nowMs(){return t;}} clk;
struct Pump{unsigned live=0,calls=0;bool anyInterfaceOnline(){++calls;return live!=0;}} pump;
struct Nodes{
 bool enabled=true,available=true; unsigned calls=0;
 Nodes& settings(){return *this;}
 unsigned claim(){++calls;return available?1:0;}
} nodes;
struct Resources{bool busy=false;bool activeTransfers(){return busy;}} resources;
struct Links{bool pending=false;bool requestPending(){return pending;}} links;
struct Engine{
 bool _accepting=true,_deleting=false;
 struct {Nodes* propagation=&nodes;Clock* clock=&clk;Pump* pump=::&pump;
         Resources* resources=::&resources;Links* links=::&links;} _d;
} engine;
struct RustPropagationInbox{
 enum class Stage {Idle,Drain,Select,Fetch};
 enum class Status {Off,Idle,Waiting,Complete};
 Stage _stage=Stage::Idle;
 Status _status=Status::Off,_skipped=Status::Idle;
 Engine* _engine=&engine;
 unsigned _journal=0,_owner=0,_received=0,_attempts=0,steps=0,settled=0,finishes=0;
 bool _stopping=false,_enabled=false,_requested=false,_hasStarted=false;
 uint64_t _started=0,_stepSince=0,_next=0,_requestAt=0,_sourceSince=0,_linkSince=0;
 void settleStorage(){++settled;}
 void finish(Status){++finishes;_stage=Stage::Idle;_requested=false;}
 void poll();bool requestSync();
};
'''.replace('::&','&::')+request+poll+r'''
 ++steps;
}
int main(){
 using Inbox=RustPropagationInbox;
 for(int i=0;i<7;++i){
  nodes={};pump={};engine={};Inbox a;
  clk.t=(1ULL<<32)-130; a.poll();
  auto due=clk.t+60000;
  clk.t=due-1;pump.live=1;a.poll();assert(!a.steps&&!pump.calls);
  pump.live=0;
  for(clk.t=due;clk.t<due+3600000;clk.t+=1000)a.poll();
  assert(!a._owner&&!nodes.calls&&!a._hasStarted&&!a.steps&&a._next==due&&a.settled==3602);
  pump.live=1u<<i;
  resources.busy=true;a.poll();resources.busy=false;
  links.pending=true;a.poll();links.pending=false;
  engine._deleting=true;a.poll();engine._deleting=false;
  assert(!nodes.calls);
  nodes.available=false;a.poll();assert(!a._owner&&!a.steps);
  nodes.available=true;a.poll();assert(a.steps==1&&a._owner&&a._started==clk.t);
  pump.live=0;a._stage=Inbox::Stage::Fetch;a.poll();assert(a.steps==2);
  nodes.enabled=false;a.poll();assert(a.finishes==1);
  nodes.enabled=true;
  Inbox b;assert(b.requestSync());b.poll();assert(b.steps==1&&!b._requested);
  b._stage=Inbox::Stage::Idle;
  clk.t+=29999;assert(!b.requestSync());++clk.t;assert(b.requestSync());
  engine._d.pump=nullptr;b.poll();assert(b._requested&&b.steps==1);
  engine._d.pump=&pump;b.poll();assert(!b._requested&&b.steps==2);
  b._stage=Inbox::Stage::Drain;b.poll();assert(b.steps==2);
 }
 puts("7 interface masks, 25200 offline polls, no claims, reconnect and explicit sync passed");
}
'''
with tempfile.TemporaryDirectory() as d:
 exe=d+'/inbox'
 subprocess.run(['g++','-x','c++','-std=c++17','-Wall','-Werror','-fsanitize=address,undefined','-no-pie','-','-o',exe],input=code,text=True,check=True)
 subprocess.run([exe],check=True)
