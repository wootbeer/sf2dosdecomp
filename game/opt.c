/* opt.c - the options, and the screens for the joysticks, the keys and the sound card */
#include "x86.h"
#include "fight.h"
#include "gme.h"

#define KEY_TEXTS 0x307A                /* the addresses of the texts for what keys do, 0 ends them */

/* An item is a row (times 16) and a column. Each row has its items and a routine:
 *   with carry, a button was pressed on it. Carry back: leave the options
 *   without, bl comes back as the column to show as chosen, FFh for none
 * In both, bl is the item, bh the rows from this one to it (times 16), and si the first item or this one */
#define ROWS 0x308E                     /* 4 bytes: items, routine */
#define item V8(0x3234)                 /* where the cursor is */
#define ITEM_SIZE 12
#define i_sprite(i) V16(i)
#define i_x(i) V16((i) + 2)
#define i_y(i) V16((i) + 4)
#define i_colours(i) V16((i) + 6)
#define i_next(i, d) V8((i) + (d))      /* the item in a direction, 8 to 0Bh: up, down, left, right */
enum { TO_UP = 8, TO_DOWN = 9, TO_LEFT = 10, TO_RIGHT = 11 };
#define direction_of(bits) V8(0x320C + (bits))  /* from what the controls say */
#define last_directions V8(0x323A)
#define ITEM_EXIT 0x40
#define ITEM_MUSIC 0x41
#define ITEM_EFFECT 0x42
#define music_test V8(0x323C)           /* numbers */
#define effect_test V8(0x323B)
#define effect_most(card) V8(0x321C + (card))
#define CARDS 0x31B6                    /* items of the screen for the sound card */
#define card_sprite(card) V16(0x3200 + (card))
#define KIND_1 0x2F08                   /* where controls_1 and controls_2 are */
#define KIND_2 0x2F0A
#define ITEM_MUSIC_NUMBER 0x3180
#define ITEM_EFFECT_NUMBER 0x318C
/* texts */
#define TEXT_OPTION 0x323E              /* two digits */
#define TEXT_DEFINE 0x328F              /* DEFINE CONTROLS */
#define TEXT_ESC_ABORT 0x329F
#define TEXT_STICK_1 0x33BB
#define TEXT_STICK_2 0x33C8
#define TEXT_F1 0x33D5                  /* to calibrate */
#define TEXT_F2 0x33E6
#define TEXT_ESC_DONE 0x33F7
/* routines of objects, and a byte in the code of the first */
#define CURSOR_RUN 0x55F7
#define STICK_DOT 0x5B5B
#define CURSOR_COLOURS 0x56E6

static uint16_t row_of(uint8_t i) { return ROWS + (i >> 4) * 4; }
static uint16_t item_of(uint8_t i) { return V16(row_of(i)) + (i & 15) * ITEM_SIZE; }

/* what a row's routine gives back to be shown: only on the cursor's row is a column marked */
static void show_cursor(void) { bl = bh & 0xF0 ? 0xFF : bl & 15; }

/* the colours first..first+2Fh: dark grey, dim and as they are */
static void three_palettes(uint16_t res, uint16_t first, uint8_t by)
{
    si = res; cx = 16;
    bx = first; regs_pal_load();
    dx = by;
    regs_pal_keep_and_dim();
    regs_pal_grey();
    bx = first + 0x10; regs_pal_load();
    regs_pal_keep_and_dim();
    bx = first + 0x20; regs_pal_load();
}

static void grey_logo(void)
{
    fade_out();
    screen_clear();
    logo_background();
    bx = 0x70; cx = 0x90;
    regs_pal_grey();
}

static void clear_presses(void)
{
    regs_ctl_stop();
    regs_key_clear_all();
    ctl_paused = 0;
}

/* ---- the rows ---- */

// @lift 5679 near junk ax zf
/* the computer's level, of both sides: up for column 0, down for 1 */
void option_level_change(void)
{
    uint8_t level = s_level(di);
    if (bl & 15) { if (level) level--; }
    else if (level != 7) level++;
    bl &= 15;
    s_level(di) = level;
    s_level(si) = level;
    set_cf(0);
}

// @lift 56D6 near junk bp flags
/* a part of the bar, darker when the cursor is on another row */
void option_bar_part(void)
{
    if (M8(lift_code_seg, CURSOR_COLOURS) & 0xF0) bp -= 0x0303;
    regs_gfx_box();
}

