#pragma once

// LILYGO T-Deck MAX, European SIMCom A7682E variant.
// The XL9555 pin constants use flattened indices Pxy = 8*x+y.
#define BOARD_PROFILE_ID         "JACCE:TDECKMAX:A7682E:V1"
#define BOARD_COMPONENT_ID       "tdeckmax"
#define BOARD_BOOT_NAMESPACE     "jacce_boot"
#define DEVICE_NAME              "jacceOS"
#define DEVICE_AP_PREFIX         "jacce"
#define BOARD_CONFIRM_INPUT_NAME "enter"

#define BOARD_DEFAULT_BRIGHTNESS 0

#include "config/FirmwareVersion.h"
#define BOARD_RELEASE_REPO       "shapeless-kNt/jacce"
#define HAS_CONTACT_RENAME       true

#define HAS_DISPLAY       true
#define HAS_KEYBOARD      true
#define HAS_TOUCH         true
#define HAS_TRACKBALL     false
#define HAS_SCROLLWHEEL   false
#define HAS_LORA          true
#define HAS_WIFI          true
// Wi-Fi STA is managed by the board. The Reticulum pump uses its TCP
// client only, not the optional separate AP or AutoInterface classes.
#define JACCE_RNS_WIFI_INTERFACES 0
#define HAS_TCP_CLIENT    true
#define HAS_SD            true
#define HAS_AUDIO         true
#define HAS_GPS           true
#define HAS_BATTERY_MODEL true
#define HAS_MODEM         true

#define NVS_NS_IDENTITY         "jacce_id"
#define NVS_NS_MSG              "jacce_msg"
#define SD_PATH_ROOT            "/jacce"
#define SD_PATH_CONFIG_DIR      "/jacce/config"
#define SD_PATH_USER_CONFIG     "/jacce/config/user.json"
#define SD_PATH_MESSAGES        "/jacce/messages"
#define SD_PATH_CONTACTS        "/jacce/contacts"
#define SD_PATH_IDENTITY_DIR    "/jacce/identity"
#define SD_PATH_IDENTITY        "/jacce/identity/identity.key"
#define SD_PATH_IMPORT_IDENTITY "/jacce/identity/import.identity"
#define SD_PATH_IMPORT_ID       "/jacce/identity/import.key"
#define SD_PATH_TRANSPORT       "/jacce/transport"
#define SD_PATH_SMS             "/jacce/sms"
#define SD_PATH_POWER           "/jacce/power"

#define I2C_SDA       13
#define I2C_SCL       14
#define I2C_FREQUENCY 400000

#define XL9555_ADDR         0x20
#define XL9555_MODEM_EN     0
#define XL9555_LORA_EN      1
#define XL9555_GPS_EN       2
#define XL9555_IMU_1V8_EN   3
#define XL9555_LORA_SEL     4
#define XL9555_MOTOR_EN     5
#define XL9555_AMP_EN       6
#define XL9555_TOUCH_RST    7
#define XL9555_MODEM_PWRKEY 8
#define XL9555_KB_RST       9
#define XL9555_AUDIO_SEL    10

#define SPI_SCK   36
#define SPI_MOSI  33
#define SPI_MISO  47

#define LORA_CS    3
#define LORA_RST   4
#define LORA_IRQ   5
#define LORA_BUSY  6
#define LORA_RXEN  -1
#define LORA_TXEN  -1

#define LORA_HAS_TCXO          true
#define LORA_DIO2_AS_RF_SWITCH true

#define LORA_TCXO_VOLTAGE      0x04

#define LORA_USE_DCDC_REGULATOR true

#define LORA_OCP_TUNED         0x38

#define LORA_DEFAULT_FREQ      868000000
#define LORA_DEFAULT_BW        125000
#define LORA_DEFAULT_SF        8
#define LORA_DEFAULT_CR        5
#define LORA_DEFAULT_TX_POWER  22

#define LORA_DEFAULT_PREAMBLE  18

#define EPD_CS     34
#define EPD_DC     35
#define EPD_BUSY   37
#define EPD_RST    9
#define EPD_FRONTLIGHT_PWM 41
#define TFT_WIDTH  240
#define TFT_HEIGHT 320

#define KB_I2C_ADDR       0x34
#define KB_INT            15
#define KB_BACKLIGHT_PWM  42

#define TOUCH_INT         12
#define TOUCH_I2C_ADDR_1  0x1A
#define TOUCH_I2C_ADDR_2  0x1A

#define SD_CS 48

#define GPS_RX    2
#define GPS_TX    16
#define GPS_PPS   1
#define GPS_BAUD  38400

#define MODEM_UART_RX  11
#define MODEM_UART_TX  10
#define MODEM_RI       7
#define MODEM_DTR      8
#define MODEM_BAUD     115200

#define ES8311_I2C_ADDR   0x18

#define ES8311_MCLK       38
#define ES8311_SCLK       39
#define ES8311_LRCK       18
#define ES8311_I2S_TX     40
#define ES8311_I2S_RX     17
#define IMU_I2C_ADDR      0x28
#define IMU_INT           21
#define FUEL_GAUGE_ADDR   0x55
#define HAPTIC_I2C_ADDR   0x5A
#define CHARGER_ADDR_SY6970  0x6A
#define CHARGER_ADDR_BQ25896 0x6B

#define BOOT_BUTTON 0

#define MAX_PACKET_SIZE 255
#define SPI_FREQUENCY   8000000
