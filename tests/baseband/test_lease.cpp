// Build with tests/host. The generated fixtures are sections of the board code.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "boards/tdeckmax/app/ModemLease.h"
#include "usbnet/SerialSession.h"
#include "usbnet/ClockCommand.h"
#include "ui/TaskMemory.h"
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

namespace jacce::fw::usbserial {
volatile Ticket retained{};
Session session;
}

namespace {
using jacce::fw::phone::ModemLease;
namespace usb = jacce::fw::usbserial;

void deadlineRace() {
    ModemLease lease;
    assert(!lease.busy() && !lease.held() && !lease.cancel() && !lease.grant());
    // Alternate forced orderings with unsynchronised races. Never rely on
    // timing or core count for coverage of either side of the deadline.
    constexpr unsigned rounds = 4096;
    std::atomic<unsigned> posted{0}, cancelled{0}, finished{0};
    bool granted = false;
    std::thread worker([&] {
        for (unsigned i=1; i<=rounds; ++i) {
            while (posted.load() != i) std::this_thread::yield();
            if (i%4 == 0) while (cancelled.load() != i) std::this_thread::yield();
            granted = lease.grant();
            finished.store(i);
        }
    });
    for (unsigned i=1; i<=rounds; ++i) {
        assert(lease.request() && lease.busy() && !lease.held() && !lease.request());
        posted.store(i);
        if (i%4 == 1) while (finished.load() != i) std::this_thread::yield();
        const bool expired = lease.cancel();
        cancelled.store(i);
        while (finished.load() != i) std::this_thread::yield();
        assert(expired != granted && lease.held() == granted && lease.busy() == granted);
        if (i%4 == 0) assert(expired);
        if (i%4 == 1) assert(granted);
        if (granted) {
            assert(!lease.request() && !lease.cancel() && !lease.grant());
            lease.release();
        }
        assert(!lease.busy());
    }
    worker.join();
}

// Model a task notification with clear-on-take semantics. Signals may arrive
// before the waiter blocks, including the final handback after a UART IRQ.
class Signal {
    std::mutex mutex;
    std::condition_variable changed;
    bool pending = false;
public:
    void give() {
        std::lock_guard<std::mutex> g(mutex);
        pending = true;
        changed.notify_one();
    }
    void take() {
        std::unique_lock<std::mutex> g(mutex);
        assert(changed.wait_for(g,std::chrono::seconds(5),[&]{ return pending; }));
        pending = false;
    }
};

uint32_t now = UINT32_MAX-250;
uint32_t millis() { return now; }
bool serialAllowed = false, serviceCard = false, sof = true;
int cable = 1;
int jacceUsbStatus(bool diag) { assert(!diag); return cable; }
bool usb_serial_jtag_is_connected() { return sof; }
struct Backend {
    void closeSerial() {
        usb::session.stop(usb::retained);
        serialAllowed = false;
    }
} backend;
#include "lease_link.inc"

bool armed() {
    return usb::retained.first == usb::Ticket::tag && usb::retained.second == ~usb::Ticket::tag;
}
void connect() {
    serialAllowed = sof = true;
    serviceCard = false;
    cable = 1;
    usb::session.start(now);
    now += 100;
    assert(jacceServiceLink() && armed());
}

struct Request {
    enum class Op { Maintenance, Power } op;
    int a, b, c, value;
};
enum class ReadPhase { Idle, Posted };
std::atomic<ReadPhase> readPhase{ReadPhase::Idle};
std::atomic<bool> networkConfigBusy{false}, maintenanceError{false}, retryAvailable{true};
std::atomic<bool> resetWindow{false};
std::vector<Request> requests;
std::mutex mtx;
ModemLease maintenanceLease;
Signal wake, waiting, proceed;
constexpr int task = 1, pdTRUE = 1, portMAX_DELAY = -1;
bool networkCommandPending() { return false; }
bool dataStarting() { return false; }
bool off() { return false; }
struct { bool busy=false; bool opening() { return busy; } } uart;
struct { bool busy=false; bool pending() { return busy; } } deferred;
struct { int bytes=0; int available() { return bytes; } } Serial1;
void xTaskNotifyGive(int t) { assert(t==task); wake.give(); }
void ulTaskNotifyTake(int clear, int timeout) {
    assert(clear==pdTRUE && timeout==portMAX_DELAY && maintenanceLease.held());
    waiting.give();
    proceed.take();
    wake.take();
}
bool setPower(bool on) {
    assert(on && !maintenanceLease.busy());
    std::lock_guard<std::mutex> g(mtx);
    requests.push_back({Request::Op::Power,0,0,0,1});
    wake.give();
    return true;
}
bool runWorker = false;
void delay(uint32_t ms) {
    if (runWorker) std::this_thread::yield();
    else now += ms;
}
#include "lease_api.inc"

void serviceWorker() {
    do {
#include "lease_worker.inc"
    } while (false);
}

void handoverGuards() {
    for (int mode=0; mode<4; ++mode) {
        assert(maintenanceLease.request());
        retryAvailable = mode!=0;
        uart.busy = mode==1;
        deferred.busy = mode==2;
        Serial1.bytes = mode==3 ? 1 : 0;
        serviceWorker();
        assert(!maintenanceLease.held() && maintenanceLease.cancel());
    }
    Serial1.bytes = 0;
}

void rejectedByPhone() {
    connect();
    runWorker = true;
    std::thread phone([] {
        wake.take();
        std::lock_guard<std::mutex> g(mtx);
        assert(requests.size()==1 && requests[0].op==Request::Op::Maintenance);
        requests.clear();
        // A pending incoming call can veto the handover before power-down.
        assert(maintenanceLease.cancel());
    });
    const auto start = now;
    assert(!acquireModem(jacceServiceLink));
    phone.join();
    runWorker = false;
    assert(now==start && requests.empty() && !maintenanceLease.busy() && armed());
}

void handover() {
    connect();
    networkConfigBusy = true;
    assert(!acquireModem(jacceServiceLink) && !maintenanceLease.busy());
    networkConfigBusy = false;
    readPhase = ReadPhase::Posted;
    assert(!acquireModem(jacceServiceLink) && requests.empty());
    readPhase = ReadPhase::Idle;
    maintenanceError = true;
    runWorker = true;
    std::thread phone([] {
        wake.take();
        {
            std::lock_guard<std::mutex> g(mtx);
            assert(requests.size()==1 && requests[0].op==Request::Op::Maintenance && requests[0].value==0);
            assert(!modemUartFault() && resetWindow);
            requests.clear();
        }
        serviceWorker();
        std::lock_guard<std::mutex> g(mtx);
        assert(!maintenanceLease.busy() && requests.size()==1);
        assert(requests[0].op==Request::Op::Power && requests[0].value==1);
        requests.clear();
    });
    assert(acquireModem(jacceServiceLink));
    for (int i=0; i<3; ++i) {
        waiting.take();
        assert(maintenanceLease.held() && !acquireModem(jacceServiceLink));
        // A receive interrupt must not give the phone access to the UART.
        wake.give();
        proceed.give();
    }
    waiting.take();
    for (int i=0; i<3600; ++i) {
        now += 1000;
        assert(jacceServiceLink() && armed());
    }
    // Release in the gap between the worker's held() check and its wait.
    releaseModem();
    proceed.give();
    phone.join();
    runWorker = false;
    assert(serialAllowed && armed() && !maintenanceLease.busy());
    usb::session.boot(usb::retained,true);
    assert(usb::session.resume(1,now) && !armed());
    now += 100;
    assert(jacceServiceLink() && armed());
}

void cancelledTransfer() {
    for (int mode=0; mode<3; ++mode) {
        connect();
        const auto start = now;
        if (mode==1) cable = 0;
        if (mode==2) sof = false;
        assert(!acquireModem(jacceServiceLink));
        assert(now-start == (mode==0 ? 20000u : mode==1 ? 100u : 8000u));
        assert(serialAllowed == (mode==0) && armed() == serialAllowed);
        assert(!maintenanceLease.busy() && !maintenanceLease.grant());
        wake.take();
        assert(requests.size()==2 && requests[0].value==0 && requests[1].value==1);
        assert(requests[0].op==Request::Op::Maintenance && requests[1].op==Request::Op::Power);
        requests.clear();
    }
}

void disconnect() {
    for (bool card : {false,true}) for (bool plugged : {false,true}) {
        connect();
        serviceCard = card;
        sof = false;
        if (!plugged) cable = 0;
        if (plugged) {
            now += 7900;
            assert(jacceServiceLink() && armed());
        }
        now += 100;
        assert(jacceServiceLink()==card && !serialAllowed && !armed());
        // An offline card update can continue but cannot reopen the serial port.
        cable = 1;
        sof = true;
        now += 5000;
        assert(jacceServiceLink()==card && !serialAllowed && !armed());
        usb::session.boot(usb::retained,true);
        assert(!usb::session.resume(1,now));
    }
}
}

