# How the original works

Addresses are offsets in the code segment, `ds:` ones in the data segment.

## The program
- `SF2.EXE` is not packed. One code segment (43 KB), one data segment (at 0AA4h), an error message
  segment (at 12A4h) and a 1 KB stack. 16 relocations.
- Hand-written 8086 assembly. Routines pass values in registers and say yes or no with the carry flag.
- The linker put each segment right after the one before, inside the same paragraph: the data
  segment's first 3 bytes are the end of the last routine.

## Original names
Most routines that can fail stop the game with a message naming themselves
(`_resLoad: Out of memory.`):
```
push cs
call 0134h
dw   message        ; offset in the error segment. The call does not return
```
`tools/gen_asm.py` reads those, so the routines have their original names in `SF2.ASM`. They
start with `_`. Everything else in it has its name in the C, from `decomp/names.txt`; the records are in
`decomp/records.inc` and the values in `decomp/values.inc`. Names also show the source's modules, which the linker kept in order:

| From | Module | |
|---|---|---|
| 0000 | err | errors, the register dump |
| 04FB | ai | computer player: distances, information |
| 09CF | ani | animations |
| 150D | fnt, str | text |
| 1717 | gfx | the screen, blocks, palettes |
| 26B1 | hit | collisions, hit marks |
| 3023 | mem | memory blocks |
| 3424 | ems, xms | expanded and extended memory |
| 3575 | res, resi | resources |
| 3A32 | spr, spri | sprites |
| 3FDE | bak | stages |
| 488D | bou | rounds |
| 4E1B | ctl | controls, recordings |
| 4F4F | gme | the game's flow: titles, menus, options |
| 6660 | bon | bonus stages |
| 6C4F | chr | what is special to each fighter |
| 7119 | clk | the clock |
| 7BE1 | log | the computer player's choices |
| 8233 | sco | scores |
| 850A | dam | damage bars |
| 874A | dec | unpacking |
| 908B | sel | fighter select |
| 9587 | man | the manual check |
| 97B1 | mfx | sound setup |
| 9AA2 | sfx | sound effects |
| 9E78 | | music: MIDI to MPU-401, AdLib |

The starts are where the first routine with a known name is, so a module can begin a little earlier.

## Command line
Not in the manual, and not in the C. Parsed at `133D` from the table at ds:0338.

| Option | |
|---|---|
| `/help` | lists the options, the credits and the build's date |
| `/vesa105` | "Run in 1024x768x256 VESA mode 105." Sets ds:1551 |
| `/updownmove` | "Allow up/down movement of backdrop." |

## Main
`04E6`: set up (`4F4F`), run (`4FB9`), shut down (`4F93`), exit (`1465`). `4FB9` is the title and
attract loop: each step returns NZ when a key was pressed, which goes to the menu at `4FF0`.

## Screen
- VGA mode 13h, 320 x 200. Everything is drawn into a 64000-byte buffer (its segment at ds:063C)
  and copied to the screen.
- With `/vesa105` it uses VESA mode 105h (1024 x 768) instead, with the 320 x 200 picture in the
  middle at its own size (`1C5D`). It plays fights.
- A table of row offsets at ds:0652.

## Fighters
Player 1's record is at ds:3BA9 and player 2's at ds:3BCC, 23h bytes each.

| Offset | |
|---|---|
| 0, 2 | where it stands: across, and height (200 is the floor) |
| 4 | its object |
| 0A, 0C | flags, and more of them |
| 14 | health, 64h when full |
| 19 | dizziness. From 32h the fighter is dizzy |
| 1C | level |
| 1E | the move that hit it |

`game/fight.h` names the rest.

`ds:3236` picks the next stage and opponent when it is not FFh: 0 to 16h a fighter, 18h the car, 1Ah
the barrels, 1Ch the drums. `ds:2A2C` is player 1's fighter, and `ds:2F0C` = 0 lets the computer play
for player 1. The scripts in `tests/` use these.

## Menus
The first Enter ends the intro and the second the credits. The KIXX question comes before the first
fight. `CONFIG.SF2` and `HIGHSCOR.SF2` are written on quitting to DOS (`5076`).

## Objects
Up to 32, 48h bytes each, from ds:1B5A. The list to draw is at ds:245A, its length at ds:1B58.

| Offset | |
|---|---|
| 0C | the object's routine, called each frame (`3C07`) |
| 1C | flags: 2 active, 800h left out |
| 20 | its animation frame |
| 37 | the fighter |

Fighters are numbered in steps of two, so they index word tables directly (`ds:3BF9` has a routine
for each of the 12).

## Hardware
| | |
|---|---|
| Timer | INT 8 at `2B14`. The rate is patched into the handler's own instructions |
| Keyboard | INT 9 at `2E40`, INT 1Bh |
| Joystick | port 201h, looked for at the start and timed with the PIT |
| Memory | EMS (INT 67h), XMS (INT 2Fh) for resources |
| Music | MIDI on an MPU-401 at 330h, or AdLib at 388h |
| Effects | `SBDRIVER.DRV` by far call, or the PC speaker |

