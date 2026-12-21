#!/usr/bin/env python3
"""Exercise the actual modem task on Linux with synthetic UART and GPIO.

Pass the directory containing ArduinoJson.h from ArduinoJson 7.4.3.
All code is built in a temporary directory, including the modem core.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("arduinojson", type=Path)
    args = parser.parse_args()
    if not (args.arduinojson / "ArduinoJson.h").is_file():
        parser.error("Pass the directory containing ArduinoJson.h")
    test = Path(__file__).resolve().parent
    src = test.parents[1] / "src"
    with tempfile.TemporaryDirectory(prefix="jacce-board-") as build:
        output = Path(build) / "run"
        # The mocks live in Arduino.h. Keep these shadow paths test-local.
        for name in ("driver/gpio.h", "esp_rom_sys.h", "soc/soc.h", "soc/io_mux_reg.h", "soc/gpio_reg.h",
                     "SD.h", "Preferences.h", "freertos/FreeRTOS.h", "freertos/task.h",
                     "hal/SharedSPIBus.h", "hal/I2cBus.h", "Wire.h",
                     "esp_event.h", "esp_netif.h", "esp_netif_ppp.h"):
            header = Path(build) / name
            header.parent.mkdir(exist_ok=True)
            header.write_text("#pragma once\n", encoding="ascii")
        include = [test, build, src / "boards/tdeckmax", src / "core", src,
                   src / "modem", test.parent / "host"]
        compiler = [
            os.environ.get("CXX", "g++"), "-std=c++17", "-Wall", "-Wextra", "-Wpedantic",
            "-fno-pie", "-no-pie", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
            "-D_GLIBCXX_SANITIZE_VECTOR", "-fno-omit-frame-pointer", "-O0", "-g", "-UNDEBUG",
            *(f"-I{path}" for path in include), "-isystem", args.arduinojson.resolve(),
        ]
        subprocess.run([*compiler, test / "ppp.cpp", "-o", output], check=True)
        subprocess.run([output], timeout=10, check=True)
        subprocess.run([
            *compiler, test / "harness.cpp", *sorted((src / "modem").glob("*.cpp")), "-o", output,
        ], check=True)
        for scenario in ("normal", "status-backlog", "fail-control", "fail-at", "fail-data", "refused", "cancel",
                         "no-ri", "missing-xl", "registration-race", "call-race", "call-error",
                         "power-health", "rat-data", "mux-powerdown",
                         "cold-start", "audio-retry", "audio-fault", "release-retry", "warm-boot", "slow-key",
                         "tx-cms332", "tx-reset", "tx-config", "tx-en", "tx-no-bat",
                         "tx-gauge-fail", "tx-no-i2c", "ims-data",
                         "pdp-owner", "apn-read", "apn-auto-boot", "apn-manual", "apn-recheck",
                         "apn-dns-ring", "apn-ppp-retry", "ims-no-call", "ims-csfb", "sms-only", "tx-reset-guard"):
            subprocess.run([output, scenario], timeout=30, check=True)


if __name__ == "__main__":
    main()
