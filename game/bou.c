/* bou.c - who fights whom: the way through the opponents, matches of two players, the rounds of a
 * bout and what is shown after each */
#include "x86.h"
#include "fight.h"
#include "gme.h"
#include "boss.h"
#include "resume.h"
#include <string.h>

#define TEXT_YOU_LOSE 0x2AA2

#define winner_side V16(0x291E)
#define points_to_add V32(0x2920)
#define POINTS_TO_ADD 0x2920
#define behind_text V16(0x2918)         /* segment: what is behind the two lines */
#define last_shown V8(0x2A3D)           /* the seconds left to go on, as shown */
#define last_fighters V16(0x291C)       /* of the last V.S. match */
#define winner_text(f, n) V16(0x2924 + (f) * 2 + (n) * 2)       /* two for each */
/* its texts. The digits are put in them */
#define TEXT_ROUND 0x2A40
#define TEXT_BATTLE 0x2A48
#define TEXT_FIGHT 0x2A52
#define TEXT_PERFECT 0x2A59
#define TEXT_TIME_OVER 0x2A61
#define TEXT_DRAW_GAME 0x2A6B
#define TEXT_TIME 0x2A75
#define TEXT_TIME_DIGITS 0x2A7C
#define TEXT_VITAL 0x2A82
#define TEXT_VITAL_DIGITS 0x2A89
#define TEXT_BONUS 0x2A8F
#define TEXT_BONUS_DIGITS 0x2A96
#define TEXT_WINS 0x2A9C
#define TEXT_WHO_WINS 0x2AAB
#define TEXT_CONTINUE 0x2AB7
#define TEXT_CREDITS 0x2AC2
#define TEXT_GAME_OVER 0x2ACC
#define BIG_DIGITS 0x29DC
#define TEXT_NUMBER 0x425C
#define credits V8(0x2A3E)
#define skip_counting V8(0x2A3F)        /* FFh: a button was pressed, so do not show each step */

/* ---- used all over ---- */
void fade_out(void) { ax = 25; regs_pal_fade_out_all(); }
void fade_in(void) { ax = 25; regs_pal_fade_in_all(); }
void screen_clear(void) { al = 0; regs_gfx_clear(); }

static void draw_text(uint16_t font, uint16_t x, uint16_t y, uint16_t text)
{
    bp = font; cx = x; dx = y; si = text;
    regs_font_text();
}

static void add_text(uint16_t font, uint16_t x, uint16_t y, uint16_t text)
{
    bp = font; cx = x; dx = y; si = text;
    regs_str_add();
}

/* let the fighters go on for so many halves of a second */
static void run_halves(uint16_t n) { ax = n; run_for(); }

/* show a text over the fight for two seconds */
static void message(uint16_t x, uint16_t text)
{
    add_text(CLEAR | FONT_LARGE, x, 62, text);
    uint16_t string = ax;
    run_halves(4);
    ax = string;
    regs_str_remove();
}

// @lift 4850 near junk flags
/* the side di: fighter al, no rounds won */
void side_begin(void)
{
    s_fighter(di) = al;
    s_wins(di) = 0;
}

// @lift 4857 near junk ax bx flags
/* how good the computer is: 0 to 7. A player counts down from 7 */
void levels_against_computer(void)
{
    const int one = who_plays & 1;
    bl = s_level(SIDE_1) ^ (one ? 7 : 0);
    bh = s_level(SIDE_2) ^ (one ? 0 : 7);
    p_level(PLAYER_1) = bl;
    p_level(PLAYER_2) = bh;
}

// @lift 4886 near junk ax flags
void level_copy(void) { p_level(di) = s_versus_level(si); }

// @lift 4877 near junk ax si di flags
void levels_versus(void)
{
    si = SIDE_1; di = PLAYER_1; level_copy();
    si = SIDE_2; di = PLAYER_2; level_copy();
}

/* ---- the texts at the end of a round ---- */

