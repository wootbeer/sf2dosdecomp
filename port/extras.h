/* extras.h - what the port adds to the game: its settings, and the menu for them (extras.c). As they
 * start, the game is as the original */
#ifndef PORT_EXTRAS_H
#define PORT_EXTRAS_H
#include <SDL.h>

typedef struct {
    int smooth;                         /* pictures in between the game's. 2: with new poses, too */
    int whole;                          /* make the pixels larger by a whole number only, and square */
    int screen, colours, edges;         /* a monitor of the time, other colours, and round corners: screen.h */
    int six;                            /* six buttons: a button for each strength of punch and kick */
    int bosses;                         /* the four bosses can be chosen */
    int training;                       /* health comes back, and the clock stands still */
    int rewind;                         /* going back in a fight (rewind.h) */
    int speed;                          /* of the game, in hundredths: 50 to 150 */
    int flash, stop;                    /* who is hit lights up, and all stand still for a moment */
    int rumble, shake;                  /* hits are felt in the gamepad or the phone, and hard ones shake the picture */
    int music, effects;                 /* loudness, 0 to 10 */
    int pictures;                       /* the player's own: pictures.h */
    int wide;                           /* a wide screen shows more of the stage */
    int many, reverb, tracks;           /* effects do not cut each other off, an echo, and the player's own music: audio.h */
    int never_hurt, one_hit, opponent, credits, same, health_keys;      /* cheats: game/cheat.h */
} Extras;
extern Extras extras;
extern int six_ruled;                   /* online the host says if there are six buttons. -1: this player */
int six_buttons(void);

/* what each button of a gamepad does: nothing, or button 1 or 2, or with six buttons which of the six (1 to 6: light,
 * medium and heavy punch, then kick) */
enum { PAD_BX, PAD_BY, PAD_BA, PAD_BB, PAD_LB, PAD_RB, PAD_LT, PAD_RT, PAD_BUTTONS };
extern uint8_t pad_does[2][2][PAD_BUTTONS];     /* [gamepad][six buttons on] */

int extras_argument(const char *s);     /* from the command line, without its --. 0: it is not one of these */
void extras_usage(char *to, size_t most);
void extras_load(const char *dir);      /* after the arguments. And save them there when they change */

enum { MENU_UP = 1, MENU_DOWN, MENU_LEFT, MENU_RIGHT, MENU_OK, MENU_BACK };
extern int menu_open;
enum { ASK_SAVE = 1, ASK_LOAD, ASK_ESC, ASK_HOST, ASK_JOIN, ASK_LEAVE, ASK_CHAT };
extern int menu_asks, fight_slot;       /* what the player chose to do: with a saved fight (state.h), and which, the game's Esc key, or online */
#define NET_LINES 3
extern char my_name[], join_address[], net_lines[NET_LINES][40];        /* online: net.h. The lines tell how it goes */
int menu_type(const SDL_Event *e);      /* 1: it was for a text that is typed in the menu */
int menu_typing(void);
void menu_say(const char *text);        /* show it over the game for a while */
int menu_said(void);                    /* at each frame: 1 if it is over now */
void menu_key(int what);
void menu_touch(int x, int y);           /* a finger there */
void menu_text(SDL_Renderer *r, const char *s, int x, int y, int size);
void menu_draw_over(SDL_Renderer *r, SDL_Rect picture);
#endif
