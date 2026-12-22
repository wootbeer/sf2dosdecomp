/* bak.c - the stage behind the fighters: strips 64 wide, a top one 176 high and a bottom one 56 high */
#include "x86.h"
#include "watch.h"

#define back_x V16(0x25C6)              /* how far it is scrolled */
#define back_y V16(0x25C8)
#define back_info V16(0x25C4)           /* the stage's record: palettes, 10 tops, 10 bottoms */
#define TOPS 4
#define BOTTOMS 0x18

// @lift 401B near junk flags
/* draw all of it, scrolled by ax, at row bx */
void back_draw(void)
{
    Cpu keep = cpu;
    int16_t x = -(ax & 63);
    uint16_t strip = back_info + (ax >> 6) * 2, y = bx;
    for (int n = x ? 6 : 5; n; n--, x += 64, strip += 2) {
        ax = 64; bx = 176; cx = x; dx = y;
        si = V16(strip + TOPS);
        gfx_draw_res();
        bx = 56; dx = y + 176;
        si = V16(strip + BOTTOMS);
        gfx_draw_res();
    }
    cpu = keep;
}

// @lift 3FAB near junk bx flags
/* a frame of the stage, scrolled by ax and bx */
void back_frame(void)
{
    WATCH(WATCH_STAGE, ax, bx, 0, 0);
    if (ax == back_x && bx == back_y) call_asm(0x40D2);
    else {
        back_y = bx;
        back_x = ax;
        gfx_mark_all();
        back_draw();
        obj_forget_behind();
    }
    bx = stage;
    call_asm(V16(0x25EA + bx));         /* what moves in this stage */
    call_asm(0x40B0);
}

// @lift 3F77 near junk flags
/* the stage's palette */
void back_palette(void)
{
    bx = 0x70; cx = 0x90;
    si = V16(0x25C0);
    pal_load();
    res_remove();
}

// @lift 3F88 near junk flags
/* let go of the stage */
void back_close(void)
{
    cx = 10; di = back_info + TOPS;
    res_remove_some();
    cx = 10; di = back_info + BOTTOMS;
    res_load_some();                    /* the original's mistake: it means to remove these */
    bx = stage;
    call_asm(V16(0x2608 + bx));
}

// @lift 3F28 near junk bx cx dx si di bp es flags
/* load stage ax */
void back_load(void)
{
    back_x = back_y = 0xFFFF;
    stage = ax;
    back_info = V16(0x2646 + ax);
    di = back_info + TOPS; cx = 10;
    res_load_some();
    di = back_info + BOTTOMS; cx = 10;
    res_load_some();
    di = back_info;
    V16(0x25C0) = V16(di);
    ax = V16(di + 2);
    V16(0x25CA) = ax;
    V8(0x2917) = 0;
    ah = 0x63; al = 0x1E;
    bx = stage;
    call_asm(V16(0x25CC + bx));
    call_asm(0x70F8);
}
