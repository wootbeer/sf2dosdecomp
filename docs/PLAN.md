# Plan

## Done
- **Decomp.** `SF2.EXE` and the earlier `SF2.EX_` build from assembly to the original bytes. Every
  byte of the code segment is known to be code, a table, a message number or a variable.
- **Names.** About 50 routines have their original names, from the game's own messages.
- **Resources.** All 3749 unpack to the size they say. Sprites, stages and palettes are decoded.
  Music is MIDI and the effects are VOC files.
- **Test rig.** The original runs from input scripts on a small virtual PC, the same every time, and
  C routines are checked against it. The scripts in `tests/` run about two thirds of the code.
  Not reached yet: most fighters' special moves, the four bosses, the endings, the other bonus stages.

## Next
1. **C version.** Every routine rewritten in plain C and checked call by call against the original
   in the rig. Order: resources and unpacking, graphics and sprites, animations and collisions,
   controls, the fighters, the computer player, the game's flow, sound. 295 are done: files, memory,
   resources and unpacking, text, the screen, sprites, the stage, controls, scores, and the fights:
   animation, collisions, damage, moves and the computer player.
2. **Port.** SDL2 on Windows, Linux, Steam Deck and Android. By default it plays as the original.
3. **Extras**, all off by default.

## Extras
Taken from what mmdos-duo and Operation Carnage have, and what suits this game. Not settled yet.
- **Picture:** full screen, integer scaling, screen filters, colour looks, widescreen (the stages
  are already 640 wide), interpolation, upscaling, replacement packs
- **Sound:** the MIDI music through a built-in synth or a SoundFont, AdLib, volumes, more effect
  channels, stereo, reverb, custom music
- **Controls:** gamepads, remapping, touch, six buttons (the original has two, punch and kick)
- **Play:** save states, rewind, game speed, training mode, playing as the four bosses, cheats
- **Effects:** screen shake, rumble, hit flash, hit stop
- **Online:** rollback netplay. The game must run the same every time from the same input, which the
  rig checks anyway
