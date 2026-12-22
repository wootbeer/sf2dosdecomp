/* lift.h - the table of the routines written in C (game/lifted.c, made by tools/gen_lifted.py) */
#ifndef GAME_LIFT_H
#define GAME_LIFT_H
#include <stdint.h>

enum { RET_NEAR, RET_FAR, RET_IRET };           /* how a routine returns */
#define LIFT_NOCHECK 0x100                      /* or'd in: cannot be checked (it waits for a key) */

#define LIFT_SKIPS 0x200                        /* or'd in: may return to its caller's caller instead */

/* what a routine leaves junk in, that no caller uses: a bit for each register in the 8086's order, and */
enum { JUNK_ES = 0x100, JUNK_CF = 0x200, JUNK_ZF = 0x400, JUNK_AH = 0x800, JUNK_AL_IF_CF = 0x1000 };

enum { SEG_CODE, SEG_FX, SEG_SB };             /* the game, the AdLib's effects driver, SBDRIVER.DRV */
typedef struct Lifted { uint16_t off, seg; void (*fn)(void); const char *name; int ret, junk; } Lifted;
extern const Lifted lifted[];
extern const int nlifted;
#endif