// @lift 5697 near junk ax bx cx dx bp flags
/* the level al as a bar, in the item si */
void option_bar(void)
{
    const uint16_t empty = (7 - al) * 8;
    SET8(lift_code_seg, CURSOR_COLOURS, bh);
    ax = i_x(si) + 8; bx = i_y(si) + 32; cx = 16;
    if (empty) { dx = empty; bp = 0x1C1C; option_bar_part(); bx += empty; }
    if (empty != 56) { dx = 56 - empty; bp = 0x1B1B; option_bar_part(); }
}

static void level_row(uint16_t side, uint16_t other)
{
    if (get_cf()) {
        di = side; si = other;
        option_level_change();
        return;
    }
    const uint16_t b = bx;
    al = s_level(side);
    option_bar();
    bx = b;
    show_cursor();
}

// @lift 5635 near junk ax cx dx di bp zf
void option_level_1(void) { level_row(SIDE_1, SIDE_2); }

// @lift 5657 near junk ax cx dx di bp zf
void option_level_2(void) { level_row(SIDE_2, SIDE_1); }

// @lift 57F9 near junk flags
/* bl: the column of the controls cx: 0 joystick, 1 keys, and 2 more with two buttons (_gmeFindInput) */
void option_find_controls(void)
{
    if (cx == 2 || cx == 4) bl = 0;
    else if (cx == 6 || cx == 8) bl = 1;
    else fatal(0x5811);                 /* Player not using joystick/keyboard */
    if (ax & 4) bl += 2;
}

// @lift 57A3 near junk ax cx flags
/* column bl for the player bh (0 or 1). bp: the kind the other has, di: his own, si: his controls */
void option_set_controls(void)
{
    const uint8_t there = controls_there;
    const uint16_t others = V16(bp);
    uint16_t kind;
    if (bl & 1) kind = bh ? 8 : 6;
    else if (there & 1 && others != 2) kind = 2;
    else if (there & 2 && others != 4) kind = 4;
    else return;
    V16(di) = kind;
    V8(si + 6) &= ~4;
    if (bl & 2) V8(si + 6) |= 4;
}

static void add_cursor(void)
{
    di = CURSOR_RUN;
    regs_obj_add();
    obj16(OBJ_FLAGS) |= OBJ_SMALL;
    V16(si + 4) = SPR_ICONCURS;
    obj16(OBJ_COLOURS) = 0x1010;
}

static void controls_row(int player)
{
    if (!get_cf()) {
        al = ctl_state(player ? CONTROLS_2 : CONTROLS_1);
        cx = V16(player ? KIND_2 : KIND_1);
        option_find_controls();
        return;
    }
    const uint8_t column = item & 15;
    if (column == 4) {
        joystick_screen();
        if (!get_cf()) {
            extras_clear();
            regs_obj_init();
            add_cursor();
            options_draw();
        }
    } else if (column > 4) {
        al = player;
        keys_screen();
        options_draw();
    } else {
        bl = column; bh = player;
        bp = player ? KIND_1 : KIND_2;
        di = player ? KIND_2 : KIND_1;
        si = player ? CONTROLS_2 : CONTROLS_1;
        option_set_controls();
    }
    set_cf(0);
}

// @lift 56E7 near junk ax cx dx di bp es zf
void option_controls_1(void) { controls_row(0); }

// @lift 5745 near junk ax cx dx di bp es zf
void option_controls_2(void) { controls_row(1); }

// @lift 5820 near nocheck
/* the card, and to hear a music and an effect */
void option_sound(void)
{
    if (!get_cf()) { bl = item; show_cursor(); return; }
    const uint8_t column = item & 15;
    bx = column;
    if (column == 0) {
        const uint16_t here = si;
        card_screen();
        si = here;
        i_sprite(si) = ax;
        effect_test = 0;
        music_test = 0;
        options_draw();
    } else if (column == 1) {
        if (does_both != 0xFF && does_music != 0xFF) {
            sound_effects_end();
            bx = sound_now;
            sound_begin();
        }
        al = music_test;
        music_play();
    } else {
        if (does_both != 0xFF && does_music == 0xFF) {
            sound_end();
            sound_effects_begin();
        }
        al = effect_test;
        sound_test();
    }
    set_cf(0);
}

// @lift 59A8 near junk ax di zf
void option_time_limit(void)
{
    if (get_cf()) {
        time_limit = time_limit == 0xFF ? 0 : 0xFF;
        i_sprite(si) = time_limit ? SPR_ICONTIM1 : SPR_ICONTIM0;
    } else show_cursor();
    clear_presses();
    set_cf(0);
}

