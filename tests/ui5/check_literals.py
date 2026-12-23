#!/usr/bin/env python3
"""Test direct packed catalog IDs against the independent language catalog.

The mock ESP allocator and zlib adapter follow tests/catalog/check.py."""
import subprocess, tempfile
from pathlib import Path
src=Path(__file__).resolve().parents[2]/'src'
with tempfile.TemporaryDirectory() as work:
    d=Path(work)
    (d/'esp_heap_caps.h').write_text("""
#include <cstdlib>
constexpr int MALLOC_CAP_SPIRAM=1, MALLOC_CAP_8BIT=2;
inline int attempt=0, fail=0;
inline void* heap_caps_malloc(size_t n,int) {return ++attempt==fail?nullptr:std::malloc(n);}
inline void heap_caps_free(void *p){std::free(p);}
""")
    (d/'miniz.h').write_text("""
#include <zlib.h>
struct tinfl_decompressor { int dummy; };
constexpr int TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF=1, TINFL_FLAG_PARSE_ZLIB_HEADER=2,TINFL_STATUS_DONE=0;
inline void tinfl_init(tinfl_decompressor*){}
inline int tinfl_decompress(tinfl_decompressor*,const uint8_t *input,size_t *nin,
                           uint8_t *,uint8_t *out,size_t *nout,int){
    uLong in=*nin, n=*nout;
    int rc=uncompress2(out,&n,input,&in);
    *nout=n;*nin=in;return rc;
}
""")
    (d/'test.cpp').write_text("""
#include "ui/I18n.h"
#include <cassert>
#include <cstdio>
struct Row {const char *en,*it,*es;};
static constexpr Row ref[]={
#include "ui/i18n/Catalog.inc"
};
int main(int argc,char **argv){
 using namespace jacce::i18n;
 assert(argc==2);fail=atoi(argv[1]);
 static_assert(count==sizeof(ref)/sizeof(Row));
 static_assert(keyIndex("Cancel")<count);
 static_assert(keyIndex(nullptr)==count);
 static_assert(keyIndex("zz_TEST_key_not_in_catalog")==count);
 select(Language::English);
 assert(!strcmp(TR("Cancel"),"Cancel"));
 for(size_t i=0;i<count;++i) {
   assert(keyIndex(ref[i].en)==i);
   assert(!strcmp(trLiteral(i),ref[i].en));
 }
 for(auto &r:ref) assert(tr(r.en,Language::English)==r.en);
 assert(attempt==0);
 for(auto &r:ref){
   assert(!strcmp(tr(r.en,Language::Italian),fail?r.en:r.it));
   assert(!strcmp(tr(r.en,Language::Spanish),fail?r.en:r.es));
 }
 for(auto lang : {Language::English,Language::Italian,Language::Spanish}) {
   select(lang);
   for(size_t i=0;i<count;++i) {
     auto &r=ref[i];
     const char* text=fail||lang==Language::English?r.en:lang==Language::Italian?r.it:r.es;
     assert(!strcmp(trLiteral(i),text));
   }
   assert(!strcmp(TR("Cancel"),tr("Cancel",lang)));
   assert(!strcmp(TR("zz_TEST_key_not_in_catalog"),"zz_TEST_key_not_in_catalog"));
   assert(!*TR(nullptr));
   int n=0;
   assert(!strcmp(TR(ref[n++].en),tr(ref[0].en,lang)));
   assert(n==1);
 }
 const int before=attempt;
 const char absent[]="zz_TEST_key_not_in_catalog";
 assert(tr(absent,Language::Spanish)==absent);
 assert(!*tr(nullptr,Language::Italian));
 assert(attempt==before && attempt==(fail==1?1:2));
 printf("PASS %zu direct IDs, allocation failure %d\\n",count,fail);
}
""")
    subprocess.run(['c++','-std=c++17','-Os','-DESP_PLATFORM=1','-I'+str(d),'-I'+str(src),str(d/'test.cpp'),'-lz','-o',str(d/'test')],check=True)
    for i in range(3):subprocess.run([str(d/'test'),str(i)],check=True)
