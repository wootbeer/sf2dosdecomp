/* fnt.c - text: characters, and strings that stay on the screen */
#include "x86.h"

void extras_add(void), str_close(void);

/* a font: 8 bytes each from ds:60Ah. bp holds which font, and how to draw it */
#define font_res(f) V16(f)
#define font_char_size(f) V16((f) + 2)  /* bytes from one character to the next */
#define font_wide(f) V8((f) + 4)
#define font_high(f) V8((f) + 5)
#define font_first(f) V8((f) + 6)       /* the first character it has */
#define DRAW_SOLID 0x8000
#define DRAW_CLEAR 0x4000               /* colour 0 is clear */

static uint16_t font_at(uint16_t number) { return 0x60A + (number & 0x3FFF) * 8; }

// @lift 1708 near junk flags
/* di: the font number di's record */
void font_find(void) { di = font_at(di); }

// @lift 16F0 near junk flags
/* font di: ax, bx its size, cx bytes for each character, dl the first one, si its resource */
void font_info(void)
{
    uint16_t f = font_at(di);
    ax = font_wide(f); bx = font_high(f);
    cx = font_char_size(f);
    dl = font_first(f);
    si = font_res(f);
}

// @lift 16E8 near junk flags
/* the same, for the font bp */
void font_info_bp(void)
{
    uint16_t d = di;
    di = bp;
    font_info();
    di = d;
}

// @lift 150D near
/* draw the character al at cx, dx, and move cx past it */
void font_char(void)
{
    const uint16_t f = font_at(bp);
    if (!((bp & DRAW_CLEAR) && al == ' ')) {
        Cpu keep = cpu;
        uint16_t from = (uint8_t)(al - font_first(f)) * font_char_size(f);
        mem_keep_choice();
        mem_dos_only();
        si = font_res(f);
        res_open();
        mem_choice_back();
        si = from;
        ax = font_wide(f); bx = font_high(f);
        if (bp & DRAW_SOLID) gfx_draw_solid();
        else if (!(bp & DRAW_CLEAR)) fatal(0x1557);
        else if (ax <= 16) gfx_draw_small();
        else gfx_draw();
        si = font_res(f);
        res_close();
        cpu = keep;
    }
    uint32_t x = cx + font_wide(f);
    cx = x;
    set_cf(x > 0xFFFF); set_zf(ch == 0);
}

// @lift 1507 near
/* draw the text at si at cx, dx */
void font_text(void)
{
    while ((al = M8(ds, si++)) != 0) font_char();
    flags_logic(0);
}

/* ---- strings that are drawn each frame, and taken off again: 8, of 16 bytes ---- */
#define STRINGS 0x58A
#define STRING_COUNT 8
#define str_x(s) V16(s)
#define str_y(s) V16((s) + 2)
#define str_wide(s) V16((s) + 4)
#define str_high(s) V16((s) + 6)
#define str_flags(s) V16((s) + 8)
#define str_behind(s) V16((s) + 0xA)    /* segment of what was behind it */
#define str_font(s) V16((s) + 0xC)
#define str_text(s) V16((s) + 0xE)
enum { STR_DRAWN = 1, STR_USED = 2, STR_HAS_MEMORY = 4, STR_REMOVE = 8 };

// @lift 15D7 near junk zf
/* add the text at si at cx, dx, in font bp. ax: the string. Carry: there is no room */
void str_add(void)
{
    for (uint16_t s = STRINGS; s < STRINGS + STRING_COUNT * 16; s += 16) {
        if (str_flags(s) & STR_USED) continue;
        str_font(s) = bp;
        str_x(s) = cx; str_y(s) = dx;
        str_text(s) = si;
        str_behind(s) = 0;
        str_flags(s) = STR_USED;
        ax = s;
        set_cf(0);
        return;
    }
    set_cf(1);
}

// @lift 160A near junk flags
/* free the string di */
void str_free(void)
{
    if (!(str_flags(di) & STR_HAS_MEMORY)) return;
    uint16_t e = es;
    es = str_behind(di);
    mem_free();
    str_flags(di) = 0;
    es = e;
}

// @lift 1584 near junk flags
/* no strings (_strInit) */
void str_init(void)
{
    if (V8(0x63A) == 0xFF) str_close();
    const uint16_t a = ax;
    for (int i = 0; i < STRING_COUNT * 16; i++) V8(STRINGS + i) = 0;
    ax = 0x586;
    extras_add();
    if (get_cf()) fatal(0x15A8);
    ax = a;
    V8(0x63A) = 0xFF;
}

// @lift 161F near junk flags
/* take off the string ax once it has been wiped */
void str_remove(void) { str_flags(ax) |= STR_REMOVE; }

// @lift 15B8 near junk flags
/* free all the strings */
void str_close(void)
{
    uint16_t d = di;
    if (V8(0x63A) != 0xFF) return;
    for (int i = 0; i < STRING_COUNT; i++) { di = STRINGS + i * 16; str_free(); }
    di = d;
    V8(0x63A) = 0;
}

// @lift 1628 near junk ax bx cx dx si di bp es flags
/* draw them, keeping what is behind (_strDispStrings) */
void str_draw_all(void)
{
    for (int i = 0; i < STRING_COUNT; i++) {
        const uint16_t s = STRINGS + i * 16;
        if (!(str_flags(s) & STR_USED)) continue;
        si = str_text(s);
        text_length();
        uint16_t length = cx;
        bp = str_font(s);
        font_info_bp();
        if (!(str_flags(s) & STR_HAS_MEMORY)) {
            uint16_t wide = ax;
            uint32_t size = (uint32_t)cx * length;
            ax = size; dx = size >> 16;
            mem_alloc_evict();
            if (get_cf()) fatal(0x1656);
            str_behind(s) = ax;
            str_flags(s) |= STR_HAS_MEMORY;
            ax = wide;
        }
        ax = (uint8_t)ax * (uint8_t)length;
        str_wide(s) = ax; str_high(s) = bx;
        cx = str_x(s); dx = str_y(s);
        si = 0;
        es = str_behind(s);
        mem_lock();
        gfx_grab();
        es = str_behind(s);
        mem_unlock();
        str_flags(s) |= STR_DRAWN;
        bp = str_font(s);
        cx = str_x(s); dx = str_y(s);
        si = str_text(s);
        font_text();
    }
}

// @lift 16A0 near junk ax bx cx dx si di bp es flags
/* put back what was behind them, last to first */
void str_wipe_all(void)
{
    for (int i = STRING_COUNT - 1; i >= 0; i--) {
        const uint16_t s = STRINGS + i * 16;
        if (!(str_flags(s) & STR_USED) || !(str_flags(s) & STR_DRAWN)) continue;
        ax = str_wide(s); bx = str_high(s);
        cx = str_x(s); dx = str_y(s);
        si = 0;
        es = str_behind(s);
        mem_lock();
        gfx_draw_solid();
        es = str_behind(s);
        mem_unlock();
        str_flags(s) &= ~STR_DRAWN;
        if (str_flags(s) & STR_REMOVE) { di = s; str_free(); }
    }
}
