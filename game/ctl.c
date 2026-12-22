/* ctl.c - keyboard, joysticks, and what each player presses */
#include "x86.h"
#include "six.h"
#include "boss.h"

/* ---- keys ---- */
#define any_key V8(0x1975)
#define KEY_ESC 0x01
#define KEY_ENTER 0x1C                  /* 16F0h */

// @lift 2EE6 near
/* NZ: a key was pressed since last asked */
void key_any(void)
{
    flags_logic(any_key);
    any_key = 0;
}

// @lift 2EF3 near
/* forget all keys */
void key_clear_all(void)
{
    cli();
    any_key = 0;
    for (int i = 0; i < 0x80; i++) key_state(i) = 0;
    sti();
    flags_logic(0);
}

static int take_key(int sc)
{
    int pressed = key_state(sc) & 1;
    key_state(sc) &= ~1;
    return pressed;
}

// @lift 2F11 near
/* NZ: the key with scan code al was pressed since last asked */
void key_pressed(void) { flags_logic(take_key(al)); }

// @lift 2F84 near
/* bx: the scan code of a pressed key. Carry: there is none */
void key_find(void)
{
    for (bx = 0; bx < 0x80; bx++)
        if (take_key(bx)) { flags_logic(bx); return; }
    bx = 0x16D4 + 0x80;
    al = 0;
    set_cf(1); set_zf(1);
}

// @lift 2F25 near
/* al: the character of a pressed key, or 0 and carry */
void key_char(void)
{
    uint16_t b = bx;
    key_find();
    if (!get_cf()) {
        int shifted = V8(0x1752) & 2;
        al = V8(0x1754 + bx + (shifted ? 0x80 : 0));
        set_cf(0); set_zf(0);
    }
    bx = b;
}

/* ---- the players' controls: records of 9 bytes at 2F0Ch and 2F15h ---- */
#define CTL_1 0x2F0C
#define CTL_2 0x2F15
#define ctl_now(c) V8((c) + 4)
#define ctl_state(c) V8((c) + 6)        /* 1: button newly pressed, 2: it is held, 8: ctl_now not read yet */
#define ctl_last(c) V8((c) + 7)
#define ctl_buttons(c) V8((c) + 8)
#define ctl_paused V8(0x3029)           /* FFh: the clock leaves the controls alone */

// @lift 4D3D near
/* forget what the controls di said */
void ctl_clear(void)
{
    ctl_state(di) &= ~3;
    flags_logic(ctl_state(di));
    ctl_last(di) = 0;
    ctl_buttons(di) = 0;
    ctl_now(di) = 0;
    six.pressed[di == CTL_2] = 0;
}

// @lift 4D29 near
/* forget both, and leave them alone until ctl_paused is cleared */
void ctl_stop(void)
{
    uint16_t d = di;
    ctl_paused = 0xFF;
    di = CTL_1; ctl_clear();
    di = CTL_2; ctl_clear();
    di = d;
}

// @lift 4D15 near
/* al: the directions either player presses */
void ctl_directions(void)
{
    al = (ctl_now(CTL_1) | ctl_now(CTL_2)) & 0xF;
    ctl_state(CTL_1) &= ~8;
    ctl_state(CTL_2) &= ~8;
    flags_logic(al);
}

// @lift 4D06 near
/* add ah to al if the button of the controls di was pressed since last asked */
void ctl_button(void)
{
    if (ctl_state(di) & 1) {
        ctl_state(di) &= ~1;
        al |= ah;
    }
    flags_logic(al);
}

// @lift 4CE2 near
/* al: who pressed a button, 1 and 2, and 80h for Esc */
void ctl_buttons_pressed(void)
{
    al = 0;
    if (take_key(KEY_ESC)) { key_clear_all(); al = 0x80; }
    ah = 1; di = CTL_1; ctl_button();
    ah = 2; di = CTL_2; ctl_button();
    flags_al();
}

// @lift 4CCA near
/* the same, and Enter counts as player 1's button */
void ctl_buttons_or_enter(void)
{
    ctl_buttons_pressed();
    if (al) return;
    if (take_key(KEY_ENTER)) al = 1;
    flags_al();
}

Six six;

