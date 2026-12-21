#!/usr/bin/env python3
"""Compare jacce's MAX profile with a pinned copy of the manufacturer header.

The ESP UART pin names use the MCU's point of view. LILYGO's A7682E macros
use the module's point of view. The mapping below follows the LILYGO test_AT
sketch. ES8311 data directions follow the schematic p. 8 (DOUT 40, DIN 17
on the ESP32). Numeric values are checked, not peripheral functionality.
No connection to the device or network is made. Pass TDeckMaxBoard.h and
BoardConfig.h as two local paths. Download the first separately from
https://raw.githubusercontent.com/Xinyuan-LilyGO/T-Deck-MAX/64a94511ce8180d8b9fe9a755d48f5b24d874fa9/lib/TDeckMaxBoard/src/TDeckMaxBoard.h
"""
import argparse
import hashlib
import re
from pathlib import Path


def parse(path):
    definitions = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        match = re.match(r"^#define +([A-Z_0-9]+)\s+([^ /]+)", line)
        if not match:
            continue
        key, value = match.groups()
        try:
            definitions[key] = int(value.strip("()"), 0)
        except ValueError:
            if value in definitions:
                definitions[key] = definitions[value]
    return definitions


maps = '''
BOOT_PIN BOOT_BUTTON
I2C_SDA I2C_SDA
I2C_SCL I2C_SCL
SPI_SCK SPI_SCK
SPI_MOSI SPI_MOSI
SPI_MISO SPI_MISO
I2C_ADDR_ES8311 ES8311_I2C_ADDR
I2C_ADDR_XL9555 XL9555_ADDR
I2C_ADDR_MOTOR HAPTIC_I2C_ADDR
I2C_ADDR_TOUCH TOUCH_I2C_ADDR_1
I2C_ADDR_TOUCH TOUCH_I2C_ADDR_2
I2C_ADDR_GYROSCOPE IMU_I2C_ADDR
I2C_ADDR_KEYBOARD KB_I2C_ADDR
I2C_ADDR_BQ27220 FUEL_GAUGE_ADDR
I2C_ADDR_BQ25896 CHARGER_ADDR_BQ25896
I2C_ADDR_SY6970 CHARGER_ADDR_SY6970
XL9555_00_6609_EN XL9555_MODEM_EN
XL9555_01_LORA_EN XL9555_LORA_EN
XL9555_02_GPS_EN XL9555_GPS_EN
XL9555_03_1V8_EN XL9555_IMU_1V8_EN
XL9555_04_LORA_SEL XL9555_LORA_SEL
XL9555_05_MOTOR_EN XL9555_MOTOR_EN
XL9555_06_AMPLIFIER XL9555_AMP_EN
XL9555_07_TOUCH_RST XL9555_TOUCH_RST
XL9555_10_PWRKEY_EN XL9555_MODEM_PWRKEY
XL9555_11_KEY_RST XL9555_KB_RST
XL9555_12_AUDIO_SEL XL9555_AUDIO_SEL
KEYBOARD_INT KB_INT
KEYBOARD_LED KB_BACKLIGHT_PWM
TOUCH_INT TOUCH_INT
GYROSCOPE_INT IMU_INT
ES8311_MCLK ES8311_MCLK
ES8311_SCLK ES8311_SCLK
ES8311_ASDOUT ES8311_I2S_TX
ES8311_LRCK ES8311_LRCK
ES8311_DSDIN ES8311_I2S_RX
EPD_BL EPD_FRONTLIGHT_PWM
EPD_DC EPD_DC
EPD_CS EPD_CS
EPD_BUSY EPD_BUSY
EPD_RST EPD_RST
SD_CS SD_CS
LORA_CS LORA_CS
LORA_BUSY LORA_BUSY
LORA_RST LORA_RST
LORA_INT LORA_IRQ
GPS_RXD GPS_RX
GPS_TXD GPS_TX
GPS_PPS GPS_PPS
A7682E_RI MODEM_RI
A7682E_DTR MODEM_DTR
A7682E_RXD MODEM_UART_TX
A7682E_TXD MODEM_UART_RX
'''.strip().splitlines()+['LCD_HOR_SIZE TFT_WIDTH','LCD_VER_SIZE TFT_HEIGHT']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("config", type=Path)
    args = parser.parse_args()
    digest = hashlib.sha256(args.reference.read_bytes()).hexdigest()
    if digest != "7a0e1445f2d2177813ccdf844008aaf1f3e2aa1c9902e17d4a7b39354960943a":
        parser.error("Unexpected TDeckMaxBoard.h. Use the pinned revision without changing line endings.")
    ref = parse(args.reference)
    test = parse(args.config)
    for line in maps:
        a, b = line.split()
        if not a.startswith("LCD"):
            a = "BOARD_" + a
        if a not in ref or b not in test or test[b] != ref[a]:
            raise SystemExit(f"FAIL {a}={ref.get(a)} vs {b}={test.get(b)}")
        print(a, b, test[b])
    print("All", len(maps), "match")


if __name__ == "__main__":
    main()