/* the points in points_to_add, a hundred at a time, for the player di */
static void count_points(void)
{
    if (points_to_add) {
        const uint16_t player = di;
        skip_counting = 0;
        regs_ctl_stop();
        ctl_paused = 0;
        add_text(CLEAR | FONT_LARGE, 100, 114, TEXT_BONUS);
        uint32_t so_far = 0;
        do {
            so_far += 100;
            ax = (uint16_t)so_far; dx = so_far >> 16; cx = 5;
            es = data_seg; di = TEXT_BONUS_DIGITS;
            regs_num_to_text();
            ax = 100; di = player;
            score_add();
            if (skip_counting != 0xFF) {
                score_lines();
                regs_str_wipe_all();
                regs_str_draw_all();
                gfx_show();
                regs_ctl_buttons_or_enter();
                if (!get_zf()) skip_counting = 0xFF;
            }
        } while (so_far != points_to_add);
        if (skip_counting == 0xFF) {
            score_lines();
            regs_str_wipe_all();
            regs_str_draw_all();
            gfx_show();
        }
        regs_ctl_stop();
        ctl_paused = 0;
        ax = 4;
        pause_for();
    }
    regs_str_close();
}

// @lift 47AD near nocheck
void points_count(void) { count_points(); }

// @lift 474B near nocheck
/* the end of a bonus stage, for the player whose fighter (ch or cl) has 80h: 75000 points if it was
 * the car or the drums and nothing is left */
void bonus_points_count(void)
{
    const uint16_t both = cx;
    if ((stage == CARS || stage == DRUMS) && perfect == 0xFF) {
        draw_text(CLEAR | FONT_LARGE, 125, 62, TEXT_PERFECT);
        gfx_show();
        ax = 4;
        wait_for();
        bonus_points = 75000;
    } else run_halves(4);
    di = both & 0x8000 ? PLAYER_2 : PLAYER_1;
    points_to_add = bonus_points;
    count_points();
}

// @lift 4613 near nocheck
/* a round was won: the name, and points for health and time. No carry */
void round_won(void)
{
    uint16_t controls = CONTROLS_1;
    di = PLAYER_1;
    if (p_health(PLAYER_1) <= p_health(PLAYER_2)) { di = PLAYER_2; controls = CONTROLS_2; }
    const uint16_t player = di, object = p_obj(di);
    winner_side = V8(object + OBJ_PLAYER) ? SIDE_2 : SIDE_1;
    s_wins(winner_side)++;
    if (!V16(controls)) {
        message(120, TEXT_YOU_LOSE);
        set_cf(0);
        return;
    }
    const uint8_t f = V8(object + OBJ_FIGHTER);
    es = data_seg;
    di = TEXT_WHO_WINS;
    si = fighter_name(f); regs_text_copy();
    di--;
    si = TEXT_WINS; regs_text_copy();           /* WINS */
    message(160 - (((uint8_t)name_length(f) * 10 + 40) >> 1), TEXT_WHO_WINS);
    const uint8_t beaten = s_beaten(winner_side), health = p_health(player);
    const uint16_t each = beaten <= 7 ? 300 : beaten == 11 ? 500 : 400;
    if (health == 100) message(125, TEXT_PERFECT);    /* PERFECT */
    points_to_add = (uint32_t)health * each;
    es = data_seg;
    ax = V16(POINTS_TO_ADD); dx = V16(POINTS_TO_ADD + 2); cx = 5; di = TEXT_VITAL_DIGITS;
    regs_num_to_text();
    const uint16_t for_time = clock_seconds * 100;
    points_to_add += for_time;
    ax = for_time; dx = 0; cx = 5; di = TEXT_TIME_DIGITS;
    regs_num_to_text();
    add_text(CLEAR | FONT_LARGE, 100, 62, TEXT_TIME);
    add_text(CLEAR | FONT_LARGE, 100, 82, TEXT_VITAL);
    run_halves(2);
    di = player;
    count_points();
    set_cf(0);
}

// @lift 45F6 near nocheck
void round_drawn(void)
{
    message(115, TEXT_DRAW_GAME);
    set_cf(0);
}

// @lift 45C8 near nocheck
void round_double_ko(void)
{
    run_halves(4);
    ax = 64; bx = 30; cx = 128; dx = 85;
    si = LIN_DOUBLEKO;
    regs_res_open();
    si = 0;
    regs_gfx_draw();
    si = LIN_DOUBLEKO;
    regs_res_close();
    gfx_show();
    ax = 4;
    wait_for();
    set_cf(0);
}

// @lift 4749 near
void round_quit(void) { set_cf(1); }

