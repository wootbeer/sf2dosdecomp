"""The game's resource files: list, extract and check.

  python3 tools/sf2res.py list    [--dir GAMEFILES] [PREFIX...]
  python3 tools/sf2res.py extract [--dir GAMEFILES] [--out extracted] [PREFIX...]
  python3 tools/sf2res.py png     [--dir GAMEFILES] [--out extracted] [--times N] [PREFIX...]
  python3 tools/sf2res.py check   [--dir GAMEFILES]

png writes the sprites, the stages and the palettes as pictures (sprites with colour 0 clear), in png/. Changed ones
can be used in the port: see My Pictures in README.md. --times 2, 3 or 4 makes the sprites and stages so many times as wide
and high, to draw on with more detail.

INDEX.SF2 names every resource and says where it is. The format is in docs/FORMATS.md.
"""
import collections, os, re, struct, sys, zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
Entry = collections.namedtuple('Entry', 'name file method offset size')


def unpack(data):
    """Method 3: a word with the unpacked size, then LZW codes, lowest bit first. Codes start at
    9 bits. Code 100h is followed by 2 bits: 0 makes the codes a bit wider, 1 starts over, 2 ends."""
    want = struct.unpack_from('<H', data)[0]
    src = data[2:]
    pos = 0
    out = bytearray()

    def bits(n):
        nonlocal pos
        v = int.from_bytes(src[pos >> 3:(pos >> 3) + 4], 'little') >> (pos & 7) & ((1 << n) - 1)
        if pos + n > len(src) * 8:
            raise ValueError('ran past the end')
        pos += n
        return v

    while True:                                 # once per dictionary
        width = 9
        out.append(bits(9) & 0xFF)
        table = {}
        code_next = 0x101
        start, length = len(out) - 1, 1         # the string before
        restart = False
        while not restart:
            c = bits(width)
            if c == 0x100:
                k = bits(2)
                if k == 0:
                    width += 1
                elif k == 1:
                    restart = True
                else:
                    if len(out) != want:
                        raise ValueError('unpacked to %d bytes, not %d' % (len(out), want))
                    return bytes(out)
                continue
            table[code_next] = (start, length + 1)
            code_next += 1
            here = len(out)
            if c < 0x100:
                out.append(c)
                start, length = here, 1
            else:
                s, n = table[c]
                for i in range(n):              # may read what it is writing
                    out.append(out[s + i])
                start, length = here, n


def sprite(d):
    """(width, height, a byte per pixel) of an unpacked spr: the width and height, then rows of 4-bit
    pixels, left one first, where a zero byte is followed by how many zero bytes it stands for."""
    w, h = d[0], d[1]
    out = bytearray()
    i = 2
    while i < len(d):
        if d[i] == 0:
            out += bytes(d[i + 1] * 2)
            i += 2
        else:
            out += bytes((d[i] >> 4, d[i] & 15))
            i += 1
    if len(out) != w * h:
        raise ValueError('%d pixels, not %d x %d' % (len(out), w, h))
    return w, h, bytes(out)


def rgb(pal):
    """VGA's 6-bit colours as 8-bit ones"""
    return bytes((c & 63) * 255 // 63 for c in pal)


def write_png(path, w, h, pixels, colours, clear=None):
    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    rows = b''.join(b'\0' + pixels[y * w:y * w + w] for y in range(h))
    out = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 3, 0, 0, 0)) + chunk(b'PLTE', colours)
    if clear is not None:
        out += chunk(b'tRNS', bytes(0 if i == clear else 255 for i in range(clear + 1)))
    open(path, 'wb').write(out + chunk(b'IDAT', zlib.compress(rows, 6)) + chunk(b'IEND', b''))


