"""Run in WSL with the upstream ZIP as sole argument and a C++17 compiler."""
import ast
import pathlib
import random
import subprocess
import sys
import tempfile
import zipfile

root = pathlib.Path(__file__).resolve().parents[2]
with zipfile.ZipFile(sys.argv[1]) as archive:
    tree = ast.parse(archive.read("bitchr-main/bitchr/rrc/split.py"))
    radio = ast.parse(archive.read("bitchr-main/bitchr/rrc/radio.py"))
    ui = ast.parse(archive.read("bitchr-main/bitchr/ui/app.py"))

# Isolate pure reference methods from optional Reticulum and prompt-toolkit imports.
functions = [n for module in (tree, radio, ui) for n in ast.walk(module)
             if isinstance(n, ast.FunctionDef) and n.name in ("active", "pace", "split_text", "decide", "_too_long")]
values = [n for module in (tree, radio) for n in module.body if isinstance(n, ast.Assign)
          and n.targets[0].id in ("CONTINUES", "PACE", "MAX_PIECES", "RESUME_GAP")]
from types import SimpleNamespace
import __future__
ref = {}
exec(compile(ast.Module(values+functions, []), "reference", "exec",
             flags=__future__.annotations.compiler_flag), ref)
ref["sp"] = SimpleNamespace(**ref)
session = SimpleNamespace(max_body=lambda: 400)
monitor = SimpleNamespace(max_airtime=1.0, session=session, _error=lambda msg: None)
rng = random.Random(113)
checks = []
def check(expr, expected):
    checks.append((expr, str(int(expected))))
for radio in (False, True):
    for held in (False, True):
        for ms in (0, 32399, 32400, 32401, 35999, 36000, 36001, 100000):
            state = SimpleNamespace(radio=radio, airtime_long=ms/36000, fresh=True)
            check(f"blocking({int(radio)},{ms},{int(held)})", ref["decide"](monitor, state, held))
    for mode in ("auto","always","off"):
        check(f'active("{mode}",{int(radio)})', ref["active"](mode, radio))
for enabled in (False, True):
    monitor._splitting = lambda: enabled
    for s in ("a"*400,"à"*200,"à"*201,"🙂"*300,"🙂"*300+"x"):
        check(f"tooLong({len(s.encode())},400,{int(enabled)})", ref["_too_long"](monitor,s))
for value in (0,0.2,1,1.375,3.98,4,8):
    check(f"pace({value})",ref["pace"](value)*1000)
source = """
#include "RrcSplit.h"
#include <iostream>
using namespace jacce::rrcsplit;
int main() {
"""
source += "".join(f'std::cout << {expr} << "\\n";\n' for expr,_ in checks)
source += """
unsigned limit;
std::string text;
while(std::cin>>limit && std::getline(std::cin,text)){
    for(auto& part:pieces(text.substr(1),limit,1024))std::cout << part << "|";
    std::cout << "\\n";
}
}
"""
inputs = []
expected = [out for _,out in checks]
for limit in (8,13,23,75,95,113,175):
    for _ in range(75):
        text = "".join(rng.choices("éabc  🙂d", k=rng.randrange(1,370))).strip() or "z"
        inputs.append(f"{limit} {text}\n")
        parts = ref["split_text"](text, lambda s: len(s.encode())<=limit)
        expected.append("|".join(parts)+"|")
with tempfile.TemporaryDirectory() as tmp:
    exe = pathlib.Path(tmp)/"test"
    subprocess.run(["g++","-x","c++","-std=c++17","-fsanitize=address,undefined",
                    "-I",str(root/"src/ui"),"-o",str(exe),"-"],input=source,text=True,check=True)
    actual = subprocess.check_output([exe],input="".join(inputs),text=True).splitlines()
    assert len(expected)==len(actual)
    for i, (a,b) in enumerate(zip(expected,actual)):
        assert a==b, (i,a,b)
    print(len(expected),"BitchR differential cases passed")
