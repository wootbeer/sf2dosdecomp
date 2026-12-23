/* spr.c - objects and their sprites. Each frame every object's routine runs, and says whether it is shown. Those
 * that are get sorted, what is behind them is kept to put back before the next frame, and they are drawn */
#include "objects.h"
#include "watch.h"

#define OBJECT_COUNT 32
#define for_each_object(o) for (Object *o = object(OBJECTS); o < object(OBJECTS) + OBJECT_COUNT; o++)
#define listed(i) object(draw_list(i))

#define draw_list_end V16(0x249A)
#define unpack_buffer V16(0x1B56)       /* a block with room for one sprite */
#define UNPACK_SIZE 0x5600
#define spr_ready V8(0x259C)
#define sprites_marked V8(0x259D)        /* FFh: with boxes around them, for testing. It never is */
#define SHADOWS 0x1B52                  /* what extras_add is given for them */
#define shadows_extra V16(0x1B50)

/* ---- the objects ---- */

static void free_behind(Object *o)
{
    if (o->behind) mem_free(o->behind);
    o->behind = 0;
}

/* no objects, and memory for one unpacked sprite (_sprInit) */
void obj_init(void)
{
    if (spr_ready) return;
    for (int i = 0; i < OBJECT_COUNT * (int)sizeof(Object); i++) V8(OBJECTS + i) = 0;
    for (int i = 0; i < OBJECT_COUNT; i++) draw_list(i) = 0;
    unpack_buffer = mem_alloc(UNPACK_SIZE);
    if (!unpack_buffer) fatal(0x3A5D);  /* Can't alloc sprite decomp buffer */
    shadows_extra = extras_add(SHADOWS);
    if (!shadows_extra) fatal(0x3A6E);  /* Out of draw/restore space */
    spr_ready = 0xFF;
}

void obj_close(void)
{
    if (spr_ready != 0xFF) return;
    for_each_object(o) {
        if (o->flags & OBJ_USED) free_behind(o);
        o->flags = 0;
    }
    mem_free(unpack_buffer);
    spr_ready = 0;
    draw_count = 0;
}

void obj_restart(void)
{
    obj_close();
    obj_init();
}

Object *obj_add(uint16_t run)
{
    for_each_object(o) {
        if (o->flags & OBJ_USED) continue;
        o->run = run;
        o->flags = OBJ_USED;
        return o;
    }
    return NULL;
}

Object *obj_add_big(uint16_t run)
{
    Object *o = obj_add(run);
    if (!o) return NULL;
    o->behind_size = UNPACK_SIZE;
    o->behind = mem_alloc_evict(UNPACK_SIZE);
    if (!o->behind) fatal(0x3B0F);      /* Can't alloc grab buffer */
    return o;
}

/* (_sprMakeCopy) */
Object *obj_copy(const Object *of)
{
    Object *o = obj_add(of->run);
    if (!o) fatal(0x3B29);              /* Out of sprite space */
    *o = *of;
    o->behind = 0;
    o->flags &= ~OBJ_DRAWN;
    return o;
}

void obj_free(Object *o)
{
    if (o->flags & OBJ_USED) free_behind(o);
    o->flags = 0;
}

void obj_forget_behind(void) { for_each_object(o) o->flags &= ~OBJ_DRAWN; }

/* ---- each frame ---- */

/* run each object's routine, and list those to draw */
void obj_run_all(void)
{
    int n = 0;
    for_each_object(o) {
        if (!(o->flags & OBJ_USED) || (o->flags & OBJ_ASLEEP)) continue;
        run_object(o);
        if (o->flags & OBJ_SHOWN) draw_list(n++) = address_of(o);
    }
    draw_count = n;
    draw_list_end = DRAW_LIST + n * 2;
}

/* the furthest back first */
void obj_sort(void)
{
    for (int i = 0; i + 1 < draw_count; i++)
        for (int j = i + 1; j < draw_count; j++) {
            const uint16_t a = draw_list(i), b = draw_list(j);
            if (object(a)->depth < object(b)->depth) { draw_list(i) = b; draw_list(j) = a; }
        }
}

/* where it is on the screen */
static void place(const Object *o, int16_t *x, int16_t *y)
{
    *x = o->x; *y = o->y;
    if (!(o->flags & OBJ_RELATIVE)) return;
    const Object *on = object(o->on);
    *x += on->x + on->off_x;
    *y += on->y + on->off_y;
}

/* keep what is behind those in the list (_spriSaveBack) */
void obj_keep_behind(void)
{
    for (int i = 0; i < draw_count; i++) {
        Object *o = listed(i);
        uint16_t w, h;
        if (sprite_size(o->sprite, &w, &h)) fatal(0x3C94);      /* Sprite size too big */
        const uint16_t size = w * h;
        if (!o->behind) {
            o->behind_size = o->flags & OBJ_SMALL ? size : UNPACK_SIZE;
            o->behind = mem_alloc_evict(o->behind_size);
            if (!o->behind) fatal(0x3CB6);      /* Can't alloc grab buffer */
        }
        if (size > o->behind_size) fatal(0x3CF6);       /* Grabbing too much */
        int16_t x, y;
        Part part;
        place(o, &x, &y);
        const int any = gfx_grab(mem_lock(o->behind), 0, x, y, w, h, &part);
        mem_unlock(o->behind, CHANGED);
        if (!any) continue;             /* it is not on the screen */
        o->drawn_x = part.x; o->drawn_y = part.y;
        o->drawn_wide = part.w; o->drawn_high = part.h;
        o->flags |= OBJ_DRAWN;
    }
}

