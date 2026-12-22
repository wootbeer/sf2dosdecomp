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
- **Port.** SDL2 on Windows and Linux: picture, AdLib, Sound Blaster and speaker, keyboard, gamepads, saving.

- **Extras so far.** Smooth motion, whole pixels, scanlines, volumes. They are all in `port/`: the game in
  `game/` only tells the port what it draws (`game/watch.h`), and stays checked against the original.
- **For history.** The branch `original` has everything from before the extras.

## Next
1. **Extras**, all off by default.
2. **Steam Deck** and **Android**.

## Extras
Taken from what mmdos-duo and Operation Carnage have, and what suits this game. Not settled yet.
- **Picture:** more screen filters, colour looks, widescreen (the stages
  are already 640 wide), upscaling, replacement packs
- **Sound:** the MIDI music through a built-in synth or a SoundFont, more effect
  channels, stereo, reverb, custom music
- **Controls:** remapping, touch, six buttons (the original has one or two: which punch or kick it is
  goes by the direction)
- **Play:** save states, rewind, game speed, training mode, playing as the four bosses, cheats
- **Effects:** screen shake, rumble, hit flash, hit stop
- **Online:** rollback netplay. The game must run the same every time from the same input, which the
  rig checks anyway
