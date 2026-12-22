"""Generate the first, mechanical NASM source of a game from its original executable.

  python3 tools/gen_asm.py sf2|sf2old [path/to/EXE]

Writes decomp/<EXE>.ASM. It is not kept in the repo (it is the game's own code):
tools/build.py runs this when the file is missing. The output is assembled and compared with the original image; anything NASM
would encode differently is written with a macro from decomp/masm.inc or as bytes.
"""
import bisect, os, re, struct, subprocess, sys, tempfile
from capstone import Cs, CS_ARCH_X86, CS_MODE_16
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mz, games

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
md = Cs(CS_ARCH_X86, CS_MODE_16)
md.detail = False

REG16 = ['ax', 'cx', 'dx', 'bx', 'sp', 'bp', 'si', 'di']
REG8 = ['al', 'cl', 'dl', 'bl', 'ah', 'ch', 'dh', 'bh']
RR_OPS = {0x02: 'add', 0x0A: 'or', 0x12: 'adc', 0x1A: 'sbb', 0x22: 'and', 0x2A: 'sub',
          0x32: 'xor', 0x3A: 'cmp', 0x8A: 'mov'}
PREFIX = {0x26: 'es', 0x2E: 'cs', 0x36: 'ss', 0x3E: 'ds', 0xF2: 'repne', 0xF3: 'rep', 0xF0: 'lock'}
STRING_OPS = {'movsb', 'movsw', 'cmpsb', 'cmpsw', 'stosb', 'stosw', 'lodsb', 'lodsw', 'scasb', 'scasw',
              'insb', 'insw', 'outsb', 'outsw'}
JCC = {'je': 'jz', 'jne': 'jnz', 'jb': 'jc', 'jae': 'jnc'}


class Seg:
    def __init__(self, name, para, end, code):
        self.name, self.para, self.end, self.code = name, para, end, code
        self.start = para * 16         # what its offsets count from
        self.first = self.start         # its first byte


def decode(image, addr, seg):
    """One instruction at linear addr, or None."""
    for ins in md.disasm(image[addr:addr + 16], addr - seg.start):
        return ins
    return None


def branch_info(ins):
    """(kind, target) kind: 'jmp','jcc','call','far' or None. target is an offset in the segment."""
    b = ins.bytes
    op = b[0]
    if op in (0xE8,):
        return 'call', int(ins.op_str, 16)
    if op in (0xE9, 0xEB):
        return 'jmp', int(ins.op_str, 16)
    if 0x70 <= op <= 0x7F or op in (0xE0, 0xE1, 0xE2, 0xE3):
        return 'jcc', int(ins.op_str, 16)
    if op in (0x9A, 0xEA):
        o, s = struct.unpack('<HH', b[1:5])
        return ('farcall' if op == 0x9A else 'farjmp'), (s, o)
    return None, None


def ends_flow(ins):
    op = ins.bytes[0]
    return op in (0xC3, 0xC2, 0xCB, 0xCA, 0xCF, 0xE9, 0xEB, 0xEA) or \
        (op == 0xFF and ((ins.bytes[1] >> 3) & 7) in (4, 5))


