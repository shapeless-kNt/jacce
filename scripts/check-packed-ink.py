#!/usr/bin/env python3

import argparse
import re
import struct
import zlib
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
    # Resolve shared tables before comparing the actual LVGL face definitions.
    tables=dict(re.findall(r'static const lv_font_fmt_txt_cmap_t (\w+_maps)\[\] = (.*?);',text,re.S))
    for alias,owner in re.findall(r'#define (\w+_maps) (\w+_maps)',text):
        tables[alias]=tables[owner]
    definitions=re.findall(r'^.*(?:lv_font_fmt_txt_dsc_t|const lv_font_t) .*$',text,re.M)
    return tables,definitions

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--reference',type=Path,help='Original font_ink.c for differential verification')
    args=parser.parse_args()
    text=(ROOT/'src/ui/assets/font_ink.c').read_text()
    raw=bytes_array(text,'ink_bitmap_pool')
    packed=bytes_array(text,'ink_bitmap_packed')
    assert zlib.decompress(packed)==raw
    metrics=zlib.decompress(bytes_array(text,'ink_metrics_packed'))
    assert len(metrics)%8==0 and len(metrics)<=len(raw)
    n=len(metrics)//8
    metrics=bytes(b for record in zip(*(metrics[i:i+n] for i in range(0,len(metrics),n))) for b in record)
    end=0
    desc=descriptors(text)
    if args.reference:
        original=args.reference.read_text()
        assert raw==bytes_array(original,'ink_bitmap_pool')
        assert desc==descriptors(original)
        assert face_data(original)==face_data(text)
        print('All bitmaps, descriptors, character maps and font definitions match the reference.')
    count=0
    for name, entries in desc.items():
        start=int(re.search(r'#define '+name+r'_glyphs \(ink_metrics_pool \+ (\d+)\)',text)[1])
        assert start==count
        for i,(index,advance,w,h,x,y) in enumerate(entries):
            word,width,height,ox,oy=struct.unpack_from('<IBBbb',metrics,8*(start+i))
            token=word&0xfffff
            offset=token-1 if token else end
            if not token:end+=(width*height+7)//8
            assert (offset,word>>20,width,height,ox,oy)==(index,advance,w,h,x,y)
            assert index+(w*h+7)//8 <= len(raw)
            count+=1
    assert end==len(raw) and len(metrics)==8*count
    print(f'{len(desc)} native font/icon faces, {count} glyph records, {len(raw)} bitmap bytes verified; '
          f'lossless packed sizes {len(packed)} + {len(bytes_array(text,"ink_metrics_packed"))} bytes.')
if __name__=='__main__':main()
