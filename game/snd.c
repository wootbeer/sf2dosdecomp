/* snd.c - music and sound effects, on an MT-32, an AdLib, a Sound Blaster or the PC's speaker */
#include "x86.h"

#define MT32_PARTS 0x5131               /* messages of 13 bytes, one for each part */
#define MT32_EFFECT_PART 0x5199
#define MIDI_IN 0x51AD                  /* what the MPU-401 said */
#define TRACK_BUFFER 0x51C9
#define DRIVER_NAME 0x50E2              /* SBDRIVER.DRV */
#define TEXT_PRESS_S 0x50A7
#define TEXT_PRESS_M 0x50C4
#define OPERATORS 0x5A98                /* the two of each voice */
#define OPERATORS_DRUMS 0x5AAA
#define DRUM_SOUNDS 0x5518
#define PLAIN_SOUND 0x54FC

/* tables, by number of the song or the effect */
#define song_file(n) V16(0x5AC2 + (n) * 2)      /* resources */
#define speaker_song(n) V16(0x4F32 + (n) * 2)   /* where in PCMUS */
#define speaker_effect(n) V16(0x4FEC + (n) * 2)
#define speaker_test_effect(n) V16(0x5028 + (n) * 2)    /* as the options number them */
#define mt32_effect(n) V8(0x4FCE + (n))
#define sample_size(n) V16(0x4F92 + (n) * 2)
#define FX_PLACES 0x5AFE                /* where the MT-32's effects are in their song: 4 bytes: place, if it repeats */
/* for the AdLib: tables of each song, and where they go */
#define SONG_COUNTS 0x5BCF
#define SONG_VOICES 0x5BDB
#define SONG_INSTRUMENTS 0x5BE7
#define SONG_TRANSPOSE 0x5BF3
#define song_has_drums(n) V8(0x5BFF + (n))
#define VOICE_COUNTS 0x521F             /* voices_of */
#define VOICES 0x5227                   /* voice_of */
#define TRANSPOSE 0x5247
#define drum_voice(note) V8(0x525F + (uint8_t)((note) - 0x23))
/* and its notes: 16 steps for each semitone */
#define bend_range V16(0x5275)
#define note_pitch(semitone, at) V16(0x528B + (semitone) * 32 + ((at) * 2 & 0x1F))
#define octave_of(note) V8(0x540B + (note))
#define semitone_of(note) V8(0x546B + (note))
#define operator_slot(n) V8(0x54CB + (n))
#define deep_tremolo V8(0x5277)
#define deep_vibrato V8(0x5278)
#define keyboard_split V8(0x5279)
#define voice_now V8(0x527B)
#define pitch_note V8(0x527C)           /* what opl_pitch was asked for */
#define pitch_bend V16(0x527D)
#define pitch_on V8(0x527F)

#define driver_file V16(0x4F50)
#define swap_string V16(0x4F3E)
#define track_unused V8(0x51AB)
#define track_stopped V8(0x51AC)        /* FFh: the MPU-401 said so */
#define track_beat V16(0x51F1)
#define effects_from_midi V8(0x51DE)    /* 1: the ticks are for the MT-32's effects */
#define notes_played(channel) V16(0x50FF + (channel) * 2)
#define opl_unused V8(0x50F0)
#define mpu_wait V16(0x51BF)            /* ticks still to come */
#include "fight.h"
#include "gme.h"

void regs_sound_begin(void), sound_effects_end(void), midi_received(void);

/* the cards, times 2: Sound Blaster has its effects with AdLib music. The last has them with an MT-32 */
enum { NO_SOUND = 0, MT32 = 2, ADLIB = 4, SOUND_BLASTER = 6, SPEAKER = 8, MT32_AND_SB = 10 };
#define with_opl V8(0x50EF)             /* the music goes to an AdLib and not to MIDI */

#define song_loaded V8(0x5045)          /* FFh */
#define song_res V16(0x4F40)
#define song_seg V16(0x4F42)
#define song_playing V8(0x51AA)         /* FFh */
#define EFFECTS_SONG MIT_RFX             /* all effects for the MT-32 are in one MIDI file */

/* the Sound Blaster's driver, SBDRIVER.DRV: a far call with bx: 3 begin, 6 play es:di, 8 stop, 9 end */
#define DRIVER 0x9CD2                   /* its address, in the code segment */
#define sample_buffer V16(0x4F52)
#define sample_playing V8(0x50E1)       /* FFh */
#define SAMPLE_MOST 0x2400
#define SAMPLES 0x4F54                  /* resources */
static void driver(uint16_t what) { bx = what; call_far(M16(lift_code_seg, DRIVER + 2), M16(lift_code_seg, DRIVER), 0); }

void adlib_fx_begin(void), adlib_fx_end(void), adlib_fx_tick(void), adlib_fx_play(void);

/* ---- the PC's speaker: words, a pitch (0 for none, FFFFh at the end) and how long ---- */
#define speaker_at V16(0x4F26)          /* FFFFh: nothing */
#define speaker_start V16(0x4F28)
#define speaker_left V16(0x4F2C)
#define speaker_off V8(0x4F2E)          /* port 61h as it was */
#define speaker_once V8(0x5041)         /* FFh: an effect. Music starts again */

// @lift 9BF5 near junk ax flags
void song_free(void)
{
    const uint16_t s = si;
    si = song_res;
    regs_res_remove();
    song_loaded = 0;
    si = s;
}

