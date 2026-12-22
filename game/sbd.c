/* sbd.c - what SBDRIVER.DRV does for the game. It is not a copy of it: the original programs the card and
 * goes on from its interrupts, where this has the engine play the whole sample */
#include "x86.h"
#include "../engine/sound.h"

// @lift sb:0000 far nocheck
/* bx: 3 begin, 6 play the sample at es:di (a VOC file's first block), 8 stop, 9 end */
void sb_driver(void)
{
    if (bx == 6) {
        /* its length, without the block's lowest byte. The original's mistake: it reads one byte late */
        const uint16_t size = (M8(es, di + 2) << 8 | M8(es, di + 3)) - 6;
        eng_sound_stop();
        eng_sound_play(LIN(es, di + 6), size, M8(es, di + 4));
    } else if (bx == 8 || bx == 9) eng_sound_stop();
}
