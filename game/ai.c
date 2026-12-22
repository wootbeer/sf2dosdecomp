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

// @lift 08D8 near
/* al: entry bx of table ax/2 in the information on the object si's fighter (_aiGetInfo) */
void ai_info(void)
{
    uint16_t s = si, e = es;
    si = V16(0x60 + V8(si + OBJ_FIGHTER));
    call_asm(RES_OPEN);
    al = M8(es, bx + M16(es, ax));
    call_asm(RES_CLOSE);
    si = s; es = e;
}

// @lift 073A near
/* Carry: yes, by chance. How likely is by the object si's fighter and the player di's level */
void ai_chance(void)
{
    uint16_t a = ax, b = bx;
    bx = V8(si + OBJ_FIGHTER) << 3;
    bl += V8(di + 0x1C) * 2;
    rand_next();
    flags_cmp(ax & 0x7FFF, V16(0x3432 + bx));
    ax = a; bx = b;
}

// @lift 0645 near
/* Block the other player bx's attack? No carry: yes, with move al, 3Eh or 3Fh */
void ai_block(void)
{
    set_cf(1); set_zf(1);               /* no */
    if (!(V16(bx + 0xA) & 0x20)) return;
    ax = V16(di + 0xA) & 3;
    if (ax == 2) return;
    ah = al;
    if ((V16(di + 0xC) & 0x800) && !(V16(di + 0xA) & 0x4000)) return;
    al = V8(si + OBJ_MOVE);
    if (al != 0x3F && al != 0x3E) {
        ah = V8(bx + 0xA) & 3;
        ai_chance();
        if (!get_cf()) { set_cf(1); return; }
        al = ah == 1 ? 0x3E : 0x3F;
        set_zf(ah == 1);
    }
    set_cf(0);
}

// @lift 0623 near
/* the player di's wait before the next choice, after move al */
void ai_set_wait(void)
{
    uint16_t a = ax, b = bx;
    uint8_t move = al, wait = V8(di + 0x22);
    if (move < 0x40) {
        ax = 0xA; bx = move;
        ai_info();
        wait = al / 6;
        flags_logic(0);
    } else flags_cmp(move, 0x40);
    V8(di + 0x22) = wait;
    ax = a; bx = b;
}