class Resources:
    def __init__(self, folder):
        self.folder = folder
        self.files = {f.lower(): os.path.join(folder, f) for f in os.listdir(folder)}
        d = self.read('index.sf2')
        self.names = [d[i * 16:i * 16 + 16].split(b'\0')[0].decode('ascii') for i in range(8)]
        self.names = [n for n in self.names if n]
        self.entries = []
        for i in range(0x80, len(d), 17):
            kind, lo, hi, size = struct.unpack_from('<BHBH', d, i)
            self.entries.append(Entry(d[i + 6:i + 17].decode('ascii').rstrip(), kind >> 4, kind & 15,
                                      hi << 16 | lo, size))
        self.by_name = {e.name: e for e in self.entries}
        self.data = {}

    def read(self, name):
        with open(self.files[name.lower()], 'rb') as f:
            return f.read()

    def raw(self, e):
        n = self.names[e.file]
        if n not in self.data:
            self.data[n] = self.read(n)
        return self.data[n][e.offset:e.offset + e.size]

    def load(self, name):
        e = self.by_name[name] if isinstance(name, str) else name
        d = self.raw(e)
        if e.method == 0:
            return d
        if e.method == 3:
            return unpack(d)
        raise ValueError('%s: method %d' % (e.name, e.method))


    def sprite_palette(self, name):
        """a sprite's own 16 colours where there are some, else the general ones"""
        for n in ['pal' + name[3:7] + 'T001', 'pal' + name[3:], 'pal' + name[3:10] + '0', 'palGENERAL']:
            if n in self.by_name:
                return rgb(self.load(n)[:48])

    def stage(self, name):
        """(width, height, pixels, colours) of a stage, like USA1: strips 64 wide, the top 176 high and
        the floor 56, side by side. Its palette is the last colours of the 256."""
        n = 0
        while 'lin%sTOP%d' % (name, n) in self.by_name:
            n += 1
        rows = []
        for part, h in (('TOP', 176), ('BOT', 56)):
            strips = [self.load('lin%s%s%d' % (name, part, i)) for i in range(n)]
            rows += [s[y * 64:y * 64 + 64] for y in range(h) for s in strips]
        pal = rgb(self.load('pal%sTOP0' % name))
        return n * 64, 232, b''.join(rows), bytes(768 - len(pal)) + pal


def enlarged(w, h, pixels, n):
    rows = [bytes(p for p in pixels[y * w:y * w + w] for _ in range(n)) for y in range(h)]
    return w * n, h * n, b''.join(row for row in rows for _ in range(n))


def pictures(r, pick, out, times):
    done = 0
    os.makedirs(out, exist_ok=True)
    stages = sorted({m[1] for e in pick for m in [re.match(r'lin(\w+)TOP0$', e.name)] if m})
    for name in stages:
        w, h, px, pal = r.stage(name)
        write_png(os.path.join(out, 'stage%s.png' % name), *enlarged(w, h, px, times), pal)
        done += 1
    for e in pick:
        if e.name.startswith('spr'):
            w, h, px = sprite(r.load(e))
            if w and h:
                write_png(os.path.join(out, e.name + '.png'), *enlarged(w, h, px, times), r.sprite_palette(e.name), clear=0)
                done += 1
        elif e.name.startswith('pal'):
            colours = rgb(r.load(e))
            n = len(colours) // 3
            if n * 3 == len(colours) and 0 < n <= 256:          # in rows of 16
                w = 16 if n % 16 == 0 else n
                write_png(os.path.join(out, e.name + '.png'), w, n // w, bytes(range(n)), colours)
                done += 1
    print('%d pictures in %s' % (done, out))


def main():
    args = sys.argv[1:]
    if not args or args[0] not in ('list', 'extract', 'png', 'check'):
        raise SystemExit(__doc__)
    cmd = args.pop(0)
    folder, out = os.path.join(ROOT, 'gamefiles'), os.path.join(ROOT, 'extracted')
    given = {'--dir': folder, '--out': out, '--times': '1'}
    for opt in given:
        if opt in args:
            k = args.index(opt)
            if k + 1 == len(args):
                raise SystemExit(__doc__)
            given[opt] = args[k + 1]
            del args[k:k + 2]
    folder, out = given['--dir'], given['--out']
    if given['--times'] not in ('1', '2', '3', '4'):
        raise SystemExit('--times is 1, 2, 3 or 4')
    r = Resources(folder)
    pick = [e for e in r.entries if not args or e.name.lower().startswith(tuple(a.lower() for a in args))]
    if cmd == 'list':
        for e in pick:
            print('%-11s %-12s %7d %6d  %s' % (e.name, r.names[e.file], e.offset, e.size, 'packed' if e.method else 'stored'))
        return
    if cmd == 'png':
        return pictures(r, pick, os.path.join(out, 'png'), int(given['--times']))
    bad = 0
    total = collections.Counter()
    for e in pick:
        try:
            d = r.load(e)
            if e.name.startswith('spr'):
                sprite(d)
        except (ValueError, KeyError, IndexError) as x:
            print('%s: %s' % (e.name, x))
            bad += 1
            continue
        total[e.name[:3]] += 1
        if cmd == 'extract':
            p = os.path.join(out, e.name[:3])
            os.makedirs(p, exist_ok=True)
            open(os.path.join(p, e.name + '.bin'), 'wb').write(d)
    print('%d resources good, %d bad: %s' % (sum(total.values()), bad, ', '.join('%s %d' % x for x in total.items())))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
