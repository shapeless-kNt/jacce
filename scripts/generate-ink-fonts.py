#!/usr/bin/env python3

from pathlib import Path
from collections import defaultdict
import zlib
import json
import struct
from PIL import Image, ImageDraw

root = Path(__file__).resolve().parents[1]
src = root / "src/ui/assets/ink-strikes"
out = root / "src/ui/assets/font_ink.c"
code = ['#include "lvgl.h"']
ranges = [(32,126),(160,255),(0x2013,0x2014),(0x2018,0x2019),(0x201c,0x201d),(0x2022,0x2022),(0x2026,0x2026),(0x20ac,0x20ac)]
wanted = {cp for lo,hi in ranges for cp in range(lo,hi+1)}

def read_bdf(path):
    glyphs = {}
    asc = desc = 0
    for line in path.read_text(encoding="latin1").splitlines():
        p = line.split()
        if not p: continue
        if p[0] == "FONT_ASCENT": asc=int(p[1])
        elif p[0] == "FONT_DESCENT": desc=int(p[1])
        elif p[0] == "STARTCHAR": cp=-1; bitmap=False; rows=[]
        elif p[0] == "ENCODING": cp=int(p[1])
        elif p[0] == "DWIDTH": advance=int(p[1])
        elif p[0] == "BBX": w,h,x,y=map(int,p[1:])
        elif p[0] == "BITMAP": bitmap=True
        elif p[0] == "ENDCHAR":
            bitmap=False
            if cp < 0: continue
            assert len(rows)==h, (path,cp,h,rows)
            im=Image.new("1",(w,h))
            if w and h:
                im.putdata([int(bit) for row in rows for bit in f"{int(row,16):0{len(row)*4}b}"[:w]])
            glyphs[cp]=(advance,x,y,im)
        elif 'bitmap' in locals() and bitmap: rows.append(p[0])
    return asc,desc,glyphs

pool=bytearray()
pooled={}
metrics=bytearray()
metric_starts={}
cmap_names={}

def emit(name, glyphs, asc,desc,fallback):
    data=[]; descs=['{0}']; maps=[]; prev=None
    face_metrics=bytearray(8)
    for cp,(advance,x,y,im) in sorted(glyphs.items()):
        if prev is None or cp!=prev+1: maps.append([cp,1,len(descs)])
        else: maps[-1][1]+=1
        prev=cp
        box=im.getbbox(); offset=0; w=h=0
        if box:
            l,t,r,b=box; w,h=r-l,b-t
            x+=l; y+=im.height-b
            bits=list(im.crop(box).getdata())
            glyph=bytes(sum((1 if bit else 0) << (7-j) for j,bit in enumerate(bits[i:i+8])) for i in range(0,len(bits),8))
            if glyph not in pooled:
                pooled[glyph]=len(pool);pool.extend(glyph)
            offset=pooled[glyph]
            data.extend(glyph)
            asc=max(asc,y+h); desc=max(desc,-y)
        descs.append(f'{{.bitmap_index={offset},.adv_w={advance*16},.box_w={w},.box_h={h},.ofs_x={x},.ofs_y={y}}}')
        assert 0<=offset<1<<20 and 0<=advance*16<1<<12
        face_metrics.extend(struct.pack('<IBBbb',offset|((advance*16)<<20),w,h,x,y))
    # Keep each face's own cache, fallback and line height. Identical read-only
    # descriptors, including every bitmap offset, can share one PSRAM slice.
    key=bytes(face_metrics)
    if key not in metric_starts:
        metric_starts[key]=len(metrics)//8
        metrics.extend(key)
    metric_start=metric_starts[key]
    code.extend(['#if defined(JACCE_PACK_INK_ASSETS)',
        f'#define {name}_glyphs (ink_metrics_pool + {metric_start})',
        '#else',
        f'static const lv_font_fmt_txt_glyph_dsc_t {name}_glyphs[] = {{'+',\n'.join(descs)+'};',
        '#endif'])
    owner=cmap_names.setdefault(tuple(map(tuple,maps)),name)
    if owner!=name:
        code.append(f'#define {name}_maps {owner}_maps')
    else:
        code.append(f'static const lv_font_fmt_txt_cmap_t {name}_maps[] = {{'+',\n'.join(f'{{.range_start={a},.range_length={b},.glyph_id_start={c},.type=LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY}}' for a,b,c in maps)+'};')
    code.append(f'static lv_font_fmt_txt_glyph_cache_t {name}_cache;')
    code.append(f'static const lv_font_fmt_txt_dsc_t {name}_dsc = {{.glyph_bitmap=ink_bitmap_pool,.glyph_dsc={name}_glyphs,.cmaps={name}_maps,.cmap_num={len(maps)},.bpp=1,.bitmap_format=0,.cache=&{name}_cache}};')
    code.append(f'const lv_font_t jacce_ink_{name} = {{.get_glyph_dsc=lv_font_get_glyph_dsc_fmt_txt,.get_glyph_bitmap=lv_font_get_bitmap_fmt_txt,.line_height={asc+desc},.base_line={desc},.underline_position=-2,.underline_thickness=1,.dsc=&{name}_dsc,.fallback={fallback}}};')
    print(name,len(glyphs),asc+desc,len(data))

