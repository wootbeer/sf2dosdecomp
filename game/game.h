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

/* an object: 48h bytes, for all that is drawn and moves by itself. In most routines si is the one that
 * is meant. fight.h has the rest of it */
#define obj_x V16(si)
#define obj_y V16(si + 2)
#define obj_sprite V16(si + 4)          /* resource */
#define obj_wide V16(si + 8)
#define obj_high V16(si + 0xA)
#define OBJ_FLAGS 0x1C                  /* word */
#define OBJ_FACING 0x1E                 /* bit 2: to the left */
#define OBJ_FIGHTER 0x37                /* times 2 */
#define OBJ_MOVE 0x3D

/* ---- in C, as the original calls them: values in registers ---- */
void ai_info(void), ai_chance(void);
void score_add(void);
void face_other(void);
#endif
