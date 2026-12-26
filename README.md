# Street Fighter II DOS Decomp

A decomp of Street Fighter II for DOS (1992, U.S. Gold / Creative Materials), and a port of it to
Windows, Linux, the Steam Deck and Android.

Unofficial fan project, not affiliated with Capcom or U.S. Gold. **No game files are included.**
You need your own copy of the game.

## Features
- **Runs natively**, no DOS or DOSBox needed
- **Gamepads** for both players, and touch controls on Android
- **Online** V.S. battles by IP address, with rollback and chat
- **Six buttons**, a button for each strength of punch and kick
- **Play as the bosses**: Balrog, Vega, Sagat and M. Bison
- **Picture**: wide screen, smooth motion, CRT looks, colours
- **Sound**: AdLib or MT-32 music, reverb, volumes
- **Training, rewind, saved fights**, game speed, rumble and cheats
- **Your own music and pictures**

It plays as it did on DOS to begin with. All the extras are off until you turn them on.

## Download
Get the latest version from [Releases](https://github.com/wootbeer/sf2dosdecomp/releases). There is nothing else to install.

- **Windows** (10 or later): unzip `sf2dosdecomp-windows.zip`, copy your game files into its `gamefiles` folder and run
  `sf2dosdecomp.exe`.
- **Linux** (2020 or later): the same with `sf2dosdecomp-linux.tar.gz` and `sf2dosdecomp`.
- **Steam Deck**: unpack the Linux one in Desktop Mode, and add `sf2dosdecomp` to Steam with "Add a Non-Steam Game". No Proton
  is needed.
- **Android** (8 or later, 64-bit): install `sf2dosdecomp-android.apk`. It asks for the folder or zip with your game files, and
  copies them into the app.

## Game Files
Copy these from your game:

| File | SHA-1 |
|---|---|
| SF2.EXE | `b9e0deaa13a8053836fa048dab012e78c0b0d00f` |
| INDEX.SF2 | `e6b8b10dd43242952e6a4c8f0ab71c278428c43f` |
| SPRITE1.SF2 | `fd50ede6f13b9c104c6bf66c863e5b04668f0544` |
| SPRITE2.SF2 | `114670638598de541da93cc019968fcc10527ec7` |
| GENERAL.SF2 | `2c00536e692f92cd870ff635893220551f10ed0c` |
| BACKDROP.SF2 | `a6e12b6705a014a722f9b33b04d1258802322305` |
| EXTRAS.SF2 | `aacfbb48c3ef3e47e95d09e64c5a2bf8632bab49` |

`SBDRIVER.DRV`, `CONFIG.SF2` and `HIGHSCOR.SF2` can come along too. Your files are never changed.

## Controls
| | Player 1 | Player 2 | Gamepads |
|---|---|---|---|
| Move | Arrow keys | Q A Z X | D-pad, left stick |
| Buttons 1 and 2 | Enter, Space (or the other way round) | 1, 2 | X or Y, A or B |
| Menu, back | Enter, Esc | | Start, and "Game's Esc Key" in the extras |
| Extras | F12 | | Back / Select, right stick click |
| Save the fight, load it | F7, F8 | | |
| Rewind (hold, when on) | Backspace | | Left stick click |
| Full screen | F11, Alt+Enter | | |

- The game starts in its one-button mode: forwards and a button punches, back and a button kicks. For a punch button and a
  kick button, choose the controls marked "1 2" in Option Mode, or turn on Six Buttons in the extras.
- Option Mode changes the keys, and "Gamepad Buttons" in the extras the gamepads' buttons.
- The game asks for a word to be typed before the first fight, but not with a gamepad.

## Extras
F12, or Back on a gamepad, opens them, and the game waits. On a touch screen it is EXTRAS.
[docs/EXTRAS.md](docs/EXTRAS.md) tells what each does: the bosses' moves, the six buttons, the cheats, how to name your own music
and pictures, and how to get MT-32 music.

## Online
Both need the same version and the same game files.

1. One opens the extras, Online, and picks "Host a Game". The page shows the address to give to the other.
2. The other types or pastes it there and picks "Join That Address".

The host is player 1 and works the menus. Both play with their own player 1 keys, or a gamepad. T opens the chat.

If it does not connect, the host has to forward UDP port 47200 to their PC in the router. A VPN such as Tailscale works too.
Only play with people you trust: you see each other's IP address, and nothing is encrypted.

## Saves
Options, high scores and saved fights go in the `saves` folder next to the program while `portable.txt` is there. Delete that
file to keep them in `%APPDATA%\sf2dosdecomp` on Windows or `~/.local/share/sf2dosdecomp` on Linux instead.

## Command Line
```
sf2dosdecomp [game folder] [--full] [--host | --join=ADDRESS] [--load=1]
```
Every extra can be given for one run, like `--wide-screen --screen=crt --game-speed=120`. `sf2dosdecomp --help` lists them all.

## Building
See [BUILDING.md](BUILDING.md).

## Decomp
`tools/build.py` makes the game's assembly from your own copy and builds it back to the exact bytes of `SF2.EXE`. All 612
routines were then written in C (`game/`), and checked against the original call by call.

- [docs/NOTES.md](docs/NOTES.md): how the original works, and its bugs
- [docs/CONVERTING.md](docs/CONVERTING.md): how it was turned into C, and the test rig
- [docs/FORMATS.md](docs/FORMATS.md): the game's files

The code from before the extras is kept in the branch
[`original-named-2`](https://github.com/wootbeer/sf2dosdecomp/tree/original-named-2), and earlier stages of it in the other
`original` branches.

## Issues and Limitations
- Not tried yet: the Steam Deck and Android versions on real ones, online play over the internet, and an MT-32's real ROMs.
- If something goes wrong, please open an issue on GitHub.

## Credits
- Capcom, for Street Fighter II
- U.S. Gold and Creative Materials, for the DOS game: James E. Fisher (code), Gordon Fong (original
  logic), Dave Lowe (music and sound), Martin H. Smith (disk compression)
- The tools, the rig and its virtual PC began as those of [mmdos-duo](https://github.com/wootbeer/mmdos-duo)
- [TinySoundFont](https://github.com/schellingb/TinySoundFont) by Bernhard Schelling (MIT), and
  [GeneralUser GS](https://www.schristiancollins.com/generaluser) by S. Christian Collins, for the MT-32's music
- [Munt](https://sourceforge.net/projects/munt/) by Dean Beeler, Jerome Fisher and Sergey V. Mikayev (LGPL), for the exact MT-32
- [stb_vorbis](https://github.com/nothings/stb) by Sean Barrett and [dr_mp3](https://github.com/mackron/dr_libs) by David Reid,
  after [minimp3](https://github.com/lieff/minimp3) (all public domain), for your own music

## License
The project's own code is MIT; see [LICENSE](LICENSE). `third_party/mt32emu` is under the LGPL 2.1 or later, and the other
libraries' licences are in [third_party/LICENSES.txt](third_party/LICENSES.txt). Street Fighter is a trademark of Capcom. The
game remains the property of its rights holders.