/* six buttons (six.h): add what is held to al, as the game's two buttons */
static void six_read(void)
{
    const int n = di == CTL_2;
    const uint8_t now = six.now[n], new = now & ~six.last[n];
    six.last[n] = now;
    six.pressed[n] |= new;
    if (new) six.way[n] = al & 0xF;
    if (now & SIX_PUNCHES) al |= 0x30;
    if (now & SIX_KICKS) al |= 0x50;
    if (new & SIX_PUNCHES) ctl_last(di) &= ~0x30;       /* pressed again, even if another punch is held */
    if (new & SIX_KICKS) ctl_last(di) &= ~0x50;
}

// @lift 4DD5 near
/* read the controls di, which are of kind bx */
void ctl_read(void)
{
    call_asm(V16(0x2F37 + bx));         /* al: directions 0Fh, buttons 10h and 60h */
    if (six.on && bx) six_read();
    if (al & 0x10) ctl_state(di) |= 2;
    else if (ctl_state(di) & 2) ctl_state(di) = (ctl_state(di) & ~2) | 1;
    bh = al;
    bl = (ctl_last(di) ^ al) & al & 0xF0;       /* buttons newly down */
    ctl_last(di) = al;
    al = (al & 0xF) | bl;
    if (!(ctl_state(di) & 8)) {
        ctl_now(di) = al;
        ctl_state(di) |= 8;
    }
    flags_logic(al & 0x10);
    if (al & 0x10) {
        al &= 0xF0;
        ctl_buttons(di) |= al;
        flags_logic(ctl_buttons(di));
    }
}

// @lift 4DBD near
/* read both */
void ctl_read_both(void)
{
    flags_cmp(ctl_paused, 0xFF);
    if (ctl_paused == 0xFF) return;
    bx = V16(0x2F08); di = CTL_1; ctl_read();
    bx = V16(0x2F0A); di = CTL_2; ctl_read();
}

// @lift 4F15 near
/* kind 0 */
void ctl_none(void) { }

// @lift 4F16 near
/* no controls: nothing pressed */
void ctl_read_none(void)
{
    al = 0;
    flags_logic(0);
}

/* al: what the six keys at si say. Each is a scan code and its bits */
static void read_keys(void)
{
    al = 0;
    bh = 0;
    for (cx = 6; cx; cx--, si += 2) {
        bl = V8(si);
        key_state(bl) &= ~1;
        if (!(key_state(bl) & 2)) continue;
        if (V8(si + 1) & 0x60) al |= 0x10;
        al |= V8(si + 1);
    }
    set_cf(0); set_zf(0);
}

// @lift 4F19 near
void ctl_read_stick_1(void) { al = V8(0x16A7); }

// @lift 4F1D near
void ctl_read_stick_2(void) { al = V8(0x16BD); }

// @lift 4F21 near
void ctl_read_keys_1(void) { si = 0x2F1E; read_keys(); }

// @lift 4F26 near
void ctl_read_keys_2(void) { si = 0x2F2A; read_keys(); }

// @lift 4BE6 near
/* Carry: kind ax is a joystick (2 or 4) that is not there */
void ctl_missing(void)
{
    uint8_t there = V8(0x302B);
    int missing = (ax == 2 && !(there & 1)) || (ax == 4 && !(there & 2));
    set_cf(missing); set_zf(missing);
}

// @lift 4C04 near
/* give controls to the players in al, 1 and 2, and none to the others */
void ctl_assign(void)
{
    cx = al & 1 ? V16(0x2F08) : 0;
    dx = al & 2 ? V16(0x2F0A) : 0;
    V16(CTL_1) = cx;
    V16(CTL_2) = dx;
    flags_logic(al & 2);
}

/* ---- what was pressed lately, for special moves: records at 2F4Bh and 2F95h ---- */
#define LOG_1 0x2F4B
#define LOG_2 0x2F95
#define log_entry(l) V8(l)              /* which of its 16 it is at */
#define log_size(l) V8((l) + 1)
#define log_start(l) V16((l) + 2)
#define log_at(l) V16((l) + 4)          /* the entry: how long, then what */
#define log_time(l) V16((l) + 6)
#define log_what(l) V8((l) + 8)

// @lift 4C42 near
/* clear the log di, whose entries are at ax */
void log_clear(void)
{
    ctl_paused = 0xFF;
    log_start(di) = ax;
    log_at(di) = ax;
    log_entry(di) = 0;
    es = data_seg;
    for (int i = 0; i < 0x40; i++) SET8(es, ax + i, 0);
    di = ax + 0x40;
    al = 0;
    cx = 0;
    ctl_paused = 0;
    flags_logic(0);
}

