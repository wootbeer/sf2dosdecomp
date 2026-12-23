/* touch.h - controls on a touch screen, as player 1 (touch.c) */
#ifndef PORT_TOUCH_H
#define PORT_TOUCH_H
#include <SDL.h>

enum { TOUCH_UP = 1, TOUCH_DOWN = 2, TOUCH_LEFT = 4, TOUCH_RIGHT = 8, TOUCH_BUTTON_1 = 0x20, TOUCH_BUTTON_2 = 0x40, TOUCH_START = 0x100, TOUCH_BACK = 0x200, TOUCH_REWIND = 0x400 };
typedef struct { int what, six; } Touch;        /* what is touched now: the bits above, and six buttons as in game/six.h */

extern int touch_shown;                 /* from the first touch until a key or gamepad is used */
extern int touch_chat;                  /* there is a button for it, in place of the one to rewind */
extern int touch_changed;               /* what it looks like did */
int touch_event(const SDL_Event *e);    /* 1: the extras' button was pressed, 2: the one for the chat */
void touch_none(void);
Touch touch_now(void);
void touch_draw(SDL_Renderer *r);
#endif
