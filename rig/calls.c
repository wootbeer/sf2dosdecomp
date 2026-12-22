/* calls.c - rig -C: writes down what the game draws, loads and plays: the calls of some routines with
 * their registers. tools/calls.py compares the original's list with the C's, for the routines that
 * wait for the player and so cannot be checked call by call.
 *
 * The original's calls are seen by their addresses. For the C, `make calls` builds the game as a library, whose
 * calls of these come here first: see "the C's calls". Nothing is written while the clock of a round runs.
 *
 * The C takes no time here, so the original is made fast as well: else it would show fewer frames. And
 * as a round then goes differently, the random numbers start again at each fade and each stage. */
#define _GNU_SOURCE                    /* RTLD_NEXT */
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include "../engine/lift.h"
#include "../engine/clock.h"
#include "../engine/machine.h"
#include "../game/x86.h"
#include "../game/fight.h"
#include "../game/sound.h"
#include "rig.h"

/* a = al, A = ax, B = bx, C = cx, D = dx, S = si, I = di, P = bp, s: the text at si, d: at dx */
static const struct { uint16_t off; const char *name, *what; } routine[] = {
    { 0x1507, "text", "SCDPs" }, { 0x150D, "char", "aCDP" }, { 0x15D7, "string", "SCDPs" }, { 0x161F, "string off", "" },
    { 0x1970, "colours", "SBC" }, { 0x199C, "grey", "BC" }, { 0x19E1, "fade in", "A" }, { 0x1A4D, "fade out", "A" }, { 0x1A5D, "fade out part", "ABC" },
    { 0x17A6, "clear", "" }, { 0x185C, "box", "ABCDP" }, { 0x18D2, "line", "ABCDP" }, { 0x1E9B, "picture", "ABCDS" }, { 0x3DAA, "sprite", "ACDSP" },
    { 0x3ADC, "object", "I" }, { 0x3F28, "stage", "" }, { 0x38A0, "load", "I" }, { 0x2AF2, "countdown", "A" }, { 0x7F49, "random", "" },
    { 0x1470, "open", "d" }, { 0x8382, "score", "A" },
    { 0x9CD6, "music", "a" }, { 0x9C04, "music off", "" }, { 0x9A66, "sound", "a" }, { 0x9B1A, "sound", "a" }, { 0x985D, "card", "b" }, { 0x9961, "card off", "" },
};
enum { ROUTINES = sizeof routine / sizeof *routine };
static FILE *to;
static uint8_t which[0x10000];

static void called(uint16_t off)
{
    static char last[256];
    char line[256], *p = line;
    if (off == 0x3ADC && (di == 0x9C1 || di == 0x9C8)) return;  /* those of obj_add_big, which is no call of it in the original */
    if (!which[off] || lift_verifying || M8(game_dseg, 0x37AB) == 0xFF) return;
    if (off == 0x150D && (int16_t)cx >= 320) return;    /* off the screen: the original clears a row too far */
    const int i = which[off] - 1;
    if (off == 0x1A4D || off == 0x3F28) { static uint16_t n; V16(0x3CD0) = 0x1234 + n * 0x357; V16(0x3CD2) = 0x4321; n++; }
    p += sprintf(p, "%s", routine[i].name);
    for (const char *w = routine[i].what; *w; w++) {
        if (*w == 'a') p += sprintf(p, " %02X", al);
        else if (*w == 's' || *w == 'd') {
            *p++ = ' ';
            uint8_t c;
            for (int n = 0; n < 60 && (c = M8(ds, (*w == 's' ? si : dx) + n)); n++) *p++ = c >= ' ' && c < 127 ? c : '.';
            *p = 0;
        } else p += sprintf(p, " %04X", *w == 'b' ? bl : *w == 'A' ? ax : *w == 'B' ? bx : *w == 'C' ? cx : *w == 'D' ? dx : *w == 'S' ? si : *w == 'I' ? di : bp);
    }
    if (!strcmp(line, last)) return;    /* a loop that waits */
    strcpy(last, line);
    fprintf(to, "%s\t%ld\n", line, (long)eng_m.frame_no);
}

/* a jump back to its start from inside a routine is no call */
static void at_step(void)
{
    static uint16_t before;
    if (which[cpu.ip] && (uint16_t)(before - cpu.ip) >= 0x80) called(cpu.ip);
    before = cpu.ip;
}

