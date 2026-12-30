#!/usr/bin/env python3

import argparse
import hashlib
import re
import tarfile
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

def require(path):
    if not path.exists():
        raise SystemExit(f"Missing dependency: {path}")
    return path

def main():
    parser=argparse.ArgumentParser(description="Build jacceOS 0.5d for the T-Deck MAX using local ESP-IDF sources")
    parser.add_argument("--deps",type=Path,required=True,help="Directory with fw/, lvgl-8.3.11/, ninja and cmake-4.0.3-linux-x86_64/")
    parser.add_argument("--output",type=Path,required=True,help="New empty/nonexistent build directory")
    parser.add_argument("--python",default=sys.executable,help="Python with IDF and esptool dependencies, including intelhex")
    parser.add_argument("--jobs",type=int,default=4)
    parser.add_argument("--min-free", type=int, default=0,
                        help="Require this many free bytes in each OTA slot after linking")
    parser.add_argument("--prepare-only",action="store_true")
    parser.add_argument("--panic-diagnostics",action="store_true",help="Diagnostics: print panic/backtrace to local serial before reboot. No persistent coredump.")
    parser.add_argument("--ssh-archive",dest="ssh_archive",type=Path,required=True,
        help="Pinned libssh2 1.11.1 tar.gz for the SSH client.")
    args=parser.parse_args()
    root=Path(__file__).resolve().parents[1]
    deps=args.deps.resolve()
    fw=require(deps/"fw")
    lv=require(deps/"lvgl-8.3.11")
    idf=require(fw/"esp-idf-v5.5.7")
    toolchain=require(fw/"xtensa-esp-elf"/"bin")
    cmake=require(deps/"cmake-4.0.3-linux-x86_64"/"bin"/"cmake")
    ninja=require(deps/"ninja")
    out=args.output.resolve()
    if out.exists() and any(out.iterdir()):
        raise SystemExit("Output must be a NEW empty directory; refusing to overwrite files.")
    out.mkdir(parents=True,exist_ok=True)
    for dirname in ("src","config","partitions","protocol"):
        shutil.copytree(root/dirname,out/dirname)
    shutil.copy2(root/"CMakeLists.txt",out)
    # Regenerate in the build tree only. Keep an existing smaller, verified
    # stream if the optional Zopfli encoder is unavailable in this environment.
    bosch = [sys.executable, str(root/"scripts"/"pack-bhi260ap.py"), "--root", str(out)]
    subprocess.run(bosch, check=True)
    components=out/"components"
    components.mkdir()
    netif=components/"esp_netif"
    shutil.copytree(require(idf/"components/esp_netif"),netif,symlinks=True)
    p=netif/"lwip/esp_netif_lwip_ppp.c"
    text,changed=re.subn(r'"%s: [^"\n]*connect time reached"', '"%s: PPP connection time limit reached"',p.read_text())
    if changed!=1:raise SystemExit("Unexpected PPP diagnostic")
    p.write_text(text)
    arduino=components/"framework-arduinoespressif32"
    shutil.copytree(require(fw/"esp32-core-4.0.0"),arduino,symlinks=True,ignore=shutil.ignore_patterns("esp32-core-4.0.0"))
    shutil.copytree(require(fw/"littlefs"),components/"littlefs",symlinks=True)
    # The disk boot uses the native filesystem transaction under the
    # existing VFS lock. Only adapt the audited copy in this build tree.
    port=components/"littlefs"/"src"
    for path, digest in [(port/"esp_littlefs.c","fdfc904f30700e8dbb1c6f6c3300753c654037aef372ff2a6483caed32dbbea6"),
                         (port/"littlefs/lfs.c","a36d6a095785ddea9571d541d68d3e4ef01d5b255a99d17d3f07fb6ea60ea132")]:
        if hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
            raise SystemExit("Unexpected LittleFS implementation: "+path.name)
    for name in ("DiskPort.inc","DiskFlash.h","DiskAhead.h"):
        shutil.copy2(out/"src/usbnet"/name,port/name)
    with (port/"esp_littlefs.c").open("a") as source:
        source.write('\n#include "DiskPort.inc"\n')

    p=arduino/"CMakeLists.txt"
    s=p.read_text()
    old="REQUIRES ${requires} PRIV_REQUIRES ${priv_requires}"
    new="REQUIRES ${requires} esp_netif esp_wifi PRIV_REQUIRES ${priv_requires} littlefs"
    if old in s:s=s.replace(old,new,1)
    if new not in s:raise SystemExit("Unexpected Arduino component layout")
    define="target_compile_definitions(${COMPONENT_LIB} PUBLIC ARDUINO_USB_CDC_ON_BOOT=1 ARDUINO_USB_MODE=1)"
    if define not in s:s+="\n"+define+"\n"
    p.write_text(s)
    p=out/"src"/"CMakeLists.txt"
    s=p.read_text().replace("PRIV_REQUIRES framework-arduinoespressif32 ","PRIV_REQUIRES framework-arduinoespressif32 jacce_deps littlefs ")
    s+='''
target_compile_definitions(${COMPONENT_LIB} PRIVATE JACCE_LFS_DISK_PORT=1)
target_include_directories(${COMPONENT_LIB} PRIVATE "$ENV{IDF_PATH}/components/esp_netif/include" "$ENV{IDF_PATH}/components/esp_netif/private_include" "$ENV{IDF_PATH}/components/lwip/include/apps" "$ENV{IDF_PATH}/components/lwip/include")
target_compile_definitions(${COMPONENT_LIB} PRIVATE ARDUINO_USB_CDC_ON_BOOT=1 ARDUINO_USB_MODE=1 BOARD_HAS_PSRAM JACCE_TDECKMAX=1 JACCE_AUDIO_DEVICE=1 STORAGE_DEFERRED_IO=1 DEVICE_SERVICE_TASK=1 RS_HANDHELD_FFI_LINKED=1 HANDHELD_RRC_UI_ENABLED=1 DISPLAY_WIDTH=240 DISPLAY_HEIGHT=320 LV_CONF_INCLUDE_SIMPLE=1)
'''
    p.write_text(s)
    libs=components/"jacce_deps";libs.mkdir()
    for name in ("Adafruit_BusIO-1.17.4","Adafruit_TCA8418-1.0.2","ArduinoJson-7.4.3"):
        require(fw/name)
    (libs/"CMakeLists.txt").write_text(f'''
set(FW "{fw}")
set(LV "{lv}")
file(GLOB_RECURSE LV_SRC "${{LV}}/src/*.c")
file(GLOB ADA_BUS "${{FW}}/Adafruit_BusIO-1.17.4/*.cpp")
file(GLOB ADA_KBD "${{FW}}/Adafruit_TCA8418-1.0.2/*.cpp")
idf_component_register(SRCS ${{LV_SRC}} ${{ADA_BUS}} ${{ADA_KBD}}
 INCLUDE_DIRS "${{LV}}" "${{FW}}/Adafruit_BusIO-1.17.4" "${{FW}}/Adafruit_TCA8418-1.0.2" "${{FW}}/ArduinoJson-7.4.3/src" "{out}/src/ui"
 REQUIRES framework-arduinoespressif32)
target_compile_definitions(${{COMPONENT_LIB}} PUBLIC LV_CONF_INCLUDE_SIMPLE=1)
# Apply the UI link-time optimization policy to the graphics library.
# Preserve compiler settings for the bus and keyboard drivers.
if((JACCE_COMPACT_APP OR JACCE_EXPERIMENTAL_SIZE_LINK) AND CMAKE_C_COMPILER_ID STREQUAL "GNU" AND CMAKE_C_COMPILER_VERSION VERSION_GREATER_EQUAL 12)
  set_property(SOURCE ${{LV_SRC}} APPEND PROPERTY COMPILE_OPTIONS -Oz -flto=6)
endif()
target_compile_options(${{COMPONENT_LIB}} PRIVATE "-ffile-prefix-map={deps}=/deps")
''')
    third=out/"third_party";third.mkdir()
    decoder=require(fw/"minimp3.h")
    if hashlib.sha256(decoder.read_bytes()).hexdigest()!="4cad6217a2aacbe0a0b3daef92832dc8b3c9157fead653b22d8e725708fb49a1":
        raise SystemExit("Unexpected minimp3 header")
    (third/"minimp3").mkdir()
    shutil.copy2(decoder,third/"minimp3")
    (third/"codec2").symlink_to(require(fw/"codec2-310777b1c6f1af0bc7c72f5b32f80f6fd9136962"),target_is_directory=True)
    (out/"scripts").mkdir()
    shutil.copy2(root/"scripts"/"fetch-codec2.sh",out/"scripts")
    subprocess.run(["bash",str(out/"scripts"/"fetch-codec2.sh"),"--local-source"],check=True)
    (out/"config"/"local.defaults").write_text('''CONFIG_ARDUINO_VARIANT="esp32s3"
CONFIG_ARDUINO_SELECTIVE_COMPILATION=y
CONFIG_ARDUINO_SELECTIVE_FS=y
CONFIG_ARDUINO_SELECTIVE_SD=y
CONFIG_ARDUINO_SELECTIVE_SPI=y
CONFIG_ARDUINO_SELECTIVE_Wire=y
CONFIG_ARDUINO_SELECTIVE_Preferences=y
CONFIG_ARDUINO_SELECTIVE_Network=y
CONFIG_ARDUINO_SELECTIVE_WiFi=y
CONFIG_ARDUINO_SELECTIVE_LittleFS=y
''')
    if args.panic_diagnostics:
        with (out/"config"/"local.defaults").open("a") as f:
            f.write("CONFIG_ESP_SYSTEM_PANIC_PRINT_REBOOT=y\n# CONFIG_ESP_SYSTEM_PANIC_SILENT_REBOOT is not set\n")
    env=os.environ.copy()
    env["PATH"]=os.pathsep.join(map(str,[deps,toolchain,cmake.parent,env.get("PATH","")]))
    env["IDF_PATH"]=str(idf)
    env["PYTHONPATH"]=os.pathsep.join(map(str,[fw/"py",fw,env.get("PYTHONPATH","")]))
    env["IDF_COMPONENT_MANAGER"]="0"
    build=out/"build"
    cmd=[str(cmake),"-S",str(out),"-B",str(build),"-G","Ninja",
         "-DIDF_TARGET=esp32s3","-DJACCE_TARGET=tdeckmax",f"-DEXTRA_COMPONENT_DIRS={out/'src'}",
         f"-DCMAKE_MAKE_PROGRAM={ninja}",f"-DPYTHON={args.python}","-DPYTHON_DEPS_CHECKED=1",
         "-DSDKCONFIG_DEFAULTS=config/sdkconfig.defaults;config/sdkconfig.defaults.release;config/local.defaults"]
    if args.ssh_archive:
        archive=args.ssh_archive.resolve()
        expected="d9ec76cbe34db98eec3539fe2c899d26b0c837cb3eb466a56b0f109cabf658f7"
        if hashlib.sha256(archive.read_bytes()).hexdigest()!=expected:
            raise SystemExit("Unexpected libssh2 archive SHA-256")
        sshdir=out/"third_party"/"ssh"
        sshdir.mkdir()
        with tarfile.open(archive,mode="r:gz") as t:
            t.extractall(path=sshdir,filter="data")
        cmd.append(f"-DJACCE_SSH2_PROBE_DIR={sshdir/'libssh2-1.11.1'}")
    subprocess.run(cmd,env=env,check=True)
    if args.prepare_only:return
    subprocess.run([str(cmake),"--build",str(build),"-j",str(args.jobs)],env=env,check=True)
    subprocess.run([args.python, str(root/"scripts"/"check-boot-stack.py"), str(build/"jacce.elf")], env=env, check=True)
    subprocess.run(bosch + ["--check-image", str(build/"jacce.bin")], check=True)
    subprocess.run([args.python, str(root/"scripts"/"check-flash.py"), str(build),
                    "--min-free", str(args.min_free)], env=env, check=True)
    cfg=(out/"sdkconfig").read_text()
    panic="CONFIG_ESP_SYSTEM_PANIC_PRINT_REBOOT=y" if args.panic_diagnostics else "CONFIG_ESP_SYSTEM_PANIC_SILENT_REBOOT=y"
    for feature in ["CONFIG_HEAP_POISONING_LIGHT=y","CONFIG_ESP_TASK_WDT_PANIC=y",panic,"CONFIG_COMPILER_STACK_CHECK_MODE_STRONG=y","# CONFIG_SECURE_BOOT is not set","# CONFIG_SECURE_FLASH_ENC_ENABLED is not set"]:
        if feature not in cfg:raise SystemExit("Unexpected sdkconfig: "+feature)
    flash=json.loads((build/"flasher_args.json").read_text())
    opts=flash["flash_settings"]
    cmd=[args.python,"-m","esptool","--chip","esp32s3","merge-bin","--flash-mode",opts["flash_mode"],"--flash-size",opts["flash_size"],"--flash-freq",opts["flash_freq"],"-o",str(out/"jacce-0.5d-T-Deck-MAX-full.bin")]
    for address,path in flash["flash_files"].items():cmd.extend([address,str(build/path)])
    subprocess.run(cmd,env=env,check=True)
    print("Merged firmware:",out/"jacce-0.5d-T-Deck-MAX-full.bin")
if __name__=="__main__":main()
