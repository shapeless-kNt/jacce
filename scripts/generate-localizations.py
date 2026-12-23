#!/usr/bin/env python3

import argparse,json,re,pathlib,zlib
root=pathlib.Path(__file__).resolve().parents[1]
src=root/'src/ui/i18n/catalog.json'
dest=root/'src/ui/i18n/Catalog.inc'
packed_dest=root/'src/ui/i18n/CatalogPacked.inc'
a=argparse.ArgumentParser();a.add_argument('--check',action='store_true');args=a.parse_args()
data=json.loads(src.read_text(encoding='utf8'))
fmt=re.compile(r'%(?:\d+\$)?[-+#0]*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:hh|ll|[hljztL])?[diuoxXfFeEgGaAcspn%]')
def enc(s):return json.dumps(s,ensure_ascii=False)
for k,row in data.items():
 assert set(row)=={'it','es'} and all(isinstance(v,str) and v for v in row.values()),k
 for lang,v in row.items():
  assert fmt.findall(k)==fmt.findall(v),(k,lang,v)
  assert k.count('\n')==v.count('\n'),(k,lang)

  assert all(c in '\n\t' or 32<=ord(c)<=255 or ord(c) in (0x2013,0x2014,0x2018,0x2019,0x201c,0x201d,0x2022,0x2026,0x20ac) or 0xf000<=ord(c)<=0xf8ff for c in v),(k,lang)
  assert [c for c in k if 0xf000<=ord(c)<=0xf8ff]==[c for c in v if 0xf000<=ord(c)<=0xf8ff],(k,lang)
result=''
for k,row in sorted(data.items(),key=lambda x:x[0].encode('utf8')):
 result+='    {'+','.join(map(enc,[k,row['it'],row['es']]))+'},\n'
# Keep the binary search index in English order. Cluster similar payloads
# within each offset block, without changing its size or the lookup path.
keys=sorted(data)
pairs=[(data[k]['it']+'\0'+data[k]['es']+'\0').encode('utf8') for k in keys]
shift=len(keys).bit_length()
while True:
 raw=bytearray()
 offsets=[0]*len(keys)
 bases=[]
 for start in range(0,len(keys),1<<shift):
  bases.append(len(raw))
  group=range(start,min(start+(1<<shift),len(keys)))
  for i in sorted(group,key=lambda i:data[keys[i]]['it'].lower()):
   offsets[i]=len(raw)
   raw.extend(pairs[i])
 relative=[offset-bases[i>>shift] for i,offset in enumerate(offsets)]
 if max(relative)<=65535:break
 shift-=1
assert all(raw[pos:pos+len(pair)]==pair for pos,pair in zip(offsets,pairs))
if args.check:
 # Verify the committed stream without requiring an encoder on test hosts.
 payload=packed_dest.read_text(encoding='utf8').split('packedData[]={',1)[1].split('};',1)[0]
 packed=bytes(map(int,payload.split(',')))
else:
 from deflate_assets import pack
 packed=pack(raw)
assert zlib.decompress(packed)==raw
packed_result=f'inline constexpr size_t packedRawSize={len(raw)};\n'
# Pool English literals with the UI call sites. Only IT/ES need an arena.
packed_result+='inline constexpr const char* englishKeys[]={\n'+',\n'.join(map(enc,sorted(data)))+'\n};\n'
assert [bases[i>>shift]+delta for i,delta in enumerate(relative)]==offsets
packed_result+=f'inline constexpr unsigned packedShift={shift};\n'
packed_result+='inline constexpr uint32_t packedBases[]={'+','.join(map(str,bases))+'};\n'
packed_result+='inline constexpr uint16_t packedOffsets[]={'+','.join(map(str,relative))+'};\n'
packed_result+='inline constexpr uint8_t packedData[]={\n'+',\n'.join(','.join(str(x) for x in packed[i:i+24]) for i in range(0,len(packed),24))+'\n};\n'
if args.check:
 assert packed_dest.exists() and packed_dest.read_text(encoding='utf8')==packed_result,'CatalogPacked.inc is out of date'
 assert dest.exists() and dest.read_text(encoding='utf8')==result,'Catalog.inc is out of date'
else:
 dest.write_text(result,encoding='utf8');packed_dest.write_text(packed_result,encoding='utf8')
print(f'{len(data)} entries, 3 languages, UTF-8/format/symbol checks PASS')
