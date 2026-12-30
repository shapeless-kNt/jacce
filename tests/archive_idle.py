"""Run the real log queue and dispatch with a simulated journal transaction."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src'
s=(src/'boards/tdeckmax/app/Archive.inc').read_text()
queue=s[s.index('constexpr unsigned channels'):s.index('constexpr char logRoot')]
start=s.index('void logLine(')
body=s[start:s.index(' std::unique_lock',start)]
end=s.index(' if(ok){',s.index('bool ok=!backup',start))
finish=s[end:s.index(' wipe(data);',end)]
dispatch=s[s.index('void flushLogs('):s.index('std::string logPage(')]
code=r"""
#include <cassert>
#include <atomic>
#include <mutex>
#include <string>
#include <cstdio>
unsigned probes=0,attempts=0;
bool mounted=true,ok=true;
namespace flash {bool mountedLabel(){++probes;return mounted;}}
std::string concurrent;
""" + queue + body + r"""
 ++attempts;
 if(!concurrent.empty())logLine(channel,concurrent);
""" + finish + r"""
}
""" + dispatch + r"""
int main(){
 unsigned t=0;
 for(;t<=60000;t+=5)flushLogs(t);
 assert(!probes&&!attempts);
 logLine(0,"");logLine(5,"ignored");
 for(unsigned i=0;i<5;i++)logLine(i,"entry");
 for(unsigned i=0;i<5;i++)flushLogs(t+=1000);
 assert(probes==5 && attempts==5);
 for(unsigned i=0;i<5;i++)assert(!logReady[i] && pendingLog[i].empty());
 auto round=[&](){for(unsigned i=0;i<5;i++)flushLogs(t+=1000);};
 mounted=false;logLine(4,"offline");round();
 assert(probes==6 && attempts==5 && logReady[4]);
 mounted=true;ok=false;round();
 assert(probes==7 && attempts==6 && logReady[4]);
 ok=true;concurrent="during";round();
 assert(pendingLog[4]=="during\n" && logReady[4]);
 concurrent.clear();round();assert(!logReady[4]);
 logLine(1,std::string(32000,'a'));
 concurrent=std::string(2000,'b');round();
 assert(logReady[1] && pendingLog[1].find(concurrent)!=std::string::npos);
 concurrent.clear();
 for(unsigned i=0;i<10;++i)round();
 assert(!logReady[1] && pendingLog[1].empty());
 // Identical bytes cannot identify the head of a queue after a trim.
 logTrimmed[0]=UINT32_MAX-10;
 logLine(0,std::string(32000,'x'));
 concurrent=std::string(5000,'x');round();
 assert(pendingLog[0]==std::string(32000-4096,'x')+"\n[...]\n"+concurrent);
 concurrent.clear();
 for(unsigned i=0;i<10;++i)round();
 assert(!logReady[0]);
 t=UINT32_MAX-2000;
 for(unsigned i=0;i<5;i++)logLine(i,"wrap");
 for(unsigned i=0;i<5;i++)flushLogs(t+=1000);
 for(unsigned i=0;i<5;i++)assert(!logReady[i]);
 for(unsigned i=0;i<5;i++)logLine(i,std::string(32000,'a'));
 ok=false;assert(!flushForBackup(t));
 for(unsigned i=0;i<5;i++)assert(logReady[i] && pendingLog[i].size()>=32000);
 ok=true;assert(flushForBackup(t+1));
 for(unsigned i=0;i<5;i++)assert(!logReady[i] && pendingLog[i].empty());
 puts("PASS archive: 60 idle slots, zero filesystem probes, 5 channels, mount and write retry, concurrent append, trim and rollover");
}
"""
with tempfile.TemporaryDirectory() as d:
 exe=Path(d)/'archive'
 subprocess.run(['g++','-std=c++17','-Wall','-Werror','-no-pie','-fsanitize=address,undefined','-x','c++','-','-o',str(exe)],input=code,text=True,check=True)
 subprocess.run([exe],check=True)
