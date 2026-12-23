/* gme.c - the game from start to end: the title and what plays when nobody does, the menu, and a round frame by
 * frame */
#include "x86.h"
#include "gme.h"
#include "resume.h"
#include "cheat.h"
#include "stop.h"
#include "watch.h"

#define CONFIG_NAME 0x33B0              /* CONFIG.SF2 */
#define MENU_TEXTS 0x43DE               /* the addresses of the texts, 0 ends them */
#define TEXT_CODED_BY 0x32F4
#define TEXT_CREATIVE 0x331C
#define TEXT_COPYRIGHT 0x3340
#define TEXT_RIGHTS 0x3369
#define TEXT_TRADEMARK 0x338F
#define TEXT_PLEASE_WAIT 0x340A
#define TEXT_LOADING 0x3416
#define TEXT_CALIBRATE 0x457A           /* press F1 to */

#define QUIT_WITH 0x003E                /* far: put the machine back, show the message dx and end */
#define config_file V16(0x3088)
#define CONFIG_SIZE 0x2F
#define card_sprite(card) V16(0x3200 + (card))
#define options_card_sprite V16(0x3174)         /* what the options show */
#define demo_length V16(0x308A)         /* frames left */

void game_exit(uint16_t message)
{
    dx = message;
    call_far(lift_code_seg, QUIT_WITH, 0);
}

/* it was pressed since last asked */

/* ---- waiting ---- */

void wait_for(uint16_t halves)
{
    countdown_start(halves);
    while (countdown_done != 0xFF) idle();
    countdown_stop();
}

/* wait for a button, and if keys for any key. reset: Ctrl and R work here */
static uint8_t wait_or_press(uint16_t halves, int keys, int reset)
{
    ctl_stop();
    countdown_start(halves);
    ctl_paused = 0;
    for (;;) {
        if (countdown_done == 0xFF) return 0;
        uint8_t pressed = ctl_buttons_or_enter();
        if (!pressed) {
            if (reset) ctl_reset_keys();
            if (keys && key_any()) pressed = ANY_KEY;
        }
        if (pressed) { countdown_stop(); return pressed; }
        idle();
    }
}

uint8_t pause_for(uint16_t halves) { return wait_or_press(halves, in_attract == 0xFF, 0); }

/* ---- pictures ---- */

/* a resource that is not needed again */
static void draw_once(uint16_t res, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    gfx_draw_res(res, x, y, w, h);
    res_remove(res);
}

void picture(uint16_t res, uint16_t palette)
{
    draw_once(res, 0, 0, 320, 200);
    pal_load_once(palette, 0x70, 0x90);
    gfx_show();
    fade_in();
}

// @lift 5DC3 near junk ax bx cx dx si es flags
/* the large logo */
void logo_background(void)
{
    draw_once(LIN_SF2BLOGO, 16, 0, 288, 128);
    pal_load_once(PAL_SF2BLOGO, 0x70, 0x90);
}

/* the colours of the bars and texts */
void pal_general(void) { pal_load_once(PAL_GENERAL, 0, 0x20); }

/* who made it */
uint8_t credits_screen(void)
{
    static const struct { uint16_t x, y, text; } LINES[] = {
        { 4, 146, TEXT_CODED_BY }, { 20, 155, TEXT_CREATIVE }, { 0, 173, TEXT_COPYRIGHT },
        { 12, 182, TEXT_RIGHTS }, { 32, 191, TEXT_TRADEMARK } };
    key_clear_all();
    ctl_stop();
    screen_clear();
    logo_background();
    for (int i = 0; i < 5; i++) font_text(LINES[i].text, LINES[i].x, LINES[i].y, CLEAR | FONT_SMALL);
    gfx_show();
    fade_in();
    return wait_or_press(20, 1, 1);
}

/* the picture against drugs */
uint8_t drugs_screen(void)
{
    fade_out();
    picture(LIN_DRUGSPIC, PAL_DRUGSPIC);
    return wait_or_press(10, 1, 1);
}

/* the high scores, over a stage in the dark */
uint8_t high_scores_screen(void)
{
    fade_out();
    back_load(RYU);
    extras_clear();
    back_frame(320, -32);
    back_palette();
    back_close();
    high_scores_show();
    pal_keep_and_dim(0x70, 0x90, 50);
    gfx_show();
    music_stop();
    res_free_all();
    fade_in();
    return pause_for(10);
}

