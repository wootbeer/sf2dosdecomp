/* rewind.h - an extra: going back in a fight (rewind.c) */
#ifndef PORT_REWIND_H
#define PORT_REWIND_H
#include <stdint.h>

#define REWIND_MOST 300                 /* frames of the game, 10 a second */
extern int rewind_on, rewind_skip;      /* skip: so many frames are not kept */
void rewind_frame(void);                /* a frame of a fight begins: keep the PC as it is */
void rewind_forget(void);
/* for a wide screen (smooth.h): what is shown at a frame, kept with it. They may be NULL */
extern uint8_t *(*rewind_picture)(void);
extern void (*rewind_show)(const uint8_t *);
int rewind_can(void);                   /* there is something to go back to: a fight, or one that ended just now */
/* Put the PC back as it was at the last frame kept, or `back` before that. It stops at the first. The later ones are
 * forgotten. After it, leave whatever C runs (longjmp) and call state_go_on (state.h). 1: that was not yet the first */
int rewind_to(int back);
#endif
