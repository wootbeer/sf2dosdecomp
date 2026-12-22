/* calls.c - rig -C: writes down what the game draws, loads and plays: the calls of some routines with
 * their registers. tools/calls.py compares the original's list with the C's, for the routines that
 * wait for the player and so cannot be checked call by call.
 *
 * The original's calls are seen by their addresses. For the C, the build `make calls` has gcc report
 * every function that is entered. Nothing is written while the clock of a round runs.
 *
 * The C takes no time here, so the original is made fast as well: else it would show fewer frames. And
 * as a round then goes differently, the random numbers start again at each fade and each stage. */
#include <stdio.h>
#include <string.h>
#include "../engine/lift.h"
#include "../engine/clock.h"
#include "../engine/machine.h"
#include "../game/x86.h"
#include "rig.h"

#define SKIP __attribute__((no_instrument_function))

/* a = al, A = ax, B = bx, C = cx, D = dx, S = si, I = di, P = bp, s: the text at si, d: at dx */
static const struct { uint16_t off; const char *name, *what; } routine[] = {
    { 0x1507, "text", "SCDPs" }, { 0x150D, "char", "aCDP" }, { 0x15D7, "string", "SCDPs" }, { 0x161F, "string off", "" },
    { 0x1970, "colours", "SBC" }, { 0x199C, "grey", "BC" }, { 0x19E1, "fade in", "A" }, { 0x1A4D, "fade out", "A" }, { 0x1A5D, "fade out part", "ABC" },
    { 0x17A6, "clear", "" }, { 0x185C, "box", "ABCDP" }, { 0x18D2, "line", "ABCDP" }, { 0x1E9B, "picture", "ABCDS" }, { 0x3DAA, "sprite", "ACDSP" },
    { 0x3ADC, "object", "I" }, { 0x3F28, "stage", "" }, { 0x38A0, "load", "I" }, { 0x2AF2, "countdown", "A" }, { 0x7F49, "random", "" },
    { 0x1470, "open", "d" }, { 0x1449, "create", "d" }, { 0x8382, "score", "A" },
    { 0x9CD6, "music", "a" }, { 0x9C04, "music off", "" }, { 0x9A66, "sound", "a" }, { 0x9B1A, "sound", "a" }, { 0x985D, "card", "b" }, { 0x9961, "card off", "" },
};
enum { ROUTINES = sizeof routine / sizeof *routine };
static FILE *to;
static uint8_t which[0x10000];

SKIP static void called(uint16_t off)
{
    static char last[256];
    char line[256], *p = line;
    if (!which[off] || lift_verifying || M8(game_dseg, 0x37AB) == 0xFF) return;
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
SKIP static void at_step(void)
{
    static uint16_t before;
    if (which[cpu.ip] && (uint16_t)(before - cpu.ip) >= 0x80) called(cpu.ip);
    before = cpu.ip;
}

/* gcc calls these */
SKIP void __cyg_profile_func_exit(void *fn, void *from) { }
SKIP void __cyg_profile_func_enter(void *fn, void *from)
{
    if (!to || lift_mode != LIFT_C) return;
    for (int i = 0; i < nlifted; i++) if ((void *)lifted[i].fn == fn) { called(lifted[i].off); return; }
}

void calls_init(FILE *f)
{
    to = f;
    for (int i = 0; i < ROUTINES; i++) which[routine[i].off] = i + 1;
    lift_original = at_step;
    lift_fast = 4;
    ww(0x46C, 0x1234);                  /* the clock: from 0, the random numbers would stay 0 */
}
