/* snd.c - music and sound effects: which card gets them. An MT-32's part is in midi.c, an AdLib's in fm.c (music)
 * and adl.c (effects); a Sound Blaster's and the PC's speaker are here */
#include "x86.h"

#include "fight.h"
#include "gme.h"
#include "sound.h"
#include "watch.h"

/* the cards, times 2: Sound Blaster has its effects with AdLib music. The last has them with an MT-32 */
enum { NO_SOUND = 0, MT32 = 2, ADLIB = 4, SOUND_BLASTER = 6, SPEAKER = 8, MT32_AND_SB = 10 };

/* tables, by number of the song or the effect */
#define song_file(n) V16(0x5AC2 + (n) * 2)      /* resources */
#define speaker_song(n) V16(0x4F32 + (n) * 2)
#define speaker_effect(n) V16(0x4FEC + (n) * 2)
#define speaker_test_effect(n) V16(0x5028 + (n) * 2)    /* as the options number them */
#define mt32_effect(n) V8(0x4FCE + (n))
#define sample(n) V16(SOUND_FILES + (n) * 2)
#define sample_size(n) V16(0x4F92 + (n) * 2)

/* ---- the song that is read ---- */
#define song_loaded V8(0x5045)          /* FFh */
#define song_res V16(0x4F40)

// @lift 9BF5 near junk ax es flags
void song_free(void)
{
    res_remove(song_res);
    song_loaded = 0;
}

/* read it in DOS memory, and let go of the last one */
void song_load(uint16_t res)
{
    if (song_loaded == 0xFF) song_free();
    mem_keep_choice();
    mem_dos_only();
    song_res = res;
    res_load(res);
    res_keep(res);
    song_seg = res_open(res);
    res_close(res);
    mem_choice_back();
    song_loaded = 0xFF;
}

/* ---- the PC's speaker. A song is words: a pitch (0 for none, FFFFh at the end) and how long ---- */
#define speaker_at V16(0x4F26)          /* FFFFh: nothing */
#define speaker_start V16(0x4F28)
#define speaker_left V16(0x4F2C)
#define speaker_off V8(0x4F2E)          /* port 61h as it was */
#define speaker_once V8(0x5041)         /* FFh: an effect. Music starts again */

static void speaker_play(uint16_t song, int effect)
{
    speaker_at = 0xFFFF;
    if (effect) speaker_once = 0xFF;
    song_load(song);
    speaker_at = 0;
    speaker_start = 0;
    if (!effect) speaker_once = 0;
}

void speaker_pitch(uint16_t pitch)
{
    outb(0x43, 0xB6);
    outb(0x42, pitch);
    outb(0x42, pitch >> 8);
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
    const uint16_t pitch = M16(song_seg, at);
    speaker_left = M16(song_seg, at + 2);
    speaker_at = at + 4;
    if (pitch) speaker_pitch(pitch); else outb(0x61, speaker_off);
}

// @lift 9C45 near junk ax flags
void speaker_stop(void) { speaker_at = 0xFFFF; outb(0x61, speaker_off); }

/* ---- effects from the Sound Blaster, with its driver, SBDRIVER.DRV ---- */
#define DRIVER_NAME 0x50E2
#define DRIVER 0x9CD2                   /* its address, in the code segment */
#define driver_file V16(0x4F50)
#define sample_buffer V16(0x4F52)
#define sample_playing V8(0x50E1)       /* FFh */
#define SAMPLE_MOST 0x2400
enum { DRIVER_BEGIN = 3, DRIVER_PLAY = 6, DRIVER_STOP = 8, DRIVER_END = 9 };
#define VOC_HEADER 0x1A                 /* bytes at the start of a sample's file */

/* the address is only for DRIVER_PLAY */
static void driver(uint16_t what, uint16_t seg, uint16_t at)
{
    const Cpu keep = cpu;
    bx = what; es = seg; di = at;
    call_far(M16(lift_code_seg, DRIVER + 2), M16(lift_code_seg, DRIVER), 0);
    cpu = keep;
}

// @lift 98B9 near junk ax bx cx dx si di bp es flags
/* (_mfxInit) */
void sb_begin(void)
{
    mem_keep_choice();
    mem_dos_only();
    sample_buffer = mem_alloc_evict(SAMPLE_MOST);
    if (!sample_buffer) fatal(0x98C9);  /* No space for SB sample buffer */
    const int file = file_open(DRIVER_NAME);
    if (file < 0) game_exit(0xD49);     /* SBDRIVER.DRV missing */
    driver_file = file;
    const uint16_t size = file_size(file), block = mem_alloc_evict(size), seg = mem_lock(block);
    SET16(lift_code_seg, DRIVER, 0);
    SET16(lift_code_seg, DRIVER + 2, seg);
    file_read(file, seg, 0, size);
    file_close(file);
    mem_unlock(block, NOT_CHANGED);
    mem_choice_back();
    driver(DRIVER_BEGIN, 0, 0);
    res_load_list(SOUND_FILES);
    sample_playing = 0;
    with_opl = 1;
    card_unused = 0;
    does_both = 0xFF;
}

