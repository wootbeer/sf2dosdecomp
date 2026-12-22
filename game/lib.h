/* lib.h - what the rest of the game is built on: files, memory, resources, the picture, text and time.
 *
 * An address (uint16_t) is an offset in the game's data segment, if there is no segment (seg) with it. A
 * resource is a number of names.h */
#ifndef GAME_LIB_H
#define GAME_LIB_H
#include <stdint.h>

/* ---- files and memory from DOS (dosfile.c) ---- */
int file_open(uint16_t name);           /* to read. A handle, or -1 */
int file_create(uint16_t name);
void file_close(int file);
int file_read(int file, uint16_t seg, uint16_t at, uint16_t count);     /* 1: done, 0: DOS says no */
int file_write(int file, uint16_t seg, uint16_t at, uint16_t count);
int file_seek(int file, uint32_t place);
#define FILE_ERROR 0xFFFFFFFFu
uint32_t file_tell(int file);           /* the place in it, or FILE_ERROR */
uint32_t file_size(int file);
uint16_t dos_alloc(uint32_t bytes);     /* a segment, or 0 */
int dos_free(uint16_t seg);

/* ---- memory (mem.c) ---- */
uint16_t mem_alloc(uint32_t bytes);     /* a block, or 0 if there is no room */
uint16_t mem_alloc_evict(uint32_t bytes);       /* the same, but it lets go of old resources to make room */
int mem_free(uint16_t block);           /* 1: done */
uint16_t mem_lock(uint16_t block);      /* the segment to use it at, until it is unlocked */
enum { NOT_CHANGED = 0, CHANGED = 1 };
void mem_unlock(uint16_t block, int changed);
void mem_dos_only(void);                /* new blocks are to be in DOS memory */
void mem_keep_choice(void), mem_choice_back(void);      /* remember where they go, and go back to that */

/* ---- resources (res.c, dec.c) ---- */
void res_load(uint16_t res), res_remove(uint16_t res), res_keep(uint16_t res);
uint16_t res_open(uint16_t res);        /* load it if it is not, and give its segment, to use until it is closed */
void res_close(uint16_t res);
int res_evict(uint16_t bytes);          /* let go of the one not used for longest. 0: there is none */
void res_load_list(uint16_t list), res_remove_list(uint16_t list);      /* words, 0 ends them */
void res_load_some(uint16_t list, int count), res_remove_some(uint16_t list, int count);
void res_copy(uint16_t res, uint16_t to_seg, uint16_t bytes);
void res_free_all(void), res_free_most(void), res_tick(void);
void dec_init(void), dec_close(void);
void dec_load(int how, uint16_t entry, int file);

/* ---- the picture (gfx.c): 320 x 200, a byte a pixel ---- */
void gfx_clear(uint8_t colour);
void gfx_show(void);                    /* what has changed goes to the screen */
void gfx_mark(uint16_t x, uint16_t y, uint16_t w, uint16_t h);  /* this has changed */
void gfx_mark_all(void), gfx_mark_none(void);
void gfx_box(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t colours);         /* two colours, by turns */
void gfx_plot(uint16_t x, uint16_t y, uint8_t colour);
void gfx_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t colour);
/* pixels at seg:from, to x, y. gfx_draw leaves out colour 0 */
void gfx_draw_solid(uint16_t seg, uint16_t from, int16_t x, int16_t y, uint16_t w, uint16_t h);
void gfx_draw(uint16_t seg, uint16_t from, int16_t x, int16_t y, uint16_t w, uint16_t h);
void gfx_draw_res(uint16_t res, int16_t x, int16_t y, uint16_t w, uint16_t h);          /* solid */
/* the part of a box that is inside the window */
typedef struct {
    uint16_t x, y, w, h;
    uint16_t at;                        /* where it is in the picture */
    uint16_t from, skip;                /* its first pixel, and how many to leave out after each row */
} Part;
int gfx_clip(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t from, Part *part);    /* 0: none of it is */
/* copy from the picture */
int gfx_grab(uint16_t seg, uint16_t to, int16_t x, int16_t y, uint16_t w, uint16_t h, Part *part);
/* how to go along a line: `count` steps of x and y, in 65536ths */
typedef struct { uint32_t x, y; uint16_t count; } Steps;
Steps gfx_line_steps(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void gfx_wait_retrace(void);

/* the palette: count colours from first on */
void pal_load(uint16_t res, uint16_t first, uint16_t count);
void pal_load_once(uint16_t res, uint16_t first, uint16_t count);         /* and let go of it */
void pal_show(uint8_t first, uint16_t count), pal_show_all(void);
void pal_grey(uint16_t first, uint16_t count);
void pal_dim(uint16_t first, uint16_t count, uint8_t percent);          /* of the kept ones' brightness */
void pal_keep_and_dim(uint16_t first, uint16_t count, uint8_t percent);
void pal_fade_in(uint16_t steps), pal_fade_out(uint16_t steps);         /* the colours last chosen */
void pal_fade_in_all(uint16_t steps), pal_fade_out_all(uint16_t steps);
void pal_fade_out_part(uint16_t first, uint16_t count, uint16_t steps);

/* ---- text (fnt.c): a font is a FONT_ number, with SOLID or CLEAR ---- */
enum { FONT_SMALL = 0, FONT_TEXT = 2, FONT_TALL = 3, FONT_LARGE = 4, FONT_LARGE_THIN = 5, CLEAR = 0x4000, SOLID = 0x8000 };
uint16_t font_char(uint8_t c, uint16_t x, uint16_t y, uint16_t font);           /* the x after it */
uint16_t font_text(uint16_t text, uint16_t x, uint16_t y, uint16_t font);
/* strings that stay on the screen, over what moves */
uint16_t str_add(uint16_t text, uint16_t x, uint16_t y, uint16_t font);         /* the string, or 0 */
void str_remove(uint16_t string);
void str_init(void), str_close(void), str_draw_all(void), str_wipe_all(void);

/* ---- what else is drawn over the stage (extras.c) ---- */
void extras_clear(void), extras_draw(void), extras_restore(void);
uint16_t extras_add(uint16_t routines);         /* its place, or 0 if there is no room */
int sprite_size(uint16_t res, uint16_t *w, uint16_t *h);        /* 1: it is too big */

/* ---- small things (util.c) ---- */
uint16_t rand_next(void);               /* a random number */
void rand_seed(void);
void mem_clear(uint16_t seg, uint16_t at, uint16_t count);
void num_to_text(uint32_t n, uint16_t digits, uint16_t to);     /* spaces for the zeros in front */
uint16_t text_length(uint16_t text);
uint16_t text_copy(uint16_t from, uint16_t to);         /* the end of it: where its 0 is */
/* angles: 10000h to the circle, 0 is up, 4000h is right */
uint16_t angle(int16_t right, int16_t up);
int16_t sine(uint16_t angle), cosine(uint16_t angle);

/* ---- time (clk.c) ---- */
void blink_tick(void), countdown_tick(void), clock_tick(void);
void countdown_start(uint16_t halves);  /* of a second. countdown_done says when it is over */
void countdown_stop(void);
void ticks_start(void), frame_begin(void), frame_wait(void), frame_end(void);
void clock_set(uint8_t seconds, uint8_t ticks);         /* ticks: how long a second is */
void clock_go(void), clock_stop(void), clock_show(void), clock_check(void);
#endif
