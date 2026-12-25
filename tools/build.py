"""Build SF2.EXE from its assembly source and check it against the original.

  python3 tools/build.py [--dir GAMEFILES]

The assembly is not in the repo: it is the game's own code. When decomp/ has none, it is made
first from your copy of the game (gamefiles/ or GAMEFILES) with tools/gen_asm.py, which needs
capstone (pip install capstone). So it is when there are newer names; the one from before is kept
as SF2.ASM.old.

Needs Python 3 and NASM (2.15 or newer) on the PATH. Output goes to build/. The SHA-1 is
compared with the original's. SF2.EX_, an earlier build that came in some copies of the game,
is built too when it is there.
"""
import hashlib, os, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import games, mz

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def find_file(folder, name):
    """name in folder, in any letter case"""
    if os.path.isdir(folder):
        for f in os.listdir(folder):
            if f.lower() == name.lower():
                return os.path.join(folder, f)
    return None


def build(game, gamefiles):
    g = games.GAMES[game]
    src = os.path.join(ROOT, 'decomp', g['asm'])
    made_from = [os.path.join(ROOT, *f.split('/')) for f in
                 ('decomp/names.txt', 'decomp/records.inc', 'decomp/values.inc', 'tools/gen_asm.py')]
    if os.path.exists(src) and os.path.getmtime(src) < max(map(os.path.getmtime, made_from)):
        os.replace(src, src + '.old')
        print('%s: there are newer names, so it is made again. Yours is now %s.old' % (g['asm'], g['asm']))
    if not os.path.exists(src):
        exe = find_file(gamefiles, g['exe'])
        if not exe:
            if g.get('optional'):
                return True
            print('%s: no assembly yet, and no %s in %s to make it from' % (game, g['exe'], gamefiles))
            return False
        have = hashlib.sha1(open(exe, 'rb').read()).hexdigest()
        if have != g['sha1']:
            print('%s: another version, sha1 %s (want %s)' % (exe, have, g['sha1']))
            return False
        subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'gen_asm.py'), game, exe], check=True)
    out = os.path.join(ROOT, 'build')
    os.makedirs(out, exist_ok=True)
    tmp = os.path.join(out, game + '.bin')
    r = subprocess.run(['nasm', '-f', 'bin', '-O0', '-w-number-overflow', '-o', tmp, g['asm']],
                       cwd=os.path.dirname(src), capture_output=True, text=True)
    if r.returncode:
        raise SystemExit(r.stderr[:4000])
    blob = open(tmp, 'rb').read()
    os.remove(tmp)
    k = blob.rfind(b'RELOCS')
    n = struct.unpack_from('<H', blob, k + 6)[0]
    assert k + 8 + 4 * n == len(blob), 'relocation table not at the end'
    relocs = [struct.unpack_from('<HH', blob, k + 8 + 4 * i) for i in range(n)]
    order = g['reloc_order']
    relocs = [relocs[i] for i in order]
    exe = mz.pack(blob[:k], relocs, g['exe_hdr'])
    open(os.path.join(out, g['exe']), 'wb').write(exe)
    sha = hashlib.sha1(exe).hexdigest()
    ok = sha == g['sha1']
    print('%-8s %6d bytes  sha1 %s  %s' % (g['exe'], len(exe), sha, 'MATCH' if ok else 'DIFFERS'))
    return ok


def main():
    args = sys.argv[1:]
    gamefiles = args[args.index('--dir') + 1] if '--dir' in args else os.path.join(ROOT, 'gamefiles')
    sys.exit(0 if all([build(n, gamefiles) for n in games.GAMES]) else 1)


if __name__ == '__main__':
    main()
