"""Expand shared operations and compare to the pre-refactor source (f7f7bf8)."""
from pathlib import Path
import re,sys
src=Path(__file__).resolve().parents[2]/"src"
base=Path(sys.argv[1])/"src"
def normalized(s):
    # Drop whitespace outside string and character literals.
    return ''.join(re.findall(r'''"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'|\S''',s))
def check(name,new):
    a=normalized((base/name).read_text(encoding="utf-8"))
    b=normalized(new)
    if a!=b:
        i=next((i for i,(l,r) in enumerate(zip(a,b)) if l!=r),min(len(a),len(b)))
        raise ValueError((name,i,a[i-55:i+110],b[i-55:i+110]))
    print('PASS',name)
name='boards/tdeckmax/app/FirmwareBackend.cpp'
s=(src/name).read_text(encoding='utf-8')
s=re.sub(r'// Keep construction of Change .*?\n}\n\nstatic void emitChange.*?\n}\n','',s,flags=re.S)
s=re.sub(r'static void readSetting\(.*?\n}\n','',s,flags=re.S)
s,n=re.subn(r'emitChange\(out, ([^;]+)\);',r'out.push_back({\1});',s)
s,m=re.subn(r'readSetting\(p, ([^,]+), ([^,]+), ([^;]+)\);',r'\2=p.getString(\1,\3).c_str();',s)
print(n,'event sites',m,'NVS reads')
check(name,s)
name='ui/apps/Settings.cpp'
s=(src/name).read_text(encoding='utf-8')
s=s[:s.index('    // Share construction of labels')]+s[s.index('    void option(lv_obj_t* body, const std::string&'):]
s,n=re.subn(r'beginPage\(pg, (.*?)\);',r'w::header(pg,\1);body_=w::scrollBody(pg);',s)
s,m=re.subn(r'beginEdit\(pg, (.*?)\);',r'w::header(pg,\1,TR("Save"),[this]{save_();});body_=w::scrollBody(pg);',s)
s,j=re.subn(r'sectionTitle\((.*?)\);',r'w::section(body_,\1);',s)
orig=(base/name).read_text(encoding="utf-8")
assert 'const Settings& s = cfg();' in orig[orig.index('void buildAdvanced('):orig.index('onOff(s.stamps_enforced)')]
def expand(match):
    label,field=match.groups()
    if 'toggleOption('+label+', &Settings::'+field+');' in orig:return match[0]
    return 'option(body_,'+label+',onOff('+('s.' if field in ('stamps_enforced','ratchets_enforced') else 'cfg().')+field+'),[]{cfg().'+field+'=!cfg().'+field+';changed();});'
s=re.sub(r'toggleOption\((.*?), &Settings::(\w+)\);',expand,s)
print(n,'page headers',m,'edit headers',j,'sections')
check(name,s)
