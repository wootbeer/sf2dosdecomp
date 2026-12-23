/* audio.c - turns what the game sends the AdLib, the MT-32, the Sound Blaster and the PC speaker into sound (audio.h).
 * The engine's clock is the time: whatever happens is heard at the sample it belongs to. */
#include "audio.h"
#include "midi.h"
#include "opl.h"
#include "tracks.h"
#include "../engine/clock.h"
#include "../engine/machine.h"
#include "../engine/sound.h"
#include "../game/x86.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* loudness, so that music and voices balance and little is cut off */
#define OPL_GAIN 1.6
#define MIDI_GAIN 12000.0f
#define SAMPLE_GAIN 88.0
#define SPEAKER_GAIN 3500.0
#define TRACK_GAIN 20000.0f

#define PIT_RATE 1193181.8
#define SECOND (INS_PER_US * 1e6)       /* on the engine's clock */

double audio_music = 1, audio_effects = 1;
int audio_many, audio_reverb;

/* an effect of the Sound Blaster. The game soon has other bytes at its place, so this keeps them */
#define SAMPLE_MOST 0x10000
#define VOICES 8
#define SONG 'S'                                /* a kind of event of this file: tracks.h */
typedef struct { uint8_t b[SAMPLE_MOST]; uint32_t left; double rate, at; } Voice;
static Voice voices[VOICES];
static int voice_last;

static struct {
    Opl opl;
    double opl_at, opl_before, opl_now;         /* between two of the chip's samples */
    double level;                               /* the Sound Blaster's output, which returns slowly to the middle */
    double beep, beep_at;                       /* the speaker's pitch, and where in its wave */
    double dc_in, dc_out;
    float buf[AUDIO_MOST * 2]; int n;            /* left and right */
    uint64_t time; double part, rate;           /* up to when, and the part of a sample left over */
} a;

static double opl_next(void)
{
    a.opl_at += (double)OPL_RATE / AUDIO_RATE;
    while (a.opl_at >= 1) { a.opl_at--; a.opl_before = a.opl_now; a.opl_now = opl_sample(&a.opl); }
    return a.opl_before + (a.opl_now - a.opl_before) * a.opl_at;
}

static double block_next(void)
{
    double sum = 0;
    int some = 0;
    for (Voice *v = voices; v < voices + VOICES; v++) {
        if (!v->left) continue;
        const uint32_t i = (uint32_t)v->at;
        const double s0 = v->b[i], s1 = i + 1 < v->left ? v->b[i + 1] : s0;
        sum += s0 + (s1 - s0) * (v->at - i) - 128;
        v->at += v->rate / AUDIO_RATE;
        if (v->at >= v->left) v->left = 0;
        some = 1;
    }
    return a.level = some ? sum : a.level * 0.998;
}

/* its bytes are at b, or if that is NULL in the PC */
static void block_play(const uint8_t *b, uint32_t from, uint32_t size, uint32_t rate)
{
    if (audio_many) voice_last = (voice_last + 1) % VOICES;     /* the oldest makes room */
    Voice *const v = &voices[voice_last];
    v->left = size < SAMPLE_MOST ? size : SAMPLE_MOST;
    for (uint32_t i = 0; i < v->left; i++) v->b[i] = b ? b[i] : eng_m.mem[(from + i) & 0xFFFFF];
    v->rate = rate;
    v->at = 0;
}

static void blocks_stop(void) { for (int i = 0; i < VOICES; i++) voices[i].left = 0; }

/* a square wave: how much of this sample it is up */
static double wave_area(double t) { const double w = floor(t), p = t - w; return w * 0.5 + (p < 0.5 ? p : 0.5); }
static double beep_next(void)
{
    if (!a.beep) return 0;
    const double step = a.beep / AUDIO_RATE, up = (wave_area(a.beep_at + step) - wave_area(a.beep_at)) / step;
    a.beep_at = fmod(a.beep_at + step, 1);
    return up * 2 - 1;
}

