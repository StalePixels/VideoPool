"""The rules against the original: the same balls and the same shot, tick by tick.

VP_ROM and VP_ORIGINAL as in test/README.md. run.py [PART...] runs some of the parts."""
import ctypes as C, random, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(HERE.parent / 'spectrum'))
from original import BUILD, Original

BALL, POWER, AIM = 0x8A88, 0x86BF, 0x86BA
o = Original(contended=False)
lib = BUILD / 'rules.so'
subprocess.run(['cc', '-O1', '-Wall', '-Wno-unused-function', '-Wno-void-pointer-to-int-cast', '-shared', '-fPIC', '-I', ROOT / 'src/rules', '-I', ROOT / 'src',
                '-o', lib, HERE / 'host.c', *(ROOT / 'src/rules' / f for f in ('state.c', 'balls.c', 'turn.c', 'rack.c'))], check=True)
h = C.CDLL(str(lib))
h.host_tape(o.block, len(o.block))
h.tables_take()
byte = lambda name: C.c_uint8.in_dll(h, name)
ENDS = {0x8106, 0x8000}


def call(pc):
    if not o.r.rig_call(pc, 3000000):
        sys.exit(f'the original does not come back from {pc:04X}')


def theirs(n):
    a = BALL + 14 * n
    m = o.m
    return [m[a + 1] << 8 | m[a], m[a + 3] << 8 | m[a + 2], m[a + 5] << 8 | m[a + 4], m[a + 7] << 8 | m[a + 6],
            m[a + 8], m[a + 9], m[a + 12], m[a + 13]]


def ours(n):
    v = (C.c_int * 8)()
    h.host_get(n, v)
    return list(v)


def put(n, x, y, on=True, xf=0, yf=0):
    a = BALL + 14 * n
    for i in range(14):
        o.m[a + i] = 0
    o.m[a], o.m[a + 1], o.m[a + 2], o.m[a + 3] = xf, x, yf, y
    o.m[a + 10], o.m[a + 11] = x - 7, y - 7
    o.m[a + 13] = 128 if on else 0
    h.host_put(n, (C.c_int * 8)(*theirs(n)))


def settings(large, variation):
    o.m[0xB8BC], o.m[0xB8C3] = large, variation
    byte('large_pockets').value, byte('variation').value = large, variation


def same(what):
    for n in range(7):
        a, b = theirs(n), ours(n)
        if a != b:
            sys.exit(f'{what}: ball {n}\n  original {a}\n  ours     {b}')
    a = [o.m[0x89BB], o.m[0x827D], o.m[0x8E80], o.m[0x8B4C]]
    b = [byte(k).value for k in ('struck', 'touched', 'foul', 'spin')]
    if a != b:
        sys.exit(f'{what}: struck, touched, foul, spin: original {a}, ours {b}')


def shoot(rng, places):
    side = rng.randrange(4)
    x, y = rng.randrange(3, 253), rng.randrange(0x33, 0xB5)
    x, y = [(x, 0x33), (x, 0xB4), (3, y), (0xFC, y)][side]
    p = rng.randrange(2, 0x86, 2)
    o.m[AIM], o.m[AIM + 1], o.m[POWER] = x, y, p
    byte('aim_x').value, byte('aim_y').value, byte('power').value = x, y, p
    call(0x84C7)
    call(0x8A02)
    h.shot_start()
    return x, y, p


RACK = [(0x28, 0x73), (0xBE, 0x73), (0xCD, 0x6A), (0xCD, 0x7C), (0xDD, 0x62), (0xDD, 0x73), (0xDD, 0x84)]