class Gen:
    def __init__(self, g, u):
        self.g, self.u, self.image = g, u, u.image
        self.segs = [Seg(*s) for s in g['segments']]
        for prev, s in zip(self.segs, self.segs[1:]):
            s.first = max(s.start, prev.end)
        self.code = {}            # linear -> ins
        self.labels = {}          # linear -> name
        self.resources = []
        self.calls = set()
        self.pointed = []         # routines only reached through pointers in data
        self.tables = {}          # linear -> count of words (code pointer tables)
        self.reloc_sites = {s * 16 + o for o, s in u.relocs}
        self.messages = set()     # linear addresses of the message words after calls of the fatal routine
        self.data = set()         # bytes of the code segment that are not code
        for lo, hi in g.get('code_data', []):
            self.data.update(range(lo, hi))
        for name, off, n, step in g.get('tables', []):
            if name == 'code':
                self.data.update(range(off, off + n * step))
        self.force_db = set()     # linear addresses of instructions written as bytes

    def load_names(self, path):
        """The resources' names, from INDEX.SF2, for the comments: resource n is index FFFFh - n."""
        d = open(path, 'rb').read()
        self.resources = [d[i + 6:i + 17].decode('ascii').rstrip() for i in range(0x80, len(d), 17)]

    def seg_of(self, lin):
        for s in self.segs:
            if s.first <= lin < s.end:
                return s
        return None

    def trace(self, entries):
        work = list(entries)
        while work:
            seg, off = work.pop()
            a = seg.start + off
            while True:
                if a in self.code or a in self.data or not (seg.start <= a < seg.end):
                    break
                ins = decode(self.image, a, seg)
                if ins is None:
                    break
                # do not run into already traced code mid-instruction
                if any(x in self.code for x in range(a + 1, a + ins.size)):
                    break
                self.code[a] = ins
                kind, t = branch_info(ins)
                if kind in ('jmp', 'jcc', 'call'):
                    tl = seg.start + (t & 0xFFFF)
                    self.labels.setdefault(tl, None)
                    if kind == 'call':
                        self.calls.add(tl)
                    work.append((seg, t & 0xFFFF))
                    if kind == 'call' and tl == self.g.get('fatal'):
                        self.messages.add(a + ins.size)
                        self.data.update((a + ins.size, a + ins.size + 1))
                        break
                elif kind in ('farcall', 'farjmp'):
                    s, o = t
                    ts = [x for x in self.segs if x.para == s]
                    if ts:
                        self.labels.setdefault(ts[0].start + o, None)
                        self.calls.add(ts[0].start + o)
                        work.append((ts[0], o))
                if ends_flow(ins):
                    break
                a += ins.size

    def name_labels(self):
        for a in sorted(self.labels):
            s = self.seg_of(a)
            off = a - s.start
            pre = 'sub' if a in self.calls else 'loc'
            if a not in self.code and not any(a in self.tables for _ in [0]):
                pre = 'data' if a not in self.code else pre
            self.labels[a] = '%s_%s%04X' % (pre, s.name + '_' if len(self.segs) > 1 else '', off)
        for sn, o in self.g['entries'][:1]:
            self.labels[[x for x in self.segs if x.name == sn][0].start + o] = 'start'
        # A routine that can stop with an error is named by its own message: "_resLoad: Nil ID."
        # Those are the original source's names (they start with _).
        starts = sorted(self.calls)
        taken = set()
        for m in sorted(self.messages):
            name = re.match(r'(_\w+):', self.message(m)[1])
            if name and name[1] not in taken:
                taken.add(name[1])
                self.labels[starts[bisect.bisect(starts, m) - 1]] = name[1]
        self.labels[self.g['fatal']] = 'fatal'
        for a, n in self.g.get('names', {}).items():
            self.labels[a] = n

    def find_tables(self):
        """The word tables of routines listed in games.py ('tables')."""
        for name, off, n, step in self.g.get('tables', []):
            seg = next(s for s in self.segs if s.name == name)
            code = self.segs[0]
            for k in range(n):
                t = seg.start + off + k * step
                v = struct.unpack_from('<H', self.image, t)[0]
                self.tables[t] = 1
                self.labels.setdefault(code.start + v, None)
                self.calls.add(code.start + v)
                self.trace([(code, v)])
            self.labels.setdefault(seg.start + off, None)

    def fill_gaps(self):
        """What is left between the traced code, the tables and the variables is code too, reached
        only through pointers kept in data (object handlers, menu lines, interrupt vectors): it is
        traced from its start."""
        seg = self.segs[0]
        while True:
            covered = set(self.data)
            for a, ins in self.code.items():
                covered.update(range(a, a + ins.size))
            gap = next((a for a in range(seg.start, seg.end) if a not in covered), None)
            if gap is None:
                return
            self.labels.setdefault(gap, None)
            self.calls.add(gap)
            self.pointed.append(gap)
            self.trace([(seg, gap - seg.start)])
            if gap not in self.code:
                raise SystemExit('not code: %04X' % gap)

    # ---------- output ----------
    def lab(self, lin):
        return self.labels.get(lin)

    def operand_text(self, ins, seg):
        b = ins.bytes
        i = 0
        prefixes = []
        while b[i] in PREFIX:
            prefixes.append(PREFIX[b[i]]); i += 1
        op = b[i]
        m = ins.mnemonic.replace('notrack ', '')
        a = seg.start + ins.address
        kind, t = branch_info(ins)
        if kind in ('jmp', 'jcc', 'call') and not prefixes:
            tl = seg.start + (t & 0xFFFF)
            tgt = self.lab(tl) or '0x%04X' % (t & 0xFFFF)
            m = JCC.get(m, m)
            if op == 0xEB:
                return 'jmp short %s' % tgt
            if op == 0xE9:
                return 'jmp near %s' % tgt
            if kind == 'jcc':
                return '%s short %s' % (m, tgt) if op < 0xE0 else '%s %s' % (m, tgt)
            return 'call %s' % tgt
        if kind in ('farcall', 'farjmp') and not prefixes:
            s, o = t
            ts = [x for x in self.segs if x.para == s]
            lt = self.lab(ts[0].start + o) if ts else None
            segtxt = self.segname(s) if (a + 3) in self.reloc_sites else '0x%04X' % s
            return '%s %s:%s' % ('call' if kind == 'farcall' else 'jmp', segtxt, lt or '0x%04X' % o)
        # reg,reg in the MASM direction
        if (op & 0xFE) in RR_OPS and len(b) == i + 2 and b[i + 1] >> 6 == 3 and not prefixes:
            regs = REG16 if op & 1 else REG8
            r = regs[(b[i + 1] >> 3) & 7]; rm = regs[b[i + 1] & 7]
            return '%s_r %s, %s' % (RR_OPS[op & 0xFE], r, rm)
        if op in (0x86, 0x87) and len(b) == i + 2 and b[i + 1] >> 6 == 3 and not prefixes:
            regs = REG16 if op & 1 else REG8
            return 'xchg_r %s, %s' % (regs[(b[i + 1] >> 3) & 7], regs[b[i + 1] & 7])
        if m in STRING_OPS or m.startswith('rep') and m.split()[-1] in STRING_OPS:
            base = m.split()[-1]
            return ' '.join(prefixes + [base])
        if op == 0x98 and len(b) == i + 1:
            return 'cbw'
        if op == 0x99 and len(b) == i + 1:
            return 'cwd'
        s = ins.op_str
        s = s.replace(' ptr ', ' ').replace('ptr ', '')
        s = re.sub(r'\b([cdes]s):\[', r'[\1:', s)
        m = JCC.get(m, m)
        if m in ('lcall', 'ljmp'):
            m = m[1:]
            s = s.replace('[', 'far [') if 'far' not in s else s
        if m == 'retf' or m == 'ret':
            return (m + ' ' + s).strip()
        # immediate size for group-1 ops: 83 (sign-extended byte) vs 81
        if op in (0x81, 0x83):
            parts = s.split(', ')
            parts[-1] = ('byte ' if op == 0x83 else 'word ') + parts[-1]
            s = ', '.join(parts)
        # keep the displacement size the original used ([bx+0000h] and the like)
        if '[' in s and op not in (0xA0, 0xA1, 0xA2, 0xA3) and len(b) > i + 1:
            mod = b[i + 1] >> 6
            rm = b[i + 1] & 7
            if mod == 2:
                disp = struct.unpack('<h', b[i + 2:i + 4])[0]
                if -128 <= disp <= 127:
                    s = s.replace('[', '[word ', 1)
                    if not re.search(r'[+-] ?0x[0-9a-f]+\]|[+-] ?\d+\]', s):
                        s = s.replace(']', ' + 0]', 1)
            elif mod == 1 and b[i + 2] == 0 and rm != 6:
                s = s.replace('[', '[byte ', 1).replace(']', ' + 0]', 1)
        if op in (0xD0, 0xD1) and ',' not in s:
            s += ', 1'
        txt = (m + ' ' + s).strip()
        # prefixes capstone folded into the operand are back in the text; others go in front
        extra = [p for p in prefixes if not (p in ('es', 'cs', 'ss', 'ds') and '[' + p + ':' in txt)]
        if 'rep' in extra or 'repne' in extra or 'lock' in extra:
            return None
        if extra:
            return None
        return txt

    def segname(self, para):
        for s in self.segs:
            if s.para == para:
                return 'SEG_' + s.name.upper()
        return '0x%04X' % para

    def emit(self, path):
        out = []
        self.line_addr = {}
        g = self.g
        out.append('; %s\n; Generated by tools/gen_asm.py from your copy of the game. Never committed.\n' % g['title'])
        out.append('%include "masm.inc"\n')
        for s in self.segs:
            out.append('SEG_%s equ 0x%04X' % (s.name.upper(), s.para))
        out.append('')
        relocs = 0
        mark = []                 # (index in out, address) of each instruction
        for s in self.segs:
            out.append('\nsection %s start=0x%X vstart=0x%X' % (s.name, s.first, s.first - s.start))
            out.append('%%define CURSEG SEG_%s\n' % s.name.upper())
            a = s.first
            while a < s.end:
                l = self.lab(a)
                if l:
                    if a in self.calls and a in self.code:
                        out.append('')
                    out.append('%s:' % l)
                if a in self.code and a not in self.force_db:
                    ins = self.code[a]
                    txt = self.operand_text(ins, s)
                    rel = [r for r in range(a, a + ins.size) if r in self.reloc_sites]
                    if txt is not None and rel:
                        # relocated words in operands: name the segment
                        for r in rel:
                            v = struct.unpack('<H', self.image[r:r + 2])[0]
                            if r + 2 != a + ins.size and not ins.bytes[0] in (0x9A, 0xEA):
                                txt = None
                            elif ins.bytes[0] not in (0x9A, 0xEA):
                                txt = re.sub(r'0x%x\b' % v if v else r'\b0\b(?!x)', self.segname(v), txt, count=0) if txt else None
                                if txt and self.segname(v) not in txt:
                                    txt = None
                    if txt is None:
                        txt = 'db ' + ', '.join('0x%02X' % x for x in ins.bytes) + '  ; ' + ins.mnemonic + ' ' + ins.op_str
                    m = re.match(r'mov \w\w, 0x(f[1-3][0-9a-f]{2})$', txt)
                    if m and 0xFFFF - int(m[1], 16) < len(self.resources):
                        txt += '  ; ' + self.resources[0xFFFF - int(m[1], 16)]
                    mark.append((len(out), a))
                    out.append('        %s' % txt)
                    for r in rel:
                        out.append('        RELOC %d' % (a + ins.size - r))
                        relocs += 1
                    a += ins.size
                    continue
                # data: up to the next label, code or reloc
                if a in self.tables:
                    for k in range(self.tables[a]):
                        v = struct.unpack('<H', self.image[a:a + 2])[0]
                        out.append('        dw %s' % (self.lab(self.segs[0].start + v) or '0x%04X' % v))
                        a += 2
                    continue
                if a in self.messages:
                    out.append('        dw 0x%04X  ; %s' % self.message(a))
                    a += 2
                    continue
                if a in self.reloc_sites:
                    v = struct.unpack('<H', self.image[a:a + 2])[0]
                    out.append('        dw %s' % self.segname(v))
                    out.append('        RELOC 2')
                    relocs += 1
                    a += 2
                    continue
                if self.image[a] == 0x90 and (a - 2) in self.code and self.code[a - 2].bytes[0] == 0xEB:
                    out.append('        nop')
                    a += 1
                    continue
                e = a + 1
                while e < s.end and e not in self.code and e not in self.labels and e not in self.reloc_sites \
                        and e not in self.messages \
                        and e not in self.tables:
                    e += 1
                out.extend(self.data_lines(a, e))
                a = e
        out.append('\nsection relocs follows=%s align=1 vstart=0' % self.segs[-1].name)
        out.append('        RELOC_TABLE\n')
        line, k = 1, 0
        for i, a in mark:
            while k < i:
                line += out[k].count('\n') + 1
                k += 1
            self.line_addr[line] = a
        open(path, 'w').write('\n'.join(out) + '\n')
        return relocs

    def message(self, a):
        """(offset, text) of the message word at a"""
        off = struct.unpack_from('<H', self.image, a)[0]
        t = next(s for s in self.segs if s.name == 'errors').start + off
        return off, self.image[t:self.image.index(b'$', t)].decode('ascii', 'replace').strip().replace('\r\n', ' ')

    def data_lines(self, a, e):
        d = self.image[a:e]
        lines = []
        # long zero runs
        i = 0
        while i < len(d):
            j = i
            while j < len(d) and d[j] == d[i]:
                j += 1
            if j - i >= 16:
                lines.append('        times %d db 0x%02X' % (j - i, d[i]))
                i = j
                continue
            # printable string?
            j = i
            while j < len(d) and 0x20 <= d[j] < 0x7F and d[j] not in (0x22,) and j - i < 64:
                j += 1
            if j - i >= 4:
                lines.append('        db "%s"' % d[i:j].decode('ascii'))
                i = j
                continue
            k = i
            row = []
            while k < len(d) and len(row) < 16:
                jj = k
                while jj < len(d) and d[jj] == d[k]:
                    jj += 1
                if jj - k >= 16 and row:
                    break
                if row and k - i >= 0 and 0x20 <= d[k] < 0x7F and d[k] != 0x22 and \
                        all(0x20 <= x < 0x7F and x != 0x22 for x in d[k:k + 4]) and len(d[k:k + 4]) == 4:
                    break
                row.append(d[k]); k += 1
            lines.append('        db ' + ', '.join('0x%02X' % x for x in row))
            i = k
        return lines


