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

static void block_play(uint32_t from, uint32_t size, uint32_t rate)
{
    if (audio_many) voice_last = (voice_last + 1) % VOICES;     /* the oldest makes room */
    Voice *const v = &voices[voice_last];
    v->left = size < SAMPLE_MOST ? size : SAMPLE_MOST;
    for (uint32_t i = 0; i < v->left; i++) v->b[i] = eng_m.mem[(from + i) & 0xFFFFF];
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

/* make the sound up to now */
static void run(void)
{
    if (eng_icount < a.time) a.time = eng_icount;
    a.part += (double)(eng_icount - a.time) / SECOND * a.rate;
    a.time = eng_icount;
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

static void event(int kind, uint32_t x, uint32_t y, uint32_t z)
{
    run();
    switch (kind) {
    case 'o': opl_write_reg(&a.opl, x, y); break;
    case 'm': midi_byte((uint8_t)x); break;
    case 's': a.beep = x ? PIT_RATE / y : 0; if (a.beep > AUDIO_RATE / 2) a.beep = 0; break;
    case 'd': block_play(x, y, z); break;
    case 'x': if (!audio_many) blocks_stop(); break;
    }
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
}

int audio_take(int16_t *out, int most, double stretch)
{
    run();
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
