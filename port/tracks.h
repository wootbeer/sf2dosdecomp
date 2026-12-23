/* tracks.h - an extra: the player's own music, from a folder called music (tracks.c) */
#ifndef PORT_TRACKS_H
#define PORT_TRACKS_H

extern int tracks_on;
void tracks_folder(const char *path);   /* look there, too, up to three. With a / at the end */
/* the game plays a song now, 0 to 5, or -1: none. where: the stage of a fight, or -1 */
void tracks_song(int song, int where);
int tracks_playing(void);               /* one is heard instead of the game's */
void tracks_add(float *out, int n, float gain);         /* add the next n samples: left and right, at AUDIO_RATE */
#endif