/* ---- reverb: the way of Freeverb. For each side 8 delays that feed back into themselves, then 4 that scatter it ---- */
#define COMBS 8
#define SPREADS 4
#define DELAY_MOST 2000
static struct { float comb[2][COMBS][DELAY_MOST], low[2][COMBS], spread[2][SPREADS][DELAY_MOST]; int c[2][COMBS], s[2][SPREADS], was; } echo;
static void reverb_empty(void) { memset(&echo, 0, sizeof echo); }

static void reverb(float *b, int n)
{
    static const int combs[COMBS] = { 1215, 1293, 1390, 1476, 1548, 1623, 1695, 1760 }, spreads[SPREADS] = { 605, 480, 371, 245 };
    if (audio_reverb != echo.was) { reverb_empty(); echo.was = audio_reverb; }
    if (!audio_reverb) return;
    const float back = audio_reverb == HALL ? 0.88f : 0.72f, damp = audio_reverb == HALL ? 0.35f : 0.5f, wet = audio_reverb == HALL ? 0.0068f : 0.0078f;
    for (; n--; b += 2) {
        const float in = b[0] + b[1];
        for (int side = 0; side < 2; side++) {
            float out = 0;
            for (int i = 0; i < COMBS; i++) {
                float *const at = &echo.comb[side][i][echo.c[side][i]], *const low = &echo.low[side][i];
                out += *at;
                *low = *at * (1 - damp) + *low * damp + 1e-15f;
                *at = in + *low * back;
                if (++echo.c[side][i] >= combs[i] + side * 25) echo.c[side][i] = 0;
            }
            for (int i = 0; i < SPREADS; i++) {
                float *const at = &echo.spread[side][i][echo.s[side][i]];
                const float was = *at;
                *at = out + was * 0.5f;
                out = was - out;
                if (++echo.s[side][i] >= spreads[i] + side * 25) echo.s[side][i] = 0;
            }
            b[side] += out * wet;
        }
    }
}

/* make the sound up to this time */
static void run_to(uint64_t time)
{
    if (time < a.time) a.time = time;
    a.part += (double)(time - a.time) / SECOND * a.rate;
    a.time = time;
    float *const midi = a.buf + a.n * 2;        /* the MT-32 is the only one with two sides */
    int ready = (int)a.part;
    if (ready > AUDIO_MOST - a.n) ready = AUDIO_MOST - a.n;
    memset(midi, 0, ready * 2 * sizeof *midi);
    /* a track of the player's own is heard instead of the card's music. Some cards have music or effects, not both */
    const int own = tracks_playing(), card = !(own && (does_both == 0xFF || does_music == 0xFF));
    const double beeps = sound_now == 8 && !card ? 0 : audio_effects;
    midi_add(midi, ready, card ? MIDI_GAIN * (float)audio_music : 0);
    if (own) tracks_add(midi, ready, TRACK_GAIN * (float)audio_music);
    for (; a.part >= 1; a.part--) {
        const double in = opl_next() * OPL_GAIN * (card ? audio_music : 0) + block_next() * SAMPLE_GAIN * audio_effects + beep_next() * SPEAKER_GAIN * beeps;
        a.dc_out = in - a.dc_in + 0.9985 * a.dc_out;    /* as the card's output does, only changes pass */
        a.dc_in = in;
        if (a.n >= AUDIO_MOST) continue;
        a.buf[a.n * 2] += (float)a.dc_out;
        a.buf[a.n * 2 + 1] += (float)a.dc_out;
        a.n++;
    }
}

/* b: what a block has, or NULL */
static void do_it(int kind, uint32_t x, uint32_t y, uint32_t z, const uint8_t *b)
{
    switch (kind) {
    case 'o': opl_write_reg(&a.opl, x, y); break;
    case 'm': midi_byte((uint8_t)x); break;
    case 's': a.beep = x ? PIT_RATE / y : 0; if (a.beep > AUDIO_RATE / 2) a.beep = 0; break;
    case 'd': block_play(b, x, y, z); break;
    case 'x': if (!audio_many) blocks_stop(); break;
    case SONG: tracks_song((int16_t)x, (int16_t)y); break;
    }
}

