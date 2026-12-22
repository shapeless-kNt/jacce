#include "UsbStorage.h"
#include "Volumes.h"
#include <Arduino.h>
#include <SPI.h>
#include <sd_diskio.h>
#include <esp_mac.h>
#include <esp_pm.h>
#include <esp_system.h>
#include <esp_private/usb_phy.h>
#include <driver/usb_serial_jtag.h>
#include "config/BoardConfig.h"
#include "hal/SharedSPIBus.h"
#include "ui/Theme.h"
#include "ui/I18n.h"
#include "tusb.h"
#include "MassStorage.h"
extern "C" {
#include "ff.h"
#include "diskio.h"
void jacce_storage_descriptors(const uint8_t*);
}
extern void usbBusAttach(bool);
extern int jacceUsbStatus(bool);

namespace jacce::fw::drives {
bool openInternal(Volume&);
namespace {
RTC_NOINIT_ATTR volatile uint32_t ticket[2];
constexpr uint32_t Token=0x6a4d5343;
uint8_t card=0xff;
bool sdIo(bool write,uint32_t sector,uint8_t* bytes,uint32_t count) {
    SharedSPILock bus;
    if (!bus.locked() || card==0xff) return false;
    DRESULT result=write?disk_write(card,bytes,sector,count):disk_read(card,bytes,sector,count);
    return result==RES_OK;
}
bool sdSync() {
    SharedSPILock bus;
    return bus.locked() && card!=0xff && disk_ioctl(card,CTRL_SYNC,nullptr)==RES_OK;
}
bool openCard() {
    SharedSPILock bus;
    if (!bus.locked()) return false;
    // Register the block interface only. Do not mount, partition, label
    // or format the card. The host owns the filesystem until removal.
    for (int hz : {20000000, 16000000, 4000000}) {
        card=sdcard_init(SD_CS,&SPI,hz);
        if (card==0xff) break;
        uint32_t count=0;
        if (disk_initialize(card)==0 && disk_ioctl(card,GET_SECTOR_COUNT,&count)==RES_OK &&
            count && sdcard_sector_size(card)==Sector) {
            units[1]={sdIo,sdSync,count};
            return true;
        }
        sdcard_uninit(card);
        card=0xff;
    }
    return false;
}

}
void arm() { ticket[0]=Token; ticket[1]=~Token; }
bool consume() {
    const bool authorized=esp_reset_reason()==ESP_RST_SW && ticket[0]==Token && ticket[1]==~Token;
    ticket[0]=0; ticket[1]=0;
    return authorized;
}

void run(bool (*pump)()) {
    // This boot has no mesh, file browser, journals or modem tasks.
    auto* scr=ui::theme::createScreen();
    lv_scr_load(scr);
    auto* label=lv_label_create(scr);
    lv_obj_set_width(label,224);
    lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_set_style_text_font(label,ui::theme::fontFor(2,ui::theme::FontRole::Small,0),0);
    auto display=[&](const std::string& msg) {
        lv_label_set_text(label,msg.c_str());
        lv_obj_center(label);
        lv_refr_now(nullptr);
        const uint32_t start=millis();
        while (!pump() && millis()-start<5000) delay(5);
    };
    display(TR("Preparing drives..."));
    const bool internal=openInternal(units[0]);
    const bool sd=openCard();
    std::string msg=std::string(TR("USB storage"))+"\n\n";
    msg+=internal?"Internal":TR("Internal storage is unavailable.");
    msg+="\n";
    msg+=sd?"microSD":TR("No microSD card");
    if (internal || sd) msg+="\n\n"+std::string(TR("Eject both drives on the computer, then unplug USB to restart."));
    display(msg);
    if (!internal && !sd) { delay(4000); return; }
    if (jacceUsbStatus(false)!=1 || !usb_serial_jtag_is_connected()) return;
    esp_pm_lock_handle_t awake=nullptr;
    if (esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP,0,"usb-disk",&awake)!=ESP_OK ||
        esp_pm_lock_acquire(awake)!=ESP_OK) return;
    uint8_t mac[6]{};
    if (esp_read_mac(mac,ESP_MAC_WIFI_STA)!=ESP_OK) return;
    jacce_storage_descriptors(mac);
    usbBusAttach(false);
    delay(350);
    usb_phy_config_t phyCfg{};
    phyCfg.controller=USB_PHY_CTRL_OTG;
    phyCfg.target=USB_PHY_TARGET_INT;
    phyCfg.otg_mode=USB_OTG_MODE_DEVICE;
    phyCfg.otg_speed=USB_PHY_SPEED_FULL;
    usb_phy_handle_t phy=nullptr;
    tusb_rhport_init_t init{};
    init.role=TUSB_ROLE_DEVICE;
    init.speed=TUSB_SPEED_FULL;
    if (jacceUsbStatus(false)!=1 || usb_new_phy(&phyCfg,&phy)!=ESP_OK || !tusb_init(0,&init)) {
        display(TR("USB access unavailable. Reconnect and try again."));
        delay(3000);
        return;
    }
    const uint32_t started=millis();
    uint32_t last=0;
    bool seen=false;
    for (;;) {
        tud_task_ext(2,false);
        const uint32_t now=millis();
        if (tud_mounted()) seen=true;
        if (!seen && now-started>30000) break;
        if (now-last>=100) {
            last=now;
            if (jacceUsbStatus(false)!=1 || (seen && !tud_mounted())) break;
        }
    }
    tud_disconnect();
    for (auto& unit:units) if (unit.ready()) unit.sync();
    tud_deinit(0);
    usb_del_phy(phy);
    display(TR("Storage stopped. Restarting..."));
}
}