// @lift 9BC6 near junk flags
/* read the song si in DOS memory, and let go of the last one */
void song_load(void)
{
    if (song_loaded == 0xFF) song_free();
    const uint16_t e = es;
    mem_keep_choice();
    mem_dos_only();
    song_res = si;
    regs_res_load();
    regs_res_keep();
    regs_res_open();
    song_seg = es;
    regs_res_close();
    mem_choice_back();
    song_loaded = 0xFF;
    es = e;
}

static void speaker_play(uint16_t song, uint8_t effect)
{
    speaker_at = 0xFFFF;
    if (effect) speaker_once = 0xFF;
    si = song;
    song_load();
    speaker_at = 0;
    speaker_start = 0;
    if (!effect) speaker_once = 0;
}

// @lift 9CBF near junk ax flags
void speaker_pitch(void)
{
    outb(0x43, 0xB6);
    outb(0x42, bl);
    outb(0x42, bh);
    outb(0x61, inb(0x61) | 3);
}

// @lift 9C51 near junk ax bx cx dx si es flags
/* fifty times a second */
void speaker_tick(void)
{
    if (sound_now != SPEAKER) return;
    if (speaker_left) { speaker_left--; return; }
    uint16_t at = speaker_at;
    if (at == 0xFFFF) return;
    while (M16(song_seg, at) == 0xFFFF) {
        if (speaker_once == 0xFF) { outb(0x61, speaker_off); return; }
        at = speaker_start;
    }
    bx = M16(song_seg, at);
    if (!bx) outb(0x61, speaker_off);
    speaker_left = M16(song_seg, at + 2);
    speaker_at = at + 4;
    if (bx) speaker_pitch();
}

// @lift 9C45 near junk ax flags
void speaker_stop(void) { speaker_at = 0xFFFF; outb(0x61, speaker_off); }

// @lift 99D4 near junk ax flags
void speaker_end(void) { speaker_stop(); }

/* ---- MIDI, to an MT-32 on an MPU-401 ---- */
#define MPU_DATA 0x330
#define MPU_STATUS 0x331                /* and commands. 40h: not ready to be sent to, 80h: nothing to read */

// @lift A2CE near junk dx flags
/* send al */
void midi_send(void)
{
    for (int i = 0; i < 0x10000 && inb(MPU_STATUS) & 0x40; i++) {}
    outb(MPU_DATA, al);
    dx = MPU_DATA;
}

static void send(uint8_t v) { al = v; midi_send(); }
static void send3(uint8_t a, uint8_t b, uint8_t c) { send(a); send(b); send(c); }

// @lift A2E2 near junk dx flags
void midi_receive(void)
{
    for (int i = 0; i < 0x10000 && inb(MPU_STATUS) & 0x80; i++) {}
    dx = MPU_DATA;
    al = inb(MPU_DATA);
}

// @lift A29C near junk ax dx flags
/* the command al to the MPU-401, until it says it has it */
void midi_command(void)
{
    const uint16_t c = cx;
    for (int i = 0; i < 0x10000 && inb(MPU_STATUS) & 0x40; i++) {}
    cli();
    outb(MPU_STATUS, al);
    for (;;) {
        int i = 0;
        while (inb(MPU_STATUS) & 0x80) if (++i == 0x10000) { cx = c; return; }
        al = inb(MPU_DATA);
        sti();
        if (al == 0xFE) break;
        midi_received();
    }
    cx = c;
}

// @lift A2F4 near junk ax dx flags
/* from now on what is sent goes straight on */
void midi_uart(void)
{
    while (inb(MPU_STATUS) & 0x40) {}
    cli();
    outb(MPU_STATUS, 0x3F);
    sti();
}

// @lift A305 near junk ax dx flags
void midi_reset(void) { al = 0xFF; midi_command(); }

// @lift A30B near junk ax bx dx si flags
/* a message for the MT-32: the bytes at si up to FFh, between its header and the check sum */
void mt32_message(void)
{
    al = 0xDF; midi_command();
    send(0xF0); send(0x41); send(0x10); send(0x16); send(0x12);
    uint8_t sum = 0;
    while ((al = M8(ds, si++)) != 0xFF) { sum += al; midi_send(); }
    send(0x80 - (sum & 0x7F));
    send(0xF7);
}

// @lift A34B near junk ax bx dx si flags
/* the eight parts */
void mt32_parts(void) { for (int i = 0; i < 8; i++) { si = MT32_PARTS + i * 13; mt32_message(); } }

/* the effects have channels 1 and 9 */
// @lift 9E0E near junk ax dx flags
void midi_reset_1(void) { send3(0xB1, 0x79, 0); }

// @lift 9E1E near junk ax dx flags
void midi_quiet_1(void) { send(0xB1); send(0x7B); }     /* the original leaves out the last byte */

// @lift 9E29 near junk ax dx flags
void midi_reset_9(void) { send3(0xB9, 0x79, 0); }

// @lift 9E39 near junk ax dx flags
void midi_quiet_9(void) { send3(0xB9, 0x7B, 0); }

// @lift 9E49 near junk ax dx flags
/* ten channels */
void midi_quiet_all(void)
{
    for (int i = 0; i < 10; i++) send3(0xB0 + i, 0x79, 0);
    for (int i = 0; i < 10; i++) send3(0xB0 + i, 0x7B, 0);
}

// @lift A37C near junk ax cx dx flags
void midi_quiet_8(void) { for (int i = 0; i < 8; i++) send3(0xB0 | i, 0x7B, 0); }

/* ---- MIDI files: one track, of times and events ---- */
#define track_seg V16(0x51C1)
#define track_at V16(0x51C3)            /* the next event */
#define track_size V16(0x51C5)
#define track_start V16(0x51C7)
#define track_tempo V16(0x51DC)         /* not used */
#define status_now V8(0x50FD)           /* the last event's first byte, for those that leave it out */
#define channel_now V8(0x50FE)
#define data_length V16(0x511F)
#define data_length_of(status) V8(0x5121 + ((status) >> 4))
#define song_tempo(n) V8(0x5B46 + (n))

