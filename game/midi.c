/* midi.c - music and effects on an MT-32, by an MPU-401, and the reading of MIDI files for fm.c too */
#include "memory.h"
#include "sound.h"

/* ---- the MPU-401 ---- */
#define MPU_DATA 0x330
#define MPU_STATUS 0x331                /* and commands */
enum { NOT_READY = 0x40, NOTHING_TO_READ = 0x80, MPU_ACK = 0xFE, MPU_RESET = 0xFF, MPU_UART = 0x3F, MPU_SEND_SYSEX = 0xDF };
#define mpu_wait V16(0x51BF)            /* ticks still to come */
#define track_unused V8(0x51AB)
#define track_stopped V8(0x51AC)        /* FFh: the MPU-401 said so */

static void until_ready(void) { for (int i = 0; i < 0x10000 && inb(MPU_STATUS) & NOT_READY; i++) {} }

void midi_send(uint8_t v)
{
    until_ready();
    outb(MPU_DATA, v);
}

static void send3(uint8_t a, uint8_t b, uint8_t c) { midi_send(a); midi_send(b); midi_send(c); }

uint8_t midi_receive(void)
{
    for (int i = 0; i < 0x10000 && inb(MPU_STATUS) & NOTHING_TO_READ; i++) {}
    return inb(MPU_DATA);
}

/* and wait until it says it has it */
void midi_command(uint8_t v)
{
    until_ready();
    cli();
    outb(MPU_STATUS, v);
    for (;;) {
        int i = 0;
        while (inb(MPU_STATUS) & NOTHING_TO_READ) if (++i == 0x10000) return;
        const uint8_t answer = inb(MPU_DATA);
        sti();
        if (answer == MPU_ACK) return;
        midi_received(answer);
    }
}

// @lift A2F4 near junk ax dx flags
/* from now on what is sent goes straight on */
void midi_uart(void)
{
    while (inb(MPU_STATUS) & NOT_READY) {}
    cli();
    outb(MPU_STATUS, MPU_UART);
    sti();
}

// @lift A305 near junk ax dx flags
void midi_reset(void) { midi_command(MPU_RESET); }

/* ---- messages for the MT-32 ---- */
#define MT32_PARTS 0x5131               /* of 13 bytes, one for each part */
#define MT32_EFFECT_PART 0x5199
/* controllers */
enum { CONTROL = 0xB0, RESET_CONTROLLERS = 0x79, NOTES_OFF = 0x7B };

/* the bytes at message up to FFh, between a header and the check sum */
void mt32_message(uint16_t message)
{
    static const uint8_t header[5] = { 0xF0, 0x41, 0x10, 0x16, 0x12 };
    uint8_t sum = 0;
    midi_command(MPU_SEND_SYSEX);
    for (int i = 0; i < 5; i++) midi_send(header[i]);
    for (uint8_t v; (v = V8(message)) != 0xFF; message++) { sum += v; midi_send(v); }
    midi_send(0x80 - (sum & 0x7F));
    midi_send(0xF7);
}

// @lift A34B near junk ax bx dx si flags
void mt32_parts(void) { for (int i = 0; i < 8; i++) mt32_message(MT32_PARTS + i * 13); }

/* the effects have channels 1 and 9 */
// @lift 9E0E near junk ax dx flags
void midi_reset_1(void) { send3(CONTROL | 1, RESET_CONTROLLERS, 0); }

// @lift 9E1E near junk ax dx flags
/* the original leaves out the last byte */
void midi_quiet_1(void) { midi_send(CONTROL | 1); midi_send(NOTES_OFF); }

// @lift 9E29 near junk ax dx flags
void midi_reset_9(void) { send3(CONTROL | 9, RESET_CONTROLLERS, 0); }

// @lift 9E39 near junk ax dx flags
void midi_quiet_9(void) { send3(CONTROL | 9, NOTES_OFF, 0); }

// @lift 9E49 near junk ax cx dx flags
void midi_quiet_all(void)
{
    for (int i = 0; i < 10; i++) send3(CONTROL | i, RESET_CONTROLLERS, 0);
    for (int i = 0; i < 10; i++) send3(CONTROL | i, NOTES_OFF, 0);
}

// @lift A37C near junk ax cx dx flags
void midi_quiet_8(void) { for (int i = 0; i < 8; i++) send3(CONTROL | i, NOTES_OFF, 0); }

/* ---- MIDI files: one track, of times and events ---- */
#define track_size V16(0x51C5)
#define track_start V16(0x51C7)
#define track_tempo V16(0x51DC)         /* not used */
#define data_length_of(status) V8(0x5121 + ((status) >> 4))

uint16_t track_number(uint16_t seg, uint16_t *at)
{
    uint16_t n = 0;
    uint8_t b;
    do {
        b = M8(seg, (*at)++);
        n = n << 7 | (b & 0x7F);
    } while (b & 0x80);
    return n;
}

