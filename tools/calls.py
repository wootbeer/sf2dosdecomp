"""Compare what the original and the C draw, load and play, in order.

  python3 tools/calls.py [--dir GAMEFILES] [script ...]

For the routines that wait for the player, which verify.py cannot check. The C takes no time in the rig,
so a loop goes round more often: what repeats at once is counted once. Of a round only what happens before
and after the clock runs is compared, without the drawing of each frame and without the numbers.
"""
import argparse, difflib, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LONGEST = 64                            # calls in a loop
NUMBERS = re.compile('string (2A75|2A82|2A8F|3766|42C0|42CD|37AE) ')    # the clock, points and scores
MOVING = re.compile(r'(picture .* )(\w+)( F33F| F340)$|(sprite .* )(\w+)( F2D8 .*)$')


DRAWING = ('text', 'char', 'picture', 'sprite', 'box', 'random', 'line')


def outside_rounds(lines):
    out, stage = [], False
    for l in lines:
        what = l[0].split()[0]
        if l[0] in ('stage', 'clear') or l[0].startswith('string 37AE'):    # the clock
            stage = l[0] != 'clear'
        if not (stage and what in DRAWING) and what != 'random':
            out.append(l)
    return out


def collapse(lines):
    out = []
    for line in lines:
        out.append(line)
        for n in range(1, LONGEST):
            if len(out) < 2 * n:
                break
            if out[-1][0] == out[-1 - n][0] and [x[0] for x in out[-n:]] == [x[0] for x in out[-2 * n:-n]]:
                del out[-n:]
                break
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=os.path.join(ROOT, 'gamefiles'))
    ap.add_argument('scripts', nargs='+')
    a = ap.parse_args()
    subprocess.run(['make', '-s', '-C', os.path.join(ROOT, 'rig'), 'calls'], check=True)

    def trace(job):
        name, mode = job
        p = os.path.join(ROOT, 'tests', name + '.txt')
        first = open(p, encoding='utf-8').readline()
        with tempfile.TemporaryDirectory() as d:
            f = os.path.join(d, 'c')
            r = subprocess.run([os.path.join(ROOT, 'rig', 'calls'), a.dir, '-i', p, '-C', f] + mode + (first[2:].split() if first.startswith('#!') else []),
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
            if r.returncode:
                print(name, mode, r.stdout[-300:])
            lines = [l.rstrip('\n').split('\t') for l in open(f, errors='replace')]
            for l in lines:
                if NUMBERS.match(l[0]):
                    l[0] = re.sub(r' *\d+$', '#', l[0])
                l[0] = MOVING.sub(lambda m: (m[1] or m[4]) + '....' + (m[3] or m[6]), l[0])
            return collapse(outside_rounds(lines))

    ok = True
    with ThreadPoolExecutor(os.cpu_count()) as ex:
        got = list(ex.map(trace, [(s, m) for s in a.scripts for m in ([], ['-c'])]))
    for s, x, y in zip(a.scripts, got[::2], got[1::2]):
        m = difflib.SequenceMatcher(None, [l[0] for l in x], [l[0] for l in y], autojunk=False)
        bad = [o for o in m.get_opcodes() if o[0] != 'equal']
        ok &= not bad
        print('%-10s %d calls, %d places differ' % (s, len(x), len(bad)))
        for tag, i, j, k, l in bad[:12]:
            for q in x[i:j][:6]:
                print('    - frame %s: %s' % (q[1], q[0]))
            for q in y[k:l][:6]:
                print('    + frame %s: %s' % (q[1], q[0]))
            print()
    return 0 if ok else 1


sys.exit(main())
