#include "check.h"
#include "audio/CodecRest.h"
#include <thread>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <deque>
#include <functional>
#include "radio/RadioConstants.h"

namespace {
uint32_t clockMs;
uint32_t millis() { return clockMs; }
void delay(uint32_t n) { clockMs += n; }
void delayMicroseconds(unsigned) {}
void yield() { ++clockMs; }
enum { LOW, HIGH, INPUT, OUTPUT, MSBFIRST, SPI_MODE0, ONHIGH_WE };
#define IRAM_ATTR
int GPIO, attached, detached;
using gpio_num_t = int;
void gpio_ll_intr_disable(int*, unsigned) {}
void gpio_intr_enable(int) {}
void pinMode(int,int) {}
void digitalWrite(int,int) {}
int busyLevel = LOW;
int digitalRead(int pin) { return pin == 27 ? busyLevel : LOW; }
int digitalPinToInterrupt(int n) { return n; }
void attachInterrupt(int, void(*)(), int) { ++attached; }
void detachInterrupt(int) { ++detached; }
struct Log {
    void printf(const char*, ...) {}
    void println(const char* = "") {}
} Serial;
struct SPISettings { SPISettings(int,int,int) {} };
struct SharedSPILock { bool locked() const { return true; } };
struct SPIClass {
    unsigned messages = 0, pos = 0, op = 0, samples = 0;
    unsigned gains = 0, regAddress = 0;
    std::deque<int> irqs;
    void beginTransaction(SPISettings) { pos = 0; ++messages; }
    void endTransaction() {}
    uint8_t transfer(uint8_t v) {
        const auto i = pos++;
        if (!i) { op = v; return 0; }
        if (op == OP_WRITE_REGISTER_6X) {
            if (i==1) regAddress=unsigned(v)<<8;
            if (i==2) regAddress|=v;
            if (i==3 && regAddress==REG_LNA_6X && v==0x96) ++gains;
        }
        if (op == OP_GET_PACKET_TYPE_6X) return MODE_LONG_RANGE_MODE_6X;
        if (op == OP_GET_IRQ_STATUS_6X && i == 3 && !irqs.empty()) {
            int value = irqs.front();
            irqs.pop_front();
            return value;
        }
        if (op == OP_RX_BUFFER_STATUS_6X && i == 2) return 4;
        if (op == OP_PACKET_STATUS_6X && i == 2) return 150 + 2 * ++samples;
        if (op == OP_PACKET_STATUS_6X && i == 3) return 0xfc;
        if (op == OP_FIFO_READ_6X) return samples;
        return 0;
    }
};
struct {
    uint8_t regs[256]{}, reg = 0, val = 0;
    unsigned writes = 0, phase = 0;
    bool nack = false, stuck = false, rejectCut = false, motor = false;
    unsigned cuts = 0, starts = 0, failAt = 0;
    void beginTransmission(unsigned) { phase = 0; }
    void write(uint8_t b) { if (phase++ == 0) reg = b; else val = b; }
    int endTransmission(bool = true) {
        ++writes;
        if (nack || writes == failAt) return 1;
        if (phase == 2) regs[reg] = val;
        return 0;
    }
    int requestFrom(int,int) { return 1; }
    uint8_t read() { return regs[reg]; }
} Wire;
}
namespace jacce::hal { struct I2cGuard { ~I2cGuard() {} }; }
namespace handheld {
unsigned wakes = 0;
void serviceWake() { ++wakes; }
void serviceWakeFromIsr() {}
}
#include "radio/SX1262.cpp"
#include "hal/Haptics.cpp"
namespace jacce::hal {
Xl9555::Xl9555() : out_(0) {}
bool Xl9555::set(uint8_t pin, bool on) {
    CHECK_EQ(pin, XL9555_MOTOR_EN);
    if (on) ++Wire.starts;
    else {
        ++Wire.cuts;
        if (Wire.rejectCut) return false;
    }
    Wire.motor = on;
    return true;
}
bool Xl9555::readInputs(uint16_t& in) {
    in = (Wire.motor || Wire.stuck) ? (1u << XL9555_MOTOR_EN) : 0;
    return true;
}
}

