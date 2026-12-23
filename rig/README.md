# Test Rig

Runs the original `SF2.EXE` on a small virtual PC from a script of key presses, without a window. The
same script gives the same run every time. It also runs the routines that are in C in place of the
original's, and checks them.

## Building
Needs a C compiler (GCC or Clang), make and Python 3.
```
make -C rig
```

## Running
```
rig/rig gamefiles -i tests/fight.txt -e 100 -s shots
python3 tools/verify.py
```
The second checks every routine in C over every script in `tests/`. `tools/six.py`, `tools/bosses.py`, `tools/states.py`,
`tools/rewind.py`, `tools/stop.py` and `tools/cheats.py` check six of the extras, and `tools/rollback.py` what online play needs. A script's first line can give
options for the rig: `#! -m xms`.

| Option | |
|---|---|
| `-i FILE` | the script |
| `-f N` | stop at frame N (280 after the script's last line) |
| `-c` | run the C routines instead of the original's |
| `-p` | the same with no interpreter, as the port: the original's code cannot run |
| `-v` | run the original, and check the C against it call by call |
| `-vf` | the same, comparing the sign, overflow and parity flags too |
| `-n N` | check N calls of each routine (100), then one in 20, up to 4N in all |
| `-j` | run the original, but change what the markers say is junk |
| `-C FILE` | what the game draws, loads and plays, in order (`tools/calls.py`; `-c` needs `make calls`) |
| `-l` | with `-v`, list each routine and its checks |
| `-s DIR`, `-e N` | save the screen every N frames, as BMP |
| `-H FILE` | a hash of the screen for each frame |
| `-A FILE` | what is sent to the sound hardware, with times in ms |
| `-d FILE` | save the data segment at the end |
| `-cov FILE` | which code ran: a byte for each offset |
| `-b N` | at every frame, or every few, play N more with other keys and go back (`port/moment.h`): the run must stay the same |
| `-S DIR/` | keep saved fights there, for `save` and `load` |
| `-w DIR` | save the files the game wrote |
| `-t` | show DOS calls |
| `-m ems`, `xms`, `none` | the memory it finds (both) |
| `-x EXE`, `-a ARGS` | another program from the folder, such as `SF2.EX_`; its command line |

The game folder is never written to.

## Scripts
One action a line, at a frame, or `+N` frames after the line before. There are 70.09 frames a second.
```
620 tap enter
+140 down right         # until "up right"
+10 stick 0 -1 0 1 0    # joystick 0: x, y (-1 to 1), buttons
+10 six 1 4             # the six buttons extra: player 1 holds heavy punch (game/six.h)
+10 train 1             # the training extra on, or 0 off (game/train.h)
+10 save 1              # save the fight in slot 1, and go on with it (port/state.h)
+90 load 1
+90 rewind 20           # go back 20 of the game's frames, and on from there (port/rewind.h). Needs -S too
+10 cheat 1 3           # the first of the cheats in game/cheat.h is 3
+10 stop 1              # hit stop (game/stop.h)
+10 bosses 1            # the bosses can be chosen, from the next choice on (game/boss.h)
+10 show 1B97           # print a byte in the data segment
+10 poke 3BE0 0         # a byte in the data segment; pokew for a word
```

## The Machine
- 286-class code at 11.93 million instructions a second, each taking the same time.
- VGA mode 13h, text and VESA 105h, 3 MB each of EMS and XMS, two joysticks.
- Sound Blaster (220h, IRQ 7, DMA 1), AdLib and MPU-401. What they are sent is logged, not played.
- DOS 5.0. The clock always says 8 September 1993, 12:00.