// @lift 59E0 near junk zf
void option_exit(void)
{
    if (bh & 0xF0) bl = 0xFF;
    set_cf(1);
}

/* ---- the screen ---- */

// @lift 55C4 near junk si bp flags
/* the number al in the item bx */
void option_number(void)
{
    Cpu keep = cpu;
    es = data_seg;
    di = TEXT_OPTION; cx = 2; ah = 0; dx = 0;
    regs_num_to_text();
    bp = CLEAR | FONT_SMALL; cx = i_x(bx) + 8; dx = i_y(bx) + 24; si = TEXT_OPTION;
    regs_font_text();
    cpu = keep;
}

// @lift 5554 near junk ax cx dx si di bp es flags
/* all the items, with the cursor at bl */
void options_items(void)
{
    const uint16_t b = bx;
    uint8_t rows = bl;
    for (uint16_t row = ROWS; V16(row); row += 4, rows -= 0x10) {
        bh = rows; bl = rows & 15;
        si = V16(row);
        set_cf(0);
        call_asm(V16(row + 2));
        uint8_t left = bl;
        const int here = !(bh & 0xF0);
        for (uint16_t i = si; i_sprite(i); i += ITEM_SIZE, left--) {
            bp = i_colours(i);
            if (!(left & 15)) bp += 0x2020;
            else if (here) bp += 0x1010;
            ax = 0; cx = i_x(i); dx = i_y(i); si = i_sprite(i);
            regs_sprite_draw();
        }
    }
    al = music_test; bx = ITEM_MUSIC_NUMBER; option_number();
    al = effect_test; bx = ITEM_EFFECT_NUMBER; option_number();
    bx = b;
}

// @lift 542A near junk ax bx cx dx si di bp es flags
void options_draw(void)
{
    grey_logo();
    three_palettes(PAL_ICONEASY, 0x20, 75);
    three_palettes(PAL_ICONJOY1, 0x50, 75);
    bl = item;
    options_items();
    regs_obj_frame();
    gfx_show();
    fade_in();
}

// @lift 55F7 near junk ax bx cx dx di flags
/* the cursor */
void options_cursor(void)
{
    obj16(OBJ_FLAGS) &= ~OBJ_SHOWN;
    if (item == ITEM_EXIT) return;
    const uint16_t i = item_of(item);
    V16(si) = i_x(i) - 4;
    V16(si + 2) = i_y(i) - 4;
    obj16(OBJ_FLAGS) |= OBJ_SHOWN;
}

// @lift 549A near junk ax bx cx dx di zf
/* move the cursor by the directions al, or change a number under it. Carry: something changed */
void options_move(void)
{
    const uint8_t to = direction_of(al), at = item;
    set_cf(0);
    if (!to) return;
    if ((at == ITEM_MUSIC || at == ITEM_EFFECT) && to != TO_LEFT && to != TO_RIGHT) {
        uint8_t *n = at == ITEM_MUSIC ? &music_test : &effect_test;
        const uint8_t most = at == ITEM_EFFECT ? effect_most(sound_now) : sound_now ? 5 : 0;
        if (to == TO_UP) { if (*n + 1 > most) return; ++*n; }
        else { if (!*n) return; --*n; }
    } else {
        const uint8_t next = i_next(item_of(at), to);
        if (next == at) return;
        item = next;
    }
    set_cf(1);
}

// @lift 5525 near nocheck
/* a button on the item. Carry: leave */
void options_press(void)
{
    const uint16_t b = bx, d = di, s = si;
    si = item_of(item);
    bx = item;
    set_cf(1);
    call_asm(V16(row_of(item) + 2));
    si = s; di = d; bx = b;
}

// @lift 53C4 near nocheck
void options(void)
{
    extras_clear();
    regs_obj_init();
    add_cursor();
    item = 0x10;
    last_directions = 0xFF;
    options_draw();
    int again = 1;
    for (;;) {
        if (again) {
            regs_obj_wipe_all();
            bl = item;
            options_items();
            regs_obj_frame();
            gfx_show();
        }
        again = 0;
        idle();
        ctl_none();
        regs_ctl_directions();
        if (al) {
            if (al == last_directions) continue;
            last_directions = al;
            options_move();
            again = get_cf();
            continue;
        }
        last_directions = 0xFF;
        regs_ctl_buttons_or_enter();
        if (!al) continue;
        if (al & 0x80) break;
        options_press();
        if (get_cf()) break;
        again = 1;
    }
    regs_obj_close();
}

/* ---- the sound card ---- */

