/* obj.c - lists of objects, and of what draws the stage */
#include "x86.h"

#define OBJECTS 0x1B5A
#define OBJECT_COUNT 32
#define OBJECT_SIZE 0x48

// @lift 3BF3 near
/* clear flag 20h of every object */
void obj_clear_20(void)
{
    for (int i = 0; i < OBJECT_COUNT; i++) V16(OBJECTS + i * OBJECT_SIZE + OBJ_FLAGS) &= ~0x20;
    set_cf(0); set_zf(0);
}

/* What else to draw over the stage: each one points at two routines, one to draw it and one to put
 * back what was there. */
#define EXTRAS 0x259E
#define EXTRA_COUNT 16

// @lift 4084 near
void extras_clear(void)
{
    for (int i = 0; i < EXTRA_COUNT; i++) SET16(data_seg, EXTRAS + i * 2, 0);
    ax = cx = 0;
    di = EXTRAS + EXTRA_COUNT * 2;
    es = data_seg;
    flags_logic(0);
}

// @lift 4093 near
/* add the one at ax: ax is its place in the list. Carry: no room */
void extras_add(void)
{
    for (uint16_t e = EXTRAS; e < EXTRAS + EXTRA_COUNT * 2; e += 2)
        if (!V16(e)) {
            V16(e) = ax;
            ax = e;
            flags_logic(0);
            return;
        }
    set_cf(1); set_zf(0);
}

/* call routine `which` of the one at e, if it has it */
static void extra_call(uint16_t e, int which)
{
    ax = V16(e);
    flags_logic(ax);
    if (!ax) return;
    di = ax;
    ax = V16(di + which * 2);
    flags_logic(ax);
    if (ax) call_asm(ax);
}

// @lift 40B0 near
/* the first routine of each, in order */
void extras_draw(void)
{
    uint16_t a = ax, c = cx, s = si;
    for (int i = 0; i < EXTRA_COUNT; i++) {
        cx = EXTRA_COUNT - i;
        si = EXTRAS + (i + 1) * 2;
        extra_call(EXTRAS + i * 2, 0);
    }
    ax = a; cx = c; si = s;
}

// @lift 40D2 near
/* the second routine of each, last to first */
void extras_restore(void)
{
    uint16_t a = ax, c = cx, s = si;
    for (int i = EXTRA_COUNT - 1; i >= 0; i--) {
        cx = i + 1;
        si = EXTRAS + i * 2;
        extra_call(si, 1);
    }
    ax = a; cx = c; si = s;
}

/* do something with each resource of the list at di, which ends with 0 */
static void each_resource(uint16_t what)
{
    uint16_t d = di, s = si;
    while ((si = V16(di)) != 0) {
        flags_logic(si);
        call_asm(what);
        di += 2;
    }
    flags_logic(0);
    di = d; si = s;
}

// @lift 38A0 near
void res_load_list(void) { each_resource(RES_LOAD); }

// @lift 38B3 near
void res_remove_list(void) { each_resource(RES_REMOVE); }

// @lift 38C6 near
/* load the cx resources of the list at di */
void res_load_some(void)
{
    uint16_t d = di, s = si;
    do {
        si = V16(di);
        call_asm(RES_LOAD);
        di = flags_add(di, 2);
    } while (--cx);
    di = d; si = s;
}

// @lift 3974 near
/* copy the resource si to segment ax */
void res_copy(void)
{
    uint16_t to = ax, c = cx, e = es;
    call_asm(RES_OPEN);
    for (int i = 0; i < cx; i++) SET8(to, i, M8(es, i));
    es = e; cx = c;
    call_asm(RES_CLOSE);
}

// @lift 3F05 near
/* al, bl: the width and height of the sprite si. Carry: it is too big */
void sprite_size(void)
{
    uint16_t e = es;
    ah = 0; bh = 0;
    flags_logic(0);
    call_asm(RES_OPEN);
    al = M8(es, 0);
    bl = M8(es, 1);
    call_asm(RES_CLOSE);
    uint16_t size = al * bl;
    set_cf(size >= 0x5600); set_zf(size == 0x5600);
    es = e;
}

// @lift 3EF9 near
/* the same, in cx and dx */
void sprite_size_cx(void)
{
    uint16_t a = ax, b = bx;
    sprite_size();
    cx = ax; dx = bx;
    ax = a; bx = b;
}
