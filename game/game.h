/* game.h - the game's names: its routines, and the variables more than one file uses */
#ifndef GAME_GAME_H
#define GAME_GAME_H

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
#define key_state(sc) V8(0x16D4 + (sc)) /* by scan code. bit 0: pressed since last asked, bit 1: held */
#define blink_slow V8(0x169B)           /* FFh for 30 ticks of every 50, then 0 */
#define stage V16(0x25BE)               /* times 2 */

/* an object (48h bytes), at p in the data segment */
#define OBJ_FLAGS 0x1C                  /* word */
#define OBJ_FACING 0x1E                 /* bit 2: to the left */
#define OBJ_FIGHTER 0x37                /* times 2 */
#define OBJ_MOVE 0x3D

/* ---- still original ---- */
#define RES_LOAD 0x36F0                 /* si: the resource */
#define RES_REMOVE 0x37AF
#define RES_OPEN 0x38E4                 /* si: the resource. es: its segment, cx: its size */
#define RES_CLOSE 0x391C

/* ---- in C, as the original calls them: values in registers ---- */
void rand_next(void);
void ai_info(void), ai_chance(void);
void gfx_line_steps(void), gfx_mark(void), gfx_wait_retrace(void), pal_show(void);
void key_clear_all(void), key_find(void);
void score_add(void);
void num_to_text(void);
void face_other(void);
#endif
