"""Check going back to any display frame (port/moment.h), as online play does: at every one, or every few, play on with other keys and
then go back. The run must have the same pictures, sounds and memory as one that never did.

  python3 tools/rollback.py [--dir GAMEFILES] [-j JOBS]
"""
import argparse, glob, os, shlex, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import sf2res

HOW_FAR = [1, 9]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=os.path.join(sf2res.ROOT, 'gamefiles'))
    ap.add_argument('-j', type=int, default=os.cpu_count() or 1)
    a = ap.parse_args()
    subprocess.run(['make', '-s', '-C', os.path.join(sf2res.ROOT, 'rig')], check=True)
    tests = sorted(glob.glob(os.path.join(sf2res.ROOT, 'tests', '*.txt')))

    def run(test, back):
        first = open(test).readline()
        with tempfile.TemporaryDirectory() as d:
            files = [os.path.join(d, n) for n in 'HAd']
            r = subprocess.run([os.path.join(sf2res.ROOT, 'rig', 'rig'), a.dir, '-c', '-i', test] + (shlex.split(first[2:]) if first.startswith('#!') else []) +
                               ['-H', files[0], '-A', files[1], '-d', files[2]] + (['-b', str(back)] if back else []), capture_output=True, text=True)
            return [r.returncode, r.stdout] + [open(f, 'rb').read() for f in files if os.path.exists(f)]

    bad = 0
    with ThreadPoolExecutor(a.j) as pool:
        runs = {(test, n): pool.submit(run, test, n) for n in reversed([0] + HOW_FAR) for test in tests}
        for test in tests:
            was = runs[test, 0].result()
            frames = len(was[2].splitlines()) if len(was) == 5 else 0
            other = ['%s after %d' % (what, n) for n in HOW_FAR for what, x, y in
                     zip(('EXIT CODE', 'OUTPUT', 'PICTURES', 'SOUNDS', 'MEMORY'), was, runs[test, n].result()) if x != y]
            bad += bool(other) or not frames
            print('%-14s %6d frames, %s' % (os.path.basename(test), frames, 'not the same: ' + ', '.join(other) if other else 'the same'))
    print('%d runs, %d wrong' % (len(tests), bad))
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
