/* bak.c - the stage behind the fighters. It is made of strips 64 wide, side by side: a top one 176 high and a bottom
 * one 56 high. Each stage has a routine of its own that draws what moves in it */
#include "objects.h"
#include "watch.h"

#define back_x V16(0x25C6)              /* how far it is scrolled */
#define back_y back_scroll_y
#define back_colours V16(0x25C0)        /* resource */
#define back_unused V8(0x2917)

/* the stage's record, in words: its palette, how far it scrolls, 10 tops, 10 bottoms */
#define back_info V16(0x25C4)
#define info_of(stage) V16(0x2646 + (stage))
enum { STRIPS = 10, STRIP_WIDE = 64, TOP_HIGH = 176, BOTTOM_HIGH = 56 };
#define TOPS (back_info + 4)
#define BOTTOMS (TOPS + STRIPS * 2)

/* all of it, at row y */
void back_draw(uint16_t scroll_x, uint16_t y)
{
    int strip = scroll_x / STRIP_WIDE;
    for (int16_t x = -(scroll_x % STRIP_WIDE); x < 320; x += STRIP_WIDE, strip++) {
        gfx_draw_res(V16(TOPS + strip * 2), x, y, STRIP_WIDE, TOP_HIGH);
        gfx_draw_res(V16(BOTTOMS + strip * 2), x, y + TOP_HIGH, STRIP_WIDE, BOTTOM_HIGH);
    }
}

void back_frame(uint16_t scroll_x, uint16_t scroll_y)
{
    WATCH(WATCH_STAGE, scroll_x, scroll_y);
    if (scroll_x == back_x && scroll_y == back_y) extras_restore();     /* it only needs what was drawn over it */
    else {
        back_x = scroll_x;
        back_y = scroll_y;
        gfx_mark_all();
        back_draw(scroll_x, scroll_y);
        obj_forget_behind();
    }
    stage_moves();
    WATCH(WATCH_TEXTS, 0);
    extras_draw();
}

void back_palette(void)
{
    pal_load(back_colours, 0x70, 0x90);
    res_remove(back_colours);
}

void back_close(void)
{
    res_remove_some(TOPS, STRIPS);
    res_load_some(BOTTOMS, STRIPS);     /* the original's mistake: it means to remove these */
    stage_ends();
}

void back_load(uint16_t which)
{
    uint8_t seconds = 99, ticks = 30;   /* the bonus stages change them */
    back_x = back_y = 0xFFFF;
    stage = which;
    back_info = info_of(which);
    res_load_some(TOPS, STRIPS);
    res_load_some(BOTTOMS, STRIPS);
    back_colours = V16(back_info);
    camera_max = V16(back_info + 2);
    back_unused = 0;
    stage_begins(&seconds, &ticks);
    clock_set(seconds, ticks);
}