// @lift A229 near junk bx cx dx flags
/* ax: the number at es:si, 7 bits in each byte */
void midi_number(void)
{
    uint8_t b;
    dx = 0;
    do {
        b = M8(es, si++);
        dx = dx << 7 | (b & 0x7F);
    } while (b & 0x80);
    ax = dx;
}

// @lift A244 near junk bx cx dx flags
/* what FFh and al begin. ax: FFFFh at the end of the track, else 0 */
void midi_meta(void)
{
    if (al == 0x2F) { ax = 0xFFFF; return; }
    const int tempo = al == 0x51;
    midi_number();
    if (ax) si += tempo ? 3 : ax;       /* the tempo is ignored */
    ax = 0;
}

// @lift A27C near junk ax bx dx flags
/* a message that begins with al, up to F7h */
void midi_long(void)
{
    const uint16_t c = cx;
    midi_send();
    for (;;) {
        midi_number();
        uint16_t n = ax;
        do {
            al = M8(es, si);
            if (al == 0xF7) { si++; midi_send(); cx = c; return; }
            midi_send();
            si++;
        } while (--n);
        si += 2;
    }
}

// @lift A021 near junk ax cx dx flags
/* past the headers of the file at track_seg, track_at */
void track_begin(void)
{
    es = track_seg;
    si = track_at + 18;
    track_size = M8(es, si + 2) << 8 | M8(es, si + 3);
    si += 4;
    track_at = si;
    track_start = si;
}

/* the song starts again when it is over. ax: ticks to the next event */
static void track_next(int ended)
{
    if (ended || (uint16_t)(si - track_start) >= track_size) si = track_start;
    midi_number();
    track_at = si;
}

/* What is at the track's place, if it has a first byte: 0 when an event with a channel follows (in
 * status_now), else it is done. *ended: that was the end */
static int track_other(int *ended)
{
    *ended = 0;
    es = track_seg;
    si = track_at;
    if (M8(es, si) < 0x80) return 0;
    al = M8(es, si++);
    if (al == 0xFF) { al = M8(es, si++); midi_meta(); *ended = ax != 0; return 1; }
    if (al >= 0xF0) { midi_long(); return 1; }
    status_now = al;
    return 0;
}

static void track_event(void)
{
    channel_now = status_now & 15;
    data_length = data_length_of(status_now);
}

// @lift A06B near junk bx cx dx si es flags
void midi_play(void)
{
    int ended;
    if (!track_other(&ended)) {
        if (si != track_at) { al = status_now; midi_send(); }
        track_event();
        uint16_t n = data_length;
        do send(M8(es, si++)); while (--n);
    }
    track_next(ended);
}

// @lift 9FD8 near junk ax bx cx dx si es flags
/* the song at es:si, with the tempo ax */
void midi_song_begin(void)
{
    track_seg = es;
    track_at = si;
    track_tempo = ax;
    track_begin();
    midi_uart();
    track_unused = 0;
    track_stopped = 0;
    mpu_wait = 0;
    si = track_at;
    midi_number();
    track_at = si;
    song_wait = 1;
    song_playing = 0xFF;
}

#define song_midi V8(0x50F1)            /* the song */
#define song_opl V8(0x50F2)             /* and 15 more */

// @lift 9FB8 near junk ax bx cx dx si es flags
void midi_song(void)
{
    song_playing = 0;
    es = song_seg;
    si = 0;
    ax = song_tempo(song_midi);
    midi_song_begin();
}

// @lift A010 near junk ax cx dx flags
void midi_end(void)
{
    song_playing = 0;
    effects_from_midi = 0;
    midi_quiet_8();
    midi_reset();
}

// @lift 9F82 near junk ax cx dx flags
void midi_end_2(void) { midi_end(); }

/* ---- what the MPU-401 sends when it plays by itself. The game never lets it ---- */
#define received V16(0x51BD)            /* bytes after the first two */

static void mpu_nothing_more(void) { send(0); send(0xFC); }

static void mpu_wait_more(void)
{
    track_at = si;
    mpu_wait = ax - 0xF0;
    send(0xF8);
}

static void mpu_send_data(uint16_t n)
{
    if (n) do send(M8(es, si++)); while (--n);
    track_at = si;
    mpu_wait = 0;
}

static void mpu_wants_event(void)
{
    for (;;) {
        es = track_seg;
        si = track_at;
        if ((uint16_t)(si - track_start) >= track_size) { mpu_nothing_more(); return; }
        if ((int16_t)mpu_wait > 0) {
            ax = mpu_wait;
            if ((int16_t)ax >= 0xF0) { mpu_wait_more(); return; }
            mpu_wait = 0;
        } else {
            midi_number();
            if ((int16_t)ax > 0xF0) { mpu_wait_more(); return; }
        }
        if (M8(es, si) != 0xFF) {
            midi_send();
            if (M8(es, si) < 0x80) { mpu_send_data(data_length); return; }
        }
        al = M8(es, si++);
        if (al == 0xFF) {
            al = M8(es, si++);
            midi_meta();
            track_at = si;
            if (ax) { mpu_nothing_more(); return; }
            continue;
        }
        if (al >= 0xF0) { midi_long(); mpu_send_data(0); return; }
        const uint8_t status = al;
        midi_send();
        data_length = data_length_of(status);
        mpu_send_data(data_length);
        return;
    }
}

