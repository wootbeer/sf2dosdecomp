/* gme.c - the game from start to end: the title and what plays when nobody does, the menu, and a
 * round frame by frame */
#include "x86.h"
#include "fight.h"
#include "gme.h"
#include "resume.h"

#define quit_code 0x003E                /* far: put the machine back, show the message dx and end */
#define config_file V16(0x3088)
#define CONFIG 0x2F08                   /* saved: the controls and the sound card */
#define CONFIG_SIZE 0x2F
#define sound_card V8(0x2F36)           /* times 2 */
#define demo_length V16(0x308A)         /* frames left */
#define typed_at V16(0x308C)
#define TYPED 0x32E7                    /* what was typed while paused */
#define TYPED_KEY 0x40                  /* al: a key, and not a button */
#define opl_plays V8(0x5042)            /* FFh: music and effects at once (Sound Blaster) */

/* end with the message at `message` in the errors segment */
void game_exit(uint16_t message)
{
    dx = message;
    call_far(lift_code_seg, quit_code, 0);
}

/* ---- waiting ---- */

// @lift 5DB5 near nocheck
/* wait ax halves of a second */
void wait_for(void)
{
    countdown_start();
    while (V8(0x169E) != 0xFF) idle();
    countdown_stop();
}

/* wait ax halves of a second, or for a button, or if keys for any key. al: which */
static void wait_or_press(int keys, int reset)
{
    ctl_stop();
    countdown_start();
    ctl_paused = 0;
    for (;;) {
        al = 0;
        if (V8(0x169E) == 0xFF) break;
        ctl_none();
        ctl_buttons_or_enter();
        if (!al) {
            if (reset) ctl_reset_keys();
            if (keys) {
                key_any();
                if (!get_zf()) al = TYPED_KEY;
            }
        }
        if (al) { countdown_stop(); break; }
        idle();
    }
    flags_al();
}

// @lift 5D83 near nocheck
/* wait ax halves of a second or for a button, or in the attract mode for any key */
void pause_for(void) { wait_or_press(in_attract == 0xFF, 0); }

/* ---- pictures ---- */

void picture(uint16_t res, uint16_t palette)
{
    ax = 320; bx = 200; cx = 0; dx = 0; si = res;
    gfx_draw_res();
    res_remove();
    si = palette; bx = 0x70; cx = 0x90;
    pal_load();
    res_remove();
    gfx_show();
    fade_in();
}

// @lift 5DC3 near junk ax bx cx dx si flags
/* the large logo */
void logo_background(void)
{
    cx = 16; dx = 0; ax = 288; bx = 128; si = 0xF33B;
    gfx_draw_res();
    res_remove();
    si = 0xF2B0; bx = 0x70; cx = 0x90;
    pal_load();
    res_remove();
}

// @lift 59E9 near junk flags
/* the colours of the bars and texts */
void pal_general(void)
{
    uint16_t b = bx, c = cx, s = si;
    si = 0xF2B8; bx = 0; cx = 0x20;
    pal_load();
    res_remove();
    si = s; cx = c; bx = b;
}

// @lift 5CFC near nocheck
/* who made it. al: what was pressed */
void credits_screen(void)
{
    static const uint16_t line[5][3] = {
        { 4, 146, 0x32F4 }, { 20, 155, 0x331C }, { 0, 173, 0x3340 }, { 12, 182, 0x3369 }, { 32, 191, 0x338F } };
    key_clear_all();
    ctl_stop();
    screen_clear();
    logo_background();
    for (int i = 0; i < 5; i++) {
        bp = CLEAR | FONT_SMALL; cx = line[i][0]; dx = line[i][1]; si = line[i][2];
        font_text();
    }
    gfx_show();
    fade_in();
    ax = 20;
    wait_or_press(1, 1);
}

// @lift 5DE8 near nocheck
/* the picture against drugs */
void drugs_screen(void)
{
    fade_out();
    picture(0xF352, 0xF2C7);
    ax = 10;
    wait_or_press(1, 1);
}

