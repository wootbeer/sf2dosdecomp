/* ctl.c - the keyboard, the joysticks, and what each player presses. The keyboard's interrupt notes which keys are
 * down (sys.c). On each tick the controls of both players are read, and what they do is logged, so that special
 * moves can be found in it */
#include "controls.h"
#include "six.h"
#include "boss.h"

#define shift_state V8(0x1752)          /* as key_state: either Shift */
/* from the 4 direction bits to those the special moves are written with */
#define written(directions) V8(0x2FFF + (directions))
#define written_mirrored(directions) V8(0x2FEF + (directions))
#define colour_0_green V8(0xF47)

/* ---- keys ---- */
enum { SCAN_ESC = 0x01, SCAN_ENTER = 0x1C, SCAN_CTRL = 0x1D, SCAN_R = 0x13 };
enum { WAS_PRESSED = 1, IS_HELD = 2 };  /* key_state */

int key_any(void)
{
    const int any = any_key != 0;
    any_key = 0;
    return any;
}

void key_clear_all(void)
{
    cli();
    any_key = 0;
    for (int i = 0; i < 0x80; i++) key_state(i) = 0;
    sti();
}

int key_pressed(uint8_t key)
{
    const int pressed = key_state(key) & WAS_PRESSED;
    key_state(key) &= ~WAS_PRESSED;
    return pressed;
}

int key_find(void)
{
    for (int key = 0; key < 0x80; key++) if (key_pressed(key)) return key;
    return -1;
}

uint8_t key_char(void)
{
    const int key = key_find();
    if (key < 0) return 0;
    return key_letters(key + (shift_state & IS_HELD ? 0x80 : 0));
}

/* ---- the players' controls ---- */

void ctl_clear(int player)
{
    Controls *c = controls_of(player);
    c->state &= ~(CTL_IS_PRESSED | CTL_IS_HELD);
    c->last = c->buttons = c->now = 0;
    six.pressed[player] = 0;
}

void ctl_stop(void)
{
    ctl_paused = 0xFF;
    ctl_clear(0);
    ctl_clear(1);
}

uint8_t ctl_directions(void)
{
    Controls *one = controls_of(0), *two = controls_of(1);
    const uint8_t now = (one->now | two->now) & CTL_DIRECTIONS;
    one->state &= ~CTL_IS_NEW;
    two->state &= ~CTL_IS_NEW;
    return now;
}

/* he pressed one since last asked */
int ctl_button(int player)
{
    Controls *c = controls_of(player);
    const int pressed = c->state & CTL_IS_PRESSED;
    c->state &= ~CTL_IS_PRESSED;
    return pressed;
}

uint8_t ctl_buttons_pressed(void)
{
    uint8_t who = 0;
    if (key_pressed(SCAN_ESC)) { key_clear_all(); who = ESCAPE; }
    if (ctl_button(0)) who |= PLAYER_ONE;
    if (ctl_button(1)) who |= PLAYER_TWO;
    return who;
}

uint8_t ctl_buttons_or_enter(void)
{
    const uint8_t who = ctl_buttons_pressed();
    return !who && key_pressed(SCAN_ENTER) ? PLAYER_ONE : who;
}

Six six;

/* six buttons (six.h): add what is held to `pressed`, as the game's two buttons */
static uint8_t six_read(int player, uint8_t pressed)
{
    Controls *c = controls_of(player);
    const uint8_t now = six.now[player], new = now & ~six.last[player];
    six.last[player] = now;
    six.pressed[player] |= new;
    if (new) six.way[player] = pressed & CTL_DIRECTIONS;
    if (now & SIX_PUNCHES) pressed |= CTL_BUTTON | CTL_PUNCH;
    if (now & SIX_KICKS) pressed |= CTL_BUTTON | CTL_KICK;
    /* pressed again, even if another punch is held */
    if (new & SIX_PUNCHES) c->last &= ~(CTL_BUTTON | CTL_PUNCH);
    if (new & SIX_KICKS) c->last &= ~(CTL_BUTTON | CTL_KICK);
    return pressed;
}

uint8_t ctl_read_stick(int player) { return stick_of(player)->now; }

/* keys: 6 pairs, a scan code and its bits */
uint8_t ctl_read_keys(uint16_t keys)
{
    uint8_t pressed = 0;
    for (int i = 0; i < 6; i++) {
        const uint8_t key = V8(keys + i * 2), does = V8(keys + i * 2 + 1);
        key_state(key) &= ~WAS_PRESSED;
        if (!(key_state(key) & IS_HELD)) continue;
        pressed |= does;
        if (does & (CTL_PUNCH | CTL_KICK)) pressed |= CTL_BUTTON;
    }
    return pressed;
}

