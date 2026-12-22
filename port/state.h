/* state.h - saved fights: the whole virtual PC in a file (state.c) */
#ifndef PORT_STATE_H
#define PORT_STATE_H
#include <stddef.h>

#define STATES 5
void state_begin(const char *dir);      /* where to keep them. After it, fights can be saved */
int state_can_save(void);               /* a fight goes on */
void state_save(int n);                 /* when its next frame begins, a tenth of a second at most */
extern void (*state_saved)(int good);   /* told then */
/* put the PC back as it was in state n. 0: there is none that can be used, and nothing has changed. Otherwise leave
 * whatever C runs (longjmp), and call state_go_on */
int state_load(int n);
void state_go_on(int same_song);         /* 1: the music goes on, and does not begin again */
int state_text(int n, char *text, size_t most);         /* who fights whom. 0: there is none */
#endif