// @lift 5E4A near nocheck
/* the high scores, over a stage in the dark */
void high_scores_screen(void)
{
    fade_out();
    ax = 6; back_load();
    extras_clear();
    ax = 320; bx = -32; back_frame();
    back_palette();
    back_close();
    high_scores_show();
    bx = 0x70; cx = 0x90; dx = 50; pal_keep_and_dim();
    gfx_show();
    music_stop();
    res_free_all();
    fade_in();
    ax = 10;
    pause_for();
}

/* ---- the first screen: two fighters fall in, then the title comes down ---- */
#define title_y V16(0x37B2)             /* -200 to 0 */
#define title_speed V16(0x37B4)
#define intro_1 V16(0x37B6)             /* the two objects */
#define intro_2 V16(0x37B8)
#define intro_landed V8(0x3858)         /* FFh: one is at the end of its movement */
/* one of them */
#define i_x obj16(8)
#define i_y obj16(0xA)
#define i_moves obj16(0x20)             /* pairs of bytes */
#define i_at obj16(0x22)
#define i_wait obj8(0x24)               /* frames to the next. 0: it stays */
#define i_every obj8(0x25)

// @lift 73B4 near junk ax bx cx dx di flags
void intro_run(void)
{
    bx = i_at;
    di = i_moves;
    V16(si) = i_x + (int8_t)V8(bx + di);
    V16(si + 2) = 200 + title_y + i_y + (int8_t)V8(bx + di + 1);
    if (i_wait && !--i_wait) {
        uint8_t wait = i_every;
        if (wait != 1) {
            int16_t left = 7 - V16(0x1694);     /* fewer on a slow computer */
            wait = left <= 0 ? 1 : left;
        }
        i_wait = wait;
        bx += 2;
        if (!V8(bx + di) && !V8(bx + di + 1)) { intro_landed = 0xFF; bx -= 2; }
        i_at = bx;
    }
    obj16(OBJ_FLAGS) |= OBJ_SHOWN;
}

// @lift 737E near nocheck
/* let them move until one has landed. al: what was pressed */
void intro_move(void)
{
    const uint16_t c = cx;
    do {
        frame_begin();
        obj_wipe_all();
        obj_frame();
        gfx_wait_retrace();
        gfx_show();
        frame_end();
        ctl_none();
        ctl_buttons_or_enter();
        if (al) break;
        ctl_reset_keys();
        key_any();
        if (!get_zf()) { al = TYPED_KEY; break; }
        al = 0;
        idle();
    } while (intro_landed != 0xFF);
    cx = c;
    flags_al();
}

static void intro_object(uint16_t at, uint16_t sprite, int x, int y, uint8_t wait, uint8_t every, uint16_t moves)
{
    si = at;
    V16(si + 4) = sprite;
    i_x = x; i_y = y;
    i_wait = wait; i_every = every;
    i_at = 0;
    i_moves = moves;
}

/* the title comes down, faster on a slow computer. al: what was pressed */
static void intro_title(void)
{
    title_speed = 1;
    for (;;) {
        frame_begin();
        ax = 320; bx = 200; cx = 0; dx = title_y; si = 0xF33F; gfx_draw_res();
        dx = title_y + 200; si = 0xF340; gfx_draw_res();
        ax = 0; bp = 0x5050; cx = 92; dx = title_y + 46; si = 0xF2D8; sprite_draw();
        obj_frame_no_keep();
        gfx_wait_retrace();
        gfx_mark_all();
        gfx_show();
        frame_end();
        ctl_reset_keys();
        key_any();
        if (!get_zf()) { al = TYPED_KEY; return; }
        ctl_none();
        ctl_buttons_or_enter();
        if (al) return;
        if (!title_y) break;
        if (V16(0x1694) > title_speed) title_speed = V16(0x1694);
        title_y += title_speed;
        if ((int16_t)title_y > 0) title_y = 0;
        idle();
    }
    ax = 25; bx = 0x70; cx = 0x90; pal_fade_out_part();
    ax = 10;
    pause_for();
}

