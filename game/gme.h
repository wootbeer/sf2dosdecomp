/* gme.h - the game around the fights: rounds, menus and pictures */
#ifndef GAME_GME_H
#define GAME_GME_H
#include "objects.h"


/* how a round ends */
enum { ROUND_WON = 0, ROUND_DRAWN = 2, ROUND_QUIT = 4, ROUND_DOUBLE_KO = 6 };

/* scan codes */
enum { KEY_ESC = 0x01, KEY_X = 0x2D, KEY_CTRL = 0x1D, KEY_ALT = 0x38, KEY_F1 = 0x3B, KEY_F2 = 0x3C, KEY_F5 = 0x3F, KEY_F6 = 0x40 };
#define key_down(k) (key_state(k) & 2)
/* it was pressed since last asked */
static inline int key_hit(int k) { int hit = key_state(k) & 1; key_state(k) &= ~1; return hit; }

/* ---- routines ---- */
void ctl_none(void);
void score_lines(void);
void ai_range(void), hit_load(void), hit_all(void), fighters_begin(void), fighters_ready(void), fighters_camera(void);

void fade_out(void), fade_in(void), screen_clear(void);         /* in bou.c. They change ax only */
void game_exit(uint16_t message);
void round_play(void), frame_run(void), run_for(void), pause_for(void), wait_for(void), logo_background(void), game_quit(void);
void tournament(void), versus(void), side_begin(void), score_text(void), scores_init(void), bars_init(void);
void high_score_enter(void), high_scores_show(void), scores_save(void), config_save(void);
void select_reset(void), select_screen(void), select_face(void), versus_screen(void), ending(void), type_text(void);
void joystick_screen(void), cheat_typed(void);
void options(void), options_draw(void), scores_load(void), manual_check(void);
void card_screen(void), keys_screen(void);
void high_scores_screen(void), number_draw(void);
void round_announce(void);
void picture(uint16_t res, uint16_t palette);           /* the whole screen, out of the dark */
int line_read(int most, int first, void (*keep)(int at, uint8_t c));

/* ---- the PC (sys.c) ---- */
void errors_begin(void), mem_begin(void), res_begin(void), gfx_begin(void), timer_begin(void), keyboard_begin(void), stick_begin(void);
void errors_end(void), mem_end(void), res_end(void), gfx_end(void), timer_end(void), keyboard_end(void);
void stick_read(void), stick_tick(void);
void game_begin(void), game_run(void), game_end(void);
/* at each tick */
void speaker_tick(void);
void song_play(void), adlib_fx_tick(void);

/* ---- sound (snd.c) ---- */
void sound_begin(void);                 /* bl: the card, times 2 */
void sound_end(void);
void music_play(void), music_stop(void), sound_play(void), sound_test(void);     /* al: which */
void music_back(void), music_to_effects(void);          /* for the cards that do one at a time */
void sound_effects_begin(void), sound_effects_end(void);
void music_text(void), music_text_off(void), music_keys(void);
#endif
