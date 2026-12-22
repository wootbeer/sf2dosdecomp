# File formats

All numbers are little-endian. `tools/sf2res.py` reads everything here.

## INDEX.SF2
Where every resource is.
- 0000: eight 16-byte names of data files. Four are used: `sprite1.sf2`, `sprite2.sf2`,
  `general.sf2`, `backdrop.sf2`.
- 0080: 17 bytes per resource, 3749 of them:

| Offset | Size | |
|---|---|---|
| 0 | 1 | high 4 bits: the data file (0-3). Low 4 bits: how it is packed (0 stored, 3 LZW) |
| 1 | 3 | offset in the data file |
| 4 | 2 | size in the data file |
| 6 | 11 | name, padded with spaces |

The program refers to a resource by a number, FFFFh less its place in the index (`398F`):
0F2B8h is number 3399, `palGENERAL`. `tools/gen_asm.py` writes the names next to the numbers in
the source. In memory an entry is 11 bytes, without the name.

## Packed resources
A word with the unpacked size, then LZW codes, lowest bit first (`_decMth3` at 87C7, the loop at
8850).
- Codes start at 9 bits. Below 100h: that byte. From 101h: a string made earlier, the string before
  plus one byte.
- 100h is followed by 2 bits: 0 makes the codes one bit wider, 1 empties the table and goes back to
  9 bits, 2 or 3 is the end.

## Resource types
By the first three letters of the name:

| Type | Count | |
|---|---|---|
| `spr` | 3223 | sprites |
| `lin` | 327 | pictures, a byte per pixel, no header |
| `pal` | 96 | palettes: red, green, blue, 0-63 each |
| `voc` | 30 | digitised sounds, Creative Voice files |
| `mit` | 13 | music and effects as standard MIDI files (one track, 96 ticks a beat) |
| `tun` | 17 | PC speaker tunes and effects: pairs of words, looks like PIT divisor and length |
| `ani` | 12 | a fighter's poses, 42 bytes each: two sprites (number, x, y, x when turned), 4 boxes, their sizes |
| `frm` | 12 | a fighter's animations: 4 bytes for each action (where its frames are, flags), then frames of 4 bytes (pose, x, y, flags) up to FFh |
| `ait` | 12 | a fighter's tables, by 11 words at the start: moves and their actions, what the computer does, damage, moves by button. The bosses have none by button |
| `fnt` | 6 | fonts (not decoded yet) |
| `drv` | 1 | a Sound Blaster driver. Not the same as `SBDRIVER.DRV` |

### spr
A byte each of width and height, then the rows, 4 bits per pixel, left pixel first. A zero byte is
followed by a count: that many zero bytes (each two clear pixels). Colour 0 is clear.

Fighters are drawn in two halves: `sprRYUTT001` is a top, `sprRYUTB001` a bottom. Fighters by name:
RYUT, KENN, CHLI, GUIL, HOND, BLAN, ZANG, DHAL, BALR, VEGA, SAGE, BISO. Their palettes are
`pal<name>T001` for player 1 and `T002` for player 2.

### Stages
A stage is strips 64 pixels wide, side by side: `lin<stage>TOP0`... are 176 high, `lin<stage>BOT0`...
are the floor below, 56 high. So a stage is 640 x 232 (the bonus stages, with five strips, 320 x 232).
`pal<stage>TOP0` fills the end of the 256 colours: 144 of them (from 70h) or 224 (from 20h).

| Stage | | Stage | |
|---|---|---|---|
| JAP1, JAP2 | Japan | SPAI | Spain |
| USA1, USA2, USA3 | USA | THA1, THA2 | Thailand |
| BRAZ | Brazil | BARL | bonus: barrels |
| CHIN | China | CARB | bonus: car |
| INDI | India | BON3 | bonus: drums |
| USSR | USSR | | |

## Other files
- `EXTRAS.SF2`: a count, then the words of the manual check, 9 bytes each: four key bytes, then the
  word's four letters XORed with them and an end byte.
- `HIGHSCOR.SF2`: five entries: a 32-bit score, a place (`1ST`), a name.
- `CONFIG.SF2`: 47 bytes of settings: options, sound device and the keys.
- `SBDRIVER.DRV`: Sound Blaster driver, loaded and called by far calls.
