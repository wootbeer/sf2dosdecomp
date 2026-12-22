"""Check every routine written in C against the original, over all the test scripts.

  python3 tools/verify.py [--dir GAMEFILES] [-j JOBS] [-n CHECKS] [script ...]

Builds the rig, then runs tests/*.txt (or those named) with rig -v, several at once. CHECKS is how
many calls of each routine to check in each script (100). A script can begin with options for the rig:
#! -a /vesa105
 Exits 1 if anything differs.
"""
import argparse, glob, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=os.path.join(ROOT, 'gamefiles'))
    ap.add_argument('-j', type=int, default=os.cpu_count() or 1)
    ap.add_argument('-n', type=int, default=100)
    ap.add_argument('scripts', nargs='*')
    a = ap.parse_args()
    subprocess.run(['make', '-s', '-C', os.path.join(ROOT, 'rig')], check=True)
    paths = [os.path.join(ROOT, 'tests', s + '.txt') for s in a.scripts] or sorted(glob.glob(os.path.join(ROOT, 'tests', '*.txt')))
    paths.sort(key=os.path.getsize, reverse=True)

    def run(p):
        first = open(p, encoding='utf-8').readline()
        extra = first[2:].split() if first.startswith('#!') else []
        r = subprocess.run([os.path.join(ROOT, 'rig', 'rig'), a.dir, '-i', p, '-v', '-l', '-n', str(a.n)] + extra,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        return os.path.basename(p)[:-4], r

    ok, checked, waits = True, {}, set()
    with ThreadPoolExecutor(a.j) as ex:
        for name, r in ex.map(run, paths):
            lines = r.stdout.splitlines()
            summary = [l for l in lines if l.startswith('verify:')]
            good = r.returncode == 0 and bool(summary)
            ok &= good
            print('%-10s %s' % (name, summary[0][8:] if summary else 'did not finish'))
            if not good:
                bad = [l for l in lines if not l.endswith(' checked')]
                print('\n'.join('    ' + l for l in bad[:60]))
            for l in lines:
                f = l.split()
                if 'not checked:' in l:
                    waits.add(f[0] + ' ' + f[1])
                if len(f) == 4 and f[3] == 'checked':
                    checked[f[0] + ' ' + f[1]] = checked.get(f[0] + ' ' + f[1], 0) + int(f[2])
    never = sorted(k for k, v in checked.items() if not v and k not in waits)
    if waits:
        print('not checked, the original waits for an interrupt: ' + ', '.join(sorted(waits)))
    if never:
        print('never called, so not checked: ' + ', '.join(never))
    print('all the same as the original' if ok else 'NOT the same as the original')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
