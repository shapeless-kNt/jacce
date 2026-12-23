// Exercise the real Bulk-Only Transport state machine through its public API.
// Direct calls to read10_cb/write10_cb miss oversized transfers to the USB core.
#include <cassert>
#include <cstdio>
#include "MassStorage.h"
#include "device/dcd.h"
#include "device/usbd_pvt.h"

extern "C" bool jacce_msc_idle(uint32_t*);
extern "C" void jacce_storage_descriptors(const uint8_t*, bool, bool);

namespace {
constexpr uint8_t Out = 0x01, In = 0x81;
constexpr unsigned Blocks = 512, MaxChunk = 4096;
struct Transfer {
    uint8_t ep;
    uint8_t* data;
    uint16_t size;
} pending;
uint8_t halted;
bool flushOk = true;
unsigned flushes;
uint8_t maxLun;
uint32_t tag;
uint8_t media[2][Blocks * Sector];
static_assert(BatchBytes == 65536);
alignas(4) uint8_t batchStorage[BatchBytes];
bool batched, pipelined;
struct {
    bool active, write;
    uint32_t lba, count;
    uint8_t* bytes;
    uint8_t snapshot[CardBurst];
} card;
unsigned overlapBytes;
unsigned batchSectors(unsigned drive) {
    if (!batched) return MaxChunk/Sector;
    if (!drive) return BatchBytes/Sector;
    return (pipelined ? CardBurst : BatchBytes/2)/Sector;
}
struct Request {
    unsigned drive;
    bool write;
    uint32_t next, end;
    uint32_t failAt = UINT32_MAX;
    bool failed = false;
} expected;

template<unsigned Drive>
bool io(bool write, uint32_t lba, uint8_t* data, uint32_t count) {
    assert(!card.active);
    assert(Drive == expected.drive && write == expected.write && data);
    // Verify that the disk batches actual I/O, independently of USB transfers.
    assert(!expected.failed && lba == expected.next && lba < expected.end && expected.end <= Blocks);
    assert(count == std::min(batchSectors(Drive), expected.end - lba));
    if (lba == expected.failAt) {
        expected.failed = true;
        return false;
    }
    expected.next += count;
    auto* p = media[Drive] + lba * Sector;
    std::memcpy(write ? p : data, write ? data : p, count * Sector);
    return true;
}
// Model a slow SPI worker. Never touch the medium until join(), to expose
// stale reads, reuse of a busy write buffer and premature USB success.
void post(bool write,uint32_t lba,uint8_t* data,uint32_t count) {
    assert(pipelined && batched && !card.active && expected.drive == 1);
    assert(data == batchStorage || data == batchStorage+CardBurst);
    assert(count && count <= CardBurst/Sector && write == expected.write);
    card.active = true;
    card.write = write;
    card.lba = lba;
    card.count = count;
    card.bytes = data;
    if (write) std::memcpy(card.snapshot, data, count*Sector);
    else std::memset(data, 0xee, count*Sector);
}
bool join() {
    assert(card.active);
    card.active = false;
    if (card.write) assert(!std::memcmp(card.snapshot, card.bytes, card.count*Sector));
    return io<1>(card.write, card.lba, card.bytes, card.count);
}
bool flush() { assert(!card.active); ++flushes; return flushOk; }
}

