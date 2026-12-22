/* gme.h - the game around the fights: rounds, menus and pictures */
#ifndef GAME_GME_H
#define GAME_GME_H
#include "objects.h"
#include "controls.h"
#include "fight.h"

/* ---- waiting: what was pressed. PLAYER_ONE and PLAYER_TWO for a button, ESCAPE, or 0 ---- */
#define ANY_KEY 0x40
uint8_t pause_for(uint16_t halves);     /* that many halves of a second, or until a button. In the attract mode any key does */
void wait_for(uint16_t halves);         /* and with nothing to stop it */
void run_for(uint16_t halves);          /* and the fight goes on */

/* scan codes */
enum { KEY_ESC = 0x01, KEY_X = 0x2D, KEY_CTRL = 0x1D, KEY_ALT = 0x38, KEY_F1 = 0x3B, KEY_F2 = 0x3C, KEY_F5 = 0x3F, KEY_F6 = 0x40 };
#define key_down(k) (key_state(k) & 2)

/* ---- the screen (gme.c, bou.c) ---- */
void fade_out(void), fade_in(void), screen_clear(void);
void picture(uint16_t res, uint16_t palette);           /* the whole screen, out of the dark */
void logo_background(void);
void number_draw(uint32_t n, int digits, uint16_t x, uint16_t y);

/* ---- who fights whom (bou.c) ---- */
/* a side of the match, which is a player or the computer */
typedef struct __attribute__((packed, may_alias)) {
    uint8_t fighter;                    /* times 2 */
    uint8_t wins;                       /* rounds */
    uint8_t beaten;                     /* opponents */
    uint8_t unused;
    uint8_t level;                      /* how good the computer is against him, 0 to 7 */
    uint8_t versus_level;
} Side;
#define side_1 ((Side *)&V8(SIDE_1))
#define side_2 ((Side *)&V8(SIDE_2))

typedef struct {
    uint8_t fighter_1, fighter_2;       /* times 2, or NOBODY */
    uint8_t arena;                      /* the stage, times 2 */
    uint8_t players;                    /* who plays: PLAYER_ONE, PLAYER_TWO or both. The others are the computer */
} Match;
enum { NOT_THERE = 0x80 };              /* with a fighter: he stays away, in a bonus stage */
void tournament(Match m);               /* against all the others */
void versus(void);                      /* two players, until Esc */
void round_announce(void);

/* ---- a round (gme.c) ---- */
enum { ROUND_WON = 0, ROUND_DRAWN = 2, ROUND_QUIT = 4, ROUND_DOUBLE_KO = 6 };
int round_play(Match m, int *out_of_time);              /* how it ended */
void frame_run(void);
void game_quit(void);
void game_exit(uint16_t message);       /* end with a message of the original's */
uint8_t high_scores_screen(void);

/* ---- choosing the fighters (sel.c) ---- */
void select_reset(void);                /* nobody is beaten yet */
int select_screen(Match *m);            /* m: who plays, and the fighters of the last bout. 0: Esc */
void versus_screen(const Match *m);     /* the two, before a bout */
/* a large face. table: LARGE_FACES or LARGE_FACES_BEATEN. named: with his name under it */
void select_face(uint8_t fighter, uint16_t table, int16_t x, int16_t y, uint16_t colours, int flip, int named);

/* ---- options (opt.c) ---- */
void options(void);
int joystick_screen(void);              /* 0: there are no joysticks */

/* ---- scores (sco.c) ---- */
void scores_init(void), score_lines(void), bars_init(void);
void scores_load(void), scores_save(void);
void high_score_enter(uint32_t score);  /* if it is good enough */
void high_scores_show(void);

/* ---- texts (end.c) ---- */
void ending(const Side *winner);
#define winner_text(f, n) V16(0x2924 + (f) * 2 + (n) * 2)       /* what he says when he wins: two for each */
void manual_check(void);                /* the question from the manual, once */
void type_text(uint16_t text, uint16_t x, uint16_t y, uint8_t wide);    /* slowly, in lines */
/* Read a line at x, y: up to `most` characters from `first` to 7Eh. keep() is called for each, and with 0 for one
 * taken back. Returns how many there are */
int line_read(uint16_t x, uint16_t y, uint16_t font, int most, int first, void (*keep)(int at, uint8_t c));

/* ---- the fighters (fgt.c, hit.c, ai.c) ---- */
void fighters_begin(uint8_t fighter_1, uint8_t fighter_2);
void fighters_camera(uint16_t *x, uint16_t *y);         /* where the stage is scrolled to */
void ai_range(void), hit_load(void), hit_all(void);

/* ---- the PC (sys.c) ---- */
void quit(uint16_t message);            /* put the PC back as it was, and end */
void errors_begin(void), mem_begin(void), res_begin(void), gfx_begin(void), timer_begin(void), keyboard_begin(void), stick_begin(void);
void errors_end(void), mem_end(void), res_end(void), gfx_end(void), timer_end(void), keyboard_end(void);
int stick_read(Stick *s);               /* 0: there is none */
void stick_tick(void);
void game_begin(void), game_run(void), game_end(void);
/* at each tick */
void speaker_tick(void), adlib_fx_tick(void);
uint16_t song_play(void);               /* the ticks until it is to be called again */

/* ---- sound (snd.c) ---- */
void sound_begin(uint8_t card);         /* times 2 */
void sound_end(void);
void music_play(uint8_t song), music_stop(void), sound_test(uint8_t effect);
void music_back(void), music_to_effects(void);          /* for the cards that do one at a time */
void sound_effects_begin(void);
uint8_t sound_effects_end(void);        /* the card to go on with, by the original */
void music_text(void), music_text_off(void), music_keys(void);

/* ---- only for the files themselves and the checks of them ---- */
/* gme.c */
void pal_general(void), config_save(void), frame_draw(void), loading_screen(void), cheat_typed(void);
int config_load(void), cheat_is(uint16_t text);
void intro_run(Object *o);
void menu_mark(int which), menu_draw(void);
uint8_t menu_move(int *at), credits_screen(void), drugs_screen(void), intro_move(void), intro(void), demo_fight(void);
void menu(void);
/* bou.c */
void side_begin(Side *s, uint8_t fighter), levels_against_computer(void), levels_versus(void);
void points_count(Player *p), bonus_points_count(int player);
void round_won(void), round_drawn(void), round_double_ko(void);
int round_and_result(Match m), ask_continue(void);
void side_face(const Side *s, int second), both_faces(void), winner_speaks(void);
void countdown_draw(uint8_t n), credits_draw(void), versus_names(void);
void versus_table(int side, const Side *won, uint16_t x);
/* sco.c */
void score_line(int player), health_bar(Player *p, uint16_t x), win_mark(const Side *s, uint16_t x), ko_sign(void);
void bar_name(const Player *p, uint16_t x), bars_draw(void);
/* end.c */
uint8_t word_length(uint16_t text);
void text_block(uint16_t text, uint16_t x, uint16_t y, uint8_t wide), story_picture(uint16_t record);
void question_open(void), question_draw(void), question_read(void);
int question_right(void);
uint16_t number_short(uint32_t n, int digits, uint16_t to);
#endif