int track_meta(uint8_t kind, uint16_t *at)
{
    if (kind == 0x2F) return 1;
    const uint16_t n = track_number(track_seg, at);
    if (n) *at += kind == 0x51 ? 3 : n;                 /* 51h is the tempo, which is ignored */
    return 0;
}

/* a message of any length, up to F7h */
void midi_long(uint8_t first, uint16_t *at)
{
    midi_send(first);
    for (;;) {
        uint16_t n = track_number(track_seg, at);
        do {
            const uint8_t v = M8(track_seg, (*at)++);
            midi_send(v);
            if (v == 0xF7) return;
        } while (--n);
        *at += 2;
    }
}

// @lift A021 near junk ax cx dx si es flags
/* past the headers of the file at track_seg, track_at */
void track_headers(void)
{
    const uint16_t size = track_at + 18;
    track_size = M8(track_seg, size + 2) << 8 | M8(track_seg, size + 3);
    track_at = track_start = size + 4;
}

void track_begin(uint16_t seg, uint16_t at, uint16_t tempo)
{
    track_seg = seg;
    track_at = at;
    track_tempo = tempo;
    track_headers();
}

/* the song starts again when it is over */
uint16_t track_next(uint16_t at, int ended)
{
    if (ended || (uint16_t)(at - track_start) >= track_size) at = track_start;
    const uint16_t ticks = track_number(track_seg, &at);
    track_at = at;
    return ticks;
}

int track_other(uint16_t *at, int *ended)
{
    *ended = 0;
    *at = track_at;
    if (M8(track_seg, *at) < 0x80) return 0;            /* as the last one */
    const uint8_t first = M8(track_seg, (*at)++);
    if (first == 0xFF) {
        const uint8_t kind = M8(track_seg, (*at)++);
        *ended = track_meta(kind, at);
        return 1;
    }
    if (first >= 0xF0) { midi_long(first, at); return 1; }
    status_now = first;
    return 0;
}

void track_event(void)
{
    channel_now = status_now & 15;
    data_length = data_length_of(status_now);
}

/* ---- songs ---- */

uint16_t midi_play(void)
{
    uint16_t at;
    int ended;
    if (!track_other(&at, &ended)) {
        if (at != track_at) midi_send(status_now);
        track_event();
        uint16_t n = data_length;
        do midi_send(M8(track_seg, at++)); while (--n);
    }
    return track_next(at, ended);
}

void midi_song_begin(uint16_t seg, uint16_t at, uint16_t tempo)
{
    track_begin(seg, at, tempo);
    midi_uart();
    track_unused = 0;
    track_stopped = 0;
    mpu_wait = 0;
    at = track_at;
    track_number(seg, &at);
    track_at = at;
    song_wait = 1;
    song_playing = 0xFF;
}

void midi_song(uint8_t n)
{
    song_playing = 0;
    midi_song_begin(song_seg, 0, song_tempo(n));
}

// @lift A010 near junk ax cx dx flags
void midi_end(void)
{
    song_playing = 0;
    effects_from_midi = 0;
    midi_quiet_8();
    midi_reset();
}

/* ---- what the MPU-401 sends when it plays by itself. The game never lets it ---- */
#define MIDI_IN 0x51AD                  /* what it said */
#define received V16(0x51BD)            /* bytes after the first two */
#define TRACK_BUFFER 0x51C9

static void mpu_nothing_more(void) { midi_send(0); midi_send(0xFC); }

static void mpu_wait_more(uint16_t at, uint16_t ticks)
{
    track_at = at;
    mpu_wait = ticks - 0xF0;
    midi_send(0xF8);
}

static void mpu_send_data(uint16_t at, uint16_t n)
{
    if (n) do midi_send(M8(track_seg, at++)); while (--n);
    track_at = at;
    mpu_wait = 0;
}

static void mpu_wants_event(void)
{
    for (;;) {
        uint16_t at = track_at, ticks;
        if ((uint16_t)(at - track_start) >= track_size) { mpu_nothing_more(); return; }
        if ((int16_t)mpu_wait > 0) {
            ticks = mpu_wait;
            if ((int16_t)ticks >= 0xF0) { mpu_wait_more(at, ticks); return; }
            mpu_wait = 0;
        } else {
            ticks = track_number(track_seg, &at);
            if ((int16_t)ticks > 0xF0) { mpu_wait_more(at, ticks); return; }
        }
        if (M8(track_seg, at) != 0xFF) {
            midi_send(ticks);
            if (M8(track_seg, at) < 0x80) { mpu_send_data(at, data_length); return; }
        }
        const uint8_t first = M8(track_seg, at++);
        if (first == 0xFF) {
            const uint8_t kind = M8(track_seg, at++);
            const int ended = track_meta(kind, &at);
            track_at = at;
            if (ended) { mpu_nothing_more(); return; }
            continue;
        }
        if (first >= 0xF0) { midi_long(first, &at); mpu_send_data(at, 0); return; }
        midi_send(first);
        data_length = data_length_of(first);
        mpu_send_data(at, data_length);
        return;
    }
}

