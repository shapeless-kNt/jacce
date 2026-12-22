#include <cassert>
#include <cstdio>
#include "MassStorage.h"

namespace {
uint8_t lastKey, lastCode;
uint8_t disk[2][Sector*64];
unsigned syncs;
constexpr uint8_t ejectCmd[16] = {SCSI_CMD_START_STOP_UNIT,0,0,0,2};
constexpr uint8_t stopCmd[16] = {SCSI_CMD_START_STOP_UNIT};
constexpr uint8_t loadCmd[16] = {SCSI_CMD_START_STOP_UNIT,0,0,0,3};
bool flushOk = true;
template<unsigned N>
bool io(bool write,uint32_t sector,uint8_t* data,uint32_t n) {
    assert(sector+n<=64);
    auto* p=disk[N]+sector*Sector;
    std::memcpy(write?p:data,write?data:p,n*Sector);
    return true;
}
bool flush(){++syncs;return flushOk;}
}

extern "C" bool tud_msc_set_sense(uint8_t,uint8_t key,uint8_t code,uint8_t) {
    lastKey=key;lastCode=code;return true;
}
int main() {
    configureBatch(nullptr); // Direct callbacks exercise the low-memory fallback.
    const Volume flash{io<0>,flush,48}, sd{io<1>,flush,64};
    uint32_t count;
    uint16_t size;
    configureUnits({}, {});
    assert(!tud_msc_get_maxlun_cb() && !tud_msc_test_unit_ready_cb(0));
    assert(!allEjected());
    for (bool internal : {true,false}) {
        configureUnits(internal ? flash : Volume{}, internal ? Volume{} : sd);
        assert(tud_msc_get_maxlun_cb()==1 && !allEjected());
        uint8_t vendor[8],product[16],rev[4];
        tud_msc_inquiry_cb(0,vendor,product,rev);
        assert(!std::memcmp(vendor,"jacce   ",8));
        assert(!std::memcmp(product,internal?"Internal        ":"microSD         ",16));
        tud_msc_capacity_cb(0,&count,&size);
        assert(count==(internal?48:64) && size==512);
        tud_msc_capacity_cb(1,&count,&size);
        assert(!count && !size && lastKey==SCSI_SENSE_ILLEGAL_REQUEST && lastCode==0x25);
        assert(!tud_msc_is_writable_cb(1));
        flushOk = false;
        assert(!tud_msc_start_stop_cb(0,0,false,true));
        assert(lastKey==SCSI_SENSE_MEDIUM_ERROR && lastCode==0x0c);
        tud_msc_scsi_complete_cb(0,ejectCmd);
        assert(!allEjected() && tud_msc_test_unit_ready_cb(0));
        flushOk = true;
        assert(tud_msc_start_stop_cb(0,0,false,true));
        tud_msc_scsi_complete_cb(0,stopCmd); // Unrelated status after a reset.
        assert(!allEjected() && tud_msc_test_unit_ready_cb(0));
        assert(tud_msc_start_stop_cb(0,0,false,true));
        tud_msc_scsi_complete_cb(0,loadCmd);
        assert(!allEjected() && tud_msc_test_unit_ready_cb(0));
        assert(tud_msc_start_stop_cb(0,0,false,true));
        tud_msc_scsi_complete_cb(1,ejectCmd); // Wrong LUN.
        assert(!allEjected() && tud_msc_test_unit_ready_cb(0));
        assert(tud_msc_start_stop_cb(0,0,false,true));
        assert(!allEjected());
        tud_msc_scsi_complete_cb(0,ejectCmd);
        assert(allEjected());
        assert(!tud_msc_test_unit_ready_cb(0) && lastKey==SCSI_SENSE_NOT_READY && lastCode==0x3a);
        assert(tud_msc_get_maxlun_cb()==1);
    }
    syncs=0;
    configureUnits(flash,sd);
    assert(tud_msc_get_maxlun_cb()==2);
    assert(!tud_msc_test_unit_ready_cb(2) && lastCode==0x25);
    uint8_t data[CFG_TUD_MSC_EP_BUFSIZE]{};
    for (unsigned lun=0;lun<2;++lun) {
        uint8_t vendor[8],product[16],rev[4];
        tud_msc_inquiry_cb(lun,vendor,product,rev);
        assert(!std::memcmp(product,lun?"microSD":"Internal",lun?7:8));
        tud_msc_capacity_cb(lun,&count,&size);
        assert(size==512 && count==(lun?64:48));
        std::memset(data,1+lun,sizeof data);
        assert(tud_msc_write10_cb(lun,16,0,data,sizeof data)==sizeof data);
        assert(tud_msc_write10_cb(lun,count,0,data,512)==-1 && lastCode==0x21);
        assert(tud_msc_read10_cb(lun,0,0,data,513)==-1);
        assert(tud_msc_read10_cb(lun,0,8,data,512)==-1);
    }
    assert(tud_msc_read10_cb(0,16,0,data,sizeof data)==sizeof data && data[0]==1);
    assert(tud_msc_read10_cb(1,16,0,data,sizeof data)==sizeof data && data[0]==2);
    uint8_t cmd[16]={0x35};
    assert(tud_msc_scsi_cb(0,cmd,nullptr,0)==0 && syncs==1);
    cmd[0]=0xff;
    assert(tud_msc_scsi_cb(1,cmd,nullptr,0)==-1 && lastCode==0x20);
    assert(tud_msc_prevent_allow_medium_removal_cb(0,1,0));
    assert(!tud_msc_start_stop_cb(0,0,false,true));
    assert(lastKey==SCSI_SENSE_ILLEGAL_REQUEST && lastCode==0x53);
    tud_msc_scsi_complete_cb(0,ejectCmd);
    assert(!allEjected() && tud_msc_test_unit_ready_cb(0));
    assert(tud_msc_prevent_allow_medium_removal_cb(0,0,0));
    assert(tud_msc_start_stop_cb(0,0,false,true));
    tud_msc_scsi_complete_cb(0,ejectCmd);
    assert(!allEjected());
    assert(!tud_msc_test_unit_ready_cb(0) && tud_msc_test_unit_ready_cb(1));
    assert(tud_msc_get_maxlun_cb()==2);
    assert(tud_msc_write10_cb(0,0,0,data,512)==-1);
    assert(tud_msc_start_stop_cb(1,0,false,true));
    assert(!allEjected());
    tud_msc_scsi_complete_cb(1,ejectCmd);
    assert(allEjected() && !tud_msc_is_writable_cb(1) && syncs==3);
    configureUnits(flash,sd);
    assert(tud_msc_start_stop_cb(1,0,false,true));
    configureUnits(flash,sd); // A pending CSW cannot authorize a different session.
    tud_msc_scsi_complete_cb(1,ejectCmd);
    assert(!allEjected() && tud_msc_test_unit_ready_cb(0) && tud_msc_test_unit_ready_cb(1));
    std::puts("PASS internal-only, SD-only and dual LUNs, endpoint I/O, sense codes, flush and independent eject");
}
