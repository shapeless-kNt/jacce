#include <cstdio>
#include <cstdlib>

#include "FrameDiff.h"
#include "../EpdPanelSim.h"
#include "../../src/ui/PointerQueue.h"
#include "../../src/ui/UnlockSlide.h"

using namespace jacce::epd;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            std::exit(1);                                                    \
        }                                                                    \
    } while (0)

static Rect R(int x1, int y1, int x2, int y2) { return Rect{int16_t(x1), int16_t(y1), int16_t(x2), int16_t(y2)}; }

static void waitsForSettle() {
    EpdRefreshPolicy p;
    p.markDirty(R(10, 10, 20, 20), 1000);
    CHECK(p.poll(1000 + p.config().settle_ms - 1, false).kind == RefreshKind::None);
    const auto r = p.poll(1000 + p.config().settle_ms, false);
    CHECK(r.kind == RefreshKind::Partial);
    CHECK(r.area.x1 == 10 && r.area.y2 == 20);
    CHECK(p.poll(2000, false).kind == RefreshKind::None);
}

static void typingStreamsWithoutWaitingForTheWord() {
    EpdRefreshPolicy p;

    p.typing(1000);
    p.markDirty(R(10, 300, 17, 310), 1010);
    const auto first = p.poll(1010, false);
    CHECK(first.kind == RefreshKind::Partial);
    CHECK(first.area.x1 == 10 && first.area.x2 == 17);
    uint32_t t = 1150;
    for (int i = 1; i < 4; ++i, t += 150) {
        p.typing(t);
        p.markDirty(R(10 + i * 8, 300, 17 + i * 8, 310), t + 10);
        CHECK(p.poll(t + 40, true).kind == RefreshKind::None);
    }
    const auto batch = p.poll(1010 + 705, false);
    CHECK(batch.kind == RefreshKind::Partial);
    CHECK(batch.area.x1 == 18 && batch.area.x2 == 41);
}

static void typingHoldsTheWearFullRefresh() {
    EpdRefreshPolicy::Config cfg;
    cfg.changed_screens = 1;
    EpdRefreshPolicy p(cfg);
    uint32_t t = 0;
    for (int i = 0; i < 5; ++i) {
        p.typing(t);
        p.markDirty(R(0, 0, 9, 9), t);
        t += 100;
        CHECK(p.poll(t, false).kind == RefreshKind::Partial);
        t += 700;
    }

    t += cfg.typing_idle_ms;
    p.markDirty(R(0, 0, 9, 9), t);
    CHECK(p.poll(t + cfg.settle_ms - 1, false).kind == RefreshKind::None);
    CHECK(p.poll(t + cfg.settle_ms, false).kind == RefreshKind::Partial);
}

static void bigAreaWhileTypingIsPartial() {
    EpdRefreshPolicy p;
    p.typing(0);
    p.markDirty(R(0, 0, 239, 15), 0);
    p.markDirty(R(0, 290, 239, 315), 0);
    CHECK(p.poll(100, false).kind == RefreshKind::Partial);
    const uint32_t later = 100 + p.config().typing_idle_ms;
    p.markDirty(R(0, 0, 9, 9), later);
    CHECK(p.poll(later + p.config().settle_ms, false).kind == RefreshKind::Partial);
}

static void explicitFullWhileTyping() {
    EpdRefreshPolicy p;
    p.typing(0);
    p.requestFull(10);
    CHECK(p.poll(100, false).kind == RefreshKind::Full);
}

static void mergesChangesIntoOneRefresh() {
    EpdRefreshPolicy p;
    p.markDirty(R(0, 0, 9, 9), 0);
    p.markDirty(R(100, 200, 109, 209), 10);
    const auto r = p.poll(400, false);
    CHECK(r.kind == RefreshKind::Partial);
    CHECK(r.area.x1 == 0 && r.area.y1 == 0 && r.area.x2 == 109 && r.area.y2 == 209);
    CHECK(p.partialCount() == 1);
}