/* ---- the first screen: two fighters fall in, then the title comes down ---- */
#define title_y (*(int16_t *)&V8(0x37B2))       /* -200 to 0 */
#define title_speed V16(0x37B4)
#define intro_left V16(0x37B6)          /* the two objects */
#define intro_right V16(0x37B8)
#define intro_landed V8(0x3858)         /* FFh: one is at the end of its movement */
#define INTRO_FILES 0x3840
#define INTRO_RUN 0x73B4                /* their routine, intro_run */
/* how they move: pairs of bytes, added to where they stand */
#define LEFT_PATH 0x37BA
#define RIGHT_PATH 0x37DE
#define LEFT_PATH_2 0x3802

/* what one keeps. off_x and off_y are where it stands */
typedef struct __attribute__((packed, may_alias)) {
    uint16_t path, at;
    uint8_t wait;                       /* frames to the next step. 0: it stays */
    uint8_t every;                      /* how many each has. 1: always 1, else fewer on a slow computer */
} Intro;

void intro_run(Object *o)
{
    Intro *my = (Intro *)o->own;
    const int8_t *step = (int8_t *)&V8(my->path + my->at);
    o->x = o->off_x + step[0];
    o->y = 200 + title_y + o->off_y + step[1];
    if (my->wait && !--my->wait) {
        my->wait = my->every;
        if (my->every != 1) {
            const int16_t left = 7 - frame_time;
            my->wait = left <= 0 ? 1 : left;
        }
        if (step[2] || step[3]) my->at += 2;
        else intro_landed = 0xFF;
    }
    o->flags |= OBJ_SHOWN;
}

static uint8_t any_press(void)
{
    const uint8_t pressed = ctl_buttons_or_enter();
    if (pressed) return pressed;
    ctl_reset_keys();
    return key_any() ? ANY_KEY : 0;
}

/* let them move until one has landed */
uint8_t intro_move(void)
{
    do {
        frame_begin();
        obj_wipe_all();
        obj_frame();
        gfx_wait_retrace();
        gfx_show();
        frame_end();
        const uint8_t pressed = any_press();
        if (pressed) return pressed;
        idle();
    } while (intro_landed != 0xFF);
    return 0;
}

static void intro_object(uint16_t at, uint16_t sprite, int x, int y, uint8_t frames, uint16_t path)
{
    Object *o = object(at);
    o->sprite = sprite;
    o->off_x = x; o->off_y = y;
    *(Intro *)o->own = (Intro){ .path = path, .wait = frames, .every = frames };
}

/* the title comes down, faster on a slow computer */
static uint8_t intro_title(void)
{
    title_speed = 1;
    for (;;) {
        frame_begin();
        gfx_draw_res(LIN_INTROTOP, 0, title_y, 320, 200);
        gfx_draw_res(LIN_INTROBOT, 0, title_y + 200, 320, 200);
        sprite_draw(SPR_SF2SLOGO, 92, title_y + 46, 0x5050, 0);
        obj_frame_no_keep();
        gfx_wait_retrace();
        gfx_mark_all();
        gfx_show();
        frame_end();
        ctl_reset_keys();
        if (key_any()) return ANY_KEY;
        const uint8_t pressed = ctl_buttons_or_enter();
        if (pressed) return pressed;
        if (!title_y) break;
        if (frame_time > title_speed) title_speed = frame_time;
        title_y += title_speed;
        if (title_y > 0) title_y = 0;
        idle();
    }
    pal_fade_out_part(0x70, 0x90, 25);
    return pause_for(10);
}

uint8_t intro(void)
{
    key_clear_all();
    ctl_stop();
    ctl_paused = 0;
    fade_out();
    res_load_list(INTRO_FILES);
    obj_restart();
    pal_load(PAL_INTROBOT, 0x70, 0x90);
    pal_load(PAL_SF2SLOGO, 0x50, 0x10);
    pal_load(PAL_INTROPL1, 0x30, 0x10);
    pal_load(PAL_INTROPR1, 0x40, 0x10);
    gfx_draw_res(LIN_INTROBOT, 0, 0, 320, 200);
    title_y = -200;
    Object *left = obj_add(INTRO_RUN);
    intro_left = address_of(left);
    left->colours = 0x3030;
    intro_object(intro_left, SPR_INTROPL1, -5, 120, 4, LEFT_PATH);
    Object *right = obj_add(INTRO_RUN);
    intro_right = address_of(right);
    right->colours = 0x4040;
    intro_object(intro_right, SPR_INTROPR1, 207, 112, 4, RIGHT_PATH);
    obj_frame();
    gfx_show();
    fade_in();
    intro_landed = 0;
    uint8_t pressed = intro_move();
    if (!pressed) {
        intro_object(intro_left, SPR_INTROPL2, 0, 55, 1, LEFT_PATH_2);
        right->sprite = SPR_INTROPR2;
        right->off_x = 98; right->off_y = 104;
        ((Intro *)right->own)->wait = 0;
        intro_landed = 0;
        pressed = intro_move();
    }
    if (!pressed) {
        obj_forget_behind();
        pressed = intro_title();
    }
    res_remove_list(INTRO_FILES);
    obj_close();
    fade_out();
    return pressed;
}

