#!/usr/bin/env python3

import argparse
import sys

import numpy as np
from PIL import Image

def ink_bbox(gray: Image.Image, thr: int = 128):
    ink = np.array(gray) < thr
    ys, xs = np.where(ink)
    if len(xs) == 0:
        sys.exit("no ink found in image")
    return int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src")
    ap.add_argument("--name", required=True, help="C symbol name, e.g. img_jacce_house")
    ap.add_argument("--out", required=True, help="output .c file")
    ap.add_argument("--width", type=int, required=True, help="target width in px (height keeps aspect)")
    ap.add_argument("--threshold", type=int, default=160,
                    help="grey level (0-255) below which a resized pixel becomes ink; higher = more ink")
    ap.add_argument("--region", help="x0,y0,x1,y1 in source pixels to search for ink (default: whole image)")
    ap.add_argument("--margin", type=int, default=0, help="source-pixel margin added around the ink bbox")
    ap.add_argument("--preview", help="optionally write a 1-bit PNG preview")
    a = ap.parse_args()

    src = Image.open(a.src).convert("L")
    ox, oy = 0, 0
    if a.region:
        x0, y0, x1, y1 = (int(v) for v in a.region.split(","))
        src = src.crop((x0, y0, x1, y1))
        ox, oy = x0, y0
    bx0, by0, bx1, by1 = ink_bbox(src)
    m = a.margin
    crop = src.crop((max(0, bx0 - m), max(0, by0 - m), min(src.width, bx1 + m), min(src.height, by1 + m)))

    w = a.width
    h = max(1, round(crop.height * w / crop.width))
    small = crop.resize((w, h), Image.LANCZOS)
    ink = np.array(small) < a.threshold

    if a.preview:
        Image.fromarray(np.where(ink, 0, 255).astype(np.uint8)).convert("1").save(a.preview)

    stride = (w + 7) // 8
    packed = np.packbits(ink.astype(np.uint8), axis=1, bitorder="big")
    assert packed.shape == (h, stride)
    data = bytes([0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0xFF]) + packed.tobytes()

    lines = []
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")

    c = f"""
#include "lvgl.h"

static const uint8_t {a.name}_map[] = {{
{chr(10).join(lines)}
}};

const lv_img_dsc_t {a.name} = {{
    .header = {{
        .cf = LV_IMG_CF_INDEXED_1BIT,
        .always_zero = 0,
        .reserved = 0,
        .w = {w},
        .h = {h},
    }},
    .data_size = sizeof({a.name}_map),
    .data = {a.name}_map,
}};
"""
    with open(a.out, "w") as f:
        f.write(c)
    print(f"{a.out}: {a.name} {w}x{h}, {len(data)} bytes")

if __name__ == "__main__":
    main()
