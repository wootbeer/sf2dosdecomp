/* sco.c - scores */
#include "x86.h"

#define high_score V32(0x41FE)
#define high_score_changed V8(0x42DA)   /* FFh: its text has to be made again */
#define player_score(p) V32((p) + 6)
#define PLAYER_SCORE_CHANGED 0x200      /* in the word at 0Ah */

/* the texts that go above the health bars */
#define TEXT_LENGTH 12
#define TEXT_NOTHING 0x428F
#define TEXT_GAME_OVER 0x42A7
#define TEXT_DEMO 0x429B

static void copy_text(uint16_t from, uint16_t to)
{
    for (int i = 0; i < TEXT_LENGTH; i++) SET8(es, to + i, V8(from + i));
}

// @lift 82CA near
/* bp: a player's line above the bars, from the score text di of the player si, whose controls are bx */
void score_line(void)
{
    const int demo = V8(0x322F) == 0xFF, idle_player = V16(bx) == 0;
    if (demo || idle_player) {
        if (demo) di = TEXT_DEMO;
        else di = V8(0x3233) == 0xFF ? TEXT_GAME_OVER : TEXT_NOTHING;
        flags_cmp(blink_slow, 0xFF);
        if (blink_slow != 0xFF) di = TEXT_NOTHING;
    } else if (V16(si + 0xA) & PLAYER_SCORE_CHANGED) {
        uint16_t text = di;
        ax = V16(si + 6); dx = V16(si + 8); cx = 7;
        di += 5;
        num_to_text();
        di = text;
        V16(si + 0xA) &= ~PLAYER_SCORE_CHANGED;
        flags_logic(V16(si + 0xA));
    } else flags_logic(0);
    copy_text(di, bp);
    si = di + TEXT_LENGTH;
    di = bp + TEXT_LENGTH;
    cx = 0;
}

// @lift 827B near
/* bring the line of scores up to date */
void score_lines(void)
{
    Cpu keep = cpu;
    es = data_seg;
    if (high_score_changed == 0xFF) {
        ax = V16(0x41FE); dx = V16(0x4200); cx = 7; di = 0x42B8;
        num_to_text();
        high_score_changed = 0;
    }
    bp = 0x42C0; bx = 0x2F0C; si = 0x3BA9; di = 0x4275;
    score_line();
    bp = 0x42CD; bx = 0x2F15; si = 0x3BCC; di = 0x4282;
    score_line();
    keep.flags = cpu.flags;
    cpu = keep;
}

// @lift 8382 near
/* ax points for the player di */
void score_add(void)
{
    player_score(di) += ax;
    if (player_score(di) > high_score) {
        high_score = player_score(di);
        high_score_changed = 0xFF;
    }
    V16(di + 0xA) |= PLAYER_SCORE_CHANGED;
    set_cf(0); set_zf(0);
}

// @lift 836B near
/* the player bx hit the player di, whose object is si: points, by the move and the fighter */
void score_hit(void)
{
    uint16_t b = bx, d = di;
    ax = 8;
    bx = V8(di + 0x1E);
    flags_logic(0);
    ai_info();
    ah = 0;
    di = b;
    score_add();
    di = d; bx = b;
}
