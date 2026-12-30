#!/usr/bin/env python3
"""Build signal levels and disabled icons for both monochrome strikes. Run generate-ink-fonts.py next."""
import json
from pathlib import Path

# Reserve the upper left 8 x 6 pixels for the access technology. Leave a
# clear pixel between the lettering and the bars even at full strength.
TYPE = {
    '2': ('111','001','001','111','100','111'),
    '3': ('111','001','011','001','001','111'),
    '4': ('101','101','101','111','001','001'),
    '5': ('111','100','111','001','001','111'),
    'G': ('0111','1000','1000','1011','1001','0111'),
    'E': ('1111','1000','1110','1000','1000','1111'),
}


def icon(bars=0, badge=''):
    bitmap = [['0'] * 16 for _ in range(16)]
    for i, top in enumerate((10, 7, 4, 1)):
        left = i * 4 + int(bool(badge) and i >= 2)
        for y in range(top, 15):
            for x in range(left, left + 3):
                if i < bars or (x + y) % 3 == 0:
                    bitmap[y][x] = '1'
    left = 0
    for letter in badge:
        for y, row in enumerate(TYPE[letter]):
            bitmap[y][left:left+len(row)] = row
        left += len(row) + 1
    return [''.join(row) for row in bitmap]


def wifi_icon(full, bars):
    # The 16 px wireless LAN glyph uses a dot and three concentric arcs.
    # Stipple the unused parts symmetrically for the single-bit display.
    dots = ((), (6,), (3, 5), (2,), (0,),   # outer arc
            (6,), (4,), (2,), (),            # middle arc
            (7,), (5,), (), (),              # inner arc
            (7,), (), ())                    # centre
    rows = []
    for y, row in enumerate(full):
        level = 4 - max(0, y-1)//4
        rows.append(''.join(bit if level <= bars or min(x, 15-x) in dots[y]
                            else '0' for x, bit in enumerate(row)))
    return rows


def main():
    path = Path(__file__).resolve().parents[1] / 'src/ui/assets/pixel-ink.json'
    data = json.loads(path.read_text(encoding='utf-8'))
    strike = data['status_icons']
    assert strike['e120'] == icon(4)
    for n in (1, 2, 3):
        strike[f'e13{n}'] = icon(n)
    strike['e134'] = icon()
    strike['e135'] = ['0'*16]*16  # blink phase with the same advance as all other states
    for n in range(4):
        strike[f'{0xe136+n:04x}'] = wifi_icon(strike['e122'], n)
    # U+E169 belongs to the card activity indicator.
    for base, text in ((0xe150, 'G'), (0xe155, '2G'), (0xe15a, '3G'),
                       (0xe15f, '4G'), (0xe164, '5G'), (0xe16a, 'E')):
        for n in range(5):
            strike[f'{base+n:04x}'] = icon(n, text)
    # The SD outline is two pixels wide. Keep one pixel per row on each
    # edge so the idle stipple doesn't break the sides of the card.
    strike['e169'] = [''.join(bit if (x+y)%2==0 else '0' for x,bit in enumerate(row))
                       for y,row in enumerate(strike['e12a'])]
    # Use existing grey states where available. Thin 16 px outlines need
    # a checkerboard, while larger controls can use the LTE dot spacing.
    for group in (strike, data['radio_icons']):
        small = group is strike
        greys = {0xe120: 'e134', 0xe122: 'e136', 0xe12a: 'e169'} if small else {}
        for cp in range(0xe120, 0xe12e, 2):
            base = group[greys.get(cp, f'{cp:04x}')]
            rows = []
            for y, row in enumerate(base):
                line = []
                for x, bit in enumerate(row):
                    distance = abs(x-y)
                    if distance <= (2 if small else 4):
                        bit = '1' if distance <= (1 if small else 2) else '0'
                    elif cp not in greys and (x+y) % (2 if small else 3):
                        bit = '0'
                    line.append(bit)
                rows.append(''.join(line))
            group[f'{cp+1:04x}'] = rows
    data['status_icons'] = dict(sorted(strike.items()))
    path.write_bytes((json.dumps(data, indent=2)+'\n').encode())


if __name__ == '__main__':
    main()
