#!/usr/bin/env python3
"""Independent decoder for the GSM-7 and UTF-16BE alphabets used in these test vectors."""
import os
from pathlib import Path
import tempfile
import subprocess
def decode(hexstr,length,second,expected,k,count):
    d=bytes.fromhex(hexstr)
    sca=d[0]+1
    assert (d[:sca].hex().upper()==('07919333133254F6' if second else '00'))
    assert len(d)-sca==int(length)
    pd=d[sca:]
    multi=count>1
    assert pd[0] == 1+16*(not second)+64*multi and pd[1]==0
    assert pd[3]==(145 if expected.startswith('+') else 129)
    n=pd[2]
    raw=pd[4:4+(n+1)//2]
    digits=''.join(('%02x'%i)[::-1] for i in raw)
    assert digits==expected.lstrip('+')+('f' if n%2 else '')
    r=pd[4+len(raw):]
    assert r[0]==0 and r[1] in (0,8)
    if not second: assert r[2]==167
    udl=r[2+(not second)]
    ud=r[3+(not second):]
    assert len(ud)<=140
    if multi: assert ud[:6]==bytes([5,0,3,93,count,k+1])
    if r[1]==8:
        assert len(ud)==udl
        return ud[6*multi:].decode('utf-16-be')
    assert len(ud)==(udl*7+7)//8
    if multi: assert ud[6]&1==0
    data=int.from_bytes(ud,'little')
    septets=bytes(data>>(j*7)&127 for j in range(7*multi,udl))
    assert data >> (udl*7)==0
    return septets.decode('ascii').replace('\x1be','€')
cases=[]
for numlen in range(1,21):
    for plus in ('','+'):
        for glyph in ('A','€','漢','🎵'):
            for nc in (1,7,8,33,34,35,36,66,67,68,69,70,71,79,80,81,132,133,134,135,152,153,154,159,160,161,239,250):
                n=plus+'39333123456789123456'[:numlen]
                cases.append((n,glyph*nc))
if not __debug__:
    raise RuntimeError("Run without -O so assertions are enabled")
here = Path(__file__).resolve().parent
src = here.parents[1] / "src/modem"
with tempfile.TemporaryDirectory() as work:
    exe = Path(work) / "encode"
    subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-I", src,
                    here/"encode.cpp", src/"ModemPdu.cpp", src/"ModemText.cpp",
                    src/"ModemAtParse.cpp", src/"ModemGsm7.cpp", "-o", exe], check=True)
    p = subprocess.run([exe], input="".join(n+" "+t+"\n" for n,t in cases),
                       encoding="utf-8", check=True, capture_output=True)
assert len(p.stdout.splitlines())==len(cases)
parts=0
for (n,t),line in zip(cases,p.stdout.splitlines()):
    fields=line.strip().split()
    count=len(fields)//4
    for alt in (0,1):
        txt=''.join(decode(fields[4*k+2*alt],fields[4*k+2*alt+1],alt,n,k,count) for k in range(count))
        assert txt==t
        parts+=count
print(len(cases),'distinct messages,',parts,'TPDUs verified against independent Python implementation')