// @lift A0E7 near junk ax bx cx dx si di es flags
/* al came */
void midi_received(void)
{
    di = MIDI_IN;
    SET8(es, di++, al);
    received = 0;
    if (al == 0xFC) { track_stopped = 0xFF; return; }
    if (al > 0xF7) return;
    if (al >= 0xF0) {
        if (song_playing) { mpu_wants_event(); return; }
        si = track_at;
        if ((uint16_t)(si - TRACK_BUFFER) >= track_size || !(cx = M8(ds, si++))) { mpu_nothing_more(); return; }
        do send(M8(ds, si++)); while (--cx);
        track_at = si;
        return;
    }
    midi_receive();
    SET8(es, di++, al);
    if (al > 0xEF) return;
    if (al <= 0x7F) cx = data_length - 1;
    else data_length = cx = data_length_of(al);
    for (; (int16_t)cx > 0; cx--) { received++; midi_receive(); SET8(es, di++, al); }
}

/* ---- effects on the MT-32: two at once, but the game starts only the second ---- */
#define fx_busy V8(0x51DF)              /* 1: leave them alone */
#define fx_first V8(0x51E6)             /* 1: the first */
#define fx_on(i) V8((i) ? 0x51E7 : 0x51EC)
#define fx_at(i) V16((i) ? 0x51E8 : 0x51ED)
#define fx_wait(i) V16((i) ? 0x51EA : 0x51EF)
#define fx_status(i) V8((i) ? 0x51E0 : 0x51E3)
#define fx_length(i) V16((i) ? 0x51E1 : 0x51E4)
#define fx_repeats V16(0x50F3)          /* 1 */
#define fx_now V16(0x50F5)
#define fx_place(n) V16(0x5AFE + (n) * 4)       /* in the file, and if it repeats */

// @lift 9DAF near junk ax bx dx flags
/* start the effect al */
void midi_effect(void)
{
    fx_now = ax;
    const uint8_t n = al * 4;
    const uint16_t at = V16(FX_PLACES + n) + 0x3B;
    track_start = at;
    fx_repeats = V16(FX_PLACES + n + 2);
    midi_reset_1();
    midi_quiet_all();
    fx_at(0) = at;
    fx_busy = 1;
    fx_on(0) = 1;
    fx_wait(0) = 0;
    fx_busy = 0;
}

// @lift 9F1B near junk ax bx cx dx flags
/* send the event at es:si */
void midi_effect_event(void)
{
    const int i = fx_first != 0;
    uint16_t n;
    al = M8(es, si);
    if (al & 0x80) {
        fx_status(i) = al;
        n = data_length_of(al) + 1;
        data_length = n;
        fx_length(i) = n;
        si++;
    } else {
        al = fx_status(i);
        n = fx_length(i);
    }
    for (;;) {
        midi_send();
        if (!--n) break;
        al = M8(es, si++);
    }
}

// @lift 9F17 near junk ax bx cx dx flags
void midi_effect_event_2(void) { midi_effect_event(); }

/* 1 when it is over */
static int effect_tick(int i)
{
    if (!fx_on(i)) return 0;
    fx_first = i;
    si = fx_at(i);
    if (!fx_wait(i)) {
        do {
            if (M8(es, si) == 0xFF) return 1;
            midi_effect_event();
            midi_number();
        } while (!ax);
        fx_at(i) = si;
        fx_wait(i) = ax;
    }
    fx_wait(i)--;
    return 0;
}

// @lift 9E78 near junk bx cx dx si es flags
/* ax: 1, to be called at each tick */
void midi_effects_play(void)
{
    if (fx_busy != 1) {
        es = song_seg;
        if (effect_tick(1)) { midi_reset_9(); fx_on(1) = 0; }
        if (effect_tick(0)) {
            midi_reset_1();
            fx_on(0) = 0;
            if (fx_repeats == 1) { ax = fx_now; midi_effect(); }
        }
    }
    ax = 1;
}

// @lift 9D47 near junk ax bx cx dx si flags
void midi_effects_begin(void)
{
    si = EFFECTS_SONG;
    song_load();
    effects_from_midi = 1;                     /* the ticks are for effects */
    track_stopped = 0;
    track_unused = 0;
    mpu_wait = 0;
    fx_at(1) = 0; fx_at(0) = 0;
    fx_on(1) = 0; fx_on(0) = 0;
    fx_wait(1) = 0; fx_wait(0) = 0;
    track_beat = 0x60;
    track_tempo = 0x78;
    midi_uart();
    midi_reset_1();
    midi_quiet_1();
    midi_reset_9();
    si = MT32_EFFECT_PART;
    mt32_message();
    song_wait = 1;
    song_playing = 0xFF;
}

/* ---- an AdLib ---- */
/* what a song needs, by its number */
#define opl_song V16(0x5AC0)
#define voices_of(channel) V8(0x521F + (channel))       /* how many */
#define voice_of(channel, i) V8(0x5227 + (channel) * 8 + (i))
#define transpose(voice) V8(0x5247 + (voice))
#define SONG_SOUNDS 0x5250                              /* a sound for each voice */
#define sound_data(n) V16(0x5570 + (n) * 2)             /* 28 bytes: 14 for each operator */
#define with_drums V8(0x527A)           /* voices 6 to 10 are drums */
/* the voices */
#define v_note(v) V8(0x51F3 + (v))
#define v_since(v) V16(0x51FE + (v) * 2)        /* where in the track its note began, 0: none */
#define v_loud(v) V8(0x5214 + (v))              /* kept, but not used */
#define drums_on V8(0x5280)             /* bits */
#define drum_bit(voice) V8(0x5281 + (voice) - 6)