// @lift 5973 near junk ax cx dx si di bp flags
/* the cards, with the cursor at bh (times 2) */
void cards_draw(void)
{
    bl = 0;
    for (uint16_t i = CARDS; i_sprite(i); i += ITEM_SIZE, bl += 2) {
        ax = 0; cx = i_x(i); dx = i_y(i); si = i_sprite(i);
        bp = i_colours(i) + (bl == bh ? 0x2020 : bl == sound_card ? 0x1010 : 0);
        regs_sprite_draw();
    }
}

// @lift 5890 near nocheck
/* ax: the picture of the one in use, for the options */
void card_screen(void)
{
    grey_logo();
    three_palettes(PAL_CARDROLD, 0x20, 50);
    three_palettes(PAL_CARDSPK0, 0x50, 50);
    uint8_t at = sound_card;
    bh = at;
    cards_draw();
    gfx_show();
    fade_in();
    clear_presses();
    cards_draw();                       /* again, as the original does */
    gfx_show();
    for (;;) {
        idle();
        ctl_none();
        regs_ctl_directions();
        if (al) {
            if (al == last_directions) continue;
            last_directions = al;
            const uint8_t to = direction_of(al);
            if (!to) continue;
            at = i_next(CARDS + (at >> 1) * ITEM_SIZE, to);
            bh = at;
            cards_draw();
            gfx_show();
            continue;
        }
        last_directions = 0xFF;
        regs_ctl_buttons_or_enter();
        if (al) break;
    }
    if (!(al & 0x80)) {
        sound_card = at;
        sound_end();
        bx = at;
        sound_begin();
    }
    clear_presses();
    ax = card_sprite(sound_card);
}

/* ---- the joysticks ---- */

/* where the stick si is, measured again */
static void stick_measure(void)
{
    gfx_wait_retrace();
    stick_read();
}

// @lift 5B5B near junk ax bx cx dx di bp flags
/* the dot that moves with a stick */
void stick_dot(void)
{
    const uint16_t dot = si, stick = obj16(0x24);
    si = stick;
    stick_measure();
    regs_stick_place();
    si = dot;
    V16(si) = ((int16_t)V16(stick + 0xE) >> 1) + obj16(0x20) + 62;
    V16(si + 2) = ((int16_t)V16(stick + 0x10) >> 1) + obj16(0x22) + 62;
}

// @lift 5B89 near junk flags
/* a line from ax, bx to cx, dx, and go on from there */
void line_on(void)
{
    regs_gfx_line();
    ax = cx; bx = dx;
}

// @lift 5AAF near junk ax bx cx dx si di bp es flags
/* the square of the stick bx, if al is there, at cx. di: its name, si: what to press */
void stick_square(void)
{
    if (!(joysticks & al)) return;
    const uint16_t stick = bx, x = cx, y = 24, name = di, press = si;
    bp = 0x1F1F;
    ax = x; bx = y;
    cx = x + 148; dx = y; line_on();
    dx += 148; line_on();
    cx -= 148; line_on();
    bp = CLEAR | FONT_SMALL; cx = x + 10; dx = y + 152; si = press; regs_font_text();
    bp = 0x1F1F; ax = x; bx = y + 148; cx = x; dx = y; line_on();
    ax = x + 74; bx = y + 59; cx = ax; dx = bx + 30; regs_gfx_line();
    ax = x + 59; bx = y + 74; cx = ax + 30; dx = bx; regs_gfx_line();
    bp = CLEAR | FONT_TEXT; cx = x + 2; dx = y - 16; si = name; regs_font_text();
    di = STICK_DOT;
    regs_obj_add();
    obj16(OBJ_FLAGS) |= OBJ_SHOWN | OBJ_SMALL;
    obj16(OBJ_COLOURS) = 0;
    V16(si + 4) = SPR_COUNTDN1;
    obj16(0x20) = x; obj16(0x22) = y;
    obj16(0x24) = stick;
}

// @lift 5A90 near junk ax bx cx dx si di bp es flags
void stick_squares(void)
{
    al = 1; cx = 8; bx = STICK_1; di = TEXT_STICK_1; si = TEXT_F1; stick_square();
    al = 2; cx = 164; bx = STICK_2; di = TEXT_STICK_2; si = TEXT_F2; stick_square();
}

static void centre(int which, uint16_t stick)
{
    if (!(joysticks & which)) return;
    si = stick;
    stick_measure();
    regs_stick_centre();
}