static uint8_t read_kind(uint16_t kind)
{
    switch (kind) {
    case KIND_STICK_1: return ctl_read_stick(0);
    case KIND_STICK_2: return ctl_read_stick(1);
    case KIND_KEYS_1: return ctl_read_keys(KEYS_1);
    case KIND_KEYS_2: return ctl_read_keys(KEYS_2);
    default: return 0;
    }
}

/* It reads the ones he has set, even if he does not play */
void ctl_read(int player)
{
    Controls *c = controls_of(player);
    const uint16_t kind = player ? controls_2 : controls_1;
    uint8_t held = read_kind(kind);
    if (six.on && kind) held = six_read(player, held);
    if (held & CTL_BUTTON) c->state |= CTL_IS_HELD;
    else if (c->state & CTL_IS_HELD) c->state = (c->state & ~CTL_IS_HELD) | CTL_IS_PRESSED;     /* let go: it counts now */
    const uint8_t now = (held & CTL_DIRECTIONS) | (held & ~c->last & CTL_BUTTONS);
    c->last = held;
    if (!(c->state & CTL_IS_NEW)) {
        c->now = now;
        c->state |= CTL_IS_NEW;
    }
    if (now & CTL_BUTTON) c->buttons |= now & CTL_BUTTONS;
}

void ctl_read_both(void)
{
    if (ctl_paused == 0xFF) return;
    ctl_read(0);
    ctl_read(1);
}

int ctl_missing(uint16_t kind)
{
    return (kind == KIND_STICK_1 && !(controls_there & 1)) || (kind == KIND_STICK_2 && !(controls_there & 2));
}

void ctl_assign(int players)
{
    controls_of(0)->kind = players & PLAYER_ONE ? controls_1 : KIND_NONE;
    controls_of(1)->kind = players & PLAYER_TWO ? controls_2 : KIND_NONE;
}

/* If those that were loaded have a joystick that is not there: the joysticks there are, and keys */
void ctl_defaults(int loaded)
{
    Controls *c1 = controls_of(0), *c2 = controls_of(1);
    const int one = joysticks & 1, two = joysticks & 2;
    controls_there = 0xC | (one ? 1 : 0) | (two ? 2 : 0);
    if (loaded && !ctl_missing(controls_1) && !ctl_missing(controls_2)) return;
    controls_1 = one ? KIND_STICK_1 : two ? KIND_STICK_2 : KIND_KEYS_1;
    controls_2 = one && two ? KIND_STICK_2 : KIND_KEYS_2;
    if (one) c1->state |= CTL_IS_TWO_BUTTONS;
    if (two) c2->state |= CTL_IS_TWO_BUTTONS;           /* the original's mistake: if it is the only one, it is player 1's */
    c1->kind_before = controls_1;
    c2->kind_before = controls_2;
}

/* Ctrl and R: the keys of both players as they were. The screen turns green for a moment */
void ctl_reset_keys(void)
{
    if (!(key_state(SCAN_CTRL) & IS_HELD) || !key_pressed(SCAN_R)) return;
    for (int i = 0; i < KEYS_SIZE; i++) { V8(KEYS_1 + i) = V8(KEYS_1_FIRST + i); V8(KEYS_2 + i) = V8(KEYS_2_FIRST + i); }
    const uint8_t green = colour_0_green;
    colour_0_green = 0x3F;
    pal_show(0, 1);
    for (int i = 0; i < 10; i++) gfx_wait_retrace();
    colour_0_green = green;
    pal_show(0, 1);
    key_clear_all();
}

/* ---- what was pressed lately ---- */

/* The last 16 changes of each player's controls: how many ticks, and what was held */
typedef struct __attribute__((packed, may_alias)) { uint16_t time; uint8_t held, unused; } Entry;
typedef struct __attribute__((packed, may_alias)) {
    uint8_t place, size;                /* the entry it is at, and how many there are */
    uint16_t first;                     /* address of the entries */
    uint16_t at;                        /* and of the one it is at */
    uint16_t time;
    uint8_t held;
} Log;
enum { LOG_HEAD = 10, LOG_COUNT = 16 };
#define log_of(player) ((player) ? LOG_2 : LOG_1)
#define entry(at) ((Entry *)&V8(at))

void log_clear(uint16_t log, uint16_t entries)
{
    Log *l = (Log *)&V8(log);
    ctl_paused = 0xFF;                  /* the clock is not to add to it now */
    l->first = l->at = entries;
    l->place = 0;
    for (int i = 0; i < LOG_COUNT * 4; i++) V8(entries + i) = 0;
    ctl_paused = 0;
}

void log_clear_both(void)
{
    log_clear(LOG_1, LOG_1 + LOG_HEAD);
    log_clear(LOG_2, LOG_2 + LOG_HEAD);
}

