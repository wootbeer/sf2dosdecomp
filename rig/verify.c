/* verify.c - checks the C routines against the original (rig -v). At each call of one: the machine
 * is saved, the original runs to its return with no interrupts, its result is saved, the machine goes
 * back, the C runs, and the two results are compared. Then it goes back once more and the original
 * runs as usual, so a run with checks is the same as one without.
 *
 * A byte the original writes with the value it already had would not show if the C left it out. So
 * when there are such bytes, and the original did not read them first, they are changed and the C is
 * run and compared once more. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/lift.h"
#include "../game/x86.h"
#include "rig.h"

#define MAX_ROUTINES 2048
#define MAX_STEPS 200000000             /* a call that takes longer is waiting for an interrupt */

static struct { int calls, checks, fails, waits; } st[MAX_ROUTINES];
static EngMachine *before, *result;
static uint16_t flag_mask;
static int limit;
static uint8_t touched[1 << 20];

typedef struct { uint16_t ip, seg, stack; } Return;
static int returned(const Return *r) { return cpu.ip == r->ip && cpu.s[CS] == r->seg && sp == r->stack; }

/* bytes of memory that get what happens to be in a register, and that nothing reads */
#define JUNK_BYTES 20
static int junk_memory(uint32_t at[JUNK_BYTES])
{
    const uint16_t fx = lift_code_seg + 0x1086;         /* the AdLib's effects (game/adl.c) */
    int n = 0;
    for (int player = 0; player < 2; player++)          /* his last move. Only the computer looks at it */
        if (M16(game_dseg, player ? CONTROLS_2 : CONTROLS_1)) at[n++] = LIN(game_dseg, (player ? PLAYER_2 : PLAYER_1) + 0x18);
    at[n++] = LIN(game_dseg, 0x50F6);                   /* the high byte of the MT-32's effect */
    for (int voice = 0; voice < 11; voice++) at[n++] = LIN(game_dseg, 0x5214 + voice);  /* how loud, for the AdLib's music */
    at[n++] = LIN(fx, 0x24C + (M8(fx, 0x248) & 15));    /* the free place for the next effect */
    return n;
}
/* The one known difference: this does get read, and the C has 0 (adlib_fx_play) */
#define FX_LEFTOVER LIN(lift_code_seg + 0x1086, 0x25C)

/* make what l leaves as junk the same as in s, so it is not compared */
static void ignore_junk(const Lifted *l, const EngMachine *s)
{
    for (int r = 0; r < 8; r++) if (l->junk >> r & 1) cpu.r[r] = s->cpu.r[r];
    if (l->junk & JUNK_AH) ((uint8_t *)&cpu.r[AX])[1] = s->cpu.r[AX] >> 8;
    if (l->junk & JUNK_AL_IF_CF && s->cpu.flags & F_CF) al = s->cpu.r[AX];
    if (l->junk & JUNK_ES) es = s->cpu.s[ES];
    uint16_t f = (l->junk & JUNK_CF ? F_CF : 0) | (l->junk & JUNK_ZF ? F_ZF : 0);
    cpu.flags = (cpu.flags & ~f) | (s->cpu.flags & f);
    uint32_t at[JUNK_BYTES];
    for (int i = junk_memory(at); i--;) eng_m.mem[at[i]] = s->mem[at[i]];
    eng_m.mem[FX_LEFTOVER] = s->mem[FX_LEFTOVER];
}

static int run_and_compare(const Lifted *l, int i, const char *how)
{
    lift_verifying = 1;
    const uint16_t back = sp + 6;
    lift_run_c(l);
    if ((l->ret & 0xFF) == RET_IRET) while (sp != back) eng_step();     /* it went on to the BIOS's */
    lift_verifying = 0;
    ignore_junk(l, result);
    if (!eng_snap_diff(result, flag_mask, 0)) return 1;
    if (++st[i].fails <= 3) {
        fprintf(stderr, "MISMATCH %s (%04X), call %d%s:\n", l->name, l->off, st[i].checks, how);
        eng_snap_diff(result, flag_mask, 12);
    }
    return 0;
}

/* back to before the call, with the bytes the original wrote unread and unchanged made different;
   0 if there are none */
static int change_unread(void)
{
    int n = 0;
    uint32_t lo = LIN(before->cpu.s[SS], 0), hi = LIN(before->cpu.s[SS], before->cpu.r[SP]);
    eng_snap_put(before);
    for (int i = 0; i < cpu_ntouched; i++) {
        uint32_t a = cpu_touched_at[i];
        if (a >= 0xA0000 && (a >= 0xB0000 || before->vmode == VMODE_VESA)) continue;     /* not kept in mem */
        if (touched[a] == TOUCH_WRITE && !(a >= lo && a < hi) && result->mem[a] == before->mem[a]) { eng_m.mem[a] ^= 0xFF; n++; }
    }
    return n;
}

