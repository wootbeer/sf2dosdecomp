/* opt.c - the options, and the screens for the joysticks, the keys and the sound card */
#include "memory.h"
#include "opt.h"

/* ---- what can be chosen ---- */
enum { ROW_LEVEL_1, ROW_CONTROLS_1, ROW_CONTROLS_2, ROW_LEVEL_2, ROW_SOUND, ROW_TIME_LIMIT, ROW_EXIT, ROWS };
#define items_of(row) ((Item *)&V8(V16(0x308E + (row) * 4)))    /* a sprite 0 ends them */
#define item_at(i) (items_of((i) >> 4) + ((i) & 15))
#define item V8(0x3234)                 /* where the cursor is */
enum { ITEM_FIRST = 0x10, ITEM_CARD = 0x40, ITEM_MUSIC = 0x41, ITEM_EFFECT = 0x42 };    /* by the cursor's rows */
#define music_item ((Item *)&V8(0x3180))
#define effect_item ((Item *)&V8(0x318C))
#define music_test V8(0x323C)           /* numbers */
#define effect_test V8(0x323B)
#define effect_most(card) V8(0x321C + (card))
#define last_directions V8(0x323A)
#define option_controls(player) (*((player) ? &controls_2 : &controls_1))
/* a byte the original keeps in the code of its cursor */
#define bar_away M8(lift_code_seg, 0x56E6)
#define set_bar_away(v) SET8(lift_code_seg, 0x56E6, v)

#define TEXT_OPTION 0x323E              /* two digits */
#define CURSOR_RUN 0x55F7               /* options_cursor */

/* the item in the direction of the controls, or -1 if they say none */
static int next_item(const Item *i, uint8_t directions)
{
    switch (V8(0x320C + directions)) {  /* a table: 0, or the byte of an item */
    case 8: return i->up;
    case 9: return i->down;
    case 10: return i->left;
    case 11: return i->right;
    default: return -1;
    }
}

/* the colours first to first + 2Fh: dark grey, dim and as they are */
static void three_palettes(uint16_t res, uint16_t first, uint8_t percent)
{
    pal_load(res, first, 16);
    pal_keep_and_dim(first, 16, percent);
    pal_grey(first, 16);
    pal_load(res, first + 0x10, 16);
    pal_keep_and_dim(first + 0x10, 16, percent);
    pal_load(res, first + 0x20, 16);
}

static void grey_logo(void)
{
    fade_out();
    screen_clear();
    logo_background();
    pal_grey(0x70, 0x90);
}

static void clear_presses(void)
{
    ctl_stop();
    key_clear_all();
    ctl_paused = 0;
}

/* ---- the computer's level ---- */

/* both sides have the same. Column 0 is up and 1 is down */
void option_level_change(Side *s, Side *other, int column)
{
    if (column) { if (s->level) s->level--; }
    else if (s->level != 7) s->level++;
    other->level = s->level;
}

/* a bar on the first item, darker when the cursor is on another row */
void option_bar(uint8_t level, const Item *i, uint8_t away)
{
    const uint16_t empty = (7 - level) * 8, darker = away & 0xF0 ? 0x0303 : 0;
    set_bar_away(away);
    if (empty) gfx_box(i->x + 8, i->y + 32, 16, empty, 0x1C1C - darker);
    if (empty != 56) gfx_box(i->x + 8, i->y + 32 + empty, 16, 56 - empty, 0x1B1B - darker);
}

/* ---- the controls ---- */

/* Columns: 0 joystick, 1 keys, and 2 more with two buttons (_gmeFindInput) */
uint8_t option_find_controls(uint8_t state, uint16_t kind)
{
    uint8_t column = 0;
    if (kind == KIND_KEYS_1 || kind == KIND_KEYS_2) column = 1;
    else if (kind != KIND_STICK_1 && kind != KIND_STICK_2) fatal(0x5811);       /* Player not using joystick/keyboard */
    return state & CTL_IS_TWO_BUTTONS ? column + 2 : column;
}

void option_set_controls(int player, uint8_t column)
{
    Controls *c = controls_of(player);
    const uint16_t others = option_controls(!player);
    uint16_t kind;
    if (column & 1) kind = player ? KIND_KEYS_2 : KIND_KEYS_1;
    else if (controls_there & 1 && others != KIND_STICK_1) kind = KIND_STICK_1;
    else if (controls_there & 2 && others != KIND_STICK_2) kind = KIND_STICK_2;
    else return;
    option_controls(player) = kind;
    c->state &= ~CTL_IS_TWO_BUTTONS;
    if (column & 2) c->state |= CTL_IS_TWO_BUTTONS;
}

