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
        # Keep shadow headers local to the transport fixture.
        for name in ("driver/gpio.h", "esp_rom_sys.h", "soc/soc.h", "soc/io_mux_reg.h", "soc/gpio_reg.h", "soc/gpio_sig_map.h",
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
        for scenario in ("sos-mailbox", "sos-default", "sos-global", "sos-local", "sos-no-sim",
                         "sos-wrong-network", "sos-lost-network", "sos-long-number", "sos-cancelled",
                         "cellular-tools", "park-scan", "scan-supply", "scan-warning", "scan-shutdown",
                         "scan-pins", "scan-rejoin", "scan-reboot", "park-late",
                         "recover-boot", "recover-register", "recover-lost", "recover-warning",
                         "gsm-loss-register", "gsm-loss-select", "gsm-loss-swap", "gsm-loss-trial", "gsm-receipt",
                         "gsm-loss-trial-swap", "gsm-loss-trial-queued", "gsm-loss-trial-cancel",
                         "gsm-loss-trial-armed", "gsm-loss-trial-full",
                         "gsm-loss-trial-manual", "gsm-loss-trial-manual-cancel",
                         "gsm-loss-cmux", "gsm-loss-cmux-live",
                         "scan-loss", "park-loss",
                         "park-tools", "sleep-tools", "park-up-call", "park-up-sms",
                         "tools-call", "tools-sms", "tools-power",
                         "backup-off", "backup-off-cold", "backup-live", "backup-off-posted",
                         "backup-off-cancel", "backup-live-cancel", "backup-live-busy",
                         "backup-off-nosim", "backup-off-locked", "backup-off-cache", "backup-off-incomplete",
                         "backup-off-unsupported", "backup-off-malformed", "backup-off-store",
                         "backup-off-other", "backup-off-swap",
                         "retry-clock-call","retry-clock-sms","park-ri", "park-call", "park-sms", "park-timeout", "cancel-read-call", "cancel-read-sms", "plain-read-call", "plain-read-sms", "cancel-wake-call", "cancel-wake-sms",
                         "mute-hangup", "mute-local", "mute-call", "mute-pin", "mute-repeat", "quietboot-clean", "quietboot-retained", "quietboot-input", "quietboot-nack",
                         "cut-cancel", "cut-direction", "cut-retry", "cut-repeat", "cut-stuck", "cycles-call-30000", "cycles-sms-30000", "cycles-call-60000", "cycles-sms-60000",
                         "cycles-call-90000", "cycles-sms-90000", "cycles-call-300000", "cycles-sms-300000",
                         "clamp-call", "clamp-sms", "pad-check", "pad-call", "pad-sms", "rearm-call", "rearm-sms", "drift-call", "drift-sms", "during-call", "during-sms", "timed-attach-90000", "timed-fault-90000", "timed-call-30000", "timed-sms-30000", "timed-call-60000", "timed-sms-60000",
                         "timed-call-90000", "timed-sms-90000", "timed-call-300000", "timed-sms-300000", "gauge", "offline-wake", "offline-minute", "off-idle-low", "off-idle-power", "off-idle-unlock", "sleep-call", "sleep-sms", "normal", "status-backlog", "fail-control", "fail-at", "fail-data", "refused", "cancel",
                         "no-ri", "missing-xl", "registration-race", "call-race", "call-error",
                         "power-health", "rat-data", "mux-powerdown",
                         "cold-start", "audio-retry", "audio-fault", "release-retry", "warm-boot", "slow-key",
                         "tx-cms332", "tx-reset", "tx-config", "tx-en", "tx-no-bat",
                         "tx-gauge-fail", "tx-no-i2c", "ims-data",
                         "pdp-owner", "apn-read", "apn-auto-boot", "apn-manual", "apn-recheck",
                         "apn-dns-ring", "apn-ppp-retry", "apn-cancel", "ims-no-call", "ims-csfb", "sms-only", "tx-reset-guard"):
            subprocess.run([output, scenario], timeout=30, check=True)


if __name__ == "__main__":
    main()
