#pragma once
#include "Volumes.h"
#include "tusb.h"

// Define USB callbacks in exactly one translation unit. Hardware
// and host tests provide the same two independent block interfaces.
namespace jacce::fw::drives {
namespace {
Volume units[2];
uint8_t unitCount;
bool internalFirst;
constexpr uint8_t NoEject = 0xff;
uint8_t pendingEject = NoEject;

constexpr uint32_t BatchBytes = 64 * 1024;
constexpr uint32_t CardBurst = 8 * 1024;
static_assert(BatchBytes % CFG_TUD_MSC_EP_BUFSIZE == 0);
static_assert(CardBurst % CFG_TUD_MSC_EP_BUFSIZE == 0 && 2*CardBurst<=BatchBytes);
uint8_t* batch = nullptr;

// At most one outstanding SD operation. start() hands one complete buffer
// to the worker. join() returns ownership even when the medium failed.
struct CardWorker {
    void (*start)(bool,uint32_t,uint8_t*,uint32_t)=nullptr;
    bool (*join)()=nullptr;
} worker;

// A batch never spans commands, media or resets. The USB core can have
// only one active CBW. A subsequent CBW always starts from an empty batch.
struct Command {
    uint32_t start=0, next=0, remaining=0, limit=0;
    uint8_t lun=0;
    bool write=false, pipeline=false, pending=false;
    uint32_t slot=0, committed=0;

    bool finish() {
        if (!pending) return true;
        pending=false;
        if (!worker.join()) return false;
        if (write) committed+=limit;
        return true;
    }
} command;

uint32_t abortCommand(uint32_t transferred=0) {
    // Let any complete run finish before reusing its buffer. Discard partial
    // writes. A failed CSW must not count staged bytes as committed.
    command.finish();
    if (command.remaining && command.write)
        transferred=std::min(transferred,command.committed*Sector);
    command={};
    pendingEject=NoEject;
    return transferred;
}
void configureBatch(uint8_t* buffer,CardWorker sdWorker={}) {
    abortCommand();
    batch=buffer;
    worker=sdWorker;
}

// Freeze the mapping before connecting. Ejecting a drive must never
// renumber the other drive or change GET_MAX_LUN during this session.
void configureUnits(const Volume& flash, const Volume& sd) {
    abortCommand();
    internalFirst = flash.ready();
    unitCount = uint8_t(internalFirst) + uint8_t(sd.ready());
    units[0] = internalFirst ? flash : sd;
    units[1] = unitCount == 2 ? sd : Volume{};
}
bool allEjected() {
    for (uint8_t i = 0; i < unitCount; ++i)
        if (!units[i].ejected) return false;
    return unitCount != 0;
}
bool present(uint8_t lun) {
    if (lun<unitCount && units[lun].ready()) return true;
    tud_msc_set_sense(lun,lun>=unitCount?SCSI_SENSE_ILLEGAL_REQUEST:SCSI_SENSE_NOT_READY,lun>=unitCount?0x25:0x3a,0);
    return false;
}
int32_t transfer(bool write,uint8_t lun,uint32_t lba,uint32_t offset,uint8_t* data,uint32_t bytes) {
    if (!present(lun)) return -1;
    auto& vol=units[lun];
    if (lba>=vol.sectors || bytes/Sector>vol.sectors-lba || offset || !bytes || bytes%Sector) {
        tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x21,0);
        return -1;
    }
    if (batch && command.remaining) {
        auto& c=command;
        const uint32_t n=bytes/Sector;
        const uint32_t used=c.next-c.start;
        if (c.write!=write || c.lun!=lun || c.next!=lba || n>c.remaining ||
            n>c.limit-used || !data) {
            tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x24,0);
            return -1;
        }
        const uint32_t left=used+c.remaining;
        const uint32_t run=std::min(c.limit,left);
        auto* current=batch+c.slot;
        bool ok=true;
        if (write) {
            std::memcpy(current+used*Sector,data,bytes);
            if (used+n==run) {
                // Only complete runs can overlap USB. The final one always
                // finishes synchronously before the USB stack can send success.
                ok=c.finish();
                if (ok && c.pipeline && left>run) {
                    worker.start(true,c.start,current,run);
                    c.pending=true;
                } else if (ok) {
                    ok=vol.transfer(true,c.start,0,current,run*Sector);
                    if (ok) c.committed+=run;
                }
            }
        } else {
            if (!used) {
                ok=c.pending ? c.finish() : vol.transfer(false,c.start,0,current,run*Sector);
                if (ok && c.pipeline && left>run) {
                    // Fetch only sectors explicitly requested in this READ10.
                    worker.start(false,c.start+run,batch+(c.slot^CardBurst),std::min(c.limit,left-run));
                    c.pending=true;
                }
            }
            if (ok) std::memcpy(data,current+used*Sector,bytes);
        }
        if (ok) {
            c.next+=n;
            c.remaining-=n;
            if (used+n==run) {
                c.start=c.next;
                if (c.pipeline) c.slot^=CardBurst;
            }
            return int32_t(bytes);
        }
    } else if (vol.transfer(write,lba,offset,data,bytes)) return int32_t(bytes);
    tud_msc_set_sense(lun,SCSI_SENSE_MEDIUM_ERROR,write?0x0c:0x11,0);
    return -1;
}
}
}