TEST(radio_standby_and_rearm) {
    SPIClass spi;
    SX1262 r(&spi, 1, 2, 3, 4, 5, 6, -1);
    r.receive();
    r.receive();
    CHECK_EQ(attached, 1);
    r.sleep();
    CHECK_EQ(detached, 1);
    CHECK_EQ(spi.op, OP_SLEEP_6X);
    auto n = spi.messages;
    r.sleep();
    CHECK_EQ(spi.messages, n);
    r.receive();
    CHECK_EQ(attached, 2);
    r.sleep();
}

TEST(retire_rx_ends_on_irq_clear_and_rearms_after_retuning) {
    SPIClass spi;
    SX1262 r(&spi, 1, 2, 3, 4, 5, 6, 27);
    r.receive();
    r.packetAvailable = true;
    r.retireRx();
    CHECK_EQ(spi.op, OP_CLEAR_IRQ_STATUS_6X);
    CHECK(!r.packetAvailable);
    r.receive();
    CHECK_EQ(spi.op, OP_RX_6X);
    r.sleep();
}

TEST(sleep_observation_never_toggles_spi) {
    SPIClass spi;
    SX1262 r(&spi, 1, 2, 3, 4, 5, 6, 27);
    CHECK(!r.sleepRequested());
    r.receive();
    r.sleep();
    CHECK(r.sleepRequested());
    CHECK_EQ(spi.op, OP_SLEEP_6X);
    auto n = spi.messages;
    for (unsigned i=0; i<100; ++i) {
        busyLevel = i%2 ? HIGH : LOW;
        CHECK_EQ(r.sleepBusyHigh(),busyLevel==HIGH);
    }
    CHECK_EQ(spi.messages,n);
    busyLevel = LOW;
    r.receive();
    CHECK(!r.sleepRequested());
    CHECK_EQ(spi.op, OP_RX_6X);
    CHECK_EQ(spi.gains,1u);
    r.receive();
    CHECK_EQ(spi.gains,1u);
    r.sleep();
    r.setTxPower(14);
    CHECK_EQ(spi.gains,1u);
    r.receive();
    CHECK_EQ(spi.gains,2u);
    r.sleep();
}

TEST(radio_racing_fifo_and_bad_crc) {
    SPIClass spi;
    SX1262 r(&spi, 1, 2, 3, 4, 5, 6, -1);
    spi.irqs = {2,2,0};
    CHECK_EQ(r.parsePacket(), 4);
    CHECK_EQ(r.packetBuffer()[0], 2);
    auto n = spi.messages;
    CHECK_EQ(r.packetRssi(), -77);
    CHECK(r.packetSnr() == -1);
    CHECK_EQ(spi.messages, n);
    spi.irqs = {0x42,0};
    CHECK_EQ(r.parsePacket(), 0);
    spi.irqs = {2,2,2,2};
    CHECK_EQ(r.parsePacket(), 0);
    CHECK(r.packetAvailable);
    CHECK_EQ(handheld::wakes, 1u);
}

TEST(haptic_failed_bus_sleeps_when_recovered) {
    jacce::hal::Xl9555 io;
    jacce::hal::Haptics h;
    Wire = {};
    h.configure(io,true);
    CHECK(h.ready());
    CHECK(h.play(1));
    CHECK(h.busy());
    Wire.nack = true;
    CHECK(!h.busy());
    const unsigned before = Wire.writes;
    Wire.nack = false;
    delay(999);
    h.service();
    CHECK_EQ(Wire.writes, before);
    delay(1);
    h.service();
    CHECK_EQ(Wire.regs[1], 0x40);
    CHECK_EQ(Wire.regs[12], 0);
    const unsigned after = Wire.writes;
    delay(50000);
    h.service();
    CHECK_EQ(Wire.writes, after);
    CHECK(h.pulse(true));
    h.stop();
    CHECK_EQ(Wire.regs[1], 0x40);
    CHECK_EQ(Wire.regs[2], 0);
}

