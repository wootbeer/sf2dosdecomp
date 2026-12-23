# Plan

## Done
- **Decomp.** `SF2.EXE` and the earlier `SF2.EX_` build from assembly to the original bytes. Every
  byte of the code segment is known to be code, a table, a message number or a variable.
- **Names.** About 50 routines have their original names, from the game's own messages.
- **Resources.** All 3749 unpack to the size they say. Sprites, stages and palettes are decoded.
  Music is MIDI and the effects are VOC files.
- **Test rig.** The original runs from input scripts on a small virtual PC, the same every time, and
  C routines are checked against it. The scripts in `tests/` run about two thirds of the code.
  They reach every screen, the fighters' special moves, the bonus stages and one of the endings.
- **C version.** The whole game, 612 routines, checked call by call against the original in the rig. It
  runs without any of the original's code. Only the command line is not read (`133D`).
- **Readable C.** Plain functions with names, parameters and results. The registers are only in `game/regs/`, for the
  checks ([how](CONVERTING.md)).
- **Port.** SDL2 on Windows and Linux: picture, AdLib, MT-32 (with a SoundFont), Sound Blaster and speaker, keyboard, gamepads, saving.

- **Extras so far.** Six buttons, playing as the four bosses, training, game speed, rumble, shake, smooth motion, whole pixels, scanlines, volumes, gamepad buttons, saved fights, rewind, cheats. The game in `game/` only tells
  the port what it draws (`game/watch.h`), and takes the six buttons, the bosses, training and the cheats (`game/six.h`,
  `game/boss.h`, `game/train.h`, `game/cheat.h`, off in the rig's checks).
  It stays checked against the original.
- **For history.** The branch `original` has everything from before the extras, and `original-readable` the readable C
  without them.

## Next
1. **Extras**, all off by default.
2. **Steam Deck** and **Android**: made. To be tried on real ones.

## Extras
Taken from what mmdos-duo and Operation Carnage have, and what suits this game. Not settled yet.
- **Picture:** more screen filters, colour looks, widescreen (the stages
  are already 640 wide), upscaling, replacement packs
- **Sound:** an exact MT-32 with the player's own ROMs (Munt), more effect channels, reverb, custom music
- **Effects:** hit flash, hit stop
- **Online:** rollback netplay. The game must run the same every time from the same input, which the
  rig checks anyway
