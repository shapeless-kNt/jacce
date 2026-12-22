#include "tusb.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

void jacce_usb_descriptors(bool use_ecm, const uint8_t *device_mac);

void jacce_storage_descriptors(const uint8_t* mac, bool internal, bool sd);

static unsigned le16(const uint8_t *p) {
    return p[0] | (p[1] << 8);
}

static void check_string(uint8_t index, const char *expected) {
    const uint16_t *d = tud_descriptor_string_cb(index, 0x0409);
    assert(d && (d[0] >> 8) == 3 && (d[0] & 255) == 2 + 2 * strlen(expected));
    for (size_t i = 0; expected[i]; ++i) assert(d[i + 1] == (uint8_t)expected[i]);
}

static void check_configuration(bool ecm) {
    const uint8_t *cfg = tud_descriptor_configuration_cb(0);
    assert(cfg && !tud_descriptor_configuration_cb(1) && !tud_descriptor_configuration_cb(255));
    unsigned size = le16(cfg + 2);
    assert(size == (ecm ? 88u : 75u));
    assert(cfg[0] == 9 && cfg[1] == 2 && cfg[4] == 2 && cfg[5] == 1);
    assert((cfg[7] & 0x80) && cfg[8] <= 250);
    const uint8_t *p = cfg + 9;
    // Decode the wire layout independently of TinyUSB's descriptor macros.
    const uint8_t cls = ecm ? 0x02 : 0xe0, sub = ecm ? 6 : 1, proto = ecm ? 0 : 3;
#define EXPECT_DESC(...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    assert((size_t)(cfg + size - p) >= sizeof expected); \
    assert(p[0] == sizeof expected && memcmp(p, expected, sizeof expected) == 0); \
    p += sizeof expected; \
} while (0)
    EXPECT_DESC(8, 11, 0, 2, cls, sub, proto, 0);       // IAD
    EXPECT_DESC(9, 4, 0, 0, 1, cls, sub, proto, 4);     // Control interface
    EXPECT_DESC(5, 0x24, 0, ecm ? 0x20 : 0x10, 1);
    if (!ecm) {
        EXPECT_DESC(5, 0x24, 1, 0, 1);
        EXPECT_DESC(4, 0x24, 2, 0);
    }
    EXPECT_DESC(5, 0x24, 6, 0, 1);                      // CDC union
    if (ecm) {
        // Ethernet descriptor references string 5 and accepts 1514-byte frames.
        EXPECT_DESC(13, 0x24, 15, 5, 0, 0, 0, 0, 0xea, 5, 0, 0, 0);
    }
    EXPECT_DESC(7, 5, 0x81, 3, ecm ? 64 : 8, 0, 1);     // Interrupt IN
    if (ecm) EXPECT_DESC(9, 4, 1, 0, 0, 10, 0, 0, 0);  // Inactive alternate
    EXPECT_DESC(9, 4, 1, ecm ? 1 : 0, 2, 10, 0, 0, 0);
    EXPECT_DESC(7, 5, 0x82, 2, 64, 0, 0);
    EXPECT_DESC(7, 5, 0x02, 2, 64, 0, 0);
#undef EXPECT_DESC
    assert(p == cfg + size);
}

// Only the EP0 transfer itself is emulated. TinyUSB limits the data stage to wLength.
static unsigned transfers;
static bool ep0_ok;
static uint8_t response[40];

bool tud_control_xfer(uint8_t port, const tusb_control_request_t *r, void *data, uint16_t len) {
    assert(port == 0 && len == sizeof response && data);
    ++transfers;
    memset(response, 0xff, sizeof response);
    memcpy(response, data, r->wLength < len ? r->wLength : len);
    return ep0_ok;
}

