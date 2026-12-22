"""Check going back in a fight (port/rewind.h): fight, go wrong for a while, go back to before that, and see that the
fight then goes on exactly as if it had never happened.

  python3 tools/rewind.py [--dir GAMEFILES] [-j JOBS]
"""
import argparse, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import sf2res
from states import FIGHTS, GO, WATCH

AT = 2600
END = 2300
STAGE = [0x25C6, 0x25C7, 0x3BB5, 0x3BD8]        # how far it is scrolled, and the points
# what goes wrong from AT on, when it goes back, and by how many of the game's frames (10 a second)
WRONG = {
    'a little': ([(5, 'down right'), (40, 'tap enter'), (90, 'up right')], 100, 20),
    'most of a round': ([(5, 'down left'), (300, 'up left'), (400, 'down right'), (900, 'up right'), (1000, 'tap enter'), (1400, 'tap space')], 1500, 230),
    'as far as it goes': ([(5, 'down right'), (200, 'up right')], 700, 9999),
    'after he lost the round': ([(5, 'poke 3BBD 0')], 330, 50),
    'twice': ([(5, 'down right'), (100, 'rewind 10'), (105, 'tap enter'), (180, 'up right')], 200, 30),
    'with a key held': ([(5, 'down right'), (6, 'down enter')], 60, 20),
    'while paused': ([(5, 'down right'), (30, 'up right'), (40, 'tap p')], 200, 20),
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=os.path.join(sf2res.ROOT, 'gamefiles'))
    ap.add_argument('-j', type=int, default=os.cpu_count() or 1)
    a = ap.parse_args()
    subprocess.run(['make', '-s', '-C', os.path.join(sf2res.ROOT, 'rig')], check=True)
    fights = {k: v for k, v in FIGHTS.items() if k != 'paused'}

    def rig(top, script, frames):
        with tempfile.TemporaryDirectory(dir=top) as d:
            path = os.path.join(d, 'script')
            with open(path, 'w') as f:
                f.write('\n'.join(script) + '\n')
            r = subprocess.run([os.path.join(sf2res.ROOT, 'rig', 'rig'), a.dir, '-c', '-S', d + os.sep, '-i', path, '-f', str(frames)], capture_output=True, text=True)
            return r.stdout.splitlines() + r.stderr.splitlines()

    def go(at, after):                  # the same after frame at, but nothing before `after`
        return ['%d %s' % (at + after + t, what) for t, what in GO] + ['%d show %X' % (at + t, w) for t in range(after, END, 10) for w in WATCH + STAGE]

    def seen(lines, at, after):
        return [(int(l.split()[0]) - at, l.split(None, 1)[1]) for l in lines if len(l.split()) == 3 and int(l.split()[0]) >= at + after]

    def check(job):
        fight, wrong = job
        events, when, back = WRONG[wrong]
        keys = ['%d up %s' % (AT + when + 1, k) for k in ('right', 'enter')] if wrong == 'with a key held' else []
        script = fights[fight] + ['%d %s' % (AT + t, what) for t, what in events] + ['%d rewind %d' % (AT + when, back)] + keys
        out = rig(top, script, AT + when + 1)
        went = [l.split() for l in out if ' went back ' in l]
        if not went:
            return job, 'it did not go back: %s' % out[:3], 0
        at, by = int(went[-1][0]), sum(int(w[3]) for w in went)
        came_to = at - by               # the frame it is now, if nothing had gone wrong
        if came_to > AT:
            return job, 'it went back only to %d' % came_to, 0
        after = AT - came_to + 30
        one = seen(rig(top, fights[fight] + go(came_to, after), came_to + END), came_to, after)
        two = seen(rig(top, script + go(at, after), at + END), at, after)
        for x, y in zip(one, two):
            if x != y:
                return job, 'after %d frames %s, not %s' % (x[0], y[1], x[1]), len(one)
        return job, None if len(one) == len(two) and one else 'not all was seen', len(one)

    bad = 0
    with tempfile.TemporaryDirectory() as top, ThreadPoolExecutor(a.j) as pool:
        jobs = [(f, w) for f in fights for w in WRONG]
        for (fight, wrong), what, n in pool.map(check, jobs):
            bad += what is not None
            print('%-10s %-24s %s' % (fight, wrong, what or '%d values the same' % n), flush=True)
    print('%d times back, %d wrong' % (len(jobs), bad))
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
