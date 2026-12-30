#!/usr/bin/env python3

import argparse
import re
import struct
import subprocess
import tempfile
import zlib
from collections import defaultdict
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def bytes_array(text,name):
    a=re.search(r'\b'+re.escape(name)+r'\[\]\s*=\s*\{(.*?)\};',text,re.S)
    if a is None: raise ValueError(f'Missing array: {name}')
    return bytes(int(x,16) for x in re.findall(r'0x[0-9a-fA-F]{2}',a[1]))
def descriptors(text):
    result={}
    for m in re.finditer(r'static const lv_font_fmt_txt_glyph_dsc_t (\w+)_glyphs\[\]\s*=\s*\{(.*?)\};',text,re.S):
        values=[]
        for record in re.findall(r'\{(.*?)\}',m[2]):
            if record=='0': values.append((0,0,0,0,0,0));continue
            fields=dict((k,int(v)) for k,v in re.findall(r'\.(\w+)=(-?\d+)',record))
            values.append(tuple(fields[k] for k in ('bitmap_index','adv_w','box_w','box_h','ofs_x','ofs_y')))
        result[m[1]]=values
    if not result: raise ValueError('No glyph metric arrays')
    return result
def face_data(text):
    # Resolve shared tables before comparing the font face definitions.
    tables=dict(re.findall(r'static const lv_font_fmt_txt_cmap_t (\w+_maps)\[\] = (.*?);',text,re.S))
    for alias,owner in re.findall(r'#define (\w+_maps) (\w+_maps)',text):
        tables[alias]=tables[owner]
    definitions=re.findall(r'^.*(?:lv_font_fmt_txt_dsc_t|const lv_font_t) .*$',text,re.M)
    return tables,definitions

def check_native(lvgl,raw,entries,fallback):
    """Run the actual C decoder against the simulator's zlib backend on Linux."""
    with tempfile.TemporaryDirectory() as folder:
        exe=Path(folder)/'packed-ink'
        subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                        '-fsanitize=undefined','-fno-sanitize-recover=all',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                        '-DLV_CONF_INCLUDE_SIMPLE=1','-DJACCE_TEST_PACKED_INK=1',
                        '-I',lvgl.resolve(),'-I','src/ui','tests/packed_ink.c',
                        'sim/tests/packed_ink_zlib.c','-lz','-o',exe],cwd=ROOT,check=True)
        actual=subprocess.check_output([exe])
    expected=b''.join(struct.pack('<IBBbb',index|(advance<<20),w,h,x,y)
                      for index,advance,w,h,x,y in entries)
    assert actual==raw+expected+fallback
    print('Native decoder output matches every bitmap byte and LVGL descriptor.')

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--reference',type=Path,help='Original font_ink.c for differential verification')
    parser.add_argument('--lvgl',type=Path,help='Also execute the C decoder with LVGL 8.3.11 headers (Linux)')
    args=parser.parse_args()
    text=(ROOT/'src/ui/assets/font_ink.c').read_text()
    raw=bytes_array(text,'ink_bitmap_pool')
    metrics=zlib.decompress(bytes_array(text,'ink_metrics_packed'))
    assert len(metrics)%7==0 and len(metrics)<=len(raw)
    n=len(metrics)//7
    metrics=bytes(b for record in zip(*(metrics[i:i+n] for i in range(0,len(metrics),n))) for b in record)
    end=0
    desc=descriptors(text)
    if args.reference:
        original=args.reference.read_text()
        assert raw==bytes_array(original,'ink_bitmap_pool')
        assert desc==descriptors(original)
        assert face_data(original)==face_data(text)
        print('All bitmaps, descriptors, character maps and font definitions match the reference.')
    offsets=[]
    unique=[]
    rows=defaultdict(list)
    for name, entries in desc.items():
        start=int(re.search(r'#define '+name+r'_glyphs \(ink_metrics_pool \+ (\d+)\)',text)[1])
        if start<len(unique):
            assert unique[start:start+len(entries)]==entries
            continue
        assert start==len(offsets)
        unique.extend(entries)
        for i,(index,advance,w,h,x,y) in enumerate(entries):
            back,adv,gap,top,ox,oy=struct.unpack_from('<HBbbbb',metrics,7*(start+i))
            assert back<=len(offsets)
            offset=offsets[-back] if back else (end if w else 0)
            assert (offset,adv*16,adv-gap-2*ox,top-oy,ox,oy)==(index,advance,w,h,x,y)
            offsets.append(offset)
            if not back and w:
                end+=(w*h+7)//8
                bits=''.join(f'{b:08b}' for b in raw[offset:end])
                assert '1' not in bits[w*h:]
                rows[w].extend(int(bits[j:j+w],2) for j in range(0,w*h,w))
            assert index+(w*h+7)//8 <= end
    assert end==len(raw) and n==len(offsets)
    sizes={name:int(value) for name,value in re.findall(r'INK_(\w+) = (\d+)',text)}
    split=sizes['SPLIT']
    assert sizes['MAX_WIDTH']==max(rows)
    packed=0
    for name,widths in [('narrow',range(1,split+1)),('wide',range(split+1,max(rows)+1))]:
        data=bytes_array(text,'ink_'+name+'_packed')
        expected=bytes((row>>shift)&255 for w in widths
                       for shift in range((w-1)//8*8,-1,-8) for row in rows[w])
        assert len(expected)==sizes[name.upper()+'_SIZE']<=240*320
        assert zlib.decompress(data)==expected
        packed+=len(data)
    symbols=(ROOT/'src/ui/assets/ink_fallback.inc').read_text()
    def symbol_bytes(name):
        body=symbols.split(name+'[] = {')[1].split('};')[0]
        return bytes(map(int,re.findall(r'\d+',body)))
    fallback=symbol_bytes('fallback_pixels')
    packed_symbols=symbol_bytes('fallback_packed')
    assert zlib.decompress(packed_symbols)==fallback
    print(f'{len(desc)} native font/icon faces, {sum(map(len,desc.values()))} glyph records ({n} stored), '
          f'{len(raw)} bitmap bytes and {len(fallback)} fallback bytes verified; '
          f'lossless packed sizes {packed} + {len(bytes_array(text,"ink_metrics_packed"))} + {len(packed_symbols)} bytes.')
    if args.lvgl:check_native(args.lvgl,raw,unique,fallback)
if __name__=='__main__':main()
