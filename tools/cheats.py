"""Check the cheats (game/cheat.h) in the rig: each off and on, and that it does what it says and nothing without it.

  python3 tools/cheats.py [--dir GAMEFILES] [-j JOBS]
"""
import argparse, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import sf2res
from states import ONE, TWO

HURT, ONE_HIT, OPPONENT, CREDITS, SAME, KEYS = range(1, 7)
HEALTH_1, HEALTH_2, FIGHTER_1, FIGHTER_2, CREDITS_LEFT = 0x3BBD, 0x3BE0, 0x2A2C, 0x2A32, 0x2A3E
SHOWN = (HEALTH_1, HEALTH_2, FIGHTER_1, FIGHTER_2, CREDITS_LEFT)
FACES = ['RYU', 'E.HONDA', 'BLANKA', 'GUILE', 'KEN', 'CHUN LI', 'ZANGIEF', 'DHALSIM', 'BALROG', 'VEGA', 'SAGAT', 'M.BISON']
FIGHTER = [6, 4, 14, 2, 0, 10, 8, 12, 16, 18, 20, 22]       # by face


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=os.path.join(sf2res.ROOT, 'gamefiles'))
    ap.add_argument('-j', type=int, default=os.cpu_count() or 1)
    a = ap.parse_args()
    subprocess.run(['make', '-s', '-C', os.path.join(sf2res.ROOT, 'rig')], check=True)

    def rig(cheats, script, frames):
        s = ['1 cheat %d %d' % c for c in cheats] + script + ['%d show %X' % (t, w) for t in range(1500, frames, 5) for w in SHOWN]
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 's')
            with open(path, 'w') as f:
                f.write('\n'.join(s) + '\n')
            r = subprocess.run([os.path.join(sf2res.ROOT, 'rig', 'rig'), a.dir, '-c', '-i', path, '-f', str(frames)], capture_output=True, text=True)
        out = {w: [] for w in SHOWN}
        for line in r.stdout.splitlines():
            w = line.split()
            if len(w) == 3 and w[0].isdigit() and len(w[1]) == 4: out[int(w[1], 16)].append((int(w[0]), int(w[2], 16)))
        return out

    def at(values, t): return [v for f, v in values if f <= t][-1]
    def lowest(values, t0, t1): return min(v for f, v in values if t0 <= f <= t1)

    def hits(cheats):                   # V.S.: player 1 hits, and nobody plays the other
        s = TWO + ['2400 pokew 3BA9 12C', '2400 pokew 3BCC 158'] + ['%d tap enter' % t for t in range(2420, 2900, 40)]
        o = rig(cheats, s, 2900)
        return lowest(o[HEALTH_1], 2400, 2890), lowest(o[HEALTH_2], 2400, 2890)

    def computer(cheats):               # the computer against one who only stands there
        o = rig(cheats + [(OPPONENT, 5)], ONE, 6000)
        return lowest(o[HEALTH_1], 2400, 5990), o

    def first_loss(o):                  # what the first hit took
        h = [v for t, v in o[HEALTH_1] if t >= 2400]
        return 100 - next(v for v in h if v != 100)

    def lost(cheats):                   # lose twice, and go on
        s = ONE + ['+%d poke %X 0' % (300 if i == 0 else 1500, HEALTH_1) for i in range(2)] + ['+%d tap enter' % 100 for _ in range(16)]
        o = rig(cheats, s, 7500)
        return [v for _, v in o[CREDITS_LEFT]][-1]

    def opponent(n): return at(rig([(OPPONENT, n)], ONE, 2700)[FIGHTER_2], 2690)

    def same(cheats):                   # player 2 goes from Ken up to Ryu, where player 1 is
        o = rig(cheats, TWO[:-2] + ['+30 tap q', '+30 tap 1', '+210 tap enter'], 2400)
        return at(o[FIGHTER_1], 2390), at(o[FIGHTER_2], 2390)

    def keys(cheats):
        o = rig(cheats, TWO + ['2500 tap f5', '2520 tap f6', '2560 tap f1', '2600 tap f2'], 2700)
        return [at(o[w], t) for w, t in ((HEALTH_1, 2555), (HEALTH_2, 2555), (HEALTH_1, 2690), (HEALTH_2, 2690))]

    fails = []
    def expect(what, got, want):
        good = want(got) if callable(want) else got == want
        print('%-46s %s%s' % (what, got, '' if good else '   WRONG'), flush=True)
        if not good: fails.append(what)

    with ThreadPoolExecutor(a.j) as pool:
        go = pool.submit
        jobs = [('hits by player 1', go(hits, []), lambda g: g[0] == 100 and 0 < g[1] < 100),
                ('player 2 is never hurt', go(hits, [(HURT, 2)]), (100, 100)),
                ('player 1 is never hurt: player 2 still is', go(hits, [(HURT, 1)]), lambda g: g[0] == 100 and g[1] < 100),
                ('one hit by player 1 wins', go(hits, [(ONE_HIT, 1)]), (100, 0)),
                ('one hit by player 2 only', go(hits, [(ONE_HIT, 2)]), lambda g: g[0] == 100 and 0 < g[1] < 100),
                ('never hurt comes before one hit', go(hits, [(ONE_HIT, 3), (HURT, 3)]), (100, 100)),
                ('health keys off', go(keys, []), [100, 100, 100, 100]),
                ('health keys on', go(keys, [(KEYS, 1)]), [1, 1, 100, 100]),
                ('both choose Ryu: they cannot', go(same, []), lambda g: g[0] == FIGHTER[0] and g[1] != FIGHTER[0]),
                ('same fighters', go(same, [(SAME, 1)]), (FIGHTER[0], FIGHTER[0])),
                ('credits after a lost bout', go(lost, []), 2),
                ('endless credits', go(lost, [(CREDITS, 1)]), 3)]
        c = {n: go(computer, ch) for n, ch in (('off', []), ('hurt', [(HURT, 1)]), ('hit', [(ONE_HIT, 2)]))}
        o = [go(opponent, n) for n in range(1, 13)]
        for what, job, want in jobs: expect(what, job.result(), want)
        off, hurt, hit = (c[n].result() for n in ('off', 'hurt', 'hit'))
        expect('the computer beats who stands there: health', off[0], 0)
        expect('its first hit takes', first_loss(off[1]), lambda n: 0 < n < 60)
        expect('never hurt by the computer', hurt[0], 100)
        expect('one hit by the computer takes', first_loss(hit[1]), 100)
        for n, job in enumerate(o): expect('opponent %s' % FACES[n], job.result(), FIGHTER[n] if n else lambda f: f != FIGHTER[0])        # he is Ryu himself
    print('%d wrong' % len(fails))
    return bool(fails)


if __name__ == '__main__':
    sys.exit(main())
