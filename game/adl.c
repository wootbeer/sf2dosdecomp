/* adl.c - sound effects on an AdLib. In the original this is a driver of its own, in the data segment
 * at 1086h:0000: each of its ten channels runs a small program of notes and commands.
 *
 * Only what the game's 26 effects use is here. The driver can do more (drums, bends, arpeggios, fades). */
#include "memory.h"
#include "gme.h"
#include "sound.h"
#undef channel_now       /* the driver has its own */

#define fx_seg (uint16_t)(lift_code_seg + 0x1086)
#define X8(o) (eng_m.mem[LIN(fx_seg, (o))])
#define X16(o) (*(u16a *)&eng_m.mem[LIN(fx_seg, (o))])

/* the driver */
#define effect_table X16(0x22D)         /* offsets of the effects */
#define waiting(i) X16(0x24C + (i))     /* effects to start: only the low bytes, the words overlap */
#define wait_in X16(0x248)
#define wait_out X16(0x24A)
#define any_playing X8(0x208)           /* 1 */
#define length_now X8(0x204)            /* of the note: 0 for none, and the next begins with it */
#define channel_now X8(0x207)
#define slot_now X8(0x214)
#define slot_of(c) X8(0x50E + (c))      /* the first operator's register */
#define pitch_of(note) X16(0x517 + (note) * 2)
#define instrument(n) X16(0x15C3 + (n) * 2)

/* a channel, 67 bytes */
#define NO_HARDWARE 9                   /* the tenth only starts and stops others */
#define channel(c) X16(0x4FA + (c) * 2)
#define c_at(p) X16((p) + 3)            /* the next command */
#define c_wait(p) X8((p) + 5)           /* until the next note */
#define c_loops(p) X8((p) + 6)
#define c_octave(p) X8((p) + 7)
#define c_priority(p) X8((p) + 8)
#define c_slide_speed(p) X8((p) + 0x13)
#define c_slide_part(p) X8((p) + 0x14)
#define c_slide(p) X16((p) + 0x15)
#define c_wave(p) X16((p) + 0x17)       /* vibrato: added to the pitch each time */
#define c_wave_depth(p) X8((p) + 0x19)
#define c_wave_left(p) X8((p) + 0x1A)
#define c_wave_length(p) X8((p) + 0x1B)
#define c_wave_delay(p) X8((p) + 0x1C)
#define c_wave_speed(p) X8((p) + 0x1D)
#define c_wave_part(p) X8((p) + 0x1E)
#define c_wave_wait(p) X8((p) + 0x1F)
#define c_quieter(p) X8((p) + 0x20)
#define c_off_at_2(p) X8((p) + 0x21)
#define c_tempo(p) X8((p) + 0x25)       /* FFh is the fastest */
#define c_part(p) X8((p) + 0x26)
#define c_pitch_low(p) X8((p) + 0x27)
#define c_pitch_high(p) X8((p) + 0x28)  /* 20h: the note is on */
#define c_each_tick(p) X16((p) + 0x29)  /* one of these */
enum { TICK_NOTHING = 0x1416, TICK_VIBRATO = 0x1417, TICK_SLIDE = 0x1499 };
#define c_each_tick_2(p) X16((p) + 0x2B)
#define c_level_1(p) X8((p) + 0x2E)
#define c_level_2(p) X8((p) + 0x2F)
#define c_quieter_2(p) X8((p) + 0x30)
#define c_both_heard(p) X8((p) + 0x31)  /* the first operator is heard too */
#define c_off_at(p) X8((p) + 0x35)
#define c_note(p) X8((p) + 0x41)

/* the reads are to wait */
static void opl(uint8_t reg, uint8_t value)
{
    outb(0x388, reg);
    for (int i = 0; i < 4; i++) inb(0x388);
    outb(0x389, value);
    for (int i = 0; i < 23; i++) inb(0x388);
}

static void channel_clear(uint16_t p)
{
    for (int i = 3; i < 0x43; i++) X8(p + i) = 0;
    c_tempo(p) = 0xFF;
    c_priority(p) = 0;
    c_each_tick(p) = TICK_NOTHING;
    c_each_tick_2(p) = TICK_NOTHING;
    c_off_at(p) = 1;
}

static void reset(void)
{
    any_playing = 0;
    X16(0x210) = 0x1234;
    opl(0x01, 0x20);
    opl(0x08, 0);
    opl(0xBD, 0);
    X8(0x20B) = 0;
    for (int c = 9; c >= 0; c--) {
        if (c != NO_HARDWARE) { opl(0x40 + slot_of(c), 0x3F); opl(0x43 + slot_of(c), 0x3F); }
        channel_clear(channel(c));
    }
}

/* end what is left of the last effect at once */
static void silence(int c)
{
    const uint8_t slot = slot_of(c);
    opl(0x60 + slot, 0xFF);
    opl(0x63 + slot, 0xFF);
    opl(0x80 + slot, 0xFF);
    opl(0x83 + slot, 0xFF);
    opl(0xB0 + c, 0);
    opl(0xB0 + c, 0x20);
}

