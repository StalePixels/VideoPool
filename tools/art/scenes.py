#!/usr/bin/env python3
"""Paints the scenes and writes data/scenes.bin and src/scenes.h. They are drawn from
nothing: the original has no bitmap of its table. Only the sizes of the cushions and the
pockets are the original's, because the rules use them (docs/map.md).

data/scenes.bin: five offsets of 4 bytes, then the table with small pockets, the table with
large ones, the frame of the menus, the palettes (512 bytes each: table, blue, amber,
paper), and the patterns of the sprites (256 bytes each: shadow, aim, 16 of the pen).
A scene has 320 columns of 256 bytes, packed: n below 128 is n + 1 bytes as they are, n
from 128 is the next byte n - 125 times.
"""
import os
import struct
import sys
from colours import *

W, H, X0, Y0 = 320, 256, 32, 32                 # the original's screen starts at X0, Y0
TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


class Scene:
    def __init__(self):
        self.px = [[0] * W for _ in range(H)]

    def box(self, x, y, w, h, c):
        for j in range(max(y, 0), min(y + h, H)):
            for i in range(max(x, 0), min(x + w, W)):
                self.px[j][i] = c(i, j) if callable(c) else c

    def disc(self, cx, cy, r, c):
        for j in range(int(cy - r) - 1, int(cy + r) + 2):
            for i in range(int(cx - r) - 1, int(cx + r) + 2):
                if 0 <= i < W and 0 <= j < H and (i + .5 - cx) ** 2 + (j + .5 - cy) ** 2 <= r * r:
                    self.px[j][i] = c(i, j) if callable(c) else c


