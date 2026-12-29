"""Whole games of src/play/play.c and of the original, with the same shots.

At the start of each aim, and at the end, this compares the scores, the cue balls, the
frame, the shots and the place of every ball. From seed 100 on, only ball 1 is on the table at each shot and
the cue balls do not end, so that frames do. usage: games.py [SEED...]"""
import random, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(HERE.parent / 'spectrum'))
from original import BUILD, FRAME_T, Original, need

exe = BUILD / 'game'


def build():
    BUILD.mkdir(parents=True, exist_ok=True)
    flags = ['-O1', '-w', '-D__preserves_regs(...)=', '-D__z88dk_callee=', '-D__z88dk_fastcall=', '-I', HERE / 'stub',
             '-I', ROOT / 'src', '-I', ROOT / 'lib/gitinit2gameshit/src']
    subprocess.run(['cc', *flags, '-o', exe, HERE / 'game.c', ROOT / 'src/play/play.c',
                    *(ROOT / 'src/rules' / f for f in ('state.c', 'balls.c', 'turn.c', 'rack.c'))], check=True)


def theirs(shots, players, large, variation, rnd, one_ball):
    o = Original(contended=False)
    m = o.m
    o.value('rig_random').value = rnd
    o.start()
    o.run(60); o.tap(' '); o.run(30)
    o.tap(str(players)); o.run(20); o.tap('SL'[large]); o.run(20)
    if variation:
        o.tap('V'); o.run(20); o.tap(str(variation)); o.run(20)
    o.press('B'); o.run(4); o.press()
    out = []

    def state(what):
        who = m[0x9B30] - 1
        s = o.word(0x9F45), o.word(0x9F47)
        cue = m[0x9F4E]
        balls = ''.join(f' {n}:{o.word(0x8A88 + 14 * n)},{o.word(0x8A8A + 14 * n)}' for n in range(7) if m[0x8A88 + 14 * n + 13] & 128)
        out.append(f'{what} who {who} score {s[who]} {s[1 - who]} cues {cue - 256 if cue > 127 else cue} frame {m[0x9F4B]} turn {m[0x9F43]} shots {m[0x9F4D]} balls{balls}')

    def next_aim():
        # 0x8425 starts an aim. 0x9825 is the end of the game.
        for _ in range(60 * 50):
            if o.r.rig_run(0x8425, FRAME_T):
                return 'aim'
            if m[0x9F4E] > 127 and (players == 1 or m[0x9F4F] > 127):
                return 'over'
        sys.exit('the original does not go on')

    for shot in shots:
        what = next_aim()
        if what == 'over':
            o.run(100)
            state('over')
            return out
        state('aim')
        o.run(3)                        # the tasks of the aim are there
        m[0x86BA], m[0x86BB], m[0x86BF] = shot
        if one_ball:
            m[0x9F4E] = 9
        for n in range(2, 7) if one_ball else ():
            m[0x8A88 + 14 * n + 13] = 0
        o.run(3)
    what = next_aim()
    if what == 'over':
        o.run(100)
    state('over' if what == 'over' else 'end')
    return out


def game(seed):
    rng = random.Random(seed)
    players, large, variation = seed % 2 + 1, seed // 2 % 2, seed // 4 % 3
    rnd = rng.randrange(128)
    shots = []
    for _ in range(80):
        x, y = rng.randrange(3, 253), rng.randrange(0x33, 0xB5)
        shots.append(rng.choice([(x, 0x33), (x, 0xB4), (3, y), (0xFC, y)]) + (rng.randrange(2, 0x86, 2),))
    a = theirs(shots, players, large, variation, rnd, seed >= 100)
    ours = subprocess.run([exe, need('VP_ORIGINAL'), str(players), str(large), str(variation), str(rnd), str(int(seed >= 100))],
                          input='\n'.join(' '.join(map(str, s)) for s in shots), capture_output=True, text=True).stdout.splitlines()
    for n, (p, q) in enumerate(zip(a, ours)):
        if p != q:
            sys.exit(f'game {seed}, shot {n} {shots[n - 1] if n else ""}:\n  original {p}\n  ours     {q}')
    if len(a) != len(ours):
        sys.exit(f'game {seed}: the original has {len(a)} aims, ours {len(ours)}')
    print(f'game {seed}: {players} players, {"large" if large else "small"} pockets, variation {variation}: {len(a)} aims the same. {a[-1][:70]}')


if __name__ == '__main__':
    build()
    for s in sys.argv[1:] or ['1', '2']:
        game(int(s))
