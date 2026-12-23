/* bou.c - who fights whom: the way through the opponents, matches of two players, the rounds of a bout and what is
 * shown after each */
#include "memory.h"
#include "gme.h"
#include "boss.h"
#include "cheat.h"
#include "resume.h"
#include <string.h>

#define winner_side V16(0x291E)
#define points_to_add V32(0x2920)
#define behind_text V16(0x2918)         /* a block: what is behind the two lines */
#define last_shown V8(0x2A3D)           /* the seconds left to go on, as shown */
#define credits V8(0x2A3E)
#define skip_counting V8(0x2A3F)        /* FFh: a button was pressed, so do not show each step */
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
#define TEXT_YOU_LOSE 0x2AA2
#define TEXT_WHO_WINS 0x2AAB
#define TEXT_CONTINUE 0x2AB7
#define TEXT_CREDITS 0x2AC2
#define TEXT_GAME_OVER 0x2ACC
#define TEXT_NUMBER 0x425C

/* ---- used all over ---- */
void fade_out(void) { pal_fade_out_all(25); }
void fade_in(void) { pal_fade_in_all(25); }
void screen_clear(void) { gfx_clear(0); }

/* show a text over the fight for two seconds */
static void message(uint16_t x, uint16_t text)
{
    const uint16_t string = str_add(text, x, 62, CLEAR | FONT_LARGE);
    run_for(4);
    if (string) str_remove(string);
}

void side_begin(Side *s, uint8_t fighter)
{
    s->fighter = fighter;
    s->wins = 0;
}

/* a player's level is how hard it is for him, so it counts down from 7 */
void levels_against_computer(void)
{
    const int one = who_plays & PLAYER_ONE;
    player_1->level = side_1->level ^ (one ? 7 : 0);
    player_2->level = side_2->level ^ (one ? 0 : 7);
}

void levels_versus(void)
{
    player_1->level = side_1->versus_level;
    player_2->level = side_2->versus_level;
}

/* ---- the texts at the end of a round ---- */

static void show_strings(void)
{
    score_lines();
    str_wipe_all();
    str_draw_all();
    gfx_show();
}

/* the points in points_to_add, a hundred at a time */
void points_count(Player *p)
{
    if (points_to_add) {
        skip_counting = 0;
        ctl_stop();
        ctl_paused = 0;
        str_add(TEXT_BONUS, 100, 114, CLEAR | FONT_LARGE);
        uint32_t so_far = 0;
        do {
            so_far += 100;
            num_to_text(so_far, 5, TEXT_BONUS_DIGITS);
            score_add(p, 100);
            if (skip_counting == 0xFF) continue;
            show_strings();
            if (ctl_buttons_or_enter()) skip_counting = 0xFF;
        } while (so_far != points_to_add);
        if (skip_counting == 0xFF) show_strings();
        ctl_stop();
        ctl_paused = 0;
        pause_for(4);
    }
    str_close();
}

/* the end of a bonus stage: 75000 points if it was the car or the drums and nothing is left */
void bonus_points_count(int player)
{
    if ((stage == CARS || stage == DRUMS) && perfect == 0xFF) {
        font_text(TEXT_PERFECT, 125, 62, CLEAR | FONT_LARGE);
        gfx_show();
        wait_for(4);
        bonus_points = 75000;
    } else run_for(4);
    points_to_add = bonus_points;
    points_count(player ? player_2 : player_1);
}