// @lift 5B91 near junk ax bx cx dx si bp flags
void stick_centre_1(void) { centre(1, STICK_1); }

// @lift 5BA0 near junk ax bx cx dx si bp flags
void stick_centre_2(void) { centre(2, STICK_2); }

// @lift 59FF near nocheck
/* F1 and F2 centre them, Esc leaves. Carry: there are none */
void joystick_screen(void)
{
    if (!joysticks) { set_cf(1); return; }
    sticks_on = 0;                     /* the timer leaves them alone */
    grey_logo();
    regs_obj_restart();
    bp = CLEAR | FONT_SMALL; cx = 88; dx = 192; si = TEXT_ESC_DONE;
    regs_font_text();
    stick_squares();
    gfx_show();
    fade_in();
    do {
        regs_obj_wipe_all();
        regs_obj_frame();
        gfx_wait_retrace();
        gfx_show();
        idle();
        if (key_hit(KEY_F1)) stick_centre_1();
        if (key_hit(KEY_F2)) stick_centre_2();
    } while (!key_hit(KEY_ESC));
    regs_obj_close();
    sticks_on = 0xFF;
    set_cf(0);
}

/* ---- the keys ---- */
#define new_key(i) V8(0x3228 + (i))

// @lift 2F40 near junk cf
/* al: the scan code of a pressed key, 80h (and the sign) if there is none */
void key_code(void)
{
    const uint16_t b = bx;
    regs_key_find();
    al = get_cf() ? 0x80 : bl;
    bx = b;
    flags_al();
}

// @lift 2F4E near junk si zf
/* the name of the key al: carry and the text si, or else the character ah */
void key_name(void)
{
    for (si = 0; V8(KEY_NAMES + si) != 0xFF; si += 12)
        if (V8(KEY_NAMES + si) == al) { si += KEY_NAMES + 1; set_cf(1); return; }
    ah = key_letters(al);
    if (!ah) ah = '?';
    if (ah >= 'a' && ah <= 'z') ah -= 32;
    set_cf(0);
}

/* wait until no new key comes */
static void keys_up(void)
{
    do { idle(); key_code(); } while (!(al & 0x80));
}

/* shift, Ctrl and Alt */
static int shifts(uint8_t k) { return k == 0x2A || k == 0x36 || k == 0x7E || k == KEY_CTRL || k == KEY_ALT; }

/* F keys, and P that pauses */
static int not_allowed(uint8_t k) { return (k >= KEY_F1 && k <= 0x44) || k == 0x57 || k == 0x58 || k == 0x19; }

static int already(uint8_t k, int count, uint16_t others)
{
    for (int i = 0; i < count; i++) if (new_key(i) == k) return 1;
    for (int i = 0; i < 6; i++) if (V8(others + i * 2) == k) return 1;
    return 0;
}

// @lift 5BB7 near nocheck
/* ask for the six keys of the player al. Esc: they stay as they were */
void keys_screen(void)
{
    const uint16_t keys = al ? KEYS_2 : KEYS_1, others = al ? KEYS_1 : KEYS_2;
    keys_up();
    grey_logo();
    bp = CLEAR | FONT_TEXT; cx = 70; dx = 0; si = TEXT_DEFINE; regs_font_text();
    bp = CLEAR | FONT_SMALL; cx = 56; dx = 192; si = TEXT_ESC_ABORT; regs_font_text();
    gfx_show();
    fade_in();
    int count = 0;
    dx = 36;
    for (uint16_t line = KEY_TEXTS; V16(line); line += 2, dx += 24, count++) {
        bp = CLEAR | FONT_LARGE; cx = 32; si = V16(line);
        regs_font_text();
        gfx_show();
        cx += 10;
        uint8_t k;
        for (;;) {
            idle();
            key_code();
            k = al;
            if (k & 0x80) continue;
            if (shifts(k)) {
                keys_up();
                gfx_wait_retrace();
                gfx_wait_retrace();
                regs_key_clear_all();
                continue;
            }
            if (k == KEY_ESC) return;
            if (!not_allowed(k) && !already(k, count, others)) break;
        }
        key_name();
        bp = CLEAR | FONT_LARGE;
        if (get_cf()) regs_font_text();
        else { al = ah; regs_font_char(); }
        new_key(count) = k;
        gfx_show();
    }
    for (int i = 0; i < 6; i++) V8(keys + i * 2) = new_key(i);
    keys_up();
    ax = 2;
    regs_countdown_start();
    while (countdown_done != 0xFF) idle();
    regs_ctl_stop();
    ctl_paused = 0;
}
