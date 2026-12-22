/* fnt.c - text: characters, and strings that stay on the screen over what moves */
#include "memory.h"
#include "lib_own.h"

/* ---- fonts: 8 bytes each ---- */
#define FONTS 0x60A
#define DRAWING (SOLID | CLEAR)         /* the bits of a font's number that say how to draw it */

uint16_t font_find(uint16_t font) { return FONTS + (font & ~DRAWING) * 8; }

Font font_info(uint16_t font)
{
    const uint16_t f = font_find(font);
    return (Font){ .res = V16(f), .char_size = V16(f + 2), .wide = V8(f + 4), .high = V8(f + 5), .first = V8(f + 6) };
}

uint16_t font_char(uint8_t c, uint16_t x, uint16_t y, uint16_t font)
{
    const Font f = font_info(font);
    if (!((font & CLEAR) && c == ' ')) {
        mem_keep_choice();
        mem_dos_only();
        const uint16_t seg = res_open(f.res), from = (uint8_t)(c - f.first) * f.char_size;
        mem_choice_back();
        if (font & SOLID) gfx_draw_solid(seg, from, x, y, f.wide, f.high);
        else if (font & CLEAR) gfx_draw(seg, from, x, y, f.wide, f.high);
        else fatal(0x1557);             /* No drawing type */
        res_close(f.res);
    }
    return x + f.wide;
}

uint16_t font_text(uint16_t text, uint16_t x, uint16_t y, uint16_t font)
{
    for (; V8(text); text++) x = font_char(V8(text), x, y, font);
    return x;
}

/* ---- strings: 8, of 16 bytes ---- */
#define STRINGS 0x58A
#define STRING_COUNT 8
#define strings_on V8(0x63A)
#define STRINGS_EXTRA 0x586             /* what extras_add is given: they are drawn over the stage */
#define string_at(i) (STRINGS + (i) * 16)
#define str_x(s) V16(s)
#define str_y(s) V16((s) + 2)
#define str_wide(s) V16((s) + 4)
#define str_high(s) V16((s) + 6)
#define str_flags(s) V16((s) + 8)
#define str_behind(s) V16((s) + 0xA)    /* a block: what was behind it */
#define str_font(s) V16((s) + 0xC)
#define str_text(s) V16((s) + 0xE)
enum { STR_DRAWN = 1, STR_USED = 2, STR_HAS_MEMORY = 4, STR_REMOVE = 8 };

uint16_t str_add(uint16_t text, uint16_t x, uint16_t y, uint16_t font)
{
    for (int i = 0; i < STRING_COUNT; i++) {
        const uint16_t s = string_at(i);
        if (str_flags(s) & STR_USED) continue;
        str_font(s) = font;
        str_x(s) = x; str_y(s) = y;
        str_text(s) = text;
        str_behind(s) = 0;
        str_flags(s) = STR_USED;
        return s;
    }
    return 0;
}

/* it goes once it has been wiped */
void str_remove(uint16_t s) { str_flags(s) |= STR_REMOVE; }

void str_free(uint16_t s)
{
    if (!(str_flags(s) & STR_HAS_MEMORY)) return;
    mem_free(str_behind(s));
    str_flags(s) = 0;
}

void str_init(void)
{
    if (strings_on == 0xFF) str_close();
    for (int i = 0; i < STRING_COUNT * 16; i++) V8(STRINGS + i) = 0;
    if (!extras_add(STRINGS_EXTRA)) fatal(0x15A8);      /* Out of draw/restore space */
    strings_on = 0xFF;
}

void str_close(void)
{
    if (strings_on != 0xFF) return;
    for (int i = 0; i < STRING_COUNT; i++) str_free(string_at(i));
    strings_on = 0;
}

/* draw them, keeping what is behind */
void str_draw_all(void)
{
    for (int i = 0; i < STRING_COUNT; i++) {
        const uint16_t s = string_at(i);
        if (!(str_flags(s) & STR_USED)) continue;
        const uint16_t length = text_length(str_text(s));
        const Font f = font_info(str_font(s));
        if (!(str_flags(s) & STR_HAS_MEMORY)) {
            str_behind(s) = mem_alloc_evict((uint32_t)f.char_size * length);
            if (!str_behind(s)) fatal(0x1656);  /* Out of memory */
            str_flags(s) |= STR_HAS_MEMORY;
        }
        str_wide(s) = f.wide * (uint8_t)length; str_high(s) = f.high;
        Part part;
        gfx_grab(mem_lock(str_behind(s)), 0, str_x(s), str_y(s), str_wide(s), str_high(s), &part);
        mem_unlock(str_behind(s), CHANGED);
        str_flags(s) |= STR_DRAWN;
        font_text(str_text(s), str_x(s), str_y(s), str_font(s));
    }
}

/* put back what was behind them, last to first */
void str_wipe_all(void)
{
    for (int i = STRING_COUNT - 1; i >= 0; i--) {
        const uint16_t s = string_at(i);
        if (!(str_flags(s) & STR_USED) || !(str_flags(s) & STR_DRAWN)) continue;
        gfx_draw_solid(mem_lock(str_behind(s)), 0, str_x(s), str_y(s), str_wide(s), str_high(s));
        mem_unlock(str_behind(s), CHANGED);
        str_flags(s) &= ~STR_DRAWN;
        if (str_flags(s) & STR_REMOVE) str_free(s);
    }
}