// Only one bulk transfer is outstanding at a time. Completion may synchronously
// enqueue the next transfer, but the mock never completes one recursively.
extern "C" bool usbd_open_edpt_pair(uint8_t port, const uint8_t* p, uint8_t count,
                                    uint8_t type, uint8_t* out, uint8_t* in) {
    assert(!port && count == 2 && type == TUSB_XFER_BULK);
    const uint8_t descriptors[] = {7, 5, Out, 2, 64, 0, 0, 7, 5, In, 2, 64, 0, 0};
    assert(!std::memcmp(p, descriptors, sizeof descriptors));
    *out = Out;
    *in = In;
    return true;
}
extern "C" bool usbd_edpt_xfer(uint8_t port, uint8_t ep, uint8_t* data, uint16_t size) {
    assert(!port && halted != ep && !pending.data && data && (ep == In || ep == Out));
    // MAX full-speed bulk endpoints use a seven-bit packet count.
    assert(size && (size + 63) / 64 <= 127 && size <= MaxChunk);
    if (card.active) {
        assert(size % Sector == 0 && ep == (card.write ? Out : In));
        overlapBytes += size;
    }
    pending = {ep, data, size};
    return true;
}
extern "C" bool usbd_edpt_busy(uint8_t, uint8_t ep) { return pending.ep == ep; }
extern "C" bool usbd_edpt_stalled(uint8_t, uint8_t ep) { return ep == halted; }
extern "C" void usbd_edpt_stall(uint8_t port, uint8_t ep) {
    assert(!port && (ep == In || ep == Out) && !pending.data && !halted);
    halted = ep;
}
extern "C" bool tud_control_xfer(uint8_t port, const tusb_control_request_t* r, void* data, uint16_t size) {
    assert(!port && r->bRequest == MSC_REQ_GET_MAX_LUN && size == 1 && data);
    maxLun = *static_cast<uint8_t*>(data);
    return true;
}
extern "C" bool tud_control_status(uint8_t port, const tusb_control_request_t* r) {
    assert(!port && r->bRequest == MSC_REQ_RESET && !card.active);
    return true;
}
extern "C" void usbd_defer_func(osal_task_func_t, void*, bool) { assert(false); }
extern "C" void dcd_event_handler(const dcd_event_t*, bool) { assert(false); }

