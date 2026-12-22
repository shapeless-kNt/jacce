#include "tusb.h"
#include <string.h>

// Two distinct development PIDs: Windows caches driver binding by VID/PID.
// Assign production VID/PIDs before distributing a commercial product.
static const tusb_desc_device_t devices[] = {
  {18, TUSB_DESC_DEVICE, 0x0200, 0xEF, 2, 1, 64, 0xCAFE, 0x40B1, 0x0100, 1, 2, 3, 1},
  {18, TUSB_DESC_DEVICE, 0x0200, 0xEF, 2, 1, 64, 0xCAFE, 0x40B2, 0x0100, 1, 2, 3, 1},
  {18, TUSB_DESC_DEVICE, 0x0200, 0, 0, 0, 64, 0xCAFE, 0x40B3, 0x0100, 1, 2, 3, 1}
};
static const uint8_t rndis[] = {
  TUD_CONFIG_DESCRIPTOR(1,2,0,TUD_CONFIG_DESC_LEN+TUD_RNDIS_DESC_LEN,0,500),
  TUD_RNDIS_DESCRIPTOR(0,4,0x81,8,0x02,0x82,64)
};
static const uint8_t ecm[] = {
  TUD_CONFIG_DESCRIPTOR(1,2,0,TUD_CONFIG_DESC_LEN+TUD_CDC_ECM_DESC_LEN,0,500),
  TUD_CDC_ECM_DESCRIPTOR(0,4,5,0x81,64,0x02,0x82,64,CFG_TUD_NET_MTU)
};
static const uint8_t disks[] = {
  TUD_CONFIG_DESCRIPTOR(1,1,0,TUD_CONFIG_DESC_LEN+TUD_MSC_DESC_LEN,0,500),
  TUD_MSC_DESCRIPTOR(0,4,0x01,0x81,64)
};
static bool ecm_mode, storage_mode;
uint8_t tud_network_mac_address[6];
void jacce_usb_descriptors(bool use_ecm, const uint8_t* device_mac) {
  storage_mode = false;
  ecm_mode = use_ecm;
  memcpy(tud_network_mac_address,device_mac,6);
  tud_network_mac_address[5] ^= 1; // peer and gateway need different addresses
}
void jacce_storage_descriptors(const uint8_t* mac) {
  jacce_usb_descriptors(false,mac);
  storage_mode=true;
}
const uint8_t* tud_descriptor_device_cb(void) { return (const uint8_t*)&devices[storage_mode?2:ecm_mode]; }
const uint8_t* tud_descriptor_configuration_cb(uint8_t index) {
  return index ? NULL : storage_mode ? disks : (ecm_mode ? ecm : rndis);
}
const uint16_t* tud_descriptor_string_cb(uint8_t index, uint16_t lang) {
  (void)lang;
  static uint16_t d[32];
  unsigned n = 0;
  if (index == 0) d[++n] = 0x0409;
  else if (index == 3 || index == 5) {
    const char* hex = "0123456789ABCDEF";
    for (unsigned i=0;i<6;i++) {
      d[++n]=hex[tud_network_mac_address[i] >> 4];
      d[++n]=hex[tud_network_mac_address[i] & 15];
    }
  } else if (index == 0xEE && !ecm_mode && !storage_mode) {
    const char* s="MSFT100";
    while (*s) d[++n]=(uint8_t)*s++;
    d[++n]=0x20;
  } else {
    const char* s=index==1 ? "jacceOS" : index==2 ? (storage_mode?"MAX Storage":ecm_mode?"MAX LTE ECM":"MAX LTE RNDIS") :
                  index==4 ? (storage_mode?"Internal + microSD":"LTE over USB") : NULL;
    if (!s) return NULL;
    while (*s && n < 31) d[++n]=(uint8_t)*s++;
  }
  d[0]=(TUSB_DESC_STRING<<8) | (2*n+2);
  return d;
}
bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage,const tusb_control_request_t* r) {
  static const uint8_t compat[40]={
    40,0,0,0, 0,1, 4,0, 1,0,0,0,0,0,0,0,
    0,1, 'R','N','D','I','S',0,0,0, '5','1','6','2','0','0','1',0, 0,0,0,0,0,0
  };
  if(storage_mode || ecm_mode || r->bmRequestType!=0xC0 || r->bRequest!=0x20 || r->wIndex!=4 || r->wValue!=0) return false;
  return stage != CONTROL_STAGE_SETUP || tud_control_xfer(rhport,r,(void*)compat,sizeof compat);
}