/* begin the effect n, unless its channel has one that matters more */
static void start(uint8_t n, int by_another)
{
    uint16_t at = X16(effect_table + n * 2);
    const int c = X8(at);
    const uint8_t priority = X8(at + 1);
    if (!by_another && !c) X8(0x20B) = 0;
    const uint16_t p = channel(c);
    if ((int8_t)priority < (int8_t)c_priority(p)) return;
    channel_clear(p);
    c_priority(p) = priority;
    c_at(p) = at + 2;
    c_tempo(p) = 0xFF;
    c_part(p) = 0xFF;
    c_wait(p) = 1;
    any_playing = 1;
    if (by_another || c != NO_HARDWARE) silence(c);
}

static uint8_t level(uint8_t v) { return v <= 0x3F ? v : v & 0x80 ? 0 : 0x3F; }
static uint8_t level_1(uint16_t p)
{
    uint8_t v = c_level_1(p) & 0x3F;
    if (c_both_heard(p)) v += c_quieter(p) + X8(p) + c_quieter_2(p);
    return level(v) | (c_level_1(p) & 0xC0);
}
static uint8_t level_2(uint16_t p)
{
    return level((c_level_2(p) & 0x3F) + c_quieter(p) + X8(p) + c_quieter_2(p)) | (c_level_2(p) & 0xC0);
}

static void set_instrument(uint16_t p, uint8_t n)
{
    static const uint8_t reg[4] = { 0x60, 0x63, 0x80, 0x83 };
    const uint8_t slot = slot_now;
    const uint16_t i = instrument(n);
    opl(0x20 + slot, X8(i));
    opl(0x23 + slot, X8(i + 1));
    opl(0xC0 + channel_now, X8(i + 2));
    c_both_heard(p) = X8(i + 2) & 1;
    opl(0xE0 + slot, X8(i + 3));
    opl(0xE3 + slot, X8(i + 4));
    c_level_1(p) = X8(i + 5);
    opl(0x40 + slot, level_1(p));
    c_level_2(p) = X8(i + 6);
    opl(0x43 + slot, level_2(p));
    for (int r = 0; r < 4; r++) opl(reg[r] + slot, X8(i + 7 + r));
}

static void send_pitch(uint16_t p)
{
    opl(0xA0 + channel_now, c_pitch_low(p));
    opl(0xB0 + channel_now, c_pitch_high(p));
}

/* note: the octave, and one of 12 */
static void set_note(uint16_t p, uint8_t note)
{
    c_note(p) = note;
    uint8_t octave = (note & 0xF0) + c_octave(p), n = note & 15;
    if (n >= 12) { n -= 12; octave += 0x10; }
    const uint16_t f = pitch_of(n);
    c_pitch_high(p) = (octave >> 2 & 0x1C) | f >> 8 | (c_pitch_high(p) & 0x20);
    c_pitch_low(p) = f;
    send_pitch(p);
}

static uint16_t pitch(uint16_t p) { return (c_pitch_low(p) | c_pitch_high(p) << 8) & 0x3FF; }

static void note_on(uint16_t p)
{
    c_pitch_high(p) |= 0x20;
    opl(0xB0 + channel_now, c_pitch_high(p));
    c_wave(p) = pitch(p) >> ((9 - c_wave_depth(p)) & 31) & 0xFF;
    c_wave_wait(p) = c_wave_delay(p);
}

static void note_off(uint16_t p)
{
    if (channel_now == NO_HARDWARE) return;
    c_pitch_high(p) &= ~0x20;
    opl(0xB0 + channel_now, c_pitch_high(p));
}

static void set_length(uint16_t p, uint8_t ticks) { length_now = ticks; c_wait(p) = ticks; }

static void stop_other(uint8_t c)
{
    const uint16_t p = channel(c);
    c_wait(p) = 0;
    c_priority(p) = 0;
    c_at(p) = 0;
}