// @lift 4573 near nocheck
/* a round on stage dl of the fighters ch and cl, played by al. Carry: Esc */
void round_and_result(void)
{
    round_play();
    const int out_of_time = get_cf();
    const uint16_t how = bx;
    const uint8_t h1 = p_health(PLAYER_1), h2 = p_health(PLAYER_2);
    if (h1 == h2) {
        p_flags2(PLAYER_1) |= P2_NO_INPUT;
        p_flags2(PLAYER_2) |= P2_NO_INPUT;
    } else {
        p_flags(h1 > h2 ? PLAYER_1 : PLAYER_2) |= P_WON;
        p_flags2(h1 > h2 ? PLAYER_2 : PLAYER_1) |= P2_NO_INPUT;
    }
    if (out_of_time) message(115, TEXT_TIME_OVER);
    bx = how;
    switch (how) {
    case ROUND_WON: round_won(); break;
    case ROUND_DRAWN: round_drawn(); break;
    case ROUND_QUIT: round_quit(); break;
    default: round_double_ko();
    }
}

// @lift 488D near nocheck
/* ROUND, BATTLE, then FIGHT! (_bouDispRound) */
void round_announce(void)
{
    if (stage >= CARS) return;
    V8(TEXT_ROUND + 6) = '0' + round_number;
    V8(TEXT_BATTLE + 7) = '0' + battle / 10;
    V8(TEXT_BATTLE + 8) = '0' + battle % 10;
    dx = 0; ax = 70 * 16 + 72 * 8;
    regs_mem_alloc_evict();
    if (get_cf()) fatal(0x48B8);        /* Out of memory */
    behind_text = ax;                   /* what is behind the two lines */
    es = behind_text;
    regs_mem_lock();
    const uint16_t behind = es;
    si = 0; ax = 70; bx = 16; cx = 125; dx = 62; regs_gfx_grab();
    es = behind;
    si = 70 * 16; ax = 72; bx = 8; cx = 124; dx = 82; regs_gfx_grab();
    es = behind_text;
    regs_mem_unlock();
    draw_text(CLEAR | FONT_LARGE, 125, 62, TEXT_ROUND);
    draw_text(CLEAR | FONT_SMALL, 124, 82, TEXT_BATTLE);
    gfx_show();
    ax = 2; wait_for();
    es = behind_text;
    regs_mem_lock();
    si = 0; ax = 70; bx = 16; cx = 125; dx = 62; regs_gfx_draw_solid();
    es = behind_text;
    regs_mem_unlock();
    draw_text(CLEAR | FONT_LARGE, 130, 62, TEXT_FIGHT);
    gfx_show();
    play_sound(SOUND_FIGHT);
    ax = 2; wait_for();
    es = behind_text;
    regs_mem_lock();
    const uint16_t again = es;
    si = 0; ax = 70; bx = 16; cx = 125; dx = 62; regs_gfx_draw_solid();
    es = again;
    si = 70 * 16; ax = 72; bx = 8; cx = 124; dx = 82; regs_gfx_draw_solid();
    es = behind_text;
    regs_mem_unlock();
    regs_mem_free();
    gfx_show();
}

/* ---- the faces after a bout ---- */

// @lift 4A05 near junk ax bx cx dx si di bp es flags
/* the face of the side si at cx, dx, beaten or not */
void side_face(void)
{
    bl = s_fighter(si);
    di = s_wins(si) == 2 ? LARGE_FACES : LARGE_FACES_BEATEN;
    set_cf(0);
    select_face();
}

// @lift 49D7 near junk ax bx cx dx si di bp es flags
/* both, on an empty screen */
void both_faces(void)
{
    fade_out();
    screen_clear();
    ax = 4; bp = 0x3030; cx = 0; dx = 8; si = SIDE_1; side_face();
    ax = 0; bp = 0x4040; cx = 192; dx = 8; si = SIDE_2; side_face();
}

// @lift 4993 near nocheck
/* the winner says something */
void winner_speaks(void)
{
    const uint16_t c = cx, d = di, s = si;
    both_faces();
    gfx_show();
    fade_in();
    const uint8_t f = s_wins(SIDE_1) == 2 ? s_fighter(SIDE_1) : s_fighter(SIDE_2);
    regs_rand_next();
    si = winner_text(f, ax >> 1 & 1);
    bx = 26; cx = 1; dx = 144;
    type_text();
    ax = 5;
    pause_for();
    si = s; di = d; cx = c;
}

/* ---- to go on after losing ---- */

// @lift 4B58 near junk flags
/* a dot si of the large number */
void countdown_dot(void)
{
    uint16_t a = ax, b = bp;
    ax = 0; bp = 0x2020;
    regs_sprite_draw();
    bp = b; ax = a;
}

