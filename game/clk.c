/* clk.c - what the 50 Hz tick keeps: the blinking of text, and a countdown */
#include "x86.h"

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

#define frame_ticks V8(0x16A1)          /* timer interrupts since the last frame began */

// @lift 2A9D near
/* a new frame */
void frame_begin(void)
{
    V8(0x16A3) = ~V8(0x16A3);
    frame_ticks = 0;
}

// @lift 2AA7 near nocheck
/* wait until the frame has lasted 5 timer interrupts, so 38 frames a second at most */
void frame_wait(void)
{
    while (frame_ticks < 5) idle();
    al = frame_ticks;
    flags_cmp(al, 5);
}