def controls(size):
    result={}
    cps=[0xf001,0xf00b,0xf00c,0xf00d,0xf011,0xf013,0xf021,0xf028,0xf04b,0xf04d,
         0xf053,0xf054,0xf067,0xf070,0xf071,0xf074,0xf077,0xf078,0xf095,0xf0c5,
         0xf0e0,0xf0e7,0xf11c,0xf124,0xf1eb,0xf240,0xf241,0xf242,0xf243,0xf244,
         0xf55a,0xf7c2,0xf800]
    for cp in cps:
        im=Image.new("1",(size,size)); d=ImageDraw.Draw(im)
        def xy(p): return tuple(round(v*(size-1)/15) for v in p)
        def line(points,w=2): d.line([xy(p) for p in points],fill=1,width=max(1,round(w*size/16)),joint="curve")
        def poly(points): d.polygon([xy(p) for p in points],fill=1)
        def rect(p,q,fill=False):
            d.rectangle((*xy(p),*xy(q)),fill=1 if fill else None,outline=1,width=1)
        def oval(p,q,fill=False):
            d.ellipse((*xy(p),*xy(q)),fill=1 if fill else None,outline=1,width=1)
        def arc(p,q,a,b): d.arc((*xy(p),*xy(q)),a,b,fill=1,width=max(1,size//10))
        if cp==0xf001:
            line([(6,11),(6,3),(13,1),(13,9)]);oval((1,10),(6,14),True);oval((8,8),(13,12),True)
        elif cp==0xf00b:
            for y in (3,7,11): rect((1,y),(2,y+1),True);line([(5,y),(14,y)],1)
        elif cp==0xf00c: line([(2,7),(6,11),(13,3)],3)
        elif cp==0xf00d: line([(3,3),(12,12)],2);line([(12,3),(3,12)],2)
        elif cp==0xf011: arc((2,2),(13,14),-45,225);line([(7,0),(7,7)],2)
        elif cp==0xf013:
            for y,x in ((3,5),(7,11),(12,6)): line([(1,y),(14,y)],1); rect((x-1,y-2),(x+1,y+2),True)
        elif cp==0xf021: arc((2,2),(13,13),5,310);poly([(10,1),(15,5),(9,6)])
        elif cp==0xf028: poly([(1,5),(5,5),(9,2),(9,13),(5,10),(1,10)]);arc((5,3),(14,12),-55,55)
        elif cp==0xf04b: poly([(4,2),(13,7),(4,13)])
        elif cp==0xf04d: rect((3,3),(12,12),True)
        elif cp==0xf053: line([(10,2),(4,7),(10,13)],3)
        elif cp==0xf054: line([(4,2),(10,7),(4,13)],3)
        elif cp==0xf067: line([(7,2),(7,13)],2);line([(2,7),(13,7)],2)
        elif cp==0xf070:
            arc((1,3),(14,12),180,360);arc((1,3),(14,12),0,180);oval((5,5),(10,10));line([(2,2),(13,13)],2)
        elif cp==0xf071:
            line([(7,1),(14,13),(1,13),(7,1)],1);line([(7,5),(7,8)],2);rect((7,10),(8,11),True)
        elif cp==0xf074:

            line([(2,3),(13,3),(7,13),(2,3)],1)
            for x,y in [(2,3),(13,3),(7,13)]: oval((max(0,x-1),max(0,y-1)),(min(15,x+1),min(15,y+1)),True)
        elif cp==0xf077: line([(2,10),(7,5),(13,10)],2)
        elif cp==0xf078: line([(2,5),(7,10),(13,5)],2)
        elif cp==0xf095: poly([(3,1),(6,1),(8,5),(6,7),(9,10),(11,8),(14,10),(14,13),(12,15),(8,13),(3,8),(1,4)])
        elif cp==0xf0c5: rect((2,1),(10,11));rect((5,4),(13,14))
        elif cp==0xf0e0: rect((1,3),(14,12));line([(1,3),(7,8),(14,3)],1)
        elif cp==0xf0e7: poly([(8,0),(2,9),(7,9),(6,15),(13,6),(8,6)])
        elif cp==0xf11c:
            rect((0,3),(15,12));
            for y in (5,8):
                for x in (2,5,8,11): rect((x,y),(x+1,y+1),True)
            line([(5,10),(10,10)],1)
        elif cp==0xf124:
            poly([(7,0),(14,13),(7,10),(1,13)])
        elif cp==0xf1eb:
            for r in (7,5,3):arc((7-r,10-r),(7+r,10+r),215,325)
            oval((6,11),(8,13),True)
        elif 0xf240<=cp<=0xf244:

            bw=size+6; bh=max(8,size*2//3)
            im=Image.new("1",(bw,bh)); d=ImageDraw.Draw(im)
            d.rectangle((0,0,bw-3,bh-1),outline=1,width=1)
            d.rectangle((bw-2,bh//3,bw-1,bh*2//3),fill=1)
            level=4-(cp-0xf240)
            if level: d.rectangle((2,2,1+(bw-6)*level//4,bh-3),fill=1)
            result[cp]=(bw+1,0,1,im);continue
        elif cp==0xf55a:
            poly([(1,7),(5,3),(14,3),(14,12),(5,12)])
            d.line([xy((7,5)),xy((11,10))],fill=0,width=1)
            d.line([xy((11,5)),xy((7,10))],fill=0,width=1)
        elif cp==0xf7c2:
            line([(2,5),(6,1),(13,1),(13,14),(2,14),(2,5)],1)
            for x in (7,10): line([(x,3),(x,6)],1)
        elif cp==0xf800:
            arc((4,1),(11,9),180,360);line([(4,5),(4,8)],1);line([(11,5),(11,8)],1);rect((2,7),(13,14))
            oval((7,9),(8,11),True)
        result[cp]=(size+2,0,-1,im)
    return result

for prefix in ("","atkinson_","mono_","prog_"):
    for role in ('small','body','emphasis','title','clock'):
        name=prefix+role
        asc,desc,g=read_bdf(src/(name+'.bdf'))
        selected=set(map(ord,"0123456789:-")) if role=="clock" else wanted
        assert (set(range(32,127)) if role!="clock" else selected)<=g.keys()
        glyphs={cp:g[cp] for cp in selected if cp in g}
        if role!="clock":glyphs.update(controls({"small":12,"body":15,"emphasis":15,"title":18}[role]))

        # Share the symbol fallback instead of linking three complete extra fonts.
        fallback=f'&jacce_ink_{role}' if prefix else ('NULL' if role=='clock' else '&ink_fallback')
        minimum_ascent,minimum_desc=(0,0)
        emit(name,glyphs,minimum_ascent,minimum_desc,fallback)

for prefix in ("","atkinson_","mono_","prog_"):
    for variant in ("compact_","large_"):
        for role in ("small","body","emphasis","title"):
            name=prefix+variant+role
            asc,desc,g=read_bdf(src/(name+'.bdf'))
            glyphs={cp:g[cp] for cp in wanted if cp in g}
            glyphs.update(controls({"small":12,"body":15,"emphasis":15,"title":18}[role]))
            emit(name,glyphs,0,0,f'&jacce_ink_{prefix}{role}')

def unique_keys(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"Duplicate key {key!r} in pixel-ink.json")
        result[key] = value
    return result

strikes = json.loads((src.parent / "pixel-ink.json").read_text(encoding="utf-8"),
                     object_pairs_hook=unique_keys)
common = list(range(0xe120, 0xe12e))
layouts = {
    "icons": (48, 48, range(0xe100, 0xe123)),
    "status_icons": (16, 17, common + list(range(0xe131, 0xe13a)) + list(range(0xe150, 0xe16f))),
    "radio_icons": (32, 32, common + list(range(0xe140, 0xe147))),
}
if strikes.keys() != layouts.keys():
    raise ValueError("Unexpected font groups in pixel-ink.json")
for name, (size, advance, codepoints) in layouts.items():
    strike = strikes[name]
    if set(strike) != {f"{cp:04x}" for cp in codepoints}:
        raise ValueError(f"Incorrect code points for {name}")
    glyphs = {}
    for cp in codepoints:
        rows = strike[f"{cp:04x}"]
        if (not isinstance(rows, list) or len(rows) != size or
                any(not isinstance(row, str) or len(row) != size for row in rows) or
                set("".join(rows)) != ({"0"} if name == "status_icons" and cp == 0xe135 else {"0", "1"})):
            raise ValueError(f"Invalid {size}px artwork for {name} U+{cp:04X}")
        im = Image.new("1", (size, size))
        im.putdata([int(bit) for row in rows for bit in row])
        glyphs[cp] = (advance, 0, 0, im)
    emit(name, glyphs, size, 0, "NULL")

assert len(pool)<(1<<20)
def bytes_lines(data):
    return ['  '+','.join(f'0x{x:02x}' for x in data[i:i+24])+',' for i in range(0,len(data),24)]
from deflate_assets import pack

# Preserve descriptor and bitmap order. A repeated glyph only
# needs the distance to the previous descriptor sharing those bitmap bytes.
# Centre bearings and the top of a glyph are more regular than its raw box.
wire = bytearray()
previous = {}
rows = defaultdict(bytearray)
end = 0
for i, (word, w, h, x, y) in enumerate(struct.iter_unpack('<IBBbb', metrics)):
    index = word & 0xfffff
    advance = word >> 24
    assert (word >> 20) == advance * 16
    back = 0
    if w and h:
        if index in previous:
            back = i - previous[index]
        else:
            assert index == end
            end += (w*h+7)//8
            bits = int.from_bytes(pool[index:end], 'big') >> (-(w*h) % 8)
            for shift in range((h-1)*w, -1, -w):
                row = (bits >> shift) & ((1 << w)-1)
                rows[w].extend(row.to_bytes((w+7)//8, 'big'))
        previous[index] = i
    else:
        assert w == h == index == 0
    wire.extend(struct.pack('<HBbbbb', back, advance, advance-w-2*x, h+y, x, y))
assert end == len(pool) and len(wire) <= len(pool)
planes = b''.join(wire[i::7] for i in range(7))
packed_metrics=pack(planes)
assert zlib.decompress(packed_metrics)==planes

# Give DEFLATE runs of corresponding row bytes at each width. Split between
# widths so both streams fit into the 240x320 framebuffer before first use.
def row_planes(widths):
    return b''.join(rows[w][b::(w+7)//8] for w in widths for b in range((w+7)//8))

maximum = max(rows)
split = min(range(1, maximum),
            key=lambda cut: abs(sum(len(r) if w <= cut else -len(r) for w,r in rows.items())))
narrow = row_planes(range(1, split+1))
wide = row_planes(range(split+1, maximum+1))
assert max(len(narrow), len(wide)) <= 240*320
packed_narrow, packed_wide = pack(narrow), pack(wide)
assert zlib.decompress(packed_narrow) == narrow and zlib.decompress(packed_wide) == wide

code[1:1]=[
    '#ifdef ESP_PLATFORM',
    '#include "sdkconfig.h"',
    '#endif',
    '#if (defined(ESP_PLATFORM) && defined(CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY)) || defined(JACCE_TEST_PACKED_INK)',
    '#define JACCE_PACK_INK_ASSETS 1',
    '#ifdef ESP_PLATFORM',
    '#include "esp_attr.h"',
    '#else',
    '#define EXT_RAM_BSS_ATTR',
    '#endif',
    '#endif',
    '#include "ink_fallback.inc"',
    '#ifdef JACCE_PACK_INK_ASSETS',
    '_Static_assert(sizeof(lv_font_fmt_txt_glyph_dsc_t)==8,"Expected LVGL compact metric layout");',
    'static EXT_RAM_BSS_ATTR lv_font_fmt_txt_glyph_dsc_t ink_metrics_pool['+str(len(metrics)//8)+'];',
    'static const uint8_t ink_metrics_packed[] = {',
]+bytes_lines(packed_metrics)+[
    '};',
    'static EXT_RAM_BSS_ATTR uint8_t ink_bitmap_pool['+str(len(pool))+'];',
    f'enum {{ INK_SPLIT = {split}, INK_MAX_WIDTH = {maximum}, INK_NARROW_SIZE = {len(narrow)}, INK_WIDE_SIZE = {len(wide)} }};',
    'static const uint8_t ink_narrow_packed[] = {',
]+bytes_lines(packed_narrow)+[
    '};',
    'static const uint8_t ink_wide_packed[] = {',
]+bytes_lines(packed_wide)+[
    '};',
    '#include "ink_unpack.inc"',
    '#else',
    'static const uint8_t ink_bitmap_pool[] = {',
]+bytes_lines(pool)+[
    '};',
    'bool jacce_ink_assets_init(uint8_t *scratch, size_t capacity) { (void)scratch; (void)capacity; return true; }',
    '#endif',
]
print('Packed bitmap pool:',len(packed_narrow)+len(packed_wide))
print('Packed metric pool:',len(packed_metrics),'raw:',len(metrics))
print('Shared bitmap pool:',len(pool))
out.write_bytes(('\n'.join(code)+'\n').encode())