/* the winner's name, and points for health and time */
void round_won(void)
{
    const int second = player_1->health <= player_2->health;
    Player *winner = second ? player_2 : player_1;
    const Object *o = object_of(winner);
    winner_side = fighter_of(o)->player ? SIDE_2 : SIDE_1;
    Side *side = (Side *)&V8(winner_side);
    side->wins++;
    if (!controls_of(second)->kind) { message(120, TEXT_YOU_LOSE); return; }    /* the computer has */
    const uint8_t f = fighter_of(o)->fighter;
    text_copy(TEXT_WINS, text_copy(fighter_name(f), TEXT_WHO_WINS));
    message(160 - (((uint8_t)name_length(f) * 10 + 40) >> 1), TEXT_WHO_WINS);
    const uint8_t health = winner->health;
    const uint16_t each = side->beaten <= 7 ? 300 : side->beaten == 11 ? 500 : 400, for_time = clock_seconds * 100;
    if (health == 100) message(125, TEXT_PERFECT);
    points_to_add = (uint32_t)health * each;
    num_to_text(points_to_add, 5, TEXT_VITAL_DIGITS);
    points_to_add += for_time;
    num_to_text(for_time, 5, TEXT_TIME_DIGITS);
    str_add(TEXT_TIME, 100, 62, CLEAR | FONT_LARGE);
    str_add(TEXT_VITAL, 100, 82, CLEAR | FONT_LARGE);
    run_for(2);
    points_count(winner);
}

void round_drawn(void) { message(115, TEXT_DRAW_GAME); }

void round_double_ko(void)
{
    run_for(4);
    gfx_draw(res_open(LIN_DOUBLEKO), 0, 128, 85, 64, 30);
    res_close(LIN_DOUBLEKO);
    gfx_show();
    wait_for(4);
}

/* 0: Esc */
int round_and_result(Match m)
{
    int out_of_time;
    const int how = round_play(m, &out_of_time);
    Player *p1 = player_1, *p2 = player_2;
    if (p1->health == p2->health) {
        p1->flags2 |= P2_NO_INPUT;
        p2->flags2 |= P2_NO_INPUT;
    } else {
        const int first = p1->health > p2->health;
        (first ? p1 : p2)->flags |= P_WON;
        (first ? p2 : p1)->flags2 |= P2_NO_INPUT;
    }
    if (out_of_time) message(115, TEXT_TIME_OVER);
    switch (how) {
    case ROUND_WON: round_won(); return 1;
    case ROUND_DRAWN: round_drawn(); return 1;
    case ROUND_QUIT: return 0;
    default: round_double_ko(); return 1;
    }
}

/* ROUND and BATTLE, then FIGHT! (_bouDispRound) */
void round_announce(void)
{
    enum { X = 125, Y = 62, WIDE = 70, HIGH = 16, X_2 = 124, Y_2 = 82, WIDE_2 = 72, HIGH_2 = 8 };        /* the two lines */
    Part part;
    if (stage >= CARS) return;
    V8(TEXT_ROUND + 6) = '0' + round_number;
    V8(TEXT_BATTLE + 7) = '0' + battle / 10;
    V8(TEXT_BATTLE + 8) = '0' + battle % 10;
    behind_text = mem_alloc_evict(WIDE * HIGH + WIDE_2 * HIGH_2);
    if (!behind_text) fatal(0x48B8);    /* Out of memory */
    uint16_t behind = mem_lock(behind_text);
    gfx_grab(behind, 0, X, Y, WIDE, HIGH, &part);
    gfx_grab(behind, WIDE * HIGH, X_2, Y_2, WIDE_2, HIGH_2, &part);
    mem_unlock(behind_text, CHANGED);
    font_text(TEXT_ROUND, X, Y, CLEAR | FONT_LARGE);
    font_text(TEXT_BATTLE, X_2, Y_2, CLEAR | FONT_SMALL);
    gfx_show();
    wait_for(2);
    gfx_draw_solid(mem_lock(behind_text), 0, X, Y, WIDE, HIGH);
    mem_unlock(behind_text, CHANGED);
    font_text(TEXT_FIGHT, X + 5, Y, CLEAR | FONT_LARGE);
    gfx_show();
    play_sound(SOUND_FIGHT);
    wait_for(2);
    behind = mem_lock(behind_text);
    gfx_draw_solid(behind, 0, X, Y, WIDE, HIGH);
    gfx_draw_solid(behind, WIDE * HIGH, X_2, Y_2, WIDE_2, HIGH_2);
    mem_unlock(behind_text, CHANGED);
    mem_free(behind_text);
    gfx_show();
}

/* ---- the faces after a bout ---- */

