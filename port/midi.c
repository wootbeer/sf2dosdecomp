/* midi.c - the MT-32 (midi.h). If the player has the ROMs of one, Munt's mt32emu is exactly that. It gets all the game sends.
 * Else a SoundFont plays, by TinySoundFont (tsf.h). SoundFonts have the instruments of General MIDI, or GS, so those the game
 * asks an MT-32 for are looked up here. */
#include "midi.h"
#include <SDL.h>
#include <c_interface/c_interface.h>
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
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
#define EXACT_GAIN 1.3f                 /* against the SoundFont. By the levels of the two, not by ear */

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
    char roms[3][1024];
    mt32emu_context exact;              /* or NULL */
    const char *machine;
    uint8_t data[1024]; int long_n;     /* a long message, from F0h, up to F7h. 0: none */
    uint8_t told[2048]; int told_n;     /* the long ones it got, one after the other */
    uint8_t has[16][120], is[16][120], is_program[16][2], bent[16][3];  /* controllers and so on. First: 1, it was set */
} m;

void midi_font(const char *path) { snprintf(m.path, sizeof m.path, "%s", path); }

/* ---- the exact one ---- */
void midi_roms(const char *path)
{
    for (int i = 0; i < 3; i++) if (!m.roms[i][0]) { snprintf(m.roms[i], sizeof m.roms[i], "%s", path); return; }
}
const char *midi_machine(void) { return m.machine; }

/* the files are known by what is in them. One ROM can be in two halves */
static int add_roms(const char *machine)
{
    int some = 0;
    for (int i = 0; i < 3; i++) {
        DIR *d = m.roms[i][0] ? opendir(m.roms[i]) : NULL;
        for (struct dirent *e; d && (e = readdir(d));) {
            char path[1400];
            if (e->d_name[0] == '.') continue;
            snprintf(path, sizeof path, "%s%s", m.roms[i], e->d_name);
            mt32emu_add_machine_rom_file(m.exact, machine, path);
            some = 1;
        }
        if (d) closedir(d);
    }
    return some;
}

static void MT32EMU_C_CALL say_nothing(void *of, const char *text, va_list more) { (void)of; (void)text; (void)more; }
static mt32emu_report_handler_version MT32EMU_C_CALL version(mt32emu_report_handler_i i) { (void)i; return MT32EMU_REPORT_HANDLER_VERSION_0; }

static int load_exact(void)
{
    /* the last of the first model is the one most games were made for. Then any other, like a CM-32L */
    const char *machines[33] = { "mt32_1_07" };
    const size_t n = mt32emu_get_machine_ids(machines + 1, 32);
    static const mt32emu_report_handler_i_v0 quiet = { .getVersionID = version, .printDebug = say_nothing };
    if (!(m.exact = mt32emu_create_context((mt32emu_report_handler_i){ &quiet }, NULL))) return 0;
    mt32emu_set_analog_output_mode(m.exact, MT32EMU_AOM_ACCURATE);          /* its own filter. This gives 48000 a second */
    for (size_t i = 0; i <= n && i < 33 && add_roms(machines[i]); i++) {
        mt32emu_rom_info info;
        if (mt32emu_open_synth(m.exact) != MT32EMU_RC_OK) continue;
        if ((int)mt32emu_get_actual_stereo_output_samplerate(m.exact) != m.rate) break;
        mt32emu_get_rom_info(m.exact, &info);
        m.machine = info.control_rom_description ? info.control_rom_description : "MT-32";
        SDL_Log("the MT-32 is exact: %s", m.machine);
        return 1;
    }
    mt32emu_free_context(m.exact);
    m.exact = NULL;
    return 0;
}

/* in turn, as fast as a cable takes it: a note that begins again needs the time to end first. Nothing may be lost, or a note
 * would go on for ever */
static void exact_send(const uint8_t *b, int n)
{
    const mt32emu_bit32u s = b[0] | (mt32emu_bit32u)b[1] << 8 | (mt32emu_bit32u)(n > 2 ? b[2] : 0) << 16;
    for (int i = 0; i < 2; i++) {
        if ((b[0] == 0xF0 ? mt32emu_play_sysex(m.exact, b, (mt32emu_bit32u)n) : mt32emu_play_msg(m.exact, s)) == MT32EMU_RC_OK) return;
        mt32emu_flush_midi_queue(m.exact);
    }
}