int main() {
    using P=jacce::fw::usbserial::ClockCommand;
    P probe;
    auto block=[&](const char* row,uint32_t at){
        P::Op result=P::None;
        while(*row){auto op=probe.push(*row++,at);if(op!=P::None)result=op;}
        return result;
    };
    assert(block("JACCE5 STATUS\r\n",UINT32_MAX-10)==P::None);
    assert(block("JACCE5 RSS\n",980)==P::None);
    assert(block("JACCE5 RSS\n",990)==P::None);
    assert(block("junk junk junk junk JACCE5 STATUS\n",2000)==P::None);
    assert(block("JACCE5 RSS\1\n",2000)==P::None);
    assert(block("JACCE5 ",2000)==P::None);
    probe.reset();
    assert(block("STATUS\n",2000)==P::None);
    assert(block("JACCE5 STATUS\n",2000)==P::None);
    probe.beginFrame(1,false,false);
    assert(block("clock set 1800000000\n",3000)==P::None);
    probe.beginFrame(1,true,true);
    assert(block("clock set 1800000000\n",3000)==P::None);
    probe.beginFrame(1,true,false);
    assert(block("clock\r\n",3000)==P::Clock);
    assert(block("clock set 1800000000\n",3999)==P::None);
    for (auto line:{"clock set 1767225599\n","clock set 2145916800\n","clock set 9999999999\n",
                    "clock set 1900000000000\n","clock set 18+0000000\n","clock set 1800000000 \n",
                    "clock set 1800000000z\n","clock set 18\t0000000\n","xclock\n"})
        assert(block(line,4000)==P::None);
    assert(block("clock set 1767225600\n",4000)==P::SetClock && probe.epoch()==1767225600u);
    assert(block("clock set 2145916799\r",5000)==P::SetClock && probe.epoch()==2145916799u);
    assert(block("clock set ",6000)==P::None);
    assert(block("1800000000\n",8001)==P::None);
    assert(block("clock set ",8100)==P::None);
    probe.beginFrame(1,false,false);
    probe.beginFrame(1,true,true);
    assert(block("1800000000\n",8100)==P::None);
    probe.beginFrame(1,true,false);
    assert(block("clock set ",8500)==P::None);
    probe.beginFrame(2,true,true);
    assert(block("1800000000\n",8500)==P::None);
    assert(block("clock set 1800000000\n",8500)==P::None);
    probe.beginFrame(2,true,false);
    assert(block("clock set 1800000000\n",8500)==P::SetClock && probe.epoch()==1800000000u);
    probe.reset();
    assert(block("clock\n",9500)==P::None);
    assert(block("JACCE5 STATUS\n",9500)==P::None);
    assert(block("JACCE5 POWER\n",10499)==P::None);
    assert(block("JACCE5 POWER 1\n",10500)==P::None);
    assert(block("JACCE5 POWER\r\n",10500)==P::None);
    for(unsigned total=0;total<=48;total++){
        for(unsigned start=0;start<=48;start+=4){
            jacce::ui::tasks::Page page{start,total};
            page.clamp();
            assert(page.first%4==0 && (page.first<total || !total));
            assert(page.next()==(page.first+4<total));
        }
    }
    deadlineRace();
    handoverGuards();
    rejectedByPhone();
    handover();
    cancelledTransfer();
    disconnect();
    std::puts("PASS modem lease, notification handback, live serial, cable loss and host shutdown");
}
