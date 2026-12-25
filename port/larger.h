/* larger.h - a picture of the game's colours, made larger (larger.c) */
#ifndef PORT_LARGER_H
#define PORT_LARGER_H
#include <stdint.h>

/* p, w x h, becomes n times as wide and high at `to`. round: with the corners of the pixels rounded, as screen_round does; n is
 * 3 then. outside: the colour around the picture, or -1: that of its edge */
void larger(const uint8_t *p, int w, int h, int n, int round, int outside, uint8_t *to);
#endif
