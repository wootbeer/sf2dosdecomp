/* clk.c - what the 50 Hz tick keeps: the blinking of text, and a countdown */
#include "x86.h"
#include "fight.h"
#include "train.h"

#define blink_fast V8(0x169C)           /* FFh for 10 ticks of every 20, then 0 */
#define blink_slow_tick V8(0x169F)
#define blink_fast_tick V8(0x16A0)
#define countdown V16(0x168E)           /* ticks left */
#define countdown_on V8(0x169D)         /* FFh: counting */
#define countdown_done V8(0x169E)       /* FFh: it reached 0 */

/* one tick of a blink of `period` ticks, on for the first `on` */
static void blink(uint8_t *tick, uint8_t *state, int on, int period)
{
    al = *tick + 1;
    ah = al < on ? 0xFF : 0;
    set_cf(al < period); set_zf(al >= period);
    if (al >= period) al = 0;
    *tick = al;
    *state = ah;
}

// @lift 2BC4 near
/* the two blinks, each tick */
void blink_tick(void)
{
    blink(&blink_slow_tick, &blink_slow, 30, 50);
    blink(&blink_fast_tick, &blink_fast, 10, 20);
}

// @lift 2AF2 near
/* start the countdown: ax in halves of a second */
void countdown_start(void)
{
    uint32_t ticks = (uint32_t)ax * 25;
    countdown = (uint16_t)ticks;
    countdown_done = 0;
    countdown_on = 0xFF;
    set_cf(ticks > 0xFFFF);
}

// @lift 2B0E near
void countdown_stop(void)
{
    countdown_on = 0;
}

// @lift 2BA9 near
/* the countdown, each tick */
void countdown_tick(void)
{
    if (countdown_on != 0xFF) { set_cf(1); set_zf(0); return; }
    ax = --countdown;
    if (ax == 0) { countdown_on = 0; countdown_done = 0xFF; }
    set_cf(0); set_zf(ax == 0);
}

// @lift 2A8B near
/* start counting ticks */
void ticks_start(void)
{
    V8(0x16A2) = 0xFF;
    V16(0x1696) = 0;
    V16(0x1698) = 0x7FFF;
}

#define frame_ticks V8(0x16A1)          /* ticks since the last frame began */

// @lift 2A9D near
/* a new frame */
void frame_begin(void)
{
    V8(0x16A3) = ~V8(0x16A3);
    frame_ticks = 0;
}

// @lift 2AA7 near nocheck
/* wait until the frame has lasted 5 ticks, 50 a second, so 10 frames a second at most */
void frame_wait(void)
{
    while (frame_ticks < 5) idle();
    al = frame_ticks;
    flags_cmp(al, 5);
}

/* ---- the round's clock ---- */
#define clock_runs V8(0x37AB)          /* FFh */
#define clock_out V8(0x37AC)            /* FFh: time is up */
#define clock_seconds V8(0x37A9)

// @lift 7185 near
void clock_stop(void) { clock_runs = 0; }

// @lift 717F near
void clock_go(void) { clock_runs = 0xFF; }

// @lift 70F8 near junk flags
/* set it to ah seconds of al ticks. When there is no limit it stays as it was */
void clock_set(void)
{
    clock_stop();
    clock_out = 0;
    V8(0x37AD) = 0;
    if (V8(0x3235) != 0xFF) ah = 0;
    V8(0x37A8) = al;
    clock_seconds = ah;
    V8(0x37AA) = al;
}

// @lift 7119 near junk flags
/* show it (_clkInitDraw) */
void clock_show(void)
{
    bp = 0x4003; cx = 146; dx = 27;
    si = 0x37AE;                        /* its two digits */
    str_add();
    if (get_cf()) fatal(0x712A);
    ah = clock_seconds / 10; al = clock_seconds % 10;
    ax += 0x3030;
    V8(0x37AE) = ah;
    V8(0x37AF) = al;
}

// @lift 718B near junk flags
void clock_check(void)
{
    if (clock_runs == 0xFF && !clock_seconds) clock_out = 0xFF;
}

// @lift 7140 near junk ax flags
/* a tick of it. At 0 it stays (_clkInitDraw shows the two digits) */
void clock_tick(void)
{
    if (is_paused == 0xFF || clock_runs != 0xFF) return;
    if (training && !V8(0x322E) && stage < CARS) return;        /* in a round of a fight */
    al = V8(0x37A8) - 1;                /* ticks left in this second */
    if (!al) {
        al = V8(0x37AA);
        if (clock_seconds) clock_seconds--;
    }
    V8(0x37A8) = al;
    ah = clock_seconds / 10; al = clock_seconds % 10;
    ax += 0x3030;
    V8(0x37AE) = ah;
    V8(0x37AF) = al;
}

#define frame_average V16(0x1690)       /* halfway between the longest and the shortest */
#define frame_time V16(0x1694)          /* how long the last took: in 70ths of a second */
#define frame_longest V16(0x1696)
#define frame_shortest V16(0x1698)

// @lift 2AAF near junk flags
/* the end of a frame: how long it took */
void frame_end(void)
{
    uint16_t t;
    V16(0x1692) = (int8_t)frame_ticks;
    t = ((uint32_t)V16(0x1692) * 358) >> 8;
    frame_time = t;
    if (!--V8(0x16A2)) ticks_start();
    if (t > frame_longest) frame_longest = t;
    if (t < frame_shortest) frame_shortest = t;
    frame_average = (uint16_t)(frame_longest + frame_shortest) >> 1;
}
