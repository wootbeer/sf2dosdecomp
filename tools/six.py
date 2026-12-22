"""Check the six buttons (game/six.h): in a V.S. fight, press each as each of the eight fighters, standing, crouching
and in the air, and see that the move is the one in the game's tables for that strength.

  python3 tools/six.py [--dir GAMEFILES] [-j JOBS]
"""
import argparse, os, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import sf2res

NAMES = ['aitKEN', 'aitGUILE', 'aitEHONDO', 'aitRYU', 'aitZANGEIF', 'aitCHUNLI', 'aitDHALISM', 'aitBLANKA']
ON_SCREEN = ['aitRYU', 'aitEHONDO', 'aitBLANKA', 'aitGUILE', 'aitKEN', 'aitCHUNLI', 'aitZANGEIF', 'aitDHALISM']
BUTTONS = [('light punch', 1), ('medium punch', 2), ('heavy punch', 4), ('light kick', 8), ('medium kick', 16), ('heavy kick', 32)]
ROW = [1, 2, 0]                                 # down, sideways, up in the tables
X_1, X_2, HEALTH_1, HEALTH_2, FIGHTER_1, MOVE = 0x3BA9, 0x3BCC, 0x3BBD, 0x3BE0, 0x1B5A + 0x37, 0x1B5A + 0x3D
STEP = 230
BEGIN = 2360                                    # the frame of the first press; 2F15h: player 2 does nothing
START = ['620 tap enter', '+140 tap enter', '+140 tap enter', '+200 poke 2F0A 0', '+10 tap k', '+20 tap i', '+20 tap x', '+20 tap x', '+20 tap enter',
         '+10 poke 2F0A 8', '+270 tap enter', '+210 tap enter']


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=os.path.join(sf2res.ROOT, 'gamefiles'))
    ap.add_argument('-j', type=int, default=os.cpu_count() or 1)
    a = ap.parse_args()
    subprocess.run(['make', '-s', '-C', os.path.join(sf2res.ROOT, 'rig')], check=True)
    res = sf2res.Resources(a.dir)

    def table_move(f, state, b, side, far):
        d = res.load(NAMES[f // 2])
        at, = struct.unpack_from('<H', d, 0x12 if b < 3 else 0x14)
        near = min(sum(far >= n for n in (48, 64, 80, 96, 112, 144, 192)), 7)
        row = d[at + state * 64 + (ROW[b % 3] if not side else [7, 2, 6][b % 3]) * 8:]
        m = row[near]
        return row[7] if 0x28 <= m <= 0x33 and not side else m

    # state, button, sideways held, how far apart, the frame it is pressed at
    every = [(state, b, 0, 150) for state in range(3) for b in range(6)] + [(1, b, side, 24) for b in (1, 2, 4, 5) for side in (0, 1)]

    def run(job):
        f, tries = job
        s, fr = list(START), BEGIN
        for state, b, side, far in tries:
            s += ['%d pokew %X %X' % (fr, X_1, 300), '%d pokew %X %X' % (fr, X_2, 300 + far), '%d poke %X 64' % (fr, HEALTH_1), '%d poke %X 64' % (fr, HEALTH_2)]
            hold = {0: 'down', 2: 'up'}.get(state)
            if hold: s.append('%d down %s' % (fr + 10, hold))
            at = fr + (42 if state == 2 else 30)
            if state == 2: s.append('%d up up' % (at - 8))
            if side: s.append('%d down right' % (at - 6))
            s += ['%d pokew %X %X' % (at - 2, X_1, 300), '%d pokew %X %X' % (at - 2, X_2, 300 + far)] if far < 100 else []
            s += ['%d six 1 %X' % (at, BUTTONS[b][1]), '%d six 1 0' % (at + 9)]
            if side: s.append('%d up right' % (at + 9))
            if state == 0: s.append('%d up down' % (at + 20))
            s += ['%d show %X' % (at + i, MOVE) for i in range(24)]
            fr += STEP
        down, right = divmod(ON_SCREEN.index(NAMES[f // 2]), 4)
        s += ['1370 tap down'] * down + ['%d tap right' % (1390 + 20 * i) for i in range(right)] + ['%d pokew 2F15 8' % (BEGIN - 60), '%d show %X' % (fr, FIGHTER_1)]
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, 's.txt')
            open(p, 'w').write('\n'.join(s) + '\n')
            r = subprocess.run([os.path.join(sf2res.ROOT, 'rig', 'rig'), a.dir, '-p', '-i', p, '-f', str(fr + 1)], stdout=subprocess.PIPE, text=True, errors='replace')
        shown = {}
        for line in r.stdout.splitlines():
            w = line.split()
            if len(w) == 3 and w[0].isdigit() and len(w[1]) == 4: shown[int(w[0]), int(w[1], 16)] = int(w[2], 16)
        got, fr = [], BEGIN
        for state, *_ in tries:
            at = fr + (42 if state == 2 else 30)
            got.append(next((m for i in range(24) for m in [shown.get((at + i, MOVE), 0xFF)] if m < 0x34), None))
            fr += STEP
        return shown.get((fr, FIGHTER_1)), got

    parts = [every[i:i + 7] for i in range(0, len(every), 7)]      # a round is too short for all
    jobs = [(f, p) for f in range(0, 16, 2) for p in parts]
    bad = 0
    with ThreadPoolExecutor(a.j) as ex:
        for (f, tries), (who, got) in zip(jobs, ex.map(run, jobs)):
            for t, m in zip(tries, got):
                want = table_move(f, *t)
                if (m == want or (want, m) == (0xC, 0xB)) and who == f: continue       # Dhalsim's 0Ch: only while they touch
                bad += 1
                state, b, side, far = t
                print('%s, %s, %s%s%s: move %s, not %02X' % (NAMES[f // 2][3:], ('crouching', 'standing', 'in the air')[state], BUTTONS[b][0],
                      ', near' if far < 100 else '', ', sideways' if side else '', 'none' if m is None else '%02X' % m, want))
    print('%d presses, %d wrong' % (len(every) * 8, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
