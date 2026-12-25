# Street Fighter II DOS Decomp

A decomp of Street Fighter II for DOS (1992, U.S. Gold / Creative Materials), and a port of it to
Windows and Linux.

**This branch is the named byte match without any extras**: the readable C, and the assembly that builds the exact bytes
with the same names in it, those of the numbers too. It is for reading and for history, and does not change. The branches:
- `main`: the same code with extras, all off by default, and the Steam Deck and Android. Play that one.
- `original-named-2`: this one.
- `original-named`: the same, before the numbers had names.
- `original-readable`: the same C, before the assembly had names.
- `original`: the first version of the C, which passes values in the original's registers.

Unofficial fan project, not affiliated with Capcom or U.S. Gold. **No game files are included.**
You need your own copy of the game.

## Status
- **Decomp:** the source assembly, made from your copy of the game, builds back to the exact bytes of
  the original `SF2.EXE`.
- **C version:** the whole game, 612 routines, each checked against the original. Plain functions with names,
  parameters and results.
- **Port:** the full game in a window, with AdLib music, Sound Blaster effects, keyboard and gamepads.
  It plays as the original does, at the original's 10 pictures a second.

## Playing
Put `sf2` (`sf2.exe` on Windows) next to a folder called `gamefiles` with the files below, and run it.
It takes another folder too: `sf2 path/to/game`.

| | Player 1 | Player 2 | Gamepads |
|---|---|---|---|
| Move | arrows | Q A Z X | D-pad or left stick |
| Buttons 1 and 2 | Enter, Space (or the other way round) | 1, 2 | X or Y, A or B |
| Menu, back | Enter, Esc | | Start, Back |

- The game starts in its one-button mode: either button with forwards punches, and with back kicks. For a
  punch button and a kick button, choose the controls marked "1 2" in Option Mode.
- These are the game's usual keys; Option Mode changes them too. Gamepad 1 plays as player 1's keys and
  gamepad 2 as player 2's.
- F11 or Alt+Enter is full screen; `--full` starts that way.
- The game asks for a word to be typed before the first fight. With a gamepad connected it does not.
- Options and high scores are saved in `%APPDATA%\sf2dosdecomp` or `~/.local/share/sf2dosdecomp`. Your game
  files are never changed.
- **Not yet:** the MT-32 (Roland) can be chosen in Option Mode, but makes no sound.

## Game Files
Put these in `gamefiles/`:

| File | SHA-1 |
|---|---|
| SF2.EXE | `b9e0deaa13a8053836fa048dab012e78c0b0d00f` |
| INDEX.SF2 | `e6b8b10dd43242952e6a4c8f0ab71c278428c43f` |
| SPRITE1.SF2 | `fd50ede6f13b9c104c6bf66c863e5b04668f0544` |
| SPRITE2.SF2 | `114670638598de541da93cc019968fcc10527ec7` |
| GENERAL.SF2 | `2c00536e692f92cd870ff635893220551f10ed0c` |
| BACKDROP.SF2 | `a6e12b6705a014a722f9b33b04d1258802322305` |

`EXTRAS.SF2`, `SBDRIVER.DRV`, `CONFIG.SF2` and `HIGHSCOR.SF2` are part of the game too. Some copies
also have `SF2.EX_`, an earlier build, which is built and checked as well when it is there.

## Building the Port
Needs a C compiler (GCC or Clang), CMake, Ninja, Python 3 and SDL2. On Windows, get them in
[MSYS2](https://www.msys2.org)'s UCRT64 shell:
```
pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,python,SDL2}
```
On Debian or Ubuntu:
```
sudo apt install gcc cmake ninja-build python3 libsdl2-dev
```
Then:
```
cmake -B build/port -G Ninja
cmake --build build/port
build/port/sf2
```
`-DSF2_STATIC=ON` puts SDL2 inside the program.

## Building the Decomp
Needs Python 3, [NASM](https://nasm.us) on the PATH, and capstone:
```
pip install capstone
python tools/build.py
```
It writes `decomp/SF2.ASM` from your `SF2.EXE`, assembles it to `build/SF2.EXE` and compares the
SHA-1. The assembly is the game's own code, so it is not in the repo. The names in it are: `decomp/names.txt` has those of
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

## Docs
- [docs/NOTES.md](docs/NOTES.md): how the original works
- [docs/CONVERTING.md](docs/CONVERTING.md): how routines are written in C and checked
- [docs/FORMATS.md](docs/FORMATS.md): the game's files

## Credits
- Capcom, for Street Fighter II
- U.S. Gold and Creative Materials, for the DOS game: James E. Fisher (code), Gordon Fong (original
  logic), Dave Lowe (music and sound), Martin H. Smith (disk compression)
- The tools, the rig and its virtual PC began as those of [mmdos-duo](https://github.com/wootbeer/mmdos-duo)

## License
The project's own code is MIT; see [LICENSE](LICENSE). Street Fighter is a trademark of Capcom. The
game remains the property of its rights holders.