/* a short message, or a long one from F0h to F7h. What is not a note is remembered: the last of each kind */
static void exact_play(const uint8_t *b, int n)
{
    const int kind = b[0] >> 4, c = b[0] & 15;
    exact_send(b, n);
    if (b[0] == 0xF0) {
        for (int i = 0; i + n <= m.told_n; i++) {       /* one for the same place is of no more use */
            if (memcmp(m.told + i, b, n < 8 ? (size_t)n : 8) || m.told[i + n - 1] != 0xF7) continue;
            memmove(m.told + i, m.told + i + n, (size_t)(m.told_n - i - n));
            m.told_n -= n;
            break;
        }
        if (m.told_n + n <= (int)sizeof m.told) { memcpy(m.told + m.told_n, b, (size_t)n); m.told_n += n; }
    } else if (kind == 11 && b[1] == 121) m.has[c][1] = m.has[c][11] = m.has[c][64] = m.bent[c][0] = 0;
    else if (kind == 11 && b[1] < 120) { m.has[c][b[1]] = 1; m.is[c][b[1]] = b[2]; }
    else if (kind == 12) { m.is_program[c][0] = 1; m.is_program[c][1] = b[1]; }
    else if (kind == 14) { m.bent[c][0] = 1; m.bent[c][1] = b[1]; m.bent[c][2] = b[2]; }
}

static void exact_forget(void)
{
    m.told_n = 0;
    memset(m.has, 0, sizeof m.has); memset(m.is_program, 0, sizeof m.is_program); memset(m.bent, 0, sizeof m.bent);
}

/* no sound at once, and all as at the start. Then it is told again what it was, but for the notes */
static void exact_reset(void)
{
    static const uint8_t reset[] = { 0xF0, 0x41, 0x10, 0x16, 0x12, 0x7F, 0, 0, 1, 0xF7 };
    mt32emu_flush_midi_queue(m.exact);
    mt32emu_play_sysex_now(m.exact, reset, sizeof reset);
    for (int i = 0, k; i < m.told_n; i = k) {
        for (k = i + 1; k < m.told_n && m.told[k] != 0xF0;) k++;
        exact_send(m.told + i, k - i);
    }
    for (int c = 0; c < 16; c++) {
        if (m.is_program[c][0]) exact_send((const uint8_t[]){ (uint8_t)(0xC0 | c), m.is_program[c][1] }, 2);
        for (int i = 0; i < 120; i++) if (m.has[c][i]) exact_send((const uint8_t[]){ (uint8_t)(0xB0 | c), (uint8_t)i, m.is[c][i] }, 3);
        if (m.bent[c][0]) exact_send((const uint8_t[]){ (uint8_t)(0xE0 | c), m.bent[c][1], m.bent[c][2] }, 3);
    }
}

/* ---- the SoundFont ---- */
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
    if (load_exact()) return;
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
    m.n = m.length = m.long_n = 0;
    exact_forget();
    if (m.exact) exact_reset();
    if (!m.synth) return;
    for (int c = 0; c < 16; c++) { tsf_channel_sounds_off_all(m.synth, c); control(c, 121, 0); }
    at_rest();
}

void midi_quiet(void)
{
    m.n = m.length = m.long_n = 0;
    if (m.exact) exact_reset();
    for (int c = 0; m.synth && c < 16; c++) tsf_channel_sounds_off_all(m.synth, c);
}

void midi_begin(int rate)
{
    tsf_close(m.synth);
    if (m.exact) mt32emu_free_context(m.exact);
    m.synth = NULL;
    m.exact = NULL;
    m.machine = NULL;
    m.tried = m.n = m.length = m.long_n = 0;
    exact_forget();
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
    if (m.exact) { exact_play(m.message, m.length); return; }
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
    if (v == 0xF0) m.long_n = 0;
    if (v == 0xF0 || (m.long_n && (v < 0x80 || v == 0xF7))) {
        if (m.long_n < (int)sizeof m.data) m.data[m.long_n++] = v;
        if (v == 0xF7) {                /* a SoundFont has no use for it: here it is only the volume, always full */
            if (!m.tried) load();
            if (m.exact && m.data[m.long_n - 1] == 0xF7) exact_play(m.data, m.long_n);
            m.long_n = 0;
        }
    } else m.long_n = 0;
    if (v & 0x80) {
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
    while (m.exact && n > 0 && mt32emu_is_active(m.exact)) {
        const int now = n < BLOCK ? n : BLOCK;
        mt32emu_render_float(m.exact, b, (mt32emu_bit32u)now);
        for (int i = 0; i < now * 2; i++) *out++ += b[i] * gain * EXACT_GAIN;
        n -= now;
    }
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
