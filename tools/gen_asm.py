"""Generate the NASM source of a game from its original executable, with the names of decomp/names.txt.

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


class Names:
    """decomp/names.txt: what everything is called. Its addresses are SF2.EXE's, moved here to where this build has them"""
    def __init__(self, g):
        self.g = g
        self.routines = {}        # address -> (name, the C's name or None, C file, note)
        self.variables = {}       # address in the data segment -> (size, name, note)
        self.words = set()        # those that are tables of words
        self.code_variables = {}  # the same in the code segment
        self.record_at = {}       # variable -> its record
        self.fields = {}          # instruction -> the record its address is in
        self.pointers = {}        # instruction -> 'variable', 'routine' or 'message' if its number is the address of one, or
                                  # what to write for it
        self.plain = set()        # instructions whose number is only a number
        section = key = None
        for l in open(os.path.join(ROOT, 'decomp', 'names.txt')):
            l = l.strip()
            if not l or l[0] == '#':
                continue
            if l[0] == '[':
                section, key = l[1:-1], None
                continue
            if l[-1] == ':':
                key = l[:-1]
                continue
            if section in ('fields', 'pointers', 'plain'):
                for a in l.split():
                    a = self.code(int(a, 16))
                    if a is None:
                        continue
                    if section == 'plain':
                        self.plain.add(a)
                    else:
                        (self.fields if section == 'fields' else self.pointers)[a] = key
                continue
            a, *w = l.split(None, 3)
            a = int(a, 16)
            if section == 'routines':
                a = self.code(a, True)
                name, file, note = w[0], w[1] if len(w) > 1 else '', w[2] if len(w) > 2 else ''
                name, _, ours = name.partition('=')
                self.routines[a] = name, ours, file.replace('-', ''), note
            elif section == 'records':
                self.record_at[a + g.get('data_moved', 0)] = w[0]
            elif section == 'variables':
                a += g.get('data_moved', 0)
                if w[0] == 'w':
                    self.words.add(a)
                self.variables[a] = 0 if w[0] == 'w' else int(w[0]), w[1], w[2] if len(w) > 2 else ''
            elif section == 'code variables':
                self.code_variables[self.code(a, True)] = int(w[0]), w[1], w[2] if len(w) > 2 else ''
        self.sorted = sorted(self.variables)
        self.records = {}         # record -> [(offset, field)]
        for l in open(os.path.join(ROOT, 'decomp', 'records.inc')):
            m = re.match(r'struc (\w+)(?:, (\w+))?', l)
            f = re.match(r'(\.\w+)\s+res([bwd]) (\d+)', l)
            if m:
                record, at = m[1], int(m[2] or '0', 0)
                self.records[record] = []
            elif f:
                self.records[record].append((at, f[1]))
                at += {'b': 1, 'w': 2, 'd': 4}[f[2]] * int(f[3])
            elif l.startswith('endstruc'):
                self.records[record].append((at, None))
        self.keys = {int(m[2], 16): m[1] for m in
                     re.finditer(r'(SC_\w+)\s+equ (\w+)', open(os.path.join(ROOT, 'decomp', 'records.inc')).read())}

    def code(self, a, start=False):
        """where this build has the code at a, or None where it differs"""
        for lo, hi, by in self.g.get('code_moved', [(0, 0x10000, 0)]):
            if lo <= a < hi:
                return a + by
        assert not start, 'nowhere: %04X' % a

    def field(self, record, at):
        """Player.health for 14h. None if it is past the end"""
        fields = self.records[record]
        if not fields[0][0] <= at < fields[-1][0]:
            return None
        o, name = max((f for f in fields if f[1] and f[0] <= at), key=lambda f: f[0])
        return '%s%s' % (record, name) + (' + %d' % (at - o) if at > o else '')

    def variable(self, at):
        """the variable at an address of the data segment, or its place in the one before"""
        i = bisect.bisect(self.sorted, at) - 1
        if i < 0:
            return None
        a = self.sorted[i]
        size, name, _ = self.variables[a]
        for r, record in self.record_at.items():
            if r < at < r + self.records[record][-1][0]:
                return '%s + %s' % (self.variables[r][1], self.field(record, at - r))
        if at == a:
            return name
        if name == 'key_state' and at - a in self.keys:
            return 'key_state + ' + self.keys[at - a]
        return '%s + %s' % (name, at - a if at - a < 10 else '0x%X' % (at - a)) if not size or at < a + size else None


