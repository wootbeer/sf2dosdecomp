/* fm.c - music on an AdLib, whose chip has nine voices, or six and five drums. A sound is 28 bytes: 14 for each of
 * a voice's two operators */
#include "memory.h"
#include "sound.h"

/* tables for each song (opl_song), and where they go */
#define opl_song V16(0x5AC0)
#define SONG_COUNTS 0x5BCF
#define SONG_VOICES 0x5BDB
#define SONG_INSTRUMENTS 0x5BE7
#define SONG_TRANSPOSE 0x5BF3
#define song_has_drums(n) V8(0x5BFF + (n))
#define VOICE_COUNTS 0x521F
#define voices_of(channel) V8(VOICE_COUNTS + (channel))         /* how many */
#define VOICES 0x5227
#define voice_of(channel, i) V8(VOICES + (channel) * 8 + (i))
#define TRANSPOSE 0x5247
#define transpose(voice) V8(TRANSPOSE + (voice))
#define SONG_SOUNDS 0x5250                              /* a sound for each voice */

/* the voices */
#define v_note(v) V8(0x51F3 + (v))
#define v_since(v) V16(0x51FE + (v) * 2)        /* where in the track its note began, 0: none */
#define v_loud(v) V8(0x5214 + (v))              /* kept, but not used */
#define notes_played(channel) V16(0x50FF + (channel) * 2)

/* the chip */
#define deep_tremolo V8(0x5277)
#define deep_vibrato V8(0x5278)
#define keyboard_split V8(0x5279)
#define with_drums V8(0x527A)           /* voices 6 to 10 are drums */
#define voice_now V8(0x527B)
#define drums_on V8(0x5280)             /* bits */
#define drum_bit(voice) V8(0x5281 + (voice) - 6)
#define drum_voice(note) V8(0x525F + (uint8_t)((note) - 0x23))
/* what fm_pitch was asked for */
#define pitch_note V8(0x527C)
#define pitch_bend V16(0x527D)
#define pitch_on V8(0x527F)

/* notes: 16 steps for each semitone */
#define bend_range V16(0x5275)
#define NO_BEND 0x2000
#define note_pitch(semitone, at) V16(0x528B + (semitone) * 32 + ((at) * 2 & 0x1F))
#define octave_of(note) V8(0x540B + (note))
#define semitone_of(note) V8(0x546B + (note))

/* sounds */
#define sound_data(n) V16(0x5570 + (n) * 2)
#define OPERATOR 14                     /* bytes */
#define PLAIN_SOUND 0x54FC
#define DRUM_SOUNDS 0x5518
#define operator_slot(n) V8(0x54CB + (n))
#define OPERATORS 0x5A98                /* the two of each voice */
#define OPERATORS_DRUMS 0x5AAA

/* the reads are to wait */
void fm_write(uint8_t reg, uint8_t value)
{
    outb(0x388, reg);
    for (int i = 0; i < 6; i++) inb(0x388);
    outb(0x389, value);
    for (int i = 0; i < 35; i++) inb(0x388);
}

// @lift A6C3 near junk ax dx flags
/* This means to clear every register, but compares with sign and stops after the first */
void fm_clear(void)
{
    fm_write(1, 0);
    fm_write(4, 0x60);
    fm_write(4, 0x80);
    fm_write(1, 0x20);
}

// @lift A88B near junk ax cx dx flags
void fm_drums(void) { fm_write(0xBD, deep_tremolo << 7 | deep_vibrato << 6 | with_drums << 5 | drums_on); }

// @lift A87A near junk ax cx dx flags
void fm_mode(void)
{
    fm_drums();
    fm_write(8, keyboard_split << 6);
}