## Timing
The timer interrupts 192 times a second. The music goes by that, and every so often it makes one of the
game's 50 ticks a second. `frame_wait` waits until 5 have passed, so a fight runs at 10 frames a second.

## Sound
The card is at ds:4F4E, times 2:

| | Music | Effects |
|---|---|---|
| 0 none | | |
| 1 MT-32 | MIDI | MIDI: all in one file, `F412`, with places in it at ds:5AFE |
| 2 AdLib | its own version of each MIDI file | a driver of its own |
| 3 Sound Blaster | as AdLib | VOC files |
| 4 speaker | pitches and lengths | the same |
| 5 MT-32 and Sound Blaster | as MT-32 | VOC files |

1, 2 and 4 do one at a time. S and M change over while the game is paused.

- **AdLib music:** each song has tables from ds:5BCF of which voices play which channel, and with what
  sound. A note takes a free voice, or the one that has played longest. How hard it is hit is ignored.
- **AdLib effects:** the driver is code in the data segment, at 1086h:0000. `052F` begins, `0555` ends,
  `055F` is called every other tick and `0749` plays effect `ax`. In C it is `game/adl.c`.
- **The MIDI files are for an MT-32**, not General MIDI: its instrument numbers (`port/midi.c` has a list), bends of 12
  semitones, and drums and noises of its successor, the CM-32L, above key 75. Key 78 is its punch.
- **MIDI:** tempo events are skipped. `A0E7` is for an MPU-401 that plays by itself, which this never
  asks it to do.

## Memory
Blocks under 12 KB can go in EMS or XMS, in pages of 128 bytes. Such a block's segment is A000h + its
first page. To use one it is copied to one of two buffers in DOS memory (`3118`), and back afterwards
(`3149`). If memory runs out, the resource not used for longest is freed (`37C8`).

## Bugs in the original
- **Shots do not change who is in front.** `70EA` means to move the other fighter behind, but `bx` is
  4 there and not the player, so it changes a byte elsewhere.
- **Dizzy stars can vanish.** `29AB` tests `al`, which is whatever the object before left in it.
- **Throws ignore height.** `7AB5` and `7B04` subtract a player's height from itself.
- **Being burnt clears too much.** `78F9` does `and` with 1000h where it means to clear that bit.
- **Stages are never fully let go.** `3F88` frees a stage's 10 top strips, then loads the 10 bottom ones
  again instead of freeing them (it calls `38C6`, not `38D5`).
- **Typing can lose a letter.** The 50 Hz clock reads the players' keys and clears each one's "newly
  pressed" bit (`4F29`), and the typing prompts look at the same bit (`2F84`). A letter that is also a
  player's key, such as X or Z, is lost when the clock gets there first. This can make the KIXX
  question fail.
- **A key can be missed.** `4CE7` and others read a key's "newly pressed" bit and clear it a few
  instructions later. A key that comes in between is lost.
- **The demo can hang.** The random numbers start from the PC's clock (`7F3C`). At 0, in the first
  moment after midnight, they stay 0, and the demo looks for two different fighters for ever (`5329`).
- **Quitting a bonus stage with Esc** leaves the time limit on for the rounds after it.
- **The AdLib is not cleared.** `A6C3` means to set every register to 0, but compares with sign and
  stops after the first.
- **An MT-32 message is cut short.** `9E1E` turns channel 2's notes off with 2 bytes of the 3.
- **Joystick 2 alone** (`4B65`): player 1 gets the joystick, but player 2 the setting for its two buttons.

## Code that needs care in C
- Code that patches itself: the timer handler (`2B41`, `2B4C`, `2B54`).
- Unrolled loops entered by a computed jump (`1CE1`, `1D87`).
- Variables in the code segment (listed in `tools/games.py`).
- `7785` compares `cs:[C0E3h]`, past the end of the code. The same byte is ds:16A3. It may have been
  meant as a data variable.

## The two builds
`SF2.EXE` says it is from 8 September 1993, 12:52; `SF2.EX_` from 2 September 1993, 14:32. Lined up routine by routine, the code differs in two places:
- **Objects hitting each other** (`2594`, from `25AD`). Each one flagged for it is now tested first
  against one more box (`6570`), and against more kinds of objects than before. A hit now also makes
  a hit mark (`_hitInitAStar`) and sets one more flag (10h at 28h).
- **A fighter's sound** (`6E73`; `6DF6` in the old build). The old one checked ds:168E and in one
  case called `_aiGetInfo` instead of playing it. The new one always plays it.

The error messages are the same. The credits name the tester instead of "U.S. Gold testing Dept.".