// @lift 719F near nocheck
/* al: what was pressed */
void intro(void)
{
    static const uint16_t palette[4][3] = { { 0xF2B5, 0x70, 0x90 }, { 0xF2AF, 0x50, 0x10 }, { 0xF2B4, 0x30, 0x10 }, { 0xF2B3, 0x40, 0x10 } };
    key_clear_all();
    ctl_stop();
    ctl_paused = 0;
    fade_out();
    di = 0x3840; res_load_list();
    obj_restart();
    for (int i = 0; i < 4; i++) { si = palette[i][0]; bx = palette[i][1]; cx = palette[i][2]; pal_load(); }
    ax = 320; bx = 200; cx = 0; dx = 0; si = 0xF340; gfx_draw_res();
    title_y = -200;
    di = 0x73B4; obj_add();
    intro_1 = si;
    obj16(OBJ_COLOURS) = 0x3030;
    intro_object(si, 0xF2F1, -5, 120, 4, 4, 0x37BA);
    di = 0x73B4; obj_add();
    intro_2 = si;
    obj16(OBJ_COLOURS) = 0x4040;
    intro_object(si, 0xF2EF, 207, 112, 4, 4, 0x37DE);
    obj_frame();
    gfx_show();
    fade_in();
    intro_landed = 0;
    intro_move();
    if (!al) {
        intro_object(intro_1, 0xF2F0, 0, 55, 1, 1, 0x3802);
        si = intro_2;
        V16(si + 4) = 0xF2EE;
        i_x = 98; i_y = 104; i_wait = 0;
        intro_landed = 0;
        intro_move();
    }
    if (!al) { obj_forget_behind(); intro_title(); }
    const uint16_t pressed = ax;
    di = 0x3840; res_remove_list();
    obj_close();
    fade_out();
    ax = pressed;
    flags_al();
}

/* ---- a round ---- */

/* the colour part at `part` of colour 0 goes on for a moment */
static void flash(uint16_t part)
{
    const uint8_t was = V8(part);
    V8(part) = 0x3F;
    bx = 0; cx = 1; pal_show();
    for (int i = 0; i < 10; i++) gfx_wait_retrace();
    V8(part) = was;
    bx = 0; cx = 1; pal_show();
}

// @lift 5ED1 near junk ax cx si di zf
/* carry: the word at si was typed */
void cheat_is(void)
{
    const uint16_t b = bx;
    for (di = TYPED; V8(si) == V8(di); si++, di++) {
        if (V8(si)) continue;
        flash(0xF46);
        bx = b;
        set_cf(1);
        return;
    }
    set_cf(0);
}

// @lift 5E8D near junk ax bx cx si di flags
/* while paused, with Ctrl held: "3months" lets both choose the same fighter, "jenniemarie" makes F1,
 * F2, F5 and F6 set the health */
void cheat_typed(void)
{
    if (!key_down(KEY_CTRL)) return;
    key_char();
    if (!al) return;
    bx = typed_at;
    V8(TYPED + bx) = al;
    V8(TYPED + 1 + bx) = 0;
    si = 0x32D3; cheat_is(); if (get_cf()) same_fighters = 0xFF;
    si = 0x32DB; cheat_is(); if (get_cf()) cheats_on = 0xFF;
    bx++;
    if (V8(TYPED + 1 + bx) == 0xFF) bx = 0;     /* the end of the room for it */
    typed_at = bx;
}

// @lift 5F50 near junk ax bx cx dx flags
void config_save(void)
{
    dx = 0x33B0;
    file_create();
    if (get_cf()) return;
    config_file = ax;
    bx = ax; cx = CONFIG_SIZE; dx = ds; ax = CONFIG;
    file_write();
    bx = config_file;
    file_close();
}