// @lift 4AED near junk flags
/* CONTINUE and the number al, in 5 by 7 dots */
void countdown_draw(void)
{
    Cpu keep = cpu;
    V8(TEXT_CONTINUE + 9) = '0' + al;
    const uint16_t rows = BIG_DIGITS + al * 8;
    for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 5; x++) {
            cx = 180 + x * 24; dx = 16 + y * 24;
            si = V8(rows + y) << x & 0x80 ? SPR_COUNTDN1 : SPR_COUNTDN0;
            countdown_dot();
        }
    }
    draw_text(SOLID, 0, 0, TEXT_CONTINUE);
    cpu = keep;
}

// @lift 4B41 near junk ax cx dx si bp flags
void credits_draw(void)
{
    al = credits + '0';
    V8(TEXT_CREDITS + 8) = al;
    draw_text(SOLID, 248, 0, TEXT_CREDITS);
}

// @lift 4A18 near nocheck
/* CONTINUE? Carry: yes, for a credit */
void ask_continue(void)
{
    const uint8_t limit = time_limit;
    const uint16_t c = cx, d = di;
    time_limit = 0xFF;                  /* so that the clock counts */
    fade_out();
    screen_clear();
    si = PAL_GENERAL; bx = 0x20; cx = 16;
    regs_pal_load();
    regs_res_remove();
    bx = s_wins(SIDE_1) == 2 ? s_fighter(SIDE_2) : s_fighter(SIDE_1);
    ax = 4; bp = 0x3030; cx = 0; dx = 8; di = LARGE_FACES_BEATEN;
    set_cf(0);
    select_face();
    credits_draw();
    al = credits ? 9 : 0;
    countdown_draw();
    gfx_show();
    fade_in();
    int yes = 0;
    if (credits) {
        uint8_t *shown = &last_shown;
        *shown = 9;
        ah = 9; al = 50;
        regs_clock_set();
        clock_go();
        for (;;) {
            ctl_none();
            regs_ctl_buttons_or_enter();
            if (al & 0x80) break;
            if (al) { yes = 1; break; }
            idle();
            al = clock_seconds;
            if (al == *shown) continue;
            *shown = al;
            countdown_draw();
            gfx_wait_retrace();
            gfx_show();
            if (*shown) continue;
            ax = 2;
            pause_for();
            break;
        }
    }
    if (yes) credits--;
    else {
        bx = 0x20; cx = 0xE0;
        regs_pal_grey();
        pal_show_all();
        draw_text(CLEAR | FONT_TEXT, 106, 94, TEXT_GAME_OVER);  /* GAME OVER */
        gfx_show();
        ax = 5;
        pause_for();
    }
    di = d; cx = c;
    time_limit = limit;
    set_cf(yes);
}

/* ---- one player, or two one after the other, against all the others ---- */

/* 3 and 4 rounds: the side ahead has won. After 4 equal ones the computer has */
static void decide(void)
{
    const uint8_t w1 = s_wins(SIDE_1), w2 = s_wins(SIDE_2);
    if (round_number != 3 && round_number != 4) return;
    if (w1 == w2) {
        if (round_number == 3) return;
        const int swap = who_plays & 1;
        s_wins(swap ? SIDE_2 : SIDE_1) = 2;
        s_wins(swap ? SIDE_1 : SIDE_2) = 0;
    } else if (w1 != 2 && w2 != 2) {
        if (w1 == 1) s_wins(SIDE_1) = 2;
        else if (w2 == 1) s_wins(SIDE_2) = 2;
    }
}

/* the fighters and stage are in cx and dl. 1: Esc */
static int play_round(void)
{
    dl = now_stage;
    al = who_plays;
    ch = s_fighter(SIDE_1);
    cl = s_fighter(SIDE_2);
    round_and_result();
    return get_cf();
}

static void bout_begin(void)
{
    now_stage = dl;
    who_plays = al;
    al = ch; di = SIDE_1; side_begin();
    al = cl; di = SIDE_2; side_begin();
    round_number = 0;
}