namespace {
void complete(uint8_t ep, unsigned size) {
    assert(pending.ep == ep && pending.size == size && pending.data);
    pending = {};
    assert(mscd_xfer_cb(0, ep, XFER_RESULT_SUCCESS, size));
}
void submit(msc_cbw_t cbw) {
    assert(pending.ep == Out && pending.size == sizeof cbw);
    cbw.signature = MSC_CBW_SIGNATURE;
    cbw.tag = ++tag;
    std::memcpy(pending.data, &cbw, sizeof cbw);
    complete(Out, sizeof cbw);
    uint32_t seen = 0;
    assert(!jacce_msc_idle(&seen)); // A new CBW overrides any earlier quiet period.
    assert(!jacce_msc_idle(&seen)); // Data or status phase still in flight.
}
void status(uint32_t residue = 0, uint8_t result = MSC_CSW_STATUS_PASSED) {
    assert(!card.active);
    msc_csw_t csw;
    assert(pending.ep == In && pending.size == sizeof csw);
    std::memcpy(&csw, pending.data, sizeof csw);
    assert(csw.signature == MSC_CSW_SIGNATURE && csw.tag == tag);
    assert(csw.data_residue == residue && csw.status == result);
    uint32_t seen = 0;
    assert(!jacce_msc_idle(&seen));
    assert(!jacce_msc_idle(&seen));
    complete(In, sizeof csw);
    assert(jacce_msc_idle(&seen));
    uint32_t stale = seen-1;
    assert(!jacce_msc_idle(&stale)); // A complete transfer between observations.
    assert(pending.ep == Out && pending.size == sizeof(msc_cbw_t));
}
void clearHalt(uint8_t ep = In) {
    // Clear the halt like the USB core before forwarding CLEAR_FEATURE.
    assert(halted == ep && pending.ep != ep);
    halted = 0;
    tusb_control_request_t clear{};
    clear.bmRequestType = 0x02;
    clear.bRequest = TUSB_REQ_CLEAR_FEATURE;
    clear.wIndex = ep;
    assert(mscd_control_xfer_cb(0, CONTROL_STAGE_SETUP, &clear));
}
void inquiry(uint8_t lun, unsigned drive) {
    msc_cbw_t cbw{};
    cbw.lun = lun;
    cbw.dir = 0x80;
    cbw.cmd_len = 6;
    cbw.command[0] = SCSI_CMD_INQUIRY;
    cbw.total_bytes = cbw.command[4] = 96;
    submit(cbw);
    assert(pending.ep == In && pending.size == 36);
    assert(!std::memcmp(pending.data + 16, drive ? "microSD         " : "Internal        ", 16));
    complete(In, 36);
    clearHalt();
    status(96 - 36);
}
void beginIo(uint8_t lun, unsigned drive, bool write, unsigned start, unsigned count,
             unsigned failAt = UINT32_MAX) {
    expected = {drive, write, start, start + count, failAt};
    msc_cbw_t cbw{};
    cbw.lun = lun;
    cbw.dir = write ? 0 : 0x80;
    cbw.cmd_len = 10;
    cbw.command[0] = write ? SCSI_CMD_WRITE_10 : SCSI_CMD_READ_10;
    cbw.command[4] = uint8_t(start >> 8);
    cbw.command[5] = uint8_t(start);
    cbw.command[7] = uint8_t(count >> 8);
    cbw.command[8] = uint8_t(count);
    cbw.total_bytes = count * Sector;
    submit(cbw);
}
void roundTrip(uint8_t lun, unsigned drive, unsigned count) {
    // Leave guard sectors both before and after the requested range.
    const unsigned start = Blocks - count - 1;
    uint8_t payload[259 * Sector];
    assert(count * Sector <= sizeof payload);
    for (unsigned i = 0; i < count * Sector; ++i)
        payload[i] = uint8_t(i * 31 + i / Sector + drive * 73 + count);
    std::memset(media[drive], 0xa5, sizeof media[drive]);
    for (bool write : {true, false}) {
        overlapBytes = 0;
        beginIo(lun, drive, write, start, count);
        const unsigned total = count * Sector;
        for (unsigned offset = 0; offset < total;) {
            const unsigned size = std::min(MaxChunk, total - offset);
            assert(pending.size == size && pending.ep == (write ? Out : In));
            if (write) std::memcpy(pending.data, payload + offset, size);
            else assert(!std::memcmp(pending.data, payload + offset, size));
            complete(write ? Out : In, size);
            offset += size;
        }
        assert(expected.next == expected.end);
        if (drive && pipelined && batched) {
            const unsigned idle = write ? std::min(total, CardBurst) : (total-1)%CardBurst+1;
            assert(overlapBytes == total-idle);
        } else assert(!overlapBytes);
        status();
        for (unsigned i = 0; i < sizeof media[drive]; ++i) {
            const unsigned offset = i - start * Sector;
            assert(media[drive][i] == (offset < total ? payload[offset] : 0xa5));
        }
    }
}
void openBus(bool dual) {
    const auto* cfg = tud_descriptor_configuration_cb(0);
    const auto* itf = reinterpret_cast<const tusb_desc_interface_t*>(cfg + TUD_CONFIG_DESC_LEN);
    assert(mscd_open(0, itf, TUD_MSC_DESC_LEN) == TUD_MSC_DESC_LEN);
    tusb_control_request_t get{};
    get.bmRequestType = 0xa1;
    get.bRequest = MSC_REQ_GET_MAX_LUN;
    get.wLength = 1;
    maxLun = 0xff;
    assert(mscd_control_xfer_cb(0, CONTROL_STAGE_SETUP, &get));
    assert(maxLun == (dual ? 1 : 0));
    assert(!allEjected());
}
void interruptedIo(uint8_t lun, unsigned drive) {
    // Interrupt a partial batch with a bus reset. Neither the uncommitted
    // write nor data cached by the aborted read may survive the next CBW.
    const unsigned count = batchSectors(drive);
    for (bool write : {true, false}) {
        std::memset(media[drive], 0x71, sizeof media[drive]);
        beginIo(lun, drive, write, 0, count);
        assert(pending.ep == (write ? Out : In) && pending.size == MaxChunk);
        if (write) std::memset(pending.data, 0x19, pending.size);
        complete(pending.ep, MaxChunk);
        assert(pending.ep == (write ? Out : In) && pending.size == MaxChunk);
        assert(expected.next == (write ? 0 : count));
        pending = {};
        mscd_reset(0);
        openBus(maxLun == 1);
        for (auto v : media[drive]) assert(v == 0x71);
        std::memset(media[drive], 0x42, sizeof media[drive]);
        beginIo(lun, drive, false, 0, 1);
        assert(pending.ep == In && pending.size == Sector && expected.next == 1);
        for (unsigned i = 0; i < Sector; ++i) assert(pending.data[i] == 0x42);
        complete(In, Sector);
        status();
    }
}
void checkSense(uint8_t lun, uint8_t key, uint8_t code, uint8_t qualifier = 0);
void failedIo(uint8_t lun, unsigned drive) {
    const unsigned limit = batchSectors(drive);
    // Reject a request crossing the end before committing even the valid part.
    beginIo(lun, drive, true, Blocks - limit, limit + 1);
    clearHalt(Out);
    status((limit + 1) * Sector, MSC_CSW_STATUS_FAILED);
    assert(expected.next == Blocks - limit);
    checkSense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x21);