static void add_cursor(void)
{
    Object *o = obj_add(CURSOR_RUN);
    o->flags |= OBJ_SMALL;
    o->sprite = SPR_ICONCURS;
    o->colours = 0x1010;
}

static void press_controls(int player, uint8_t column)
{
    if (column == 4) {
        if (!joystick_screen()) return;
        extras_clear();
        obj_init();
        add_cursor();
        options_draw();
    } else if (column > 4) {
        keys_screen(player);
        options_draw();
    } else option_set_controls(player, column);
}

/* ---- the card, and to hear a music and an effect ---- */

static void press_sound(uint8_t column, Item *i)
{
    if (column == 0) {
        i->sprite = card_screen();
        effect_test = 0;
        music_test = 0;
        options_draw();
    } else if (column == 1) {
        if (does_both != 0xFF && does_music != 0xFF) {
            sound_effects_end();
            sound_begin(sound_now);
        }
        music_play(music_test);
    } else {
        if (does_both != 0xFF && does_music == 0xFF) {
            sound_end();
            sound_effects_begin();
        }
        sound_test(effect_test);
    }
}

/* ---- the rows ---- */

uint8_t option_shown(int row, uint8_t away)
{
    const uint8_t cursor = away & 0xF0 ? NO_COLUMN : item & 15;
    switch (row) {
    case ROW_LEVEL_1: option_bar(side_1->level, items_of(row), away); return cursor;
    case ROW_LEVEL_2: option_bar(side_2->level, items_of(row), away); return cursor;
    case ROW_CONTROLS_1: return option_find_controls(controls_of(0)->state, controls_1);
    case ROW_CONTROLS_2: return option_find_controls(controls_of(1)->state, controls_2);
    case ROW_TIME_LIMIT: clear_presses(); return cursor;
    default: return cursor;
    }
}

int option_press(int row, Item *i)
{
    const uint8_t column = item & 15;
    switch (row) {
    case ROW_LEVEL_1: option_level_change(side_1, side_2, column); return 0;
    case ROW_LEVEL_2: option_level_change(side_2, side_1, column); return 0;
    case ROW_CONTROLS_1: press_controls(0, column); return 0;
    case ROW_CONTROLS_2: press_controls(1, column); return 0;
    case ROW_SOUND: press_sound(column, i); return 0;
    case ROW_TIME_LIMIT:
        time_limit = time_limit == 0xFF ? 0 : 0xFF;
        i->sprite = time_limit ? SPR_ICONTIM1 : SPR_ICONTIM0;
        clear_presses();
        return 0;
    default: return 1;
    }
}

/* ---- the screen ---- */

void option_number(uint8_t n, const Item *i)
{
    num_to_text(n, 2, TEXT_OPTION);
    font_text(TEXT_OPTION, i->x + 8, i->y + 24, CLEAR | FONT_SMALL);
}

/* all the items: those of the cursor's row are lighter, and the marked ones lightest */
void options_items(void)
{
    for (int row = 0; row < ROWS; row++) {
        const uint8_t away = item - row * 0x10;
        const uint8_t marked = option_shown(row, away);
        int column = 0;
        for (const Item *i = items_of(row); i->sprite; i++, column++) {
            const uint16_t light = column == (marked & 15) ? 0x2020 : away & 0xF0 ? 0 : 0x1010;
            sprite_draw(i->sprite, i->x, i->y, i->colours + light, 0);
        }
    }
    option_number(music_test, music_item);
    option_number(effect_test, effect_item);
}

void options_draw(void)
{
    grey_logo();
    three_palettes(PAL_ICONEASY, 0x20, 75);
    three_palettes(PAL_ICONJOY1, 0x50, 75);
    options_items();
    obj_frame();
    gfx_show();
    fade_in();
}

/* the cursor's object */
void options_cursor(Object *o)
{
    o->flags &= ~OBJ_SHOWN;
    if (item == ITEM_CARD) return;      /* it is larger */
    o->x = item_at(item)->x - 4;
    o->y = item_at(item)->y - 4;
    o->flags |= OBJ_SHOWN;
}

/* move the cursor, or change a number under it */
int options_move(uint8_t directions)
{
    const int next = next_item(item_at(item), directions);
    if (next < 0) return 0;
    if ((item == ITEM_MUSIC || item == ITEM_EFFECT) && directions & (CTL_UP | CTL_DOWN)) {
        uint8_t *n = item == ITEM_MUSIC ? &music_test : &effect_test;
        const uint8_t most = item == ITEM_EFFECT ? effect_most(sound_now) : sound_now ? 5 : 0;
        if (directions & CTL_UP ? *n >= most : !*n) return 0;
        *n += directions & CTL_UP ? 1 : -1;
        return 1;
    }
    if (next == item) return 0;
    item = next;
    return 1;
}

