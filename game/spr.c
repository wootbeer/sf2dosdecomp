/* spr.c - sprites: the objects on the screen, sorted and drawn, and what is behind them */
#include "x86.h"
#include "watch.h"

void extras_add(void);

#define OBJECTS 0x1B5A
#define OBJECT_COUNT 32
#define OBJECT_SIZE 0x48
#define END (OBJECTS + OBJECT_COUNT * OBJECT_SIZE)
#define o_x(o) V16(o)
#define o_y(o) V16((o) + 2)
#define o_sprite(o) V16((o) + 4)
#define o_on(o) V16((o) + 6)            /* with OBJ_RELATIVE: the object its place is from */
#define o_run(o) V16((o) + 0xC)         /* its routine, each frame */
#define o_behind(o) V16((o) + 0xE)      /* segment of what was behind it */
#define o_behind_size(o) V16((o) + 0x10)
#define o_drawn_x(o) V16((o) + 0x12)    /* where that goes back to */
#define o_drawn_y(o) V16((o) + 0x14)
#define o_drawn_w(o) V16((o) + 0x16)
#define o_drawn_h(o) V16((o) + 0x18)
#define o_colours(o) V16((o) + 0x1A)
#define o_flags(o) V16((o) + OBJ_FLAGS)
#define o_depth(o) V8((o) + 0x1F)       /* higher is further back */
enum { SHOWN = 1, USED = 2, FLIP_X = 4, FLIP_Y = 8, RELATIVE = 0x10, DRAWN = 0x20, SMALL = 0x100, ASLEEP = 0x800 };

#define draw_list(i) V16(0x245A + (i) * 2)
#define draw_count V16(0x1B58)
#define draw_list_end V16(0x249A)
#define unpack_buffer V16(0x1B56)       /* segment, room for one sprite */
#define UNPACK_SIZE 0x5600
#define spr_ready V8(0x259C)

/* ---- the objects ---- */

static void free_behind(uint16_t o)
{
    if (!o_behind(o)) return;
    es = o_behind(o);
    mem_free();
    o_behind(o) = 0;
}

// @lift 3A32 near junk flags
/* no objects, and memory for one unpacked sprite (_sprInit) */
void obj_init(void)
{
    if (spr_ready) return;
    const uint16_t a = ax;
    for (uint16_t o = OBJECTS; o < END; o++) V8(o) = 0;
    for (int i = 0; i < 0x40; i++) V8(0x245A + i) = 0;
    dx = 0; ax = UNPACK_SIZE;
    mem_alloc();
    if (get_cf()) fatal(0x3A5D);
    unpack_buffer = ax;
    ax = 0x1B52;
    extras_add();
    if (get_cf()) fatal(0x3A6E);
    V16(0x1B50) = ax;
    spr_ready = 0xFF;
    ax = a;
}

// @lift 3A81 near junk flags
/* remove them all, and the buffer */
void obj_close(void)
{
    if (spr_ready != 0xFF) return;
    Cpu keep = cpu;
    for (uint16_t o = OBJECTS; o < END; o += OBJECT_SIZE) {
        if (o_flags(o) & USED) free_behind(o);
        o_flags(o) = 0;
    }
    es = unpack_buffer;
    mem_free();
    cpu = keep;
    spr_ready = 0;
    draw_count = 0;
}

// @lift 3ACB near junk flags
/* start again without any */
void obj_restart(void)
{
    obj_close();
    obj_init();
}

static void add(int with_memory)
{
    for (si = OBJECTS; si < END; si += OBJECT_SIZE) {
        if (o_flags(si) & USED) continue;
        o_run(si) = di;
        o_flags(si) = USED;
        if (with_memory) {
            uint16_t a = ax, d = dx;
            dx = 0; ax = UNPACK_SIZE;
            o_behind_size(si) = ax;
            mem_alloc_evict();
            if (get_cf()) fatal(0x3B0F);
            o_behind(si) = ax;
            ax = a; dx = d;
        }
        set_cf(0);
        return;
    }
    set_cf(1);
}

// @lift 3ADC near junk zf
/* a new object si, whose routine is di. Carry: there is no room (_sprInitSprite) */
void obj_add(void) { add(0); }

// @lift 3AD9 near junk zf
/* the same, with memory for the largest sprite */
void obj_add_big(void) { add(1); }

