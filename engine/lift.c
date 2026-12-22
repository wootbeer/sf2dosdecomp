/* lift.c - runs the C routines in place of the original's (lift.h). When the machine reaches the
 * address of a routine that is in C, the C runs and its return is done for it. The C can call
 * original routines and interrupts back, through the machine. */
#include <stdio.h>
#include <stdlib.h>
#include "lift.h"
#include "clock.h"
#include "machine.h"
#include "../game/x86.h"

uint16_t game_dseg, lift_code_seg;
int lift_mode, lift_busy, lift_verifying, lift_fast = 1;
int (*lift_check)(const Lifted *l);
void (*lift_original)(void);

static const Lifted *at[3][0x10000];            /* by segment (SEG_...) and offset */
static int seg_of(uint16_t cs)
{
    if (cs == lift_code_seg) return SEG_CODE;
    if (cs == (uint16_t)(lift_code_seg + 0x1086)) return SEG_FX;
    return cs && cs == M16(lift_code_seg, 0x9CD4) ? SEG_SB : -1;    /* where the game loaded it */
}
static int jumped;                              /* the routine left with jmp_far */
static jmp_buf *exit_to;
void lift_on_exit(jmp_buf *j) { exit_to = j; }

void lift_init(int mode)
{
    lift_code_seg = eng_load_seg;
    game_dseg = eng_load_seg + GAME_DATA_PARA;
    lift_mode = mode;
    for (int i = 0; i < nlifted; i++) at[lifted[i].seg][lifted[i].off] = &lifted[i];
    eng_clock_step_hook = lift_hook;
}

void lift_run_c(const Lifted *l)
{
    int outer = jumped, how = l->ret & 0xFF;
    jumped = 0;
    l->fn();
    if (!jumped) {
        cpu.ip = pop16();
        if (how != RET_NEAR) cpu.s[CS] = pop16();
        if (how == RET_IRET) cpu.flags = (pop16() & 0x0FD5) | 0xF002;
    }
    jumped = outer;
}

int lift_hook(void)
{
    const Lifted *l;
    for (int n = lift_fast;; eng_icount--) {
        const int seg = seg_of(cpu.s[CS]);
        if (seg < 0) return 0;
        if ((l = lift_mode && !lift_busy ? at[seg][cpu.ip] : NULL) && (seg != SEG_SB || lift_mode == LIFT_C)) break;   /* only a stand-in: see sbd.c */
        if (seg) return 0;
        if (lift_original) lift_original();
        if (--n <= 0) return 0;
        eng_step();
        if (cpu.ip == LIFT_SENTINEL) return 1;
    }
    if (lift_check) {
        int done = lift_check(l);
        if (done > 0) return 1;
        if (done < 0) { if (lift_original) lift_original(); return 0; }
    }
    lift_run_c(l);
    eng_icount++;                               /* the C takes no time yet: see docs/CONVERTING.md */
    return 1;
}

static void service(void)
{
    if (lift_verifying || lift_busy) return;
    eng_clock_service();
    if (eng_m.exited && exit_to) longjmp(*exit_to, 2);
}

/* run the machine until what was called has returned, with the stack at s0 */
static void run_back(uint16_t s0)
{
    while (!(cpu.s[CS] == lift_code_seg && cpu.ip == LIFT_SENTINEL && sp == s0)) {
        if (cpu.halted) eng_icount++;
        else if (!lift_hook()) eng_step();
        service();
    }
}

void call_asm(uint16_t off)
{
    uint16_t s0 = sp, ip = cpu.ip;
    push16(LIFT_SENTINEL);
    cpu.s[CS] = lift_code_seg; cpu.ip = off;
    run_back(s0);
    cpu.ip = ip;
}

void call_far(uint16_t seg, uint16_t off, int pushf)
{
    uint16_t s0 = sp, ip = cpu.ip, cs = cpu.s[CS];
    if (pushf) push16(cpu.flags);
    push16(lift_code_seg); push16(LIFT_SENTINEL);
    cpu.s[CS] = seg; cpu.ip = off;
    run_back(s0);
    cpu.ip = ip; cpu.s[CS] = cs;
}

void dos_int(int n)
{
    uint16_t s0 = sp, ip = cpu.ip, cs = cpu.s[CS];
    cpu.s[CS] = lift_code_seg; cpu.ip = LIFT_SENTINEL;
    cpu_interrupt(n);
    run_back(s0);
    cpu.ip = ip; cpu.s[CS] = cs;
}

void jmp_far(uint16_t seg, uint16_t off) { cpu.s[CS] = seg; cpu.ip = off; jumped = 1; }

/* let n instructions' time pass, and run the interrupts that come due */
void spend(int n)
{
    uint16_t s0 = sp, ip = cpu.ip, cs = cpu.s[CS];
    eng_icount += n;
    if (lift_verifying || lift_busy) return;
    cpu.s[CS] = lift_code_seg; cpu.ip = LIFT_SENTINEL;
    service();
    run_back(s0);
    cpu.ip = ip; cpu.s[CS] = cs;
}

void idle(void)
{
    uint64_t n = eng_clock_irqs();
    do spend(8); while (eng_clock_irqs() == n && !lift_verifying);
}
