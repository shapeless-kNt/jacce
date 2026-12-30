#!/usr/bin/env python3
"""Generate the Bosch asset, or check its exact contents in a linked app."""
import argparse
import hashlib
from pathlib import Path
import re
import zlib

from deflate_assets import pack

SOURCE_HASH = 'd72c44cef2fade4050a5b12a8649f6e38ab9008253ed5ad90f25066b099cee29'
ROOT = Path(__file__).resolve().parents[1]


def header(raw, packed):
    lines = [','.join(map(str, packed[i:i+24])) for i in range(0, len(packed), 24)]
    return (f'static constexpr size_t bhiRawSize={len(raw)};\n'
            'static const uint8_t bhiPacked[]={\n' + ',\n'.join(lines) + '\n};\n')


def valid(data, raw):
    stream = zlib.decompressobj()
    try:
        decoded = stream.decompress(data, len(raw)+1)
    except zlib.error:
        return False
    return stream.eof and not stream.unused_data and decoded == raw


def existing(path, raw):
    if not path.exists():
        return None
    try:
        text = path.read_text(encoding='ascii')
        body = text.split('[]={', 1)[1].split('}', 1)[0]
        data = bytes(map(int, body.split(',')))
    except (ValueError, IndexError, OverflowError):
        return None
    # Reject stale size metadata, appended code and trailing compressed bytes.
    return data if text == header(raw, data) and valid(data, raw) else None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=ROOT)
    parser.add_argument('--check-image', type=Path)
    args = parser.parse_args()
    src = args.root/'src/boards/tdeckmax/hal/bosch/BHI260AP.fw.h'
    dst = src.with_name('BHI260AP.packed.h')
    original = src.read_bytes()
    if hashlib.sha256(original).hexdigest() != SOURCE_HASH:
        raise SystemExit('Unexpected Bosch dependency')
    raw = bytes(int(v,16) for v in re.findall(rb'0x([0-9a-fA-F]{2})\b', original))
    old = existing(dst, raw)
    if args.check_image:
        image = args.check_image.read_bytes()
        if not old or image.count(old) != 1 or raw in image:
            raise SystemExit('Expected exactly one verified packed Bosch image and no raw duplicate')
        packed = old
    else:
        packed = pack(raw)
        if not valid(packed, raw):
            raise SystemExit('Invalid Bosch DEFLATE stream')
        if old and len(old) <= len(packed):
            packed = old
        else:
            dst.write_text(header(raw, packed), encoding='ascii')
    print(f'Bosch firmware: {len(raw)} -> {len(packed)} bytes; SHA256 {hashlib.sha256(raw).hexdigest()}')


if __name__ == '__main__':
    main()
