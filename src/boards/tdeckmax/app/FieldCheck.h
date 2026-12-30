#pragma once
#include <cstdint>

namespace jacce::fw::field {
// A one-use manufacturing test invitation, separate from the USB session.
// Only the installer may set it, after verifying the complete image. It
// grants no access to the UI, to data or to the command interpreter.
struct Request {
    uint32_t first, second;
    // Match the exact request tag before allowing a band change.
    static constexpr uint32_t tag=0x52534335;
    bool take(bool resuming) volatile {
        const bool ok=resuming && first==tag && second==~tag;
        first=0;second=0;
        return ok;
    }
};
void boot(bool resuming);

enum class Step : uint8_t { Off, Host, Attach, Feed, Drain, Switch, Measure, Restore, Verify, End };
enum class Action : uint8_t { None, Power, Fetch, Cancel, Trial, Restore };
struct Inputs {
    bool usb=false, safe=false, ready=false, online=false, timed=false, route=false;
    bool autoLte=false, free=false, idle=false, failed=false, restoreReady=false;
    bool gsm=false, serving=false, homeGsm=false, retryManual=false;
    bool rescan=false;
    int result=0;
};
// UART data bits and normal RI pulses can look low in individual samples.
// Qualify only a sustained run with EN asserted and PWRKEY released.
// GPIO observations are evidence of line state, never proof of rail voltage.
struct Lines {
    uint32_t first=0, last=0, at=0, longest=0;
    unsigned flags=0, samples=0;
    bool low=false, recorded=false;
    void sample(uint32_t now,bool enabled,bool pressed,bool rx,bool ri){
        flags=unsigned(enabled)|unsigned(pressed)<<1|unsigned(rx)<<2|unsigned(ri)<<3;
        ++samples;
        if(flags!=1){low=false;return;}
        if(!low || now-last>500){low=true;first=now;}
        last=now;
        const auto dt=now-first;
        if(dt>longest)longest=dt;
        if(dt>=300 && !recorded){recorded=true;at=first;}
    }
};
struct Sequence {
    Step step=Step::Off;
    uint32_t at=0, start=0, servingAt=0, stable=0;
    unsigned feed=1, lost=0, attempts=0;
    unsigned scans=0;
    int ack=0;
    bool fresh=false, trial=false, restored=false, interrupted=false, attached=false;
    bool manual=false, packet=false, reading=false, fetched=false, served=false;
    uint32_t fetchAt=0;
    void begin(uint32_t now,bool scanOnly=false){start=now;manual=scanOnly;enter(Step::Host,now);}
    bool running() const {return step!=Step::Off && step!=Step::End;}
    bool packetDemand() const {return step==Step::Measure && packet;}
    bool demand() const {return step==Step::Attach || step==Step::Feed || packetDemand();}
    bool isolate() const {return step>=Step::Drain && step<=Step::Verify;}
    void enter(Step s,uint32_t now){step=s;at=now;}
    void next(uint32_t now) {
        ++feed;
        enter(feed==2 ? Step::Attach : feed==3 ? Step::Drain : Step::End,now);
    }
    // Both elapsed times and serving windows remain valid across tick wrap.
    Action poll(uint32_t now,const Inputs& i) {
        using A=Action;
        if(!running())return A::None;
        const auto dt=now-at;
        if(step==Step::Host){
            if(dt>=45000)enter(Step::End,now);
            else if(i.usb && i.safe && i.ready){
                enter(Step::Attach,now);
                return A::Power;
            }
            return A::None;
        }
        const bool stop=!i.usb || !i.safe || now-start>=950000u;
        if(stop){
            interrupted=true;
            if(!trial || restored || now-start>=1200000u){
                const bool active=step==Step::Feed || reading;
                reading=packet=false;
                enter(Step::End,now);
                return active ? A::Cancel : A::None;
            }
            // A posted change must be reconciled, even on USB loss. The
            // independent SIM-scoped rollback survives an interrupted boot.
            if(step!=Step::Restore && step!=Step::Verify)enter(Step::Restore,now);
            packet=false;
            if(reading){reading=false;return A::Cancel;}
        }
        const uint32_t elapsed=now-at;
        switch(step){
        case Step::Attach:
            if(i.online && i.timed && i.route && i.free && elapsed>=1200){
                enter(Step::Feed,now);
                return A::Fetch;
            }
            // Allow over 100 s for cold registration including one
            // modem retry. A missed window must not skip the next source.
            if(elapsed>=(feed==1 ? 195000u : 95000u))next(now);
            break;
        case Step::Feed:
            if(i.result)next(now);
            else if(!i.route || elapsed>=80000){
                next(now);
                return A::Cancel;
            }
            break;
        case Step::Drain:
            // Let the PPP close and network signalling settle before the
            // band test. Leave the modem's packet domain alone.
            if(elapsed>=90000){enter(Step::Attach,now);break;}
            if(elapsed>=(scans ? 30000u : 15000u) && i.ready && i.free && i.idle && i.autoLte){
                trial=true;ack=0;fresh=false;
                if(manual)++scans;
                restored=false;
                enter(Step::Switch,now);
                return A::Trial;
            }
            break;
        case Step::Switch:
            if(ack==(manual ? 2 : 13))enter(Step::Measure,now);
            else if(ack<0 || i.failed || elapsed>=(manual ? 360000u : 245000u)){
                if(i.failed)++lost;
                enter(Step::Restore,now);
            }
            break;
        case Step::Measure:
            if(i.failed){
                ++lost;packet=false;enter(Step::Restore,now);
                if(reading){reading=false;return A::Cancel;}
                break;
            }
            if(fresh && i.gsm && i.serving){
                if(!attached){attached=true;servingAt=now;}
                auto span=now-servingAt;
                if(span>stable)stable=span;
            }else attached=false;
            // The very same PPP and HTTPS path as on LTE. Never credit a
            // response completed after a roaming transition or a RAT change.
            packet=attached && i.homeGsm && now-servingAt>=8000 && !fetched;
            if(reading){
                if(!packet || !i.route || now-fetchAt>=80000){
                    reading=packet=false;fetched=true;
                    return A::Cancel;
                }
                if(i.result){
                    served=i.result==1;
                    reading=packet=false;fetched=true;
                }
            }
            if(elapsed>=165000 || (stable>=45000 && (!packet || (!reading && elapsed>=85000)))){
                packet=false;enter(Step::Restore,now);
                if(reading){reading=false;fetched=true;return A::Cancel;}
            }else if(packet && !reading && i.route && i.timed && i.free){
                reading=true;fetchAt=now;
                return A::Fetch;
            }
            break;
        case Step::Restore:
        case Step::Verify:
            if(i.autoLte && i.serving && i.idle){
                restored=true;
                // A second path may start only after the modem has confirmed
                // the original bands, AUTO and the home network again.
                // A missing row on a complete list can be transient. Wait
                // on the restored network before another independent scan.
                // Never retry a selection, a timeout or an interrupted scan.
                if(manual && scans<3 && !interrupted && !lost && !fetched && !stable &&
                   attempts==1 && ack==2 && i.retryManual && i.rescan && now-start<400000u){
                    attempts=0;
                    enter(Step::Drain,now);
                }else if(!interrupted && !manual && stable<45000u && !fetched && i.retryManual &&
                   now-start<590000u){
                    manual=true;attempts=0;attached=false;stable=0;
                    enter(Step::Drain,now);
                }else enter(interrupted || fetched ? Step::End : Step::Attach,now);
            }else if(step==Step::Verify){
                if(elapsed>=160000 || (ack<0 && elapsed>=5000))enter(Step::Restore,now);
            }else if(i.restoreReady && i.idle && elapsed>=4000 && attempts<2){
                ++attempts;ack=0;enter(Step::Verify,now);
                return A::Restore;
            }else if(elapsed>=180000)enter(Step::End,now);
            break;
        default:break;
        }
        return A::None;
    }
};
}