/* ---- cheats, typed while paused with Ctrl held ---- */
#define CHEAT_SAME_FIGHTERS 0x32D3      /* 3months */
#define CHEAT_HEALTH 0x32DB             /* jenniemarie */
#define TYPED 0x32E7                    /* what was typed. FFh is after its room */
#define typed_at V16(0x308C)
#define colour_0_red V8(0xF46)

/* the screen turns red for a moment */
static void flash(void)
{
    const uint8_t red = colour_0_red;
    colour_0_red = 0x3F;
    pal_show(0, 1);
    for (int i = 0; i < 10; i++) gfx_wait_retrace();
    colour_0_red = red;
    pal_show(0, 1);
}

int cheat_is(uint16_t text)
{
    for (int i = 0; V8(text + i) == V8(TYPED + i); i++) {
        if (V8(text + i)) continue;
        flash();
        return 1;
    }
    return 0;
}

/* the first lets both choose the same fighter, the second makes F1, F2, F5 and F6 set the health */
void cheat_typed(void)
{
    if (!key_down(KEY_CTRL)) return;
    const uint8_t c = key_char();
    if (!c) return;
    V8(TYPED + typed_at) = c;
    V8(TYPED + typed_at + 1) = 0;
    if (cheat_is(CHEAT_SAME_FIGHTERS)) same_fighters = 0xFF;
    if (cheat_is(CHEAT_HEALTH)) cheats_on = 0xFF;
    typed_at++;
    if (V8(TYPED + typed_at + 1) == 0xFF) typed_at = 0;
}

/* ---- CONFIG.SF2: the controls and the sound card ---- */

void config_save(void)
{
    const int file = file_create(CONFIG_NAME);
    if (file < 0) return;
    config_file = file;
    file_write(file, game_dseg, CONFIG, CONFIG_SIZE);
    file_close(file);
}

/* 1: there was one, of the right size */
int config_load(void)
{
    const int file = file_open(CONFIG_NAME);
    if (file < 0) return 0;
    config_file = file;
    const int good = file_size(file) == CONFIG_SIZE;
    if (good) file_read(file, game_dseg, CONFIG, CONFIG_SIZE);
    file_close(file);
    if (good) options_card_sprite = card_sprite(sound_card);
    return good;
}

/* the end: save, and back to DOS */
void game_quit(void)
{
    scores_save();
    config_save();
    game_exit(0x938);                   /* Thank you for playing */
}

/* ---- a round ---- */

// @lift 52D2 near junk ax bx cx dx si di bp es flags
/* a frame of the fight, not shown yet */
void frame_draw(void)
{
    uint16_t x, y;
    frame_begin();
    ai_range();
    fighters_camera(&x, &y);
    score_lines();
    back_frame(x, y);
    hit_all();
    clock_check();
    music_keys();
}

// @lift 52EE near nocheck
void frame_run(void)
{
    frame_draw();
    gfx_wait_retrace();
    gfx_show();
    frame_wait();
    frame_end();
}

void run_for(uint16_t halves)
{
    countdown_start(halves);
    do frame_run(); while (countdown_done != 0xFF);
    countdown_stop();
}

/* PLEASE WAIT, before the first round of a bout */
void loading_screen(void)
{
    if (round_number != 1 || in_demo == 0xFF) return;
    fade_out();
    screen_clear();
    pal_load_once(PAL_DISKLOGO, 0x70, 0x10);
    sprite_draw(SPR_DISKLOGO, 99, 29, 0x7070, 0);
    res_remove(SPR_DISKLOGO);
    font_text(TEXT_PLEASE_WAIT, 94, 168, CLEAR | FONT_TEXT);
    font_text(TEXT_LOADING, 58, 184, CLEAR | FONT_TEXT);
    gfx_show();
    fade_in();
}

static void pause_switch(void)
{
    is_paused = is_paused ? 0 : 0xFF;
    ctl_stop();
    key_clear_all();
    if (is_paused) {
        ctl_paused = 0;
        typed_at = 0;
        play_sound(SOUND_PAUSE);
        if (does_both != 0xFF) music_text();
    } else if (does_both != 0xFF) music_text_off();
}