// @lift 3B1D near junk flags
/* si: a copy of the object si (_sprMakeCopy) */
void obj_copy(void)
{
    uint16_t from = si, d = di;
    di = o_run(si);
    obj_add();
    if (get_cf()) fatal(0x3B29);
    for (int i = 0; i < OBJECT_SIZE; i++) V8(si + i) = V8(from + i);
    o_behind(si) = 0;
    o_flags(si) &= ~DRAWN;
    di = d;
}

// @lift 3B4A near junk flags
/* remove the object si */
void obj_free(void)
{
    uint16_t a = ax, e = es;
    if (o_flags(si) & USED) free_behind(si);
    o_flags(si) = 0;
    ax = a; es = e;
}

// @lift 3BF3 near
/* what was behind them does not have to be put back */
void obj_forget_behind(void)
{
    for (uint16_t o = OBJECTS; o < END; o += OBJECT_SIZE) o_flags(o) &= ~DRAWN;
    set_cf(0); set_zf(0);
}

/* ---- each frame ---- */

// @lift 3C07 near junk ax bx dx flags
/* run each object's routine, and list those to draw */
void obj_run_all(void)
{
    bp = 0;
    di = 0x245A;
    for (cx = OBJECT_COUNT, si = OBJECTS; cx; cx--, si += OBJECT_SIZE) {
        if (!(o_flags(si) & USED) || (o_flags(si) & ASLEEP)) continue;
        uint16_t c = cx, b = bp, d = di, s = si;
        call_asm(o_run(si));
        cx = c; bp = b; di = d; si = s;
        if (!(o_flags(si) & SHOWN)) continue;
        V16(di) = si;
        bp++;
        di += 2;
    }
    draw_count = bp;
    draw_list_end = di;
}

// @lift 3C46 near junk ax bx cx dx si di bp flags
/* sort the list, the furthest back first */
void obj_sort(void)
{
    for (int i = 0; i + 1 < draw_count; i++)
        for (int j = i + 1; j < draw_count; j++) {
            uint16_t a = draw_list(i), b = draw_list(j);
            if (o_depth(a) < o_depth(b)) { draw_list(i) = b; draw_list(j) = a; }
        }
}

/* cx, dx: where the object o is */
static void place(uint16_t o)
{
    cx = o_x(o); dx = o_y(o);
    if (!(o_flags(o) & RELATIVE)) return;
    uint16_t on = o_on(o);
    cx += V16(on) + V16(on + 8);
    dx += V16(on + 2) + V16(on + 0xA);
}

// @lift 3C7A near junk ax bx cx dx si di bp es flags
/* keep what is behind those in the list (_spriSaveBack) */
void obj_keep_behind(void)
{
    for (int i = 0; i < draw_count; i++) {
        const uint16_t o = draw_list(i);
        si = o_sprite(o);
        sprite_size();
        if (get_cf()) fatal(0x3C94);
        uint16_t w = ax, h = bx, size = al * bl;
        if (!o_behind(o)) {
            ax = o_flags(o) & SMALL ? size : UNPACK_SIZE;
            dx = 0;
            o_behind_size(o) = ax;
            mem_alloc_evict();
            if (get_cf()) fatal(0x3CB6);
            o_behind(o) = ax;
        }
        es = o_behind(o);
        mem_lock();
        place(o);
        if (size > o_behind_size(o)) fatal(0x3CF6);
        ax = w; bx = h; si = 0;
        gfx_grab();
        int outside = get_cf();
        es = o_behind(o);
        mem_unlock();
        if (outside) continue;
        o_drawn_w(o) = ax; o_drawn_h(o) = bx;
        o_drawn_x(o) = cx; o_drawn_y(o) = dx;
        o_flags(o) |= DRAWN;
    }
}

// @lift 3BA3 near junk flags
/* put it back, last to first */
void obj_wipe_all(void)
{
    Cpu keep = cpu;
    for (int i = draw_count - 1; i >= 0; i--) {
        const uint16_t o = draw_list(i);
        if (!(o_flags(o) & DRAWN)) continue;
        ax = o_drawn_w(o); bx = o_drawn_h(o);
        cx = o_drawn_x(o); dx = o_drawn_y(o);
        es = o_behind(o);
        mem_lock();
        si = 0;
        gfx_draw_solid();
        es = o_behind(o);
        mem_unlock();
        o_flags(o) &= ~DRAWN;
    }
    cpu = keep;
}

/* ---- drawing ---- */

// @lift 3DEC near
/* Unpack the sprite si to es:0, a byte for each pixel. ax, bx: its size. Its colours go up by the low
 * byte of bp, but colour 0 stays 0 */
