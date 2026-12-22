/* extras.h - what the port adds to the game: its settings, and the menu for them (extras.c). As they
 * start, the game is as the original */
#ifndef PORT_EXTRAS_H
#define PORT_EXTRAS_H
#include <SDL.h>

typedef struct {
    int smooth;                         /* pictures in between the game's */
    int whole;                          /* make the pixels larger by a whole number only, and square */
    int lines;                          /* dark lines, as on a monitor of the time */
    int six;                            /* six buttons: a button for each strength of punch and kick */
    int bosses;                         /* the four bosses can be chosen */
    int training;                       /* health comes back, and the clock stands still */
    int speed;                          /* of the game, in hundredths: 50 to 150 */
    int rumble, shake;                  /* hits are felt in the gamepad, and hard ones shake the picture */
    int music, effects;                 /* loudness, 0 to 10 */
} Extras;
extern Extras extras;

void extras_load(const char *dir);      /* and save them there when they change */

enum { MENU_UP = 1, MENU_DOWN, MENU_LEFT, MENU_RIGHT, MENU_OK, MENU_BACK };
extern int menu_open;
void menu_key(int what);
void menu_touch(int x, int y);           /* a finger there */
void menu_text(SDL_Renderer *r, const char *s, int x, int y, int size);
void menu_draw_over(SDL_Renderer *r, SDL_Rect picture);
#endif
