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

/* ---- in C, as the original calls them: values in registers ---- */
void rand_next(void);
void ai_info(void), ai_chance(void);
void gfx_line_steps(void), gfx_line_steps_from_0(void), gfx_mark(void), gfx_wait_retrace(void), pal_show(void);
void key_clear_all(void), key_find(void);
void file_open(void), file_read(void), file_seek(void), file_close(void), dos_alloc(void), dos_free(void);
void font_char(void), font_text(void), str_free(void);
void gfx_clip(void), gfx_draw_solid(void), gfx_draw(void), gfx_draw_small(void), gfx_grab(void), gfx_draw_res(void);
void mem_keep_choice(void), mem_dos_only(void), mem_choice_back(void);
void mem_alloc(void), mem_alloc_evict(void), mem_free(void);
void mem_lock(void), mem_unlock(void), mem_lock_ax(void), mem_unlock_ax(void), mem_unlock_same_ax(void);
void res_load(void), res_remove(void), res_open(void), res_close(void), res_evict(void), res_keep(void), res_copy(void), dec_load(void);
void obj_unpack(void), obj_free(void), obj_forget_behind(void), sprite_size(void);
void gfx_mark_none(void), gfx_clear(void), mem_clear(void), dec_init(void), dec_close(void), file_size(void), res_free_all(void);
void gfx_mark_all(void), pal_load(void), res_load_some(void), res_remove_some(void);
void text_length(void);
void score_add(void);
void num_to_text(void);
void face_other(void);
#endif
