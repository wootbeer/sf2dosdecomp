/* gfx.c - the screen: the picture, the palette, what has changed, lines and boxes */
#include "x86.h"
#include "watch.h"

void (*game_watch)(int what, uint16_t a, uint16_t b, uint16_t c, uint16_t d);

#define WIDTH 320
#define HEIGHT 200

/* ---- the picture ---- */

// @lift 17A6 near
/* fill the picture with colour al */
void gfx_clear(void)
{
    for (int i = 0; i < WIDTH * HEIGHT; i++) SET8(screen_buf, i, al);
    dirty_all = 0xFF;
    flags_logic(0);
}

// @lift 1B94 near
void gfx_mark_all(void) { dirty_all = 0xFF; }

/* Each row has two spans to copy to the screen, from and to (one past). None: from is 7FFFh. Only
 * the first of the two is ever marked. */
#define SPANS 0x902
#define NO_SPAN 0x7FFF

// @lift 1C39 near
/* nothing has changed */
void gfx_mark_none(void)
{
    for (int i = 0; i < HEIGHT * 2; i++) {
        SET16(data_seg, SPANS + i * 4, NO_SPAN);
        SET16(data_seg, SPANS + i * 4 + 2, 0);
    }
}

static void mark(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (dirty_all) { set_cf(0); set_zf(0); return; }
    uint16_t end = x + w, span = SPANS + y * 8;
    do {
        if (V16(span) == NO_SPAN) { V16(span) = x; V16(span + 2) = end; }
        else {
            if (x < V16(span)) V16(span) = x;
            if (end > V16(span + 2)) V16(span + 2) = end;
        }
        span = flags_add(span, 8);
    } while (--h);
}

// @lift 20B9 near
/* mark the box at cx, di as changed: dx wide, bx high */
void gfx_mark(void) { mark(cx, di, dx, bx); }

// @lift 20A5 near
/* the same for a box at ax, bx: cx wide, dx high */
void gfx_mark_box(void) { mark(ax, bx, cx, dx); }

/* 1024 x 768: the picture goes in the middle, a row at a time, in 64 KB pages */
static void show_vesa(void)
{
    uint16_t page = 0xFFFF;
    for (int y = 0; y < HEIGHT; y++) {
        int line = 284 + y;
        if (line >> 6 != page) {
            page = line >> 6;
            uint16_t s = ds, e = es;
            ax = 0x4F05; bx = 0; dx = page;
            dos_int(0x10);
            ds = s; es = e;
        }
        for (int x = 0; x < WIDTH; x++) SET8(es, 0x7160 + y * 1024 + x, M8(screen_buf, y * WIDTH + x));
    }
    set_cf(0); set_zf(0);
}

// @lift 1BBA near
/* copy what has changed to the screen */
void gfx_show(void)
{
    WATCH(WATCH_SHOW, 0, 0, 0, 0);
    Cpu keep = cpu;
    es = screen_vga;
    if (V8(0x1550) == 0xFF) show_vesa();
    else if (dirty_all) {
        for (int i = 0; i < WIDTH * HEIGHT; i++) SET8(es, i, M8(screen_buf, i));
        flags_logic(0);
    } else {
        for (int y = 0; y < HEIGHT; y++)
            for (int n = 0; n < 2; n++) {
                uint16_t from = V16(SPANS + y * 8 + n * 4), to = V16(SPANS + y * 8 + n * 4 + 2);
                if ((int16_t)(to - from) <= 0) continue;
                for (int x = from; x < to; x++) SET8(es, y * WIDTH + x, M8(screen_buf, y * WIDTH + x));
            }
        set_cf(0); set_zf(0);
    }
    keep.flags = cpu.flags;
    cpu = keep;
    dirty_all = 0;
    gfx_mark_none();
}

