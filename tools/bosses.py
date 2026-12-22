"""Check the bosses as fighters (game/boss.h): in a V.S. fight, choose each of the four, press each of the six buttons
standing, crouching and in the air, throw, and do the special moves, facing both ways. The moves have to be these.

  python3 tools/bosses.py [--dir GAMEFILES] [-j JOBS]
"""
import argparse, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import sf2res

BUTTONS = [1, 2, 4, 8, 16, 32]                  # light, medium and heavy punch, and kick
# crouching, standing, in the air: a move for each button
MOVES = [('Balrog', 0x10, ['03 00 02 03 01 02', '0B 0C 08 0B 09 0A', '18 18 18 18 18 18'], [('dash', 'back', 0x34, 1), ('dash', 'back', 0x34, 32)]),
         ('Vega', 0x12, ['00 00 01 05 05 04', '08 08 08 10 10 10', '21 21 21 21 20 20'], [('dive', 'below', 0x34, 8)]),
         ('Sagat', 0x14, ['00 00 00 00 00 00', '09 09 08 12 11 10', '21 21 21 21 20 20'],
          [('high shot', 'roll', 0x34, 4), ('low shot', 'roll', 0x36, 8), ('uppercut', 'rise', 0x35, 2)]),
         ('M. Bison', 0x16, ['00 00 00 00 00 00', '08 08 09 10 10 10', '21 21 21 21 20 20'], [('burning dive', 'back', 0x34, 1), ('kick', 'back', 0x35, 16)])]
THROWS = (0x12, 0x16)
X_1, X_2, HEALTH_1, HEALTH_2, FIGHTER_1, MOVE = 0x3BA9, 0x3BCC, 0x3BBD, 0x3BE0, 0x1B5A + 0x37, 0x1B5A + 0x3D
STEP, BEGIN = 330, 2560
START = ['600 bosses 1', '620 tap enter', '+140 tap enter', '+140 tap enter', '+200 poke 2F0A 0', '+10 tap k', '+20 tap i', '+20 tap x', '+20 tap x', '+20 tap enter',
         '+10 poke 2F0A 8', '1370 tap right', '1390 tap right', '1410 tap right', '1430 tap right']
GO = ['1550 tap enter', '1760 tap enter', '%d pokew 2F15 8' % (BEGIN - 60)]     # player 2 does nothing


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dir', default=os.path.join(sf2res.ROOT, 'gamefiles'))
    ap.add_argument('-j', type=int, default=os.cpu_count() or 1)
    a = ap.parse_args()
    subprocess.run(['make', '-s', '-C', os.path.join(sf2res.ROOT, 'rig')], check=True)

    def run(job):
        n, tries = job
        name, f, _, _ = MOVES[n]
        s, fr = list(START), BEGIN
        s += (['1450 tap right'] if n & 1 else []) + (['1470 tap down'] if n & 2 else []) + GO
        for what, state, button, left, _ in tries:      # left: he faces left
            near = what == 'throw'
            x_1, x_2 = (450, 300) if left else (300, 450)
            if near: x_2 = x_1 + (-40 if left else 40)
            forwards, back = ('left', 'right') if left else ('right', 'left')
            place = lambda t: ['%d pokew %X %X' % (t, X_1, x_1), '%d pokew %X %X' % (t, X_2, x_2)]
            s += place(fr) + ['%d poke %X 64' % (fr, HEALTH_1), '%d poke %X 64' % (fr, HEALTH_2)]
            at = fr + 30
            if what == 'button':
                hold = {0: 'down', 2: 'up'}.get(state)
                at = fr + (42 if state == 2 else 30)
                if hold: s += ['%d down %s' % (fr + 10, hold), '%d up %s' % (at + (-8 if state == 2 else 15), hold)]
            elif near: s += place(at - 2) + ['%d down %s' % (at - 6, forwards), '%d up %s' % (at + 9, forwards)]
            elif state == 'back': at = fr + 170; s += ['%d down %s' % (fr + 10, back), '%d up %s' % (at - 8, back), '%d down %s' % (at - 8, forwards), '%d up %s' % (at + 9, forwards)]
            elif state == 'below': at = fr + 170; s += ['%d down down' % (fr + 10), '%d up down' % (at - 8), '%d down up' % (at - 8), '%d up up' % (at + 9)]
            else:
                seq = [('down', 1), (forwards, 1), ('down', 0)] if state == 'roll' else [(forwards, 1), (forwards, 0), ('down', 1), (forwards, 1)]
                s += ['%d %s %s' % (at - 6 * (len(seq) - i), 'down' if d else 'up', k) for i, (k, d) in enumerate(seq)] + ['%d up %s' % (at + 12, k) for k in (forwards, 'down')]
            s += ['%d six 1 %X' % (at, button), '%d six 1 0' % (at + 9)] + ['%d show %X' % (at + i, MOVE) for i in range(24)]
            fr += STEP
        s.append('%d show %X' % (fr, FIGHTER_1))
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, 's.txt')
            open(p, 'w').write('\n'.join(s) + '\n')
            r = subprocess.run([os.path.join(sf2res.ROOT, 'rig', 'rig'), a.dir, '-p', '-i', p, '-f', str(fr + 1)], stdout=subprocess.PIPE, text=True, errors='replace')
        shown = {}
        for line in r.stdout.splitlines():
            w = line.split()
            if len(w) == 3 and w[0].isdigit() and len(w[1]) == 4: shown.setdefault(int(w[1], 16), []).append((int(w[0]), int(w[2], 16)))
        got, fr = [], BEGIN
        for _ in tries:
            got.append([m for t, m in shown.get(MOVE, []) if fr <= t < fr + STEP and m < 0x38])
            fr += STEP
        return shown.get(FIGHTER_1, [(0, None)])[-1][1], got

    jobs = []
    for n, (name, f, rows, specials) in enumerate(MOVES):
        tries = [('button', state, BUTTONS[b], left, int(rows[state].split()[b], 16)) for left in (0, 1) for state in range(3) for b in range(6)]
        tries += [('throw', 1, 4, left, 0x2C) for left in (0, 1) if f in THROWS]
        tries += [(what, how, b, left, m) for what, how, m, b in specials for left in (0, 1)]
        jobs += [(n, tries[i:i + 5]) for i in range(0, len(tries), 5)]
    bad = total = 0
    with ThreadPoolExecutor(a.j) as ex:
        for (n, tries), (who, got) in zip(jobs, ex.map(run, jobs)):
            for t, m in zip(tries, got):
                total += 1
                if t[4] in m[:1] and who == MOVES[n][1]: continue
                bad += 1
                print('%s (%s), %s %s, button %d%s: %s, not %02X' % (MOVES[n][0], who, t[0], t[1], t[2], ', facing left' if t[3] else '', ' '.join('%02X' % x for x in m[:3]) or 'nothing', t[4]))
    print('%d moves, %d wrong' % (total, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
