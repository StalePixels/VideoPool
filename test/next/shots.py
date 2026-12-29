#!/usr/bin/env python3
"""The rules as the NEX has them, after z88dk: shots on the Next, tick by tick, against
src/rules on this computer, which test/rules compares with the original.

usage: shots.py write FILE SEED     the steps for run.py
       shots.py check OUT           the output of that run"""
import ctypes as C
import random
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SHOTS = 6
SIZE = 5 + 7 * 12                       # player_t


def write(path, seed):
    rng = random.Random(seed)
    lines = ['20 press _', '26 release', '60 press ' + 'SL'[seed % 2], '66 release', '90 press B', '96 release']
    t = 300
    for k in range(SHOTS):
        x, y = rng.randrange(3, 253), rng.randrange(0x33, 0xB5)
        x, y = rng.choice([(x, 0x33), (x, 0xB4), (3, y), (0xFC, y)])
        if k == 0:
            x, y = 0xFC, 0x73
        power = 126 if k == 0 else rng.randrange(20, 0x86, 2)
        lines += [f'{t} until show_aim 1', f'{t + 3} poke player 4 09', f'{t + 3} poke aim_x 0 {x:02X}{y:02X}',
                  f'{t + 3} show large_pockets 1', f'{t + 3} name shot {x} {y} {power}', f'{t + 3} log player {SIZE}',
                  f'{t + 4} poke power 0 {power:02X}', f'{t + 170} log player 0']
        t += 171
    lines += [f'{t} show ticks_late 2', f'{t + 1} end']
    Path(path).write_text('\n'.join(lines) + '\n')


def check(path):
    build = ROOT / 'build' / 'test'
    build.mkdir(parents=True, exist_ok=True)
    rules = [ROOT / 'src/rules' / f for f in ('state.c', 'balls.c', 'turn.c', 'rack.c')]
    subprocess.run(['cc', '-O1', '-w', '-shared', '-fPIC', '-I', ROOT / 'src/rules', '-I', ROOT / 'src', '-o', build / 'rules.so',
                    ROOT / 'test/rules/host.c', *rules], check=True)
    h = C.CDLL(str(build / 'rules.so'))
    import os
    tape = Path(os.environ['VP_ORIGINAL']).read_bytes()[545:25545]
    h.host_tape(tape, len(tape))
    h.tables_take()
    byte = lambda n: C.c_uint8.in_dll(h, n)

    def balls(line):
        b = bytes.fromhex(line)[5:]
        return [struct.unpack('<HHhhbbBB', b[12 * n:12 * n + 12]) for n in range(7)]

    def ours():
        out = []
        for n in range(7):
            v = (C.c_int * 8)()
            h.host_get(n, v)
            s = lambda i, m: v[i] - 2 * m if v[i] >= m else v[i]
            out.append((v[0], v[1], s(2, 32768), s(3, 32768), s(4, 128), s(5, 128), v[6], v[7]))
        return out

    text = Path(path).read_text()
    if 'PASS' not in text:
        sys.exit('the run did not end')
    byte('large_pockets').value = int(re.search(r'large_pockets (\w+)', text)[1], 16)
    total = 0
    parts = re.split(r'^N \d+ shot ', text, flags=re.M)[1:]
    for part in parts:
        x, y, power = map(int, part.split('\n')[0].split())
        states = [balls(m) for m in re.findall(r'^L \d+ player (\w+)', part, re.M)]
        start = states[0]
        for n, s in enumerate(start):
            h.host_put(n, (C.c_int * 8)(s[0], s[1], s[2] & 65535, s[3] & 65535, s[4] & 255, s[5] & 255, s[6], s[7]))
        byte('aim_x').value, byte('aim_y').value, byte('power').value = x, y, power
        k = 0
        while states[k] == start:
            k += 1
        h.shot_start()
        same = 0
        want = None
        for tick in range(400):
            h.balls_move()
            want = ours()                       # the log can see the balls before or after they are shown
            over = h.shot_over()
            h.balls_shown()
            shown = ours()
            if k >= len(states):
                break
            if states[k] not in (want, shown):
                sys.exit(f'shot {x} {y} {power}, tick {tick}:\n  the Next {states[k]}\n  here     {want}')
            same += 1
            k += 1
            if over:
                break
        total += same
    print(f'{len(parts)} shots, {total} ticks: the same. Late ticks: {re.search("ticks_late (..)(..)", text)[1]}')


if __name__ == '__main__':
    write(sys.argv[2], int(sys.argv[3])) if sys.argv[1] == 'write' else check(sys.argv[2])