TEST(haptic_partial_start_and_lost_shutdown) {
    jacce::hal::Xl9555 io;
    jacce::hal::Haptics h;
    Wire = {};
    h.configure(io,false);
    CHECK_EQ(Wire.writes,0u);
    Wire.failAt = 4;
    Wire.rejectCut = true;
    h.configure(io,true);
    CHECK(!h.ready() && Wire.motor && !h.pulse(true));
    CHECK_EQ(Wire.regs[1],0x40);
    CHECK_EQ(Wire.cuts,1u);
    Wire.rejectCut = false;
    Wire.stuck = true;
    delay(999);
    h.configure(io,true);
    h.service();
    CHECK_EQ(Wire.cuts,1u);
    delay(1);
    h.service();
    CHECK_EQ(Wire.cuts,2u);
    Wire.stuck = false;
    delay(1999);
    h.service();
    CHECK_EQ(Wire.starts,1u);
    delay(1);
    h.service();
    CHECK_EQ(Wire.cuts,3u);
    CHECK(!Wire.motor);
    h.service();
    CHECK(h.ready() && Wire.motor && Wire.regs[1]==0x40);
    CHECK(h.pulse(true));
    Wire.rejectCut = true;
    h.configure(io,false);
    CHECK(!h.ready() && Wire.regs[1]==0x40 && !h.play(1));
    Wire.rejectCut = false;
    delay(1000);
    h.service();
    CHECK(!Wire.motor);
    const auto writes = Wire.writes;
    delay(60000);
    h.service();
    CHECK_EQ(Wire.writes,writes);
    CHECK_EQ(Wire.cuts,5u);
}

TEST(haptic_idle_stop_has_no_bus_cost) {
    jacce::hal::Xl9555 io;
    jacce::hal::Haptics h;
    Wire = {};
    h.configure(io,true);
    const auto init = Wire.writes;
    for(int i=0;i<100;++i) { h.stop(); h.service(); CHECK(!h.busy()); }
    CHECK_EQ(Wire.writes,init);
    CHECK(h.play(1));
    Wire.regs[12]=0;
    CHECK(!h.busy());
    CHECK_EQ(Wire.regs[1],0x40);
    const auto done = Wire.writes;
    h.stop();
    CHECK_EQ(Wire.writes,done);
    CHECK(h.pulse(true));
    h.stop();
    CHECK_EQ(Wire.regs[1],0x40);
    CHECK_EQ(Wire.regs[2],0);
}

TEST(haptic_stuck_go_timeout_and_rtp_isolation) {
    jacce::hal::Xl9555 io;
    jacce::hal::Haptics h;
    Wire = {};
    h.configure(io,true);
    for(bool poll : {false,true}) {
        clockMs=UINT32_MAX-995;
        CHECK(h.play(14));
        delay(1999);
        h.service();
        CHECK(h.busy());
        delay(1);
        if(poll) CHECK(!h.busy()); else h.service();
        CHECK_EQ(Wire.regs[12],0);
        CHECK_EQ(Wire.regs[1],0x40);
        CHECK(h.ready() && !h.busy());
    }
    CHECK(h.play(1));
    delay(1999);
    CHECK(h.pulse(true));
    delay(6000);
    h.service();
    CHECK(!h.busy());
    CHECK_EQ(Wire.regs[1],5);
    CHECK_EQ(Wire.regs[2],48);
    h.stop();
    CHECK_EQ(Wire.regs[2],0);
}