/* v came */
void midi_received(uint8_t v)
{
    uint16_t to = MIDI_IN;
    V8(to++) = v;
    received = 0;
    if (v == 0xFC) { track_stopped = 0xFF; return; }
    if (v > 0xF7) return;
    if (v >= 0xF0) {
        if (song_playing) { mpu_wants_event(); return; }
        uint16_t at = track_at;
        uint8_t n;
        if ((uint16_t)(at - TRACK_BUFFER) >= track_size || !(n = V8(at++))) { mpu_nothing_more(); return; }
        do midi_send(V8(at++)); while (--n);
        track_at = at;
        return;
    }
    v = midi_receive();
    V8(to++) = v;
    if (v > 0xEF) return;
    if (v > 0x7F) data_length = data_length_of(v);
    for (int n = v > 0x7F ? data_length : data_length - 1; n > 0; n--) { received++; V8(to++) = midi_receive(); }
}

/* ---- effects: all are in one MIDI file. Two could play at once, but the game starts only the first ---- */
#define EFFECTS_SONG MIT_RFX
typedef struct __attribute__((packed, may_alias)) { uint16_t at, repeats; } EffectPlace;
#define effect_place(n) ((EffectPlace *)&V8(0x5AFE + (n) * 4))
#define fx_busy V8(0x51DF)              /* 1: leave them alone */
#define fx_first V8(0x51E6)             /* 1: the second */
#define fx_on(i) V8((i) ? 0x51E7 : 0x51EC)
#define fx_at(i) V16((i) ? 0x51E8 : 0x51ED)
#define fx_wait(i) V16((i) ? 0x51EA : 0x51EF)
#define fx_status(i) V8((i) ? 0x51E0 : 0x51E3)
#define fx_length(i) V16((i) ? 0x51E1 : 0x51E4)
#define fx_repeats V16(0x50F3)          /* 1 */
#define fx_now V16(0x50F5)
#define track_beat V16(0x51F1)          /* not used */

void midi_effect(uint8_t n)
{
    const EffectPlace *place = effect_place(n & 0x3F);
    fx_now = n;
    track_start = place->at + 0x3B;
    fx_repeats = place->repeats;
    midi_reset_1();
    midi_quiet_all();
    fx_at(0) = place->at + 0x3B;
    fx_busy = 1;
    fx_on(0) = 1;
    fx_wait(0) = 0;
    fx_busy = 0;
}

/* send the event there */
void midi_effect_event(uint16_t *at)
{
    const int i = fx_first != 0;
    const uint8_t first = M8(song_seg, *at);
    if (first & 0x80) {
        fx_status(i) = first;
        fx_length(i) = data_length = data_length_of(first) + 1;
        ++*at;
    }
    midi_send(fx_status(i));
    for (uint16_t n = fx_length(i); --n;) midi_send(M8(song_seg, (*at)++));
}

/* 1 when it is over */
static int effect_tick(int i)
{
    if (!fx_on(i)) return 0;
    fx_first = i;
    if (!fx_wait(i)) {
        uint16_t at = fx_at(i), ticks;
        do {
            if (M8(song_seg, at) == 0xFF) return 1;
            midi_effect_event(&at);
            ticks = track_number(song_seg, &at);
        } while (!ticks);
        fx_at(i) = at;
        fx_wait(i) = ticks;
    }
    fx_wait(i)--;
    return 0;
}

uint16_t midi_effects_play(void)
{
    if (fx_busy == 1) return 1;
    if (effect_tick(1)) { midi_reset_9(); fx_on(1) = 0; }
    if (effect_tick(0)) {
        midi_reset_1();
        fx_on(0) = 0;
        if (fx_repeats == 1) midi_effect(fx_now);
    }
    return 1;
}

// @lift 9D47 near junk ax bx cx dx si flags
void midi_effects_begin(void)
{
    song_load(EFFECTS_SONG);
    effects_from_midi = 1;
    track_stopped = 0;
    track_unused = 0;
    mpu_wait = 0;
    for (int i = 0; i < 2; i++) { fx_at(i) = 0; fx_on(i) = 0; fx_wait(i) = 0; }
    track_beat = 0x60;
    track_tempo = 0x78;
    midi_uart();
    midi_reset_1();
    midi_quiet_1();
    midi_reset_9();
    mt32_message(MT32_EFFECT_PART);
    song_wait = 1;
    song_playing = 0xFF;
}

/* all of it */
void midi_silence(void)
{
    fx_on(1) = 0;
    fx_on(0) = 0;
    midi_reset_9();
    midi_reset_1();
    midi_quiet_1();
    midi_quiet_9();
    midi_end();
}
