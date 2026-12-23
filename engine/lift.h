/* lift.h - runs the C routines in place of the original's (lift.c) */
#ifndef ENG_LIFT_H
#define ENG_LIFT_H
#include "../game/lift.h"

#define LIFT_SENTINEL 0xFFFF            /* the return address the C gives code it calls */

enum { LIFT_OFF, LIFT_C, LIFT_VERIFY, LIFT_JUNK };
extern int lift_mode;
extern int lift_busy;                   /* the original runs for a check: no C, no interrupts */
extern int lift_verifying;              /* the C runs for a check: no interrupts, no check inside it */
extern uint16_t lift_code_seg;

void lift_init(int mode);               /* after eng_dos_load */
extern int lift_fast;                   /* the original's instructions in the time of one (1) */
int lift_hook(void);                    /* at each step: 1 if a C routine ran */
void lift_run_c(const Lifted *l);       /* run l's C and do its return */
extern int lift_jumped;                 /* the routine left with jmp_far */
extern void (*lift_ended)(void);        /* the game exits to DOS from inside C. It must not return. NULL: it goes on */

/* the rig's checker: NULL, or called when a C routine is reached; 1 if it ran it,
   0 to run the C, -1 to run the original */
extern int (*lift_check)(const Lifted *l);
/* told of each original instruction about to run, or NULL */
extern void (*lift_original)(void);
#endif
