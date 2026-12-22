/* controls.h - the keyboard, the joysticks, and what each player does with them (ctl.c) */
#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H
#include "memory.h"

/* what is pressed, whatever it is pressed on. A button's bit comes with CTL_BUTTON */
enum { CTL_UP = 1, CTL_DOWN = 2, CTL_LEFT = 4, CTL_RIGHT = 8, CTL_DIRECTIONS = 0xF, CTL_BUTTON = 0x10,
       CTL_PUNCH = 0x20, CTL_KICK = 0x40, CTL_BUTTONS = 0xF0 };
/* which kind of controls */
enum { KIND_NONE = 0, KIND_STICK_1 = 2, KIND_STICK_2 = 4, KIND_KEYS_1 = 6, KIND_KEYS_2 = 8 };

typedef struct __attribute__((packed, may_alias)) {
    uint16_t kind, kind_before;
    uint8_t now;                        /* CTL_: directions held, and buttons newly pressed */
    uint8_t seen;                       /* `now` when the screen for choosing fighters last looked */
    uint8_t state;                      /* CTL_IS_... */
    uint8_t last;                       /* CTL_: held */
    uint8_t buttons;                    /* pressed since he last chose a move */
} Controls;
/* pressed until someone asks, new until `now` is read */
enum { CTL_IS_PRESSED = 1, CTL_IS_HELD = 2, CTL_IS_TWO_BUTTONS = 4, CTL_IS_NEW = 8 };
#define controls_of(player) ((Controls *)&V8((player) ? CONTROLS_2 : CONTROLS_1))       /* player: 0 or 1 */

typedef struct __attribute__((packed, may_alias)) {
    uint8_t buttons;                    /* bits of the game port: 10h to 80h its buttons, 1 to 8 its lines */
    uint8_t line_x, line_y;
    uint8_t now;                        /* CTL_, or STICK_IS_OFF */
    uint16_t reach_x, reach_y;          /* x and y go to plus and minus these */
    uint16_t dead;                      /* so far from the centre is nothing yet */
    uint16_t read_x, read_y;
    int16_t x, y;
    uint16_t centre_x, centre_y;
} Stick;
_Static_assert(sizeof(Stick) == 22, "a joystick");
enum { STICK_IS_OFF = 0x80 };
#define stick_of(player) ((Stick *)&V8((player) ? STICK_2 : STICK_1))

/* ---- keys, by scan code ---- */
int key_any(void);                      /* 1: one was pressed since last asked */
int key_pressed(uint8_t key);           /* this one was */
int key_find(void);                     /* one that was, or -1 */
uint8_t key_char(void);                 /* the character of one that was, or 0 */
void key_clear_all(void);
void ctl_reset_keys(void);

/* ---- the players' controls ---- */
void ctl_defaults(int loaded);          /* which they have. loaded: from CONFIG.SF2 */
int ctl_missing(uint16_t kind);         /* 1: a joystick that is not there */
enum { PLAYER_ONE = 1, PLAYER_TWO = 2, ESCAPE = 0x80 };
void ctl_assign(int players);           /* who plays: the others get none */
void ctl_stop(void);                    /* forget what was pressed, until ctl_paused is cleared */
void ctl_read_both(void);
uint8_t ctl_directions(void);           /* those either player presses */
uint8_t ctl_buttons_pressed(void);      /* who pressed one since last asked, or ESCAPE */
uint8_t ctl_buttons_or_enter(void);     /* the same, and Enter counts as player 1's */

/* ---- what they pressed lately, for special moves ---- */
void log_clear_both(void);
void log_add(int player, uint8_t pressed);
int ctl_find_special(int player, uint16_t specials);    /* which of his 4 he just did, or -1 */
int ctl_pattern(const uint8_t *steps, int player);      /* he did these steps */

/* ---- joysticks ---- */
void stick_none(void);
void stick_centre(Stick *s);            /* where it is now is its centre */
void stick_place(Stick *s);             /* from what was read */
void stick_bits(Stick *s);              /* from its place and buttons */

/* only for ctl.c and the checks of it */
void ctl_clear(int player), ctl_read(int player), log_clear(uint16_t log, uint16_t entries);
int ctl_button(int player);
uint8_t ctl_read_stick(int player), ctl_read_keys(uint16_t keys);
#endif
