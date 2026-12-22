/* rig.h - what the rig's files share */
#ifndef RIG_H
#define RIG_H
#include "../game/lift.h"

void cpu_step(void);                    /* cpu.c: one original instruction */

/* verify.c. strict: compare all the arithmetic flags, not only CF and ZF. limit: checks per routine.
   cov: a file for which code ran, or NULL */
void verify_init(int strict, int limit, const char *cov);
int verify_report(int list);            /* returns how many checks differed; list: every routine's count */

#include <stdio.h>
void calls_init(FILE *f);              /* calls.c: write down what is drawn, loaded and played */
#endif
