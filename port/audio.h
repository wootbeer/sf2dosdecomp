/* audio.h - the sound of what the game sends the cards (audio.c) */
#ifndef PORT_AUDIO_H
#define PORT_AUDIO_H
#include <stddef.h>
#include <stdint.h>

#define AUDIO_RATE 48000
#define AUDIO_MOST 8192                 /* samples kept at once */

extern double audio_music, audio_effects;       /* loudness, 0 to 1 */
extern int audio_many;                  /* a new effect of the Sound Blaster does not cut off the last ones */
enum { NO_REVERB, ROOM, HALL };
extern int audio_reverb;
void audio_begin(void);                 /* from now on, hear the engine's sound cards */
/* the engine was put back to another time: quiet, until the game plays something. same_song: it plays on where it was */
void audio_again(int same_song);
/* the sound from the last call to now, as AUDIO_RATE * stretch samples a second: left and right, 16 bits */
int audio_take(int16_t *out, int most, double stretch);

void audio_song(int song, int where);   /* as tracks_song, at its time */
/* Online: what the game sends waits for audio_frame, after each frame. audio_back is called before the game goes back a
 * few frames, then for each audio_frame(1), which makes no sound, and at last audio_forward: what sounds then is put
 * right. The state goes back with the game (moment.h) */
extern int audio_waits;
void audio_frame(int again);
void audio_state(void **p, size_t *n);
void audio_back(void);
void audio_forward(void);
#endif
