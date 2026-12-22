#pragma once
#include "Volumes.h"
#include "tusb.h"

// Define the TinyUSB callbacks in exactly one translation unit. Hardware
// and host tests provide the same two independent block interfaces.
namespace jacce::fw::drives {
namespace {
Volume units[2];
bool present(uint8_t lun) {
    if (lun<2 && units[lun].ready()) return true;
    tud_msc_set_sense(lun,lun>=2?SCSI_SENSE_ILLEGAL_REQUEST:SCSI_SENSE_NOT_READY,lun>=2?0x25:0x3a,0);
    return false;
}
int32_t transfer(bool write,uint8_t lun,uint32_t lba,uint32_t offset,uint8_t* data,uint32_t bytes) {
    if (!present(lun)) return -1;
    auto& vol=units[lun];
    if (lba>=vol.sectors || bytes/Sector>vol.sectors-lba || offset || !bytes || bytes%Sector) {
        tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x21,0);
        return -1;
    }
    if (vol.transfer(write,lba,offset,data,bytes)) return int32_t(bytes);
    tud_msc_set_sense(lun,SCSI_SENSE_MEDIUM_ERROR,write?0x0c:0x11,0);
    return -1;
}
}
}

using namespace jacce::fw::drives;
extern "C" uint8_t tud_msc_get_maxlun_cb() { return 2; } // TinyUSB subtracts one
extern "C" void tud_msc_inquiry_cb(uint8_t lun,uint8_t vendor[8],uint8_t product[16],uint8_t rev[4]) {
    memcpy(vendor,"jacce   ",8);
    memcpy(product,lun==0?"Internal        ":"microSD         ",16);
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
    if (!present(lun)) return false;
    if (start) return true;
    if (!eject) return units[lun].sync();
    if (units[lun].eject()) return true;
    tud_msc_set_sense(lun,SCSI_SENSE_ILLEGAL_REQUEST,0x53,2);
    return false;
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
