/* show.h - the picture in the window (show.c) */
#ifndef PORT_SHOW_H
#define PORT_SHOW_H
#include <stdint.h>

extern int show_again;                  /* draw it even if the game's picture is the same */
extern int shakes;                      /* display frames left */
extern int rewinding;
extern int holds;                       /* a fight was loaded: keep the last picture until there is a wide one */

int show(void);                         /* 0: nothing has changed, so the window was left as it is */
void show_lost(void);                   /* the textures are gone */
int columns(void);                      /* how many of the game's pixels fill the window. 320: no wide screen */
uint8_t *keep_picture(void);            /* for rewind.h */
void widen(void);                       /* give the window the shape for the wide screen, or take it away */
void full_screen(void);
#endif