TEST(haptic_standby_failure_cuts_and_recovers) {
    for(bool reject : {false,true}) {
        jacce::hal::Xl9555 io;
        jacce::hal::Haptics h;
        Wire = {};
        h.configure(io,true);
        CHECK(h.pulse(true));
        Wire.nack=true;
        Wire.rejectCut=reject;
        h.stop();
        CHECK_EQ(Wire.cuts,0u);
        delay(999);
        h.service();
        CHECK_EQ(Wire.cuts,0u);
        delay(1);
        h.service();
        CHECK(!h.ready() && !h.play(1));
        CHECK_EQ(Wire.cuts,1u);
        CHECK(Wire.motor==reject);
        Wire.nack=Wire.rejectCut=false;
        if(reject){
            delay(999);
            h.service();
            CHECK_EQ(Wire.starts,1u);
            delay(1);
            h.service();
            CHECK(!Wire.motor && !h.ready());
        }
        h.service();
        CHECK(h.ready() && Wire.motor && Wire.regs[1]==0x40);
        CHECK_EQ(Wire.starts,2u);
        CHECK(h.pulse(true));
        h.stop();
        CHECK_EQ(Wire.regs[2],0);
    }
}

TEST(haptic_every_init_transaction_can_fail) {
    jacce::hal::Xl9555 io;
    jacce::hal::Haptics reference;
    Wire = {};
    reference.configure(io,true);
    CHECK(reference.ready());
    const unsigned count = Wire.writes;
    CHECK(count > 10);
    for (unsigned i=1;i<=count;++i) {
        jacce::hal::Haptics h;
        Wire = {};
        Wire.failAt = i;
        clockMs = UINT32_MAX-500;
        h.configure(io,true);
        CHECK(!h.ready() && !Wire.motor && Wire.regs[1] == 0x40);
        CHECK_EQ(Wire.cuts,1u);
        delay(999);
        h.service();
        CHECK(!h.ready());
        delay(1);
        h.service();
        CHECK(h.ready() && Wire.motor && Wire.regs[1] == 0x40);
        const auto writes = Wire.writes;
        delay(60000);
        h.service();
        CHECK_EQ(Wire.writes,writes);
    }
}

static int codecIdleRegister(uint8_t address) {
    switch(address){
        case 0x01: return 0xc0;
        case 0x0d: return 0xfc;
        case 0x0e: return 0x6a;
        case 0x12: return 0x02;
        default: return -1;
    }
}

TEST(codec_silent_failure_and_unreadable_register) {
    static unsigned fault,bit,reads;
    static bool missing;
    for (unsigned address : {1u,13u,14u,18u}) for(unsigned i=0;i<8;i++){
        fault=address;bit=1u<<i;reads=0;missing=false;
        handheld::voice::CodecRest rest([](uint8_t reg){
            ++reads;
            if(reg!=fault)return codecIdleRegister(reg);
            return missing ? -1 : codecIdleRegister(reg)^int(bit);
        });
        unsigned probes=0,writes=0;
        auto probe=[&]{++probes;return true;};
        auto write=[&](uint8_t,uint8_t){++writes;return true;};
        clockMs=UINT32_MAX-900;
        rest.release(nullptr,write,millis);
        const auto firstReads=reads;
        delay(999);rest.service(probe,write,millis);
        CHECK_EQ(reads,firstReads);
        CHECK_EQ(writes,15u);
        const unsigned mask=address==1?0x3f:address==13?0xff:address==14?0x60:3;
        const bool mismatch=mask&bit;
        bit=0;
        delay(1);rest.service(probe,write,millis);
        CHECK_EQ(writes,mismatch?30u:15u);
        CHECK_EQ(probes,mismatch?1u:0u);
        const auto stable=reads;
        delay(60000);rest.service(probe,write,millis);
        CHECK_EQ(reads,stable);
        missing=true;
        rest.release(nullptr,write,millis);
        const auto prev=writes;
        delay(1000);rest.service(probe,write,millis);
        missing=false;
        delay(2000);rest.service(probe,write,millis);
        CHECK_EQ(writes,prev);
        const auto recovered=reads;
        delay(60000);rest.service(probe,write,millis);
        CHECK_EQ(reads,recovered);
    }
}

