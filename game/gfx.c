/* gfx.c - the picture, 320 x 200 with a byte a pixel, and its palette.
 *
 * Everything is drawn into a picture in memory (screen_buf). What changes is marked, and gfx_show copies only
 * that to the screen. Pictures are cut to a window (clip_x0 and so on); lines and boxes are not */
#include "x86.h"
#include "watch.h"

void (*game_watch)(int what, const uint16_t *v);
const uint8_t *(*game_own)(uint16_t res, uint32_t *size), *(*game_own_sprite)(uint16_t res);

#define WIDTH 320
#define HEIGHT 200

void gfx_clear(uint8_t colour)
{
    for (int i = 0; i < WIDTH * HEIGHT; i++) SET8(screen_buf, i, colour);
    dirty_all = 0xFF;
}

/* ---- what has changed ---- */

/* Each row has two spans to copy to the screen, from and to (one past). Only the first of the two is ever
 * marked */
#define span_from(y, n) V16(0x902 + (y) * 8 + (n) * 4)
#define span_to(y, n) V16(0x904 + (y) * 8 + (n) * 4)
#define NO_SPAN 0x7FFF

// @lift 1B94 near
void gfx_mark_all(void) { dirty_all = 0xFF; }

// @lift 1C39 near junk flags
void gfx_mark_none(void)
{
    for (int y = 0; y < HEIGHT; y++) for (int n = 0; n < 2; n++) { span_from(y, n) = NO_SPAN; span_to(y, n) = 0; }
}

void gfx_mark(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (dirty_all) return;
    const uint16_t end = x + w;
    do {
        if (span_from(y, 0) == NO_SPAN) { span_from(y, 0) = x; span_to(y, 0) = end; }
        else {
            if (x < span_from(y, 0)) span_from(y, 0) = x;
            if (end > span_to(y, 0)) span_to(y, 0) = end;
        }
        y++;
    } while (--h);
}

/* 1024 x 768: the picture goes in the middle, a row at a time, in 64 KB pages */
static void show_vesa(void)
{
    const Cpu keep = cpu;
    uint16_t page = 0xFFFF;
    for (int y = 0; y < HEIGHT; y++) {
        const int line = 284 + y;
        if (line >> 6 != page) {
            page = line >> 6;
            ax = 0x4F05; bx = 0; dx = page;     /* the VESA BIOS: this page from now */
            dos_int(0x10);
        }
        for (int x = 0; x < WIDTH; x++) SET8(screen_vga, 0x7160 + y * 1024 + x, M8(screen_buf, y * WIDTH + x));
    }
    cpu = keep;
}

// @lift 1BBA near junk flags
void gfx_show(void)
{
    WATCH(WATCH_SHOW, 0);
    if (has_vesa == 0xFF) show_vesa();
    else if (dirty_all) for (int i = 0; i < WIDTH * HEIGHT; i++) SET8(screen_vga, i, M8(screen_buf, i));
    else for (int y = 0; y < HEIGHT; y++) for (int n = 0; n < 2; n++) {
        const int from = span_from(y, n), to = span_to(y, n);
        for (int x = from; x < to; x++) SET8(screen_vga, y * WIDTH + x, M8(screen_buf, y * WIDTH + x));
    }
    dirty_all = 0;
    gfx_mark_none();
}

/* ---- lines and boxes ---- */

void gfx_box(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t colours)
{
    gfx_mark(x, y, w, h);
    uint16_t at = row_at(y) + x;
    WATCH(WATCH_BOX, at, w, h, colours);
    do {
        for (uint16_t i = 0; i < w; i++) SET8(screen_buf, at + i, i & 1 ? colours >> 8 : colours);
        at += WIDTH;
    } while (--h);
}

/* a dot, if it is on the screen */
void gfx_plot(uint16_t x, uint16_t y, uint8_t colour)
{
    if (x >= WIDTH || y >= HEIGHT) return;
    SET8(screen_buf, row_at(y) + x, colour);
    if (dirty_all != 0xFF) gfx_mark(x, y, 1, 1);
}

