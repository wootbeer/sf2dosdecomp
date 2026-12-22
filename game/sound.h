/* sound.h - only for the files of the sound (snd.c, midi.c, fm.c, adl.c) and the checks of them. gme.h has what the
 * rest of the game uses.
 *
 * A song is read with song_load. While one plays, song_play gives its events at each tick of 1/192 second */
#ifndef GAME_SOUND_H
#define GAME_SOUND_H
#include "memory.h"

#define with_opl V8(0x50EF)             /* the music goes to an AdLib and not to MIDI */
#define card_unused V8(0x50F0)
#define song_seg V16(0x4F42)            /* the song that is read */
#define song_playing V8(0x51AA)         /* FFh */
#define song_tempo(n) V8(0x5B46 + (n))  /* not used */

/* ---- snd.c ---- */
void song_load(uint16_t res), song_free(void);

/* ---- the events of a MIDI file, for both (midi.c) ---- */
#define track_seg V16(0x51C1)
#define track_at V16(0x51C3)            /* the next event */
#define status_now V8(0x50FD)           /* the last event's first byte, for those that leave it out */
#define channel_now V8(0x50FE)
#define data_length V16(0x511F)         /* bytes after that */
uint16_t track_number(uint16_t seg, uint16_t *at);      /* a number, 7 bits in each byte */
int track_meta(uint8_t kind, uint16_t *at);             /* after FFh. 1: the end of the track */
void track_begin(uint16_t seg, uint16_t at, uint16_t tempo);    /* at the first event of the file there */
void track_headers(void);
int track_other(uint16_t *at, int *ended);              /* 1: the event was one for no channel, and is done */
void track_event(void);
uint16_t track_next(uint16_t at, int ended);            /* on to the next. Returns the ticks until it */

/* ---- an MT-32 (midi.c) ---- */
void midi_send(uint8_t v), midi_command(uint8_t v), midi_uart(void), midi_reset(void);
uint8_t midi_receive(void);
void midi_received(uint8_t v);
void midi_long(uint8_t first, uint16_t *at);
void mt32_message(uint16_t message), mt32_parts(void);
void midi_reset_1(void), midi_quiet_1(void), midi_reset_9(void), midi_quiet_9(void), midi_quiet_all(void), midi_quiet_8(void);
void midi_song_begin(uint16_t seg, uint16_t at, uint16_t tempo);
void midi_song(uint8_t n), midi_end(void), midi_silence(void);
uint16_t midi_play(void);               /* the ticks until it is to be called again */
#define effects_from_midi V8(0x51DE)    /* 1: the ticks are for the effects */
void midi_effects_begin(void), midi_effect(uint8_t n);
void midi_effect_event(uint16_t *at);
uint16_t midi_effects_play(void);

/* ---- an AdLib's music (fm.c) ---- */
void fm_write(uint8_t reg, uint8_t value);
void fm_clear(void), fm_drums(void), fm_mode(void);
uint8_t fm_pitch(uint8_t voice, uint16_t note, uint16_t bend, int on);
uint8_t voice_off(uint8_t v, uint8_t note, uint8_t loud);
void voice_on(uint8_t v, uint8_t note, uint8_t loud), voices_off(uint8_t note);
void fm_operator(uint8_t n, uint8_t voice, uint16_t sound), fm_feedback(uint16_t sound);
void voice_sound(uint8_t v, uint16_t first, uint16_t second), drum_sounds(void);
void voice_sounds_reset(void), voice_sounds(uint16_t list);
void fm_song_begin(uint16_t seg, uint16_t at, uint16_t tempo);
void fm_song(uint8_t n), fm_end(uint8_t note);
uint16_t fm_play(void);

/* ---- an AdLib's effects (adl.c) ---- */
void adlib_fx_begin(void), adlib_fx_end(void), adlib_fx_play(uint8_t n);

/* ---- the cards (snd.c) ---- */
void speaker_pitch(uint16_t pitch), speaker_stop(void), speaker_begin(void);
void sb_begin(void), sb_end(void), mt32_begin(void), mt32_and_sb_begin(void), mt32_and_sb_end(void), adlib_begin(void);
void song_end(uint8_t note), song_stop(void), song_read(void);
void speaker_effects(void), mt32_effects(void), adlib_effects(void), mt32_effects_end(void), adlib_effects_end(void);
void mt32_sound(uint8_t n), sb_sound(uint8_t n), speaker_sound(uint8_t n), adlib_sound(uint8_t n);
void mt32_sound_test(uint8_t n), sb_sound_test(uint8_t n), speaker_sound_test(uint8_t n), adlib_sound_test(uint8_t n);
void music_text_set(void);
#endif
