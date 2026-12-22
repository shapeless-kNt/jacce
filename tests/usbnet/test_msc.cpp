// Exercise the real Bulk-Only Transport state machine through its public API.
// Direct calls to read10_cb/write10_cb miss oversized transfers to the USB core.
#include <cassert>
#include <cstdio>
#include "MassStorage.h"
#include "device/dcd.h"
#include "device/usbd_pvt.h"

extern "C" void jacce_storage_descriptors(const uint8_t*, bool, bool);

namespace {
constexpr uint8_t Out = 0x01, In = 0x81;
constexpr unsigned Blocks = 512, MaxChunk = 4096;
struct Transfer {
    uint8_t ep;
    uint8_t* data;
    uint16_t size;
} pending;
bool halted;
uint8_t maxLun;
uint32_t tag;
uint8_t media[2][Blocks * Sector];
struct Request {
    unsigned drive;
    bool write;
    uint32_t next, end;
} expected;

template<unsigned Drive>
bool io(bool write, uint32_t lba, uint8_t* data, uint32_t count) {
    assert(Drive == expected.drive && write == expected.write && data);
    assert(count && count <= MaxChunk / Sector);
    assert(lba == expected.next && lba + count <= expected.end && expected.end <= Blocks);
    expected.next += count;
    auto* p = media[Drive] + lba * Sector;
    std::memcpy(write ? p : data, write ? data : p, count * Sector);
    return true;
}
bool flush() { return true; }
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
    assert(!port && !halted && !pending.data && data && (ep == In || ep == Out));
    // MAX full-speed bulk endpoints use a seven-bit packet count.
    assert(size && (size + 63) / 64 <= 127 && size <= MaxChunk);
    pending = {ep, data, size};
    return true;
}
extern "C" bool usbd_edpt_busy(uint8_t, uint8_t ep) { return pending.ep == ep; }
extern "C" bool usbd_edpt_stalled(uint8_t, uint8_t ep) { return ep == In && halted; }
extern "C" void usbd_edpt_stall(uint8_t port, uint8_t ep) {
    assert(!port && ep == In && !pending.data && !halted);
    halted = true;
}
extern "C" bool tud_control_xfer(uint8_t port, const tusb_control_request_t* r, void* data, uint16_t size) {
    assert(!port && r->bRequest == MSC_REQ_GET_MAX_LUN && size == 1 && data);
    maxLun = *static_cast<uint8_t*>(data);
    return true;
}
extern "C" bool tud_control_status(uint8_t, const tusb_control_request_t*) { assert(false); }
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
}
void status(uint32_t residue = 0) {
    msc_csw_t csw;
    assert(pending.ep == In && pending.size == sizeof csw);
    std::memcpy(&csw, pending.data, sizeof csw);
    assert(csw.signature == MSC_CSW_SIGNATURE && csw.tag == tag);
    assert(csw.data_residue == residue && csw.status == MSC_CSW_STATUS_PASSED);
    complete(In, sizeof csw);
    assert(pending.ep == Out && pending.size == sizeof(msc_cbw_t));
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
    // The host asked for more than the standard response. Clear the IN halt
    // like the USB core before forwarding CLEAR_FEATURE to the class.
    assert(halted && !pending.data);
    halted = false;
    tusb_control_request_t clear{};
    clear.bmRequestType = 0x02;
    clear.bRequest = TUSB_REQ_CLEAR_FEATURE;
    clear.wIndex = In;
    assert(mscd_control_xfer_cb(0, CONTROL_STAGE_SETUP, &clear));
    status(96 - 36);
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
        expected = {drive, write, start, start + count};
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
        for (unsigned offset = 0; offset < cbw.total_bytes;) {
            const unsigned size = std::min(MaxChunk, cbw.total_bytes - offset);
            assert(pending.size == size && pending.ep == (write ? Out : In));
            if (write) std::memcpy(pending.data, payload + offset, size);
            else assert(!std::memcmp(pending.data, payload + offset, size));
            complete(write ? Out : In, size);
            offset += size;
        }
        assert(expected.next == expected.end);
        status();
        for (unsigned i = 0; i < sizeof media[drive]; ++i) {
            const unsigned offset = i - start * Sector;
            assert(media[drive][i] == (offset < cbw.total_bytes ? payload[offset] : 0xa5));
        }
    }
}
void session(bool internal, bool sd) {
    const uint8_t mac[6] = {2, 1, 2, 3, 4, 5};
    configureUnits(internal ? Volume{io<0>, flush, Blocks} : Volume{},
                   sd ? Volume{io<1>, flush, Blocks} : Volume{});
    jacce_storage_descriptors(mac, internal, sd);
    mscd_init();
    const auto* cfg = tud_descriptor_configuration_cb(0);
    const auto* itf = reinterpret_cast<const tusb_desc_interface_t*>(cfg + TUD_CONFIG_DESC_LEN);
    assert(mscd_open(0, itf, TUD_MSC_DESC_LEN) == TUD_MSC_DESC_LEN);
    tusb_control_request_t get{};
    get.bmRequestType = 0xa1;
    get.bRequest = MSC_REQ_GET_MAX_LUN;
    get.wLength = 1;
    maxLun = 0xff;
    assert(mscd_control_xfer_cb(0, CONTROL_STAGE_SETUP, &get));
    assert(maxLun == (internal && sd ? 1 : 0));
    for (uint8_t lun = 0; lun <= maxLun; ++lun) {
        const unsigned drive = internal ? lun : 1;
        inquiry(lun, drive);
        roundTrip(lun, drive, 128); // Exactly 64 KiB.
        roundTrip(lun, drive, 259); // More than 128 KiB with a short final transfer.
    }
    assert(mscd_deinit());
    pending = {};
}
}

int main() {
    session(true, false);
    session(false, true);
    session(true, true);
    std::puts("PASS TinyUSB MSC single/dual LUN, INQUIRY halt recovery, 64+ KiB READ10/WRITE10 in 4 KiB chunks");
}