/* new directions held, or 0. *held: some are, even if they are not new */
static uint8_t new_directions(int *held)
{
    const uint8_t now = ctl_directions(), before = last_directions;
    *held = now != 0;
    last_directions = now ? now : 0xFF;
    return now != before ? now : 0;
}

void options(void)
{
    extras_clear();
    obj_init();
    add_cursor();
    item = ITEM_FIRST;
    last_directions = 0xFF;
    options_draw();
    int changed = 1, held;
    for (;;) {
        if (changed) {
            obj_wipe_all();
            options_items();
            obj_frame();
            gfx_show();
        }
        idle();
        const uint8_t directions = new_directions(&held);
        changed = directions && options_move(directions);
        if (held) continue;
        const uint8_t pressed = ctl_buttons_or_enter();
        if (!pressed) continue;
        if (pressed & ESCAPE || option_press(item >> 4, item_at(item))) break;
        changed = 1;
    }
    obj_close();
}

/* ---- the sound card ---- */
#define cards ((Item *)&V8(0x31B6))     /* the items */
#define card_sprite(card) V16(0x3200 + (card))

/* cards are numbered times 2 */
void cards_draw(uint8_t at)
{
    for (int i = 0; cards[i].sprite; i++) {
        const uint16_t light = i * 2 == at ? 0x2020 : i * 2 == sound_card ? 0x1010 : 0;
        sprite_draw(cards[i].sprite, cards[i].x, cards[i].y, cards[i].colours + light, 0);
    }
}

uint16_t card_screen(void)
{
    uint8_t at = sound_card, pressed;
    int held;
    grey_logo();
    three_palettes(PAL_CARDROLD, 0x20, 50);
    three_palettes(PAL_CARDSPK0, 0x50, 50);
    cards_draw(at);
    gfx_show();
    fade_in();
    clear_presses();
    cards_draw(at);                     /* again, as the original does */
    gfx_show();
    do {
        pressed = 0;
        idle();
        const uint8_t directions = new_directions(&held);
        if (!held) { pressed = ctl_buttons_or_enter(); continue; }
        const int next = directions ? next_item(&cards[at >> 1], directions) : -1;
        if (next < 0) continue;
        at = next;
        cards_draw(at);
        gfx_show();
    } while (!pressed);
    if (!(pressed & ESCAPE)) {
        sound_card = at;
        sound_end();
        sound_begin(at);
    }
    clear_presses();
    return card_sprite(sound_card);
}

/* ---- the joysticks ---- */
#define TEXT_STICK_1 0x33BB
#define TEXT_STICK_2 0x33C8
#define TEXT_F1 0x33D5                  /* to calibrate */
#define TEXT_F2 0x33E6
#define TEXT_ESC_DONE 0x33F7
#define STICK_DOT 0x5B5B                /* stick_dot */
#define LINES 0x1F1F                    /* colour */
enum { SQUARE = 148 };

typedef struct __attribute__((packed, may_alias)) { uint16_t x, y, stick; } Dot;       /* its square and joystick */

static void stick_measure(Stick *s)
{
    gfx_wait_retrace();
    stick_read(s);
}

/* the dot that moves with a stick */
void stick_dot(Object *o)
{
    const Dot *my = (Dot *)o->own;
    Stick *s = (Stick *)&V8(my->stick);
    stick_measure(s);
    stick_place(s);
    o->x = (s->x >> 1) + my->x + 62;
    o->y = (s->y >> 1) + my->y + 62;
}

/* a joystick's square, if it is there, with a cross in the middle */
void stick_square(int player, uint16_t x, uint16_t name, uint16_t press)
{
    const uint16_t y = 24;
    if (!(joysticks & (player ? 2 : 1))) return;
    gfx_line(x, y, x + SQUARE, y, LINES);
    gfx_line(x + SQUARE, y, x + SQUARE, y + SQUARE, LINES);
    gfx_line(x + SQUARE, y + SQUARE, x, y + SQUARE, LINES);
    font_text(press, x + 10, y + SQUARE + 4, CLEAR | FONT_SMALL);
    gfx_line(x, y + SQUARE, x, y, LINES);
    gfx_line(x + 74, y + 59, x + 74, y + 89, LINES);
    gfx_line(x + 59, y + 74, x + 89, y + 74, LINES);
    font_text(name, x + 2, y - 16, CLEAR | FONT_TEXT);
    Object *o = obj_add(STICK_DOT);
    o->flags |= OBJ_SHOWN | OBJ_SMALL;
    o->colours = 0;
    o->sprite = SPR_COUNTDN1;
    *(Dot *)o->own = (Dot){ x, y, address_of(stick_of(player)) };
}

void stick_squares(void)
{
    stick_square(0, 8, TEXT_STICK_1, TEXT_F1);
    stick_square(1, 164, TEXT_STICK_2, TEXT_F2);
}

