#include "UsbStorage.h"
#include "Volumes.h"
#include <Arduino.h>
#include <SPI.h>
#include <sd_diskio.h>
#include <esp_mac.h>
#include <esp_heap_caps.h>
#include <esp_pm.h>
#include <esp_system.h>
#include <esp_private/usb_phy.h>
#include "config/BoardConfig.h"
#include "hal/SharedSPIBus.h"
#include "ui/Theme.h"
#include "ui/I18n.h"
#include "tusb.h"
#include "MassStorage.h"
extern "C" {
#include "ff.h"
#include "diskio.h"
void jacce_storage_descriptors(const uint8_t*, bool, bool);
}
extern void usbBusAttach(bool);
extern int jacceUsbStatus(bool);

namespace jacce::fw::drives {
bool openInternal(Volume&);
namespace {
RTC_NOINIT_ATTR volatile uint32_t ticket[2];
constexpr uint32_t Token=0x6a4d5343;
// No credentials, file data or addresses are retained. The next explicitly
// opened serial connection can report how far the last disk boot got.
RTC_NOINIT_ATTR volatile uint32_t diagnostic[3];
enum Stage : uint32_t { Preparing=1, Probing, Connecting, Connected, Unplugged, NoMedia, InitFailed, Ejected };
void trace(Stage stage) {
    diagnostic[0]=~Token;
    diagnostic[1]=uint32_t(stage);
    diagnostic[2]=unitCount;
}
uint8_t card=0xff;
bool sdIo(bool write,uint32_t sector,uint8_t* bytes,uint32_t count) {
    SharedSPILock bus;
    if (!bus.locked() || card==0xff) return false;
    DRESULT result=write?disk_write(card,bytes,sector,count):disk_read(card,bytes,sector,count);
    return result==RES_OK;
}
bool sdSync() {
    SharedSPILock bus;
    return bus.locked() && card!=0xff && disk_status(card)==0 &&
        disk_ioctl(card,CTRL_SYNC,nullptr)==RES_OK;
}
bool probeCard(uint32_t hz, uint32_t& count, uint8_t* block, uint32_t blocks) {
    card=sdcard_init(SD_CS,&SPI,hz);
    if (card==0xff) return false;
    count=0;
    if (disk_initialize(card)!=0 || disk_ioctl(card,GET_SECTOR_COUNT,&count)!=RES_OK ||
        sdcard_sector_size(card)!=Sector) return false;
    // Some cards fail the initial CSD read at identification speed. The
    // normal SD path retries CSD at transfer speed. Never allow formatting
    // and release the filesystem before the first host request.
    if (!count) {
        if (!sdcard_mount(card,"/sdprobe",1,false)) return false;
        count=sdcard_num_sectors(card);
        const char drive[]={char('0'+card),':',0};
        if (f_mount(nullptr,drive,0)!=FR_OK) return false;
    }
    return count>=blocks && disk_read(card,block,0,blocks)==RES_OK;
}
void releaseCard() {
    if (card!=0xff) sdcard_uninit(card);
    card=0xff;
}
bool openCard(Volume& volume, uint8_t* probe) {
    SharedSPILock bus;
    if (!bus.locked()) return false;
    for (int cs:{SD_CS,EPD_CS,LORA_CS}) digitalWrite(cs,HIGH);
    delay(10);
    alignas(4) uint8_t fallback[2*Sector];
    const uint32_t blocks=probe ? 8 : 1;
    auto* reference=probe ? probe : fallback;
    auto* check=reference+blocks*Sector;
    uint32_t sectors=0;
    if (!probeCard(4000000,sectors,reference,blocks)) {
        releaseCard();
        delay(100);
        if (!probeCard(4000000,sectors,reference,blocks)) {
            releaseCard();
            return false;
        }
    }
    // Promote only if geometry and the first sector agree with the
    // conservative probe. No disk write is used to establish presence.
    for (int hz : {20000000,16000000,4000000}) {
        releaseCard();
        uint32_t count=0;
        if (probeCard(hz,count,check,blocks) && count==sectors &&
            std::memcmp(check,reference,blocks*Sector)==0 &&
            disk_read(card,check,0,blocks)==RES_OK && std::memcmp(check,reference,blocks*Sector)==0) {
            volume={sdIo,sdSync,count};
            return true;
        }
    }
    releaseCard();
    return false;
}
bool powered() {
    for (int n=0;n<5;++n) {
        if (jacceUsbStatus(false)==1) return true;
        delay(50);
    }
    return false;
}

}
void reportLastSession() {
    if (diagnostic[0]!=~Token || diagnostic[1]<Preparing || diagnostic[1]>Ejected ||
        diagnostic[2]>2 || !Serial) return;
    Serial.printf("[msc] phase=%u drives=%u reset=%d\n",unsigned(diagnostic[1]),
                  unsigned(diagnostic[2]),int(esp_reset_reason()));
    diagnostic[0]=0;
}
void arm() { ticket[0]=Token; ticket[1]=~Token; }
static bool afterEject=false;
bool returnedFromEject() { return afterEject; }
bool consume() {
    afterEject=esp_reset_reason()==ESP_RST_SW && ticket[0]==~Token && ticket[1]==Token;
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
    trace(Preparing);
    display(TR("Preparing drives..."));
    // The disk boot lasts only for this cable session. Keep SPI and the CPU
    // at full speed during transfers. All locks go away on the normal boot.
    esp_pm_lock_handle_t cpu=nullptr;
    if (esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX,0,"usb-io",&cpu)==ESP_OK)
        esp_pm_lock_acquire(cpu);
    auto* buffer=static_cast<uint8_t*>(heap_caps_malloc(BatchBytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    configureBatch(buffer);
    Volume flash{},removable{};
    const bool internal=openInternal(flash);
    trace(Probing);
    const bool sd=openCard(removable,buffer);
    configureUnits(flash,removable);
    std::string msg=std::string(TR("USB storage"))+"\n\n";
    msg+=internal?"jacce Internal":TR("Internal storage is unavailable.");
    if (sd) msg+="\njacce microSD";
    if (unitCount) {
        msg+="\n\n";
        msg+=unitCount==2 ? TR("Eject all drives on the computer. MAX will restart automatically.")
                          : TR("Eject the drive on the computer. MAX will restart automatically.");
        msg+="\n\n";
        msg+=TR("If MAX stays here after ejection, unplug USB.");
    }
    display(msg);
    if (!unitCount) { trace(NoMedia); delay(4000); return; }
    trace(Connecting);
    if (!powered()) return;
    esp_pm_lock_handle_t awake=nullptr;
    if (esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP,0,"usb-disk",&awake)!=ESP_OK ||
        esp_pm_lock_acquire(awake)!=ESP_OK) return;
    uint8_t mac[6]{};
    if (esp_read_mac(mac,ESP_MAC_WIFI_STA)!=ESP_OK) return;
    jacce_storage_descriptors(mac,internal,sd);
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
    if (!powered() || usb_new_phy(&phyCfg,&phy)!=ESP_OK || !tusb_init(0,&init)) {
        trace(InitFailed);
        if (phy) usb_del_phy(phy);
        usbBusAttach(false);
        display(TR("USB access unavailable. Reconnect and try again."));
        delay(3000);
        return;
    }
    StorageSession session;
    uint32_t sample=millis();
    for (;;) {
        tud_task_ext(2,false);
        if (diagnostic[1]==Connecting && tud_mounted()) trace(Connected);
        const uint32_t now=millis();
        if (session.finished(now,allEjected())) break;
        if (now-sample>=100) {
            sample=now;
            if (session.unplugged(now,jacceUsbStatus(false))) break;
        }
    }
    const bool ejected=allEjected();
    trace(ejected ? Ejected : Unplugged);
    tud_disconnect();
    for (auto& unit:units) if (unit.ready()) unit.sync();
    tud_deinit(0);
    usb_del_phy(phy);
    usbBusAttach(false);
    display(TR("Storage stopped. Restarting..."));
    if (ejected && jacceUsbStatus(false)==1) {
        ticket[0]=~Token;
        ticket[1]=Token;
    }
}
}
