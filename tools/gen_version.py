"""Write a header with a hash of the source that makes the game run as it does. Two PCs can only play online
(port/net.h) if it is the same for both.

  python3 tools/gen_version.py OUT.h
"""
import glob, hashlib, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    h = hashlib.sha256()
    names = [n for d in ('game', 'game/regs', 'engine') for n in glob.glob(os.path.join(ROOT, d, '*.[ch]'))]
    names += [os.path.join(ROOT, 'port', n) for n in ('main.c', 'input.c', 'online.c', 'moment.c', 'net.c', 'net.h')]
    for name in sorted(os.path.relpath(n, ROOT).replace(os.sep, '/') for n in names):
        if name != 'game/lifted.c':
            h.update(name.encode() + b'\0' + open(os.path.join(ROOT, name), 'rb').read().replace(b'\r\n', b'\n'))
    new = '#define SOURCE_HASH 0x%sull\n' % h.hexdigest()[:16]
    if not os.path.exists(sys.argv[1]) or open(sys.argv[1]).read() != new:
        open(sys.argv[1], 'w').write(new)


if __name__ == '__main__':
    main()
