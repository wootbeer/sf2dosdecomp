"""Downloads GeneralUser GS, a free SoundFont by S. Christian Collins, for the MT-32's music:

    python tools/get_soundfont.py [FOLDER]      soundfont.sf2 and its licence, here or in FOLDER

The version is fixed, and checked."""
import hashlib
import os
import sys
import urllib.request

BASE = 'https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/684543d5e5efaef08d02be50dcda8d552478fa60/'
FILES = [
    ('GeneralUser-GS.sf2', 'soundfont.sf2', '9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe'),
    ('documentation/LICENSE.txt', 'LICENSE-soundfont.txt', '7b32efefdf95ce38a043799f0659853ddc00fbaa14d8c50f0aca16b9b8b405be'),
]


def good(path, sha):
    return os.path.exists(path) and hashlib.sha256(open(path, 'rb').read()).hexdigest() == sha


folder = sys.argv[1] if len(sys.argv) > 1 else '.'
for name, to, sha in FILES:
    path = os.path.join(folder, to)
    if good(path, sha):
        continue
    if os.path.exists(path):
        sys.exit(f'{path} is another one. Move it away first')
    print('Downloading', to)
    data = urllib.request.urlopen(BASE + name, timeout=60).read()
    if hashlib.sha256(data).hexdigest() != sha:
        sys.exit(f'{to} was not downloaded whole. Try again')
    with open(path, 'wb') as f:
        f.write(data)