static void round_load(Match m)
{
    ctl_assign(m.players);
    loading_screen();
    res_load_list(SOUND_FILES);
    extras_clear();
    obj_restart();
    hit_load();
    str_init();
    back_load(m.arena);
    fighters_begin(m.fighter_1, m.fighter_2);
    ai_range();
    bars_init();
    scores_init();
    clock_show();
    fade_out();
    const uint8_t song = (rand_next() & 1) + 3;
    if (song != music_now) { music_now = song; music_play(song); }
    if (sound_now) WATCH(WATCH_SONG, song, m.arena);
    back_palette();
    key_clear_all();
    log_clear_both();
    ctl_stop();
    back_frame(stage < CARS ? 160 : 0, -32);
    gfx_show();
    fade_in();
    round_announce();
    ticks_start();
    clock_go();
}

/* an extra: into a saved fight (resume.h). No key is down. The sound cards are not saved, so the music begins again,
 * unless resume.same_song */
Resume resume;
static void fight_go_on(void)
{
    resume.now = 0;
    key_clear_all();
    ctl_stop();
    if (!resume.same_song) music_play(music_now);
    if (sound_now) WATCH(WATCH_SONG, music_now, stage);
}

/* a frame of the demo is over. 1: go on. If not, in_demo is what was pressed */
static int demo_goes_on(void)
{
    uint8_t pressed = ctl_buttons_or_enter();
    if (!pressed && player_1->health && player_2->health && demo_length != 1) {
        if (demo_length) {
            demo_length--;
            if (round_over != 0xFF && clock_out != 0xFF) return 1;
        }
        pressed = player_2->health;     /* the original's mistake: the time was up, but this counts as a press */
    }
    in_demo = pressed;
    return 0;
}

static void health_keys(void)
{
    if (key_pressed(KEY_F1)) player_1->health = 100;
    if (key_pressed(KEY_F2)) player_2->health = 100;
    if (key_pressed(KEY_F5)) player_1->health = 1;
    if (key_pressed(KEY_F6)) player_2->health = 1;
}

int round_play(Match m, int *out_of_time)
{
    *out_of_time = 0;
    if (resume.now) fight_go_on();
    else {
        round_over = 0;
        is_paused = 0;
        if (next_stage != 0xFF) {
            m.arena = next_stage;
            m.fighter_2 = next_stage >= CARS ? m.fighter_2 | NOT_THERE : next_stage;
        }
        round_load(m);
    }
    for (;;) {
        if (resume.frame && in_demo != 0xFF && stage < CARS) resume.frame();
        all_still = stop_left != 0;
        if (all_still && is_paused != 0xFF) stop_left--;
        frame_run();
        all_still = 0;
        ctl_paused = 0;
        if (is_paused == 0xFF) {
            cheat_typed();
            if (!key_down(KEY_CTRL) && key_down(KEY_ALT) && key_pressed(KEY_X)) { game_quit(); return ROUND_QUIT; }
        }
        if (in_demo == 0xFF) {
            if (demo_goes_on()) continue;
            return ROUND_QUIT;
        }
        if (key_pressed(KEY_ESC)) return ROUND_QUIT;
        if (!key_down(KEY_CTRL) && key_pressed(pause_key) && stage < CARS) pause_switch();
        if (cheats_on == 0xFF || cheats.health_keys) health_keys();
        if (round_over == 0xFF) break;
        if (time_limit == 0xFF && clock_out == 0xFF) { *out_of_time = 1; break; }
    }
    clock_stop();
    round_over = 0xFF;
    is_paused = 0;
    player_1->flags2 |= P2_WATCHES;
    player_2->flags2 |= P2_WATCHES;
    if (player_1->health != player_2->health) return ROUND_WON;
    return player_1->health ? ROUND_DRAWN : ROUND_DOUBLE_KO;
}

/* two of the eight fight for a while */
uint8_t demo_fight(void)
{
    const uint8_t limit = time_limit;
    music_back();
    round_number = 1;
    battle = 1;
    in_demo = 0xFF;
    demo_length = 200;
    side_1->wins = side_2->wins = 0;
    time_limit = 0xFF;
    uint16_t two;
    do two = rand_next() & 0x0E0E; while (two >> 8 == (two & 0xFF));
    int out_of_time;
    round_play((Match){ .fighter_1 = two >> 8, .fighter_2 = two, .arena = two, .players = 0 }, &out_of_time);
    time_limit = limit;
    obj_close();
    str_close();
    music_stop();
    res_free_all();
    const uint8_t pressed = in_demo;
    in_demo = 0;
    return pressed;
}