/* a voice plays a note, bent. What it returns is for voices_off */
uint8_t fm_pitch(uint8_t voice, uint16_t note, uint16_t bend, int on)
{
    voice_now = voice;
    pitch_note = note;
    pitch_bend = bend;
    pitch_on = on << 5;
    const int16_t bent = bend - NO_BEND;
    const uint16_t by = bent ? (bent >> 5) * (int16_t)bend_range : 0;
    int16_t at = (int16_t)(by + (note << 8) + 8) >> 4;  /* in 16ths of a semitone */
    if (at < 0) at = 0;
    else if (at >= 0x5FF) at = 0x5FF;
    int16_t f = note_pitch(semitone_of(at >> 4), at);
    int8_t octave = octave_of(at >> 4) - 1;
    if (f < 0) octave++;
    if (octave < 0) { octave++; f >>= 1; }
    const uint8_t block = octave << 2;
    fm_write(0xA0 + voice, f);
    fm_write(0xB0 + voice, (f >> 8 & 3) + block + (on << 5));
    return block;
}

/* the note for a voice */
static uint16_t voice_set(uint8_t v, uint8_t note, uint8_t loud, uint16_t since)
{
    v_loud(v) = loud;
    v_note(v) = note;
    v_since(v) = since;
    const int n = (uint8_t)(note + transpose(v)) - 12;
    return n < 0 ? 0 : n;
}

static int is_drum(uint8_t v) { return with_drums && v > 5; }

uint8_t voice_off(uint8_t v, uint8_t note, uint8_t loud)
{
    const uint16_t n = voice_set(v, note, loud, 0);
    if (!is_drum(v)) return fm_pitch(v, n, NO_BEND, 0);
    drums_on &= ~drum_bit(v);
    fm_drums();
    return v - 6;
}

void voice_on(uint8_t v, uint8_t note, uint8_t loud)
{
    const uint16_t n = voice_set(v, note, loud, track_at);
    if (!is_drum(v)) { fm_pitch(v, n, NO_BEND, 1); return; }
    if (v == 8) fm_pitch(7, n + 7, NO_BEND, 0);
    if (v == 6 || v == 8) fm_pitch(v, n, NO_BEND, 0);
    drums_on |= drum_bit(v);
    fm_drums();
}

/* The original does not say which note, so each voice gets what the last one left in a register */
void voices_off(uint8_t note)
{
    for (int v = 0; v <= (with_drums ? 10 : 8); v++) note = voice_off(v, note, 5);
}

/* ---- sounds ---- */

/* the values of an operator. S_FEEDBACK and S_BOTH_HEARD are for the voice, and only the first has them */
enum { S_SCALE_LEVEL, S_MULTIPLE, S_FEEDBACK, S_ATTACK, S_SUSTAIN, S_HOLDS, S_DECAY, S_RELEASE, S_LEVEL, S_TREMOLO, S_VIBRATO,
       S_SCALE_RATE, S_NOT_ADDED, S_WAVE };
static const uint8_t operator_mask[OPERATOR] = { 3, 15, 7, 15, 15, 1, 15, 15, 63, 1, 1, 1, 1, 3 };
#define value(i) V8(sound + (i))

/* n: of the chip's 18 */
void fm_operator(uint8_t n, uint8_t voice, uint16_t sound)
{
    voice_now = voice;
    const uint8_t slot = operator_slot(n);
    for (int i = 0; i < OPERATOR; i++) value(i) &= operator_mask[i];
    fm_write(0x40 + slot, value(S_SCALE_LEVEL) << 6 | value(S_LEVEL));
    fm_write(0x60 + slot, value(S_ATTACK) << 4 | value(S_DECAY));
    fm_write(0x80 + slot, value(S_SUSTAIN) << 4 | value(S_RELEASE));
    fm_write(0x20 + slot, value(S_TREMOLO) << 7 | value(S_VIBRATO) << 6
        | value(S_HOLDS) << 5 | value(S_SCALE_RATE) << 4 | value(S_MULTIPLE));
    fm_write(0xE0 + slot, value(S_WAVE));
}

void fm_feedback(uint16_t sound) { fm_write(0xC0 + voice_now, value(S_FEEDBACK) << 1 | (value(S_NOT_ADDED) ^ 1)); }

/* first and second: for the two operators. Some drums have one */
void voice_sound(uint8_t v, uint16_t first, uint16_t second)
{
    const uint16_t operators = (with_drums ? OPERATORS_DRUMS : OPERATORS) + v * 2;
    fm_operator(V8(operators), v, first);
    if (V8(operators + 1) & 0x80) return;
    fm_feedback(first);
    fm_operator(V8(operators + 1), v, second);
}

