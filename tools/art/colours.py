"""The colours of the game. A colour is (red, green, blue), 0 to 7 each.

Layer 2: 0 to 63 are the inks, 8 rows of a letter for each. 64 up is the scene.
Sprites: 0 to 63."""

TRANSPARENT = 227


def ramp(a, b, n):
    return [tuple(round(p + (q - p) * i / (n - 1)) for p, q in zip(a, b)) for i in range(n)]


INKS = [                                        # from the top row of a letter to the bottom
    [(7, 7, 7)] * 3 + [(6, 6, 7)] * 2 + [(5, 5, 7)] * 3,        # 0 white
    [(7, 7, 4)] * 2 + [(7, 6, 2)] * 3 + [(7, 5, 0)] * 3,        # 1 gold
    [(7, 5, 3)] * 2 + [(7, 3, 2)] * 3 + [(7, 2, 1)] * 3,        # 2 red
    [(5, 7, 7)] * 2 + [(3, 6, 7)] * 3 + [(2, 5, 7)] * 3,        # 3 blue
    [(0, 0, 0)] * 4 + [(1, 0, 0)] * 4,                          # 4 dark
    [(1, 6, 1), (2, 6, 1), (4, 7, 1), (6, 7, 0), (7, 6, 0), (7, 4, 0), (7, 2, 0), (7, 0, 0)],  # 5 the power
    [(7, 4, 7)] * 2 + [(7, 2, 7)] * 3 + [(6, 1, 6)] * 3,        # 6 magenta
    [(0, 0, 0), (1, 1, 1), (2, 2, 2), (3, 3, 3), (4, 4, 4), (5, 5, 5), (6, 6, 6), (7, 7, 7)],  # 7 greys
]

# The scenes: a name for each index, from 64
WOOD, FELT, CUSHION, HOLE, BRASS, SLATE, FLOOR, LAMP, FLAG = 64, 72, 78, 84, 88, 92, 96, 104, 112
FELTS = {
    'table': [(0, 2, 1), (0, 3, 1), (0, 4, 1), (0, 5, 2), (1, 5, 2), (3, 6, 3)],
    'blue': [(0, 0, 1), (0, 0, 2), (0, 0, 3), (0, 1, 4), (0, 1, 5), (1, 2, 6)],
    'amber': [(3, 1, 0), (4, 2, 0), (5, 3, 0), (7, 5, 1), (7, 5, 1), (7, 6, 2)],
    'paper': [(3, 3, 2), (4, 4, 3), (5, 5, 4), (7, 7, 5), (7, 7, 6), (7, 7, 7)],
}


def palette(felt):
    p = {i * 8 + k: c for i, ink in enumerate(INKS) for k, c in enumerate(ink)}
    p.update(enumerate([(1, 0, 0), (2, 1, 0), (3, 1, 0), (4, 2, 0), (4, 2, 1), (5, 3, 1), (6, 4, 2), (7, 5, 3)], WOOD))
    p.update(enumerate(FELTS[felt], FELT))
    p.update(enumerate(ramp((0, 1, 0), (0, 4, 2), 6), CUSHION))
    p.update(enumerate([(0, 0, 0), (1, 0, 0), (1, 1, 1), (2, 1, 1)], HOLE))
    p.update(enumerate([(3, 2, 0), (5, 4, 0), (7, 6, 1), (7, 7, 5)], BRASS))
    p.update(enumerate([(0, 0, 0), (0, 0, 1), (1, 1, 2), (2, 2, 3)], SLATE))
    p.update(enumerate([(1, 0, 1), (2, 0, 1), (2, 0, 2), (3, 1, 1), (3, 1, 2), (4, 1, 1), (4, 2, 1), (5, 2, 2)], FLOOR))
    p.update(enumerate([(0, 1, 0), (0, 2, 1), (0, 3, 1), (1, 4, 2), (3, 6, 3), (7, 7, 3), (7, 7, 5), (7, 7, 7)], LAMP))
    flags = [((7, 6, 0), (5, 4, 0)), ((7, 3, 7), (4, 0, 4)), ((3, 7, 2), (0, 4, 0))]
    for n, (a, b) in enumerate(flags):          # 4 for each flag, from light to dark
        p.update(enumerate(ramp(a, b, 4), FLAG + 4 * n))
    return p


# The sprites: 8 for each ball, from dark to light. 0 to 7 is the cue ball.
BALLS = [
    [(2, 2, 3), (3, 3, 4), (4, 4, 5), (5, 5, 6), (6, 6, 6), (7, 7, 6), (7, 7, 7), (7, 7, 7)],
    [(3, 2, 0), (4, 3, 0), (5, 4, 0), (6, 5, 0), (7, 6, 0), (7, 7, 1), (7, 7, 4), (7, 7, 7)],
    [(0, 0, 2), (0, 0, 3), (0, 1, 4), (0, 1, 6), (1, 2, 7), (2, 4, 7), (4, 6, 7), (7, 7, 7)],
    [(2, 0, 0), (3, 0, 0), (4, 0, 0), (6, 0, 0), (7, 1, 0), (7, 2, 1), (7, 5, 4), (7, 7, 7)],
    [(1, 0, 2), (2, 0, 3), (3, 0, 4), (4, 1, 5), (5, 1, 6), (6, 3, 7), (7, 5, 7), (7, 7, 7)],
    [(3, 1, 0), (4, 1, 0), (5, 2, 0), (7, 3, 0), (7, 4, 0), (7, 5, 1), (7, 6, 4), (7, 7, 7)],
    [(0, 1, 0), (0, 2, 0), (0, 3, 0), (0, 4, 1), (0, 5, 1), (2, 6, 2), (5, 7, 4), (7, 7, 7)],
]
SHADOW, DARK, AIM, PEN = 56, 57, 58, 60         # AIM and PEN: from dark to light


def sprite_palette():
    p = {8 * n + k: c for n, b in enumerate(BALLS) for k, c in enumerate(b)}
    p.update({SHADOW: (0, 2, 1), DARK: (0, 0, 1), AIM: (7, 4, 0), AIM + 1: (7, 7, 4),
              PEN: (1, 0, 0), PEN + 1: (5, 1, 0), PEN + 2: (7, 4, 0), PEN + 3: (7, 7, 3)})
    return p


def nxp(p, first=0, count=256):
    out = b''
    for i in range(first, first + count):
        r, g, b = p.get(i, (0, 0, 0))
        out += bytes([r << 5 | g << 2 | b >> 1, b & 1])
    return out


def rgb(p):
    v = [0, 36, 73, 109, 146, 182, 219, 255]
    return [v[c] for i in range(256) for c in p.get(i, (7, 0, 7) if i == TRANSPARENT else (0, 0, 0))]
