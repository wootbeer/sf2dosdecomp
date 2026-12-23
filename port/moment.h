/* moment.h - all of the game at a display frame, to go back to it exactly (moment.c): the virtual PC, the game's stack
 * (stack.h), and what the C keeps besides. For online play */
#ifndef PORT_MOMENT_H
#define PORT_MOMENT_H
#include <stddef.h>
#include <stdint.h>

#define MOMENTS 20                      /* the last ones are there */
/* n bytes at p are to be kept, too. version, or NULL: it changes when they do, so that moments can share a copy.
 * It goes back with them */
void moment_part(void *p, size_t n, uint32_t *version);
/* only while the game rests */
void moment_keep(uint32_t frame);
void moment_back(uint32_t frame);
uint64_t moment_hash(uint32_t frame);   /* of the PC */
void moment_forget(void);
#endif
