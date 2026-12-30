#ifdef NDEBUG
#undef NDEBUG
#endif
#include "boards/tdeckmax/app/FieldCheck.h"
#include <cassert>
#include <initializer_list>
using namespace jacce::fw::field;
struct Test {
    Inputs i;
    Sequence s;
    uint32_t t;
    explicit Test(uint32_t start=0):t(start){
        s.begin(t);
        i.usb=i.safe=i.ready=i.online=i.timed=i.route=i.autoLte=i.free=i.serving=true;
    }
    Action advance(unsigned ms){t+=ms;return s.poll(t,i);}
    void start(){
        assert(advance(10)==Action::Power);
        assert(s.demand() && advance(1200)==Action::Fetch);
    }
    void drain(){
        start();
        i.result=1;
        advance(2000);
        assert(s.feed==2 && advance(1201)==Action::Fetch);
        i.result=-5;
        advance(500);
        assert(s.feed==3 && !s.demand() && s.isolate());
        assert(advance(3400)==Action::None);
    }
    void post(){
        drain();
        i.idle=true;
        assert(advance(11500)==Action::None);
        assert(advance(100)==Action::Trial);
        i.autoLte=i.online=i.route=false;
    }
};
int main(){
    Request legacy{0x46543544,~0x46543544u};
    assert(!legacy.take(true) && !legacy.first && !legacy.second);
    Request previous{0x44435335,~0x44435335u};
    assert(!previous.take(true) && !previous.first && !previous.second);
    Request oldGsm{0x484f4d35,~0x484f4d35u};
    assert(!oldGsm.take(true) && !oldGsm.first && !oldGsm.second);
    Request oldEdge{0x45475035,~0x45475035u};
    assert(!oldEdge.take(true) && !oldEdge.first && !oldEdge.second);
    Request oldScan{0x53434e35,~0x53434e35u};
    assert(!oldScan.take(true) && !oldScan.first && !oldScan.second);
    for(unsigned scenario=0;scenario<6;++scenario){
        Test m(0xffffb000u);
        m.s.begin(m.t,true);
        m.post();
        for(unsigned n=1;n<=3;++n){
            assert(m.s.scans==n && m.s.step==Step::Switch);
            m.s.ack=-1;
            m.advance(31000);
            m.i.restoreReady=true;
            assert(m.advance(4100)==Action::Restore);
            m.i.autoLte=true;
            m.i.retryManual=scenario!=1;
            m.i.rescan=scenario!=2;
            m.s.ack=scenario==3 ? -1 : 2;
            if(scenario==4)m.s.lost=1;
            m.advance(scenario==5 ? 410000u : 5000u);
            if(scenario || n==3){
                assert(m.s.restored && m.s.step==Step::Attach);
                break;
            }
            assert(m.s.restored && m.s.step==Step::Drain);
            assert(m.advance(29999)==Action::None);
            assert(m.advance(1)==Action::Trial && !m.s.restored && !m.s.ack);
            m.i.autoLte=m.i.retryManual=m.i.rescan=false;
        }
    }
    Test scan(0xffffb000u);
    scan.s.begin(scan.t,true);
    scan.post();
    assert(scan.s.manual && scan.advance(359999)==Action::None && scan.s.step==Step::Switch);
    assert(scan.advance(1)==Action::None && scan.s.step==Step::Restore);
    scan.i.autoLte=scan.i.retryManual=true;
    scan.advance(1000);
    assert(scan.s.restored && scan.s.step==Step::Attach);
    Request r{Request::tag,~Request::tag};
    assert(!r.take(false) && !r.take(true));
    r={Request::tag,~Request::tag};
    assert(r.take(true) && !r.take(true));
    for(unsigned n=0;n<3;++n){
        Test a;
        (n==0?a.i.usb:n==1?a.i.safe:a.i.ready)=false;
        assert(a.advance(200)==Action::None && a.advance(45000)==Action::None && !a.s.running());
    }
    for(uint32_t at:{0u,0xfffff000u}){
        Test cold(at);
        assert(cold.advance(50)==Action::Power);
        cold.i.route=cold.i.online=false;
        assert(cold.advance(105000)==Action::None && cold.s.feed==1);
        cold.i.route=cold.i.online=true;
        assert(cold.advance(3000)==Action::Fetch);
        cold.i.result=1;
        cold.advance(1000);
        assert(cold.s.feed==2 && cold.advance(1500)==Action::Fetch);
        Test late(at);
        late.advance(50);
        late.i.route=false;
        late.advance(195000);
        assert(late.s.feed==2 && late.s.demand());
        late.i.route=true;
        assert(late.advance(1500)==Action::Fetch);
        Lines line;
        line.sample(at,true,false,false,false);
        line.sample(at+100,true,false,false,true);
        line.sample(at+400,true,false,false,false);
        line.sample(at+1000,true,false,false,false);
        assert(!line.recorded);
        line.sample(at+1320,true,false,false,false);
        assert(line.recorded && line.at==at+1000 && line.longest==320);
        line.sample(at+1510,false,false,false,false);
        line.sample(at+1550,true,true,false,false);
        assert(line.longest==320);
        Test a(at);
        a.post();
        a.s.ack=13;
        a.advance(40);
        a.i.gsm=true;
        a.advance(5000);
        assert(a.s.stable==0);
        a.s.fresh=true;
        a.advance(500);
        a.advance(10000);
        assert(a.s.stable==10000);
        a.i.serving=false;
        a.advance(1);
        a.i.serving=true;
        a.advance(100);
        a.advance(30000);
        assert(a.s.stable==30000 && a.s.step==Step::Measure);
        a.advance(15000);
        assert(a.s.stable==45000 && a.s.step==Step::Restore);
        a.i.restoreReady=true;
        assert(a.advance(4000)==Action::Restore);
        a.i.autoLte=a.i.online=a.i.route=true;
        a.advance(1000);
        assert(a.s.restored && a.s.demand() && a.advance(1500)==Action::Fetch);
        a.i.result=1;
        a.advance(2000);
        assert(!a.s.running() && !a.s.isolate());
    }
    Test drop;
    drop.post();
    drop.i.failed=true;
    drop.advance(5000);
    assert(drop.s.lost==1 && drop.s.stable==0 && drop.s.isolate());
    drop.i.usb=false;
    drop.i.failed=false;
    drop.i.restoreReady=true;
    assert(drop.advance(5000)==Action::Restore);
    drop.i.autoLte=true;
    drop.advance(2000);
    assert(!drop.s.running() && drop.s.interrupted && drop.s.restored);
    Test busy;
    busy.drain();
    busy.i.autoLte=false;
    busy.i.idle=true;
    assert(busy.advance(87000)==Action::None && !busy.s.trial && busy.s.demand());
    Test cancel;
    cancel.start();
    cancel.i.safe=false;
    assert(cancel.advance(1000)==Action::Cancel && !cancel.s.running());
    Test denied;
    denied.post();
    denied.s.ack=-1;
    denied.advance(20);
    assert(denied.s.step==Step::Restore && !denied.s.stable);
    denied.i.autoLte=true;
    assert(denied.advance(100)==Action::None && !denied.s.attempts);
    denied.i.route=denied.i.online=true;
    assert(denied.advance(1300)==Action::Fetch);
    denied.i.usb=false;
    assert(denied.advance(100)==Action::Cancel && !denied.s.running());
    Test longSelect(0xffffb000u);
    longSelect.post();
    assert(longSelect.advance(244999)==Action::None && longSelect.s.step==Step::Switch);
    longSelect.advance(1);
    assert(longSelect.s.step==Step::Restore && !longSelect.s.stable);
    longSelect.i.restoreReady=true;
    assert(longSelect.advance(4001)==Action::Restore);
    longSelect.advance(159999);
    assert(longSelect.s.step==Step::Verify);
    longSelect.advance(1);
    assert(longSelect.s.step==Step::Restore);
    assert(longSelect.advance(4001)==Action::Restore);
    longSelect.i.autoLte=true;
    longSelect.advance(1200);
    assert(longSelect.s.restored && !longSelect.s.stable);
    for (unsigned scenario=0;scenario<5;++scenario) {
        Test m(0xffff0000u);
        m.post();
        m.s.ack=-1;
        m.advance(5);
        m.i.restoreReady=true;
        assert(m.advance(4001)==Action::Restore);
        m.i.autoLte=true;
        m.i.retryManual=true;
        m.s.ack=2;
        if(scenario==3)m.s.stable=100;
        m.advance(1000);
        assert(m.s.manual && m.s.step==Step::Drain && m.s.restored && !m.s.stable);
        assert(m.advance(15001)==Action::Trial && !m.s.ack && !m.s.restored);
        m.i.autoLte=false;
        m.s.ack=2;
        m.advance(1500);
        m.i.gsm=m.i.homeGsm=m.s.fresh=true;
        m.advance(500);
        m.advance(7999);
        assert(!m.s.packetDemand());
        m.advance(1);
        assert(m.s.packetDemand() && !m.s.reading);
        m.i.route=true;
        m.i.result=0;
        assert(m.advance(500)==Action::Fetch && m.s.reading);
        if(scenario==0) m.i.result=1;
        if(scenario==1) m.i.usb=false;
        if(scenario==2) m.i.gsm=false;
        if(scenario==3) m.i.homeGsm=false;
        auto action=m.advance(scenario==4 ? 80000 : 15000);
        assert(action==(scenario ? Action::Cancel : Action::None));
        assert(m.s.served==!scenario && !m.s.packetDemand() && !m.s.reading);
        m.i.route=false;
        if(m.s.step==Step::Measure)m.advance(165001);
        assert(m.s.step==Step::Restore && m.advance(4000)==Action::Restore);
        m.i.autoLte=true;
        m.advance(1000);
        assert(m.s.restored && !m.s.running());
    }
}
