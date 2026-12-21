#!/usr/bin/env python3
"""Build the 16 px monochrome cellular strike. Run generate-ink-fonts.py next."""
import json
from pathlib import Path

# Six-pixel capitals. Leave a one-pixel clear gutter around the badge so that
# it remains readable over black and dithered bars, including inverted mode.
TYPE = {
    '2': ('111','001','001','111','100','111'),
    '3': ('111','001','011','001','001','111'),
    '4': ('101','101','101','111','001','001'),
    '5': ('111','100','111','001','001','111'),
    'G': ('0111','1000','1000','1011','1001','0111'),
}


def icon(bars=0, badge='', off=False):
    bitmap = [['0'] * 16 for _ in range(16)]
    for i, top in enumerate((10, 7, 4, 1)):
        for y in range(top, 15):
            for x in range(i * 4, i * 4 + 3):
                if i < bars or (x + y) % 3 == 0:
                    bitmap[y][x] = '1'
    if off:
        for y in range(16):
            for x in range(16):
                if abs(x - y) <= 2:
                    bitmap[y][x] = '1' if abs(x - y) < 2 else '0'
    if badge:
        left = 8 if len(badge) == 2 else 12
        for y in range(9, 16):
            bitmap[y][left-1:] = ['0'] * (17-left)
        for letter in badge:
            for y, row in enumerate(TYPE[letter], 10):
                bitmap[y][left:left+len(row)] = row
            left += len(row) + 1
    return [''.join(row) for row in bitmap]


def main():
    path = Path(__file__).resolve().parents[1] / 'src/ui/assets/pixel-ink.json'
    data = json.loads(path.read_text(encoding='utf-8'))
    strike = data['status_icons']
    assert strike['e120'] == icon(4)
    strike['e121'] = icon(off=True)
    for n in (1, 2, 3):
        strike[f'e13{n}'] = icon(n)
    strike['e134'] = icon()
    strike['e135'] = ['0'*16]*16  # blink phase with the same advance as all other states
    for i, text in enumerate(('G', '2G', '3G', '4G', '5G')):
        for n in range(5):
            strike[f'{0xe150+i*5+n:04x}'] = icon(n, text)
    path.write_bytes((json.dumps(data, indent=2)+'\n').encode())


if __name__ == '__main__':
    main()
