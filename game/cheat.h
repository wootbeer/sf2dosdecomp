/* cheat.h - an extra: cheats. The last two are the original's own, which are typed with Ctrl held while the game is
 * paused. While all are 0, as in the rig, the game is as it was */
#ifndef GAME_CHEAT_H
#define GAME_CHEAT_H
#include <stdint.h>

typedef struct {
    uint8_t never_hurt;                 /* bit 0: player 1, bit 1: player 2 */
    uint8_t one_hit;                    /* the same: one hit of his wins the round */
    uint8_t next_one;                   /* the next opponent against the computer: his place among the faces, from 1 */
    uint8_t endless;                    /* credits are not used up */
    uint8_t same;                       /* 3months: both may choose the same */
    uint8_t health_keys;                /* jenniemarie: F1 and F2 fill the players' health, F5 and F6 leave 1 of it */
} Cheats;
extern Cheats cheats;
#define SAME_FIGHTERS (same_fighters == 0xFF || cheats.same)
#endif