/* One of the two steps is a whole 1 or -1, and at 45 degrees both are */
Steps gfx_line_steps(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    const int16_t across = x1 - x0, down = y1 - y0;
    const int16_t w = across < 0 ? -across : across, h = down < 0 ? -down : down;
    const uint32_t whole = 0x10000;
    Steps s = { 0, 0, across ? w : h };
    if (across) s.x = whole;
    if (down) s.y = whole;
    if (across && down && w > h) s.y = ((uint32_t)(uint16_t)h << 16) / (uint16_t)w;
    if (across && down && w < h) { s.x = ((uint32_t)(uint16_t)w << 16) / (uint16_t)h; s.count = h; }
    if (across < 0) s.x = -s.x;
    if (down < 0) s.y = -s.y;
    return s;
}

#define line_colour V16(0x1546)
#define line_x V32(0x1548)              /* in 65536ths */
#define line_y V32(0x154C)

/* up to but not including the end */
void gfx_line(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t colour)
{
    dirty_all = 0xFF;
    line_colour = colour;
    line_x = (uint32_t)x0 << 16;
    line_y = (uint32_t)y0 << 16;
    Steps step = gfx_line_steps(x0, y0, x1, y1);
    do {
        gfx_plot(line_x >> 16, line_y >> 16, colour);
        line_x += step.x;
        line_y += step.y;
    } while (--step.count);
}

/* ---- the palette ---- */
#define PAL 0xF46                       /* red, green, blue: 0 to 63 */
#define PAL_KEPT 0x1246                 /* a copy, while it fades */
#define PAL_SIZE 0x300
#define fade_first V16(0xF42)           /* which colours fade */
#define fade_count V16(0xF44)
enum { VGA_STATUS = 0x3DA, IN_RETRACE = 8, VGA_COLOUR = 0x3C8, VGA_VALUE = 0x3C9 };

// @lift 1959 near junk flags
/* wait for the next vertical retrace to begin */
void gfx_wait_retrace(void)
{
    while (inb(VGA_STATUS) & IN_RETRACE) spend(4);
    while (!(inb(VGA_STATUS) & IN_RETRACE)) spend(4);
}

/* send colours to the VGA */
void pal_show(uint8_t first, uint16_t count)
{
    uint16_t from = PAL + first * 3;
    if (!count) return;
    cli();
    while (count--) {
        outb(VGA_COLOUR, first++);
        for (int i = 0; i < 3; i++) outb(VGA_VALUE, V8(from++));
    }
    sti();
}

// @lift 1B55 near junk flags
/* all the colours, at the next retrace */
void pal_show_all(void)
{
    gfx_wait_retrace();
    pal_show(0, 256);
}

void pal_load(uint16_t res, uint16_t first, uint16_t count)
{
    const uint16_t from = res_open(res);
    for (int i = 0; i < count * 3; i++) V8(PAL + first * 3 + i) = M8(from, i);
    res_close(res);
}

void pal_load_once(uint16_t res, uint16_t first, uint16_t count)
{
    pal_load(res, first, count);
    res_remove(res);
}

void pal_grey(uint16_t first, uint16_t count)
{
    uint16_t at = PAL + first * 3;
    do {
        const uint8_t grey = (V8(at) * 77 >> 8) + (V8(at + 1) * 151 >> 8) + (V8(at + 2) * 28 >> 8);
        V8(at) = V8(at + 1) = V8(at + 2) = grey;
        at += 3;
    } while (--count);
}

/* ---- fading ---- */
static void keep_palette(void) { for (int i = 0; i < PAL_SIZE; i++) V8(PAL_KEPT + i) = V8(PAL + i); }
static void restore_palette(void) { for (int i = 0; i < PAL_SIZE; i++) V8(PAL + i) = V8(PAL_KEPT + i); }
static void make_black(uint16_t first, uint16_t count) { for (int i = 0; i < count * 3; i++) V8(PAL + first * 3 + i) = 0; }

/* percent: under 100 */
void pal_dim(uint16_t first, uint16_t count, uint8_t percent)
{
    const uint8_t part = percent * 256 / 100;
    for (int i = first * 3; i < (first + count) * 3; i++) V8(PAL + i) = V8(PAL_KEPT + i) * part >> 8;
}

