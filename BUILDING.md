# Building

## The Port
Needs a C and C++ compiler (GCC or Clang), CMake, Ninja, Python 3 and SDL2. On Windows, get them in
[MSYS2](https://www.msys2.org)'s UCRT64 shell:
```
pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,python,SDL2}
```
On Debian or Ubuntu:
```
sudo apt install g++ cmake ninja-build python3 libsdl2-dev
```
Then:
```
cmake -B build/port -G Ninja
cmake --build build/port
build/port/sf2dosdecomp
```
`-DSF2_STATIC=ON` puts SDL2 inside the program. To make it portable as the packages are, copy `tools/portable.txt` next to it.

For the MT-32's music, `python3 tools/get_soundfont.py build/port` downloads GeneralUser GS (31 MB).

**Steam Deck:** `tools/package_linux.sh` makes `dist/sf2dosdecomp-linux.tar.gz`. It says how to run it in Valve's Steam
Runtime.

**Android:** open the `android` folder in Android Studio, and press Run with the device connected. Or, with the
Android SDK and Python 3:
```
cd android
./gradlew assembleDebug
```
The app is `android/app/build/outputs/apk/debug/app-debug.apk`. The build downloads SDL2 and the SoundFont, and has none of the
game's files in it. `assembleRelease` makes one for release, with the key in `SF2_KEYSTORE` and `SF2_KEYSTORE_PASSWORD`.

## The Decomp
Needs Python 3, [NASM](https://nasm.us) on the PATH, and capstone:
```
pip install capstone
python tools/build.py
```
It writes `decomp/SF2.ASM` from your `SF2.EXE`, assembles it to `build/SF2.EXE` and compares the
SHA-1. If `SF2.EX_` is there, an earlier build that some copies have, it does the same with that. The assembly is the game's own code, so it is not in the repo. The names in it are: `decomp/names.txt` has those of
its 750 routines and tables and 560 variables, `decomp/records.inc` the records, and `decomp/values.inc` what the numbers
mean (moves, flags, fighters, stages, sounds, keys, ports):
```
damage:                         ; 857C  fgt.c
        push ax
        push bx
        push cx
        cmp word [stage], byte CARS
        jc short .next1
        jmp near .done
.next1:
        push bx
        mov ax, INFO_DAMAGE
        xor_r bh, bh
        mov bl, byte [di + Player.hit_by]
        mov byte [hit_move], bl
        call ai_info
```
They are the names of the C, so the two can be read side by side. No name changes a byte. After an
update with newer names it is made again, and yours is kept as `SF2.ASM.old`.

## Resources
```
python tools/sf2res.py list
python tools/sf2res.py check
python tools/sf2res.py extract voc mit
python tools/sf2res.py png sprRYU linUSA1
```
Extracted files go to `extracted/`, which git ignores.

## Test Rig
```
make -C rig
python3 tools/verify.py
```
See [rig/README.md](rig/README.md).
