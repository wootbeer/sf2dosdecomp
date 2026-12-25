/* between.h - poses in between two of a fighter's (between.c) */
#ifndef PORT_BETWEEN_H
#define PORT_BETWEEN_H
#include <stdint.h>

#define BETWEEN_SIDE 256
#define LARGEST 3
/* a, b: a fighter at two frames, w x h of the game's colours, 0 where nothing is. dac: those colours, as in the VGA.
 * The picture k/of of the way back from b to a, n times as large, up to LARGEST. round: as in larger.h. NULL: they are too different, or too large */
const uint8_t *between(const uint8_t *a, const uint8_t *b, int w, int h, int k, int of, const uint8_t *dac, int n, int round);
#endif
