#!/usr/bin/env python3
"""Compile and run the USB network tests on Linux or WSL without a board."""
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    tests = Path(__file__).resolve().parent
    src = tests.parents[1] / "src" / "usbnet"
    flags = [
        "-Wall", "-Wextra", "-Werror", "-DJACCE_DESCRIPTOR_TEST",
        "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
        "-fno-pie", "-no-pie", "-g", "-I", src,
    ]
    with tempfile.TemporaryDirectory(prefix="jacce-usbnet-") as build:
        descriptors = Path(build) / "descriptors"
        policy = Path(build) / "forward"
        subprocess.run([
            os.environ.get("CC", "gcc"), "-std=c11", *flags,
            "-isystem", src / "tinyusb/src", "-isystem", src / "tinyusb/lib/networking",
            src / "Descriptors.c", tests / "test_descriptors.c", "-o", descriptors,
        ], check=True)
        subprocess.run([descriptors], check=True)
        subprocess.run([
            os.environ.get("CXX", "g++"), "-std=c++17", *flags,
            tests / "test_forward.cpp", "-o", policy,
        ], check=True)
        subprocess.run([policy], check=True)
        disks = Path(build) / "disks"
        subprocess.run([
            os.environ.get("CXX", "g++"), "-std=c++17", *flags,
            "-isystem", src / "tinyusb/src", "-isystem", src / "tinyusb/lib/networking",
            tests / "test_disks.cpp", "-o", disks,
        ], check=True)
        subprocess.run([disks], check=True)


if __name__ == "__main__":
    main()