static void check_windows(bool ecm) {
    tusb_control_request_t req = {.bmRequestType = 0xc0, .bRequest = 0x20,
                                 .wValue = 0, .wIndex = 4, .wLength = 16};
    transfers = 0;
    ep0_ok = true;
    if (ecm) {
        assert(!tud_descriptor_string_cb(0xee, 0));
        assert(!tud_vendor_control_xfer_cb(0, CONTROL_STAGE_SETUP, &req));
        assert(!transfers);
        return;
    }
    check_string(0xee, "MSFT100\x20");
    const uint8_t header[16] = {40, 0, 0, 0, 0, 1, 4, 0, 1};
    assert(tud_vendor_control_xfer_cb(0, CONTROL_STAGE_SETUP, &req));
    assert(transfers == 1 && memcmp(response, header, 16) == 0 && response[16] == 0xff);
    req.wLength = 40;
    assert(tud_vendor_control_xfer_cb(0, CONTROL_STAGE_SETUP, &req));
    assert(memcmp(response, header, 16) == 0);
    assert(response[16] == 0 && response[17] == 1);
    assert(memcmp(response + 18, "RNDIS\0\0", 8) == 0);
    assert(memcmp(response + 26, "5162001", 8) == 0);
    for (int i = 34; i < 40; ++i) assert(response[i] == 0);
    assert(tud_vendor_control_xfer_cb(0, CONTROL_STAGE_DATA, &req));
    assert(tud_vendor_control_xfer_cb(0, CONTROL_STAGE_ACK, &req));
    for (int i = 0; i < 4; ++i) {
        tusb_control_request_t bad = req;
        if (i == 0) bad.bmRequestType = 0x40;
        if (i == 1) bad.bRequest++;
        if (i == 2) bad.wIndex = 5;
        if (i == 3) bad.wValue = 1;
        assert(!tud_vendor_control_xfer_cb(0, CONTROL_STAGE_SETUP, &bad));
    }
    assert(transfers == 2);
    ep0_ok = false;
    assert(!tud_vendor_control_xfer_cb(0, CONTROL_STAGE_SETUP, &req));
    assert(transfers == 3);
}

static void enumerate(bool ecm, uint8_t last, const char *host) {
    uint8_t gateway[6] = {0x02, 0x04, 0x00, 0xad, 0x1b, last};
    const uint8_t expected[6] = {0x02, 0x04, 0x00, 0xad, 0x1b, last ^ 1};
    jacce_usb_descriptors(ecm, gateway);
    assert(gateway[5] == last && memcmp(gateway, expected, 5) == 0);
    assert(memcmp(tud_network_mac_address, expected, 6) == 0);
    const uint8_t *dev = tud_descriptor_device_cb();
    assert(dev && dev[0] == 18 && dev[1] == 1 && le16(dev + 2) == 0x0200);
    assert(dev[4] == 0xef && dev[5] == 2 && dev[6] == 1 && dev[7] == 64);
    assert(le16(dev + 8) == 0xcafe && le16(dev + 10) == (ecm ? 0x40b2 : 0x40b1));
    assert(dev[17] == 1);
    const uint16_t *lang = tud_descriptor_string_cb(0, 0);
    assert(lang && lang[0] == 0x0304 && lang[1] == 0x0409);
    check_string(dev[14], "jacceOS");
    check_string(dev[15], ecm ? "MAX LTE ECM" : "MAX LTE RNDIS");
    check_string(dev[16], host);
    check_string(4, "LTE over USB");
    if (ecm) check_string(5, host);
    assert(!tud_descriptor_string_cb(0xff, 0));
    check_configuration(ecm);
    check_windows(ecm);
}

static void check_storage(bool internal, bool sd, unsigned pid, const char* name) {
    const uint8_t mac[6] = {0x02, 0x04, 0x00, 0xad, 0x1b, 0x21};
    jacce_storage_descriptors(mac,internal,sd);
    const uint8_t* d=tud_descriptor_device_cb();
    check_windows(true);  // No network compatibility descriptor for any storage layout.
    if (!internal && !sd) {
        assert(!d && !tud_descriptor_configuration_cb(0) && !tud_descriptor_string_cb(2,0));
        return;
    }
    assert(d && d[0]==18 && d[1]==1 && le16(d+8)==0xcafe);
    assert(d[4]==0 && d[5]==0 && d[6]==0 && le16(d+10)==pid && d[17]==1);
    check_string(d[14],"jacceOS");
    check_string(d[15],name);
    check_string(d[16],"020400AD1B20");
    assert(!tud_descriptor_string_cb(5,0));
    const uint8_t* cfg=tud_descriptor_configuration_cb(0);
    assert(cfg && cfg[4]==1 && le16(cfg+2)==32 && !tud_descriptor_configuration_cb(1));
    const uint8_t endpoints[]={
        9,4,0,0,2,8,6,0x50,4,  // MSC, SCSI transparent, bulk-only
        7,5,1,2,64,0,0, 7,5,0x81,2,64,0,0
    };
    assert(!memcmp(cfg+9,endpoints,sizeof endpoints));
    check_string(cfg[17],name);
}
int main(void) {
    check_storage(true,true,0x40b3,"jacce Internal + jacce microSD");
    check_storage(true,false,0x40b4,"jacce Internal");
    check_storage(false,true,0x40b5,"jacce microSD");
    check_storage(false,false,0,NULL);
    enumerate(false, 0x20, "020400AD1B21");
    enumerate(true, 0x20, "020400AD1B21");
    check_storage(true,true,0x40b3,"jacce Internal + jacce microSD");
    enumerate(true, 0xff, "020400AD1BFE");
    enumerate(false, 0xff, "020400AD1BFE");
    puts("USB storage, network enumeration and OS descriptors passed");
    return 0;
}
