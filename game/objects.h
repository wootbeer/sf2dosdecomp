/* objects.h - objects: all that is drawn over the stage and moves by itself (spr.c), and the stage behind them
 * (bak.c). An object lies in the game's data segment, and the original's records and lists have its address there */
#ifndef GAME_OBJECTS_H
#define GAME_OBJECTS_H
#include <stddef.h>
#include "memory.h"

typedef struct __attribute__((packed, may_alias)) {
    int16_t x, y;                       /* in the stage, or from `on` */
    uint16_t sprite;                    /* resource */
    uint16_t on;                        /* the object it goes with, if it is RELATIVE */
    int16_t off_x, off_y;               /* those that go with this one are this far from it */
    uint16_t run;                       /* its routine for each frame: where the original has it */
    uint16_t behind, behind_size;       /* a block for the picture behind it */
    int16_t drawn_x, drawn_y;           /* where that goes back to */
    uint16_t drawn_wide, drawn_high;
    uint16_t colours;                   /* the first of its 16, twice: 7070h is 70h */
    uint16_t flags;                     /* OBJ_ */
    uint8_t facing;                     /* 4: to the left */
    uint8_t depth;                      /* higher is further back */
    uint8_t own[0x28];                  /* what its routine keeps */
} Object;
_Static_assert(sizeof(Object) == 0x48, "an object");

enum { OBJ_SHOWN = 1, OBJ_USED = 2, OBJ_FLIP_X = 4, OBJ_FLIP_Y = 8, OBJ_RELATIVE = 0x10, OBJ_DRAWN = 0x20,
       OBJ_SMALL = 0x100, OBJ_CAN_BREAK = 0x200, OBJ_CAN_HURT = 0x400, OBJ_ASLEEP = 0x800,
       OBJ_IS_SHOT = 0x1000, OBJ_BURNS = 0x2000 };

static inline Object *object(uint16_t at) { return (Object *)&V8(at); }
static inline uint16_t address_of(const void *in_data) { return (const uint8_t *)in_data - &V8(0); }

/* ---- objects (spr.c) ---- */
void obj_init(void), obj_close(void), obj_restart(void);
Object *obj_add(uint16_t run);          /* a new one, or NULL if there is no room */
Object *obj_add_big(uint16_t run);      /* the same, with memory for the largest sprite */
Object *obj_copy(const Object *of);
void obj_free(Object *o);
void obj_frame(void);                   /* a frame: run them all, and draw them */
void obj_frame_no_keep(void);           /* the same, when what is behind them will be drawn again anyway */
void obj_wipe_all(void);                /* put back what was behind them */
void obj_forget_behind(void);           /* that does not have to be put back */
/* draw a sprite. flip: OBJ_FLIP_X and OBJ_FLIP_Y */
void sprite_draw(uint16_t sprite, int16_t x, int16_t y, uint16_t colours, int flip);

/* ---- the stage (bak.c) ---- */
void back_load(uint16_t which);
void back_palette(void);
void back_frame(uint16_t scroll_x, uint16_t scroll_y);
void back_close(void);

/* only for spr.c and bak.c, and the checks of them */
void obj_run_all(void), obj_sort(void), obj_keep_behind(void), obj_draw_all(void);
void obj_unpack(uint16_t sprite, uint16_t to, uint8_t first_colour, uint16_t *wide, uint16_t *high);
void obj_flip_x(uint16_t picture, uint16_t wide, uint16_t high), obj_flip_y(uint16_t picture, uint16_t wide, uint16_t high);
void back_draw(uint16_t scroll_x, uint16_t y);
/* those that call the original's routines by address (regs/spr.c) */
void run_object(Object *o);
void stage_begins(uint8_t *seconds, uint8_t *ticks), stage_moves(void), stage_ends(void);
void test_box(int16_t x, int16_t y, uint16_t wide, uint16_t high);
#endif