static void holdsWhileBusy() {
    EpdRefreshPolicy p;
    p.markDirty(R(0, 0, 9, 9), 0);
    CHECK(p.poll(500, true).kind == RefreshKind::None);
    CHECK(p.poll(600, false).kind == RefreshKind::Partial);
}

static void maxDeferBreaksContinuousChanges() {
    EpdRefreshPolicy p;
    uint32_t t = 0;
    RefreshKind got = RefreshKind::None;
    for (; t <= 2000 && got == RefreshKind::None; t += 10) {
        p.markDirty(R(0, 0, 9, 9), t);
        got = p.poll(t, false).kind;
    }
    CHECK(got == RefreshKind::Partial);
    CHECK(t - 10 >= p.config().max_defer_ms);
}

static void bigChangeIsPartial() {
    EpdRefreshPolicy p;
    p.markDirty(R(0, 0, 239, 200), 0);
    CHECK(p.poll(1000, false).kind == RefreshKind::Partial);
}

static void explicitFull() {
    EpdRefreshPolicy p;
    p.requestFull(0);
    const auto r = p.poll(1000, false);
    CHECK(r.kind == RefreshKind::Full);
    CHECK(r.area.x2 == 239 && r.area.y2 == 319);
}

static RefreshKind dispatch(EpdRefreshPolicy& p,uint32_t t,uint32_t count=76800) {
    auto screen=R(0,0,239,319);
    p.markDirty(screen,t);
    p.reconcile(screen,count);
    return p.poll(t+30,false).kind;
}
static void clockAndSparseChanges() {
    uint8_t a[128]={},b[128]={};
    a[0]=1;a[127]=1;
    uint32_t changed=0;
    auto d=diffWithin(a,b,16,R(0,0,15,7),&changed);
    CHECK(changed==2 && d.area()==128);
    EpdRefreshPolicy p;
    for(uint32_t i=0;i<24*60;++i)
        CHECK(dispatch(p,i*60000,500)==RefreshKind::Partial);
    CHECK(p.poll(86400000,false).kind==RefreshKind::None);
    CHECK(p.fullCount()==0);
    EpdRefreshPolicy sparse;
    for(uint32_t i=0;i<5000;++i) {
        sparse.transition(i*1000);
        CHECK(dispatch(sparse,i*1000,2)==RefreshKind::Partial);
    }
}
static void fastNavigationAndCancellation() {
    EpdRefreshPolicy p;
    p.interaction(500);
    p.markDirty(R(0,0,239,319),500);
    CHECK(p.poll(500,true).kind==RefreshKind::None);
    CHECK(p.poll(500,false).kind==RefreshKind::Partial);
    p.interaction(600);p.markDirty(R(5,5,20,20),600);
    p.reconcile(Rect{});CHECK(!p.pending());
    CHECK(p.poll(1000,false).kind==RefreshKind::None);
    p.requestFull(1010);
    p.reconcile(Rect{});CHECK(p.pending());
    CHECK(p.poll(1010+p.config().settle_ms,false).kind==RefreshKind::Full);
}
static void hourAndTransitionRequired(uint32_t start) {
    EpdRefreshPolicy p;
    p.requestFull(start);
    CHECK(p.poll(start+30,false).kind==RefreshKind::Full);
    for(uint32_t i=1;i<3600;++i) {
        uint32_t t=start+i*1000;
        p.transition(t);
        CHECK(dispatch(p,t)==RefreshKind::Partial);
    }
    uint32_t now=start+3600000;
    CHECK(dispatch(p,now)==RefreshKind::Partial);
    p.transition(now+100);
    CHECK(dispatch(p,now+600)==RefreshKind::Partial);
    p.transition(now+700);p.typing(now+700);
    CHECK(dispatch(p,now+700)==RefreshKind::Partial);
    p.transition(now+4000);
    CHECK(dispatch(p,now+4000)==RefreshKind::Full);
    for(uint32_t i=5;i<3604;++i) {
        p.transition(now+i*1000);
        CHECK(dispatch(p,now+i*1000)==RefreshKind::Partial);
    }
    p.transition(now+3604000);
    CHECK(dispatch(p,now+3604000)==RefreshKind::Full);
}
static void swipeToPin() {
    using Slide=jacce::ui::UnlockSlide;
    using R=Slide::Result;
    Slide slider;
    uint32_t t=UINT32_MAX-180;
    auto sample=[&](int x,int y,bool down,bool face=true){
        return slider.sample(x,y,down,216,46,t,face);
    };
    // Two reports can represent an entire stroke, including the final
    // coordinate on finger lift. The controller also sends empty lifts.
    CHECK(sample(24,22,true)==R::Consume);
    CHECK(sample(144,22,false)==R::Consume); // previous two-thirds threshold
    CHECK(sample(24,22,true)==R::Consume);
    CHECK(sample(161,22,false)==R::Consume);
    CHECK(sample(24,22,true)==R::Consume);
    CHECK(sample(162,22,false)==R::OpenPin);
    CHECK(sample(20,22,true)==R::Consume);
    CHECK(sample(-12,-269,false)==R::Consume);
    CHECK(sample(190,22,true)==R::Pass);
    CHECK(sample(20,22,true)==R::Pass);
    CHECK(sample(160,22,false)==R::Pass);
    CHECK(sample(42,22,true)==R::Consume);
    CHECK(sample(161,63,true)==R::Consume);
    CHECK(sample(162,63,true)==R::OpenPin);
    CHECK(sample(192,22,true,false)==R::Consume);
    CHECK(sample(8,12,false,false)==R::Consume);
    CHECK(sample(8,12,true,false)==R::Pass);
    CHECK(sample(8,12,false,false)==R::Pass);
    CHECK(sample(3,22,true)==R::Consume);
    CHECK(sample(227,-18,false)==R::OpenPin);
    auto missedStart=[&](int x,int y){
        CHECK(sample(x,y,true)==R::Pass);
        CHECK(sample(210,22,false)==R::Pass);
    };
    missedStart(-7,22);
    missedStart(2,22);
    missedStart(43,22);
    missedStart(3,3);
    missedStart(42,42);
    missedStart(22,2);
    missedStart(22,43);
    missedStart(56,50);
    missedStart(57,22);
    missedStart(20,-6);
    missedStart(20,51);
    for(int y:{-19,64}){
        CHECK(sample(12,10,true)==R::Consume);
        CHECK(sample(100,y,true)==R::Consume);
        CHECK(sample(225,18,false)==R::Consume);
    }
    CHECK(sample(14,32,true)==R::Consume);
    CHECK(sample(90,32,true,false)==R::Consume);
    CHECK(sample(213,32,false)==R::Consume);
    // A continuous stroke must never schedule a partial progress refresh.
    for(int x=20;x<162;x++){
        t+=6;
        CHECK(sample(x,22,true)==R::Consume);
        CHECK(!slider.showPreview(t));
    }
    CHECK(sample(227,-8,true)==R::OpenPin);
    CHECK(sample(0,0,false)==R::Consume);
    t=UINT32_MAX-230;
    CHECK(sample(18,30,true)==R::Consume);
    CHECK(sample(112,30,true)==R::Consume);
    CHECK(!slider.showPreview(t+399));
    CHECK(slider.showPreview(t+400));
    CHECK(!slider.showPreview(t+1200));
    CHECK(sample(112,30,false)==R::Consume);
}