using namespace jacce::fw::drives;
extern "C" uint32_t jacce_msc_abort(uint32_t transferred) {
    return abortCommand(transferred);
}
extern "C" bool jacce_msc_begin(uint8_t lun,bool write,uint32_t lba,uint16_t blocks,uint32_t bytes) {
    abortCommand();
    if (!present(lun)) return false;
    const auto size=units[lun].sectors;
    if (!blocks || bytes!=uint32_t(blocks)*Sector || lba>=size || blocks>size-lba) {
        tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x21,0);
        return false;
    }
    const bool internal=internalFirst && lun==0;
    const bool pipeline=!internal && worker.start && worker.join;
    const auto limit=(internal ? BatchBytes : (pipeline ? CardBurst : BatchBytes/2))/Sector;
    if (batch) command={lba,lba,blocks,limit,lun,write,pipeline};
    return true;
}
extern "C" uint8_t tud_msc_get_maxlun_cb() { return unitCount; } // The device stack subtracts one
extern "C" void tud_msc_inquiry_cb(uint8_t lun,uint8_t vendor[8],uint8_t product[16],uint8_t rev[4]) {
    memcpy(vendor,"jacce   ",8);
    memcpy(product,internalFirst && lun==0?"Internal        ":"microSD         ",16);
    memcpy(rev,"1.00",4);
}
extern "C" bool tud_msc_test_unit_ready_cb(uint8_t lun) { return present(lun); }
extern "C" bool tud_msc_is_writable_cb(uint8_t lun) { return present(lun); }
extern "C" void tud_msc_capacity_cb(uint8_t lun,uint32_t* count,uint16_t* size) {
    *count=present(lun)?units[lun].sectors:0;
    *size=*count?Sector:0;
}
extern "C" bool tud_msc_prevent_allow_medium_removal_cb(uint8_t lun,uint8_t prevent,uint8_t) {
    if (!present(lun)) return false;
    units[lun].prevent=prevent!=0;
    return true;
}
extern "C" bool tud_msc_start_stop_cb(uint8_t lun,uint8_t,bool start,bool eject) {
    pendingEject = NoEject;
    if (!start && eject && lun < unitCount && units[lun].ejected) return true;
    if (!present(lun)) return false;
    if (start) return true;
    // Flush now, but keep the live volume available if a bus reset drops
    // the status transfer. The host can then retry this exact command.
    Volume candidate = units[lun];
    if (eject ? candidate.eject() : candidate.sync()) {
        if (eject) pendingEject = lun;
        return true;
    }
    if (eject && candidate.prevent)
        tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x53,2);
    else
        tud_msc_set_sense(lun,SCSI_SENSE_MEDIUM_ERROR,0x0c,0);
    return false;
}
extern "C" void tud_msc_scsi_complete_cb(uint8_t lun,const uint8_t cmd[16]) {
    // BOT serializes commands. Only commit the matching START STOP UNIT
    // (LoEj=1, Start=0) once the stack confirms delivery of the success CSW.
    if (lun < unitCount && lun == pendingEject &&
        cmd[0] == SCSI_CMD_START_STOP_UNIT && (cmd[4] & 3) == 2)
        units[lun].ejected = true;
    pendingEject = NoEject;
}
extern "C" int32_t tud_msc_read10_cb(uint8_t lun,uint32_t lba,uint32_t offset,void* data,uint32_t bytes) {
    return transfer(false,lun,lba,offset,static_cast<uint8_t*>(data),bytes);
}
extern "C" int32_t tud_msc_write10_cb(uint8_t lun,uint32_t lba,uint32_t offset,uint8_t* data,uint32_t bytes) {
    return transfer(true,lun,lba,offset,data,bytes);
}
extern "C" int32_t tud_msc_scsi_cb(uint8_t lun,const uint8_t cmd[16],void*,uint16_t) {
    if (!present(lun)) return -1;
    if (cmd[0]==0x35 || cmd[0]==0x91) { // SYNCHRONIZE CACHE (10/16)
        if (units[lun].sync()) return 0;
        tud_msc_set_sense(lun,SCSI_SENSE_MEDIUM_ERROR,0x0c,0);
    } else tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x20,0);
    return -1;
}
