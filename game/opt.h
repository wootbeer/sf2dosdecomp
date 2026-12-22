/* opt.h - only for opt.c, sys.c and the checks of them */
#ifndef GAME_OPT_H
#define GAME_OPT_H
#include "gme.h"

/* what can be chosen on a screen */
typedef struct __attribute__((packed, may_alias)) {
    uint16_t sprite, x, y, colours;
    uint8_t up, down, left, right;      /* the next one that way */
} Item;

/* The options' items are in rows, and one is a row (times 16) and a column. A row is shown with the column that is
 * set marked. `away` is the rows from the cursor to it (times 16), 0 if it is there */
enum { NO_COLUMN = 0xFF };
void option_level_change(Side *s, Side *other, int column);
void option_bar(uint8_t level, const Item *i, uint8_t away);
uint8_t option_find_controls(uint8_t state, uint16_t kind);
void option_set_controls(int player, uint8_t column);
void option_number(uint8_t n, const Item *i);
uint8_t option_shown(int row, uint8_t away);            /* the column to mark, or NO_COLUMN */
int option_press(int row, Item *i);                     /* 1: leave the options */
void options_items(void), options_draw(void);
void options_cursor(Object *o);
int options_move(uint8_t directions);                   /* 1: something changed */
void cards_draw(uint8_t at);
uint16_t card_screen(void);                             /* the picture of the card */
void stick_dot(Object *o), stick_squares(void);
void stick_square(int player, uint16_t x, uint16_t name, uint16_t press), stick_centre_now(int player);
void keys_screen(int player);
uint8_t key_code(void);                                 /* a key that was pressed, or 80h */
uint16_t key_name(uint8_t key);                         /* the text, or 0 if it is only a letter */
uint8_t key_letter(uint8_t key);
#endif
