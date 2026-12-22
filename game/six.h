/* six.h - an extra: a button for each strength of punch and kick. The original has them all, but which one a
 * button gives is by the direction held: down light, sideways medium, up heavy. While six.on is 0, as in
 * the rig, the game is as it was */
#ifndef GAME_SIX_H
#define GAME_SIX_H
#include <stdint.h>

enum { SIX_LP = 1, SIX_MP = 2, SIX_HP = 4, SIX_LK = 8, SIX_MK = 0x10, SIX_HK = 0x20, SIX_PUNCHES = 7, SIX_KICKS = 0x38 };
typedef struct {
    uint8_t on;
    uint8_t now[2];                     /* input: what each player holds */
    /* the game's: held when last read; pressed since his last move, and the directions held then */
    uint8_t last[2], pressed[2], way[2];
} Six;
extern Six six;
#endif
