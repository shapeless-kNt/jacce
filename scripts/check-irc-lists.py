from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
count=0
for f in (root/'src').rglob('*'):
    if f.suffix not in ('.h','.cpp','.hpp') or f.name=='IrcMatch.h':continue
    s=f.read_text(encoding="utf-8")
    for call in re.finditer(r'\boneOf\s*\(',s):
        if not re.match(r'[\w.]+,\s*"(?:[-+\w/]+\\000){2,}"\)',s[call.end():]):
            raise SystemExit(f"{f}:{s.count(chr(10),0,call.start())+1} invalid IRC list or missing explicit NUL")
        count+=1
if not count:raise SystemExit('no IRC alias lists found')
print('PASS',count,'IRC alias lists with explicit final NUL')
