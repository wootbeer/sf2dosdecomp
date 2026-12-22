# Converting Routines to C

Each routine of the original is rewritten in C in `game/`, stands in for it at its address, and is checked
against it in the [rig](../rig/README.md).

## Two Layers
The original passes values in registers. The C is written to be read, so it takes parameters and returns a
result, and a thin routine in `game/regs/` ties it to the original:
```c
/* game/util.c */
uint16_t text_length(uint16_t text)

/* game/regs/lib.c */
// @lift 7EF2 near junk flags
void regs_text_length(void) { cx = text_length(si); }
```
- The marker gives the offset in the code segment and how the routine returns: `near`, `far` or
  `iret`. Add `nocheck` if it cannot be checked, for example because it waits for a key.
- A routine that takes and returns nothing needs no second one: its marker is on the C itself.
- `fx:` or `sb:` before the offset is for the AdLib's effects driver or `SBDRIVER.DRV`. The second is
  only stood in for (`game/sbd.c`), so it is not checked.
- `game/lifted.c` is made from the markers by the build. Do not edit it.

All of the game is like this. Only what talks to DOS or a driver still uses registers itself.

## Where Things Are
| File | |
|---|---|
| `memory.h` | variables at their addresses (`V8`, `V16`), memory (`M8`, `SET8`), ports |
| `vars.h` | the names of the variables more than one file uses |
| `names.h` | fighters, stages, moves, actions, sounds and resources |
| `lib.h` | files, memory, resources, the picture, text, time |
| `objects.h` | objects and sprites, the stage |
| `controls.h` | keys, joysticks, special moves |
| `fight.h` | the players, their objects, hits, moves and scores |
| `gme.h` | the game around the fights: screens, matches, rounds, sound |
| `lib_own.h`, `fight_own.h`, `bon.h`, `opt.h`, `sel.h`, `sound.h` | what only their own files and the checks use |
| `x86.h` | registers (`ax`, `bl`) and flags (`set_cf`), for `regs/` and for calls of DOS or a driver |

Records are structs that lie over the original's data (`Object`, `Controls`), so a run can be compared with it.

## What is Checked
For each checked call the original runs, everything is put back, the C runs, and the two are compared:
all memory, every register, the carry and zero flags, and what was sent to the ports, in order.
- The stack below the return is not compared.
- A byte the original writes with the value it already had is changed, and the C is run again, so
  leaving out a write is caught.
- Afterwards everything goes back again and the original runs on, so a run with checks plays exactly
  as one without.
- Every other call of a routine is checked, so the routines it calls get checked by themselves too.
- Only calls that the scripts make are checked. `verify.py` lists the routines that are never called.

## Junk
Many routines leave junk in registers or flags that no caller uses. Say so in the marker (`ah` alone
too), and it is not compared:
```c
// @lift 1EFE near junk ax bx cx dx si di bp es flags
```
`al_if_cf` is for a routine that sets carry when it has no result.

`python3 tools/verify.py --junk` tests that. It changes the junk each time the original returns from
such a routine, and the pictures and sounds of the whole run must stay the same.

A few bytes of memory also get whatever is in a register, and nothing reads them. They are in `junk_memory` in
`rig/verify.c`, and are left out and tested in the same way.

One is read, and is a known difference: how loud the first channel of the AdLib's effects is, which the original changes
by accident with each sixteenth effect (`adlib_fx_play` in `game/adl.c`).

## Routines That Wait
A routine that waits for the clock or the player cannot be checked call by call. Mark it `nocheck`, and
put `idle()` in every loop that waits: under `-c` the C takes no time, so without it the loop never ends.
```
python3 tools/calls.py options lose ending
```
This runs the script with the original and with the C, and compares what they draw, load and play, in
order. A routine it should see is in two lists in `rig/calls.c`.
So far `attract`, `ending`, `joystick`, `lose`, `options`, `quit`, `time` and `versus` are the same.

## Returning Early
Some routines drop their own return address and return to their caller's caller. Mark them `skips`,
and take the address off with `pop16()` before returning (see `skip_rest` in `game/regs/fight.c`).

## Stopping With a Message
`fatal(0x3029)` stops the game with the message whose number the original has at that address.

## Not Done
The C takes no emulated time, so a run with `-c` drifts from one without: the same script gives a
slightly different fight.
