#!/usr/bin/env python3
"""Exercise the MAX energy frame and its real service setters with simulated hardware."""
from pathlib import Path
import subprocess
import tempfile


src = Path(__file__).resolve().parents[1] / "src"
app = src / "boards/tdeckmax/app"


def function(file, signature):
    source = (app / file).read_text(encoding="utf-8")
    start = source.index("\n" + signature) + 1
    return source[start:source.index("\n}", start) + 2] + "\n"


frame = function("FirmwareBackend.cpp", "power::EnergyPolicy FirmwareBackend::applyEnergyPolicy(")
pm = "PowerManager.cpp"
code = r"""
#include <atomic>
#include <cassert>
#include <cstdio>
#include "boards/tdeckmax/app/StandbyContext.h"
#include "ui/Bluetooth.h"
#include "modem/ModemCore.h"

bool audio=false, touch=false;
bool jacceMemoForeground(){return audio;}
void jacceTouchStandby(bool on){touch=on;}
namespace handheld {
unsigned wakes=0;
void serviceWake(){++wakes;}
}
namespace jacce {
namespace ui::shell {
bool started=true, locked=false, reading=false;
bool running(){return started;}
bool ownerUnlocked(){return !locked;}
bool idlePage(){return reading;}
}
namespace hal::motion {
bool raw=false;
bool rawActive(){return raw;}
}
namespace fw {
namespace phone {
std::atomic<uint32_t> watchdogMs{3000};
std::atomic<bool> standbyRequested{false};
bool task=true, starting=false, powered=false;
power::ModemPath path=power::ModemPath::Unknown;
unsigned wakes=0;
bool dataStarting(){return starting;}
bool off(){return !powered;}
power::ModemPath standbyPath(){return path;}
void xTaskNotifyGive(bool live){assert(live);++wakes;}
""" + function("Telephony.cpp", "void setStandby(") + r"""
}
namespace datalink { bool stopping=false; bool closing(){return stopping;} }
namespace btchat { bt::Phase phase=bt::Phase::Off; bt::Phase currentPhase(){return phase;} }
namespace utilityworker { bool online=false; bool networkActive(){return online;} }
namespace baseband::ota {
enum class State { Idle, Downloading };
State current=State::Idle;
State state(){return current;}
}
namespace mesh {
std::atomic<uint8_t> idleProfile{UINT8_MAX};
struct Gnss {bool powered=false;} receiver;
Gnss gnss(){return receiver;}
""" + function("Mesh.cpp", "void setEnergyPolicy(") + r"""
}
namespace espnowchat { struct {bool active=false;} state; }
namespace wifi {
power::EnergyPolicy energy{model::EnergyProfile::Balanced,false};
bool waitingRound=false;
unsigned failedRounds=0,triedInRound=0;
""" + function("WifiLink.cpp", "void setEnergyPolicy(") + r"""
}
namespace pm {
using Hold=power::SleepHold;
uint16_t standbyFloor=0, wantedFloorMhz=80, minimumClock=10;
bool sleepWanted=true, sleepOn=true;
std::atomic<uint16_t> receiveInterval{0};
unsigned configurations=0,waited=0;
bool locks[power::holdCount]{};
bool lightSleep(){return sleepOn;}
bool configure(bool requested){
    assert(requested==sleepWanted);
    ++configurations;
    return !standbyFloor || standbyFloor>=minimumClock;
}
void hold(Hold owner,bool value){locks[unsigned(owner)]=value;}
void networkWait(Hold owner,uint32_t ms){assert(owner==Hold::Irc);waited=ms;}
""" + function(pm, "void setStandbyFloor(") + function(pm, "void setReceiveInterval(") + function(pm, "void receiveWait(") + r"""
}
struct FirmwareBackend {
    bool on_usb_=false,lighting_awake_=false,alert=false;
    unsigned logs=0;
    bool alertActive(){return alert;}
    void logPower(model::Model&,uint32_t,bool attached,bool standby){
        assert(attached==on_usb_ && standby==touch);
        ++logs;
    }
    power::EnergyPolicy applyEnergyPolicy(model::Model&,uint32_t);
};
""" + frame + r"""

using namespace model;
using power::ModemPath;
using power::standbyMeter;
using namespace ui;
FirmwareBackend backend;
Model m;
auto& cfg=m.settings;
auto& st=m.status;
uint32_t now=UINT32_MAX-999u;
unsigned frames=0;

enum class Work { None, Tool, Transfer, Send, Directory, Connect, Identify, Greet,
                  Download, Starting, Closing, Online, Recovering };
void work(Work job){
    using W=Work;
    st.tool_busy=job==W::Tool;
    utilityworker::online=job==W::Transfer;
    m.rrc.sending=job==W::Send;
    m.rrc.directory_pending=job==W::Directory;
    m.rrc.phase=job==W::Connect?RrcPhase::Connecting:
                job==W::Identify?RrcPhase::Identifying:
                job==W::Greet?RrcPhase::Greeting:
                job==W::Online?RrcPhase::Online:
                job==W::Recovering?RrcPhase::Recovering:RrcPhase::Off;
    baseband::ota::current=job==W::Download?baseband::ota::State::Downloading:baseband::ota::State::Idle;
    phone::starting=job==W::Starting;
    datalink::stopping=job==W::Closing;
}

void check(Work job){
    work(job);
    ++frames;
    now+=17;
    const unsigned p=unsigned(cfg.energy_profile);
    const bool quiet=!backend.on_usb_ && !backend.lighting_awake_ && !audio && !backend.alert &&
                     !m.call.preparing && m.call.state==CallState::Idle;
    const bool locked=quiet && shell::started && shell::locked;
    const bool reader=quiet && shell::reading;
    const bool transfer=job>=Work::Tool && job<=Work::Download;
    const bool ppp=st.data==DataLink::Starting || st.data==DataLink::Up ||
                   job==Work::Starting || job==Work::Closing;
    // The CPU floor is independent of permission to put the modem to sleep.
    unsigned floor=0;
    if (!transfer && (reader||locked)) {
        if (ppp) floor=locked && p==2 ? 40 : 0;
        else floor=locked ? 40u>>p : 40;
    }
    const bool rest=pm::sleepOn && job!=Work::Tool && (locked || (reader && p==2 && !transfer));
    const bool extended=locked && (cfg.lte_watchdog==1 || cfg.lte_watchdog==2);
    const unsigned guard=!extended?3000u:p==0?30000u:p==1?60000u:cfg.lte_watchdog==2?300000u:90000u;
    const unsigned next=locked && !transfer ? p : UINT8_MAX;
    const bool wakeModem=phone::task && (phone::standbyRequested!=rest ||
                                       (rest && phone::watchdogMs!=guard));
    const bool wakeMesh=mesh::idleProfile!=next;
    const bool wakeWifi=wifi::energy.standby && (!locked || espnowchat::state.active);
    wifi::waitingRound=true;
    wifi::failedRounds=wifi::triedInRound=2;
    const unsigned phoneBefore=phone::wakes,meshBefore=handheld::wakes,logs=backend.logs;
    const unsigned clocks=pm::configurations+(pm::standbyFloor!=floor);
    const auto signature=standbySignature(m,mesh::receiver.powered,espnowchat::state.active,
                                           pm::sleepOn,btchat::phase!=bt::Phase::Off);
    const auto services=cfg.lteMode();
    const auto data=cfg.lte_data;
    const auto preferred=cfg.lte_data_preference;
    const auto wifiState=st.wifi;
    const auto link=st.data;
    const auto modem=st.modem;
    st.battery_minutes=91;
    touch=!locked;
    const auto policy=backend.applyEnergyPolicy(m,now);
    assert(policy.standby==locked && policy.profile==cfg.energy_profile && touch==locked);
    assert(pm::locks[unsigned(pm::Hold::Audio)]==audio && pm::locks[unsigned(pm::Hold::Usb)]==backend.on_usb_);
    assert(pm::standbyFloor==floor && pm::configurations==clocks);
    assert(phone::standbyRequested==rest && phone::watchdogMs==guard && phone::wakes==phoneBefore+wakeModem);
    assert(mesh::idleProfile==next && handheld::wakes==meshBefore+wakeMesh);
    assert(wifi::energy.profile==cfg.energy_profile && wifi::energy.standby==(locked&&!espnowchat::state.active));
    assert(wifi::waitingRound==!wakeWifi && wifi::failedRounds==(wakeWifi?0u:2u) &&
           wifi::triedInRound==(wakeWifi?0u:2u));
    pm::receiveWait(pm::Hold::Irc,37);
    assert(pm::waited==(!locked||p==0?37u:125u*p));
    assert(st.battery_minutes==(backend.on_usb_?UINT16_MAX:91));
    assert(backend.logs==logs+cfg.power_log);
    assert(standbyMeter.signature==signature && standbyMeter.enabled==locked);
    assert(standbyMeter.modem==phone::powered);
    assert(standbyMeter.path==(phone::powered?phone::path:ModemPath::Unknown));
    const auto& env=standbyMeter.environment;
    assert(env.registration==(phone::powered?st.registration:-1) && env.bluetooth==unsigned(btchat::phase));
    assert(env.radio==power::loraRest.load() && bool(env.devices&32u)==hal::motion::raw);
    assert(cfg.lteMode()==services && cfg.lte_data==data && cfg.lte_data_preference==preferred);
    assert(st.modem==modem && st.wifi==wifiState && st.data==link);
    assert(standbySignature(m,mesh::receiver.powered,espnowchat::state.active,
                            pm::sleepOn,btchat::phase!=bt::Phase::Off)==signature);
}

void radios(unsigned mask){
    cfg.radio_silence=mask&32;
    cfg.wifi_on=mask&1;
    cfg.bluetooth_on=mask&2;
    cfg.lora_power=mask&4;
    cfg.gnss_on=mask&8;
    // A worker can still own the station while a new setting propagates.
    espnowchat::state.active=mask&16;
    st.wifi=cfg.wifiOn()?WifiState::Connected:WifiState::Off;
    btchat::phase=cfg.bluetooth_on&&!cfg.radio_silence?bt::Phase::Connected:bt::Phase::Off;
    power::loraRest=cfg.lora_power?power::LoRaRest::Active:power::LoRaRest::High;
    st.lora_ok=cfg.lora_power;
    mesh::receiver.powered=cfg.gnss_on;
}
void matrix(){
    // Cross preferences with live states, including old link state at handoff.
    for(unsigned profile=0;profile<3;++profile){
        cfg.energy_profile=EnergyProfile(profile);
        for(unsigned service=0;service<6;++service){
            const auto mode=service==0?LteMode::Off:service==1?LteMode::Voice:
                            service<4?LteMode::Data:LteMode::Both;
            cfg.lte_data=LteData::Off;
            cfg.lte_data_preference=(service&1)?LteData::Always:LteData::OnDemand;
            cfg.setLteMode(mode);
            assert(cfg.lteMode()==mode);
            for(auto state:{ModemState::Off,ModemState::Registering,ModemState::Idle}){
                st.modem=state;
                phone::powered=state!=ModemState::Off;
                st.registration=state==ModemState::Idle?1:0;
                for(auto data:{DataLink::Down,DataLink::Starting,DataLink::Up,DataLink::Failed}){
                    st.data=data;
                    phone::path=data==DataLink::Down?ModemPath::Direct:ModemPath::Mux;
                    for(unsigned mask=0;mask<64;++mask){
                        radios(mask);
                        for(unsigned client=0;client<4;++client){
                            backend.on_usb_=client&1;
                            shell::locked=client&2;
                            for(unsigned choice:{0u,1u,2u,255u}){
                                cfg.lte_watchdog=choice;
                                for(unsigned job=0;job<=unsigned(Work::Recovering);++job)
                                    check(Work(job));
                            }
                        }
                    }
                }
            }
        }
    }
    std::printf("PASS %u frames: radio settings, registration, data, USB, lock, profiles and services\n",frames);
}
void transitions(){
    const unsigned before=frames;
    cfg.lte_watchdog=2;
    for(unsigned p=0;p<3;++p){
        cfg.energy_profile=EnergyProfile(p);
        for(unsigned mask=0;mask<4096;++mask){
            radios(mask&1?31:0);
            shell::started=mask&2;
            shell::locked=mask&4;
            shell::reading=mask&8;
            backend.on_usb_=mask&16;
            backend.lighting_awake_=mask&32;
            backend.alert=mask&64;
            audio=mask&128;
            m.call.preparing=mask&256;
            pm::sleepOn=mask&512;
            cfg.power_log=mask&1024;
            hal::motion::raw=mask&2048;
            for(auto state:{CallState::Idle,CallState::Dialing,CallState::Alerting,CallState::Incoming,CallState::Active}){
                m.call.state=state;
                check(Work::None);
                check(Work::None);
                check(Work::Transfer);
                check(Work::Tool);
            }
        }
    }
    std::printf("PASS %u frames: wake, alerts, voice, audio, idle page and repeated notifications\n",frames-before);
}
}
}
int main(){
    using namespace jacce::fw;
    matrix();
    transitions();
    pm::minimumClock=40;
    pm::setStandbyFloor(10);
    assert(pm::standbyFloor==40);
    const unsigned clocks=pm::configurations;
    pm::setStandbyFloor(20);
    assert(pm::configurations==clocks);
    pm::setStandbyFloor(0);
    assert(pm::standbyFloor==0);
}
"""

with tempfile.TemporaryDirectory() as directory:
    exe = Path(directory) / "energy_matrix"
    subprocess.run(["g++", "-std=c++17", "-Wall", "-Werror", "-O1", "-no-pie",
                    "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    "-I" + str(src), "-x", "c++", "-", "-o", str(exe)],
                   input=code, text=True, check=True)
    subprocess.run([exe], check=True, timeout=60)
