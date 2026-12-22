"""Write game/lifted.c, the table of the routines written in C, from the markers in game/*.c.

  python3 tools/gen_lifted.py

A routine is marked on the line before its comment or definition, with its offset in the code segment
and how it returns (near, far or iret), and nocheck if the rig cannot check it (it waits for a key):
    // @lift 7F49 near
    void rand_next(void)
"""
import glob, os, re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MARK = re.compile(r'\s*//\s*@lift\s+([0-9A-Fa-f]{4})\s+(near|far|iret)(\s+nocheck)?\s*$')
FUNC = re.compile(r'\s*void\s+(\w+)\s*\(\s*void\s*\)')


def main():
    rows = {}
    for path in sorted(glob.glob(os.path.join(ROOT, 'game', '*.c'))):
        if os.path.basename(path) == 'lifted.c':
            continue
        lines = open(path, encoding='utf-8').read().split('\n')
        for i, line in enumerate(lines):
            if not re.match(r'\s*//\s*@lift\b', line):
                continue
            where = '%s:%d' % (path, i + 1)
            m = MARK.match(line)
            if not m:
                raise SystemExit(where + ': bad @lift marker')
            f = next(filter(None, map(FUNC.match, lines[i + 1:i + 12])), None)
            if not f:
                raise SystemExit(where + ': no function after the marker')
            off = int(m.group(1), 16)
            if off in rows:
                raise SystemExit('%s: %04X is already %s' % (where, off, rows[off][0]))
            rows[off] = (f.group(1), 'RET_' + m.group(2).upper() + (' | LIFT_NOCHECK' if m.group(3) else ''))
    out = ['/* lifted.c - made by tools/gen_lifted.py from the @lift markers. Do not edit. */', '#include "lift.h"', '']
    out += ['void %s(void);' % rows[o][0] for o in sorted(rows)]
    out += ['', 'const Lifted lifted[] = {']
    out += ['    { 0x%04X, %s, "%s", %s },' % (o, rows[o][0], rows[o][0], rows[o][1]) for o in sorted(rows)] or ['    { 0, 0, 0, 0 },']
    out += ['};', 'const int nlifted = %d;' % len(rows), '']
    p = os.path.join(ROOT, 'game', 'lifted.c')
    new = '\n'.join(out)
    if not os.path.exists(p) or open(p).read() != new:
        open(p, 'w').write(new)


if __name__ == '__main__':
    main()
