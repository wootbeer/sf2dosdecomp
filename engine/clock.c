/* clock.c - virtual time, the timer, the interrupt controller and the retrace (clock.h) */
#include "clock.h"
#include "machine.h"
#include "sound.h"
#include <string.h>

#define M eng_m

static uint64_t irqs;                           /* counts on through snapshots: only idle() uses it */
uint64_t eng_clock_irqs(void) { return irqs; }
static void (*on_frame)(void);
void eng_clock_on_frame(void (*fn)(void)) { on_frame = fn; }
void eng_clock_at(uint64_t when) { if (when < M.due) M.due = when; }

/* ---- interrupt controller ---- */
void eng_irq(int n) { M.pic_irr |= 1 << n; }

static void take_irq(void)
{
    for (int n = 0; n < 8; n++) {
        if (M.pic_isr & (1 << n)) return;       /* same or higher priority in service */
        if (M.pic_irr & ~M.pic_mask & (1 << n)) {
            M.pic_irr &= ~(1 << n);
            M.pic_isr |= 1 << n;
            irqs++;
            cpu_interrupt(8 + n);
            return;
        }
    }
}

uint8_t eng_pic_in(uint16_t p) { return p == 0x20 ? M.pic_irr : M.pic_mask; }
void eng_pic_out(uint16_t p, uint8_t v)
{
    if (p == 0x21) M.pic_mask = v;
    else if (v == 0x20) M.pic_isr &= M.pic_isr - 1;     /* end of the highest priority one */
}

/* ---- timer ---- */
static uint64_t period(int ch) { return (uint64_t)M.pit[ch].div * INS_PER_TICK; }

static uint16_t count(int ch)
{
    EngPit *t = &M.pit[ch];
    /* it is 1 down by the time a program can read it */
    return (uint16_t)(t->div - ((M.icount - t->start) / INS_PER_TICK + 1) % t->div);
}

uint8_t eng_pit_in(uint16_t p)
{
    EngPit *t = &M.pit[p & 3];
    uint16_t v = t->latched ? t->latch : count(p & 3);
    if (t->access == 1 || t->access == 2) { t->latched = 0; return t->access == 1 ? v : v >> 8; }
    uint8_t r = t->rstate ? v >> 8 : v;
    if (t->rstate) t->latched = 0;
    t->rstate ^= 1;
    return r;
}

void eng_pit_out(uint16_t p, uint8_t v)
{
    EngPit *t = &M.pit[p == 0x43 ? v >> 6 : p & 3];
    if (p == 0x43) {
        if (v >> 6 == 3) return;
        t->rstate = 0;
        if (!(v & 0x30)) { if (!t->latched) { t->latch = count(v >> 6); t->latched = 1; } return; }
        t->access = v >> 4 & 3; t->wstate = 0; t->latched = 0;
        return;
    }
    uint32_t d;
    if (t->access == 1) d = v;
    else if (t->access == 2) d = v << 8;
    else if (!t->wstate) { t->wlow = v; t->wstate = 1; return; }
    else { d = t->wlow | v << 8; t->wstate = 0; }
    t->div = d ? d : 0x10000;
    t->start = M.icount;
    if (t == &M.pit[0]) { M.tick_due = M.icount + period(0); eng_clock_at(M.tick_due); }
}

/* ---- the retrace: 400 lines of picture, 12 below it, 2 of retrace, the rest above ---- */
uint8_t eng_retrace_status(void)
{
    /* a frame is not begun while a check runs, so it may be past its end */
    uint64_t t = (M.icount - (M.frame_due - FRAME_INS)) % FRAME_INS;
    unsigned line = t / LINE_INS;
    int vr = line >= 412 && line < 414;
    return (vr ? 8 : 0) | (line >= 400 || t % LINE_INS >= LINE_INS * 4 / 5 ? 1 : 0);
}

/* ---- running ---- */
void eng_clock_reset(void)
{
    for (int i = 0; i < 3; i++) { M.pit[i].div = 0x10000; M.pit[i].access = 3; }
    M.pic_mask = 0xB8;                          /* timer, keyboard and disk on */
    M.tick_due = period(0);
    M.frame_due = FRAME_INS;
    M.due = 0;
}

void eng_clock_service(void)
{
    if (M.icount >= M.due) {
        if (M.icount >= M.tick_due) {
            eng_irq(0);
            M.tick_due += period(0);
            if (M.tick_due <= M.icount) M.tick_due = M.icount + period(0);
        }
        eng_sound_service();
        int frame = M.icount >= M.frame_due;
        if (frame) { M.frame_due += FRAME_INS; M.frame_no++; }
        M.due = M.tick_due < M.frame_due ? M.tick_due : M.frame_due;
        if (M.dsp_due && M.dsp_due < M.due) M.due = M.dsp_due;
        if (frame && on_frame) on_frame();
    }
    if (M.kq_n && !((M.pic_irr | M.pic_isr) & 2)) {
        M.port60 = M.kq[0]; memmove(M.kq, M.kq + 1, --M.kq_n); eng_irq(1);
    }
    if ((cpu.flags & F_IF) && (M.pic_irr & ~M.pic_mask)) take_irq();
}

int (*eng_clock_step_hook)(void);

int eng_clock_run_frame(void)
{
    uint64_t f0 = M.frame_no;
    while (M.frame_no == f0 && !M.exited) {
        if (cpu.halted) M.icount++;
        else if (!(eng_clock_step_hook && eng_clock_step_hook())) eng_step();
        eng_clock_service();
    }
    return !M.exited;
}