void stick_centre_now(int player)
{
    if (!(joysticks & (player ? 2 : 1))) return;
    stick_measure(stick_of(player));
    stick_centre(stick_of(player));
}

/* F1 and F2 centre them, Esc leaves */
int joystick_screen(void)
{
    if (!joysticks) return 0;
    sticks_on = 0;                      /* the timer leaves them alone */
    grey_logo();
    obj_restart();
    font_text(TEXT_ESC_DONE, 88, 192, CLEAR | FONT_SMALL);
    stick_squares();
    gfx_show();
    fade_in();
    do {
        obj_wipe_all();
        obj_frame();
        gfx_wait_retrace();
        gfx_show();
        idle();
        if (key_pressed(KEY_F1)) stick_centre_now(0);
        if (key_pressed(KEY_F2)) stick_centre_now(1);
    } while (!key_pressed(KEY_ESC));
    obj_close();
    sticks_on = 0xFF;
    return 1;
}

/* ---- the keys ---- */
#define KEY_TEXTS 0x307A                /* the addresses of the texts for what keys do, 0 ends them */
#define TEXT_DEFINE 0x328F              /* DEFINE CONTROLS */
#define TEXT_ESC_ABORT 0x329F
#define new_key(i) V8(0x3228 + (i))
enum { NO_KEY = 0x80, SCAN_P = 0x19, SCAN_F10 = 0x44, SCAN_F11 = 0x57, SCAN_F12 = 0x58,
       SCAN_LEFT_SHIFT = 0x2A, SCAN_RIGHT_SHIFT = 0x36 };

uint8_t key_code(void)
{
    const int key = key_find();
    return key < 0 ? NO_KEY : key;
}

uint16_t key_name(uint8_t key)
{
    for (uint16_t k = KEY_NAMES; V8(k) != 0xFF; k += 12) if (V8(k) == key) return k + 1;
    return 0;
}

uint8_t key_letter(uint8_t key)
{
    const uint8_t c = key_letters(key);
    if (!c) return '?';
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* wait until no new key comes */
static void keys_up(void) { do idle(); while (key_code() != NO_KEY); }

/* those that go with another */
static int is_shift(uint8_t k)
{
    return k == SCAN_LEFT_SHIFT || k == SCAN_RIGHT_SHIFT || k == 0x7E || k == KEY_CTRL || k == KEY_ALT;
}

/* F keys, and P that pauses */
static int not_allowed(uint8_t k) { return (k >= KEY_F1 && k <= SCAN_F10) || k == SCAN_F11 || k == SCAN_F12 || k == SCAN_P; }

/* one of the first `count` new keys, or of the other player's */
static int is_taken(uint8_t k, int count, uint16_t others)
{
    for (int i = 0; i < count; i++) if (new_key(i) == k) return 1;
    for (int i = 0; i < 6; i++) if (V8(others + i * 2) == k) return 1;
    return 0;
}

/* wait for one that may be used, or Esc */
static uint8_t ask_key(int count, uint16_t others)
{
    for (;;) {
        idle();
        const uint8_t k = key_code();
        if (k == NO_KEY) continue;
        if (is_shift(k)) {
            keys_up();
            gfx_wait_retrace();
            gfx_wait_retrace();
            key_clear_all();
        } else if (k == KEY_ESC || (!not_allowed(k) && !is_taken(k, count, others))) return k;
    }
}

/* ask for the six keys of a player. Esc: they stay as they were */
void keys_screen(int player)
{
    const uint16_t keys = player ? KEYS_2 : KEYS_1, others = player ? KEYS_1 : KEYS_2;
    keys_up();
    grey_logo();
    font_text(TEXT_DEFINE, 70, 0, CLEAR | FONT_TEXT);
    font_text(TEXT_ESC_ABORT, 56, 192, CLEAR | FONT_SMALL);
    gfx_show();
    fade_in();
    for (int i = 0; V16(KEY_TEXTS + i * 2); i++) {
        const uint16_t y = 36 + i * 24, x = font_text(V16(KEY_TEXTS + i * 2), 32, y, CLEAR | FONT_LARGE) + 10;
        gfx_show();
        const uint8_t k = ask_key(i, others);
        if (k == KEY_ESC) return;
        if (key_name(k)) font_text(key_name(k), x, y, CLEAR | FONT_LARGE);
        else font_char(key_letter(k), x, y, CLEAR | FONT_LARGE);
        new_key(i) = k;
        gfx_show();
    }
    for (int i = 0; i < 6; i++) V8(keys + i * 2) = new_key(i);
    keys_up();
    countdown_start(2);
    while (countdown_done != 0xFF) idle();
    ctl_stop();
    ctl_paused = 0;
}