/* the bonus stage for the player who won. 1: Esc */
static int bonus_stage(uint8_t which)
{
    const uint8_t limit = time_limit;
    dl = which;
    al = who_plays;
    ch = s_fighter(SIDE_1); cl = s_fighter(SIDE_2);
    if (al & 1) cl |= 0x80; else ch |= 0x80;
    const uint16_t a = ax, both = cx;
    fade_out();
    screen_clear();
    gfx_show();
    ax = a; cx = both; dl = which;
    time_limit = 0xFF;
    round_play();
    if (bx == ROUND_QUIT) return 1;
    cx = both;
    bonus_points_count();
    time_limit = limit;
    return 0;
}

/* how many faces can be chosen: Balrog and so on come after the first 7 */
static void open_bosses(uint8_t face)
{
    int beaten = 0;
    for (int i = 0; i < 12; i++) if (i != face && V8(OPPONENTS_BEATEN + i) == 0xFF) beaten++;
    if (boss.on && face >= 8 && beaten == 7) return;            /* a boss has all of the eight to beat */
    if (beaten >= 7) faces_open = beaten >= 10 ? 12 : 11;
}

// @lift 40F9 near nocheck
/* stage dl, the fighters ch and cl, and in al who plays */
void tournament(void)
{
    if (!resume.now) {
        battle = 0;
        credits = 3;
        he_goes_on = 0;                 /* FFh: he lost, and goes on */
        s_beaten(SIDE_1) = 0;
        s_beaten(SIDE_2) = 0;
    }
    for (;;) {
        if (!resume.now) bout_begin();
        do {
            if (!resume.now) {
                round_number++;
                battle++;
                levels_against_computer();
            }
            if (play_round()) goto end;
            decide();
        } while (s_wins(SIDE_1) != 2 && s_wins(SIDE_2) != 2);
        const int first = s_wins(SIDE_1) == 2;
        const uint16_t won = first ? SIDE_1 : SIDE_2, lost = first ? SIDE_2 : SIDE_1;
        cx = first ? s_fighter(won) << 8 | NOBODY : NOBODY << 8 | s_fighter(won);
        s_beaten(won)++;
        si = won; di = lost;
        if (who_plays & (first ? 1 : 2)) {
            const uint16_t next = cx;
            winner_speaks();
            const uint8_t n = s_beaten(won);
            if (n == 3 && bonus_stage(CARS)) goto end;
            if (n == 6 && bonus_stage(BARRELS)) goto end;
            if (n == 9 && bonus_stage(DRUMS)) goto end;
            if (s_fighter(lost) == M_BISON) {      /* that was M. Bison */
                si = won;
                bl = s_fighter(won);
                ending();
                break;
            }
            he_goes_on = 0;
            V8(OPPONENTS_BEATEN + face_of(s_fighter(lost))) = 0xFF;
            open_bosses(face_of(s_fighter(won)));
            opponent_chosen = 0;
            cx = next;
        } else {
            winner_speaks();
            goes_on = 0xFF;
            ask_continue();
            if (!get_cf()) break;
            if (he_goes_on != 0xFF) V8(OPPONENTS_BEATEN + face_of(s_fighter(lost))) = 0xFF;
            he_goes_on = 0xFF;
            const uint16_t next = who_plays & 1 ? s_fighter(SIDE_1) << 8 | NOBODY : NOBODY << 8 | s_fighter(SIDE_2);
            any_face = 0xFF;          /* he may choose another fighter */
            bp = 0; ax = 0; bx = 8; cx = 128; dx = 128;
            regs_gfx_box();
            bx = s_wins(SIDE_1) == 2 ? s_fighter(SIDE_2) : s_fighter(SIDE_1);
            ax = 4; bp = 0x3030; cx = 0; dx = 8; di = LARGE_FACES;
            set_cf(0);
            select_face();
            gfx_show();
            ax = 2;
            pause_for();
            cx = next;
        }
        al = who_plays;
        select_screen();
        if (al & 0x80) goto end;
        al = who_plays;
        versus_screen();
    }
    di = who_plays & 2 ? PLAYER_2 : PLAYER_1;
    ax = V16(di + 6); dx = V16(di + 8);
    high_score_enter();
end:
    select_reset();
    goes_on = 0;
}

/* ---- two players ---- */
#define RESULTS_1 0x2954                /* by fighter: won, lost, drawn and one unused */
#define RESULTS_2 0x2994
#define TOTALS 0x29D4