def assemble(src, workdir):
    out = os.path.join(workdir, 'out.bin')
    r = subprocess.run(['nasm', '-f', 'bin', '-O0', '-o', out, src], capture_output=True, text=True,
                       cwd=os.path.dirname(src))
    if r.returncode:
        lines = [int(m) for m in re.findall(r'\.ASM:(\d+): error', r.stderr)]
        if not lines:
            raise SystemExit(r.stderr[:4000])
        return lines
    return open(out, 'rb').read()


def main():
    game = sys.argv[1]
    g = games.GAMES[game]
    exe = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'gamefiles', g['exe'])
    u = mz.Exe(open(exe, 'rb').read())
    gen = Gen(g, u)
    folder = os.path.dirname(os.path.abspath(exe))
    for f in os.listdir(folder):
        if f.lower() == 'index.sf2':
            gen.load_names(os.path.join(folder, f))
    segs = {s.name: s for s in gen.segs}
    gen.trace([(segs[s], o) for s, o in g['entries']])
    gen.find_tables()
    gen.fill_gaps()
    gen.name_labels()
    path = os.path.join(ROOT, 'decomp', g['asm'])
    tmp = tempfile.mkdtemp()
    for it in range(200):
        n = gen.emit(path)
        img = assemble(path, tmp)
        if isinstance(img, list):
            bad = [gen.line_addr[l] for l in img if l in gen.line_addr]
            if not bad:
                raise SystemExit('error outside instructions: %s' % img[:5])
            for a in bad:
                print('  pass %d: %s %s -> bytes (nasm error)' % (it + 1, gen.code[a].mnemonic, gen.code[a].op_str))
            gen.force_db.update(bad)
            continue
        body = img[:len(u.image)]
        bad = next((i for i in range(min(len(body), len(u.image))) if body[i] != u.image[i]), None)
        if bad is None and len(body) == len(u.image):
            print('%s: identical after %d passes, %d instructions, %d relocations' % (
                game, it + 1, len(gen.code), n))
            return
        if bad is None:
            bad = min(len(body), len(u.image)) - 1
        # write the instruction at (or before) the first difference as bytes
        cand = max(a for a in gen.code if a <= bad)
        if cand in gen.force_db:
            raise SystemExit('cannot match at %X' % bad)
        print('  pass %d: %X differs, %s %s -> bytes' % (it + 1, bad, gen.code[cand].mnemonic, gen.code[cand].op_str))
        gen.force_db.add(cand)
    raise SystemExit('gave up')


if __name__ == '__main__':
    main()
