/* smooth.h - smooth motion (smooth.c): pictures in between the game's 10 a second */
#ifndef PORT_SMOOTH_H
#define PORT_SMOOTH_H
#include <stdint.h>

void smooth_begin(void);                /* watch what the game draws */
extern int game_typing;                 /* it waits for a name or an answer to be typed */
/* 320 x 200, in the game's colours: what to show at this display frame. glide: with motion in between. NULL: what the
 * PC shows */
const uint8_t *smooth_picture(int glide);
/* the same size: where a fighter is who was hit just now, 1. NULL: nobody was. how: how much of it is left, to 255 */
extern int flash_on;
const uint8_t *flash_picture(int *how);
extern void (*on_hit)(int player, int points, int left);       /* a hit in a fight, and the health left */
/* for testing: at how many shown frames the layers did not add up to the game's own picture */
extern long smooth_shown, smooth_wrong;
#endif