/* on the left, or the second side's on the right. The loser looks beaten */
void side_face(const Side *s, int second)
{
    const uint16_t table = s->wins == 2 ? LARGE_FACES : LARGE_FACES_BEATEN;
    if (second) select_face(s->fighter, table, 192, 8, 0x4040, 0, 0);
    else select_face(s->fighter, table, 0, 8, 0x3030, OBJ_FLIP_X, 0);
}

/* both, on an empty screen */
void both_faces(void)
{
    fade_out();
    screen_clear();
    side_face(side_1, 0);
    side_face(side_2, 1);
}

/* the winner says something */
void winner_speaks(void)
{
    both_faces();
    gfx_show();
    fade_in();
    const uint8_t f = side_1->wins == 2 ? side_1->fighter : side_2->fighter;
    type_text(winner_text(f, rand_next() >> 1 & 1), 1, 144, 26);
    pause_for(5);
}

/* ---- to go on after losing ---- */

/* CONTINUE and a number, in 5 by 7 dots */
void countdown_draw(uint8_t n)
{
    const uint16_t rows = 0x29DC + n * 8;       /* a byte for each */
    V8(TEXT_CONTINUE + 9) = '0' + n;
    for (int y = 0; y < 7; y++) for (int x = 0; x < 5; x++) {
        const int on = V8(rows + y) << x & 0x80;
        sprite_draw(on ? SPR_COUNTDN1 : SPR_COUNTDN0, 180 + x * 24, 16 + y * 24, 0x2020, 0);
    }
    font_text(TEXT_CONTINUE, 0, 0, SOLID);
}

void credits_draw(void)
{
    V8(TEXT_CREDITS + 8) = '0' + credits;
    font_text(TEXT_CREDITS, 248, 0, SOLID);
}

static uint8_t loser(void) { return side_1->wins == 2 ? side_2->fighter : side_1->fighter; }

/* ten seconds. 1: he pressed a button */
static int count_down(void)
{
    last_shown = 9;
    clock_set(9, 50);
    clock_go();
    for (;;) {
        const uint8_t pressed = ctl_buttons_or_enter();
        if (pressed) return !(pressed & ESCAPE);
        idle();
        if (clock_seconds == last_shown) continue;
        last_shown = clock_seconds;
        countdown_draw(last_shown);
        gfx_wait_retrace();
        gfx_show();
        if (last_shown) continue;
        pause_for(2);
        return 0;
    }
}

/* CONTINUE? 1: yes, for a credit */
int ask_continue(void)
{
    const uint8_t limit = time_limit;
    time_limit = 0xFF;                  /* so that the clock counts */
    fade_out();
    screen_clear();
    pal_load_once(PAL_GENERAL, 0x20, 16);
    select_face(loser(), LARGE_FACES_BEATEN, 0, 8, 0x3030, OBJ_FLIP_X, 0);
    credits_draw();
    countdown_draw(credits || cheats.endless ? 9 : 0);
    gfx_show();
    fade_in();
    const int yes = (credits || cheats.endless) && count_down();
    if (yes) credits -= !cheats.endless;
    else {
        pal_grey(0x20, 0xE0);
        pal_show_all();
        font_text(TEXT_GAME_OVER, 106, 94, CLEAR | FONT_TEXT);
        gfx_show();
        pause_for(5);
    }
    time_limit = limit;
    return yes;
}

/* ---- one player, or two one after the other, against all the others ---- */

/* after 3 or 4 rounds the side ahead has won. After 4 equal ones the computer has */
static void decide(void)
{
    Side *s1 = side_1, *s2 = side_2;
    if (round_number != 3 && round_number != 4) return;
    if (s1->wins == s2->wins) {
        if (round_number == 3) return;
        const int one = who_plays & PLAYER_ONE;
        s1->wins = one ? 0 : 2;
        s2->wins = one ? 2 : 0;
    } else if (s1->wins != 2 && s2->wins != 2) {
        if (s1->wins == 1) s1->wins = 2;
        else if (s2->wins == 1) s2->wins = 2;
    }
}

static Match match_now(void) { return (Match){ side_1->fighter, side_2->fighter, now_stage, who_plays }; }

static void bout_begin(Match m)
{
    now_stage = m.arena;
    who_plays = m.players;
    side_begin(side_1, m.fighter_1);
    side_begin(side_2, m.fighter_2);
    round_number = 0;
}