// @lift A9A4 near junk dx flags
/* the register al is set to ah. The reads are to wait */
void opl_write(void)
{
    outb(0x388, al);
    for (int i = 0; i < 6; i++) inb(0x388);
    outb(0x389, ah);
    for (int i = 0; i < 35; i++) al = inb(0x388);
    dx = 0x388;
}

static void opl(uint8_t reg, uint8_t value) { al = reg; ah = value; opl_write(); }

// @lift A6C3 near junk ax dx flags
/* This means to clear every register, but compares with sign and stops after the first */
void opl_clear(void)
{
    opl(1, 0);
    opl(4, 0x60);
    opl(4, 0x80);
    opl(1, 0x20);
}

// @lift A88B near junk ax dx flags
void opl_drums(void)
{
    cl = 5;
    opl(0xBD, deep_tremolo << 7 | deep_vibrato << 6 | with_drums << 5 | drums_on);
}

// @lift A87A near junk ax dx flags
void opl_mode(void)
{
    opl_drums();
    cl = 6;
    opl(8, keyboard_split << 6);
}

// @lift A8AF near junk ax dx flags
/* voice al plays note bl, bent by cx (2000h: not). dl: 0 off, 1 on */
void opl_pitch(void)
{
    const uint8_t voice = al, on = dl << 5;
    voice_now = voice;
    pitch_note = bl;
    pitch_bend = cx;
    pitch_on = on;
    const int16_t bend = cx - 0x2000;
    uint16_t p = bend ? (bend >> 5) * (int16_t)bend_range : 0;
    p += (bl << 8) + 8;
    int16_t at = (int16_t)p >> 4;       /* in 16ths of a semitone */
    if (at < 0) at = 0;
    else if (at >= 0x5FF) at = 0x5FF;
    const uint16_t note = at >> 4;
    int16_t f = note_pitch(semitone_of(note), at);
    int8_t octave = octave_of(note) - 1;
    if (f < 0) octave++;
    if (octave < 0) { octave++; f >>= 1; }
    cl = 5;
    di = note;
    opl(0xA0 + voice, (uint8_t)f);
    bx = (uint8_t)(octave << 2);
    opl(0xB0 + voice, (f >> 8 & 3) + bl + on);
}

/* the note bl for a voice */
static uint16_t voice_set(uint16_t v, uint16_t since)
{
    v_loud(v) = cl;
    v_note(v) = bl;
    const int16_t note = (uint8_t)(bl + transpose(v)) - 12;
    v_since(v) = since;
    cx = 0x2000;
    return note < 0 ? 0 : note;
}

// @lift A658 near junk ax dx flags
/* voice al: its note is off */
void voice_off(void)
{
    const uint16_t s = si, e = es, v = al;
    bx = voice_set(v, 0);
    ax = v; dx = 0;
    if (!with_drums || v <= 5) opl_pitch();
    else {
        bx = v - 6;
        drums_on &= ~drum_bit(v);
        opl_drums();
    }
    es = e; si = s;
}

// @lift A5DC near junk ax bx cx dx di flags
/* voice al plays the note bl, as loud as cl */
void voice_on(void)
{
    const uint16_t s = si, e = es, v = al;
    const uint16_t note = voice_set(v, track_at);
    bx = note;
    ax = v;
    if (!with_drums || v <= 5) { dx = 1; opl_pitch(); }
    else {
        if (v == 8) { ax = 7; bx = note + 7; dx = 0; opl_pitch(); cx = 0x2000; }
        if (v == 6 || v == 8) { ax = v; bx = note; dx = 0; opl_pitch(); }
        drums_on |= drum_bit(v);
        opl_drums();
    }
    es = e; si = s;
}

// @lift A6A7 near junk ax bx cx dx di bp flags
void voices_off(void)
{
    const int last = with_drums ? 10 : 8;
    for (int v = 0; v <= last; v++) { ax = v; voice_off(); }
}

/* an operator's 14 values, and how many bits each has */
static const uint8_t operator_mask[14] = { 3, 15, 7, 15, 15, 1, 15, 15, 63, 1, 1, 1, 1, 3 };
#define o(i) V8(si + (i))

// @lift A7B6 near junk ax bx cx dx flags
/* the operator al of voice bl gets the values at si */
void opl_operator(void)
{
    voice_now = bl;
    const uint8_t slot = operator_slot(al);
    for (int i = 0; i < 14; i++) o(i) &= operator_mask[i];
    opl(0x40 + slot, o(0) << 6 | o(8));
    opl(0x60 + slot, o(3) << 4 | o(6));
    opl(0x80 + slot, o(4) << 4 | o(7));
    opl(0x20 + slot, o(9) << 7 | o(10) << 6 | o(5) << 5 | o(11) << 4 | o(1));
    opl(0xE0 + slot, o(13));
}

// @lift A864 near junk ax dx flags
void opl_feedback(void) { opl(0xC0 + voice_now, o(2) << 1 | (o(12) ^ 1)); }

// @lift A77A near junk ax bx cx dx flags
/* voice ax gets the sound at si, and di for its second operator */
void voice_sound(void)
{
    const uint16_t s = si, v = ax, operators = (with_drums ? OPERATORS_DRUMS : OPERATORS) + v * 2;
    al = V8(operators); bx = v;
    opl_operator();
    if ((int8_t)V8(operators + 1) >= 0) {
        opl_feedback();
        si = di;
        al = V8(operators + 1); bx = v;
        opl_operator();
    }
    si = s;
}