// @lift 2014 near
/* Cut the picture at cx, dx (ax wide, bx high, its pixels at si) to the window. Carry: none of it is
 * inside. Else ax: where in the picture to draw, cx, di: x and y, dx, bx: the size left, si: the first
 * pixel, bp: pixels to skip after each row. */
void gfx_clip(void)
{
    int16_t x = cx, y = dx, w = ax, h = bx;
    const int16_t x0 = clip_x0, x1 = clip_x1, y0 = clip_y0, y1 = clip_y1;
    bp = 0;
    if (x >= x1) { set_zf(x == x1); set_cf(1); return; }
    if (y >= y1) { set_zf(y == y1); set_cf(1); return; }
    if ((int16_t)(x + w) <= x0) { ax = x + w; set_zf((int16_t)ax == x0); set_cf(1); return; }
    if ((int16_t)(y + h) <= y0) { bx = y + h; set_zf((int16_t)bx == y0); set_cf(1); return; }
    if (y < y0) {
        si += (uint16_t)(y0 - y) * (uint16_t)w;
        h -= y0 - y;
        y = y0;
    }
    if ((int16_t)(y + h) > y1) h = y1 - y;
    if (x < x0) {
        bp = x0 - x;
        si += bp;
        w -= bp;
        x = x0;
    }
    if ((int16_t)(x + w) > x1) {
        int16_t over = x + w - x1;
        bp += over;
        w -= over;
    }
    ax = flags_add(row_at((uint16_t)y), x);
    cx = x; di = y; dx = w; bx = h;
    set_cf(0);
}

/* ---- lines and boxes ---- */

// @lift 185C near
/* fill the box at ax, bx (cx wide, dx high) with the two colours in bp, by turns across */
void gfx_box(void)
{
    mark(ax, bx, cx, dx);
    uint16_t at = row_at(bx) + ax;
    uint16_t rows = dx, wide = cx;
    uint8_t even = (uint8_t)bp, odd = bp >> 8;
    WATCH(WATCH_BOX, at, wide, rows, bp);
    do {
        for (uint16_t x = 0; x < wide; x++) SET8(screen_buf, at + x, x & 1 ? odd : even);
        at = flags_add(at, WIDTH);
    } while (--rows);
    set_zf(1);
}

static void plot(uint16_t x, uint16_t y, uint8_t colour)
{
    flags_cmp(x, WIDTH);
    if (x >= WIDTH) return;
    flags_cmp(y, HEIGHT);
    if (y >= HEIGHT) return;
    SET8(screen_buf, row_at(y) + x, colour);
    flags_cmp(dirty_all, 0xFF);
    if (dirty_all != 0xFF) mark(x, y, 1, 1);
}

// @lift 1921 near
/* a dot of colour al at cx, dx, if that is on the screen */
void gfx_plot(void) { plot(cx, dx, al); }

// @lift 7F68 near
/* The steps from ax, bx to cx, dx: bx:ax across and cx:dx down, in 65536ths, bp times. One of the two
 * is a whole 1 or -1. A line that is level, upright or at 45 degrees has no fractions. */
void gfx_line_steps(void)
{
    int16_t across = cx - ax, down = dx - bx;
    uint16_t w = across < 0 ? -across : across, h = down < 0 ? -down : down;
    int16_t sx = (across > 0) - (across < 0), sy = (down > 0) - (down < 0);
    ax = dx = 0;
    bx = sx; cx = sy;
    bp = sx ? w : h;
    if (sx && sy && w != h) {
        if ((int16_t)w > (int16_t)h) {
            uint32_t step = ((uint32_t)h << 16) / w;
            dx = sy < 0 ? -step : step;
            cx = sy < 0 ? -1 : 0;
        } else {
            uint32_t step = ((uint32_t)w << 16) / h;
            ax = sx < 0 ? -step : step;
            bx = sx < 0 ? -1 : 0;
            bp = h;
        }
    }
    flags_logic(0);
}

// @lift 7F64 near
/* the same, from 0, 0 */
void gfx_line_steps_from_0(void)
{
    ax = bx = 0;
    gfx_line_steps();
}