// @lift A710 near junk ax bx cx dx si di flags
void drum_sounds(void)
{
    static const uint8_t sound[5] = { 0, 2, 3, 4, 4 };
    for (int i = 0; i < 5; i++) voice_sound(6 + i, DRUM_SOUNDS + sound[i] * OPERATOR, DRUM_SOUNDS);
}

// @lift A6E7 near junk ax bx cx dx si di bp flags
/* the same for all */
void voice_sounds_reset(void)
{
    for (int v = 0; v <= (with_drums ? 5 : 8); v++) voice_sound(v, PLAIN_SOUND, PLAIN_SOUND + OPERATOR);
    if (with_drums) drum_sounds();
}

/* the list has the number of one for each voice */
void voice_sounds(uint16_t list)
{
    for (int v = 0; v <= (with_drums ? 5 : 8); v++) {
        const uint16_t sound = sound_data(V8(list + v));
        voice_sound(v, sound, sound + OPERATOR);
    }
    if (with_drums) drum_sounds();
}

/* ---- songs ---- */

void fm_song_begin(uint16_t seg, uint16_t at, uint16_t tempo)
{
    track_begin(seg, at, tempo);
    at = track_at;
    track_number(seg, &at);
    track_at = at;
    song_wait = 1;
    song_playing = 0xFF;
}

static void song_table(uint16_t tables, uint16_t to, int n)
{
    const uint16_t from = V16(tables + opl_song * 2);
    for (int i = 0; i < n; i++) V8(to + i) = V8(from + i);
}

void fm_song(uint8_t n)
{
    opl_song = n;
    song_table(SONG_COUNTS, VOICE_COUNTS, 8);
    song_table(SONG_VOICES, VOICES, 32);
    song_table(SONG_INSTRUMENTS, SONG_SOUNDS, 8);
    song_table(SONG_TRANSPOSE, TRANSPOSE, 9);
    with_drums = song_has_drums(n);
    fm_clear();
    fm_mode();
    voice_sounds_reset();
    voice_sounds(SONG_SOUNDS);
    song_playing = 0;
    fm_song_begin(song_seg, 0, song_tempo(n));
}

/* note: see voices_off */
void fm_end(uint8_t note)
{
    song_playing = 0;
    voices_off(note);
    fm_clear();
}

static void note_off(uint8_t channel, uint8_t note, uint8_t loud)
{
    const int n = voices_of(channel);
    if (!n) return;
    int i = 0;
    while (i < n - 1 && v_note(voice_of(channel, i)) != note) i++;      /* the last, if none plays it */
    voice_off(voice_of(channel, i), note, loud);
}

static void note_on(uint8_t channel, uint8_t note, uint8_t loud)
{
    uint8_t v = 0;
    notes_played(channel)++;
    if (with_drums && channel == 9) v = drum_voice(note);
    else {
        const int n = voices_of(channel);
        if (!n) return;
        uint16_t oldest = 0xFFFF;
        if (n == 1) v = voice_of(channel, 0);
        else for (int i = 0; i < n; i++) {              /* a free one, or the oldest */
            const uint8_t w = voice_of(channel, i);
            if (!v_since(w)) { v = w; break; }
            if (v_since(w) < oldest) { oldest = v_since(w); v = w; }
        }
    }
    voice_off(v, note, loud);
    voice_on(v, note, loud);
}

/* the event that is due. Returns the ticks until the next */
uint16_t fm_play(void)
{
    uint16_t at;
    int ended;
    if (!track_other(&at, &ended)) {
        track_event();
        const uint8_t note = M8(track_seg, at), loud = M8(track_seg, at + 1), what = status_now >> 4;
        if (what == 8 && !(with_drums && channel_now == 9)) note_off(channel_now, note, loud);
        else if (what == 9) note_on(channel_now, note, loud);
        at += data_length;
    }
    return track_next(at, ended);
}
