/* ai.c - the computer player */
#include "x86.h"

#define x_1 V16(0x3BA9)                 /* where each fighter stands, across the stage */
#define x_2 V16(0x3BCC)
#define fighters_apart V16(0x4C)
#define range V16(0x4E)                 /* how far apart, 0 (near) to 8 */
#define range_word V8(0x265)            /* the same times 2, to index word tables */
#define range_limit(n) V16(0x50 + (n) * 2)

// @lift 04FB near
/* how far apart the fighters are, in pixels and as a range from the table at ds:50h */
void ai_range(void)
{
    int16_t d = x_1 - x_2;
    ax = d < 0 ? -d : d;
    fighters_apart = ax;
    int n = 0;
    while (n < 8 && ax >= range_limit(n)) n++;
    range_word = n * 2;
    range = n;
    bx = n; cx = 8 - n;
    set_cf(0); set_zf(n == 0);
}
