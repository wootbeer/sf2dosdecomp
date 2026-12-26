# Street Fighter II DOS Decomp

A decomp of Street Fighter II for DOS (1992, U.S. Gold / Creative Materials), and a port of it to
Windows, Linux, the Steam Deck and Android.

Unofficial fan project, not affiliated with Capcom or U.S. Gold. **No game files are included.**
You need your own copy of the game.

Downloads are under [Releases](https://github.com/wootbeer/sf2dosdecomp/releases), and what is new in the
[changelog](CHANGELOG.md).

[Playing](#playing) · [Online](#online) · [Extras](#extras) · [Game files](#game-files) · [Building the port](#building-the-port) ·
[Building the decomp](#building-the-decomp)

## Status
- **Decomp:** the source assembly, made from your copy of the game, builds back to the exact bytes of
  the original `SF2.EXE`.
- **C version:** the whole game, 612 routines, each checked against the original.
- **Port:** the full game in a window, with AdLib or MT-32 music, Sound Blaster effects, keyboard and gamepads.
  It plays as the original does. The extras are all off to begin with.
- **Not tried yet:** the Steam Deck and Android versions on real ones, online play over the internet, and the exact MT-32 with
  real ROMs.

Four branches are kept as they were before the extras:

| | |
|---|---|
| [`original`](https://github.com/wootbeer/sf2dosdecomp/tree/original) | The decomp that builds the exact bytes, and the first C, which passes values in the original's registers |
| [`original-readable`](https://github.com/wootbeer/sf2dosdecomp/tree/original-readable) | The same game in the readable C |
| [`original-named`](https://github.com/wootbeer/sf2dosdecomp/tree/original-named) | The readable C, and its names in the assembly |
| [`original-named-2`](https://github.com/wootbeer/sf2dosdecomp/tree/original-named-2) | The newest: the assembly's numbers have names too |

## Playing
Put `sf2dosdecomp` (`sf2dosdecomp.exe` on Windows) next to a folder called `gamefiles` with the files below, and run it.
It takes another folder too: `sf2dosdecomp path/to/game`.

There is nothing else to install: SDL2 and the compiler's runtimes are inside.

| | Needs |
|---|---|
| Windows | 64-bit, 10 or later |
| Linux, Steam Deck | 64-bit x86 with glibc 2.29 or later (Ubuntu 20.04, Debian 11, SteamOS 3), and a desktop with X11 or Wayland |
| Android | 8 or later, 64-bit ARM |

| | Player 1 | Player 2 | Gamepads |
|---|---|---|---|
| Move | arrows | Q A Z X | D-pad or left stick |
| Buttons 1 and 2 | Enter, Space (or the other way round) | 1, 2 | X or Y, A or B |
| Menu, back | Enter, Esc | | Start, and "Game's Esc Key" in the extras |

- The game starts in its one-button mode: either button with forwards punches, and with back kicks. For a
  punch button and a kick button, choose the controls marked "1 2" in Option Mode.
- These are the game's usual keys; Option Mode changes them too. Gamepad 1 plays as player 1's keys and
  gamepad 2 as player 2's.
- F11 or Alt+Enter is full screen; `--full` starts that way.
- The game asks for a word to be typed before the first fight. With a gamepad connected it does not.
- It is portable: options, high scores and saved fights go into the folder `saves` next to it, as long as `portable.txt` is there.
  Delete that to keep them in `%APPDATA%\sf2dosdecomp` or `~/.local/share/sf2dosdecomp` instead. Those of an earlier version are
  copied from there at the first start; move your own `music`, `pictures` and `mt32` folders yourself. Your game files are never changed.
- F12, or a gamepad's Back (Select, View) or right stick pressed in, opens the extras, and closes them. The game stands still
  meanwhile and gets none of what you press. With a gamepad: D-pad or left stick, A to choose, B to go back, Start to close.

### Command Line
| | |
|---|---|
| `path/to/game` | The folder with the game's files |
| `--full`, `--window` | Full screen or not |
| `--host`, `--join=ADDRESS`, `--name=NAME` | Online |
| `--load=1` to `--load=5` | Go on with that saved fight |
| `--saves=FOLDER` | Another folder for the options, high scores and saved fights |
| `--help` | All of these |

Each of the [extras](#extras) has one too, with its name and value as in the menu:
```
sf2dosdecomp --wide-screen --smooth-motion=poses-too --screen=curved-crt --game-speed=120 --music=5 --shake=off
```
They count for this time only and are not saved. The game's own options (difficulty, controls, sound card) are in its Option
Mode, and what a gamepad's buttons do is in the extras.

The game has a second version of its music, for the Roland MT-32. In Option Mode, choose the sound card at the
bottom left, then "Roland and SoundBlaster": Roland music with the Sound Blaster's voices. "Roland" alone has
its own effects, and as on the original card plays music or effects, not both.

It is played with a SoundFont, `soundfont.sf2` next to `sf2dosdecomp`. The packages have GeneralUser GS; any other
General MIDI one can take its place. It is not an exact MT-32: each of its instruments is played by the
nearest in the SoundFont.

**An exact MT-32** needs the two ROMs of your own one: the control ROM (64 KB) and the PCM ROM (512 KB), whole or in two
halves. Put them in a folder called `mt32`, next to `sf2dosdecomp` or next to the options. Their names do not matter, as they
are known by their contents. "Exact MT-32" then shows with the first notes. A CM-32L's work too. If they are not right, the SoundFont
plays.

### Steam Deck
1. In Desktop Mode, unpack `sf2dosdecomp-linux.tar.gz` and put your game files in its `gamefiles` folder.
2. In Steam: Games, Add a Non-Steam Game, and browse to `sf2dosdecomp`.

It starts in full screen, and the Deck's controls are those of a gamepad. The extra Whole Pixels fills its
screen exactly.

### Android
Android 8 or later, 64-bit. At the first start, choose the folder or the zip with your game files: they are
copied into the app. Android does not let an app have the whole Download folder: choose the zip, or a folder
inside it. Play with a gamepad, a handheld's own controls, or on the screen. The touch controls hide
when a gamepad is used, and come back at a touch. EXTRAS on the screen opens the extras.

## Online
V.S. battles between two PCs, straight from one to the other: there is no server and no list of players. One hosts, and
tells the other the address. Both need the same version of the port and the same game files.

1. The host opens the extras (F12), Online, and "Host a Game". The page shows the address in the local network, and the one in the
   internet if the router tells it.
2. The other types or pastes that address (Ctrl+V) there, and picks "Join That Address". It is remembered.
3. Both games begin anew at the choice of fighters. The host is player 1.

Or from the command line: `sf2dosdecomp --host`, and `sf2dosdecomp --join=203.0.113.5`.

- Over the internet the host's router has to let UDP port 47200 in. The game asks it to by UPnP while you host. If the page says
  "Open UDP Port 47200", forward that port to your PC in the router's settings. Your provider may also share one address
  between customers; then let the other host, or use a VPN such as Tailscale. The one who joins needs nothing.
- T opens the chat, Enter sends and Esc closes. On a touch screen there is a button, and with a gamepad it is on the Online page.
- Each plays with their own keys of player 1, a gamepad or the screen. The host works the menus, and can pause (P).
- The host's six buttons, bosses, hit stop, same fighters, time limit and sound card count for both. Training, rewind, saved fights, the speed
  and the other cheats are off. The picture and the volumes are each player's own.
- It has rollback: what you press counts after 2 frames of 70 a second, whatever the ping. The other's moves come later, so the game
  guesses that they still hold what they held. If that was wrong it goes back and plays those frames again before the next picture,
  so a move may begin a step late. Above a ping of about 330 ms the delay gets longer, and if nothing comes for 16 frames, the game waits.
- "Leave" on the Online page ends it. Each then has their own game back, from the title. High scores made online are not kept.
- Only play with people you trust: each sees the other's IP address, and nothing that is sent is encrypted.

## Extras
| | |
|---|---|
| Wide screen | Fights fill a wide screen: the stages are twice as wide as what the PC showed. The rules stay the same, so the fighters still stop where its screen ended. The other screens stay 4:3 |
| Smooth motion | The original shows a fight at 10 pictures a second. With "Movement", the fighters, shots and stage glide in between, at your monitor's own rate (60, 144 or more) and by as little as a third of the game's pixels. "Poses Too" also makes poses in between two of a fighter's, by bending the drawings. Where two are too different it does not, so a fast move still starts with a jump. A movement takes a tenth of a second to be shown in full, but the game reacts as fast as before. With your own pictures on, the poses are not bent |
| Whole pixels | Every pixel exactly the same size and square. The picture is less tall |
| Round edges | The corners of the pixels are rounded off, by Scale3x |
| Screen | Scanlines: dark lines. CRT: also the stripes and the glow of a monitor of the time. Curved CRT: and its bent glass |
| Colours | Vivid, soft, warm, or as on a grey, amber or green monitor |
| Six buttons | A button for each strength, below |
| Play as bosses | Balrog, Vega, Sagat and M. Bison can be chosen, below |
| Training | Nobody is beaten: health comes back a second after the last hit, and the clock stands still. In a V.S. battle an opponent nobody plays just stands there. Esc ends the fight |
| Game speed | 50 to 150 hundredths of the original's. The music goes with it and keeps its pitch |
| Rumble | The gamepad shakes when you are hit, and a little when you hit. A phone or tablet does so itself when you play on its screen |
| Shake | The picture shakes at hard hits |
| Hit flash | Who is hit lights up white for a moment |
| Hit stop | At a hit the fighters stand still for 1 to 3 tenths of a second, as in the arcade. The harder the hit, the longer |
| My pictures | Your own fighters, stages and colours, below |
| Music, effects | How loud |
| Effects together | A Sound Blaster effect does not cut off the one before |
| Reverb | The echo of a room or a hall |
| My music | Your own tracks, below |
| Cheats | Below |
| Rewind | Go back in a fight, below |
| Saved fights | Below |
| Gamepad buttons | What each button does, for each gamepad: X, Y, A, B, the shoulders and the triggers. With six buttons on, the choices are the six. "All as the Original" leaves these alone |

The menu has pages for the picture, the sound and the cheats. Only the six buttons, the bosses, training, the speed, hit stop,
rewind and the cheats change how the game plays.

### Playing as the Bosses
From the next choice of fighters on, for one player or two. Alone, a boss has the other eight to beat and then the
other bosses. M. Bison is last, also when you play him.

The game has the bosses only for the computer. Which button does what, how much a hit takes and the special moves
are this port's. They have fewer moves than the others, so some buttons do the same. Facing right:

| | Special moves |
|---|---|
| Balrog | Dash: hold back, then forwards and any button |
| Vega | Climb and dive: hold down, then up and kick |
| Sagat | High shot: down, down-forwards, forwards and punch. Low shot: the same and kick. Uppercut: forwards, down, down-forwards and punch |
| M. Bison | Burning dive: hold back, then forwards and punch. Somersault kick: the same and kick |

Vega and M. Bison throw as the others do. Balrog has no kicks.

### Six Buttons
The original has every light, medium and heavy punch and kick, but one or two buttons for them: down gives
the light one, sideways the medium and up the heavy. With this extra each has a button:

| | Light, medium, heavy punch | Light, medium, heavy kick |
|---|---|---|
| Gamepad (Xbox names) | X, Y, RB | A, B, RT |
| Player 1's keys | U I O | J K L |
| Player 2's keys | R T Y | F G H |

- Hold down to crouch, as usual. Throws: up close, hold left or right with a medium or heavy button.
- For a special move, any punch button or any kick button will do. The game has one strength of each.
- The game's own buttons on the keyboard still work as before. A key chosen in Option Mode keeps that use.
- A press is not lost while the fighter is crouching down or getting up, or at the end of a special move's
  directions, as it can be in the original.

### My Music
Put `.ogg`, `.mp3` or `.wav` files in a folder called `music`, next to the program or next to the options, and turn
"My Music" on. Each plays again and again. Where there is no file, the game's own music plays.

On Android, hold the app's icon and choose "Add music and pictures", then a folder or a zip with the files. ROMs for the
MT-32 are added in the same way: their names must end in `.rom`.

| | |
|---|---|
| `ryu`, `ehonda`, `blanka`, `guile`, `ken`, `chunli`, `zangief`, `dhalsim`, `balrog`, `vega`, `sagat`, `bison` | Fights at that stage |
| `bonus` | The bonus stages |
| `fight1`, `fight2` | Instead of the game's two songs for fights |
| `fight` | Any other fight |
| `title`, `ending` | The title and the menus, and the ending |
| `music1`, `music2` | Two songs that are only in the options' music test |

### My Pictures
Put `.png` files in a folder called `pictures`, next to the program or next to the options, and turn "My Pictures" on, under
Picture. To begin, get the game's own as PNG files, which needs Python 3:
```
python3 tools/sf2res.py png
```
They are in `extracted/png/`. Change what you like, and copy only those into `pictures`, with the same names.

Sprites and stages can have the same size, or be exactly 2, 3 or 4 times as wide and high, for sharper pictures. You can mix
them. `python3 tools/sf2res.py png --times 4` gives you the game's own that large, to draw on.

| | |
|---|---|
| `sprRYUTT001.png` and so on | Sprites: `T` is the top half of a fighter and `B` the bottom one. They have the 16 colours of their palette, the first clear. Other colours become the nearest. Larger ones can also have what is between two of the 16, and soft edges |
| `stageJAP1.png` and so on | Stages, 640 x 232. New colours are fine: about 140 in all, and more become the nearest. Larger ones can have any |
| `palRYUTT001.png`, `palRYUTT002.png` and so on | Palettes, a pixel for each colour: these are the fighters' for player 1 and player 2 |

- Turn it off and on to read the files again.
- Larger pictures are seen in fights and bonus stages. While you rewind, and in the menus and endings, they are as small as the game's.
- Texts, health bars and all that you have no larger picture of keep the game's pixels.
- They change only what you see, so online each player sees their own, in the fights.
- On Android, add them as the music.
- Share only what you drew yourself: the game's own pictures are Capcom's.

### Cheats
They work at once, also in the middle of a fight. High scores count as usual.

| | |
|---|---|
| Never hurt | Hits cost player 1, player 2 or both no health. On the time running out, who has more wins, as usual |
| One hit wins | Any hit by player 1, player 2 or both takes all the health. A special move that is blocked does not |
| Next opponent | Who comes next against the computer, as often as you like, bosses too. Not your own fighter. M. Bison is the last one: beat him and you see the ending |
| Endless credits | Continue as often as you like |
| Same fighters | Both players can choose the same one |
| Health keys | F1 and F2 fill the health of player 1 and 2, F5 and F6 leave them almost none |

The last two are the original's own, and can still be typed as there: pause, hold Ctrl and type `3months` or
`jenniemarie`. The second does not work while player 2 is on the keyboard, as in the original: A is one of the keys.

### Rewind
With this on, hold Backspace, the left stick pressed in, or REWIND on a touch screen: the fight goes back, about twice as
fast as it went. Let go, and it is played on from there.

- It goes back 30 seconds at most, and also after a round is over, until 10 seconds later.
- Not in the bonus stages, nor after a name was typed for the high scores.

### Saved Fights
F7 saves the fight and F8 goes back to it, from anywhere in the game and after a restart too. "Saved Fights" in the
extras does the same, and has five slots.

- It works from FIGHT! to the end of a round, against the computer or in V.S., not in the bonus stages.
- The music begins again. High scores and the keys chosen in Option Mode stay as they are now; the other options
  are those of the saved fight.
- They are next to the options, as `fight1.sav` to `fight5.sav`. A later version may not take them.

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
| EXTRAS.SF2 | `aacfbb48c3ef3e47e95d09e64c5a2bf8632bab49` |

`SBDRIVER.DRV`, `CONFIG.SF2` and `HIGHSCOR.SF2` are part of the game too. Some copies
also have `SF2.EX_`, an earlier build, which is built and checked as well when it is there.

## Building the Port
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
- [docs/PLAN.md](docs/PLAN.md): what is done and what is next
- [docs/NOTES.md](docs/NOTES.md): how the original works
- [docs/CONVERTING.md](docs/CONVERTING.md): how routines are written in C and checked
- [docs/FORMATS.md](docs/FORMATS.md): the game's files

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