#define line_colour V16(0x1546)
#define line_x V32(0x1548)              /* in 65536ths */
#define line_y V32(0x154C)

// @lift 18D2 near
/* a line from ax, bx up to but not including cx, dx, colour bp */
void gfx_line(void)
{
    Cpu keep = cpu;
    dirty_all = 0xFF;
    line_colour = bp;
    line_x = (uint32_t)ax << 16;
    line_y = (uint32_t)bx << 16;
    gfx_line_steps();
    uint32_t step_x = (uint32_t)bx << 16 | ax, step_y = (uint32_t)cx << 16 | dx;
    uint16_t n = bp;
    int carry;
    do {
        plot(line_x >> 16, line_y >> 16, (uint8_t)line_colour);
        line_x += step_x;
        carry = line_y + step_y < line_y;
        line_y += step_y;
    } while (--n);
    cpu = keep;
    set_cf(carry); set_zf(1);
}

/* ---- the palette ---- */
#define PAL 0xF46                       /* red, green, blue: 0 to 63 */
#define PAL_KEPT 0x1246                 /* a copy, while it fades */
#define PAL_SIZE 0x300
#define fade_first V16(0xF42)           /* which colours fade */
#define fade_count V16(0xF44)

// @lift 1959 near
/* wait for the next vertical retrace to begin */
void gfx_wait_retrace(void)
{
    while (inb(0x3DA) & 8) spend(4);
    while (!(inb(0x3DA) & 8)) spend(4);
    set_cf(0); set_zf(0);
}

/* send colours to the VGA */
static void show_colours(uint8_t first, uint16_t count)
{
    uint16_t from = PAL + first * 3;
    cli();
    while (count--) {
        outb(0x3C8, first++);
        for (int i = 0; i < 3; i++) outb(0x3C9, V8(from++));
    }
    sti();
    set_cf(0); set_zf(first == 0);
}

// @lift 1B65 near
/* cx colours from bx on, to the VGA */
void pal_show(void)
{
    if (cx) show_colours((uint8_t)bx, cx);
}

// @lift 1B55 near
/* all the colours, at the next retrace */
void pal_show_all(void)
{
    gfx_wait_retrace();
    show_colours(0, 256);
}

static void keep_palette(void) { for (int i = 0; i < PAL_SIZE; i++) V8(PAL_KEPT + i) = V8(PAL + i); }
static void restore_palette(void) { for (int i = 0; i < PAL_SIZE; i++) V8(PAL + i) = V8(PAL_KEPT + i); }

/* colours at `percent` (under 100) of the kept ones' brightness */
static void dim(uint16_t first, uint16_t count, uint8_t percent)
{
    uint8_t part = percent * 256 / 100;
    uint16_t v = 0;
    for (uint32_t i = first * 3; i < (uint32_t)(first + count) * 3; i++) {
        v = V8(PAL_KEPT + i) * part;
        V8(PAL + i) = v >> 8;
    }
    set_cf(v > 0xFF); set_zf(1);
}

// @lift 1B14 near
/* cx colours from bx on, at dl percent of the kept ones' brightness */
void pal_dim(void) { dim(bx, cx, dl); }

// @lift 1AF9 near
/* the same, keeping the palette first */
void pal_keep_and_dim(void)
{
    keep_palette();
    dim(bx, cx, dl);
}

// @lift 1970 near junk flags
/* load cx colours from bx on, from the resource si */
void pal_load(void)
{
    uint16_t a = ax, c = cx, d = di, e = es, count = cx, to = PAL + bx * 3;
    res_open();
    for (int i = 0; i < count * 3; i++) SET8(ds, to + i, M8(es, i));
    res_close();
    ax = a; cx = c; di = d; es = e;
}