TEST(codec_suspend_nack_at_each_step) {
    constexpr uint16_t expected[] = {
        0x3200,0x1700,0x0eff,0x1202,0x1400,0x0dfa,0x1500,0x0210,
        0x0000,0x001f,0x0130,0x0100,0x4500,0x0dfc,0x0200
    };
    for (unsigned fail=1;fail<=15;++fail) {
        handheld::voice::CodecRest rest(codecIdleRegister);
        int local, other;
        unsigned probes=0, writes=0;
        auto probe = [&]{ ++probes; return true; };
        auto write = [&](uint8_t reg,uint8_t val) {
            CHECK_EQ((reg<<8)|val, expected[writes%15]);
            return ++writes != fail;
        };
        clockMs=UINT32_MAX-400;
        CHECK(rest.claim(&local));
        CHECK(!rest.claim(&other));
        rest.release(&other,write,millis);
        CHECK_EQ(writes,0u);
        rest.release(&local,write,millis);
        CHECK_EQ(writes,15u);
        delay(999);
        rest.service(probe,write,millis);
        CHECK_EQ(probes,0u);
        delay(1);
        rest.service(probe,write,millis);
        CHECK_EQ(writes,30u);
        delay(60000);
        rest.service(probe,write,millis);
        CHECK_EQ(probes,1u);
        CHECK_EQ(writes,30u);
    }
}

TEST(codec_absent_and_new_stream) {
    handheld::voice::CodecRest rest(codecIdleRegister);
    int player, recorder;
    unsigned probes=0, writes=0;
    bool present=false;
    auto write = [&](uint8_t,uint8_t){ ++writes; return present; };
    auto probe = [&]{ ++probes; return present; };
    rest.release(nullptr,write,millis);
    CHECK_EQ(writes,15u);
    for (unsigned wait : {1000u,2000u,4000u,8000u,16000u,30000u,30000u}) {
        const unsigned prior=probes;
        delay(wait-1);
        rest.service(probe,write,millis);
        CHECK_EQ(probes,prior);
        delay(1);
        rest.service(probe,write,millis);
        CHECK_EQ(probes,prior+1);
        CHECK_EQ(writes,15u);
    }
    CHECK(rest.claim(&player));
    rest.absent(&player,millis());
    CHECK(rest.claim(&recorder));
    present=true;
    delay(60000);
    rest.service(probe,write,millis);
    CHECK_EQ(writes,15u);
    CHECK(rest.owns(&recorder));
    rest.release(&recorder,write,millis);
    CHECK_EQ(writes,30u);
    delay(60000);
    rest.service(probe,write,millis);
    CHECK_EQ(writes,30u);
}

TEST(codec_recovery_and_claim_are_exclusive) {
    handheld::voice::CodecRest rest(codecIdleRegister);
    int recorder;
    std::atomic<bool> inProbe{false}, requesting{false}, granted{false};
    std::atomic<unsigned> writes{0};
    rest.release(nullptr,[](uint8_t,uint8_t){return false;},millis);
    delay(1000);
    std::thread capture([&]{
        while (!inProbe.load()) std::this_thread::yield();
        requesting=true;
        granted=rest.claim(&recorder);
    });
    bool interleaved=false;
    rest.service([&]{
        inProbe=true;
        while (!requesting.load()) std::this_thread::yield();
        return true;
    },[&](uint8_t,uint8_t){
        ++writes;
        std::this_thread::yield();
        interleaved |= granted.load();
        return true;
    },millis);
    capture.join();
    CHECK(granted.load() && rest.owns(&recorder));
    CHECK(!interleaved && writes==15);
}

int main() { return jacce_test::runAll(); }
