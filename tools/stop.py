"""Check hit stop (game/stop.h) in the rig: after each hit both fighters keep their poses and places for 1 to 3 of the
game's frames longer than without it, and not at other times.

  python3 tools/stop.py [--dir GAMEFILES]
"""
import argparse, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import sf2res
from states import ONE, TWO

HEALTH_1, HEALTH_2, LEFT, POSE_1, MOVE_1, X_1, X_2, SECONDS = 0x3BBD, 0x3BE0, 0x37AD, 0x1B8F, 0x1B97, 0x3BA9, 0x3BCC, 0x37A9
SHOWN = (HEALTH_1, HEALTH_2, LEFT, POSE_1, MOVE_1, X_1, X_2, SECONDS)
BEGIN, END = 2400, 5200


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=os.path.join(sf2res.ROOT, 'gamefiles'))
    a = ap.parse_args()
    subprocess.run(['make', '-s', '-C', os.path.join(sf2res.ROOT, 'rig')], check=True)
    # player 1 hits one who only stands there, or he stands there and the computer hits him
    place = ['2400 pokew 3BA9 12C', '2400 pokew 3BCC 158']
    fights = {'light hits': TWO + place + [x for t in range(2430, END, 60) for x in ('%d down down' % t, '%d tap enter' % (t + 12), '%d up down' % (t + 20))],
              'heavy hits': TWO + place + [x for t in range(2430, END, 110) for x in ('%d pokew 3BA9 12C' % t, '%d pokew 3BCC 158' % t, '%d six 1 4' % (t + 20), '%d six 1 0' % (t + 30))],
              'the computer': ['1 cheat 3 5'] + ONE}

    def run(job):
        name, on = job
        s = ['1 stop %d' % on] + fights[name] + ['%d show %X' % (t, w) for t in range(BEGIN, END) for w in SHOWN]
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 's')
            with open(path, 'w') as f:
                f.write('\n'.join(s) + '\n')
            r = subprocess.run([os.path.join(sf2res.ROOT, 'rig', 'rig'), a.dir, '-c', '-i', path, '-f', str(END)], capture_output=True, text=True)
        rows = {}
        for line in r.stdout.splitlines():
            w = line.split()
            if len(w) == 3 and len(w[1]) == 4: rows.setdefault(int(w[0]), {})[int(w[1], 16)] = int(w[2], 16)
        rows = [rows[t] for t in sorted(rows)]
        hits, wrong, longest = {}, 0, 0
        for i in range(1, len(rows)):
            was, now = rows[i - 1], rows[i]
            lost = max(was[h] - now[h] for h in (HEALTH_1, HEALTH_2))
            if lost > 0:
                want = 3 if 0 in (now[HEALTH_1], now[HEALTH_2]) else 2 if lost >= 17 else 1
                hits[want] = hits.get(want, 0) + 1
                wrong += now[LEFT] != (want if on else 0)
            elif now[LEFT] > was[LEFT]: wrong += 1
            # each frame of the stop: from when it is counted down until the next frame, 7 display frames later
            if was[LEFT] > now[LEFT]:
                for later in rows[i + 1:i + 6]:
                    wrong += any(later[k] != now[k] for k in (POSE_1, MOVE_1, X_1, X_2))
        return hits, wrong, rows[0][SECONDS] - rows[-1][SECONDS]

    bad = 0
    jobs = [(f, on) for f in fights for on in (0, 1)]
    with ThreadPoolExecutor(os.cpu_count() or 1) as pool:
        for (name, on), (hits, wrong, seconds) in zip(jobs, pool.map(run, jobs)):
            print('%-14s %-4s %s, the clock went on %d seconds, %d wrong' % (name, 'on' if on else 'off', ', '.join('%d hits of %d' % (n, k) for k, n in sorted(hits.items())) or 'NO HITS', seconds, wrong))
            bad += wrong + (not hits)
    return bad > 0


if __name__ == '__main__':
    sys.exit(main())