void obj_unpack(void)
{
    const uint16_t to = es, d = dx, c = cx;
    const uint8_t add = (uint8_t)bp;
    res_open();
    uint8_t w = M8(es, 0), h = M8(es, 1);
    uint16_t from = 2, at = 0, pairs = (uint16_t)(w * h) / 2;
    do {
        uint8_t two = M8(es, from++);
        uint16_t n = 1;
        if (!two) n = M8(es, from++);   /* that many pairs of clear pixels */
        for (uint16_t i = 0; i < n; i++) {
            SET8(to, at++, two >> 4 ? (two >> 4) + add : 0);
            SET8(to, at++, two & 15 ? (two & 15) + add : 0);
        }
        pairs -= n;
    } while (pairs);
    es = to;
    res_close();
    cx = c; dx = d;
    bp = to;
    ax = w; bx = h;
    flags_logic(0);
}

// @lift 3E5B near junk si di bp flags
/* turn the picture at es:0 (ax wide, bx high) left to right */
void obj_flip_x(void)
{
    uint16_t w = ax & ~1;
    if (ax < 2) return;
    for (uint16_t y = 0; y < bx; y++)
        for (uint16_t a = y * w, b = a + w - 1; a < b; a++, b--) {
            uint8_t t = M8(es, a);
            SET8(es, a, M8(es, b));
            SET8(es, b, t);
        }
}

#define ROW_BUFFER 0x249C

// @lift 3E94 near junk flags
/* and upside down */
void obj_flip_y(void)
{
    uint16_t w = ax & ~1;
    if (ax < 2 || bx < 2) return;
    for (uint16_t a = 0, b = ax * (bx - 1), n = bx / 2; n; n--, a += w, b -= w)
        for (uint16_t x = 0; x < w; x++) {
            V8(ROW_BUFFER + x) = M8(es, a + x);
            SET8(es, a + x, M8(es, b + x));
            SET8(es, b + x, V8(ROW_BUFFER + x));
        }
}

/* draw the sprite si at cx, dx */
static void draw_sprite(int flip_x, int flip_y)
{
    es = unpack_buffer;
    mem_lock();
    obj_unpack();
    if (flip_y) obj_flip_y();
    if (flip_x) obj_flip_x();
    WATCH(WATCH_SPRITE, ax, bx, 0, 0);
    si = 0;
    gfx_draw();
    es = unpack_buffer;
    mem_unlock();
}

// @lift 3DAA near junk flags
/* draw the sprite si at cx, dx with colours bp. Bits in ax: 4 left to right, 8 upside down */
void sprite_draw(void)
{
    if (spr_ready != 0xFF) return;
    Cpu keep = cpu;
    draw_sprite(ax & FLIP_X, ax & FLIP_Y);
    cpu = keep;
}

// @lift 3D29 near junk ax bx cx dx si di bp es flags
/* draw those in the list */
void obj_draw_all(void)
{
    WATCH(WATCH_OBJECTS, 0, 0, 0, 0);
    for (int i = 0; i < draw_count; i++) {
        const uint16_t o = draw_list(i);
        WATCH(WATCH_OBJECT, o, 0, 0, 0);
        place(o);
        uint16_t x = cx, y = dx;
        bp = o_colours(o);
        si = o_sprite(o);
        if (V8(0x259D) != 0xFF) draw_sprite(o_flags(o) & FLIP_X, o_flags(o) & FLIP_Y);
        else {                          /* a test mode: a box around each, and a mark at its corner */
            es = unpack_buffer;
            mem_lock();
            obj_unpack();
            uint16_t w = ax, h = bx;
            if (o_flags(o) & FLIP_Y) obj_flip_y();
            if (o_flags(o) & FLIP_X) obj_flip_x();
            si = 0;
            gfx_draw();
            es = unpack_buffer;
            mem_unlock();
            ax = x; bx = y; cx = w - 1; dx = h - 1; bp = 0x1F1F;
            call_asm(0x18A3);
            cx = dx = 3;
            call_asm(0x18A3);
        }
    }
    WATCH(WATCH_OBJECTS_END, 0, 0, 0, 0);
}

// @lift 3B6C near junk flags
/* a frame: run them, sort them, keep what is behind them and draw them */
void obj_frame(void)
{
    Cpu keep = cpu;
    obj_run_all();
    obj_sort();
    obj_keep_behind();
    obj_draw_all();
    cpu = keep;
}

// @lift 3B89 near junk flags
/* the same, when what is behind them will be drawn again anyway */
void obj_frame_no_keep(void)
{
    Cpu keep = cpu;
    obj_run_all();
    obj_sort();
    obj_draw_all();
    cpu = keep;
}