// @lift A710 near junk ax bx cx dx si di flags
void drum_sounds(void)
{
    static const uint16_t sound[5] = { DRUM_SOUNDS, DRUM_SOUNDS + 28, DRUM_SOUNDS + 42, DRUM_SOUNDS + 56, DRUM_SOUNDS + 56 };
    di = DRUM_SOUNDS;
    for (int i = 0; i < 5; i++) { si = sound[i]; ax = 6 + i; voice_sound(); }
}

// @lift A6E7 near junk ax bx cx dx si di bp flags
/* the same for all */
void voice_sounds_reset(void)
{
    si = PLAIN_SOUND; di = PLAIN_SOUND + 14;
    for (int v = 0; v <= (with_drums ? 5 : 8); v++) { ax = v; voice_sound(); }
    if (with_drums) drum_sounds();
}

// @lift A741 near junk ax bx cx dx si di bp flags
/* those at si */
void voice_sounds(void)
{
    const uint16_t list = si;
    for (int v = 0; v <= (with_drums ? 5 : 8); v++) {
        si = sound_data(V8(list + v));
        di = si + 14;
        ax = v;
        voice_sound();
    }
    if (with_drums) drum_sounds();
}

// @lift A405 near junk ax bx cx dx si flags
/* the song at es:si, with the tempo ax */
void opl_song_begin(void)
{
    track_seg = es;
    track_at = si;
    track_tempo = ax;
    track_begin();
    midi_number();
    track_at = si;
    song_wait = 1;
    song_playing = 0xFF;
}

static void song_table(uint16_t from, uint16_t to, int n)
{
    from = V16(from + opl_song * 2);
    for (int i = 0; i < n; i++) V8(to + i) = V8(from + i);
}

// @lift A397 near junk ax bx cx dx si di bp es flags
/* the song al - 15 */
void opl_song_play(void)
{
    al -= 15;
    opl_song = ax;
    song_table(SONG_COUNTS, VOICE_COUNTS, 8);
    song_table(SONG_VOICES, VOICES, 32);
    song_table(SONG_INSTRUMENTS, SONG_SOUNDS, 8);
    song_table(SONG_TRANSPOSE, TRANSPOSE, 9);
    with_drums = song_has_drums(opl_song);
    opl_clear();
    opl_mode();
    voice_sounds_reset();
    si = SONG_SOUNDS;
    voice_sounds();
    song_playing = 0;
    es = song_seg;
    si = 0;
    ax = song_tempo(opl_song);
    opl_song_begin();
}

// @lift 9F86 near junk ax bx cx dx si di bp es flags
void opl_song_play_2(void) { opl_song_play(); }

// @lift A42D near junk ax bx cx dx di bp flags
void opl_end(void)
{
    song_playing = 0;
    voices_off();
    opl_clear();
}

static void opl_note_off(uint8_t channel)
{
    const uint8_t note = M8(es, si);
    uint8_t n = voices_of(channel), v = 0;
    if (!n) return;
    for (int i = 0; i < n; i++) {       /* the last, if none plays it */
        v = voice_of(channel, i);
        if (n > 1 && v_note(v) == note) break;
    }
    if (n == 1) v = voice_of(channel, 0);
    al = v; bl = note; cl = M8(es, si + 1);
    voice_off();
}

static void opl_note_on(uint8_t channel)
{
    uint8_t v = 0;
    notes_played(channel)++;
    if (with_drums && channel == 9) v = drum_voice(M8(es, si));
    else {
        const int n = voices_of(channel);
        if (!n) return;
        uint16_t oldest = 0xFFFF;
        if (n == 1) v = voice_of(channel, 0);
        else for (int i = 0; i < n; i++) {      /* a free one, or the oldest */
            const uint8_t w = voice_of(channel, i);
            if (!v_since(w)) { v = w; break; }
            if (v_since(w) < oldest) { oldest = v_since(w); v = w; }
        }
    }
    al = v; bl = M8(es, si); cl = M8(es, si + 1);
    voice_off();
    al = v; bl = M8(es, si); cl = M8(es, si + 1);
    voice_on();
}

// @lift A439 near junk bx cx dx si di bp es flags
/* at each tick that has something to play. ax: ticks to the next */
void song_play(void)
{
    if (!song_playing) { ax = 1; return; }
    if (!with_opl) {
        if (effects_from_midi) midi_effects_play();
        else midi_play();
        return;
    }
    int ended;
    if (!track_other(&ended)) {
        track_event();
        if (status_now >> 4 == 8) { if (!(with_drums && channel_now == 9)) opl_note_off(channel_now); }
        else if (status_now >> 4 == 9) opl_note_on(channel_now);
        si += data_length;
    }
    track_next(ended);
}

/* ---- effects from the Sound Blaster ---- */

// @lift 98B9 near junk ax bx cx dx si di bp es flags
/* its driver, and a buffer (_mfxInit) */
void sb_begin(void)
{
    mem_keep_choice();
    mem_dos_only();
    dx = 0; ax = SAMPLE_MOST;
    regs_mem_alloc_evict();
    if (get_cf()) fatal(0x98C9);        /* No space for SB sample buffer */
    sample_buffer = ax;
    dx = DRIVER_NAME;
    regs_file_open();
    if (get_cf()) game_exit(0xD49);     /* SBDRIVER.DRV missing */
    driver_file = ax;
    bx = ax;
    regs_file_size();
    const uint16_t size = ax;
    regs_mem_alloc_evict();
    const uint16_t block = ax;
    regs_mem_lock_ax();
    SET16(lift_code_seg, DRIVER, 0);
    SET16(lift_code_seg, DRIVER + 2, ax);
    dx = ax; ax = 0; cx = size; bx = driver_file;
    regs_file_read();
    bx = driver_file;
    regs_file_close();
    ax = block;
    regs_mem_unlock_same_ax();
    mem_choice_back();
    driver(3);
    di = SOUND_FILES;
    regs_res_load_list();
    sample_playing = 0;
    with_opl = 1;
    opl_unused = 0;
    does_both = 0xFF;
}

