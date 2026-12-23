/* pictures.h - an extra: the player's own pictures in place of the game's, from a folder called pictures (pictures.c) */
#ifndef PORT_PICTURES_H
#define PORT_PICTURES_H
#include <stdint.h>

#define PICTURES_MOST 4                 /* so many times as wide and high as the game's */
void pictures_folder(const char *path); /* look there, too, up to three. With a / at the end */
/* Each time it is turned on, the files are looked for again. game: the folder with the game's files. It gives how many can be used */
int pictures_on(int on, const char *game);
/* 1: the game gets them, too, in the size it has. 0: only what is below, which it never sees */
void pictures_in_game(int yes);

/* For a fight as it is shown (smooth.c). How many times as large the largest is, or 0: there is nothing to show but what the game has */
int pictures_times(void);
/* a colour of the 16 of a sprite, with `part` of 255 of another. seen: 255, or less where what is behind shines through */
typedef struct { uint8_t colour, other, part, seen; } Mixed;
/* sprite res, *times as wide and high as w and h, the game's. NULL: there is none */
const Mixed *pictures_sprite(uint16_t res, int w, int h, int *times);
/* the stage whose first strip is res, w wide: red, green and blue, *times as large. pal: its colours in the game, the original's and
 * the player's, from *first to 255, to see how far it has faded */
const uint8_t *pictures_stage(uint16_t res, int w, int *times, const uint8_t *pal[2], int *first);
#endif
