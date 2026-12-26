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
- **Port.** SDL2 on Windows, Linux and Android: picture, AdLib, MT-32 (with a SoundFont, or exact with the player's ROMs),
  Sound Blaster and speaker, keyboard, gamepads, saving.
- **Extras.** Those in the [list](EXTRAS.md). The game in `game/` tells the port what it draws (`game/watch.h`), and takes
  the six buttons, the bosses, training, hit stop and the cheats (`six.h`, `boss.h`, `train.h`, `stop.h`, `cheat.h`). They are off
  in the rig's checks, so it stays checked against the original.
- **Online.** Both PCs run the whole game from the same start and send each other what is pressed (`port/online.c`, `port/net.c`).
  What comes late is guessed, and if the guess was wrong the game goes back. For that the C runs on a stack of its own
  (`port/stack.c`), so all of the game can be kept at any frame and put back (`port/moment.c`, checked by `tools/rollback.py`).
  Once a second they compare a hash of the PC's memory. It was run with lost and late packets, up to a ping of 400 ms.

- **Branches.** `original`: the decomp and the first C, which passes values in the original's registers. `original-readable`: the
  readable C. `original-named`: its names in the assembly too. `original-named-2`: names for the assembly's numbers as well.

## Next
To be tried on the real things: online between two homes, a Steam Deck, Android devices, and an MT-32's ROMs.