def shots(seed, count=260):
    """Whole shots, from the rack or from random places."""
    rng = random.Random(seed)
    ticks = potted = fouls = 0
    for k in range(count):
        settings(rng.randrange(2), rng.randrange(3))
        turn = rng.randrange(6)
        o.m[0x9F43] = turn
        byte('player').value                    # the first bytes: score, frame, turn
        C.c_uint8.from_address(C.addressof(byte('player')) + 3).value = turn
        places = list(RACK)
        if k % 2:
            places = []
            while len(places) < 7:
                p = rng.randrange(20, 236), rng.randrange(66, 166)
                if all((p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2 > 260 for q in places):
                    places.append(p)
        for n, (x, y) in enumerate(places):
            put(n, x, y, n < 2 or rng.random() < .9, *([rng.randrange(256)] * 2 if n == 0 else []))
        what = shoot(rng, places)
        same(f'seed {seed} shot {k} {what}: the start')
        for t in range(1200):
            for n in range(7):                  # the picture has shown them
                a = BALL + 14 * n + 13
                if o.m[a] & 0x90 == 0x90:
                    o.m[a] &= ~0x10
                    o.m[a - 3], o.m[a - 2] = o.m[a - 12] - 7 & 255, o.m[a - 10] - 7 & 255
                    if o.m[a] & 0x20:
                        o.m[a] = 0
            h.balls_shown()
            call(0x86C1)
            h.balls_move()
            ticks += 1
            same(f'seed {seed} shot {k} {what} tick {t}')
            potted += o.m[0x827D] == 3
            if not any(o.m[BALL + 14 * n + 13] & 0x70 for n in range(7)):
                break
        fouls += o.m[0x8E80] > 1
    print(f'shots, seed {seed}: {count} shots, {ticks} ticks, {potted} ticks with a pot, {fouls} fouls: the same')


def aims(seed=1):
    """The aim, its speed and the power, with keys that change at random."""
    rng = random.Random(seed)
    speed = C.c_int8.in_dll(h, 'aim_speed')
    n = 0
    for start in range(40):
        r = rng.randrange(256)
        h.aim_start(r)
        o.m[AIM], o.m[AIM + 1] = 0xFC, byte('aim_y').value
        for a in (0x86BC, 0x86BD, 0x86BE, 0x827C, POWER, POWER + 1):
            o.m[a] = 0
        keys = 0
        for t in range(1500):
            h.power_tick(keys)
            o.m[0x827C] = keys
            if keys & 16 or not o.m[POWER]:
                call(0x8506)
            else:
                break                           # the shot goes
            h.aim_tick(keys)
            call(0x8546)
            h.aim_step()
            call(0x85EB)
            a = o.m[AIM], o.m[AIM + 1], o.m[0x86BC], o.m[POWER]
            b = byte('aim_x').value, byte('aim_y').value, speed.value & 255, byte('power').value
            if a != b:
                sys.exit(f'aim, start {start} tick {t} keys {keys}: original {a}, ours {b}')
            n += 1
            if rng.random() < .04:
                keys = rng.choice([0, 1, 1, 2, 2, 4, 8, 16, 17, 5, 10])
    print(f'aim and power: {n} ticks: the same')


def racks():
    """The ways that the balls come in, for frames 1 to 13."""
    lib_player = C.addressof(byte('player'))
    total = 0
    m = Original()
    m.start(); m.run(60); m.tap(' '); m.run(30); m.tap('B'); m.run(700)
    for frame in range(1, 14):
        m.m[0x9F4B] = frame
        m.r.rig_run(0x8069, 69888 * 50)
        m.go_with_wait(0x9F6F)
        C.c_uint8.from_address(lib_player + 2).value = frame
        h.rack_start()
        n, more = 0, 1
        while more:
            if not m.r.rig_run(0x9FD2, 69888 * 200):
                sys.exit(f'rack, frame {frame}: the original ends after {n} ticks')
            more = h.rack_tick()
            n += 1
            a = [(m.m[BALL + 14 * k + 1], m.m[BALL + 14 * k + 3]) for k in range(1, 7)]
            b = [(v[0] >> 8, v[1] >> 8) for v in map(ours, range(1, 7))]
            waits = [not ours(k)[7] for k in range(1, 7)]   # these are in the tray
            if any(p != q and not w for p, q, w in zip(a, b, waits)):
                sys.exit(f'rack, frame {frame} tick {n}:\n  original {a}\n  ours     {b}')
        if m.r.rig_run(0x9FD2, 69888 * 20):
            sys.exit(f'rack, frame {frame}: the original goes on after {n} ticks')
        total += n
        m.run(30)
    print(f'racks: 13 frames, {total} ticks: the same')


def values():
    """The shots of each frame, and the value of each pocket."""
    for variation in range(3):
        settings(1, variation)
        for frame in range(1, 100):
            o.m[0x9F4B] = frame
            call(0x9BE6)
            a = o.r.rig_state().contents.a
            if a != h.shots_of(frame) & 255:
                sys.exit(f'shots of frame {frame}, variation {variation}: original {a}, ours {h.shots_of(frame)}')
    print('shots of frames 1 to 99: the same')


if __name__ == '__main__':
    parts = {'aims': aims, 'racks': racks, 'values': values}
    for part in sys.argv[1:] or ['aims', 'values', 'racks', '1']:
        parts[part]() if part in parts else shots(int(part))