static void sample_stop(void)
{
    if (sample_playing != 0xFF) return;
    driver(8);
    sample_playing = 0;
}

static void sample_play(uint16_t too_big)
{
    const uint8_t n = al;
    sample_stop();
    si = V16(SOUND_FILES + n * 2);
    cx = sample_size(n);
    if (cx >= SAMPLE_MOST) fatal(too_big);
    ax = sample_buffer;
    regs_res_copy();
    es = sample_buffer;
    di = 0x1A;                          /* past the header of the VOC file */
    driver(6);
    sample_playing = 0xFF;
}

/* ---- each card: begin and end ---- */

// @lift 9892 near junk ax bx cx dx si flags
void mt32_begin(void)
{
    effects_from_midi = 0;
    if (song_loaded == 0xFF) song_free();
    midi_quiet_all();
    with_opl = 0;
    opl_unused = 0;
    does_both = 0;
    does_music = 0xFF;
}

// @lift 9881 near junk ax bx cx dx si di bp es flags
void mt32_and_sb_begin(void)
{
    mt32_begin();
    sb_begin();
    with_opl = 0;
    opl_unused = 0;
}

// @lift 993B near junk flags
void adlib_begin(void)
{
    with_opl = 1;
    opl_unused = 0;
    does_both = 0;
    does_music = 0xFF;
}

// @lift 9950 near junk flags
void speaker_begin(void)
{
    speaker_at = 0xFFFF;
    does_both = 0;
    does_music = 0xFF;
}

// @lift 985D near junk ax cx dx si di bp es flags
/* use the card bl */
void regs_sound_begin(void)
{
    const uint8_t card = bl;
    song_busy = 0;                     /* set while a tick is played */
    song_loaded = 0;
    bx = card;
    switch (card) {
    case MT32: mt32_begin(); break;
    case ADLIB: adlib_begin(); break;
    case SOUND_BLASTER: sb_begin(); break;
    case SPEAKER: speaker_begin(); break;
    case MT32_AND_SB: mt32_and_sb_begin(); break;
    }
    bx = card;
    sound_now = card;
}

static void midi_silence(void)
{
    fx_on(1) = 0;
    fx_on(0) = 0;
    midi_reset_9();
    midi_reset_1();
    midi_quiet_1();
    midi_quiet_9();
    midi_end();
}

// @lift 99AB near junk ax bx cx dx si di bp es flags
/* the MT-32's or the AdLib's music */
void song_end(void)
{
    if (!with_opl) { midi_silence(); return; }
    opl_end();
    sound_effects_end();
}

// @lift 997A near junk ax bx cx dx si di bp es flags
/* and its music */
void sb_end(void)
{
    sample_stop();
    driver(9);
    es = M16(lift_code_seg, DRIVER + 2);
    regs_mem_free();
    es = sample_buffer;
    regs_mem_free();
    di = SOUND_FILES;
    regs_res_remove_list();
    song_end();
}

// @lift 9977 near junk ax bx cx dx si di bp es flags
void mt32_and_sb_end(void) { song_end(); sb_end(); }

// @lift 9961 near junk ax bx cx dx si di bp es flags
void sound_end(void)
{
    bx = sound_now;
    switch (sound_now) {
    case MT32: case ADLIB: song_end(); break;
    case SOUND_BLASTER: sb_end(); break;
    case SPEAKER: speaker_end(); break;
    case MT32_AND_SB: mt32_and_sb_end(); break;
    }
}

/* ---- music or effects, for the cards that do one at a time ---- */

// @lift 9A1A near junk flags
void speaker_effects(void) { does_music = 0; }

// @lift 9A0B near junk ax bx cx dx si flags
void mt32_effects(void) { midi_effects_begin(); does_music = 0; }

// @lift 9A10 near junk ax bx cx dx si di bp es flags
void adlib_effects(void)
{
    adlib_fx_begin();
    fx_driver_on = 0xFF;
    does_music = 0;
}

// @lift 99F5 near junk ax bx cx dx si di bp es flags
void sound_effects_begin(void)
{
    bx = sound_now;
    switch (sound_now) {
    case MT32: mt32_effects(); break;
    case ADLIB: adlib_effects(); break;
    case SPEAKER: speaker_effects(); break;
    }
}

// @lift 99E0 near junk ax bx cx dx si di bp es flags
/* effects from now on (for a round) */
void music_to_effects(void)
{
    if (does_both == 0xFF || does_music != 0xFF) return;
    sound_end();
    sound_effects_begin();
}

// @lift 9A36 near junk ax cx dx flags
void mt32_effects_end(void)
{
    midi_silence();
    if (song_loaded == 0xFF) song_free();
}

// @lift 9A5A near junk ax cx dx si di bp es flags
void adlib_effects_end(void) { fx_driver_on = 0; adlib_fx_end(); }

// @lift 9A20 near junk ax cx dx si di bp es flags
/* bx: the card, but after AdLib what its driver left there */
void sound_effects_end(void)
{
    bx = sound_now;
    if (sound_now == MT32) mt32_effects_end();
    else if (sound_now == ADLIB) adlib_effects_end();
}

// @lift 979C near junk ax bx cx dx si di bp es flags
/* music from now on */
void music_back(void)
{
    if (does_both == 0xFF || does_music == 0xFF) return;
    sound_effects_end();
    regs_sound_begin();
}

