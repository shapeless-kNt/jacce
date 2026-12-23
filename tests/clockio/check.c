// Compare the private adapters against the platform's standard stdio.
#include <assert.h>
#include <limits.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int jacce_clock_print(char *,size_t,const char *,...);
int jacce_clock_asctime(char *,const char *,...);
int jacce_clock_scan(const char *,const char *,...);
static unsigned tests;
#define CHECK(...) do { \
  for(size_t n=0;n<40;n++){ \
    char actual[80], expected[80]; \
    memset(actual,0x55,sizeof actual); memset(expected,0x55,sizeof expected); \
    int a=jacce_clock_print(actual,n,__VA_ARGS__); \
    int b=snprintf(expected,n,__VA_ARGS__); \
    assert(a==b && !memcmp(actual,expected,sizeof actual)); ++tests; \
  } \
} while(0)
static void scan(const char *text){
    const char *names[]={"%11[-+0-9A-Za-z]%n","%11[A-Za-z]%n"};
    const char *fields[]={"%hu%n:%hu%n:%hu%n","M%hu%n.%hu%n.%hu%n","%hu%n.%hu%n","%hu%n"};
    for(unsigned i=0;i<2;++i){
        char x[13]={0},y[13]={0};int a=-1,b=-1;
        int n=sscanf(text,names[i],x,&a);
        int m=jacce_clock_scan(text,names[i],y,&b);
        assert(a==b && m==n && !memcmp(x,y,13));++tests;
    }
    for(unsigned i=0;i<4;++i){
        unsigned short x[3]={0},y[3]={0};int a[3]={-1,-1,-1},b[3]={-1,-1,-1};
        int n=sscanf(text,fields[i],x,a,x+1,a+1,x+2,a+2);
        int m=jacce_clock_scan(text,fields[i],y,b,y+1,b+1,y+2,b+2);
        assert(n==m && !memcmp(x,y,sizeof x) && !memcmp(a,b,sizeof a));++tests;
    }
}
int main(int argc, char **argv){
    // Exercise every possible parse offset of all product time zones.
    for (int i=1;i<argc;++i)
        for(const char *p=argv[i];*p;++p)scan(p);
    char truncated[5];
    assert(jacce_clock_print(truncated, sizeof truncated, "+%0.*u", INT_MAX, 9u)==-1);
    assert(errno==EOVERFLOW && !strcmp(truncated,"+000"));
    int values[]={INT_MIN,-9999,-123,-10,-1,0,1,7,10,12,53,99,123,9999,INT_MAX};
    for(size_t i=0;i<sizeof values/sizeof values[0];++i){
        int v=values[i];
        CHECK("%.2d",v); CHECK("%2d",v); CHECK("%.3d",v); CHECK("%.1d",v);
        CHECK("%.2d/%.2d/%.2d",v,1,99);CHECK("%.2d:%.2d",v,30);
        CHECK("%.2d:%.2d:%.2d",12,13,v);CHECK("%lu",(unsigned long)v);
        CHECK("%+03ld%.2ld",(long)v,30L);
        for(int p=-1;p<64;++p){
            CHECK("%s%.*d","-",p,v); CHECK("%s%0.*d","+",p,v);
            CHECK("+%0.*u",p,(unsigned)v); CHECK("%.*u",p,(unsigned)v);
        }
        char month[3]={'J','a','n'},day[3]={'M','o','n'};
        char a[100],b[100];const char *fmt="%.3s %.3s%3d %.2d:%.2d:%.2d %d\n";
        int x=jacce_clock_asctime(a,fmt,day,month,v,1,2,3,2000);
        int y=snprintf(b,sizeof b,fmt,day,month,v,1,2,3,2000);
        assert(x==y && !strcmp(a,b));++tests;
    }
    CHECK("%lld",LLONG_MIN);CHECK("%lld",LLONG_MAX);CHECK("%lld",0LL);
    CHECK("%lu",ULONG_MAX);
    const char *cases[]={""," ","-","+",":","M","ABC-1","<+01>","UTC0","M3.5.0/2",
        "M10.5.0/3","09:05:04","-12:15:00","M-3.1.1","12::","12: ","99-abc","1.2.3",
        "QwertyuioPasdf","0:65535:65536","M.2.3","\t +32","0123456789+A","CEST,M3"};
    for(size_t i=0;i<sizeof cases/sizeof cases[0];++i)scan(cases[i]);
    char s[60];
    for(int i=0;i<2000;++i){
        snprintf(s,sizeof s,"%d:%d:%d",i,i%60,i%57);scan(s);
        snprintf(s,sizeof s,"M%d.%d.%d",i%12+1,i%5+1,i%7);scan(s);
    }
    printf("PASS %u differential checks\n",tests);
}