static int check(const Lifted *l)
{
    int i = (int)(l - lifted);
    if (lift_mode != LIFT_VERIFY || lift_verifying) return 0;
    /* only every other call, so that the routines it calls are reached by themselves too */
    if (st[i].calls++ & 1 || l->ret & LIFT_NOCHECK || st[i].waits) return -1;
    if (st[i].checks >= limit * 4 || (st[i].checks >= limit && st[i].calls % 20 != 1)) return -1;
    int near = (l->ret & 0xFF) == RET_NEAR;
    Return r = { M16(ss, sp), near ? cpu.s[CS] : M16(ss, sp + 2), (uint16_t)(sp + (near ? 2 : (l->ret & 0xFF) == RET_FAR ? 4 : 6)) };
    Return skip = { l->ret & LIFT_SKIPS ? M16(ss, sp + 2) : r.ip, r.seg, (uint16_t)(r.stack + (l->ret & LIFT_SKIPS ? 2 : 0)) };
    eng_snap_take(before);
    while (cpu_ntouched) touched[cpu_touched_at[--cpu_ntouched]] = 0;
    cpu_touched = touched;
    lift_busy = 1;
    for (long n = 0; !returned(&r) && !returned(&skip); n++) {
        if (n == MAX_STEPS) {           /* it can't be checked: go back and let it run */
            lift_busy = 0;
            cpu_touched = NULL;
            eng_snap_put(before);
            st[i].waits++;
            return -1;
        }
        if (cpu.s[CS] == lift_code_seg && lift_original) lift_original();
        eng_step();
    }
    lift_busy = 0;
    cpu_touched = NULL;
    eng_snap_take(result);
    st[i].checks++;
    eng_snap_put(before);
    if (run_and_compare(l, i, "") && change_unread()) run_and_compare(l, i, " (bytes it should overwrite were changed)");
    eng_snap_put(before);
    return -1;
}

/* ---- rig -j: the original, with other junk ---- */
/* Each time a routine marked junk returns, what it leaves as junk is changed. If the game then plays
 * the same, nothing uses it. */
static struct { Return ret; const Lifted *l; } inside[256];
static int ninside;

static int enter(const Lifted *l)
{
    if (l->junk && (l->ret & 0xFF) == RET_NEAR && ninside < 256) {
        inside[ninside].ret = (Return){ M16(ss, sp), cpu.s[CS], (uint16_t)(sp + 2) };
        inside[ninside++].l = l;
    }
    return -1;
}

static void leave(void)
{
    while (ninside && sp >= inside[ninside - 1].ret.stack) {
        const Lifted *l = inside[--ninside].l;
        if (!returned(&inside[ninside].ret)) continue;
        for (int r = 0; r < 8; r++) if (l->junk >> r & 1) cpu.r[r] ^= 0xFFFF;
        if (l->junk & JUNK_AH) cpu.r[AX] ^= 0xFF00;
        if (l->junk & JUNK_AL_IF_CF && cpu.flags & F_CF) cpu.r[AX] ^= 0xFF;
        if (l->junk & JUNK_ES) es ^= 0xFFFF;
        if (l->junk & JUNK_CF) cpu.flags ^= F_CF;
        if (l->junk & JUNK_ZF) cpu.flags ^= F_ZF;
        st[l - lifted].checks++;
        uint32_t at[JUNK_BYTES];
        for (int i = junk_memory(at); i--;) eng_m.mem[at[i]] ^= 0xFF;
    }
}

/* ---- which of the original's code ran ---- */
static uint8_t cov[0x10000];
static const char *cov_file;
static void original(void) { cov[cpu.ip] = 1; }

void verify_init(int strict, int lim, const char *covf)
{
    if (nlifted > MAX_ROUTINES) { fprintf(stderr, "too many routines\n"); exit(1); }
    before = eng_snap_new(); result = eng_snap_new();
    flag_mask = F_CF | F_ZF | (strict ? F_SF | F_OF | F_PF : 0);
    limit = lim;
    lift_check = lift_mode == LIFT_JUNK ? enter : check;
    if (lift_mode == LIFT_JUNK) { lift_original = leave; return; }
    if ((cov_file = covf)) lift_original = original;
}

static void save_coverage(void)
{
    /* add what earlier runs wrote, so several scripts add up */
    uint8_t old[0x10000];
    FILE *f = fopen(cov_file, "rb");
    if (f) { if (fread(old, 1, sizeof old, f) == sizeof old) for (int i = 0; i < 0x10000; i++) cov[i] |= old[i]; fclose(f); }
    if (!(f = fopen(cov_file, "wb"))) { perror(cov_file); return; }
    fwrite(cov, 1, sizeof cov, f);
    fclose(f);
}

int verify_report(int list)
{
    if (cov_file) save_coverage();
    if (lift_mode == LIFT_JUNK && list)
        for (int i = 0; i < nlifted; i++) if (lifted[i].junk) printf("  %04X %-24s %d times\n", lifted[i].off, lifted[i].name, st[i].checks);
    if (lift_mode != LIFT_VERIFY) return 0;
    int total = 0, bad = 0, used = 0;
    for (int i = 0; i < nlifted; i++) {
        total += st[i].checks; bad += st[i].fails; used += st[i].checks > 0;
        if (list) printf("  %04X %-24s %d checked\n", lifted[i].off, lifted[i].name, st[i].checks);
        if (st[i].waits) printf("  %04X %-24s not checked: the original waits for an interrupt\n", lifted[i].off, lifted[i].name);
        if (st[i].fails) printf("  %04X %-24s %d of %d calls differ\n", lifted[i].off, lifted[i].name, st[i].fails, st[i].checks);
    }
    printf("verify: %d routines in C, %d called, %d checks, %d differ\n", nlifted, used, total, bad);
    return bad;
}