def wood(i, j, along_x=True):
    """Planks with a grain that goes along them."""
    a, b = (i, j) if along_x else (j, i)
    g = (a // 7 + b * 5 + (a // 31) * 3) % 11
    return WOOD + (3 if g > 1 else 2 if g else 4)


def floor(s):
    """A carpet with diamonds."""
    def c(i, j):
        a, b = (i + j) % 24, (i - j) % 24
        if a == 0 or b == 0:
            return FLOOR + 3
        return FLOOR + (5 if a in (11, 12, 13) and b in (11, 12, 13) else 1 if (a < 12) == (b < 12) else 0)
    s.box(0, 0, W, H, c)


def rails(s, x, y, w, h, t):
    """A wooden frame of thickness t around the inside x, y, w, h, with light from above."""
    for k in range(t):
        l, r, u, d = x - 1 - k, x + w + k, y - 1 - k, y + h + k
        for i in range(l, r + 1):
            edge = k in (0, t - 1)
            if 0 <= i < W:
                if u >= 0:
                    s.px[u][i] = WOOD + (6 if k == t - 1 else 1) if edge else wood(i, u)
                if d < H:
                    s.px[d][i] = WOOD + (0 if k == t - 1 else 5) if edge else wood(i, d)
        for j in range(u + 1, d):
            edge = k in (0, t - 1)
            if 0 <= j < H:
                if l >= 0:
                    s.px[j][l] = WOOD + (6 if k == t - 1 else 1) if edge else wood(l, j, False)
                if r < W:
                    s.px[j][r] = WOOD + (0 if k == t - 1 else 5) if edge else wood(r, j, False)


def sight(s, x, y):
    """A diamond of brass in the wood."""
    for j in range(-2, 3):
        for i in range(-2 + abs(j), 3 - abs(j)):
            s.px[y + j][x + i] = BRASS + (3 if i + j < -1 else 2 if i + j < 1 else 1)


def hole(s, cx, cy, r):
    s.disc(cx, cy, r + 2.6, lambda i, j: BRASS + (3 if i + j < cx + cy - r else 2 if i + j < cx + cy + r / 2 else 0))
    s.disc(cx, cy, r + 1, BRASS)
    s.disc(cx, cy, r, lambda i, j: HOLE + (2 if j > cy + r * .55 else 0))


def table(large):
    s = Scene()
    floor(s)
    # lamps above the panel
    for cx in (80, 160, 240):
        s.box(cx - 1, 0, 2, 8, BRASS + 1)
        for j in range(8, 24):
            half = 6 + (j - 8) * 7 // 5
            for i in range(-half, half):
                t = (i + half) / (2 * half)
                s.px[j][cx + i] = LAMP + (3 if t < .12 else 4 if t < .3 else 3 if t < .5 else 2 if t < .8 else 1)
        s.box(cx - 28, 24, 56, 2, lambda i, j: BRASS + (3 if j == 24 else 1))
        s.box(cx - 24, 26, 48, 2, lambda i, j: LAMP + (6 if j == 26 else 5))
    # the panel: a slate in a frame
    rails(s, 29, 31, 262, 38, 3)
    s.box(29, 31, 262, 38, lambda i, j: SLATE + (0 if j == 31 or i == 29 else 1))
    # the table
    left, top, w, h = X0, Y0 + 48, 256, 136
    s.box(left - 14, top + 6, w + 34, h + 20, FLOOR + 0)       # its shadow on the floor
    rails(s, left, top, w, h, 12)

    def felt(i, j):
        dx, dy = (i - 160) / 128, (j - 148) / 68
        return FELT + (4 if dx * dx + dy * dy < .85 else 3)
    s.box(left, top, w, h, felt)
    small = not large
    # each cushion: how far it is in from the corner, and how it gets longer toward the wood
    near, mid = (15, 117) if small else (19, 114)
    for k in range(9):                                          # k rows from the wood
        for y, shade in ((top + 1 + k, (5, 4, 4, 4, 3, 3, 3, 2, 1)[k]), (top + h - 2 - k, (1, 2, 3, 3, 3, 4, 4, 5, 5)[k])):
            for a, b in ((near + k, mid), (255 - mid, 255 - near - k)):
                s.box(left + a, y, b - a + 1, 1, CUSHION + shade)
        y0 = near + k
        for x, shade in ((left + 1 + k, (5, 4, 4, 4, 3, 3, 3, 2, 1)[k]), (left + w - 2 - k, (1, 2, 3, 3, 3, 4, 4, 5, 5)[k])):
            s.box(x, top + y0, 1, h - 2 * y0, CUSHION + shade)
    s.box(left + near + 9, top + 10, mid - near - 8, 2, FELT + 2)       # the shadow of the upper ones
    s.box(left + 255 - mid, top + 10, mid - near - 8, 2, FELT + 2)
    s.box(left + 10, top + near + 9, 2, h - 2 * near - 18, FELT + 2)
    r = 8.5 if small else 10.5
    for y, m in ((top + 5, top - 1), (top + h - 5, top + h + 1)):
        hole(s, left + 5, y, r)
        hole(s, left + w - 5, y, r)
        hole(s, left + 128, m, r - .5)
    # the spots of the cue ball and of the first ball
    for x in (0x28, 0xBE):
        s.disc(left + x + .5, Y0 + 0x73 + .5, 1.5, FELT + 5)
    # a plate on the wood for the value of each pocket, two characters
    for x in (52, 178, 252):
        for y in (70, 218):
            s.box(x - 1, y - 1, 18, 10, SLATE)
            s.box(x, y, 17, 9, SLATE + 1)
    for x in (64, 192):
        sight(s, left + x, top - 7)
        sight(s, left + x, top + h + 6)
    for y in (34, 68, 102):
        sight(s, left - 7, top + y)
        sight(s, left + w + 6, top + y)
    return s


def frame():
    """The menus: a table from above, with the texts on its cloth."""
    s = Scene()
    floor(s)
    x, y, w, h = 25, 25, 270, 206
    s.box(x - 8, y - 4, w + 30, h + 30, FLOOR + 0)
    rails(s, x, y, w, h, 14)
    s.box(x, y, w, h, lambda i, j: FELT + (1 if j == y or i == x else 2 if j == y + 1 or i == x + 1 else 3))
    for cx, cy in ((x - 3, y - 3), (x + w + 3, y - 3), (x - 3, y + h + 3), (x + w + 3, y + h + 3)):
        s.disc(cx, cy, 12, lambda i, j: BRASS + (2 if i + j < cx + cy else 1))
        s.disc(cx, cy, 10.4, BRASS)
        s.disc(cx, cy, 9.4, lambda i, j: HOLE + (2 if j > cy + 6 else 0))
    for k in range(1, 6):
        sight(s, x + w * k // 6, y - 8)
        sight(s, x + w * k // 6, y + h + 7)
    for k in range(1, 4):
        sight(s, x - 8, y + h * k // 4)
        sight(s, x + w + 7, y + h * k // 4)
    return s


def pack(data):
    out, i, plain = bytearray(), 0, bytearray()

    def flush():
        while plain:
            part = plain[:128]
            del plain[:128]
            out.append(len(part) - 1)
            out.extend(part)
    while i < len(data):
        n = 1
        while n < 130 and i + n < len(data) and data[i + n] == data[i] and (i + n) % 256:
            n += 1
        if n > 2:
            flush()
            out.extend((n + 125, data[i]))
        else:
            plain.extend(data[i:i + n])
            if len(plain) >= 128 or not (i + n) % 256:
                flush()
        i += n
        if not i % 256:
            flush()                             # nothing goes on into the next column
    flush()
    return bytes(out)


def patterns():
    T, out = TRANSPARENT, []
    ball = [[(x - 7) ** 2 + (y - 7) ** 2 <= 57 for x in range(16)] for y in range(16)]
    out.append(bytes(SHADOW if ball[y][x] else T for y in range(16) for x in range(16)))
    aim = [[T] * 16 for _ in range(16)]
    for d in range(2, 7):                       # the middle is at 7, 7
        for x, y in ((7 + d, 7), (7 - d, 7), (7, 7 + d), (7, 7 - d)):
            for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if aim[y + j][x + i] == T:
                    aim[y + j][x + i] = DARK
    for d in range(2, 7):
        for x, y in ((7 + d, 7), (7 - d, 7), (7, 7 + d), (7, 7 - d)):
            aim[y][x] = AIM + (d < 5)
    aim[7][7] = AIM + 1
    out.append(bytes(c for r in aim for c in r))
    # the pen: its point is at 0, 0 and it goes down to the right
    pen = [[T] * 64 for _ in range(64)]
    for y in range(64):
        for x in range(64):
            along, across = x + y, x - y
            if along > 112:
                continue
            half = min(along / 2.6, 6.2)
            if abs(across) <= half:
                if along < 7:
                    c = DARK
                elif along < 22:
                    c = PEN + 3 if across > 1 else PEN + 2
                elif along > 104:
                    c = PEN + 1
                elif 96 < along <= 104:
                    c = PEN + 3 if across > 2 else PEN + 2
                else:
                    c = PEN + 2 if across > 3 else PEN + 1 if across > -3 else PEN
                pen[y][x] = c
    for ty in range(4):
        for tx in range(4):
            out.append(bytes(pen[ty * 16 + y][tx * 16 + x] for y in range(16) for x in range(16)))
    return b''.join(out)


def main():
    scenes = [table(False), table(True), frame()]
    names = ['table', 'blue', 'amber', 'paper']
    if '--png' in sys.argv:
        from PIL import Image
        os.makedirs(os.path.join(TOP, 'build', 'art'), exist_ok=True)
        for n, (s, p) in enumerate(((scenes[0], 'table'), (scenes[1], 'table'), (scenes[2], 'blue'), (scenes[2], 'amber'), (scenes[2], 'paper'))):
            im = Image.frombytes('P', (W, H), bytes(c for r in s.px for c in r))
            im.putpalette(rgb(palette(p)))
            im.convert('RGB').save(os.path.join(TOP, 'build', 'art', f'scene{n}.png'))
    parts = [pack(bytes(s.px[y][x] for x in range(W) for y in range(H))) for s in scenes]
    parts += [b''.join(nxp(palette(n)) for n in names), patterns()]
    at, offsets = 4 * len(parts), []
    for p in parts:
        offsets.append(at)
        at += len(p)
    data = struct.pack(f'<{len(parts)}I', *offsets) + b''.join(parts)
    assert len(data) <= 16 * 8192
    with open(os.path.join(TOP, 'data', 'scenes.bin'), 'wb') as f:
        f.write(data)
    with open(os.path.join(TOP, 'src', 'scenes.h'), 'w') as f:
        f.write(f'/* Written by tools/art/scenes.py. */\n#define SCENES_SIZE {len(data)}UL\n')
    print('data/scenes.bin', len(data), 'bytes:', [len(p) for p in parts])


if __name__ == '__main__':
    main()
