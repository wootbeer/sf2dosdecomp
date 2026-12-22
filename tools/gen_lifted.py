"""Write game/lifted.c, the table of the routines written in C, from the markers in game/*.c and game/regs/*.c.

  python3 tools/gen_lifted.py

A routine is marked on the line before its comment or definition, with its offset in the code segment
and how it returns (near, far or iret). fx: before it is for the AdLib's driver, sb: for the Sound Blaster's. Then nocheck if the rig cannot check it (it waits for a key),
skips if it may return to its caller's caller, and junk with what it leaves of no use to any caller: registers, cf, zf, or flags for both.
al_if_cf: al, when carry is set.
    // @lift 7F49 near
    void rand_next(void)
"""
import glob, os, re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MARK = re.compile(r'\s*//\s*@lift\s+(?:(fx|sb):)?([0-9A-Fa-f]{4})\s+(near|far|iret)(\s+nocheck)?(\s+skips)?(?:\s+junk((?:\s+\w+)+))?\s*$')
JUNK = {'ax': 1, 'ah': 0x800, 'al_if_cf': 0x1000, 'cx': 2, 'dx': 4, 'bx': 8, 'bp': 0x20, 'si': 0x40, 'di': 0x80, 'es': 0x100, 'cf': 0x200, 'zf': 0x400, 'flags': 0x600}
SEGS = {'fx': 1, 'sb': 2}
FUNC = re.compile(r'\s*void\s+(\w+)\s*\(\s*void\s*\)')


def main():
    rows = {}
    for path in sorted(glob.glob(os.path.join(ROOT, 'game', '*.c')) + glob.glob(os.path.join(ROOT, 'game', 'regs', '*.c'))):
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
            off = (m.group(1) and SEGS[m.group(1)] or 0) << 16 | int(m.group(2), 16)
            if off in rows:
                raise SystemExit('%s: %04X is already %s' % (where, off, rows[off][0]))
            rows[off] = (f.group(1), 'RET_' + m.group(3).upper() + (' | LIFT_NOCHECK' if m.group(4) else '') + (' | LIFT_SKIPS' if m.group(5) else ''),
                         sum(JUNK[j] for j in (m.group(6) or '').split()))
    out = ['/* lifted.c - made by tools/gen_lifted.py from the @lift markers. Do not edit. */', '#include "lift.h"', '']
    out += ['void %s(void);' % rows[o][0] for o in sorted(rows)]
    out += ['', 'const Lifted lifted[] = {']
    out += ['    { 0x%04X, %d, %s, "%s", %s, 0x%X },' % (o & 0xFFFF, o >> 16, rows[o][0], rows[o][0], rows[o][1], rows[o][2]) for o in sorted(rows)] or ['    { 0, 0, 0, 0, 0, 0 },']
    out += ['};', 'const int nlifted = %d;' % len(rows), '']
    p = os.path.join(ROOT, 'game', 'lifted.c')
    new = '\n'.join(out)
    if not os.path.exists(p) or open(p).read() != new:
        open(p, 'w').write(new)


if __name__ == '__main__':
    main()
