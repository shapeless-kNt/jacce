#!/usr/bin/env python3
from pathlib import Path
import hashlib

release = Path(__file__).resolve().parents[1] / 'release'
prefix = 'jacce-0.5a-T-Deck-Pro-'
full = (release / (prefix + 'full.bin')).read_bytes()
app = (release / (prefix + 'app.bin')).read_bytes()

def check(condition, message):
    if not condition:
        raise SystemExit(message)

def verify(image):
    check(image[0] == 0xe9 and image[12:14] == b'\x09\x00', 'Expected ESP32-S3')
    pos = 24
    checksum = 0xef
    for _ in range(image[1]):
        size = int.from_bytes(image[pos+4:pos+8], 'little')
        pos += 8
        check(pos + size <= len(image), 'Truncated segment')
        for octet in image[pos:pos+size]:
            checksum ^= octet
        pos += size
    pos = (pos // 16 + 1) * 16
    check(image[pos - 1] == checksum, 'Image checksum mismatch')
    check(image[23] == 1 and image[pos:pos+32] == hashlib.sha256(image[:pos]).digest(), 'Image digest mismatch')
    return pos + 32

check(verify(app) == len(app) <= 0x400000, 'Unexpected application size')
check(verify(full) <= 0x8000, 'Bootloader exceeds allocated space')
check(full[0x10000:] == app, 'Wrong application at offset 0x10000')
check(full[0x8000:0x8002] == b'\xaa\x50', 'Missing partition table')
check(app[48:80].split(b'\0')[0] == b'0.5a-e2', 'Invalid release')
check(app[80:112].split(b'\0')[0] == b'jacce', 'Invalid project')
check(b'jacceOS 0.5a-e2' in app, 'Wrong OS identification')
check(b'T-Deck Pro' in app and b'JACCE-CONFIG/1 READY' in app, 'Wrong hardware or USB protocol')
print('jacceOS 0.5a-e2 · ESP32-S3 · T-Deck Pro · %d bytes' % len(app))