/* last to first */
void obj_wipe_all(void)
{
    for (int i = draw_count - 1; i >= 0; i--) {
        Object *o = listed(i);
        if (!(o->flags & OBJ_DRAWN)) continue;
        gfx_draw_solid(mem_lock(o->behind), 0, o->drawn_x, o->drawn_y, o->drawn_wide, o->drawn_high);
        mem_unlock(o->behind, CHANGED);
        o->flags &= ~OBJ_DRAWN;
    }
}

/* ---- drawing ---- */

/* Unpack a sprite to `to`, a byte for each pixel. Each byte of it is two pixels, of 16 colours; a 0 is followed by
 * how many pairs of clear ones there are. first_colour is added to all but colour 0 */
void obj_unpack(uint16_t sprite, uint16_t to, uint8_t first_colour, uint16_t *wide, uint16_t *high)
{
    const uint16_t from = res_open(sprite);
    *wide = M8(from, 0); *high = M8(from, 1);
    uint16_t next = 2, at = 0, pairs = *wide * *high / 2;
    do {
        const uint8_t two = M8(from, next++), left = two >> 4, right = two & 15;
        const uint16_t n = two ? 1 : M8(from, next++);
        for (uint16_t i = 0; i < n; i++) {
            SET8(to, at++, left ? left + first_colour : 0);
            SET8(to, at++, right ? right + first_colour : 0);
        }
        pairs -= n;
    } while (pairs);
    res_close(sprite);
    const uint8_t *own = game_own_sprite ? game_own_sprite(sprite) : 0;
    if (own) for (int i = 0; i < *wide * *high; i++) SET8(to, i, own[i] ? own[i] + first_colour : 0);
}

/* turn a picture left to right */
void obj_flip_x(uint16_t picture, uint16_t wide, uint16_t high)
{
    wide &= ~1;
    if (!wide) return;
    for (uint16_t y = 0; y < high; y++)
        for (uint16_t a = y * wide, b = a + wide - 1; a < b; a++, b--) {
            const uint8_t c = M8(picture, a);
            SET8(picture, a, M8(picture, b));
            SET8(picture, b, c);
        }
}

#define row_buffer(x) V8(0x249C + (x))

/* and upside down */
void obj_flip_y(uint16_t picture, uint16_t wide, uint16_t high)
{
    const uint16_t w = wide & ~1;
    if (!w || high < 2) return;
    for (uint16_t a = 0, b = wide * (high - 1), n = high / 2; n; n--, a += w, b -= w)
        for (uint16_t x = 0; x < w; x++) {
            row_buffer(x) = M8(picture, a + x);
            SET8(picture, a + x, M8(picture, b + x));
            SET8(picture, b + x, row_buffer(x));
        }
}

static void draw_sprite(uint16_t sprite, int16_t x, int16_t y, uint16_t colours, int flip, uint16_t *w, uint16_t *h)
{
    const uint16_t picture = mem_lock(unpack_buffer);
    obj_unpack(sprite, picture, colours, w, h);
    if (flip & OBJ_FLIP_Y) obj_flip_y(picture, *w, *h);
    if (flip & OBJ_FLIP_X) obj_flip_x(picture, *w, *h);
    WATCH(WATCH_SPRITE, *w, *h, x, y, picture, sprite, colours, flip);
    gfx_draw(picture, 0, x, y, *w, *h);
    mem_unlock(unpack_buffer, CHANGED);
}

void sprite_draw(uint16_t sprite, int16_t x, int16_t y, uint16_t colours, int flip)
{
    uint16_t w, h;
    if (spr_ready == 0xFF) draw_sprite(sprite, x, y, colours, flip, &w, &h);
}

/* those in the list */
void obj_draw_all(void)
{
    WATCH(WATCH_OBJECTS, 0);
    for (int i = 0; i < draw_count; i++) {
        const Object *o = listed(i);
        int16_t x, y;
        uint16_t w, h;
        WATCH(WATCH_OBJECT, draw_list(i));
        place(o, &x, &y);
        draw_sprite(o->sprite, x, y, o->colours, o->flags, &w, &h);
        if (sprites_marked == 0xFF) {    /* a box around each, and a mark at its corner */
            test_box(x, y, w - 1, h - 1);
            test_box(x, y, 3, 3);
        }
    }
    WATCH(WATCH_OBJECTS_END, 0);
}

void obj_frame(void)
{
    obj_run_all();
    obj_sort();
    obj_keep_behind();
    obj_draw_all();
}

void obj_frame_no_keep(void)
{
    obj_run_all();
    obj_sort();
    obj_draw_all();
}
