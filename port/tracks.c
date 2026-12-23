/* tracks.c - the player's own music (tracks.h): Ogg Vorbis by stb_vorbis.h, MP3 by dr_mp3.h, and WAV. A file is named
 * after a stage or a song, and is played again and again until the game wants another */
#include "tracks.h"
#include "audio.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#endif
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.h"
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#define DRMP3_API static
#define DRMP3_PRIVATE static
#include "dr_mp3.h"
#undef L
#undef C
#undef R
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#define BLOCK 1024
#define CHANNELS_MOST 8

static const char *const songs[] = { "title", "music1", "music2", "fight1", "fight2", "ending" };
static const char *const stages[] = { "ken", "guile", "ehonda", "ryu", "zangief", "chunli", "dhalsim", "blanka", "balrog", "vega", "sagat",
    "bison" };                          /* the three after them are the bonus stages */

int tracks_on;
static struct {
    int song, where, again;             /* what the game wants. again: from its start */
    char name[32];                      /* what is played, without the folder. "": nothing */
    enum { NONE, OGG, MP3, WAV } kind;
    uint8_t *file;
    stb_vorbis *ogg;
    drmp3 mp3;
    uint8_t *wav; uint32_t wav_size, wav_at;
    int channels;
    SDL_AudioStream *stream;            /* to the rate of the sound card */
} t = { .song = -1, .where = -1 };

static char folders[3][1024];
void tracks_folder(const char *path)
{
    for (int i = 0; i < 3; i++) if (!folders[i][0]) { snprintf(folders[i], sizeof folders[i], "%s", path); return; }
}

/* the file for a name, in the first folder that has one */
static int find(char *path, size_t most, const char *name, int kind)
{
    static const char *const ends[] = { [OGG] = "ogg", [MP3] = "mp3", [WAV] = "wav" };
    for (int i = 0; i < 3 && folders[i][0]; i++) {
        snprintf(path, most, "%s%s.%s", folders[i], name, ends[kind]);
        SDL_RWops *f = SDL_RWFromFile(path, "rb");
        if (f) { SDL_RWclose(f); return 1; }
    }
    return 0;
}

static void close_it(void)
{
    if (t.kind == OGG) stb_vorbis_close(t.ogg);
    if (t.kind == MP3) drmp3_uninit(&t.mp3);
    if (t.kind == WAV) SDL_FreeWAV(t.wav);
    SDL_free(t.file);
    SDL_FreeAudioStream(t.stream);
    t.kind = NONE; t.file = NULL; t.stream = NULL; t.name[0] = 0;
}

static int is_there(const char *name)
{
    char path[1100];
    for (int kind = OGG; kind <= WAV; kind++) if (find(path, sizeof path, name, kind)) return 1;
    return 0;
}

static int open_it(const char *name)
{
    for (int kind = OGG; kind <= WAV; kind++) {
        char path[1100];
        size_t size;
        if (!find(path, sizeof path, name, kind)) continue;
        SDL_AudioSpec is = { .format = AUDIO_F32SYS };
        if (kind == WAV) {
            if (!SDL_LoadWAV(path, &is, &t.wav, &t.wav_size)) continue;
            t.wav_at = 0;
        } else {
            t.file = SDL_LoadFile(path, &size);
            if (!t.file) continue;
            if (kind == OGG) {
                t.ogg = size < 0x7FFFFFFF ? stb_vorbis_open_memory(t.file, (int)size, NULL, NULL) : NULL;
                if (t.ogg) { const stb_vorbis_info i = stb_vorbis_get_info(t.ogg); is.channels = (Uint8)i.channels; is.freq = (int)i.sample_rate; }
            } else if (drmp3_init_memory(&t.mp3, t.file, size, NULL)) { is.channels = (Uint8)t.mp3.channels; is.freq = (int)t.mp3.sampleRate; }
            if (!is.channels) { SDL_Log("%s cannot be played", path); SDL_free(t.file); t.file = NULL; continue; }
        }
        t.kind = kind;
        t.channels = is.channels;
        if (is.channels <= CHANNELS_MOST) t.stream = SDL_NewAudioStream(is.format, is.channels, is.freq, AUDIO_F32SYS, 2, AUDIO_RATE);
        if (!t.stream) { SDL_Log("%s cannot be played", path); close_it(); continue; }
        snprintf(t.name, sizeof t.name, "%s", name);
        return 1;
    }
    return 0;
}

void tracks_song(int song, int where)
{
    const int fight = song == 3 || song == 4, before = t.song == 3 || t.song == 4;
    if (!(fight && before)) t.again = 1;        /* the music of a fight goes on into the next round */
    t.song = song;
    t.where = where;
}

/* the best name there is a file for: of the stage, of the song, or any fight's */
static void choose(void)
{
    const char *names[3];
    int n = 0;
    const int fight = t.song == 3 || t.song == 4, again = t.again;
    t.again = 0;
    if (tracks_on && t.song >= 0 && t.song < 6) {
        if (fight && t.where >= 0) names[n++] = t.where < 12 ? stages[t.where] : "bonus";
        names[n++] = songs[t.song];
        if (fight) names[n++] = "fight";
    }
    for (int i = 0; i < n; i++) {
        if (!is_there(names[i])) continue;
        if (t.kind && !again && !strcmp(t.name, names[i])) return;
        close_it();
        if (open_it(names[i])) return;
    }
    close_it();
}

/* 0: that was all of it */
static int more(void)
{
    static float b[BLOCK * CHANNELS_MOST];
    if (t.kind == WAV) {
        const uint32_t n = t.wav_size - t.wav_at < sizeof b ? t.wav_size - t.wav_at : (uint32_t)sizeof b;
        if (n) SDL_AudioStreamPut(t.stream, t.wav + t.wav_at, (int)n);
        t.wav_at += n;
        return n > 0;
    }
    const int n = t.kind == OGG ? stb_vorbis_get_samples_float_interleaved(t.ogg, t.channels, b, BLOCK * t.channels)
        : (int)drmp3_read_pcm_frames_f32(&t.mp3, BLOCK, b);
    if (n > 0) SDL_AudioStreamPut(t.stream, b, n * t.channels * (int)sizeof *b);
    return n > 0;
}

static void to_start(void)
{
    if (t.kind == OGG) stb_vorbis_seek_start(t.ogg);
    if (t.kind == MP3) drmp3_seek_to_pcm_frame(&t.mp3, 0);
    t.wav_at = 0;
}

int tracks_playing(void)
{
    static int on, song = -1, where = -1;
    if (t.again || tracks_on != on || t.song != song || t.where != where) {
        on = tracks_on;
        song = t.song;
        where = t.where;
        choose();
    }
    return t.kind != NONE;
}

void tracks_add(float *out, int n, float gain)
{
    static float b[BLOCK * 2];
    while (t.kind && n > 0) {
        const int now = n < BLOCK ? n : BLOCK, size = now * 2 * (int)sizeof *b;
        for (int empty = 0; SDL_AudioStreamAvailable(t.stream) < size;) {
            if (more()) { empty = 0; continue; }
            if (empty++) { close_it(); return; }        /* there is nothing in it */
            to_start();
        }
        SDL_AudioStreamGet(t.stream, b, size);
        for (int i = 0; i < now * 2; i++) *out++ += b[i] * gain;
        n -= now;
    }
}