static void sample_stop(void)
{
    if (sample_playing != 0xFF) return;
    driver(DRIVER_STOP, 0, 0);
    sample_playing = 0;
}

static void sample_play(uint8_t n, uint16_t too_big)
{
    sample_stop();
    if (sample_size(n) >= SAMPLE_MOST) fatal(too_big);
    res_copy(sample(n), sample_buffer, sample_size(n));
    driver(DRIVER_PLAY, sample_buffer, VOC_HEADER);
    sample_playing = 0xFF;
}

/* ---- each card: begin and end ---- */

/* a card that does one at a time, set for music */
static void for_music(void) { does_both = 0; does_music = 0xFF; }

// @lift 9892 near junk ax bx cx dx si flags
void mt32_begin(void)
{
    effects_from_midi = 0;
    if (song_loaded == 0xFF) song_free();
    midi_quiet_all();
    with_opl = 0;
    card_unused = 0;
    for_music();
}

// @lift 9881 near junk ax bx cx dx si di bp es flags
void mt32_and_sb_begin(void)
{
    mt32_begin();
    sb_begin();
    with_opl = 0;
    card_unused = 0;
}

// @lift 993B near junk flags
void adlib_begin(void)
{
    with_opl = 1;
    card_unused = 0;
    for_music();
}

// @lift 9950 near junk flags
void speaker_begin(void)
{
    speaker_at = 0xFFFF;
    for_music();
}

void sound_begin(uint8_t card)
{
    song_busy = 0;
    song_loaded = 0;
    switch (card) {
    case MT32: mt32_begin(); break;
    case ADLIB: adlib_begin(); break;
    case SOUND_BLASTER: sb_begin(); break;
    case SPEAKER: speaker_begin(); break;
    case MT32_AND_SB: mt32_and_sb_begin(); break;
    }
    sound_now = card;
}

/* the MT-32's or the AdLib's. note: see voices_off */
void song_end(uint8_t note)
{
    if (!with_opl) { midi_silence(); return; }
    fm_end(note);
    sound_effects_end();
}

// @lift 997A near junk ax bx cx dx si di bp es flags
/* and its music */
void sb_end(void)
{
    sample_stop();
    driver(DRIVER_END, 0, 0);
    mem_free(M16(lift_code_seg, DRIVER + 2));
    mem_free(sample_buffer);
    res_remove_list(SOUND_FILES);
    song_end(DRIVER_END);
}

void mt32_and_sb_end(void) { song_end(sound_now); sb_end(); }

// @lift 9961 near junk ax bx cx dx si di bp es flags
void sound_end(void)
{
    switch (sound_now) {
    case MT32: case ADLIB: song_end(sound_now); break;
    case SOUND_BLASTER: sb_end(); break;
    case SPEAKER: speaker_stop(); break;
    case MT32_AND_SB: mt32_and_sb_end(); break;
    }
}

/* ---- music or effects, for the cards that do one at a time ---- */

// @lift 9A1A near junk flags
void speaker_effects(void) { does_music = 0; }

// @lift 9A0B near junk ax bx cx dx si es flags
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
    switch (sound_now) {
    case MT32: mt32_effects(); break;
    case ADLIB: adlib_effects(); break;
    case SPEAKER: speaker_effects(); break;
    }
}

// @lift 9A36 near junk ax cx dx si es flags
void mt32_effects_end(void)
{
    midi_silence();
    if (song_loaded == 0xFF) song_free();
}

void adlib_effects_end(void) { fx_driver_on = 0; adlib_fx_end(); }

uint8_t sound_effects_end(void)
{
    const uint8_t card = sound_now;
    if (card == MT32) mt32_effects_end();
    else if (card == ADLIB) { adlib_effects_end(); return NO_SOUND; }
    return card;
}

// @lift 99E0 near junk ax bx cx dx si di bp es flags
/* effects from now on (for a round) */
void music_to_effects(void)
{
    if (does_both == 0xFF || does_music != 0xFF) return;
    sound_end();
    sound_effects_begin();
}

// @lift 979C near junk ax bx cx dx si di bp es flags
/* music from now on. The original's mistake: an AdLib is silent after this */
void music_back(void)
{
    if (does_both == 0xFF || does_music == 0xFF) return;
    sound_begin(sound_effects_end());
}

/* ---- effects ---- */
static int no_effects(void) { return does_both != 0xFF && does_music == 0xFF; }

