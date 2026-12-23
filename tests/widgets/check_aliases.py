"""Verify the IRC literal lists against the original comparison chains."""
import re,sys,subprocess,tempfile
from pathlib import Path
src=Path(__file__).resolve().parents[2]/'src/ui'
base=Path(sys.argv[1])
pattern=re.compile(r'jacce::irc::oneOf\(([\w.]+),"([a-zA-Z0-9_/+\\-]+)"\)')
# Reverse only simple alternating string/literal compositions.
fragment = re.compile(r'"(?:[^"\\]|\\.)*"|\w+(?:(?:\.|->)\w+|\[\w+\])*')
composition = re.compile(r'jacce::irc::compose\(((?:"(?:[^"\\]|\\.)*"|[^"()])+)\)')
forms = set()
def expand(m):
    args = fragment.findall(m[1])
    assert ','.join(args) == m[1]
    form = ''.join('L' if arg.startswith('"') else 'S' for arg in args)
    assert form in {'LSL','LSLS','LSLSL','SLS','SLSL'}
    forms.add(form)
    return '+'.join(args)
cases=[]
def decode(m):
    key,words=m.groups()
    *items,last=words.split(r'\000')
    assert not last and len(items)>=2 and all(re.fullmatch(r'[-+\w/]+',w) for w in items)
    cases.append((words,items))
    return ' || '.join(key+'=="'+w+'"' for w in items)
for f in [*src.glob('Irc*.h'),src/'apps/BitchX.cpp']:
    data=f.read_text(encoding='utf-8')
    if 'jacce::irc::oneOf(' not in data:continue
    for m in pattern.finditer(data):
        assert not data[:m.start()].rstrip().endswith(('&&','!','==','!='))
        assert not data[m.end():].lstrip().startswith(('&&','==','!='))
    reverted=composition.sub(expand,pattern.sub(decode,data))
    reverted=re.sub(r'#include "(?:\.\./)?IrcMatch.h"\n','',reverted)
    old=(base/f.relative_to(src)).read_text(encoding='utf-8')
    assert re.sub(r'\s+','',reverted)==re.sub(r'\s+','',old),f
assert len(cases)==242,len(cases)
with tempfile.TemporaryDirectory() as td:
    code=Path(td)/'test.cpp'
    lines=['#include "IrcMatch.h"','#include <cassert>','#include <vector>',
    '''void check(const char* packed,std::vector<std::string> keys) {
        for(auto& k: keys) for (auto v: {k,k+"x",k.substr(1),k+std::string("\\0",1),std::string(),std::string(512,'x')}) {
            bool yes=false;
            for (const auto& s: keys) if(s==v) yes=true;
            assert(jacce::irc::oneOf(v,packed)==yes);
        }
    }''','int main(){']
    for words,items in cases:
        lines.append('check("'+words+'",{"'+'","'.join(items)+'"});')
    lines.append('}')
    for form in sorted(forms):
        args = [r'"A\001"' if kind=='L' else r'std::string("x\0y",3)' for kind in form]
        lines.insert(-1, 'assert(jacce::irc::compose('+','.join(args)+') == '+'+'.join(args)+');')
    code.write_text('\n'.join(lines))
    subprocess.run(['g++','-std=c++17','-O0','-fsanitize=address,undefined','-I',src,code,'-o',Path(td)/'test'],check=True)
    subprocess.run([Path(td)/'test'],check=True)
print('PASS',len(cases),'lists',sum(len(items) for _,items in cases),'comparisons')
