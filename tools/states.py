"""Check the saved fights (port/state.h): save one, go on with it from many other places in the game, each time in a new
run of the rig, and see that all go on exactly alike, and as the fight itself went on when it was not left.

  python3 tools/states.py [--dir GAMEFILES] [-j JOBS]
"""
import argparse, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import sf2res

WORD = ['+200 poke 2F0A 0', '+10 tap k', '+20 tap i', '+20 tap x', '+20 tap x', '+20 tap enter', '+10 poke 2F0A 8']
ONE = ['620 tap enter', '+140 tap enter', '+140 tap enter'] + WORD + ['+270 tap enter', '+210 tap enter']
TWO = ['620 tap enter', '+140 tap enter', '+140 tap down', '+50 tap enter'] + WORD + ['+270 tap enter', '+30 tap 1', '+210 tap enter']
FIGHTS = {'one player': ONE, 'V.S.': TWO, 'as Balrog': ['600 bosses 1'] + ONE[:-2] + ['+100 tap right', '+30 tap right', '+30 tap right', '+30 tap right', '+80 tap enter', '+210 tap enter'],
          'with hit stop': ['600 stop 1'] + ONE, 'paused': ONE + ['2540 tap p']}
SAVE = 2600
# from the save on: a fight by player 1, who wins the round and goes on to the next
GO = [(60, 'down right'), (140, 'up right'), (150, 'tap enter'), (200, 'tap space'), (240, 'down down'), (250, 'tap enter'), (290, 'up down'), (330, 'down right'), (400, 'tap enter'),
      (420, 'up right'), (460, 'poke 3BE0 0'), (461, 'poke 3BBD 50'), (2000, 'down right'), (2050, 'tap enter'), (2100, 'up right'), (2150, 'tap space')]
THEN = {'paused': [(30, 'tap p')], 'with hit stop': [(1, 'stop 1')]}
END = 2300
WATCH = [0x3BBD, 0x3BE0, 0x3BA9, 0x3BCC, 0x3BAB, 0x3BCE, 0x2A3A, 0x2A2C, 0x2A32]        # health, places, the round, the fighters
# where a player is when he loads it: a script, and the frame
PLACES = {'title': ([], 700), 'menu': (['620 tap enter', '+140 tap enter'], 860), 'demo': ([], 7000), 'choosing': (ONE[:-1], 1500), 'in a fight': (ONE, 2500),
          'in the same': (None, SAVE + 300), 'V.S.': (TWO, 2700), 'bonus stage': (ONE + ['+1 poke 3236 18'], 2900), 'the end of a round': (ONE + ['2500 poke 3BE0 0'], 2700)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=os.path.join(sf2res.ROOT, 'gamefiles'))
    ap.add_argument('-j', type=int, default=os.cpu_count() or 1)
    a = ap.parse_args()
    subprocess.run(['make', '-s', '-C', os.path.join(sf2res.ROOT, 'rig')], check=True)

    def rig(d, name, script, frames):
        path = os.path.join(d, name)
        with open(path, 'w') as f:
            f.write('\n'.join(script) + '\n')
        r = subprocess.run([os.path.join(sf2res.ROOT, 'rig', 'rig'), a.dir, '-c', '-S', d + os.sep, '-i', path, '-f', str(frames)], capture_output=True, text=True)
        return r.stdout.splitlines() + r.stderr.splitlines()

    def go(fight, at):                  # the same from frame at on
        return ['%d %s' % (at + t, what) for t, what in THEN.get(fight, []) + GO] + ['%d show %X' % (at + t, w) for t in range(10, END, 10) for w in WATCH]

    def seen(lines, at):
        return [(int(l.split()[0]) - at, l.split(None, 1)[1]) for l in lines if len(l.split()) == 3 and int(l.split()[0]) > at]

    bad = 0
    with tempfile.TemporaryDirectory() as top, ThreadPoolExecutor(a.j) as pool:
        def first(fight):
            d = os.path.join(top, fight.replace(' ', '_'))
            os.mkdir(d)
            save = FIGHTS[fight] + ['%d save 1' % SAVE]
            out = rig(d, 'save', save, SAVE + 20)
            at = [int(l.split()[0]) for l in out if l.endswith(' saved')]
            if not at:
                return d, None, out
            return d, at[0], seen(rig(d, 'stay', save + go(fight, at[0]), at[0] + END), at[0])
        saved = dict(zip(FIGHTS, pool.map(first, FIGHTS)))

        def load(job):
            fight, place = job
            d, at, _ = saved[fight]
            if at is None:
                return None, None
            script, when = PLACES[place]
            out = rig(d, place.replace(' ', '_'), (FIGHTS[fight] if script is None else script) + ['%d load 1' % when] + go(fight, when), when + END)
            return seen(out, when), out[-1].split('digest')[-1]
        jobs = [(f, p) for f in FIGHTS for p in PLACES]
        results = dict(zip(jobs, pool.map(load, jobs)))
    for fight in FIGHTS:
        d, at, stay = saved[fight]
        if at is None:
            print('%s: not saved: %s' % (fight, stay)); bad += 1
            continue
        one = results[fight, 'title']
        for place in PLACES:
            now = results[fight, place]
            other = next((i for i, (x, y) in enumerate(zip(now[0], stay)) if x != y), None)
            if (fight, place) == ('as Balrog', 'in the same'):
                now = now[0], one[1]    # the bosses' small faces are made once in a run, so the memory is not the same
            if now != one or other is not None or len(now[0]) != len(stay):
                bad += 1
                print('%s, loaded at %s: %s%s' % (fight, place, 'not as from the title. ' if now != one else '', '' if other is None else 'not as it went on: %s, %s' % (now[0][other], stay[other])))
        print('%s: %d values, the last %s' % (fight, len(stay), ' '.join(v.split()[1] for _, v in stay[-len(WATCH):])))
    print('%d loads, %d wrong' % (len(jobs), bad))
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