#ifdef SEE_C
/* ---- the C's calls ---- */

/* name() writes down the call with the registers the original has the parameters in, and calls the game's own */
#define SEEN(off, result, name, params, registers, args) \
    result name params \
    { \
        static result (*own) params; \
        if (!own) own = (result (*) params)dlsym(RTLD_NEXT, #name); \
        if (to && lift_mode == LIFT_C) { const Cpu keep = cpu; registers; called(off); cpu = keep; } \
        return own args; \
    }
#define NOTHING (void)0
SEEN(0x1507, uint16_t, font_text, (uint16_t text, uint16_t x, uint16_t y, uint16_t font), (si = text, cx = x, dx = y, bp = font), (text, x, y, font))
SEEN(0x150D, uint16_t, font_char, (uint8_t c, uint16_t x, uint16_t y, uint16_t font), (al = c, cx = x, dx = y, bp = font), (c, x, y, font))
SEEN(0x15D7, uint16_t, str_add, (uint16_t text, uint16_t x, uint16_t y, uint16_t font), (si = text, cx = x, dx = y, bp = font), (text, x, y, font))
SEEN(0x161F, void, str_remove, (uint16_t string), NOTHING, (string))
SEEN(0x1970, void, pal_load, (uint16_t res, uint16_t first, uint16_t count), (si = res, bx = first, cx = count), (res, first, count))
SEEN(0x199C, void, pal_grey, (uint16_t first, uint16_t count), (bx = first, cx = count), (first, count))
SEEN(0x19E1, void, pal_fade_in_all, (uint16_t steps), ax = steps, (steps))
SEEN(0x1A4D, void, pal_fade_out_all, (uint16_t steps), ax = steps, (steps))
SEEN(0x1A5D, void, pal_fade_out_part, (uint16_t first, uint16_t count, uint16_t steps), (bx = first, cx = count, ax = steps), (first, count, steps))
SEEN(0x17A6, void, gfx_clear, (uint8_t colour), NOTHING, (colour))
SEEN(0x185C, void, gfx_box, (uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t colours), (ax = x, bx = y, cx = w, dx = h, bp = colours), (x, y, w, h, colours))
SEEN(0x18D2, void, gfx_line, (uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t colour), (ax = x0, bx = y0, cx = x1, dx = y1, bp = colour), (x0, y0, x1, y1, colour))
SEEN(0x1E9B, void, gfx_draw_res, (uint16_t res, int16_t x, int16_t y, uint16_t w, uint16_t h), (si = res, cx = x, dx = y, ax = w, bx = h), (res, x, y, w, h))
SEEN(0x3DAA, void, sprite_draw, (uint16_t sprite, int16_t x, int16_t y, uint16_t colours, int flip), (si = sprite, cx = x, dx = y, bp = colours, ax = flip), (sprite, x, y, colours, flip))
SEEN(0x3ADC, Object *, obj_add, (uint16_t run), di = run, (run))
SEEN(0x3F28, void, back_load, (uint16_t n), NOTHING, (n))
SEEN(0x38A0, void, res_load_list, (uint16_t list), di = list, (list))
SEEN(0x2AF2, void, countdown_start, (uint16_t halves), ax = halves, (halves))
SEEN(0x7F49, uint16_t, rand_next, (void), NOTHING, ())
SEEN(0x1470, int, file_open, (uint16_t name), dx = name, (name))
SEEN(0x8382, void, score_add, (Player *p, uint16_t points), ax = points, (p, points))
SEEN(0x9CD6, void, music_play, (uint8_t song), al = song, (song))
SEEN(0x9C04, void, music_stop, (void), NOTHING, ())
SEEN(0x9A66, void, play_sound, (uint8_t n), al = n, (n))
SEEN(0x9B1A, void, sound_test, (uint8_t n), al = n, (n))
SEEN(0x985D, void, sound_begin, (uint8_t card), bl = card, (card))
SEEN(0x9961, void, sound_end, (void), NOTHING, ())
#endif

void calls_init(FILE *f)
{
    to = f;
    for (int i = 0; i < ROUTINES; i++) which[routine[i].off] = i + 1;
    lift_original = at_step;
    lift_fast = 4;
    ww(0x46C, 0x1234);                  /* the clock: from 0, the random numbers would stay 0 */
}