class Gen:
    def __init__(self, g, u):
        self.names = Names(g)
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
        self.numbers = set()      # and of those a name does not suit: they keep their number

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
        """Routines, variables and tables have names. A place only jumped to is named after what it is for, and goes
        with the routine it is in: .loop is jumped back to, .done leaves, .next is any other"""
        code, data = self.segs[0].start, next(s for s in self.segs if s.name == 'data').start
        names = self.names
        real = {code + a: n[0] for a, n in names.routines.items() if n[0][0] != '.'}
        real.update({code + a: v[1] for a, v in names.code_variables.items() if v[1][0] != '.'})
        for a in names.variables:
            self.labels[data + a] = names.variables[a][1]
        dotted = {code + a: v[0] for a, v in names.routines.items() if v[0][0] == '.'}
        dotted.update({code + a: v[1] for a, v in names.code_variables.items() if v[1][0] == '.'})
        for a in list(real) + list(dotted):
            self.labels[a] = None
        owners = sorted(real)
        back = {seg.start + (t & 0xFFFF) for a, ins in self.code.items() for seg in (self.seg_of(a),)
                for kind, t in (branch_info(ins),) if kind in ('jmp', 'jcc') and seg.start + (t & 0xFFFF) <= a}
        inside = {}               # routine -> kind -> places
        self.owner = {}
        for a in sorted(self.labels):
            if a in real:
                self.labels[a] = real[a]
            elif self.labels[a] is None:
                if self.seg_of(a).start != code:
                    self.labels[a] = '%s_%04X' % (self.seg_of(a).name, a - self.seg_of(a).start)
                    continue
                self.owner[a] = real[owners[bisect.bisect(owners, a) - 1]]
                kind = dotted[a][1:] if a in dotted else 'loop' if a in back else 'done' if self.leaves(a) else 'next'
                inside.setdefault(self.owner[a], {}).setdefault(kind, []).append(a)
        for places in inside.values():
            for kind, at in places.items():
                for k, a in enumerate(at):
                    self.labels[a] = '.%s%s' % (kind, k + 1 if len(at) > 1 else '')

    def leaves(self, a):
        """from there it only restores registers and returns"""
        while a in self.code:
            ins = self.code[a]
            if ins.mnemonic in ('ret', 'retf', 'iret'):
                return True
            if ins.mnemonic not in ('pop', 'popf', 'popaw', 'clc', 'stc', 'sti'):
                return False
            a += ins.size
        return False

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
    def lab(self, lin, near=None):
        """the label at lin, as the code at `near` has to write it"""
        l = self.labels.get(lin)
        if l and l[0] == '.' and self.owner[lin] != near:
            return self.owner[lin] + l
        return l

    def named(self, ins, seg, txt):
        """its text with names for the numbers that are addresses"""
        a, b, i, names = ins.address, ins.bytes, 0, self.names
        if seg is not self.segs[0] or seg.start + a in self.numbers:
            return txt
        prefix = None
        while b[i] in PREFIX:
            prefix = PREFIX[b[i]] if b[i] in (0x26, 0x2E, 0x36, 0x3E) else prefix
            i += 1
        op = b[i]
        m = re.search(r'\[(?:[cdes]s:)?(?:(?:word|byte) )?([^\]]*)\]', txt)
        if m and a not in names.plain and prefix in (None, 'ds', 'cs'):
            disp = size = None
            if op in (0xA0, 0xA1, 0xA2, 0xA3):
                disp, size = struct.unpack_from('<H', b, i + 1)[0], 0
            elif b[i + 1] >> 6 == 0 and b[i + 1] & 7 == 6:
                disp, size = struct.unpack_from('<H', b, i + 2)[0], 0
            elif b[i + 1] >> 6 == 1:
                disp, size = b[i + 2], 1
            elif b[i + 1] >> 6 == 2:
                disp, size = struct.unpack_from('<H', b, i + 2)[0], 2
            new = None
            if size == 1 and disp < 0x80 and disp and prefix != 'cs':
                if a in names.fields:
                    new = names.field(names.fields[a], disp)
                    if not new and names.fields[a] in ('Shot', 'Fighter', 'Star'):
                        new = names.field('Object', disp)
            elif size in (0, 2) and prefix == 'cs':
                for v, (n, name, _) in names.code_variables.items():
                    if v == disp and name[0] == '.':
                        new = self.lab(v, self.now)
                    elif v <= disp < v + max(n, 1) or name == 'dump_words' and v <= disp < 0x4E6:
                        new = name + (' + %d' % (disp - v) if disp > v else '')
                data = next(x.start for x in self.segs if x.name == 'data')
                if disp in names.routines:
                    new = names.routines[disp][0]
                elif disp >= data:       # a variable, by way of the wrong segment
                    new = '%s + SEG_DATA * 16' % names.variable(disp - data)
                elif not new:           # a number inside an instruction, that is filled in
                    at = next((x for x in range(disp - 1, disp - 6, -1) if x in self.code), None)
                    if at in self.labels and at + self.code[at].size > disp:
                        new = '%s + %d' % (self.lab(at, self.now), disp - at)
            elif size in (0, 2):
                new = names.variable(disp)
            if new:
                inside = re.sub(r'(^|\+ |- )(0x[0-9a-f]+|\d+)$', lambda x: (x[1] if x[1] != '- ' else '+ ') + new, m[1])
                txt = txt[:m.start(1)] + inside + txt[m.end(1):]
        kind = names.pointers.get(a)
        m = re.search(r'(, (?:word |byte )?)(0x[0-9a-f]+)$', txt)
        if kind and m:
            v = int(m[2], 16)
            if kind == 'message':
                return '  ; '.join(x for x in (txt, self.message_text(v)) if x and x.isascii() and x.isprintable())
            new = names.variable(v) if kind == 'variable' else kind if kind != 'routine' else \
                self.lab(seg.start + v, self.now)
            if new:
                txt = txt[:m.start(2)] + new
        return txt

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
            tgt = self.lab(tl, self.now) or '0x%04X' % (t & 0xFFFF)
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
            data = next(x.start for x in self.segs if x.name == 'data')
            v = self.names.variables.get(s * 16 + o - data)
            return '%s %s:%s' % ('call' if kind == 'farcall' else 'jmp', segtxt, lt or '0x%04X' % o) + \
                ('  ; ' + v[1] if v else '')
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

    def heading(self, a, l):
        """a label, with its address and what it is"""
        s = self.seg_of(a)
        note = ''
        if s.name == 'code' and a - s.start in self.names.routines:
            _, ours, file, note = self.names.routines[a - s.start]
            note = ': '.join(x for x in (file, ours) if x) + (', ' if file and note else '') + note
        elif s.name in ('code', 'data'):
            v = (self.names.variables if s.name == 'data' else self.names.code_variables).get(a - s.start)
            note = v[2] if v else ''
        if l[0] == '.' and not note:
            return l + ':'
        return ('%-31s ; %04X  %s' % (l + ':', a - s.start, note)).rstrip()

    def emit(self, path):
        out = []
        self.now = None           # the routine being written
        self.line_addr = {}
        self.has_name = set()
        g = self.g
        out.append('; %s\n; Generated by tools/gen_asm.py from your copy of the game. Never committed.\n' % g['title'])
        out.append('%include "masm.inc"\n%include "records.inc"\n')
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
                l = self.labels.get(a)
                if l:
                    if l[0] != '.' and s.name == 'code':
                        self.now = l
                        out.append('')
                    out.append(self.heading(a, self.lab(a, self.now)))
                if a in self.code and a not in self.force_db:
                    ins = self.code[a]
                    txt = self.operand_text(ins, s)
                    raw = txt
                    if txt is not None:
                        txt = self.named(ins, s, txt)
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
                    if txt != raw:
                        self.has_name.add(a)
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
                v = self.names.variables.get(a - s.start) if s.name == 'data' else None
                if v and v[0] in (2, 4) and e - a >= v[0]:
                    out.append('        d%s 0x%0*X' % ('w' if v[0] == 2 else 'd', v[0] * 2,
                                                      int.from_bytes(self.image[a:a + v[0]], 'little')))
                    a += v[0]
                if v and a - s.start in self.names.words:
                    n = (e - a) // 2
                    w = struct.unpack_from('<%dH' % n, self.image, a)
                    for k in range(0, n, 8):
                        out.append('        dw ' + ', '.join('0x%04X' % x for x in w[k:k + 8]))
                    a += 2 * n
                if a < e:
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
        return off, self.message_text(off)

    def message_text(self, off):
        t = next(s for s in self.segs if s.name == 'errors').start + off
        return self.image[t:self.image.index(b'$', t)].decode('ascii', 'replace').strip().replace('\r\n', ' ')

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
            if any(a in gen.has_name and a not in gen.numbers for a in bad):
                gen.numbers.update(a for a in bad if a in gen.has_name)
                continue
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
        if cand in gen.has_name and cand not in gen.numbers:
            print('  pass %d: %X differs with a name, %s %s' % (it + 1, bad, gen.code[cand].mnemonic, gen.code[cand].op_str))
            gen.numbers.add(cand)
            continue
        if cand in gen.force_db:
            raise SystemExit('cannot match at %X' % bad)
        print('  pass %d: %X differs, %s %s -> bytes' % (it + 1, bad, gen.code[cand].mnemonic, gen.code[cand].op_str))
        gen.force_db.add(cand)
    raise SystemExit('gave up')


if __name__ == '__main__':
    main()