/* ---- to be played ---- */

// @lift 9A9A near junk ax bx dx flags
void mt32_sound(void) { al = mt32_effect(al); midi_effect(); }

// @lift 9AA2 near junk ax bx cx dx si di bp es flags
/* (_sfxPlay) */
void sb_sound(void) { sample_play(0x9ACC); } /* SFX too big */

// @lift 9AED near junk ax bx si flags
void speaker_sound(void) { speaker_play(speaker_effect(al), 1); }

// @lift 9B0E near junk ax bx cx dx si di bp es flags
void adlib_sound(void) { if (!al) al = 5; adlib_fx_play(); }

// @lift 9A66 near junk flags
/* the effect al */
void sound_play(void)
{
    if (does_both != 0xFF && does_music == 0xFF) return;
    const Cpu keep = cpu;
    bx = sound_now;
    switch (sound_now) {
    case MT32: mt32_sound(); break;
    case ADLIB: adlib_sound(); break;
    case SOUND_BLASTER: case MT32_AND_SB: sb_sound(); break;
    case SPEAKER: speaker_sound(); break;
    }
    cpu = keep;
}

/* the same for the options, which count them in the card's own order */

// @lift 9B4E near junk ax bx dx flags
void mt32_sound_test(void) { midi_effect(); }

// @lift 9B52 near junk ax bx cx dx si di bp es flags
/* (_sfxPlayFixed) */
void sb_sound_test(void) { sample_play(0x9B7C); } /* SFX too big */

// @lift 9B9D near junk ax bx si flags
void speaker_sound_test(void) { speaker_play(speaker_test_effect(al), 1); }

// @lift 9BBE near junk ax bx cx dx si di bp es flags
void adlib_sound_test(void) { al++; adlib_fx_play(); }

// @lift 9B1A near junk flags
void regs_sound_test(void)
{
    if (does_both != 0xFF && does_music == 0xFF) return;
    const Cpu keep = cpu;
    bx = sound_now;
    switch (sound_now) {
    case MT32: mt32_sound_test(); break;
    case ADLIB: adlib_sound_test(); break;
    case SOUND_BLASTER: case MT32_AND_SB: sb_sound_test(); break;
    case SPEAKER: speaker_sound_test(); break;
    }
    cpu = keep;
}

// @lift 9C1F near junk ax bx cx dx si di bp es flags
void song_stop(void)
{
    if (!with_opl) midi_silence();
    else opl_end();
}

// @lift 9C04 near junk ax bx cx dx si di bp es flags
void music_stop(void)
{
    song_playing = 0;
    bx = sound_now;
    if (sound_now == SPEAKER) speaker_stop();
    else if (sound_now) song_stop();
}

// @lift 9F8A near junk ax bx si flags
void song_read(void)
{
    song_playing = 0;
    si = song_file(with_opl ? song_opl : song_midi);
    song_load();
}

// @lift 9D42 near junk ax bx si flags
void song_read_2(void) { song_read(); }

// @lift 9CD6 near junk ax bx cx dx si di bp es flags
/* the song al: 0 to 5 */
void regs_music_play(void)
{
    if (!sound_now || (does_both != 0xFF && does_music != 0xFF)) return;
    if (sound_now == SPEAKER) { speaker_play(speaker_song(al), 0); return; }
    song_midi = al;
    song_opl = al + 15;
    song_read();
    track_beat = 0x60;
    if (with_opl) { ax = song_opl; opl_song_play(); }
    else { midi_quiet_all(); ax = song_midi; midi_song(); }
}

/* ---- while paused, the cards that do one at a time can be set for the other ---- */
#define SWAP_TEXT 0x508A

// @lift 9843 near junk cx si di es flags
/* the key to press */
void music_text_set(void)
{
    si = does_music == 0xFF ? TEXT_PRESS_S : TEXT_PRESS_M;
    for (int i = 0; i < 29; i++) V8(SWAP_TEXT + i) = V8(si + i);
}

// @lift 97B1 near junk ax cx dx si di bp es flags
/* (_mfxInitSwap) */
void music_text(void)
{
    if (!sound_now) return;
    music_text_set();
    bp = CLEAR | FONT_LARGE; cx = 20; dx = 168; si = SWAP_TEXT;
    regs_str_add();
    if (get_cf()) fatal(0x97CC);        /* Out of string space */
    swap_string = ax;
}

// @lift 97D6 near junk ax flags
void music_text_off(void)
{
    if (!sound_now) return;
    ax = swap_string;
    regs_str_remove();
}

// @lift 97E4 near junk ax bx cx dx si di bp es flags
/* S for effects, M for music */
void music_keys(void)
{
    if (is_paused != 0xFF || !sound_now || does_both == 0xFF || key_down(KEY_CTRL)) return;
    if (does_music == 0xFF) {
        if (!key_pressed(0x1F)) return;
        sound_end();
        sound_effects_begin();
        al = 0;
        sound_play();
    } else {
        if (!key_pressed(0x32)) return;
        sound_effects_end();
        bx = sound_now;
        regs_sound_begin();
        al = 0;
        regs_music_play();
    }
    music_text_set();
}

/* ---- for those that are plain C (gme.h) ---- */
static void with_al(void (*routine)(void), uint8_t v) { const Cpu keep = cpu; al = v; routine(); cpu = keep; }
void music_play(uint8_t song) { with_al(regs_music_play, song); }
void sound_test(uint8_t effect) { with_al(regs_sound_test, effect); }
void sound_begin(uint8_t card) { const Cpu keep = cpu; bl = card; regs_sound_begin(); cpu = keep; }
