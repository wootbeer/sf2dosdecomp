/* lift.h - the table of the routines written in C (game/lifted.c, made by tools/gen_lifted.py) */
#ifndef GAME_LIFT_H
#define GAME_LIFT_H
#include <stdint.h>

enum { RET_NEAR, RET_FAR, RET_IRET };           /* how a routine returns */
#define LIFT_NOCHECK 0x100                      /* or'd in: cannot be checked (it waits for a key) */

typedef struct Lifted { uint16_t off; void (*fn)(void); const char *name; int ret; } Lifted;
extern const Lifted lifted[];
extern const int nlifted;
#endif