/* ---- online, the game may go back and do the last frames again, and then other things may sound ----
 * So what it sends waits until its frame is over. `now` has what sounds, as far as it can be told from that. When the
 * game has gone back and is where it was, only what is different is put right: mostly nothing */
#define DRUMS_AT 0xBD
typedef struct {
    uint8_t opl[256], keys[9], drums[5];        /* the chip's registers, and how often each voice began */
    uint8_t message[3], n, length;              /* MIDI, as in midi.c */
    /* note: how loud, or 0: it is up. notes: how often it began, and struck: how loud then */
    uint8_t program[16], control[16][128], note[16][128], notes[16][128], struck[16][128];
    uint8_t bend[16][2];
    uint32_t beep, beep_by;
    struct { uint32_t from, size, rate, no; } block;  /* no: how many there were */
    int32_t song, where; uint32_t songs;
} Sounds;
static Sounds now, heard;
static struct { int kind; uint32_t x, y, z; uint64_t time; uint8_t *b; } *sent;
static int sents, sent_room;
static uint8_t *block;                          /* the bytes of the last one, if it was not heard */
int audio_waits;
/* a note that began and ended while the game caught up is still to be heard, so it is held for this long */
#define HOLD (SECOND * 0.08)
#define HOLDS 32
static uint64_t key_held[9];                    /* until when, or 0 */
static struct { uint64_t until; uint8_t channel, note; } holds[HOLDS];
static int holds_n;

static void note_message(void)
{
    const int c = now.message[0] & 15, x = now.message[1] & 127, y = now.message[2];
    switch (now.message[0] >> 4) {
    case 8: now.note[c][x] = 0; break;
    case 9: now.note[c][x] = y; if (y) { now.notes[c][x]++; now.struck[c][x] = y; } break;
    case 11:
        now.control[c][x] = y;
        if (x == 121) { now.control[c][1] = now.control[c][64] = 0; now.control[c][11] = 127; now.bend[c][0] = 0; now.bend[c][1] = 0x40; }
        if (x == 120 || x >= 123) memset(now.note[c], 0, sizeof now.note[c]);
        break;
    case 12: now.program[c] = x; break;
    case 14: now.bend[c][0] = x; now.bend[c][1] = y; break;
    }
}

static void note_it(int kind, uint32_t x, uint32_t y, uint32_t z)
{
    switch (kind) {
    case 'o': {
        const uint8_t r = (uint8_t)x, v = (uint8_t)y, begun = v & ~now.opl[r];
        if (r >= 0xB0 && r <= 0xB8 && begun & 0x20) now.keys[r - 0xB0]++;
        if (r == DRUMS_AT) for (int i = 0; i < 5; i++) if (begun >> i & 1) now.drums[i]++;
        now.opl[r] = v;
        break; }
    case 'm':
        if (x >= 0xF8) break;
        if (x & 0x80) { now.message[0] = (uint8_t)x; now.n = 1; now.length = x >= 0xF0 ? 0 : x >> 4 == 12 || x >> 4 == 13 ? 2 : 3; break; }
        if (!now.length) break;
        now.message[now.n++] = (uint8_t)x;
        if (now.n == now.length) { note_message(); now.n = 1; }
        break;
    case 's': now.beep = x; now.beep_by = y; break;
    case 'd': now.block.from = x; now.block.size = y; now.block.rate = z; now.block.no++; break;
    case 'x': now.block.size = 0; break;
    case SONG: now.song = (int32_t)x; now.where = (int32_t)y; now.songs++; break;
    }
}

static void midi(int a0, int a1, int a2) { midi_byte((uint8_t)a0); midi_byte((uint8_t)a1); if (a2 >= 0) midi_byte((uint8_t)a2); }
static void midi_go_on(void) { for (int i = 0; i < now.n; i++) midi_byte(now.message[i]); }     /* what it was in the middle of */

