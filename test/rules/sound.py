"""The tones of src/sound.c against the speaker of the original: how many cycles, and how
long one of them is. A cycle may differ by 1 %, because a sample is a whole video line."""
import ctypes as C, re, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(HERE.parent / 'spectrum'))
from original import BUILD, FRAME_T, Original

exe = BUILD / 'sound'
# sound.c without its assembly, which only sends samples to the copper
source = (HERE / 'sound.c').read_text().replace('#include "../../src/sound.c"', (ROOT / 'src/sound.c').read_text())
source = re.sub(r'__asm\n.*?__endasm;', '', source, flags=re.S)
subprocess.run(['cc', '-O1', '-w', '-D__preserves_regs(...)=', '-D__z88dk_callee=', '-D__z88dk_fastcall=', '-D__naked=',
                '-I', HERE / 'stub', '-I', ROOT / 'src', '-I', ROOT / 'lib/gitinit2gameshit/src', '-x', 'c', '-o', exe, '-'],
               input=source, text=True, check=True)


def ours(*what):
    v = [int(x) - 64 for x in subprocess.run([exe, *map(str, what)], capture_output=True, text=True, check=True).stdout.split()]
    middle, ups = 56, []
    for n, (a, b) in enumerate(zip([0] + v, v)):
        if a < middle <= b:                     # the moment inside the line, from its level
            ups.append((n + 1) * 224 - b * 2)
    return len(ups), (ups[-1] - ups[0]) / (len(ups) - 1)


def theirs(start):
    o = Original(contended=False)
    o.start(); o.run(60); o.tap(' '); o.run(30)
    edges = (C.c_longlong * (1 << 20)).in_dll(o.r, 'rig_edge')
    if start[0] == 'touch':
        o.tap('B'); o.run(700)
        o.r.rig_run(0x8069, FRAME_T * 3)
        o.r.rig_state().contents                # the tasks of the aim are short
        n = o.value('rig_edges').value
        o.m[0x827D] = start[1]
        o.run(4)
    else:                                       # the ROM's beeper, as the game calls it
        z = o.r.rig_state().contents
        z.h, z.l, z.d, z.e = start[1] >> 8, start[1] & 255, 0, start[2]
        n = o.value('rig_edges').value
        o.m[0xCFF0], o.m[0xCFF1] = 0x69, 0x80
        o.r.rig_go(0x03B5, 0xCFF0)
        o.r.rig_run(0x8069, FRAME_T * 60)
    e = [edges[k] for k in range(n, o.value('rig_edges').value)]
    ups = e[0::2]
    gaps = sorted(b - a for a, b in zip(ups, ups[1:]))
    return len(ups), gaps[len(gaps) // 2]       # the interrupt makes some longer


for what in (('touch', 1), ('touch', 2), ('touch', 3), ('beep', 1000, 20), ('beep', 1200, 22), ('beep', 500, 10), ('beep', 0x209E, 0x1A), ('beep', 0x29FE, 0x17), ('beep', 1200, 5), ('beep', 700, 8)):
    a, b = theirs(what), ours(*what)
    if a[0] != b[0] or abs(a[1] - b[1]) > a[1] * .01:
        sys.exit(f'{what}: original {a}, ours {b}')
    print(f'{what}: {a[0]} cycles, {3500000 / a[1]:.1f} Hz, ours {3500000 / b[1]:.1f} Hz')
