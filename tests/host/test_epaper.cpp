#include "Gdeq031T10.h"
#include <cassert>
#include <vector>
#include <map>
#include <algorithm>
#include <cstdio>
#include <random>

using V=std::vector<uint8_t>;
struct Trace {
    std::map<int,V> commands;
    V sequence;
    std::vector<uint32_t> waits;
    int failWait=0, failWrite=0, writes=0, resets=0;
} t;
struct MockBus {
    bool waitReady(uint32_t time) {
        t.waits.push_back(time);
        return (int)t.waits.size()!=t.failWait;
    }
    void reset(){t.resets++;}
    bool write(bool isdata,const uint8_t* src,size_t n) {
        assert(n>0 && n<=32);
        if (++t.writes==t.failWrite) return false;
        if(!isdata) {
            assert(n==1);
            t.sequence.push_back(*src);
        } else {
            auto& target=t.commands[t.sequence.back()];
            target.insert(target.end(),src,src+n);
        }
        return true;
    }
};

int main() {
    Gdeq031T10<MockBus> d;
    V pixels(240*320,0);
    t={};
    assert(!d.refresh(nullptr,false,0,0,239,319));
    assert(!d.refresh(pixels.data(),false,0,0,240,319));
    assert(!d.refresh(pixels.data(),false,0,0,239,320));
    assert(!d.refresh(pixels.data(),false,0,-1,239,319));
    assert(!d.refresh(pixels.data(),false,-1,0,239,319));
    assert(!d.refresh(pixels.data(),false,10,20,5,20));
    assert(!d.refresh(pixels.data(),false,10,20,10,15));
    assert(!t.writes);
    pixels.front()=1;pixels[7]=255;pixels[15]=1;pixels.back()=1;
    assert(d.refresh(pixels.data(),false,0,0,0,0));
    assert(t.resets==1);
    assert((t.sequence==V{6,4,0,0x61,0x50,0x10,0x13,0x12,0x50,2,7}));
    assert((t.waits==std::vector<uint32_t>{1000,2000,12000,2000}));
    assert((t.commands[0x61]==V{240,1,64}));
    assert((t.commands[0x50]==V{0xf7,0xd7}));
    assert((t.commands[0x07]==V{0xa5}));
    assert((t.commands[0x10]==V(9600,255)));
    auto a=t.commands[0x13];
    assert(a.size()==9600 && a[0]==0x7e && a[1]==0xfe && a.back()==254);

    t={};
    pixels.back()=0;
    assert(d.refresh(pixels.data(),false,239,319,239,319));
    assert((t.sequence==V{6,4,0,0x61,0x50,0x91,0x90,0x10,0x13,0x12,0x92,0x50,2,7}));
    assert((t.commands[0x90]==V{224,239,1,62,1,63,1}));
    assert((t.commands[0x10]==V{255,255,255,254}));
    assert((t.commands[0x13]==V{255,255,255,255}));
    assert((t.commands[0x50]==V{0xd7,0xd7}));

    t={};
    pixels.front()=0;
    assert(d.refresh(pixels.data(),false,0,0,0,0));
    assert((t.commands[0x90]==V{0,15,0,0,0,1,1}));
    assert((t.commands[0x10]==V{126,254,255,255}));
    assert((t.commands[0x13]==V{254,254,255,255}));
    t={};
    pixels[255*240+16]=1;pixels[256*240+39]=1;
    assert(d.refresh(pixels.data(),false,16,255,39,256));
    assert((t.commands[0x90]==V{16,39,0,255,1,0,1}));
    assert((t.commands[0x10]==V(6,255)));
    assert((t.commands[0x13]==V{127,255,255,255,255,254}));

    for (int i=1;i<=4;++i){
        t={}; t.failWait=i;
        assert(!d.refresh(pixels.data(),false,4,200,30,256));
        assert(t.resets==2);
        t={};
        assert(d.refresh(pixels.data(),false,4,200,30,256));
        assert(!t.commands.count(0x90) && t.commands[0x13].size()==9600);
    }
    for (int i=1;i<=15;++i){
        t={}; t.failWrite=i;
        assert(!d.refresh(pixels.data(),false,4,200,30,256));
        assert(t.resets==2);
        t={};
        assert(d.refresh(pixels.data(),false,4,200,30,256));
        assert(!t.commands.count(0x90) && t.commands[0x13].size()==9600);
    }
    std::mt19937 rng(54513);
    for(int pass=0;pass<1500;pass++) {
        int x0=rng()%240, x1=rng()%240,y0=rng()%320,y1=rng()%320;
        if(x0>x1)std::swap(x0,x1);
        if(y0>y1)std::swap(y0,y1);
        V prior=pixels;
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x)pixels[y*240+x]=rng()%2;
        bool full=pass%53==0;
        t={};
        assert(d.refresh(pixels.data(),full,x0,y0,x1,y1));
        V win=full?V{0,239,0,0,1,63,1}:t.commands[0x90];
        assert(win.size()==7);
        int xl=win[0], xr=win[1], yt=win[2]*256+win[3], yb=win[4]*256+win[5];
        assert(xr<=239 && yb<=319 && xl%8==0 && xr%8==7);
        assert(xl<=x0 && xr>=x1 && yt<=y0 && yb>=y1);
        size_t bytes=(yb-yt+1)*(xr-xl+1)/8;
        assert(t.commands[0x10].size()==bytes && t.commands[0x13].size()==bytes);
        const auto& old=t.commands[0x10];
        const auto& now=t.commands[0x13];
        int bit=0;
        for(int y=yt; y<=yb; ++y)for(int x=xl; x<=xr; ++x,++bit){
            uint8_t mask=0x80>>(bit%8);
            assert((old[bit/8]&mask)==(prior[y*240+x]?0:mask));
            assert((now[bit/8]&mask)==(pixels[y*240+x]?0:mask));
        }
    }
    std::puts("GDEQ031T10 checks passed, including 1500 differential updates");
}
