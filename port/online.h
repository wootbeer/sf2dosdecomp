/* online.h - two PCs that play one game (online.c). The packets are in net.c */
#ifndef PORT_ONLINE_H
#define PORT_ONLINE_H
#include <SDL.h>
#include <stdint.h>

extern int hurry;                       /* the title is skipped: 1 and the frames so far, or 0 */
extern double slower;                   /* how much longer a frame takes, as the other PC is behind. 1: no longer */

void online_forget(void);
void online_begin(void);                /* the PC was turned on: make it the same on both */
void online_run(void);                  /* run the game, in place of eng_clock_run_frame. It never returns */
void online_hurry(void);                /* at each frame, while hurry */
void online_frame(void);                /* at each frame after that */
void online_parts(void);                /* for moment.h */
void network(void);                     /* at each frame, also when alone: host, join and leave, and the menu's lines */
int is_own_key(SDL_Scancode k);         /* this player fights with it */
#endif
