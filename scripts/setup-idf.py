#!/usr/bin/env python3
import argparse
import hashlib
import os
import platform
import shutil
import subprocess
import sys
import tarfile
import venv
import zipfile
from pathlib import Path
from tempfile import TemporaryDirectory

PACKAGES = (
    "cmake==4.0.3", "ninja==1.13.0", "esp-idf-kconfig==2.6.0",
    "esp-idf-size==1.8.0", "esp-idf-nvs-partition-gen==0.4.0",
    "esp-idf-diag==0.2.0", "esp-coredump==1.19.0", "idf-component-manager==2.5.3",
    "esptool==5.7.0", "intelhex==2.3.0", "pyparsing==3.3.4", "psutil==7.2.2",
)

SOURCES = (
    ("fw", "https://github.com/espressif/crosstool-NG/releases/download/esp-14.4.0_20261030/xtensa-esp-elf-14.4.0_20261030-x86_64-linux-gnu.tar.xz",
     "affc6bad2249c80bf08d524af49d81bcc0fb49f0f47fccd6c7283af6d99a7e0a"),
    ("fw", "https://github.com/pioarduino/esp-idf/releases/download/v5.5.6.261115/esp-idf-v5.5.6.tar.xz",
     "16af76d40aaa315ad0bc8207ece6992e8303dcfffaf91dca36d8712d93a8f284"),
    ("fw/roms", "https://github.com/espressif/esp-rom-elfs/releases/download/20260528/esp-rom-elfs-20260528.tar.gz",
     "caa463d3cbef2430a5a35847c1d9f2f152403b17a802050927ff60c8da54fe46"),
    ("fw", "https://github.com/espressif/arduino-esp32/releases/download/3.3.13/esp32-core-3.3.13.tar.xz",
     "80c3e459f715fed3265e2c62cfc376216e1cc3fc75dce158636aec0ba5a1f0e6"),
    ("fw/littlefs", "https://components-file.espressif.com/components/joltwallet/littlefs/1.23.3/joltwallet__littlefs-v1.23.3.zip",
     "a3eca70f7e365498e67681a93b2445fba4d5b7282c644a310364e53dd0c2d5df"),
    (".", "https://codeload.github.com/lvgl/lvgl/tar.gz/refs/tags/v8.3.11",
     "83b7325a4b78cbb19a39f3ac75346c8086926d7faeab5ff2d825c20da0bbdb46"),
    ("fw", "https://codeload.github.com/adafruit/Adafruit_BusIO/tar.gz/refs/tags/1.17.3",
     "1f11cb7072980d4bead5341bf2481e6b30fed82433ead06a944717b1e22cca78"),
    ("fw", "https://codeload.github.com/adafruit/Adafruit_TCA8418/tar.gz/refs/tags/1.0.2",
     "62df35a068d6d257cfa188c14b1cf492043c896df64ad4e5fbae75e273cd74a3"),
    ("fw", "https://codeload.github.com/bblanchon/ArduinoJson/tar.gz/refs/tags/v7.4.3",
     "a2a8a277fc3cd0404499199bf1468682ea3688f354be0eaf6af8648366911257"),
    ("fw", "https://codeload.github.com/drowe67/codec2/tar.gz/310777b1c6f1af0bc7c72f5b32f80f6fd9136962",
     "09cd6d03f26790f121fce75fa3e6d39f465fe2521d34fb0d0a2bb0e06a243d12"),
    ("fw/minimp3.h", "https://raw.githubusercontent.com/lieff/minimp3/1e6bba12c4e0a9dbe6f6df3f2b63948afd408a13/minimp3.h",
     "4cad6217a2aacbe0a0b3daef92832dc8b3c9157fead653b22d8e725708fb49a1"),
    ("fw/libssh2-1.11.1.tar.gz", "https://libssh2.org/download/libssh2-1.11.1.tar.gz",
     "d9ec76cbe34db98eec3539fe2c899d26b0c837cb3eb466a56b0f109cabf658f7"),
)


def install_source(deps, destination, url, expected):
    target = deps / destination
    with TemporaryDirectory(dir=deps) as temp:
        file = Path(temp) / "download"
        print(url, flush=True)
        subprocess.run(["curl", "-fsSL", "--proto", "=https", "--retry", "3", "--connect-timeout", "30",
                        "--output", file, url], check=True)
        with file.open("rb") as stream:
            if hashlib.file_digest(stream, "sha256").hexdigest() != expected:
                raise SystemExit(f"Unexpected SHA-256 for {url}")
        if destination.endswith((".h", ".tar.gz")):
            file.replace(target)
        elif url.endswith(".zip"):
            with zipfile.ZipFile(file) as archive:
                archive.extractall(target)
        else:
            with tarfile.open(file) as archive:
                archive.extractall(target, filter="data")


def setup(deps):
    stamp = deps / ".jacce-idf"
    expected = hashlib.sha256(repr((SOURCES, PACKAGES)).encode()).hexdigest()
    if stamp.is_file() and stamp.read_text() == expected:
        return
    if deps.exists() and any(deps.iterdir()):
        raise SystemExit("Use an empty directory or a matching jacce toolchain")
    deps.mkdir(parents=True, exist_ok=True)
    (deps / "fw").mkdir()
    for source in SOURCES:
        install_source(deps, *source)
    venv.create(deps / "venv", with_pip=True)
    tools = deps / "venv/bin"
    subprocess.run([tools / "python", "-m", "pip", "install", *PACKAGES], check=True)
    cmake_dir = deps / "cmake-4.0.3-linux-x86_64/bin"
    cmake_dir.mkdir(parents=True)
    (cmake_dir / "cmake").symlink_to(tools / "cmake")
    (deps / "ninja").symlink_to(tools / "ninja")
    stamp.write_text(expected)


def main():
    parser = argparse.ArgumentParser(description="jacce dependencies for Linux x86_64")
    parser.add_argument("--deps", type=Path, required=True, help="New or previously installed dependency directory")
    parser.add_argument("--build", type=Path, help="Build firmware into a new directory")
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args()
    if sys.version_info < (3, 12) or sys.platform != "linux" or platform.machine() != "x86_64":
        parser.error("Use Python 3.12 or newer on Linux x86_64")
    for tool in ("cc", "bash", "curl", "git", "sha256sum"):
        if not shutil.which(tool):
            parser.error(f"Missing tool {tool}")
    deps = args.deps.resolve()
    setup(deps)
    tools = deps / "venv/bin"
    python = tools / "python"
    if args.build:
        env = os.environ.copy()
        env["PATH"] = str(tools) + os.pathsep + env["PATH"]
        env["ESP_ROM_ELF_DIR"] = str(deps / "fw/roms")
        script = Path(__file__).with_name("build-local-idf.py")
        subprocess.run([python, script, "--deps", deps, "--output", args.build,
                        "--ssh-archive", deps / "fw/libssh2-1.11.1.tar.gz",
                        "--jobs", str(args.jobs)], env=env, check=True)


if __name__ == "__main__":
    main()