/* a bonus stage for the player who won. 0: Esc */
static int bonus_stage(uint8_t which)
{
    const uint8_t limit = time_limit;
    Match m = match_now();
    const int second = !(m.players & PLAYER_ONE);
    int out_of_time;
    m.arena = which;
    if (second) m.fighter_1 |= NOT_THERE; else m.fighter_2 |= NOT_THERE;
    fade_out();
    screen_clear();
    gfx_show();
    time_limit = 0xFF;
    if (round_play(m, &out_of_time) == ROUND_QUIT) return 0;
    bonus_points_count(second);
    time_limit = limit;
    return 1;
}

#define opponent_beaten(face) V8(OPPONENTS_BEATEN + (face))

/* how many faces can be chosen: Balrog and so on come after the first 7. face: the winner's */
static void open_bosses(uint8_t face)
{
    int beaten = 0;
    for (int i = 0; i < 12; i++) if (i != face && opponent_beaten(i) == 0xFF) beaten++;
    if (boss.on && face >= 8 && beaten == 7) return;            /* a boss has all of the eight to beat */
    if (beaten >= 7) faces_open = beaten >= 10 ? 12 : 11;
}

/* the player won the bout. 0: it is over */
static int player_won(const Side *won)
{
    winner_speaks();
    const uint8_t n = won->beaten;
    if (n == 3 && !bonus_stage(CARS)) return 0;
    if (n == 6 && !bonus_stage(BARRELS)) return 0;
    if (n == 9 && !bonus_stage(DRUMS)) return 0;
    return 1;
}

/* the computer won it. 0: he does not go on */
static int computer_won(const Side *lost)
{
    winner_speaks();
    goes_on = 0xFF;
    if (!ask_continue()) return 0;
    if (he_goes_on != 0xFF) opponent_beaten(face_of(lost->fighter)) = 0xFF;
    he_goes_on = 0xFF;
    any_face = 0xFF;                    /* he may choose another fighter */
    gfx_box(0, 8, 128, 128, 0);
    select_face(loser(), LARGE_FACES, 0, 8, 0x3030, OBJ_FLIP_X, 0);
    gfx_show();
    pause_for(2);
    return 1;
}

/* rounds until a side has two. 0: Esc */
static int bout(void)
{
    do {
        if (!resume.now) {
            round_number++;
            battle++;
            levels_against_computer();
        }
        if (!round_and_result(match_now())) return 0;
        decide();
    } while (side_1->wins != 2 && side_2->wins != 2);
    return 1;
}

static void all_opponents(Match m)
{
    if (!resume.now) {
        battle = 0;
        credits = 3;
        he_goes_on = 0;
        side_1->beaten = side_2->beaten = 0;
    }
    for (;;) {
        if (!resume.now) bout_begin(m);
        if (!bout()) return;
        const int first = side_1->wins == 2;
        Side *won = first ? side_1 : side_2, *lost = first ? side_2 : side_1;
        won->beaten++;
        int second = !first;            /* who chooses now */
        if (who_plays & (first ? PLAYER_ONE : PLAYER_TWO)) {
            if (!player_won(won)) return;
            if (lost->fighter == M_BISON) { ending(won); break; }
            he_goes_on = 0;
            opponent_beaten(face_of(lost->fighter)) = 0xFF;
            open_bosses(face_of(won->fighter));
            opponent_chosen = 0;
        } else {
            if (!computer_won(lost)) break;
            second = !(who_plays & PLAYER_ONE);
        }
        m = match_now();
        if (second) m.fighter_1 = NOBODY; else m.fighter_2 = NOBODY;
        if (!select_screen(&m)) return;
        m.players = who_plays;
        versus_screen(&m);
    }
    high_score_enter((who_plays & PLAYER_TWO ? player_2 : player_1)->score);
}

void tournament(Match m)
{
    all_opponents(m);
    select_reset();
    goes_on = 0;
}

/* ---- two players ---- */