// @lift 4C27 near
void log_clear_both(void)
{
    uint16_t a = ax, c = cx, d = di, e = es;
    ax = 0x2F55; di = LOG_1; log_clear();
    ax = 0x2F9F; di = LOG_2; log_clear();
    ax = a; cx = c; di = d; es = e;
}

// @lift 4D72 near
/* add what is pressed now (al) to the log di */
void log_add(void)
{
    bx = al & 0xF;
    al = (al & 0xF0) | V8(0x2FFF + bx); /* the directions, as the moves are written */
    ah = log_what(di);
    bx = log_at(di);
    if (al != ah) {
        V8(bx + 2) = ah;
        V16(bx) = log_time(di);
        cl = log_entry(di) + 1;
        if (cl < log_size(di)) bx += 4;
        else { cl = 0; bx = log_start(di); }
        log_entry(di) = cl;
        log_at(di) = bx;
        log_what(di) = al;
        log_time(di) = 0;
    }
    cx = ++log_time(di);
    V8(bx + 2) = ah;
    V16(bx) = cx;
    flags_logic(cx);
}

/* ---- joysticks: records at 16A4h and 16BAh ---- */
#define stick_off(s) (V8((s) + 3) & 0x80)

// @lift 2C2A near
/* no joysticks */
void stick_none(void) { V8(0x16D1) = 0; }

// @lift 2C30 near
/* where the stick si is now is its centre */
void stick_centre(void)
{
    flags_logic(stick_off(si));
    if (stick_off(si)) return;
    cx = V16(si + 0xA); dx = V16(si + 0xC);
    V16(si + 0x12) = cx; V16(si + 0x14) = dx;
}

/* a reading, as a distance from the centre up to plus or minus `range`; the remainder in dx */
static int16_t stick_scale(uint16_t reading, uint16_t range)
{
    int16_t d = reading - bp, c = bp;
    if (!c) return 0;                   /* the original stops here: divide by zero */
    flags_cmp(d, c);
    if (d > c) d = c;
    int32_t p = d * (int16_t)range;
    set_cf(p != (int16_t)p);
    dx = p % c;
    return p / c;
}

// @lift 2D39 near
/* work out the stick si's place from its readings */
void stick_place(void)
{
    flags_logic(stick_off(si));
    if (stick_off(si)) return;
    bp = V16(si + 0x12);
    cx = stick_scale(V16(si + 0xA), V16(si + 4));
    bp = V16(si + 0x14);
    ax = stick_scale(V16(si + 0xC), V16(si + 6));
    V16(si + 0xE) = cx;
    V16(si + 0x10) = ax;
}

/* -1, 0 or 1: which side of the dead zone bp a place is on */
static int side(int16_t place)
{
    cx = bp;
    int16_t v = place + cx;
    if (v >= 0) {
        cx <<= 1;
        v -= cx;
        if (v < 0) return 0;
    }
    return v < 0 ? -1 : v > 0;
}

// @lift 2D6E near
/* the stick si's place and buttons, as the bits all controls give */
void stick_bits(void)
{
    static const uint8_t across[] = { 4, 0, 8 }, down[] = { 1, 0, 2 };
    bl = V8(si + 3);
    flags_logic(bl & 0x80);
    if (bl & 0x80) return;
    bp = V16(si + 8);
    bl = across[side(V16(si + 0xE)) + 1];
    bl |= down[side(V16(si + 0x10)) + 1];
    dx = 0x201;
    ah = V8(si) & 0xF0;
    al = ~inb(dx) & ah;
    if (al & 0x50) bl |= 0x30;
    if (al & 0xA0) bl |= 0x50;
    flags_logic(al & 0xA0);
    V8(si + 3) = bl;
}

/* ---- special moves ---- */
/* The last 16 changes of each player's controls are kept: how long, and what (4 bytes each). A
 * special move is a list of steps, each with a time (more than with 100h, up to with
 * 200h) and what was pressed. With 80h any of the bits will do */
#define LOG_1 0x2F4B
#define LOG_2 0x2F95
#define skip_neutral V8(0x3028)
#define mirror_steps V8(0x3027)

