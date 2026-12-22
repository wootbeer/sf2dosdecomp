/* gme.h - the game around the fights: rounds, menus and pictures */
#ifndef GAME_GME_H
#define GAME_GME_H

/* ---- variables ---- */
#define round_over V8(0x322E)           /* FFh */
#define same_fighters V8(0x3230)       /* FFh: both may choose the same fighter */
#define cheats_on V8(0x3231)            /* FFh: F1, F2, F5 and F6 set the health */
#define in_attract V8(0x3232)           /* FFh: the title, credits and demo play in turn */
#define in_demo V8(0x3233)              /* FFh: a fight of the computer against itself */
#define time_limit V8(0x3235)           /* FFh: rounds have one */
#define next_stage V8(0x3236)           /* FFh: none. Else the next stage and opponent, for testing */
#define music V8(0x323D)
#define ctl_paused V8(0x3029)
#define joysticks V8(0x16D1)            /* bits 0 and 1: there is one */

/* a contestant: 6 bytes */
#define SIDE_1 0x2A2C
#define SIDE_2 0x2A32
#define s_fighter(s) V8(s)              /* times 2 */
#define s_wins(s) V8((s) + 1)           /* rounds */
#define s_beaten(s) V8((s) + 2)         /* opponents */
#define s_level(s) V8((s) + 4)          /* against the computer, 0 to 7 */
#define s_versus_level(s) V8((s) + 5)
#define battle V8(0x2A38)               /* counts all rounds */
#define round_number V8(0x2A3A)
#define now_stage V8(0x2A3B)
#define who_plays V8(0x2A3C)            /* 1, 2 or both */
#define CONTROLS_1 0x2F0C               /* first word: which kind, 0 for the computer */
#define CONTROLS_2 0x2F15
#define fighter_name(f) V16(0x431A + (f))
#define name_length(f) V16(0x4332 + (f))
#define OPPONENTS_BEATEN 0x452B         /* a byte for each of 12, FFh: beaten */
#define face_of(f) V8(0x44C0 + ((f) >> 1))      /* a fighter's place among the faces */
#define NOBODY 0xFF

/* how a round ends */
enum { ROUND_WON = 0, ROUND_DRAWN = 2, ROUND_QUIT = 4, ROUND_DOUBLE_KO = 6 };

/* fonts, with DRAW_CLEAR (4000h) or DRAW_SOLID (8000h) */
enum { FONT_SMALL = 0, FONT_TEXT = 2, FONT_TALL = 3, FONT_LARGE = 4, FONT_LARGE_THIN = 5, CLEAR = 0x4000, SOLID = 0x8000 };

/* scan codes */
enum { KEY_ESC = 0x01, KEY_X = 0x2D, KEY_CTRL = 0x1D, KEY_ALT = 0x38, KEY_F1 = 0x3B, KEY_F2 = 0x3C, KEY_F5 = 0x3F, KEY_F6 = 0x40 };
#define key_down(k) (key_state(k) & 2)
/* it was pressed since last asked */
static inline int key_hit(int k) { int hit = key_state(k) & 1; key_state(k) &= ~1; return hit; }

/* ---- routines ---- */
void pal_fade_out_all(void), pal_fade_in_all(void), pal_grey(void), pal_keep_and_dim(void), pal_show_all(void);
void gfx_clear(void), gfx_show(void), gfx_box(void), gfx_line(void), sprite_draw(void), mem_alloc_paged(void);
void str_remove(void), str_close(void), str_draw_all(void), str_wipe_all(void), str_init(void);
void obj_restart(void), obj_close(void), obj_frame(void), obj_wipe_all(void), obj_draw_all(void);
void res_free_most(void), res_free_all(void), res_load_list(void), res_remove_list(void);
void back_load(void), back_frame(void), back_palette(void), back_close(void), extras_clear(void), extras_add(void);
void ctl_stop(void), ctl_none(void), ctl_directions(void), ctl_buttons_pressed(void), ctl_buttons_or_enter(void), ctl_assign(void), ctl_missing(void);
void key_any(void), key_char(void), key_pressed(void), log_clear_both(void);
void score_lines(void), text_copy(void), countdown_start(void), countdown_stop(void);
void ticks_start(void), frame_begin(void), frame_end(void), frame_wait(void), clock_show(void), clock_check(void);
void ai_range(void), hit_load(void), hit_all(void), fighters_begin(void), fighters_ready(void), fighters_camera(void);

void fade_out(void), fade_in(void), screen_clear(void);         /* in bou.c. They change ax only */
void game_exit(uint16_t message);
void round_play(void), frame_run(void), run_for(void), pause_for(void), wait_for(void), logo_background(void), game_quit(void);
void tournament(void), versus(void), side_begin(void), score_text(void), scores_init(void), bars_init(void);
void high_score_enter(void), high_scores_show(void), scores_save(void), config_save(void);
void select_reset(void), select_screen(void), select_face(void), versus_screen(void), ending(void), type_text(void);
void joystick_screen(void), cheat_typed(void);
void options(void), options_draw(void), scores_load(void), rand_seed(void), manual_check(void);
void card_screen(void), keys_screen(void), stick_centre(void), stick_place(void), stick_none(void);
void obj_init(void), angle(void), high_scores_screen(void), number_draw(void), ctl_defaults(void), ctl_reset_keys(void);
void obj_frame_no_keep(void), obj_forget_behind(void), pal_fade_out_part(void), round_announce(void);
void picture(uint16_t res, uint16_t palette);           /* the whole screen, out of the dark */
int line_read(int most, int first, void (*keep)(int at, uint8_t c));
void file_open(void), file_close(void), file_read(void), file_seek(void), file_size(void), file_create(void), file_write(void);

/* ---- the PC (sys.c) ---- */
void errors_begin(void), mem_begin(void), res_begin(void), gfx_begin(void), timer_begin(void), keyboard_begin(void), stick_begin(void);
void errors_end(void), mem_end(void), res_end(void), gfx_end(void), timer_end(void), keyboard_end(void);
void stick_read(void), stick_tick(void), stick_bits(void);
void game_begin(void), game_run(void), game_end(void);
/* at each tick */
void blink_tick(void), res_tick(void), clock_tick(void), countdown_tick(void), speaker_tick(void);
void ctl_read_both(void), log_add(void), song_play(void), adlib_fx_tick(void);

/* ---- sound (snd.c) ---- */
void sound_begin(void);                 /* bl: the card, times 2 */
void sound_end(void);
void music_play(void), music_stop(void), sound_play(void), sound_test(void);     /* al: which */
void music_back(void), music_to_effects(void);          /* for the cards that do one at a time */
void sound_effects_begin(void), sound_effects_end(void);
void music_text(void), music_text_off(void), music_keys(void);
#endif
