# Plan

## Done
- **Decomp.** `SF2.EXE` and the earlier `SF2.EX_` build from assembly to the original bytes. Every
  byte of the code segment is known to be code, a table, a message number or a variable.
- **Names.** Every routine and variable in the assembly has a name, that of the C, and records have their fields. About 50
  routines have their original names, from the game's own messages.
- **Resources.** All 3749 unpack to the size they say. Sprites, stages and palettes are decoded.
  Music is MIDI and the effects are VOC files.
- **Test rig.** The original runs from input scripts on a small virtual PC, the same every time, and
  C routines are checked against it. The scripts in `tests/` run about two thirds of the code.
  They reach every screen, the fighters' special moves, the bonus stages and one of the endings.
- **C version.** The whole game, 612 routines, checked call by call against the original in the rig. It
  runs without any of the original's code. Only the command line is not read (`133D`).
- **Readable C.** Plain functions with names, parameters and results. The registers are only in `game/regs/`, for the
  checks ([how](CONVERTING.md)).
- **Port.** SDL2 on Windows and Linux: picture, AdLib, MT-32 (with a SoundFont, or exact with the player's ROMs), Sound Blaster and speaker, keyboard, gamepads, saving.

- **Extras so far.** Six buttons, playing as the four bosses, training, game speed, rumble, shake, wide screen, smooth motion (`port/smooth.c`; poses in between are made in `port/between.c`), whole pixels, round edges, CRT looks, colours, hit flash, hit stop, volumes, effects together, reverb, the player's own music and pictures (up to 4 times as large), gamepad buttons, saved fights, rewind, cheats. The game in `game/` only tells
  the port what it draws (`game/watch.h`), and takes the six buttons, the bosses, training, hit stop and the cheats (`game/six.h`,
  `game/boss.h`, `game/train.h`, `game/stop.h`, `game/cheat.h`, off in the rig's checks).
  It stays checked against the original.
- **For history.** The branch `original` has everything from before the extras, and `original-readable` the readable C
  without them.

- **Online.** Two PCs play V.S. by IP address, with chat (`port/online.c`, `port/net.c`). Both run the whole game from the same start and send each other what is
  pressed. What comes late is guessed, and if the guess was wrong the game goes back: the C runs on a stack of its own (`port/stack.c`), so
  that all of the game can be kept at any frame and put back (`port/moment.c`; `tools/rollback.py` checks that this is exact). Only the
  sounds that turn out different are put right. Once a second they compare a hash of the PC's memory. It was run with gcc's and clang's
  builds against each other, with lost and late packets, up to a ping of 400 ms. The router is asked to open the port by UPnP (`port/router.c`).

## Next
1. **Extras**, all off by default: all that were planned are there.
2. **Online** between two homes: to be tried.
3. **Steam Deck** and **Android**: made. To be tried on real ones.
4. **The exact MT-32**: made, but only run with a made-up ROM. To be heard with real ones.