static int step_done(const uint8_t *step, uint16_t entry)
{
    uint8_t want = step[2], was = V8(entry + 2);
    if (mirror_steps == 0xFF) was = (was & 0xF0) | V8(0x2FEF + (was & 0xF));
    if (want & 0x80 ? !(want & 0x7F & was) : was != want) return 0;
    uint16_t held = V16(entry), limit = step[0];
    if (step[1] & 1) return held > limit;
    if (!(step[1] & 2)) fatal(0x4EB4);
    return held <= limit;
}

static int steps_from(const uint8_t *step, uint16_t log, uint16_t first)
{
    uint16_t at = first;
    for (;;) {
        if (skip_neutral == 0xFF && !V8(log + at + 2)) {
            if ((int16_t)V16(log + at) > 6) return 0;
        } else {
            if (!step_done(step, log + at)) return 0;
            step += 4;
        }
        at = (at + 4) & 0x3C;
        if (at == first) return 0;
        if (!step[0] && !step[1]) return 1;
    }
}

/* one special move, a word of flags and its steps, on the log of 16 changes. It is cleared if it was done */
static int special_done(const uint8_t *special, uint16_t log)
{
    skip_neutral = special[1] & 0x80 ? 0 : 0xFF;
    special += 2;
    if (!special[0] && !special[1]) return 0;
    for (uint16_t first = 0; first < 0x40; first += 4) {
        if (!steps_from(special, log, first)) continue;
        V8(0x3029) = 0xFF;              /* the clock is not to add to it now */
        for (int i = 0; i < 0x40; i++) V8(log + i) = 0;
        V8(0x3029) = 0;
        return 1;
    }
    return 0;
}

int ctl_pattern(const uint8_t *steps, int n) { return special_done(steps, V16((n ? LOG_2 : LOG_1) + 2)); }

// @lift 4E1B near junk ax bx dx si di es zf
/* Did player ah (0 or 1) just do one of the 4 special moves at si? Carry: yes, number cl */
void ctl_find_special(void)
{
    const uint16_t log = V16((ah ? LOG_2 : LOG_1) + 2);
    for (cx = 4; cx; cx--, si += 2) {
        uint16_t special = V16(si);
        if (!special) continue;
        if (!special_done(&V8(special), log)) continue;
        cl = 4 - cl;
        set_cf(1);
        return;
    }
    set_cf(0);
}

// @lift 4B65 near junk ax bx cx dx flags
/* which controls the players have. Carry: they were loaded. If those have a joystick that is not
 * there, the joysticks there are, and keys */
void ctl_defaults(void)
{
    const int loaded = get_cf(), one = V8(0x16D1) & 1, two = V8(0x16D1) & 2;
    V8(0x302B) = 0xC | (one ? 1 : 0) | (two ? 2 : 0);
    if (loaded) {
        ax = V16(0x2F08); ctl_missing();
        if (!get_cf()) { ax = V16(0x2F0A); ctl_missing(); }
        if (!get_cf()) return;
    }
    uint16_t kind_1 = 6, kind_2 = 8;
    uint8_t two_buttons_1 = 0, two_buttons_2 = 0;       /* a joystick with two */
    if (one && two) { kind_1 = 2; kind_2 = 4; two_buttons_1 = two_buttons_2 = 4; }
    else if (one) { kind_1 = 2; two_buttons_1 = 4; }
    else if (two) { kind_1 = 4; two_buttons_2 = 4; }    /* the original's mistake: it is player 1's */
    V16(0x2F08) = kind_1;
    V16(0x2F0A) = kind_2;
    V8(0x2F12) |= two_buttons_1; V16(0x2F0E) = kind_1;
    V8(0x2F1B) |= two_buttons_2; V16(0x2F17) = kind_2;
}

#define KEY_CTRL 0x1D
#define KEY_R 0x13

// @lift 4C64 near junk flags
/* Ctrl and R: the keys of both players as they were. The screen turns green for a moment */
void ctl_reset_keys(void)
{
    if (!(key_state(KEY_CTRL) & 2) || !take_key(KEY_R)) return;
    Cpu keep = cpu;
    for (int i = 0; i < 12; i++) { V8(0x2F1E + i) = V8(0x300F + i); V8(0x2F2A + i) = V8(0x301B + i); }
    const uint8_t green = V8(0xF47);
    V8(0xF47) = 0x3F;
    bx = 0; cx = 1; pal_show();
    for (int i = 0; i < 10; i++) gfx_wait_retrace();
    V8(0xF47) = green;
    bx = 0; cx = 1; pal_show();
    cpu = keep;
    key_clear_all();
}
