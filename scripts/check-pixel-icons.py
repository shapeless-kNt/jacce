#!/usr/bin/env python3

import argparse
import hashlib
import json
from pathlib import Path
import re

def check(ok, text):
    if not ok:
        raise ValueError(text)

def between(text, start, end):
    return text.split(start, 1)[1].split(end, 1)[0]

def verify(project):
    assets = project / "src/ui/assets"
    data = json.loads((assets / "pixel-ink.json").read_text(encoding="utf-8"))
    c = (assets / "font_ink.c").read_text(encoding="utf-8")
    blob = between(c, "static const uint8_t ink_bitmap_pool[] = {", "};")
    pool = bytes.fromhex("".join(re.findall(r"0x([0-9a-f]{2})", blob)))
    check(len(pool) < 1 << 20, "Il blocco di bitmap eccede i limiti di LVGL")

    check(hashlib.sha256(pool[:87373]).hexdigest() ==
          "7f0f2ad49ffd0524344a316413bb7ab3df096de4e9560c42c51463e4fcaaa4a3",
          "Unexpected text or controls bitmap")
    common = list(range(0xe120, 0xe12e))
    tables = {
        "icons": (48, 48, list(range(0xe100, 0xe121))),
        "status_icons": (16, 17, common + list(range(0xe131, 0xe13a)) + list(range(0xe150, 0xe169))),
        "radio_icons": (32, 32, common + list(range(0xe140, 0xe147))),
    }
    check(set(data) == set(tables), "Gruppi di icone errati")
    # Each step inks a single additional part from the centre out, without
    # moving existing pixels or displacing the neighbouring status icons.
    wifi = [data["status_icons"][key] for key in ("e136","e137","e138","e139","e122")]
    for i, (start, end) in enumerate(((13,15), (9,12), (5,9), (1,5))):
        for y, row in enumerate(wifi[i+1]):
            expected = wifi[-1][y] if start <= y < end else wifi[i][y]
            check(row == expected, f"Wi-Fi level {i+1}, row {y}")
        check(wifi[i] != wifi[i+1], "Missing Wi-Fi signal step")
    total = 0
    pixels = 0
    for name, (size, advance, expected) in tables.items():
        check(set(data[name]) == {f"{cp:04x}" for cp in expected}, name)
        glyphs = between(c, f" {name}_glyphs[] = {{", ";")
        desc = re.findall(r"\.bitmap_index=(\d+),\.adv_w=(\d+),\.box_w=(\d+),"
                          r"\.box_h=(\d+),\.ofs_x=(-?\d+),\.ofs_y=(-?\d+)", glyphs)
        check(glyphs.startswith("{0},") and len(desc) == len(expected), name)
        maps = between(c, f" {name}_maps[] = {{", ";")
        ranges = re.findall(r"\.range_start=(\d+),\.range_length=(\d+),"
                            r"\.glyph_id_start=(\d+),\.type=LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY", maps)
        cmap = {}
        for triple in ranges:
            start, length, gid = map(int, triple)
            for i in range(length):
                cmap[start + i] = gid + i
        check(cmap == {cp: i+1 for i, cp in enumerate(expected)}, name)
        dsc = between(c, f" {name}_dsc = {{", ";")
        check(f".cmap_num={len(ranges)},.bpp=1,.bitmap_format=0," in dsc and
              f".glyph_bitmap=ink_bitmap_pool,.glyph_dsc={name}_glyphs,.cmaps={name}_maps," in dsc, name)
        font = between(c, f" jacce_ink_{name} = {{", ";")
        check(f".line_height={size},.base_line=0," in font and f".dsc=&{name}_dsc," in font, name)
        bitmaps = set()
        for cp, gid in cmap.items():
            ident = f"{name} U+{cp:04X}"
            offset, adv, w, h, x, y = map(int, desc[gid-1])
            top = size - y - h
            spacer = name == "status_icons" and cp == 0xe135
            check(adv == 16*advance, ident)
            check(w == h == x == y == 0 if spacer else
                  0 <= top < top+h <= size and 0 <= x < x+w <= size, ident)
            check(offset + (w*h+7)//8 <= len(pool), ident)

            bitmap = [["0"] * size for _ in range(size)]
            for j in range(w*h):
                row, col = divmod(j, w)
                if pool[offset + j//8] & (0x80 >> (j%8)):
                    bitmap[top + row][x + col] = "1"
            rows = ["".join(row) for row in bitmap]
            check(rows == data[name][f"{cp:04x}"], f"Pixel diversi in {ident}")
            check(set("".join(rows)) == ({"0"} if spacer else {"0", "1"}), f"Glifo vuoto in {ident}")
            check(tuple(rows) not in bitmaps, f"Glifo duplicato in {ident}")
            bitmaps.add(tuple(rows))
            total += 1
            pixels += size*size
        print(f"{name:<14} {len(cmap)} glifi da {size}×{size} px, avanzamento {advance} px.")
    print(f"Confronto riuscito per {total} glifi e {pixels} pixel.")
    print(f"Blocco bitmap condiviso da {len(pool)} byte.")
    print("La misura riguarda esclusivamente il blocco bitmap, esclusi i descrittori.")
    print("SHA-256 di font_ink.c")
    print(hashlib.sha256((assets / "font_ink.c").read_bytes()).hexdigest())

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("project", type=Path, nargs="?", default=Path(__file__).resolve().parents[1])
    verify(parser.parse_args().project)