static void pointerEdgesAndDrag() {
    jacce::ui::PointerQueue q;bool more;
    q.push(12,34,true);q.push(0,0,false);
    auto a=q.read(more);CHECK(a.down&&a.x==12&&a.y==34&&more);
    a=q.read(more);CHECK(!a.down&&a.x==12&&a.y==34&&!more);
    q.push(20,30,true);q.push(21,31,true);q.push(22,32,true);q.push(0,0,false);
    a=q.read(more);CHECK(a.down&&a.x==20&&more);
    a=q.read(more);CHECK(a.down&&a.x==22&&more);
    a=q.read(more);CHECK(!a.down&&a.x==22&&!more);
    for(auto x:{35,110,210}) q.push(x,290,true,true);
    q.push(0,0,false,true);
    for(auto x:{35,110,210}) {a=q.read(more);CHECK(a.down&&a.x==x&&more);}
    a=q.read(more);CHECK(!a.down&&!more&&a.x==210);
    for(size_t i=0;i<80;i++){q.push(10,20,true);q.push(10,20,false);}
    size_t read=0;do {a=q.read(more);++read;CHECK(read<40);}while(more);
    CHECK(!a.down);
}
static void arcadeEventOnly(){
    EpdRefreshPolicy p;
    p.arcade(true);
    for(uint32_t t=0;t<7200000;t+=1000){
        if(t%5000==0) p.transition(t);
        CHECK(dispatch(p,t)==RefreshKind::Partial);
    }
    p.transition(7200000,true);
    CHECK(dispatch(p,7200000)==RefreshKind::Full);
    for(uint32_t t=7201000;t<7300000;t+=1000){
        p.transition(t,true);
        CHECK(dispatch(p,t)==RefreshKind::Partial);
    }
    p.arcade(false);
    CHECK(dispatch(p,7300000)==RefreshKind::Partial);
}
static void simulatedPanelDay() {
    EpdPanelSim p(240,320,{705,1207},{});
    auto screen=R(0,0,239,319);
    std::vector<uint8_t> frame(76800);
    auto render=[&](uint32_t t){
        p.setFrame(frame,screen,t);
        p.tick(t+30);
        p.tick(t+1500);
    };
    p.requestFull(0);
    render(0);
    for(uint32_t m=1;m<=1440;++m) {
        frame.front()^=1;
        frame.back()^=1;
        render(m*60000);
    }
    CHECK(p.policy().fullCount()==1 && p.policy().partialCount()==1440);
    p.transition(87000000,false);
    frame[5]=1;
    render(87000000);
    CHECK(p.policy().fullCount()==1);
    for(uint32_t i=1;i<=5;++i){
        std::fill(frame.begin(),frame.end(),i%2);
        render(87000000+i*2000);
    }
    CHECK(p.policy().fullCount()==1);
    p.transition(88000000,false);
    frame[5]=0;
    render(88000000);
    CHECK(p.policy().fullCount()==2);
}
int main() {
    // A lost transfer must be retryable even when the frame diff is empty.
    EpdRefreshPolicy repair;
    repair.markDirty(R(2,30,112,81),100);
    CHECK(repair.poll(150,false).kind==RefreshKind::Partial);
    repair.requestFull(500);
    repair.reconcile(Rect{},0);
    CHECK(repair.poll(850,true).kind==RefreshKind::None);
    CHECK(repair.poll(851,false).kind==RefreshKind::Full);
    CHECK(!repair.pending());
    simulatedPanelDay();
    waitsForSettle();
    typingStreamsWithoutWaitingForTheWord();
    typingHoldsTheWearFullRefresh();
    bigAreaWhileTypingIsPartial();
    explicitFullWhileTyping();
    mergesChangesIntoOneRefresh();
    holdsWhileBusy();
    maxDeferBreaksContinuousChanges();
    bigChangeIsPartial();
    explicitFull();
    clockAndSparseChanges();
    fastNavigationAndCancellation();
    hourAndTransitionRequired(0);
    hourAndTransitionRequired(UINT32_MAX-2000000);
    arcadeEventOnly();
    pointerEdgesAndDrag();
    swipeToPin();
    std::puts("test_refresh_policy: all passed");
    return 0;
}