void mt32_sound(uint8_t n) { midi_effect(mt32_effect(n)); }
void sb_sound(uint8_t n) { sample_play(n, 0x9ACC); }            /* SFX too big (_sfxPlay) */
void speaker_sound(uint8_t n) { speaker_play(speaker_effect(n), 1); }
void adlib_sound(uint8_t n) { adlib_fx_play(n ? n : 5); }

void play_sound(uint8_t n)
{
    if (no_effects()) return;
    switch (sound_now) {
    case MT32: mt32_sound(n); break;
    case ADLIB: adlib_sound(n); break;
    case SOUND_BLASTER: case MT32_AND_SB: sb_sound(n); break;
    case SPEAKER: speaker_sound(n); break;
    }
}

/* the same for the options, which count them in the card's own order */
void mt32_sound_test(uint8_t n) { midi_effect(n); }
void sb_sound_test(uint8_t n) { sample_play(n, 0x9B7C); }       /* SFX too big (_sfxPlayFixed) */
void speaker_sound_test(uint8_t n) { speaker_play(speaker_test_effect(n), 1); }
void adlib_sound_test(uint8_t n) { adlib_fx_play(n + 1); }

void sound_test(uint8_t n)
{
    if (no_effects()) return;
    switch (sound_now) {
    case MT32: mt32_sound_test(n); break;
    case ADLIB: adlib_sound_test(n); break;
    case SOUND_BLASTER: case MT32_AND_SB: sb_sound_test(n); break;
    case SPEAKER: speaker_sound_test(n); break;
    }
}

/* ---- music ---- */
#define song_midi V8(0x50F1)            /* the song */
#define song_opl V8(0x50F2)             /* and 15 more */
#define track_beat V16(0x51F1)          /* not used */

// @lift 9C1F near junk ax bx cx dx si di bp es flags
void song_stop(void)
{
    if (with_opl) fm_end(sound_now); else midi_silence();
}

// @lift 9C04 near junk ax bx cx dx si di bp es flags
void music_stop(void)
{
    song_playing = 0;
    WATCH(WATCH_SONG, 0xFFFF, 0xFFFF);
    if (sound_now == SPEAKER) speaker_stop();
    else if (sound_now) song_stop();
}

void song_read(void)
{
    song_playing = 0;
    song_load(song_file(with_opl ? song_opl : song_midi));
}

void music_play(uint8_t song)
{
    if (!sound_now || (does_both != 0xFF && does_music != 0xFF)) return;
    WATCH(WATCH_SONG, song, 0xFFFF);
    if (sound_now == SPEAKER) { speaker_play(speaker_song(song), 0); return; }
    song_midi = song;
    song_opl = song + 15;
    song_read();
    track_beat = 0x60;
    if (with_opl) { fm_song(song); return; }
    midi_quiet_all();
    midi_song(song);
}

uint16_t song_play(void)
{
    if (!song_playing) return 1;
    if (with_opl) return fm_play();
    return effects_from_midi ? midi_effects_play() : midi_play();
}

/* ---- while paused, the cards that do one at a time can be set for the other ---- */
#define SWAP_TEXT 0x508A
#define TEXT_PRESS_S 0x50A7
#define TEXT_PRESS_M 0x50C4
#define swap_string V16(0x4F3E)
enum { KEY_S = 0x1F, KEY_M = 0x32 };

// @lift 9843 near junk cx si di es flags
/* the key to press */
void music_text_set(void)
{
    const uint16_t text = does_music == 0xFF ? TEXT_PRESS_S : TEXT_PRESS_M;
    for (int i = 0; i < 29; i++) V8(SWAP_TEXT + i) = V8(text + i);
}

// @lift 97B1 near junk ax cx dx si di bp es flags
/* (_mfxInitSwap) */
void music_text(void)
{
    if (!sound_now) return;
    music_text_set();
    swap_string = str_add(SWAP_TEXT, 20, 168, CLEAR | FONT_LARGE);
    if (!swap_string) fatal(0x97CC);    /* Out of string space */
}

// @lift 97D6 near junk ax flags
void music_text_off(void) { if (sound_now) str_remove(swap_string); }

// @lift 97E4 near junk ax bx cx dx si di bp es flags
/* S for effects, M for music */
void music_keys(void)
{
    if (is_paused != 0xFF || !sound_now || does_both == 0xFF || key_down(KEY_CTRL)) return;
    if (does_music == 0xFF) {
        if (!key_pressed(KEY_S)) return;
        sound_end();
        sound_effects_begin();
        play_sound(0);
    } else {
        if (!key_pressed(KEY_M)) return;
        sound_effects_end();
        sound_begin(sound_now);
        music_play(0);
    }
    music_text_set();
}
