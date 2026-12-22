/* audio.c - turns what the game sends the AdLib, the MT-32, the Sound Blaster and the PC speaker into sound (audio.h).
 * The engine's clock is the time: whatever happens is heard at the sample it belongs to. */
#include "audio.h"
#include "midi.h"
#include "opl.h"
#include "../engine/clock.h"
#include "../engine/machine.h"
#include "../engine/sound.h"
#include <math.h>
#include <string.h>

/* loudness, so that music and voices balance and little is cut off */
#define OPL_GAIN 1.6
#define MIDI_GAIN 12000.0f
#define SAMPLE_GAIN 88.0
#define SPEAKER_GAIN 3500.0

#define PIT_RATE 1193181.8
#define SECOND (INS_PER_US * 1e6)       /* on the engine's clock */

double audio_music = 1, audio_effects = 1;

static struct {
    Opl opl;
    double opl_at, opl_before, opl_now;         /* between two of the chip's samples */
    uint32_t block, left; double block_rate, block_at;          /* the Sound Blaster's */
    double level;                               /* its output, which returns slowly to the middle */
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
    if (!a.left) return a.level *= 0.998;
    const uint32_t i = (uint32_t)a.block_at;
    const double s0 = eng_m.mem[(a.block + i) & 0xFFFFF], s1 = i + 1 < a.left ? eng_m.mem[(a.block + i + 1) & 0xFFFFF] : s0;
    a.level = s0 + (s1 - s0) * (a.block_at - i) - 128;
    a.block_at += a.block_rate / AUDIO_RATE;
    if (a.block_at >= a.left) a.left = 0;
    return a.level;
}

/* a square wave: how much of this sample it is up */
static double wave_area(double t) { const double w = floor(t), p = t - w; return w * 0.5 + (p < 0.5 ? p : 0.5); }
static double beep_next(void)
{
    if (!a.beep) return 0;
    const double step = a.beep / AUDIO_RATE, up = (wave_area(a.beep_at + step) - wave_area(a.beep_at)) / step;
    a.beep_at = fmod(a.beep_at + step, 1);
    return up * 2 - 1;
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
    midi_add(midi, ready, MIDI_GAIN * (float)audio_music);
    for (; a.part >= 1; a.part--) {
        const double in = opl_next() * OPL_GAIN * audio_music + (block_next() * SAMPLE_GAIN + beep_next() * SPEAKER_GAIN) * audio_effects;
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
    case 'd': a.block = x; a.left = y; a.block_rate = z; a.block_at = 0; break;
    case 'x': a.left = 0; break;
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
    a.left = 0;
    a.beep = 0;
    a.time = eng_icount;
}

int audio_take(int16_t *out, int most, double stretch)
{
    run();
    a.rate = AUDIO_RATE * stretch;
    const int n = a.n < most ? a.n : most;
    for (int i = 0; i < n * 2; i++) {
        const float v = a.buf[i];
        out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    a.n = 0;
    return n;
}
