#!/usr/bin/env python3
"""Account for the actual app image and verify both MAX slots offline."""
import argparse
import hashlib
import re
import runpy
import struct
from pathlib import Path

from elftools.elf.elffile import ELFFile


def require(condition, reason):
    if not condition:
        raise SystemExit(reason)


def slots(table, updater):
    require(hashlib.sha256(table).hexdigest() == updater["TABLE_SHA"],
            "Partition table differs from the layout accepted by the MAX updater")
    for pos in range(0, len(table), 32):
        magic, kind, subtype, offset, size, name, _ = struct.unpack_from("<HBBII16sI", table, pos)
        if magic != 0x50AA:
            break
        if kind == 0 and subtype in (0x10, 0x11):
            yield name.rstrip(b"\0").decode(), offset, size


def account(elf, size, link_map):
    # The IDF dummy, noload and zero-init sections are not image payload.
    groups = {
        "IROM code + literals": [".flash.text"],
        "DROM const + metadata": [".flash.rodata", ".flash.appdesc", ".flash.tdata"],
        "DROM unwind": [".eh_frame"],
        "IRAM": [".iram0.vectors", ".iram0.text"],
        "DRAM": [".dram0.data"],
        "RTC": [".rtc.text", ".rtc.force_fast", ".rtc.force_slow", ".rtc.data"],
    }
    sizes = {s.name: s["sh_size"] for s in elf.iter_sections()}
    fills = {}
    section = None
    with link_map.open(encoding="utf-8", errors="replace") as stream:
        for line in stream:
            if line.startswith("."):
                section = line.split()[0]
            elif line.startswith(" *fill*"):
                fields = line.split()
                fills[section] = fills.get(section, 0) + int(fields[2], 0)
    remaining = size
    for group, names in groups.items():
        payload = sum(sizes.get(name, 0) for name in names)
        padding = sum(fills.get(name, 0) for name in names)
        require(padding <= payload, f"Unexpected link map for {group}")
        remaining -= payload
        print(f"{group:24s} {payload:8d}  (includes {padding:5d} linker fill)")
    require(remaining >= 0, "ELF sections exceed app image")
    print(f"{'Other incl. image format':24s} {remaining:8d}")
    print(f"{'Total app bytes':24s} {size:8d}")
    for name in (".dram0.bss", ".ext_ram.bss"):
        print(f"{name:24s} {sizes[name]:8d}  (RAM only)")


def voice_layout(elf):
    # Both original Codec2 pointers must address one external table, never
    # internal heap or stack memory. The coefficient test runs on the host.
    symbols = elf.get_section_by_name(".symtab")
    matches = symbols.get_symbol_by_name("newamp1vq_cb")
    require(matches and len(matches) == 1, "Expected a single newamp1vq_cb")
    cb = matches[0]
    section = elf.get_section(cb["st_shndx"])
    pos = cb["st_value"] - section["sh_addr"]
    a, b = [struct.unpack_from("<4I", section.data(), pos + i * 16) for i in range(2)]
    bss = elf.get_section_by_name(".ext_ram.bss")
    start = bss["sh_addr"]
    stride = 512 * 20 * 4
    require(a[:3] == b[:3] == (20, 9, 512) and b[3] == a[3] + stride and
            start <= a[3] and b[3] + stride <= start + bss["sh_size"],
            "Unexpected Codec2 layout or storage outside external BSS")
    print("Codec2 contiguous tables in external BSS OK")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="ESP-IDF build folder")
    parser.add_argument("--min-free", type=int, default=0, help="Minimum headroom in each slot")
    parser.add_argument("--baseline", type=Path, help="Reference app-only BIN")
    args = parser.parse_args()
    updater = runpy.run_path(str(Path(__file__).with_name("update-app.py")))
    folder = args.build
    table = (folder / "partition_table/partition-table.bin").read_bytes()
    layout = list(slots(table, updater))
    require(len(layout) == 2, "Two OTA slots required")
    image = (folder / "jacce.bin").read_bytes()
    require(updater["image"](image, exact=True) == updater["TARGET"], "Unexpected app version")
    with (folder / "jacce.elf").open("rb") as stream:
        require(image[176:208] == hashlib.sha256(stream.read()).digest(), "BIN and ELF do not match")
        stream.seek(0)
        elf = ELFFile(stream)
        account(elf, len(image), folder / "jacce.map")
        if re.search(r"^JACCE_COMPACT_APP:BOOL=ON$", (folder / "CMakeCache.txt").read_text(), re.M):
            voice_layout(elf)
    print("SHA256", hashlib.sha256(image).hexdigest())
    if args.baseline:
        baseline = args.baseline.read_bytes()
        updater["image"](baseline, exact=True)
        print(f"Recovered {len(baseline) - len(image):+d} bytes vs {args.baseline.name}")
    for name, offset, size in layout:
        free = size - len(image)
        print(f"{name} @ {offset:#x}: {free} / {size} bytes free ({free / size:.2%})")
        require(free >= max(0, args.min_free), f"Insufficient space in {name}")


if __name__ == "__main__":
    main()
