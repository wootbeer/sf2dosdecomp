/* smooth.h - smooth motion (smooth.c): pictures in between the game's 10 a second */
#ifndef PORT_SMOOTH_H
#define PORT_SMOOTH_H
#include <stdint.h>

int smooth_is_narrow(void);             /* the stage is no wider than the game's screen */
void smooth_art_again(void);            /* the stages look different now */
void smooth_parts(void);                /* tell moment.h what of this goes back with the game */
void smooth_begin(void);                /* watch what the game draws */
extern int game_typing;                 /* it waits for a name or an answer to be typed */
extern double smooth_phase;             /* how far this display frame is over, 0 to 1 */
/* 200 rows in the game's colours: what to show at this display frame. glide: with motion in between, 2: and poses. wide: the most
 * columns, and then how many it has: 320, or that most in a fight. NULL: what the PC shows */
#define WIDE_MOST 560
const uint8_t *smooth_picture(int glide, int *wide);
/* The same with the player's own larger pictures: n times as wide and high, in red, green and blue. key: changes when it does.
 * NULL: nothing that is made of them is shown */
const uint8_t *smooth_large(int glide, int *wide, int n, uint32_t *key);
/* The game's colours again, but n times as wide and high (up to LARGEST, between.h), so that things glide by less than one of
 * its pixels. round: as in larger.h. flash, light: as flash_picture tells */
const uint8_t *smooth_fine(int glide, int *wide, int n, int round, uint32_t *key, const uint8_t **flash, int *light);
void smooth_stage_again(int own);       /* the same for the game, once it runs: draw all of the stage, in the player's own colours or its own */
void smooth_large_again(void);          /* draw it anew: the game went back */
/* what a screen of so many columns shows now, to be put back after the PC's memory was. The first allocates. NULL: it is not wide */
uint8_t *smooth_keep(int most);
void smooth_put_back(const uint8_t *kept);
/* the same size: where a fighter is who was hit just now, 1. NULL: nobody was. how: how much of it is left, to 255 */
extern int flash_on;
const uint8_t *flash_picture(int *how);
extern void (*on_hit)(int player, int points, int left);       /* a hit in a fight, and the health left */
/* for testing: at how many shown frames the layers did not add up to the game's own picture */
extern long smooth_shown, smooth_wrong;
#endif