    // Neither a short OUT packet nor a failed transfer may commit stale bytes.
    for (auto result : {XFER_RESULT_SUCCESS, XFER_RESULT_FAILED}) {
        beginIo(lun, drive, true, 0, limit);
        assert(pending.ep == Out && pending.size == MaxChunk);
        pending = {};
        assert(mscd_xfer_cb(0, Out, result, result == XFER_RESULT_SUCCESS ? Sector : MaxChunk));
        clearHalt(Out);
        status(limit * Sector, MSC_CSW_STATUS_FAILED);
        assert(expected.next == 0);
    }

    beginIo(lun, drive, false, 0, limit, 0);
    clearHalt();
    status(limit * Sector, MSC_CSW_STATUS_FAILED);
    assert(expected.failed && expected.next == 0);
    checkSense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x11);

    // Commit one batch, then let the medium fail on the final 3 sectors.
    std::memset(media[drive], 0x55, sizeof media[drive]);
    beginIo(lun, drive, true, 0, limit + 3, limit);
    for (unsigned offset = 0; offset < (limit + 3) * Sector; offset += MaxChunk) {
        const unsigned n = std::min(MaxChunk, (limit + 3) * Sector - offset);
        assert(pending.ep == Out && pending.size == n);
        std::memset(pending.data, 0x37, n);
        complete(Out, n);
    }
    assert(expected.failed && expected.next == limit);
    clearHalt(Out);
    status(3 * Sector, MSC_CSW_STATUS_FAILED);
    checkSense(lun, SCSI_SENSE_MEDIUM_ERROR, 0x0c);
    for (unsigned i = 0; i < sizeof media[drive]; ++i)
        assert(media[drive][i] == (i < limit * Sector ? 0x37 : 0x55));
}
msc_cbw_t command(uint8_t lun, uint8_t opcode, uint8_t flags = 0) {
    msc_cbw_t cbw{};
    cbw.lun = lun;
    cbw.cmd_len = opcode == 0x35 ? 10 : 6;
    cbw.command[0] = opcode;
    cbw.command[4] = flags;
    return cbw;
}
void checkSense(uint8_t lun, uint8_t key, uint8_t code, uint8_t qualifier) {
    auto cbw = command(lun, SCSI_CMD_REQUEST_SENSE, 18);
    cbw.dir = 0x80;
    cbw.total_bytes = 18;
    submit(cbw);
    assert(pending.ep == In && pending.size == 18);
    assert((pending.data[2] & 15) == key && pending.data[12] == code && pending.data[13] == qualifier);
    complete(In, 18);
    status();
}
void cardErrors(uint8_t lun) {
    constexpr unsigned run=CardBurst/Sector;
    for (bool write : {false,true}) {
        for (unsigned fail : {0u,run,2*run}) {
            std::memset(media[1],0x71,sizeof media[1]);
            beginIo(lun,1,write,0,3*run,fail);
            while (!halted) {
                assert(pending.ep==(write ? Out : In) && pending.size==MaxChunk);
                if (write) std::memset(pending.data,0xda,pending.size);
                else for (unsigned i=0;i<MaxChunk;++i) assert(pending.data[i]==0x71);
                complete(pending.ep,MaxChunk);
            }
            assert(!card.active && expected.failed && expected.next==fail);
            clearHalt(write ? Out : In);
            status((3*run-fail)*Sector,MSC_CSW_STATUS_FAILED);
            checkSense(lun,SCSI_SENSE_MEDIUM_ERROR,write ? 0x0c : 0x11);
            for (unsigned i=0;i<sizeof media[1];++i)
                assert(media[1][i]==(write && i<fail*Sector ? 0xda : 0x71));
        }
    }
}
void cardAborts(uint8_t lun) {
    enum Cause { Reset, Bot, Unplug, ShortPacket };
    for (auto cause : {Reset,Bot,Unplug,ShortPacket}) {
        for (bool write : {false,true}) {
            std::memset(media[1],0x71,sizeof media[1]);
            beginIo(lun,1,write,0,3*CardBurst/Sector);
            // Leave a complete operation with the worker and a partial
            // buffer with USB. Only the former may reach the medium.
            const unsigned total=(write ? CardBurst : 0)+MaxChunk;
            for (unsigned offset=0;offset<total;offset+=MaxChunk) {
                assert(pending.ep==(write ? Out : In) && pending.size==MaxChunk);
                if (write) std::memset(pending.data,offset<CardBurst ? 0xda : 0xb4,MaxChunk);
                complete(pending.ep,MaxChunk);
            }
            assert(card.active);
            pending={};
            if (cause==Bot) {
                tusb_control_request_t reset{};
                reset.bmRequestType=0x21;
                reset.bRequest=MSC_REQ_RESET;
                assert(mscd_control_xfer_cb(0,CONTROL_STAGE_SETUP,&reset));
            } else if (cause==Unplug) {
                configureBatch(nullptr);
                assert(!card.active && mscd_deinit());
                configureBatch(batchStorage,{post,join});
                mscd_init();
            } else if (cause==ShortPacket) {
                assert(mscd_xfer_cb(0,write ? Out : In,XFER_RESULT_SUCCESS,Sector));
                clearHalt(write ? Out : In);
                status(3*CardBurst-(write ? CardBurst : MaxChunk),MSC_CSW_STATUS_FAILED);
                pending={};
            } else mscd_reset(0);
            assert(!card.active && expected.next==(write ? 1u : 2u)*CardBurst/Sector);
            for (unsigned i=0;i<sizeof media[1];++i)
                assert(media[1][i]==(write && i<CardBurst ? 0xda : 0x71));
            mscd_reset(0);
            openBus(lun==1);
            // Reuse the same PSRAM, switching LUN if Internal is available.
            roundTrip(0,lun==1 ? 0 : 1,17);
        }
    }
}
void ejectDrives() {
    const bool dual = maxLun == 1;
    const auto eject = command(0, SCSI_CMD_START_STOP_UNIT, 2);
    if (dual) {
        const auto other = command(1, SCSI_CMD_START_STOP_UNIT, 2);
        submit(other);
        status();
        assert(!allEjected() && !tud_msc_test_unit_ready_cb(1));
        submit(other); // Idempotent while the first LUN is still mounted.
        status();
        assert(!allEjected() && tud_msc_test_unit_ready_cb(0));
    }

    flushes = 0;
    submit(command(0, SCSI_CMD_PREVENT_ALLOW_MEDIUM_REMOVAL, 1));
    status();
    submit(eject);
    status(0, MSC_CSW_STATUS_FAILED);
    checkSense(0, SCSI_SENSE_ILLEGAL_REQUEST, 0x53, 2);
    assert(!flushes && !allEjected() && tud_msc_test_unit_ready_cb(0));
    submit(command(0, SCSI_CMD_PREVENT_ALLOW_MEDIUM_REMOVAL, 0));
    status();
    submit(command(0, 0x35)); // SYNCHRONIZE CACHE (10)
    status();
    submit(command(0, SCSI_CMD_START_STOP_UNIT)); // Stop without eject.
    status();
    submit(command(0, SCSI_CMD_START_STOP_UNIT, 3)); // Load and start.
    status();
    assert(flushes == 2 && !allEjected() && tud_msc_test_unit_ready_cb(0));

    flushOk = false;
    submit(eject);
    status(0, MSC_CSW_STATUS_FAILED);
    checkSense(0, SCSI_SENSE_MEDIUM_ERROR, 0x0c);
    assert(!allEjected() && tud_msc_test_unit_ready_cb(0));
    flushOk = true;

    // A data phase is invalid for this command. Even if the flush succeeds,
    // a failed CSW must never count as a successful eject.
    auto malformed = eject;
    malformed.dir = 0x80;
    malformed.total_bytes = 1;
    submit(malformed);
    clearHalt();
    status(1, MSC_CSW_STATUS_FAILED);
    assert(!allEjected() && tud_msc_test_unit_ready_cb(0));

    // Lose the CSW mid-command, then re-enumerate without rebuilding the LUNs.
    submit(eject);
    assert(pending.ep == In && pending.size == sizeof(msc_csw_t) && !allEjected());
    pending = {};
    mscd_reset(0);
    openBus(dual);
    assert(tud_msc_test_unit_ready_cb(0));
    if (dual) assert(!tud_msc_test_unit_ready_cb(1));

    // The controller can also report a failed transfer with its original size.
    submit(eject);
    assert(pending.ep == In && pending.size == sizeof(msc_csw_t));
    pending = {};
    mscd_xfer_cb(0, In, XFER_RESULT_FAILED, sizeof(msc_csw_t));
    assert(!allEjected() && tud_msc_test_unit_ready_cb(0));
    pending = {};
    mscd_reset(0);
    openBus(dual);

    submit(eject);
    assert(!allEjected());
    status();
    assert(allEjected() && !tud_msc_test_unit_ready_cb(0));
}
void session(bool internal, bool sd) {
    const uint8_t mac[6] = {2, 1, 2, 3, 4, 5};
    configureUnits(internal ? Volume{io<0>, flush, Blocks} : Volume{},
                   sd ? Volume{io<1>, flush, Blocks} : Volume{});
    configureBatch(batched ? batchStorage : nullptr,pipelined ? CardWorker{post,join} : CardWorker{});
    jacce_storage_descriptors(mac, internal, sd);
    mscd_init();
    openBus(internal && sd);
    for (uint8_t lun = 0; lun <= maxLun; ++lun) {
        const unsigned drive = internal ? lun : 1;
        inquiry(lun, drive);
        if (batched) interruptedIo(lun, drive);
        failedIo(lun, drive);
        if (drive && pipelined && batched) {
            cardErrors(lun);
            cardAborts(lun);
            for (unsigned n : {1u,8u,9u,15u,16u,17u,31u,32u,33u,65u}) roundTrip(lun,drive,n);
        }
        roundTrip(lun, drive, 128); // Exactly 64 KiB.
        roundTrip(lun, drive, 259); // More than 128 KiB with a short final transfer.
    }
    ejectDrives();
    assert(mscd_deinit());
    pending = {};
}
}

int main() {
    for (bool pipeline : {true, false}) for (bool enable : {true, false}) {
        batched = enable;
        pipelined = pipeline;
        session(true, false);
        session(false, true);
        session(true, true);
    }
    std::puts("PASS TinyUSB MSC single/dual LUN, 4 KiB endpoints, SD overlap, fallback, eject, I/O errors and resets");
}
