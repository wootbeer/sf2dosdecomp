/* sco.c - scores */
#include "x86.h"
#include "fight.h"
#include "gme.h"

#define high_score V32(0x41FE)
#define high_score_changed V8(0x42DA)   /* FFh: its text has to be made again */
#define player_score(p) V32((p) + 6)
#define PLAYER_SCORE_CHANGED 0x200      /* in the word at 0Ah */

/* the texts that go above the health bars */
#define TEXT_LENGTH 12
#define TEXT_NOTHING 0x428F
#define TEXT_PRESS_FIRE 0x42A7
#define TEXT_PAUSED 0x429B

static void copy_text(uint16_t from, uint16_t to)
{
    for (int i = 0; i < TEXT_LENGTH; i++) SET8(es, to + i, V8(from + i));
}

// @lift 82CA near
/* bp: a player's line above the bars, from the score text di of the player si, whose controls are bx */
void score_line(void)
{
    const int paused = V8(0x322F) == 0xFF, idle_player = V16(bx) == 0;
    if (paused || idle_player) {
        if (paused) di = TEXT_PAUSED;
        else di = V8(0x3233) == 0xFF ? TEXT_PRESS_FIRE : TEXT_NOTHING;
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

/* ---- the table of high scores: 5 of 18 bytes ---- */
#define TABLE 0x4202
#define t_name(t) ((t) + 4)             /* its place is before it */
#define t_score(t) V32((t) + 0xE)
#define TABLE_ENTRY 18
#define TABLE_COUNT 5
#define SCORES_SIZE 0x5E                /* the high score and the table */
#define scores_file V16(0x4266)
#define NEW_NAME 0x42DB

// @lift 8233 near junk ax cx dx si bp flags
/* the line of scores (_scoInit) */
void scores_init(void)
{
    high_score_changed = 0xFF;
    bp = CLEAR | FONT_SMALL; cx = 112; dx = 1; si = 0x42B3; str_add(); if (get_cf()) fatal(0x8249);
    cx = 8; dx = 1; si = 0x42C0; str_add(); if (get_cf()) fatal(0x825D);
    cx = 216; dx = 1; si = 0x42CD; str_add(); if (get_cf()) fatal(0x8271);
    score_lines();
}

// @lift 831B near junk ax bx cx dx flags
void scores_load(void)
{
    dx = 0x4268;
    file_open();
    if (get_cf()) return;
    scores_file = ax;
    bx = ax;
    file_size();
    if (!dx && ax == SCORES_SIZE) {
        bx = scores_file; cx = SCORES_SIZE; dx = ds; ax = 0x41FE;
        file_read();
    }
    bx = scores_file;
    file_close();
}

// @lift 834B near junk ax bx cx dx flags
void scores_save(void)
{
    dx = 0x4268;
    file_create();
    if (get_cf()) return;
    scores_file = ax;
    bx = ax; cx = SCORES_SIZE; dx = ds; ax = 0x41FE;
    file_write();
    bx = scores_file;
    file_close();
}

// @lift 84A6 near junk ax bx cx dx si di bp flags
void high_scores_show(void)
{
    bp = CLEAR | FONT_LARGE; cx = 95; dx = 20; si = 0x42EF;
    font_text();
    for (int i = 0; i < TABLE_COUNT; i++) {
        const uint16_t t = TABLE + i * TABLE_ENTRY;
        bp = CLEAR | FONT_LARGE;
        dx = 56 + i * 24;
        cx = 30; si = t; font_text();
        cx = 110; bx = V16(t + 0x10); ax = V16(t + 0xE); si = 7; number_draw();
        cx = 210; si = t_name(t); font_text();
    }
}

static void keep_name(int at, uint8_t c) { V8(NEW_NAME + at) = c; }

// @lift 83B3 near nocheck
/* dx:ax, if it is good enough: ask for a name, and show the table */
void high_score_enter(void)
{
    const uint32_t score = (uint32_t)dx << 16 | ax;
    int place = 0;
    while (place < TABLE_COUNT && score <= t_score(TABLE + place * TABLE_ENTRY)) place++;
    if (place == TABLE_COUNT) return;
    const uint16_t t = TABLE + place * TABLE_ENTRY;
    for (int i = TABLE_COUNT - 1; i > place; i--)
        for (int b = 4; b < TABLE_ENTRY; b++) V8(TABLE + i * TABLE_ENTRY + b) = V8(TABLE + (i - 1) * TABLE_ENTRY + b);
    t_score(t) = score;
    fade_out();
    screen_clear();
    logo_background();
    bx = 0x70; cx = 0x90;
    pal_grey();
    bp = CLEAR | FONT_TEXT; cx = 28; dx = 112; si = 0x42FD;
    font_text();
    gfx_show();
    fade_in();
    key_clear_all();
    bp = SOLID | FONT_LARGE; cx = 115; dx = 144;
    const int n = line_read(9, 0x20, keep_name);
    if (n) V8(NEW_NAME + n) = 0;
    es = data_seg;
    si = n ? NEW_NAME : 0x42E5;
    di = t_name(t);
    text_copy();
    high_scores_screen();
}

/* ---- the health bars ---- */
#define low_health V8(0x43B9)           /* FFh: KO flashes */
#define p_shown(p) V8((p) + 0x16)       /* the health the bar shows. It goes after the true one */

// @lift 850A near junk ax flags
/* (_damInit) */
void bars_init(void)
{
    low_health = 0;
    ax = 0x4316;
    extras_add();
    if (get_cf()) fatal(0x8517);
    V16(0x4314) = ax;
}

/* health colour first and lost colour second, from the middle of the screen out */
static void part(uint16_t x, uint16_t y, uint16_t wide, uint16_t high, uint16_t colours)
{
    if (!wide) return;
    ax = x; bx = y; cx = wide; dx = high; bp = colours;
    gfx_box();
}

// @lift 864E near junk ax bx cx dx si di flags
/* that of the player di at cx */
void health_bar(void)
{
    const uint16_t x = cx;
    const int8_t health = p_health(di);
    int8_t now = p_shown(di);
    if (now < health) now = (int8_t)(now + 3) <= health ? now + 3 : health;
    else if (now > health) now = (int8_t)(now - 3) >= health ? now - 3 : health;
    p_shown(di) = now;
    V8(di + 0x15) = now;
    const uint8_t left = now == 100 ? 128 : (uint8_t)((uint32_t)(uint16_t)now * 0x8000 / 0x6400), lost = 128 - left;
    const int second = V8(p_obj(di) + OBJ_PLAYER) != 0;
    if (second) {
        part(x, 14, left, 8, 0x1E1E);
        part(x + left, 14, lost, 8, 0x1B1B);
    } else {
        part(x, 14, lost, 8, 0x1B1B);
        part(x + lost, 14, left, 8, 0x1E1E);
    }
    part(x, 13, 128, 1, 0x1F1F);
    part(x, 22, 128, 1, 0x1F1F);
    part(second ? x + 128 : x - 1, 14, 1, 8, 0x1F1F);
    bp = 0xFFFF;
}

// @lift 86F5 near junk ax dx si bp flags
/* the mark of a round won by the side si, at cx */
void win_mark(void)
{
    if (!s_wins(si)) return;
    ax = 0; bp = 0; dx = 10; si = 0xF2CB;
    sprite_draw();
}

// @lift 8709 near junk ax bx cx dx si flags
/* KO, which would flash */
void ko_sign(void)
{
    si = low_health == 0xFF && V8(0x169C) != 0xFF ? 0xF33D : 0xF33E;
    cx = 152; dx = 11; ax = 16; bx = 14;
    gfx_draw_res();
}

// @lift 872D near junk bx cx dx si bp flags
void bar_name(void)
{
    if (p_flags(di) & P_ABSENT) return;
    bp = CLEAR | FONT_SMALL; dx = 27; si = fighter_name(V8(p_obj(di) + OBJ_FIGHTER));
    font_text();
}

// @lift 8521 near junk ax bx cx dx si di bp flags
/* all of it, over each frame of the fight. The bonus stages have only the names */
void bars_draw(void)
{
    if (stage < CARS) {
        cx = 24; di = PLAYER_1; health_bar();
        cx = 4; si = SIDE_1; win_mark();
        cx = 168; di = PLAYER_2; health_bar();
        cx = 300; si = SIDE_2; win_mark();
        ko_sign();
    }
    cx = 24; di = PLAYER_1; bar_name();
    di = PLAYER_2;
    cx = 296 - name_length(V8(p_obj(di) + OBJ_FIGHTER)) * 8;
    bar_name();
}
