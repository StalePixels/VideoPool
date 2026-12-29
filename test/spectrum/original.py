"""The original in a 48K Spectrum. VP_ROM is the 48K ROM, VP_ORIGINAL the player's file."""
import ctypes as C, os, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BUILD = HERE.parent.parent / 'build' / 'test'
KEYS = {}
for row, names in enumerate(['^ZXCV', 'ASDFG', 'QWERT', '12345', '09876', 'POIUY', '#LKJH', ' $MNB']):
    for bit, k in enumerate(names):             # ^ CAPS SHIFT, # ENTER, $ SYMBOL SHIFT
        KEYS[k] = (row, 1 << bit)
FRAME_T = 69888


def need(name):
    if not os.environ.get(name):
        sys.exit(f'{name} is not set: see test/README.md')
    return Path(os.environ[name])


class Registers(C.Structure):
    _fields_ = [(n, C.c_ubyte) for n in 'a f b c d e h l a2 f2 b2 c2 d2 e2 h2 l2'.split()] + \
               [(n, C.c_uint16) for n in ('ix', 'iy', 'sp', 'pc')]


class Original:
    def __init__(self, contended=True):
        BUILD.mkdir(parents=True, exist_ok=True)
        lib = BUILD / 'rig.so'
        src = [HERE / 'z80.c', HERE / 'rig.c']
        if not lib.exists() or lib.stat().st_mtime < max(p.stat().st_mtime for p in src):
            subprocess.run(['cc', '-O2', '-w', '-shared', '-fPIC', '-o', lib, *src], check=True)
        r = self.r = C.CDLL(str(lib))
        r.rig_mem.restype = C.POINTER(C.c_ubyte * 65536)
        r.rig_state.restype = C.POINTER(Registers)
        r.rig_time.restype = C.c_longlong
        r.rig_run.argtypes = [C.c_int, C.c_longlong]
        self.rom = need('VP_ROM').read_bytes()
        self.block = need('VP_ORIGINAL').read_bytes()[545:25545]
        r.rig_reset(self.rom)
        C.c_int.in_dll(r, 'z80_contended').value = contended
        self.m = r.rig_mem().contents
        self.keys = (C.c_ubyte * 8).in_dll(r, 'rig_keys')
        r.rig_run(-1, FRAME_T * 120)            # the ROM, to its copyright message
        self.m[0x8000:0x8000 + 25000] = list(self.block)

    def start(self):
        self.r.rig_go(0x8000, 0xD000)

    def press(self, names=''):
        for n in range(8):
            self.keys[n] = 0
        for k in names:
            row, bit = KEYS[k]
            self.keys[row] |= bit

    def run(self, frames, stop=-1):
        return self.r.rig_run(stop, int(frames * FRAME_T))

    def tap(self, k, down=5, up=5):
        self.press(k); self.run(down); self.press(); self.run(up)

    def go_with_wait(self, pc):
        """Goes to a routine that waits for interrupts, as the original calls it."""
        z = self.r.rig_state().contents
        z.h, z.l = pc >> 8, pc & 255
        self.m[0xCFF0], self.m[0xCFF1] = 0x69, 0x80
        self.r.rig_go(0x80DE, 0xCFF0)

    def word(self, a):
        return self.m[a] | self.m[a + 1] << 8

    def value(self, name):
        return C.c_int.in_dll(self.r, name)

    def image(self):
        from PIL import Image
        im = Image.new('RGB', (256, 192))
        px, m = im.load(), self.m
        for y in range(192):
            row = 0x4000 | (y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2
            for x in range(256):
                a = m[0x5800 + (y >> 3) * 32 + (x >> 3)]
                c = a & 7 if m[row + (x >> 3)] >> (7 - (x & 7)) & 1 else a >> 3 & 7
                v = 255 if a & 64 else 205
                px[x, y] = (v * (c >> 1 & 1), v * (c >> 2 & 1), v * (c & 1))
        return im
