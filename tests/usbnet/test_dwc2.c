// Run TinyUSB's MAX FIFO allocator and slave IN refill loop against a
// register model. This measures packet capacity and refill events, not time.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "tusb.h"
#include "portable/synopsys/dwc2/dwc2_type.h"

#define TUSB_DWC2_ESP32_H_
#define DWC2_EP_MAX 7
static dwc2_regs_t regs;
static const dwc2_controller_t _dwc2_controller[] = {
    {.reg_base = (uintptr_t)&regs, .ep_count = 7, .ep_in_count = 5, .ep_fifo_size = 1024}
};
#define dwc2_dcd_int_enable(port) ((void)(port))
#define dwc2_dcd_int_disable(port) ((void)(port))
#define dwc2_remote_wakeup_delay() ((void)0)
#include "portable/synopsys/dwc2/dwc2_common.h"
#undef TUP_USBIP_DWC2_ESP32
#include "portable/synopsys/dwc2/dcd_dwc2.c"

void jacce_usb_descriptors(bool ecm, const uint8_t *mac);
void jacce_storage_descriptors(const uint8_t *mac, bool internal, bool sd);
void usbd_spin_lock(bool isr) { (void)isr; }
void usbd_spin_unlock(bool isr) { (void)isr; }
bool dcd_dcache_clean(const void *p, uint32_t n) {
    (void)p;
    (void)n;
    assert(false);
}
void dcd_event_handler(const dcd_event_t *event, bool isr) {
    (void)event;
    (void)isr;
    assert(false);
}
uint16_t tu_fifo_read_n_const_addr_full_words(tu_fifo_t *ff, void *p, uint16_t n) {
    (void)ff;
    (void)p;
    (void)n;
    assert(false);
}
uint16_t tu_fifo_write_n_const_addr_full_words(tu_fifo_t *ff, const void *p, uint16_t n) {
    (void)ff;
    (void)p;
    (void)n;
    assert(false);
}

static uint8_t received[4096];
static unsigned used;
void dfifo_read_packet(dwc2_regs_t *core, uint8_t *dst, uint16_t size) {
    assert(core == &regs && size > 0 && size <= 64 && used + size <= sizeof received);
    memcpy(dst, received + used, size);
    used += size;
}

static void check_out(void) {
    uint8_t data[4096];
    for (unsigned i = 0; i < sizeof received; ++i) received[i] = (uint8_t)(i * 19 + i / 64);
    used = 0;
    assert(dcd_edpt_xfer(0, 0x01, data, sizeof data));
    const dwc2_ep_tsize_t tsiz = {.value = regs.epout[1].tsiz};
    assert(tsiz.packet_count == 64 && tsiz.xfer_size == sizeof data);
    regs.grxstsp = (dwc2_grxstsp_t){.ep_ch_num = 1, .byte_count = 64, .packet_status = GRXSTS_PKTSTS_RX_DATA}.value;
    for (unsigned i = 0; i < 64; ++i) handle_rxflvl_irq(0);
    assert(used == sizeof data && !memcmp(data, received, sizeof data));
}

void dfifo_write_packet(dwc2_regs_t *core, uint8_t ep, const uint8_t *src, uint16_t size) {
    assert(core == &regs && ep == 1 && size > 0 && size <= 64 && used + size <= sizeof received);
    dwc2_dep_t *in = &core->epin[ep];
    dwc2_ep_tsize_t tsiz = {.value = in->tsiz};
    assert(tsiz.packet_count && tsiz.xfer_size >= size);
    const unsigned words = (size + 3u) / 4u;
    assert(in->dtxfsts >= words);
    in->dtxfsts -= words;
    tsiz.xfer_size -= size;
    --tsiz.packet_count;
    in->tsiz = tsiz.value;
    memcpy(received + used, src, size);
    used += size;
}

static unsigned send_in(unsigned length, unsigned fifo_words) {
    uint8_t data[4096];
    for (unsigned i = 0; i < length; ++i) data[i] = (uint8_t)(i * 13 + i / 64);
    used = 0;
    regs.epin[1].dtxfsts = fifo_words;
    assert(dcd_edpt_xfer(0, 0x81, data, length));
    unsigned refills = 0;
    while (regs.diepempmsk & 2) {
        assert(++refills < 64);
        regs.epin[1].dtxfsts = fifo_words;
        handle_epin_slave(0, 1, (dwc2_diepint_t){.txfifo_empty = 1});
    }
    assert(used == length && !memcmp(data, received, length));
    assert(regs.epin[1].tsiz == 0);
    return refills;
}

static void configure(void) {
    memset(&regs, 0, sizeof regs);
    memset(&_dcd_data, 0, sizeof _dcd_data);
    memset(xfer_status, 0, sizeof xfer_status);
    regs.gahbcfg = GAHBCFG_TX_FIFO_EPMTY_LVL;
    regs.dsts = (dwc2_dsts_t){.enum_speed = DCFG_SPEED_FULL_48MHZ}.value;
    dfifo_device_init(0);
    assert(regs.dieptxf0 == ((16u << 16) | 240u));
    const uint8_t *cfg = tud_descriptor_configuration_cb(0);
    const unsigned length = cfg[2] | ((unsigned)cfg[3] << 8);
    for (unsigned i = 0; i < length; i += cfg[i]) {
        assert(cfg[i] >= 2 && i + cfg[i] <= length);
        if (cfg[i + 1] == TUSB_DESC_ENDPOINT) {
            tusb_desc_endpoint_t desc;
            assert(cfg[i] == sizeof desc);
            memcpy(&desc, cfg + i, sizeof desc);
            assert(dcd_edpt_open(0, &desc));
        }
    }
    assert(regs.grxfsiz <= _dcd_data.dfifo_top);
}

int main(void) {
    _Static_assert(CFG_TUD_MSC_EP_BUFSIZE == 4096, "retain the MAX transfer limit");
    const uint8_t mac[6] = {0};
    for (unsigned mask = 1; mask <= 3; ++mask) {
        jacce_storage_descriptors(mac, mask & 1, mask & 2);
        configure();
        const unsigned depth = regs.dieptxf[0] >> 16;
        assert(regs.grxfsiz == 96 && depth == 128 && _dcd_data.dfifo_top == 112);
        assert((regs.dieptxf[0] & 0xffff) == 112);
        check_out();
        assert(send_in(4096, 16) == 63); // Previous one-packet capacity
        assert(send_in(4096, depth) == 7);
        for (unsigned n = 1; n <= 4096; ++n) assert(send_in(n, depth) == (n - 1) / 512);
    }
    for (unsigned ecm = 0; ecm <= 1; ++ecm) {
        jacce_usb_descriptors(ecm, mac);
        configure();
        assert(regs.grxfsiz == 62 && (regs.dieptxf[0] >> 16) == (ecm ? 16 : 2));
        assert((regs.dieptxf[1] >> 16) == 16);
    }
    puts("PASS DWC2 disk FIFO model, 63 to 7 refills per 4 KiB IN, unchanged network layouts");
}
