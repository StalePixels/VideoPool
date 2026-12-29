#!/usr/bin/env python3
"""Decodes every item of map.json from the player's file and writes them to build/map/out.
Stops when an item is outside the file or on another one, when a pointer leads to no item,
or when a list does not end at the end of its item. Then it names what is in no item.

usage: tools/map/check.py   (the file is original/Video Pool.tzx)
"""
import json
import os
import struct
import sys
import zlib

TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(TOP, 'build', 'map', 'out')


def bad(text):
    sys.exit('map: ' + text)


def png(path, w, h, bit):
    rows = b''.join(b'\0' + bytes(255 * bit(x, y) for x in range(w)) for y in range(h))
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 0, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


def main():
    with open(os.path.join(TOP, 'original', 'Video Pool.tzx'), 'rb') as f:
        data = f.read()
    with open(os.path.join(TOP, 'tools', 'map', 'map.json')) as f:
        items = json.load(f)
    os.makedirs(OUT, exist_ok=True)
    owner, by_address, texts, counts = [None] * len(data), {}, [], {}
    for it in items:
        for p in it['pieces']:
            o, n = p['offset'], p['length']
            if n <= 0 or o + n > len(data):
                bad(f"{it['id']} is outside the file")
            for k in range(o, o + n):
                if owner[k]:
                    bad(f"{it['id']} and {owner[k]} share offset {k}")
                owner[k] = it['id']
        if 'address' in it:
            a = by_address.setdefault(int(it['address'], 16), it)
            if a is not it:
                bad(f"two items at {it['address']}")
            if it['pieces'][0]['offset'] - 545 + 0x8000 != int(it['address'], 16):
                bad(f"{it['id']}: the address and the offset do not agree")
    total = 0
    for k in range(544, 25546):
        total ^= data[k]
    if total:
        bad('the checksum of the long block is wrong')

    def target(a, group, who):
        if a not in by_address or (group and by_address[a]['kind'] not in group):
            bad(f'{who} leads to {a:04X}, which is not the start of an item of kind {group}')

    for it in items:
        o, n = it['pieces'][0]['offset'], it['pieces'][0]['length']
        d, kind, id = data[o:o + n], it['kind'], it['id']
        counts[kind] = counts.get(kind, 0) + 1
        name = os.path.join(OUT, id.replace('/', '-'))
        words = [d[k] | d[k + 1] << 8 for k in range(0, n - 1, 2)]
        if kind == 'text':
            if d[3] != n - 4 or d[0] > 23 or d[1] > 31:
                bad(f'{id} is not a text')
            texts.append(f'{id}: row {d[0]} column {d[1]} attribute {d[2]:02X}: {d[4:].decode("latin1")}')
        elif kind == 'pointers':
            kinds = {'text': ['text'], 'path': ['path'], 'rack-table': ['pointers'], 'code': None}[it['to']]
            if it['to'] == 'text' and words.pop():
                bad(f'{id} does not end with 0')
            for w in words:
                if kinds:
                    target(w, kinds, id)
        elif kind == 'tasks':
            if n % 3 != 1 or d[-1] != 255:
                bad(f'{id} does not end with FF')
        elif kind == 'path':
            k = 0
            while d[k]:
                if d[k] > 3:
                    bad(f'{id}: command {d[k]}')
                k += {1: 3, 2: 4, 3: 2}[d[k]]
                if k >= n:
                    bad(f'{id} does not end')
            if k != n - 1:
                bad(f'{id} ends before its item')
        elif kind in ('lines', 'parts'):
            if n % 3 != 1 or d[-1] != 255:
                bad(f'{id} does not end with FF')
        elif kind == 'runs':
            k = 0
            rows = []
            for _ in range(it['lines']):
                row = []
                while len(row) < 120:
                    row += [d[k] >> 7] * (d[k] & 127)
                    k += 1
                if len(row) != 120:
                    bad(f'{id}: a line has {len(row) * 2} pixels')
                rows.append(row)
            if k != n:
                bad(f'{id} ends at {k} of {n}')
            png(name + '.png', 240, len(rows) * 2, lambda x, y: rows[y // 2][x // 2])
        elif kind == 'pen':
            x, y, down, k, dots = 0x10, 0x80, 0, 0, set()
            way = lambda v: v - 4 if v & 2 else v
            while d[k]:
                v = d[k]
                k += 1
                if v == 3:
                    dots.add(((x + d[k]) & 255, (y + d[k + 1]) & 255))
                    k += 2
                elif v < 16:
                    down = v == 2
                else:
                    for _ in range(v & 15):
                        if down:
                            dots.add((x, y - 1))
                        x, y = (x + way(v >> 4 & 3)) & 255, (y + way(v >> 6)) & 255
            if k != n - 1:
                bad(f'{id} ends at {k} of {n}')
            png(name + '.png', 256, 192, lambda x, y: (x, y) in dots)
        elif kind in ('bitmap', 'font'):
            w, h = it['width_bytes'], it['height'] * it.get('count', 1)
            if w * h != n:
                bad(f'{id}: {w} x {h} is not {n} bytes')
            png(name + '.png', w * 8, h, lambda x, y: d[y * w + x // 8] >> (7 - x % 8) & 1)
        elif kind == 'entry':
            texts.append(f'{id}: {d[0] | d[1] << 8} {d[2:9].decode("latin1")} at {d[11]}, {d[12]}')
    with open(os.path.join(OUT, 'texts.txt'), 'w') as f:
        f.write('\n'.join(texts) + '\n')
    print(', '.join(f'{n} {k}' for k, n in sorted(counts.items())))
    k = 0
    while k < len(data):
        if owner[k]:
            k += 1
            continue
        e = k
        while e < len(data) and not owner[e]:
            e += 1
        print(f'in no item: {k}:{e - k}')
        k = e


if __name__ == '__main__':
    main()
