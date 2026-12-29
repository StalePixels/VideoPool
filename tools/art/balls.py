#!/usr/bin/env python3
"""Paints art/balls/*.png over the balls of the player's file, and writes the palette of
the sprites. The number of each ball keeps the original's pixels, on a white disc."""
import os
from PIL import Image
from colours import *

TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FIRST, PLACE = 0x8000, 545                      # the game's block, and its place in the file


def main():
    with open(os.path.join(TOP, 'original', 'Video Pool.tzx'), 'rb') as f:
        block = f.read()[PLACE:]
    os.makedirs(os.path.join(TOP, 'art', 'balls'), exist_ok=True)
    os.makedirs(os.path.join(TOP, 'gfx', 'palettes'), exist_ok=True)
    pal = sprite_palette()
    with open(os.path.join(TOP, 'gfx', 'palettes', 'balls.nxp'), 'wb') as f:
        f.write(nxp(pal, 0, 64))
    white = 8 * 0
    for n in range(7):
        rows = [int.from_bytes(block[0xD000 - FIRST + 48 * n + 3 * y:][:3], 'big') for y in range(16)]
        bit = lambda x, y: rows[y] >> (23 - x) & 1
        body = [[False] * 24 for _ in range(16)]
        for y in range(16):                     # the outline: from the first bit to the last
            on = [x for x in range(24) if bit(x, y)]
            if on:
                for x in range(on[0], on[-1] + 1):
                    body[y][x] = True
        px = []
        for y in range(16):
            for x in range(24):
                if not body[y][x]:
                    px.append(TRANSPARENT)
                    continue
                if n and not bit(x, y):
                    px.append(DARK)
                    continue
                dx, dy = x - 7, y - 7
                d, far = dx * dx + dy * dy, (dx + 3) ** 2 + (dy + 3) ** 2
                if n and d <= 24:               # the disc of the number
                    px.append(white + (6 if far < 40 else 5))
                    continue
                shade = next((v for most, v in ((3, 7), (14, 6), (34, 5), (62, 4), (92, 3), (120, 2)) if far <= most), 1)
                if n and shade == 6:
                    shade = 5
                px.append(8 * n + shade)
        im = Image.frombytes('P', (24, 16), bytes(px))
        im.putpalette(rgb(pal))
        im.save(os.path.join(TOP, 'art', 'balls', f'ball{n}.png'))


if __name__ == '__main__':
    main()
