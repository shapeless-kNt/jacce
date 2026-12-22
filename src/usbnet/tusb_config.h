#pragma once
#define CFG_TUSB_MCU OPT_MCU_ESP32S3
#ifndef JACCE_DESCRIPTOR_TEST
#define CFG_TUSB_OS OPT_OS_FREERTOS
#else
#define CFG_TUSB_OS OPT_OS_NONE
#endif
#define CFG_TUSB_RHPORT0_MODE (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)
#define CFG_TUD_ENDPOINT0_SIZE 64
#define CFG_TUD_ECM_RNDIS 1
#define CFG_TUD_NET_MTU 1514
#define CFG_TUSB_DEBUG 0
#define CFG_TUSB_MEM_ALIGN __attribute__((aligned(4)))

#define CFG_TUD_MSC 1
// On the MAX, the full-speed DWC2 packet counter is seven bits wide.
// TinyUSB submits the entire MSC buffer as ONE endpoint transfer.
// Keep the disk page size independent. A 16 KiB endpoint transfer would
// request 256 packets and hang the controller on the first large read.
#define CFG_TUD_MSC_EP_BUFSIZE 4096
#if CFG_TUD_MSC_EP_BUFSIZE < 512 || CFG_TUD_MSC_EP_BUFSIZE % 512 != 0 || CFG_TUD_MSC_EP_BUFSIZE > (127 * 64)
#error "MAX MSC requires whole 512-byte sectors and at most 127 full-speed packets"
#endif