/* with the bosses (boss.h) there are 12 rows. The game has room for eight fighters, so theirs are here */
uint16_t boss_results[2][4 * 4];
static int rows(void) { return boss.on ? 12 : 8; }
static int row_y(int row) { return boss.on ? 20 + row * 13 + (row == 12 ? 6 : 0) : 32 + row * 16 + (row == 8 ? 10 : 0); }
static uint16_t *result_at(int side, int row, int i)
{
    return row >= 8 ? &boss_results[side][(row - 8) * 4 + i] : (uint16_t *)&V16((side ? RESULTS_2 : RESULTS_1) + row * 8 + i * 2);
}

// @lift 4485 near junk ax bx cx dx si di bp es flags
/* the names of the eight fighters */
void versus_names(void)
{
    bx = 0x30; cx = 16; dx = 50; regs_pal_keep_and_dim();
    bx = 0x40; cx = 16; dx = 50; regs_pal_keep_and_dim();
    for (int f = 0; f < rows() * 2; f += 2) draw_text(CLEAR | FONT_LARGE, 160 - name_length(f) * 5, row_y(f >> 1), fighter_name(f));
}

// @lift 84E9 near junk ax flags
/* bx:ax as si digits at cx, dx */
void number_draw(void)
{
    const uint16_t c = cx, x = dx, d = di, s = si, e = es;
    es = data_seg;
    di = TEXT_NUMBER;
    cx = si; dx = bx;
    regs_num_to_text();
    cx = c; dx = x; si = TEXT_NUMBER;
    regs_font_text();
    es = e; si = s; di = d; cx = c;
}

// @lift 44C9 near junk ax bx cx bp es flags
/* the table of the side bx at cx. With dx it counts the last bout, which the side si won */
void versus_table(void)
{
    const uint16_t d = dx, d2 = di, s = si, x = cx;
    const int result = !dx ? 4 : bx == si ? 0 : 2;
    const int side = bx != SIDE_1, total = rows();
    ++*result_at(side, s_fighter(bx) >> 1, result >> 1);
    bp = CLEAR | FONT_LARGE;
    dx = 0;
    cx = x + 20; al = 'W'; regs_font_char();
    cx += 23; al = 'L'; regs_font_char();
    cx += 23; al = 'D'; regs_font_char();
    for (int i = 0; i < 3; i++) V16(TOTALS + i * 2) = 0;
    for (int row = 0; row <= total; row++) {
        for (int i = 0; i < 3; i++) {
            ax = row == total ? V16(TOTALS + i * 2) : *result_at(side, row, i);
            V16(TOTALS + i * 2) += ax;
            bx = 0; si = 3;
            bp = CLEAR | FONT_LARGE;
            cx = x + i * 33; dx = row_y(row);
            number_draw();
        }
    }
    dx = d; di = d2; si = s;
}

// @lift 4379 near nocheck
/* until Esc: choose, fight, and the table */
void versus(void)
{
    if (!resume.now) {
        for_two = 0xFF;
        for (int i = 0; i < 64; i += 2) { V16(RESULTS_1 + i) = 0; V16(RESULTS_2 + i) = 0; }
        memset(boss_results, 0, sizeof boss_results);
        V32(PLAYER_1 + 6) = 0;
        V32(PLAYER_2 + 6) = 0;
        last_fighters = 0xFFFF;           /* the fighters of the last bout */
    }
    for (;;) {
        if (!resume.now) {
            al = 3;
            cx = last_fighters;
            any_face = 0xFF;
            manual_check();
            select_screen();
            any_face = 0;
            if (al & 0x80) return;
            last_fighters = cx;
            versus_screen();
            battle = 0;
            s_beaten(SIDE_1) = 0;
            s_beaten(SIDE_2) = 0;
            bout_begin();
        }
        uint16_t won, any = 1;
        for (;;) {
            if (!resume.now) {
                round_number++;
                battle++;
                levels_versus();
            }
            if (play_round()) goto end;
            won = SIDE_1;
            if (round_number == 4) { any = 0; break; }
            if (s_wins(SIDE_1) == 2) break;
            won = SIDE_2;
            if (s_wins(SIDE_2) == 2) break;
        }
        both_faces();
        versus_names();
        dx = any; si = won; bx = SIDE_1; cx = 0; versus_table();
        bx = SIDE_2; cx = 224; versus_table();
        gfx_show();
        fade_in();
        ax = 15000;
        pause_for();
        if (al & 0x80) break;
    }
end:
    regs_obj_close();
    regs_str_close();
    regs_res_free_most();
    regs_ctl_stop();
    ctl_paused = 0;
}
