# Street Fighter II DOS Decomp

A decomp of Street Fighter II for DOS (1992, U.S. Gold / Creative Materials), and the start of a
port of it to Windows, Linux, the Steam Deck and Android.

Unofficial fan project, not affiliated with Capcom or U.S. Gold. **No game files are included.**
You need your own copy of the game.

## Status
There is nothing to play yet.
- **Done:** the source assembly, made from your copy of the game, builds back to the exact bytes of
  the original `SF2.EXE`. Every resource in the game's data files can be listed and extracted. A test
  rig runs the original from scripts and checks C routines against it.
- **Now:** the conversion to C. 577 routines are done: the whole game, with its music and sound effects.
  Left in assembly are the AdLib's sound effects, which are a driver of their own, and what the port
  replaces: the keyboard, timer and joystick drivers and the use of EMS and XMS.
- **Next:** the port that runs on it. See [docs/PLAN.md](docs/PLAN.md).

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

## Building the Decomp
Needs Python 3, [NASM](https://nasm.us) on the PATH, and capstone:
```
pip install capstone
python tools/build.py
```
It writes `decomp/SF2.ASM` from your `SF2.EXE`, assembles it to `build/SF2.EXE` and compares the
SHA-1. The assembly is the game's own code, so it is not in the repo.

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
- [docs/PLAN.md](docs/PLAN.md): what is done and what is next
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