// @lift 5F09 near junk ax bx cx dx zf
/* carry: there was one, of the right size */
void config_load(void)
{
    dx = 0x33B0;
    file_open();
    if (get_cf()) { set_cf(0); return; }
    config_file = ax;
    bx = ax;
    file_size();
    const int good = !dx && ax == CONFIG_SIZE;
    if (good) {
        bx = config_file; cx = CONFIG_SIZE; dx = ds; ax = CONFIG;
        file_read();
    }
    bx = config_file;
    file_close();
    if (good) V16(0x3174) = V16(0x3200 + sound_card);   /* its picture in the options */
    set_cf(good);
}

// @lift 5076 near nocheck
/* the end: save, and back to DOS */
void game_quit(void)
{
    scores_save();
    config_save();
    game_exit(0x938);
}

// @lift 52D2 near junk ax bx cx dx si di bp es flags
/* a frame of the fight, not shown yet */
void frame_draw(void)
{
    frame_begin();
    ai_range();
    fighters_camera();                  /* ax, bx */
    score_lines();
    back_frame();
    hit_all();
    ctl_none();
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

// @lift 52B3 near nocheck
/* let the fight go on for ax halves of a second */
void run_for(void)
{
    Cpu keep = cpu;
    countdown_start();
    do frame_run(); while (V8(0x169E) != 0xFF);
    countdown_stop();
    keep.r[AX] = ax;
    cpu = keep;
}

// @lift 5357 near junk flags
/* PLEASE WAIT, before the first round of a bout */
void loading_screen(void)
{
    if (round_number != 1 || in_demo == 0xFF) return;
    Cpu keep = cpu;
    fade_out();
    screen_clear();
    si = 0xF2C8; bx = 0x70; cx = 0x10; pal_load();
    res_remove();
    ax = 0; cx = 99; dx = 29; bp = 0x7070; si = 0xF331; sprite_draw();
    res_remove();
    bp = CLEAR | FONT_TEXT; cx = 94; dx = 168; si = 0x340A; font_text();
    cx = 58; dx += 16; si = 0x3416; font_text();
    gfx_show();
    fade_in();
    cpu = keep;
}

static void pause_switch(void)
{
    is_paused = is_paused ? 0 : 0xFF;
    if (is_paused) {
        ctl_stop();
        key_clear_all();
        ctl_paused = 0;
        typed_at = 0;
        play_sound(0x12);
        if (opl_plays != 0xFF) music_text();
    } else {
        key_clear_all();
        ctl_stop();
        if (opl_plays != 0xFF) music_text_off();
    }
}

static void round_load(void)
{
    const uint16_t both = cx, on = dl;
    ctl_assign();
    loading_screen();
    di = 0x4F54; res_load_list();       /* the sound effects */
    extras_clear();
    obj_restart();
    hit_load();
    str_init();
    ax = on;
    back_load();
    al = both >> 8; ah = (uint8_t)both;
    fighters_begin();
    ai_range();
    bars_init();
    scores_init();
    clock_show();
    fade_out();
    rand_next();
    al = (ax & 1) + 3;
    if (al != music) { music = al; music_play(); }
    back_palette();
    key_clear_all();
    log_clear_both();
    ctl_stop();
    ax = stage < CARS ? 160 : 0; bx = -32;
    back_frame();
    gfx_show();
    fade_in();
    round_announce();
    ticks_start();
    clock_go();
}

/* an extra: into a saved fight (resume.h). No key is down, and the music begins again: the sound cards are not saved */
Resume resume;
static void fight_go_on(void)
{
    resume.now = 0;
    key_clear_all();
    ctl_stop();
    al = music;
    music_play();
}

// @lift 5083 near nocheck
/* a round on stage dl, of the fighters ch and cl (80h: not there), played by al (1, 2 or both). bx:
 * how it ended (ROUND_...). Carry: the time was up */
void round_play(void)
{
    if (resume.now) fight_go_on();
    else {
        round_over = 0;
        is_paused = 0;
        if (next_stage != 0xFF) {
            dl = next_stage;
            cl = dl >= CARS ? cl | 0x80 : dl;
        }
        round_load();
    }
    int out_of_time = 0;
    for (;;) {
        if (resume.frame && in_demo != 0xFF && stage < CARS) resume.frame();
        frame_run();
        ctl_paused = 0;
        if (is_paused == 0xFF) {
            cheat_typed();
            if (!key_down(KEY_CTRL) && key_down(KEY_ALT) && key_hit(KEY_X)) { game_quit(); return; }
        }
        if (in_demo == 0xFF) {
            ctl_buttons_or_enter();
            if (!al) {
                al = p_health(PLAYER_1);
                if (al) al = p_health(PLAYER_2);
                if (al && demo_length) {
                    if (demo_length == 1) al = 0;
                    else {
                        demo_length--;
                        if (round_over != 0xFF && V8(0x37AC) != 0xFF) continue;
                    }
                }
            }
            in_demo = al;               /* what was pressed */
            return;
        }
        if (key_hit(KEY_ESC)) { bx = ROUND_QUIT; set_cf(0); return; }
        if (!key_down(KEY_CTRL)) {
            al = V8(0x3237);
            key_pressed();
            if (!get_zf() && stage < CARS) pause_switch();
        }
        if (cheats_on == 0xFF) {
            if (key_hit(KEY_F1)) p_health(PLAYER_1) = 100;
            if (key_hit(KEY_F2)) p_health(PLAYER_2) = 100;
            if (key_hit(KEY_F5)) p_health(PLAYER_1) = 1;
            if (key_hit(KEY_F6)) p_health(PLAYER_2) = 1;
        }
        if (round_over == 0xFF) break;
        if (time_limit == 0xFF && V8(0x37AC) == 0xFF) { out_of_time = 1; break; }
    }
    clock_stop();
    round_over = 0xFF;
    is_paused = 0;
    p_flags2(PLAYER_1) |= P2_WATCHES;
    p_flags2(PLAYER_2) |= P2_WATCHES;
    const uint8_t h = p_health(PLAYER_1);
    bx = h != p_health(PLAYER_2) ? ROUND_WON : h ? ROUND_DRAWN : ROUND_DOUBLE_KO;
    set_cf(out_of_time);
}

// @lift 52FE near nocheck
/* two of the eight fight for a while. al: what was pressed */
void demo_fight(void)
{
    const uint8_t limit = time_limit;
    music_back();
    round_number = 1;
    battle = 1;
    in_demo = 0xFF;
    demo_length = 200;
    s_wins(SIDE_1) = 0;
    s_wins(SIDE_2) = 0;
    time_limit = 0xFF;
    do { rand_next(); ax &= 0x0E0E; } while (al == ah);
    cx = ax;
    dl = cl;
    al = 0;
    round_play();
    time_limit = limit;
    obj_close();
    str_close();
    music_stop();
    res_free_all();
    al = in_demo;
    in_demo = 0;
    flags_al();
}

/* ---- the menu ---- */
#define menu_last V8(0x4522)            /* the directions before */
#define MENU_ITEMS 4

// @lift 93BB near junk ax bx cx dx si bp flags
/* the mark at item dx (times 2) */
void menu_mark(void)
{
    cx = 96; dx = dx * 6 + 132;
    ax = 0; bp = 0; si = 0xF2D9;
    sprite_draw();
    res_remove();
}

// @lift 92E4 near junk ax bx cx dx si di bp es flags
void menu_draw(void)
{
    fade_out();
    screen_clear();
    logo_background();
    dx = 136;
    for (uint16_t line = 0x43DE; V16(line); line += 2, dx += 12) {
        bp = SOLID | FONT_SMALL; cx = 116; si = V16(line);
        font_text();
    }
    dx = 0;
    menu_mark();
    if (joysticks) { bp = CLEAR | FONT_SMALL; cx = 40; dx = 192; si = 0x457A; font_text(); }
    gfx_show();
    fade_in();
    ctl_directions();
    menu_last = 0;
}

// @lift 933B near junk ah cx dx si di bp es
/* move the mark from bx (times 2). al: the buttons pressed, 80h for Esc or after centring joysticks */
void menu_move(void)
{
    uint16_t at = bx;
    ctl_none();
    ctl_directions();
    if (al && al != menu_last) {
        const uint8_t now = al;
        const uint16_t from = at;
        if (now & 5) at = at ? at - 2 : MENU_ITEMS * 2 - 2;
        else at = at + 2 < MENU_ITEMS * 2 ? at + 2 : 0;
        ax = 96; bx = from * 6 + 132; bp = 0; cx = 16; dx = 16;
        gfx_box();
        dx = at;
        menu_mark();
        gfx_show();
        al = now;
    }
    menu_last = al;
    if (joysticks && key_hit(KEY_F1)) {
        joystick_screen();
        bx = at;
        al = 0x80;
        flags_al();
        return;
    }
    ctl_buttons_or_enter();
    bx = at;
}

static void play_against_computer(uint8_t who)
{
    if (!resume.now) {
        V8(0x4514) = 0;
        V32(PLAYER_1 + 6) = 0;
        V32(PLAYER_2 + 6) = 0;
        manual_check();
        al = who;
        select_screen();
        if (al & 0x80) return;
        music = 0xFF;
        versus_screen();
    }
    tournament();
    str_close();
    music_stop();
    res_free_most();
    ctl_stop();
    ctl_paused = 0;
}

// @lift 4FF0 near nocheck
/* for a minute at most */
void menu(void)
{
    for (;;) {
        ctl_stop();
        obj_restart();
        menu_draw();
        key_clear_all();
        ctl_paused = 0;
        ax = 120;
        countdown_start();
        bx = 0;
        for (;;) {
            al = 0;
            if (V8(0x169E) == 0xFF) { flags_al(); return; }
            menu_move();
            if (al) break;
            idle();
        }
        if (al & 0x80) break;
        const uint8_t who = al;
        const uint16_t item = bx;
        obj_close();
        countdown_stop();
        if (item == 4) { options(); continue; }         /* and the menu again */
        if (item == 0) play_against_computer(who);
        else if (item == 2) versus();
        else game_quit();
        break;
    }
    al = 0;
    flags_al();
}

// @lift 4FB9 near nocheck
/* the title, credits, drugs, demo and high scores until something is pressed, then the menu */
void game_run(void)
{
    if (resume.now) { if (V8(0x4514) == 0xFF) versus(); else play_against_computer(0); }    /* then the title */
    for (;;) {
        music_back();
        al = same_fighters == 0xFF ? 5 : 0;
        music_play();
        in_attract = 0xFF;
        intro();
        for (;;) {
            credits_screen(); if (al) break;
            drugs_screen(); if (al) break;
            demo_fight(); if (al) break;
            high_scores_screen(); if (al) break;
            music_back();
            al = same_fighters == 0xFF ? 5 : 0;
            music_play();
            in_attract = 0xFF;
            intro();
        }
        in_attract = 0;
        menu();
    }
}

// @lift 4F4F near nocheck
/* set everything up */
void game_begin(void)
{
    ax = 0x1900; dos_int(0x21);         /* the current drive */
    if (al < 2) game_exit(0x8BC);
    mem_begin();
    res_begin();
    errors_begin();
    keyboard_begin();
    timer_begin();
    stick_begin();
    gfx_begin();
    select_reset();
    rand_seed();
    config_load();
    ctl_defaults();
    obj_init();
    bl = sound_card;
    sound_begin();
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