static void holds_over(void)
{
    for (int i = 0; i < 9; i++) if (key_held[i] && eng_icount >= key_held[i]) {
        key_held[i] = 0;
        opl_write_reg(&a.opl, (uint8_t)(0xB0 + i), now.opl[0xB0 + i]);
    }
    int some = 0;
    for (int i = 0; i < holds_n; i++) if (eng_icount >= holds[i].until) {
        if (!now.note[holds[i].channel][holds[i].note]) midi(0x80 | holds[i].channel, holds[i].note, 0);
        holds[i--] = holds[--holds_n];
        some = 1;
    }
    if (some) midi_go_on();
}

/* a register, unless the key it lets go of is held */
static void chip(uint8_t r, uint8_t v)
{
    if (r >= 0xB0 && r <= 0xB8 && key_held[r - 0xB0]) {
        if (!(v & 0x20)) v |= 0x20;
        else { key_held[r - 0xB0] = 0; opl_write_reg(&a.opl, r, v & ~0x20); }
    }
    opl_write_reg(&a.opl, r, v);
}

static void event(int kind, uint32_t x, uint32_t y, uint32_t z)
{
    if (!audio_waits) { run_to(eng_icount); do_it(kind, x, y, z, NULL); return; }
    if (sents == sent_room) {
        sent = realloc(sent, (sent_room = sent_room * 2 + 256) * sizeof *sent);
        if (!sent) { fprintf(stderr, "out of memory\n"); exit(1); }
    }
    uint8_t *b = NULL;
    if (kind == 'd') {
        if (y > SAMPLE_MOST) y = SAMPLE_MOST;
        if (!(b = malloc(y + 1))) { fprintf(stderr, "out of memory\n"); exit(1); }
        for (uint32_t i = 0; i < y; i++) b[i] = eng_m.mem[(x + i) & 0xFFFFF];
    }
    sent[sents].kind = kind; sent[sents].x = x; sent[sents].y = y; sent[sents].z = z;
    sent[sents].time = eng_icount; sent[sents++].b = b;
}

void audio_song(int song, int where) { event(SONG, (uint32_t)song, (uint32_t)where, 0); }

void audio_frame(int again)
{
    for (int i = 0; i < sents; i++) {
        note_it(sent[i].kind, sent[i].x, sent[i].y, sent[i].z);
        if (!again) {
            run_to(sent[i].time);
            if (sent[i].kind == 'o') chip((uint8_t)sent[i].x, (uint8_t)sent[i].y);
            else do_it(sent[i].kind, sent[i].x, sent[i].y, sent[i].z, sent[i].b);
        } else if (sent[i].kind == 'd') { free(block); block = sent[i].b; continue; }
        free(sent[i].b);
    }
    sents = 0;
    if (!again) holds_over();
}

void audio_state(void **p, size_t *n) { *p = &now; *n = sizeof now; }
void audio_back(void) { memcpy(&heard, &now, sizeof heard); }

