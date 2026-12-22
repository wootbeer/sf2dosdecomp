/* game.h - the game's names: its routines, and the variables more than one file uses */
#ifndef GAME_GAME_H
#define GAME_GAME_H
#include "vars.h"
#include "names.h"

/* ---- variables, offsets in the data segment ---- */
#define data_seg V16(0x4A)              /* the data segment itself */
#define screen_buf V16(0x63C)           /* segment of the picture being drawn, 320 x 200 */
#define screen_vga V16(0x63E)           /* segment of the screen */
#define clip_x0 V16(0x642)
#define clip_y0 V16(0x644)
#define clip_x1 V16(0x646)              /* one past the end */
#define clip_y1 V16(0x648)
#define row_at(y) V16(0x652 + (y) * 2)  /* offset of a row in the picture */
#define dirty_all V8(0x1553)            /* the whole picture has changed */
#endif