/* run the channel's program up to a note or rest that lasts. 0: it is over */
static int run(uint16_t p)
{
    uint16_t at = c_at(p);
    for (;;) {
        const uint8_t what = X8(at), v = X8(at + 1);
        at += 2;
        if (what < 0x80) {
            set_note(p, what);
            note_on(p);
            set_length(p, v);
            if (length_now) { c_at(p) = at; return 1; }
            continue;
        }
        switch (what) {
        case 0x80: c_loops(p) = v; break;
        case 0x81: if (!--c_loops(p)) { at++; break; }  /* fall through */
        case 0x84: at = X16(at - 1); break;
        case 0x82: if (v != 0xFF) start(v, 1); break;
        case 0x83: c_off_at(p) = v; break;
        case 0x87: c_octave(p) = v; break;
        case 0x8E: stop_other(v); break;
        case 0x89:                                      /* a rest */
            set_length(p, v);
            c_at(p) = at;
            note_off(p);
            if (length_now) return 1;
            break;
        case 0x90: set_instrument(p, v); break;
        case 0x91:
            c_slide_speed(p) = v;
            c_slide(p) = X8(at) << 8 | X8(at + 1);
            at += 2;
            c_each_tick(p) = TICK_SLIDE;
            c_slide_part(p) = 0xFF;
            break;
        case 0x92: at--; c_each_tick(p) = TICK_NOTHING; c_slide(p) = 0; break;
        case 0x95:
            c_wave_speed(p) = v;
            c_wave_depth(p) = X8(at);
            c_wave_left(p) = X8(at + 1) + 1;
            c_wave_length(p) = X8(at + 1) << 1;
            c_wave_delay(p) = X8(at + 2);
            at += 3;
            c_each_tick(p) = TICK_VIBRATO;
            break;
        case 0x9E:
            c_quieter(p) = v;
            opl(0x43 + slot_of(channel_now), level_2(p));
            if (c_both_heard(p)) opl(0x40 + slot_of(channel_now), level_1(p));
            break;
        case 0xA0: case 0xA1:                           /* go on with the note, or play it again */
            set_length(p, v);
            if (what == 0xA1) note_on(p);
            c_at(p) = at;
            if (length_now) return 1;
            break;
        case 0xAB: c_quieter_2(p) = v; break;
        case 0xB3: {                                    /* stop another at once */
            if (!v) X8(0x20B) = 0;
            stop_other(v);
            X8(channel(v)) = 0;
            if (v == NO_HARDWARE) break;
            opl(0xC0 + v, 0);
            opl(0x43 + slot_of(v), 0x3F);
            opl(0x83 + slot_of(v), 0xFF);
            opl(0xB0 + v, 0);
            break; }
        case 0xBB: at--; break;
        case 0xC3: at--; X8(0x209) = 0; opl(0xBD, X8(0x213) & 0xC0); break;
        default:
            c_priority(p) = 0;
            c_at(p) = 0;
            note_off(p);
            return 0;
        }
    }
}

/* 1 when a part of a tick, added up, comes to a whole one */
static int whole(uint8_t *part, uint8_t speed) { *part += speed; return *part < speed; }

static void vibrato(uint16_t p)
{
    if (c_wave_wait(p)) { c_wave_wait(p)--; return; }
    if (!whole(&c_wave_part(p), c_wave_speed(p))) return;
    if (!--c_wave_left(p)) { c_wave(p) = -c_wave(p); c_wave_left(p) = c_wave_length(p); }
    const uint16_t f = pitch(p) + c_wave(p);
    c_pitch_low(p) = f;
    c_pitch_high(p) = (c_pitch_high(p) & 0xFC) | f >> 8;
    send_pitch(p);
}

static void slide(uint16_t p)
{
    if (!whole(&c_slide_part(p), c_slide_speed(p))) return;
    uint8_t octave = c_pitch_high(p) & 0x1C;
    uint16_t f = pitch(p) + c_slide(p);
    if ((int16_t)c_slide(p) >= 0) {
        if ((int16_t)f >= 0x2DE) { f >>= 1; if (!(f & 0x3FF)) f++; octave = (octave + 4) & 0x1C; }
    } else if ((int16_t)f <= 0x184) { f <<= 1; if (!(f & 0x3FF)) f--; octave = (octave - 4) & 0x1C; }
    f &= 0x3FF;
    c_pitch_low(p) = f;
    c_pitch_high(p) = f >> 8 | octave | (c_pitch_high(p) & 0x20);
    send_pitch(p);
}

static void play_channels(void)
{
    if (!any_playing) return;
    for (int c = 9; c >= 0; c--) {
        const uint16_t p = channel(c);
        channel_now = c;
        if (!c_wait(p)) continue;
        slot_now = slot_of(c);
        if (whole(&c_part(p), c_tempo(p))) {
            if (--c_wait(p)) {
                if (c_wait(p) == c_off_at_2(p)) note_off(p);
                if (c_wait(p) == c_off_at(p)) note_off(p);
            } else if (!run(p)) continue;
        }
        if (c_each_tick(p) == TICK_VIBRATO) vibrato(p);
        else if (c_each_tick(p) == TICK_SLIDE) slide(p);
    }
    channel_now = 0xFF;
}

// @lift fx:052F far junk ax bx cx dx flags
void adlib_fx_begin(void)
{
    effect_table = X16(0x15C1);
    reset();
    wait_out = 0;
    wait_in = 0;
}

void adlib_fx_end(void) { reset(); }

// @lift fx:055F far junk flags
/* 96 times a second */
void adlib_fx_tick(void)
{
    while (wait_out != wait_in) {
        start((uint8_t)waiting(wait_out), 0);
        wait_out = (wait_out + 1) & 15;
    }
    play_channels();
    if (whole(&X8(0x226), X8(0x20A)) && !--X8(0x225)) { X8(0x225) = X8(0x224); X8(0x227)++; }
}

/* A known difference. The original writes a word, whose high byte is whatever the caller had in ah. For the last place
 * that is the first byte of channel 0, which is added to its loudness: so each sixteenth effect may change how loud
 * that channel is from then on. Here it stays as the effects have it */
void adlib_fx_play(uint8_t n)
{
    waiting(wait_in) = n;
    wait_in = (wait_in + 1) & 15;
}
