/* screen.h - how the picture looks: its colours, its edges, and the glass it is behind (screen.c) */
#ifndef PORT_SCREEN_H
#define PORT_SCREEN_H
#include <SDL.h>

enum { COLOURS_ORIGINAL, COLOURS_VIVID, COLOURS_SOFT, COLOURS_WARM, COLOURS_GREY, COLOURS_AMBER, COLOURS_GREEN, COLOURS };
void screen_colours(int which, uint8_t *rgb, int n);

/* three times as wide and high, with the corners of the pixels rounded. rgb: w * h * 3 bytes, out: 9 times that */
void screen_round(const uint8_t *rgb, int w, int h, uint8_t *out);

enum { SCREEN_OFF, SCREEN_LINES, SCREEN_CRT, SCREEN_CURVED, SCREENS };
void screen_forget(void);               /* the renderer has lost its textures */
/* draw it at `to`. rows: how many the game's picture has */
void screen_draw(SDL_Renderer *r, SDL_Texture *picture, SDL_Rect to, int rows, int which);
#endif