void pal_keep_and_dim(uint16_t first, uint16_t count, uint8_t percent)
{
    keep_palette();
    pal_dim(first, count, percent);
}

/* from black */
void pal_fade_in(uint16_t steps)
{
    const uint8_t step = 100 / (uint8_t)steps;
    uint8_t percent = 1;
    keep_palette();
    do {
        pal_dim(fade_first, fade_count, percent);
        pal_show_all();
        percent += step;
    } while (--steps);
    restore_palette();
    pal_show_all();
}

/* to black. The palette in memory stays as it was */
void pal_fade_out(uint16_t steps)
{
    const uint8_t step = 100 / (uint8_t)steps;
    uint8_t percent = 99;
    keep_palette();
    do {
        pal_dim(fade_first, fade_count, percent);
        pal_show_all();
        percent -= step;
    } while (--steps);
    make_black(fade_first, fade_count);
    pal_show_all();
    restore_palette();
}

static void fade_what(uint16_t first, uint16_t count) { fade_first = first; fade_count = count; }
void pal_fade_in_all(uint16_t steps) { fade_what(0, 256); pal_fade_in(steps); }
void pal_fade_out_all(uint16_t steps) { fade_what(0, 256); pal_fade_out(steps); }

/* these colours, and they stay black */
void pal_fade_out_part(uint16_t first, uint16_t count, uint16_t steps)
{
    fade_what(first, count);
    pal_fade_out(steps);
    make_black(first, count);
}

/* ---- pictures ---- */

int gfx_clip(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t from, Part *part)
{
    const int16_t x0 = clip_x0, x1 = clip_x1, y0 = clip_y0, y1 = clip_y1;
    uint16_t skip = 0;
    if (x >= x1 || y >= y1 || (int16_t)(x + w) <= x0 || (int16_t)(y + h) <= y0) return 0;
    if (y < y0) {
        from += (uint16_t)(y0 - y) * (uint16_t)w;
        h -= y0 - y;
        y = y0;
    }
    if ((int16_t)(y + h) > y1) h = y1 - y;
    if (x < x0) {
        skip = x0 - x;
        from += skip;
        w -= skip;
        x = x0;
    }
    if ((int16_t)(x + w) > x1) {
        const int16_t over = x + w - x1;
        skip += over;
        w -= over;
    }
    *part = (Part){ .x = x, .y = y, .w = w, .h = h, .at = row_at((uint16_t)y) + x, .from = from, .skip = skip };
    return 1;
}

static void draw(uint16_t seg, uint16_t from, int16_t x, int16_t y, uint16_t w, uint16_t h, int clear)
{
    Part p;
    if (!gfx_clip(x, y, w, h, from, &p)) return;
    gfx_mark(p.x, p.y, p.w, p.h);
    WATCH(WATCH_PIXELS, p.at, seg, p.from, p.w, p.h, p.skip, clear);
    for (; p.h; p.h--, p.at += WIDTH, p.from += p.skip)
        for (uint16_t i = 0; i < p.w; i++) {
            const uint8_t c = M8(seg, p.from++);
            if (c || !clear) SET8(screen_buf, p.at + i, c);
        }
}

void gfx_draw_solid(uint16_t seg, uint16_t from, int16_t x, int16_t y, uint16_t w, uint16_t h) { draw(seg, from, x, y, w, h, 0); }
void gfx_draw(uint16_t seg, uint16_t from, int16_t x, int16_t y, uint16_t w, uint16_t h) { draw(seg, from, x, y, w, h, 1); }

/* what is outside the window leaves no room in seg. part is what is inside. 0: nothing is */
int gfx_grab(uint16_t seg, uint16_t to, int16_t x, int16_t y, uint16_t w, uint16_t h, Part *part)
{
    if (!gfx_clip(x, y, w, h, to, part)) return 0;
    for (uint16_t row = 0; row < part->h; row++)
        for (uint16_t i = 0; i < part->w; i++) SET8(seg, to++, M8(screen_buf, part->at + row * WIDTH + i));
    return 1;
}

void gfx_draw_res(uint16_t res, int16_t x, int16_t y, uint16_t w, uint16_t h)
{
    gfx_draw_solid(res_open(res), 0, x, y, w, h);
    res_close(res);
}