void audio_forward(void)
{
    if (!memcmp(&now, &heard, sizeof now)) return;
    run_to(eng_icount);
    for (int r = 0; r < 256; r++) if ((r < 0xB0 || r > 0xB8) && r != DRUMS_AT && now.opl[r] != heard.opl[r])
        opl_write_reg(&a.opl, (uint8_t)r, now.opl[r]);
    for (int i = 0; i < 9; i++) {
        const uint8_t v = now.opl[0xB0 + i];
        if (now.keys[i] != heard.keys[i]) opl_write_reg(&a.opl, (uint8_t)(0xB0 + i), v & ~0x20);
        if (now.keys[i] != heard.keys[i]) key_held[i] = v & 0x20 || (uint8_t)(now.keys[i] - heard.keys[i]) > 127 ? 0 : eng_icount + (uint64_t)HOLD;
        if (now.keys[i] != heard.keys[i] || v != heard.opl[0xB0 + i]) opl_write_reg(&a.opl, (uint8_t)(0xB0 + i), key_held[i] ? v | 0x20 : v);
    }
    uint8_t again = 0;
    for (int i = 0; i < 5; i++) if (now.drums[i] != heard.drums[i]) again |= 1 << i;
    if (again) opl_write_reg(&a.opl, DRUMS_AT, now.opl[DRUMS_AT] & ~again);
    if (again || now.opl[DRUMS_AT] != heard.opl[DRUMS_AT]) opl_write_reg(&a.opl, DRUMS_AT, now.opl[DRUMS_AT]);

    if (memcmp(now.message, heard.message, offsetof(Sounds, beep) - offsetof(Sounds, message))) for (int c = 0; c < 16; c++) {
        for (int k = 0; k < 128; k++) if (heard.note[c][k] && (!now.note[c][k] || now.notes[c][k] != heard.notes[c][k])) midi(0x80 | c, k, 0);
        if (now.program[c] != heard.program[c]) midi(0xC0 | c, now.program[c], -1);
        for (int k = 0; k < 120; k++) if (now.control[c][k] != heard.control[c][k]) midi(0xB0 | c, k, now.control[c][k]);
        if (memcmp(now.bend[c], heard.bend[c], 2)) midi(0xE0 | c, now.bend[c][0], now.bend[c][1]);
        for (int k = 0; k < 128; k++) if (now.notes[c][k] != heard.notes[c][k] || (now.note[c][k] && !heard.note[c][k])) {
            if (!now.note[c][k]) {
                if (holds_n == HOLDS || (uint8_t)(now.notes[c][k] - heard.notes[c][k]) > 127) continue;    /* that was one too many */
                holds[holds_n].channel = (uint8_t)c; holds[holds_n].note = (uint8_t)k; holds[holds_n++].until = eng_icount + (uint64_t)HOLD;
            }
            midi(0x90 | c, k, now.struck[c][k]);
        }
    }
    midi_go_on();

    if (now.beep != heard.beep || now.beep_by != heard.beep_by) do_it('s', now.beep, now.beep_by, 0, NULL);
    /* an effect is heard from its start, a little late. One that did not happen after all ends */
    if (memcmp(&now.block, &heard.block, sizeof now.block)) {
        voices[voice_last].left = 0;
        if (now.block.size && block) block_play(block, now.block.from, now.block.size, now.block.rate);
    }
    if (now.songs != heard.songs || now.song != heard.song || now.where != heard.where) tracks_song(now.song, now.where);
}

void audio_begin(void)
{
    memset(&a, 0, sizeof a);
    opl_reset(&a.opl);
    midi_begin(AUDIO_RATE);
    a.time = eng_icount;
    a.rate = AUDIO_RATE;
    eng_sound_log = event;
}

void audio_again(int same_song)
{
    opl_reset(&a.opl);
    for (int r = 0; r < 256; r++) opl_write_reg(&a.opl, (uint8_t)r, (r & 0xF0) == 0xB0 ? eng_m.opl[r] & (r == 0xBD ? 0xC0 : 0x1F) : eng_m.opl[r]);  /* no key on */
    if (same_song) midi_quiet(); else midi_again();
    blocks_stop();
    reverb_empty();
    a.beep = 0;
    a.time = eng_icount;
    audio_frame(1);
    memset(&now, 0, sizeof now);
    memcpy(now.opl, eng_m.opl, sizeof now.opl);
    now.song = now.where = -1;
    memset(key_held, 0, sizeof key_held);
    holds_n = 0;
}

int audio_take(int16_t *out, int most, double stretch)
{
    run_to(eng_icount);
    a.rate = AUDIO_RATE * stretch;
    const int n = a.n < most ? a.n : most;
    reverb(a.buf, n);
    for (int i = 0; i < n * 2; i++) {
        const float v = a.buf[i];
        out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    a.n = 0;
    return n;
}
