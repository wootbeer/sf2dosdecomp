/* midi.c - the MT-32, played with a SoundFont (midi.h) by TinySoundFont (tsf.h). SoundFonts have the
 * instruments of General MIDI, or GS, so those the game asks an MT-32 for are looked up here. */
#include "midi.h"
#include <SDL.h>
#include <math.h>
#include <stdio.h>
#define TSF_IMPLEMENTATION
#define TSF_STATIC
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "tsf.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#define DRUMS 9
#define CM_KIT 127                      /* GS: the drums and noises of an MT-32's successor, the CM-32L */
#define BEND_RANGE 12                   /* semitones. General MIDI has 2 */
#define VIBRATO_HZ 5.5
#define VIBRATO_MOST 0.5                /* semitones */
#define BLOCK 64

/* every instrument the game uses: the MT-32's, and the nearest of GS: a bank (0 is General MIDI) and a number */
static const struct { uint8_t mt32, bank, gs; } instruments[] = {
    { 3, 0, 4 },                        /* Elec Piano 1 */
    { 8, 0, 16 }, { 10, 0, 18 },        /* Elec Org 1, 3 */
    { 24, 0, 62 }, { 26, 0, 63 },       /* Syn Brass 1, 3 */
    { 36, 0, 97 }, { 37, 0, 99 },       /* Soundtrack, Atmosphere */
    { 39, 0, 54 },                      /* Funny Vox */
    { 42, 0, 68 },                      /* Oboe 2001 */
    { 44, 8, 81 },                      /* Doctor Solo */
    { 45, 0, 100 },                     /* School Daze */
    { 47, 1, 80 },                      /* Square Wave */
    { 48, 0, 48 },                      /* Str Sect 1 */
    { 60, 0, 25 }, { 62, 0, 27 },       /* Guitar 2, Elec Gtr 2 */
    { 69, 0, 37 },                      /* Slap Bass 2 */
    { 122, 0, 55 },                     /* Orche Hit */
};

static struct {
    char path[1024]; int tried;
    tsf *synth;
    int rate;
    uint8_t message[3]; int n, length;  /* length 0: not one to play */
    uint8_t wheel[16];                  /* the modulation wheel: vibrato */
    double vibrato_at;
} m;

void midi_font(const char *path) { snprintf(m.path, sizeof m.path, "%s", path); }

static void program(int channel, int n)
{
    int bank = 0, gs = n;
    for (int i = 0; i < (int)(sizeof instruments / sizeof *instruments); i++)
        if (instruments[i].mt32 == n) { bank = instruments[i].bank; gs = instruments[i].gs; }
    if (tsf_get_presetindex(m.synth, bank, gs) < 0) bank = 0;
    tsf_channel_set_bank_preset(m.synth, channel, bank, gs);
}

static void at_rest(void), control(int c, int what, int v);
static void load(void)
{
    size_t size;
    m.tried = 1;
    void *font = m.path[0] ? SDL_LoadFile(m.path, &size) : NULL;
    if (font && size < 0x7FFFFFFF) m.synth = tsf_load_memory(font, (int)size);
    SDL_free(font);
    if (!m.synth) { SDL_Log("no sound from the MT-32: there is no SoundFont, soundfont.sf2"); return; }
    tsf_set_output(m.synth, TSF_STEREO_INTERLEAVED, m.rate, 0);
    tsf_set_max_voices(m.synth, 96);
    at_rest();
}

static void at_rest(void)
{
    for (int c = 0; c < 16; c++) {
        if (c == DRUMS) tsf_channel_set_presetnumber(m.synth, c, CM_KIT, 1);    /* or the usual kit, if it has no such one */
        else program(c, 0);
        tsf_channel_set_pitchrange(m.synth, c, BEND_RANGE);
        tsf_channel_midi_control(m.synth, c, 7, 100);
    }
}

void midi_again(void)
{
    m.n = m.length = 0;
    if (!m.synth) return;
    for (int c = 0; c < 16; c++) { tsf_channel_sounds_off_all(m.synth, c); control(c, 121, 0); }
    at_rest();
}

void midi_quiet(void)
{
    m.n = m.length = 0;
    for (int c = 0; m.synth && c < 16; c++) tsf_channel_sounds_off_all(m.synth, c);
}

void midi_begin(int rate)
{
    tsf_close(m.synth);
    m.synth = NULL;
    m.tried = m.n = m.length = 0;
    m.rate = rate;
}

static void control(int c, int what, int v)
{
    if (what == 1) { m.wheel[c] = v; if (!v) tsf_channel_set_tuning(m.synth, c, 0); }
    else if (what == 121) {             /* all as at rest, but the volume stays */
        control(c, 1, 0);
        tsf_channel_midi_control(m.synth, c, 11, 127);
        tsf_channel_midi_control(m.synth, c, 64, 0);
        tsf_channel_set_pitchwheel(m.synth, c, 0x2000);
    } else tsf_channel_midi_control(m.synth, c, what, v);
}

static void play(void)
{
    const int c = m.message[0] & 15, a = m.message[1], b = m.message[2];
    if (!m.tried) load();
    if (!m.synth) return;
    switch (m.message[0] >> 4) {
    case 8: tsf_channel_note_off(m.synth, c, a); break;
    case 9: if (b) tsf_channel_note_on(m.synth, c, a, b / 127.0f); else tsf_channel_note_off(m.synth, c, a); break;
    case 11: control(c, a, b); break;
    case 12: if (c != DRUMS) program(c, a); break;
    case 14: tsf_channel_set_pitchwheel(m.synth, c, b << 7 | a); break;
    }
}

void midi_byte(uint8_t v)
{
    if (v >= 0xF8) return;
    if (v & 0x80) {                     /* what the MT-32 is told about itself (F0h) is only its volume, always full */
        m.message[0] = v;
        m.n = 1;
        m.length = v >= 0xF0 ? 0 : v >> 4 == 12 || v >> 4 == 13 ? 2 : 3;
        return;
    }
    if (!m.length) return;
    m.message[m.n++] = v;
    if (m.n == m.length) { play(); m.n = 1; }
}

void midi_add(float *out, int n, float gain)
{
    float b[BLOCK * 2];
    if (!m.synth || !tsf_active_voice_count(m.synth)) return;
    while (n > 0) {
        const int now = n < BLOCK ? n : BLOCK;
        m.vibrato_at = fmod(m.vibrato_at + VIBRATO_HZ * now / m.rate, 1);
        const double bent = sin(m.vibrato_at * 6.283185307) * VIBRATO_MOST / 127;
        for (int c = 0; c < 16; c++) if (m.wheel[c]) tsf_channel_set_tuning(m.synth, c, (float)(bent * m.wheel[c]));
        tsf_render_float(m.synth, b, now, 0);
        for (int i = 0; i < now * 2; i++) *out++ += b[i] * gain;
        n -= now;
    }
}
