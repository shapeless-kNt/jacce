#!/usr/bin/env python3
"""Offline MAX regression suite. Requires Linux, g++, Python 3.10+ and local inputs.

Pass the pinned manufacturer header described in tests/check_max_pins.py
and the ArduinoJson 7.4.3 src directory. Never opens a serial port.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests"
CASES = """
archive_idle audio_pause audio_pins boot_rails charger_frame codec_bus contact_mirror empty_queues gauge_view gnss_slice gnss_store
energy_matrix identity_display idle_ui inbox_offline irq_restore keyboard_lock keyboard_task light_timer lora_boot
motion_recovery network_wait node_snapshot panel_bus power_log_retry radio_idle rail_guard rrc_catalog rrc_offline_wait
sd_activity service_task side_wake storage_status touch_standby wifi_snapshot test_energy_log
""".split()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path, help="Local LILYGO TDeckMaxBoard.h")
    parser.add_argument("arduinojson", type=Path, help="Directory containing ArduinoJson.h")
    args = parser.parse_args()
    checks = [
        ("check_max_pins", [args.reference.resolve(), ROOT / "src/boards/tdeckmax/config/BoardConfig.h"]),
        *((case, []) for case in CASES),
        ("board_transport/run", [args.arduinojson.resolve()]),
    ]
    # Some scripts use Python asserts, others enable UBSan in recoverable mode.
    env = os.environ.copy()
    env.pop("PYTHONOPTIMIZE", None)
    env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    failures = []
    for case, extra in checks:
        print("RUN", case, flush=True)
        result = subprocess.run([sys.executable, TESTS / (case + ".py"), *extra],
                                cwd=ROOT, env=env)
        if result.returncode:
            failures.append(case)
        print("FAIL" if result.returncode else "PASS", case, flush=True)
    print(f"{len(checks)-len(failures)}/{len(checks)} MAX checks passed")
    if failures:
        raise SystemExit("Failed checks: " + ", ".join(failures))


if __name__ == "__main__":
    main()
