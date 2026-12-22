# Plan

## Done
- **Decomp.** `SF2.EXE` and the earlier `SF2.EX_` build from assembly to the original bytes. Every
  byte of the code segment is known to be code, a table, a message number or a variable.
- **Names.** About 50 routines have their original names, from the game's own messages.
- **Resources.** All 3749 unpack to the size they say. Sprites, stages and palettes are decoded.
  Music is MIDI and the effects are VOC files.

## Next
1. **Test rig.** The original running on a small virtual PC, from input scripts, the same every
   time. mmdos-duo's `rig/` and `engine/` are the start. New here: VGA mode 13h, EMS/XMS, MPU-401,
   AdLib, the Sound Blaster driver.
2. **C version.** Every routine rewritten in plain C and checked call by call against the original
   in the rig. Order: resources and unpacking, graphics and sprites, animations and collisions,
   controls, the fighters, the computer player, the game's flow, sound.
3. **Port.** SDL2 on Windows, Linux, Steam Deck and Android. By default it plays as the original.
4. **Extras**, all off by default.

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
