"""Convert the supplied BitchR ANSI/ASCII artwork to monochrome LVGL images."""
import re
import sys
import zipfile
import zlib
from pathlib import Path

MASK = dict(zip(" ▀▄█▌▐░▒▓■.·∙'"+chr(96)+"^sS$|_-/:\\",
                [0,0xfc0,0x03f,0xfff,0x924,0x249,0x802,0xaaa,0xf5f,0x7f8,6,0x10,
                 0x10,0x240,0x840,0x540,0x367,0x767,0xfdf,0x492,7,0x1c0,0x294,0x410,0x891],strict=True))
MASK["\xa0"]=0

def render(text):
    rows=re.sub(r"\x1b\[[0-9;]*[a-zA-Z]","",text).strip("\r\n").splitlines()
    width=max(map(len,rows))
    height=len(rows)
    assert 0<width<=80 and 0<height<=32
    data=bytearray()
    for row in rows:
        data.extend(masks.index(MASK.get(c,0x7be)) for c in row.ljust(width))
    return width,height,data

masks=sorted(set(MASK.values())|{0x7be})
out=["// Generated with scripts/pack-bitchr-art.py. Artwork by kNt (shapeless)."]
out.append("constexpr uint16_t masks[]={"+",".join(map(str,masks))+"};")
entries=[]
with zipfile.ZipFile(sys.argv[1]) as archive:
    for name in sorted(archive.namelist()):
        if not re.fullmatch(r"[^/]+/bitchr/logos/\d\d-[\w-]+-BitchR\.(asc|ans)",name):
            continue
        label=Path(name).stem[:-7].lower()
        w,h,data=render(archive.read(name).decode())
        blob=zlib.compress(data,9)
        assert zlib.decompress(blob)==data
        ident="art"+label[:2]
        out.append("constexpr uint8_t "+ident+"[]={"+",".join(map(str,blob))+"};")
        entries.append(f'    {{"{label}",{ident},sizeof({ident}),{w},{h}}},')
assert len(entries)==25
out+=["constexpr Art gallery[]={",*entries,"};"]
(Path(__file__).resolve().parents[1]/"src/ui/assets/BitchRArt.inc").write_bytes(("\n".join(out)+"\n").encode())