void log_add(int player, uint8_t pressed)
{
    Log *l = (Log *)&V8(log_of(player));
    const uint8_t now = (pressed & CTL_BUTTONS) | written(pressed & CTL_DIRECTIONS), before = l->held;
    if (now != before) {
        entry(l->at)->held = before;
        entry(l->at)->time = l->time;
        l->place++;
        l->at += sizeof(Entry);
        if (l->place >= l->size) { l->place = 0; l->at = l->first; }
        l->held = now;
        l->time = 0;
    }
    l->time++;
    entry(l->at)->held = before;        /* the original's: after a change, the new entry has the old one's for a tick */
    entry(l->at)->time = l->time;
}

/* ---- joysticks ---- */

void stick_none(void) { joysticks = 0; }

void stick_centre(Stick *s)
{
    if (s->now & STICK_IS_OFF) return;
    s->centre_x = s->read_x;
    s->centre_y = s->read_y;
}

/* how far from the centre, up to plus or minus `reach` */
static int16_t stick_scale(uint16_t reading, int16_t centre, int16_t reach)
{
    int16_t off = reading - centre;
    if (!centre) return 0;              /* the original stops here: divide by zero */
    if (off > centre) off = centre;
    return off * reach / centre;
}

void stick_place(Stick *s)
{
    if (s->now & STICK_IS_OFF) return;
    s->x = stick_scale(s->read_x, s->centre_x, s->reach_x);
    s->y = stick_scale(s->read_y, s->centre_y, s->reach_y);
}

void stick_bits(Stick *s)
{
    if (s->now & STICK_IS_OFF) return;
    const int16_t dead = s->dead;
    const uint8_t down = ~inb(0x201) & s->buttons & 0xF0;
    uint8_t now = 0;
    if (s->x < -dead) now |= CTL_LEFT;
    if (s->x > dead) now |= CTL_RIGHT;
    if (s->y < -dead) now |= CTL_UP;
    if (s->y > dead) now |= CTL_DOWN;
    if (down & 0x50) now |= CTL_BUTTON | CTL_PUNCH;
    if (down & 0xA0) now |= CTL_BUTTON | CTL_KICK;
    s->now = now;
}

/* ---- special moves ---- */
/* A special move is a word of flags and a list of steps of 4 bytes, each with a time in ticks, how it is meant, and
 * what was held. All 0 ends it */
enum { STEP_LONGER = 1, STEP_AT_MOST = 2 };
#define STEP_ANY_OF 0x80                /* any of the bits will do */
#define SPECIAL_WITH_NEUTRAL 0x80       /* in the flags' high byte: moments when nothing is held count too */

static int step_done(const uint8_t *step, const Entry *e)
{
    const uint8_t want = step[2];
    uint8_t held = e->held;
    if (mirror_steps == 0xFF) held = (held & CTL_BUTTONS) | written_mirrored(held & CTL_DIRECTIONS);
    if (want & STEP_ANY_OF ? !(want & ~STEP_ANY_OF & held) : held != want) return 0;
    if (step[1] & STEP_LONGER) return e->time > step[0];
    if (!(step[1] & STEP_AT_MOST)) fatal(0x4EB4);       /* Invalid record header */
    return e->time <= step[0];
}

/* all of them, one after the other from this entry on */
static int steps_from(const uint8_t *step, uint16_t entries, int first)
{
    int i = first;
    for (;;) {
        const Entry *e = entry(entries) + i;
        if (skip_neutral == 0xFF && !e->held) {
            if ((int16_t)e->time > 6) return 0;
        } else {
            if (!step_done(step, e)) return 0;
            step += 4;
        }
        i = (i + 1) % LOG_COUNT;
        if (i == first) return 0;
        if (!step[0] && !step[1]) return 1;
    }
}

/* If it was done the log is cleared, so that it is not found again */
static int special_done(const uint8_t *special, uint16_t entries)
{
    skip_neutral = special[1] & SPECIAL_WITH_NEUTRAL ? 0 : 0xFF;
    special += 2;
    if (!special[0] && !special[1]) return 0;
    for (int first = 0; first < LOG_COUNT; first++) {
        if (!steps_from(special, entries, first)) continue;
        ctl_paused = 0xFF;
        for (int i = 0; i < LOG_COUNT * 4; i++) V8(entries + i) = 0;
        ctl_paused = 0;
        return 1;
    }
    return 0;
}

static uint16_t entries_of(int player) { return ((Log *)&V8(log_of(player)))->first; }

int ctl_pattern(const uint8_t *steps, int player) { return special_done(steps, entries_of(player)); }

/* specials: the addresses of 4, or 0 for none */
int ctl_find_special(int player, uint16_t specials)
{
    for (int i = 0; i < 4; i++) {
        const uint16_t special = V16(specials + i * 2);
        if (special && ctl_pattern(&V8(special), player)) return i;
    }
    return -1;
}
