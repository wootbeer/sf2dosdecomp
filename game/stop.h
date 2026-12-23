/* stop.h - an extra: hit stop. When a hit lands, the fighters and their shots stand still for 1 to 3 frames, and the
 * harder it is the longer. The rest goes on. While hit_stop is 0, as in the rig, the game is as it was */
#ifndef GAME_STOP_H
#define GAME_STOP_H
#include <stdint.h>

extern uint8_t hit_stop;
extern uint8_t all_still;               /* in this frame they do */
/* frames left. It is a byte of the PC that the game has no use for, so a saved fight has it too */
#define stop_left clock_unused
#endif