/* the results of a side: by fighter won, lost, drawn and one unused */
#define RESULTS_1 0x2954
#define RESULTS_2 0x2994
enum { WON, LOST, DRAWN, RESULTS };
#define total_of(i) V16(0x29D4 + (i) * 2)
#define last_fighters V16(0x291C)       /* of the last match, the first in the high byte */

/* with the bosses (boss.h) there are 12 rows. The game has room for eight fighters, so theirs are here */
uint16_t boss_results[2][4 * 4];
static int rows(void) { return boss.on ? 12 : 8; }
static int row_y(int row) { return boss.on ? 20 + row * 13 + (row == 12 ? 6 : 0) : 32 + row * 16 + (row == 8 ? 10 : 0); }
static uint16_t *result_at(int side, int row, int i)
{
    if (row >= 8) return &boss_results[side][(row - 8) * 4 + i];
    return (uint16_t *)&V16((side ? RESULTS_2 : RESULTS_1) + row * 8 + i * 2);
}

void versus_names(void)
{
    pal_keep_and_dim(0x30, 16, 50);
    pal_keep_and_dim(0x40, 16, 50);
    for (int f = 0; f < rows() * 2; f += 2)
        font_text(fighter_name(f), 160 - name_length(f) * 5, row_y(f >> 1), CLEAR | FONT_LARGE);
}

void number_draw(uint32_t n, int digits, uint16_t x, uint16_t y)
{
    num_to_text(n, digits, TEXT_NUMBER);
    font_text(TEXT_NUMBER, x, y, CLEAR | FONT_LARGE);
}

/* count the last match, which `won` has won, or nobody, and show the table of a side */
void versus_table(int side, const Side *won, uint16_t x)
{
    const Side *s = side ? side_2 : side_1;
    const int total = rows();
    ++*result_at(side, s->fighter >> 1, !won ? DRAWN : won == s ? WON : LOST);
    for (int i = 0; i < RESULTS; i++) {
        font_char("WLD"[i], x + 20 + i * 33, 0, CLEAR | FONT_LARGE);
        total_of(i) = 0;
    }
    for (int row = 0; row <= total; row++) for (int i = 0; i < RESULTS; i++) {
        const uint16_t n = row == total ? total_of(i) : *result_at(side, row, i);
        total_of(i) += n;
        number_draw(n, 3, x + i * 33, row_y(row));
    }
}

/* rounds until one has two, or four. won: who, or NULL. 0: Esc */
static int versus_bout(const Side **won)
{
    for (;;) {
        if (!resume.now) {
            round_number++;
            battle++;
            levels_versus();
        }
        if (!round_and_result(match_now())) return 0;
        *won = round_number == 4 ? NULL : side_1->wins == 2 ? side_1 : side_2;
        if (round_number == 4 || (*won)->wins == 2) return 1;
    }
}

/* choose, fight, and the table, until Esc. 0: that was when choosing */
static int versus_matches(void)
{
    if (!resume.now) {
        for_two = 0xFF;
        for (int i = 0; i < 64; i += 2) { V16(RESULTS_1 + i) = 0; V16(RESULTS_2 + i) = 0; }
        memset(boss_results, 0, sizeof boss_results);
        player_1->score = player_2->score = 0;
        last_fighters = NOBODY << 8 | NOBODY;
    }
    for (;;) {
        if (!resume.now) {
            Match m = { last_fighters >> 8, last_fighters & 0xFF, 0, PLAYER_ONE | PLAYER_TWO };
            any_face = 0xFF;
            manual_check();
            const int chosen = select_screen(&m);
            any_face = 0;
            if (!chosen) return 0;
            last_fighters = m.fighter_1 << 8 | m.fighter_2;
            versus_screen(&m);
            battle = 0;
            side_1->beaten = side_2->beaten = 0;
            bout_begin(m);
        }
        const Side *won;
        if (!versus_bout(&won)) return 1;
        both_faces();
        versus_names();
        versus_table(0, won, 0);
        versus_table(1, won, 224);
        gfx_show();
        fade_in();
        if (pause_for(15000) & ESCAPE) return 1;
    }
}

void versus(void)
{
    if (!versus_matches()) return;
    obj_close();
    str_close();
    res_free_most();
    ctl_stop();
    ctl_paused = 0;
}
