#!/usr/bin/env python3
"""Compile and run USB network and storage tests on Linux or WSL without a board."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--deps", type=Path, help="Also test power cuts against the setup-idf.py LittleFS sources")
    args = parser.parse_args()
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
        # Keep the actual TinyUSB class and MAX descriptors as C translation units.
        # The C++ harness links the firmware callbacks and emulates only bus and media.
        includes = ["-isystem", src / "tinyusb/src", "-isystem", src / "tinyusb/lib/networking"]
        fifo = Path(build) / "dwc2"
        subprocess.run([
            os.environ.get("CC", "gcc"), "-std=c11", *flags, *includes,
            "-ffunction-sections", "-Wl,--gc-sections",
            src / "Descriptors.c", tests / "test_dwc2.c", "-o", fifo,
        ], check=True)
        subprocess.run([fifo], check=True)
        objects = []
        for source in (src / "Descriptors.c", src / "tinyusb/src/class/msc/msc_device.c"):
            obj = Path(build) / (source.stem + ".o")
            subprocess.run([
                os.environ.get("CC", "gcc"), "-std=c11", *flags, *includes,
                "-c", source, "-o", obj,
            ], check=True)
            objects.append(obj)
        msc = Path(build) / "msc"
        subprocess.run([
            os.environ.get("CXX", "g++"), "-std=c++17", *flags, *includes,
            tests / "test_msc.cpp", *objects, "-o", msc,
        ], check=True)
        subprocess.run([msc], check=True)
        if args.deps:
            lfs = args.deps / "fw/littlefs/src/littlefs"
            flash = Path(build) / "flash"
            subprocess.run([
                os.environ.get("CC", "gcc"), "-std=c11", *flags, "-O1",
                "-DLFS_NO_DEBUG", "-DLFS_NO_WARN", "-DLFS_NO_ERROR", "-I", lfs,
                tests / "test_flash.c", lfs / "lfs.c", lfs / "lfs_util.c", "-o", flash,
            ], check=True)
            subprocess.run([flash], check=True)


if __name__ == "__main__":
    main()