// @lift 199C near
/* cx colours from bx on, to greys */
void pal_grey(void)
{
    uint16_t at = PAL + bx * 3, n = cx;
    do {
        uint8_t red_green = (V8(at) * 77 >> 8) + (V8(at + 1) * 151 >> 8);
        uint8_t blue = V8(at + 2) * 28 >> 8, grey = red_green + blue;
        V8(at) = V8(at + 1) = V8(at + 2) = grey;
        set_cf(grey < blue); set_zf(grey == 0);
        at += 3;
    } while (--n);
}

/* fade in from black, in ax steps */
static void fade_in(void)
{
    uint16_t n = ax;
    uint8_t step = 100 / al, percent = 1;
    keep_palette();
    do {
        dim(fade_first, fade_count, percent);
        pal_show_all();
        percent += step;
    } while (--n);
    restore_palette();
    pal_show_all();
}

// @lift 19FD near
void pal_fade_in(void) { fade_in(); }

/* fade out to black, in ax steps. The palette in memory stays as it was */
static void fade_out(void)
{
    uint16_t n = ax;
    uint8_t step = 100 / al, percent = 99;
    keep_palette();
    do {
        dim(fade_first, fade_count, percent);
        pal_show_all();
        percent -= step;
    } while (--n);
    for (int i = 0; i < fade_count * 3; i++) V8(PAL + fade_first * 3 + i) = 0;
    pal_show_all();
    restore_palette();
}

// @lift 1A88 near
void pal_fade_out(void) { fade_out(); }

// @lift 19E1 near
/* all the colours: fade in, in ax steps */
void pal_fade_in_all(void)
{
    fade_first = 0; fade_count = 256;
    fade_in();
}

// @lift 1A4D near
/* all the colours: fade out, in ax steps */
void pal_fade_out_all(void)
{
    fade_first = 0; fade_count = 256;
    fade_out();
}

// @lift 1A5D near
/* cx colours from bx on: fade out in ax steps, and stay black */
void pal_fade_out_part(void)
{
    fade_first = bx; fade_count = cx;
    fade_out();
    for (int i = 0; i < cx * 3; i++) V8(PAL + bx * 3 + i) = 0;
    set_cf(0); set_zf(0);
}

/* ---- pictures: ax wide, bx high, a byte for each pixel from es:si, at cx, dx ---- */

static void draw(int clear)
{
    gfx_clip();
    if (get_cf()) return;
    gfx_mark();
    WATCH(WATCH_PIXELS, dx, bx, bp, clear);
    for (uint16_t row = ax, rows = bx; rows; rows--, row += WIDTH, si += bp)
        for (uint16_t x = 0; x < dx; x++) {
            uint8_t c = M8(es, si++);
            if (c || !clear) SET8(screen_buf, row + x, c);
        }
}

// @lift 1EFE near junk ax bx cx dx si di bp es flags
void gfx_draw_solid(void) { draw(0); }

// @lift 1E28 near junk ax bx cx dx si di bp es flags
/* colour 0 is clear */
void gfx_draw(void) { draw(1); }

// @lift 1CB2 near junk ax bx cx dx si di bp es flags
/* the same, up to 16 wide */
void gfx_draw_small(void) { draw(1); }

// @lift 1FB3 near junk si di bp zf
/* The other way: copy the picture there to es:si. ax, bx, cx, dx: the part inside the window. Carry:
 * none of it is */
void gfx_grab(void)
{
    uint16_t to = si;
    gfx_clip();
    if (get_cf()) return;
    for (uint16_t y = 0; y < bx; y++)
        for (uint16_t x = 0; x < dx; x++) SET8(es, to++, M8(screen_buf, ax + y * WIDTH + x));
    ax = dx; dx = di;
    set_cf(0);
}

// @lift 1E9B near junk flags
/* draw the resource si, solid */
void gfx_draw_res(void)
{
    Cpu keep = cpu;
    res_open();
    si = 0;
    gfx_draw_solid();
    si = keep.r[SI];
    res_close();
    cpu = keep;
}
