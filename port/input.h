/* input.h - the keyboard, the gamepads and the touch screen, as keys of the PC (input.c) */
#ifndef PORT_INPUT_H
#define PORT_INPUT_H
#include <SDL.h>
#include <stdint.h>

/* what is held on a gamepad or the touch screen. what: directions and the two buttons, as the game's KEYS_1 has them.
 * six: a bit for each of the six buttons, as in game/six.h */
typedef struct { int what, six, start, back; } Pressed;
int pad_now(int n, Pressed *p);         /* gamepad 0 or 1. 0: there is none */
Pressed screen_now(void);
int pads_direction(void);               /* what is held on either: MENU_UP to MENU_RIGHT, or 0 */
int pads_rewind(void);                  /* a left stick is pressed in */
void pads_find(void);
void pads_gone(void);
void phone_find(void);                  /* a phone can shake itself */

enum { KEYBOARD = 1 };                  /* who holds a key: a bit for the keyboard, and one for each source */
uint8_t pc_key(SDL_Scancode k);         /* a key's code on a PC, or 0 */
int six_key_of(int player, SDL_Scancode k);     /* which of the six it is, or -1 */
void key(uint8_t pc, int who, int down);
void key_event(SDL_Scancode k, int down);
void key_repeat(void);
void keyboard_up(void);
void touch_away(void);                  /* the touch controls are hidden now */

/* source n (gamepad 1, gamepad 2, touch screen) does this for the player */
void play(int n, int player, Pressed p);
void input_read(void);                  /* at each frame: play with the gamepads and the touch screen */
void input_esc(void);                   /* press the game's Esc for a moment */
int esc_now(void);                      /* online: is it pressed at this frame? */
void input_six(void);                   /* give the game the six buttons */
void input_wait(void);                  /* what is held on them now does not count until it was let go */
void input_up(void);                    /* let go of everything */
void input_forget(void);                /* the game starts anew and knows of nothing that is held */
void input_again(void);                 /* after a rewind: tell the game what is held on the keyboard */
void input_parts(void);                 /* for moment.h */

/* a hit in the fight (smooth.h): rumble and shake */
void hit(int player, int points, int left);
void hits_felt(uint32_t frame, int again);      /* online, when a frame is over */
#endif