/* ---- the menu ---- */
#define menu_last V8(0x4522)            /* the directions before */
enum { MENU_PLAY, MENU_VERSUS, MENU_OPTIONS, MENU_QUIT, MENU_ITEMS };
#define item_y(i) (132 + (i) * 12)

void menu_mark(int which)
{
    sprite_draw(SPR_SELETCUR, 96, item_y(which), 0, 0);
    res_remove(SPR_SELETCUR);
}

void menu_draw(void)
{
    fade_out();
    screen_clear();
    logo_background();
    for (int i = 0; V16(MENU_TEXTS + i * 2); i++) font_text(V16(MENU_TEXTS + i * 2), 116, item_y(i) + 4, SOLID | FONT_SMALL);
    menu_mark(0);
    if (joysticks) font_text(TEXT_CALIBRATE, 40, 192, CLEAR | FONT_SMALL);
    gfx_show();
    fade_in();
    ctl_directions();
    menu_last = 0;
}

/* move the mark, and say which buttons were pressed. ESCAPE after centring the joysticks too */
uint8_t menu_move(int *at)
{
    const uint8_t now = ctl_directions();
    if (now && now != menu_last) {
        const int up = now & (CTL_UP | CTL_LEFT);
        gfx_box(96, item_y(*at), 16, 16, 0);
        *at = (*at + (up ? MENU_ITEMS - 1 : 1)) % MENU_ITEMS;
        menu_mark(*at);
        gfx_show();
    }
    menu_last = now;
    if (joysticks && key_pressed(KEY_F1)) {
        joystick_screen();
        return ESCAPE;
    }
    return ctl_buttons_or_enter();
}

static void play_against_computer(uint8_t who)
{
    Match m = { .fighter_1 = NOBODY, .fighter_2 = NOBODY, .players = who };
    if (!resume.now) {
        for_two = 0;
        player_1->score = player_2->score = 0;
        manual_check();
        if (!select_screen(&m)) return;
        music_now = 0xFF;
        versus_screen(&m);
    }
    tournament(m);
    str_close();
    music_stop();
    res_free_most();
    ctl_stop();
    ctl_paused = 0;
}

/* for a minute at most */
void menu(void)
{
    for (;;) {
        ctl_stop();
        obj_restart();
        menu_draw();
        key_clear_all();
        ctl_paused = 0;
        countdown_start(120);
        int item = 0;
        uint8_t pressed = 0;
        for (;;) {
            if (countdown_done == 0xFF) return;
            pressed = menu_move(&item);
            if (pressed) break;
            idle();
        }
        if (pressed & ESCAPE) return;
        obj_close();
        countdown_stop();
        switch (item) {
        case MENU_PLAY: play_against_computer(pressed); return;
        case MENU_VERSUS: versus(); return;
        case MENU_OPTIONS: options(); break;            /* and the menu again */
        default: game_quit(); return;
        }
    }
}

/* ---- all of it ---- */

/* the title, credits, drugs, demo and high scores, until something is pressed */
static void attract(void)
{
    do {
        music_back();
        music_play(SAME_FIGHTERS ? 5 : 0);
        in_attract = 0xFF;
        intro();                        /* a press only skips it */
    } while (!credits_screen() && !drugs_screen() && !demo_fight() && !high_scores_screen());
    in_attract = 0;
}

// @lift 4FB9 near nocheck
void game_run(void)
{
    if (resume.now) { if (for_two == 0xFF) versus(); else play_against_computer(0); }    /* then the title */
    for (;;) {
        attract();
        menu();
    }
}

// @lift 4F4F near nocheck
/* set everything up */
void game_begin(void)
{
    ax = 0x1900; dos_int(0x21);         /* the current drive */
    if (al < 2) game_exit(0x8BC);       /* will not run from floppy disk */
    mem_begin();
    res_begin();
    errors_begin();
    keyboard_begin();
    timer_begin();
    stick_begin();
    gfx_begin();
    select_reset();
    rand_seed();
    ctl_defaults(config_load());
    obj_init();
    sound_begin(sound_card);
    pal_general();
    scores_load();
}

// @lift 4F93 near nocheck
void game_end(void)
{
    sound_end();
    obj_close();
    res_end();
    gfx_end();
    stick_none();
    timer_end();
    keyboard_end();
    errors_end();
    mem_end();
}
