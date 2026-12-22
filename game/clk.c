/* clk.c - time: the blinking of text, a countdown, how long the frames take, and the round's clock.
 *
 * The timer interrupts 50 times a second, which is a tick, and calls the ..._tick routines */
#include "memory.h"
#include "fight.h"
#include "gme.h"
#include "train.h"

/* ---- blinking ---- */

/* a tick of something that is on for the first `on` of every `period` */
static void blink(uint8_t *tick, uint8_t *state, int on, int period)
{
    const int now = *tick + 1;
    *state = now < on ? 0xFF : 0;
    *tick = now < period ? now : 0;
}

// @lift 2BC4 near junk ax flags
void blink_tick(void)
{
    blink(&blink_slow_tick, &blink_slow, 30, 50);
    blink(&blink_fast_tick, &blink_fast, 10, 20);
}

/* ---- the countdown ---- */

void countdown_start(uint16_t halves)
{
    countdown = halves * 25;
    countdown_done = 0;
    countdown_on = 0xFF;
}

// @lift 2B0E near junk flags
void countdown_stop(void) { countdown_on = 0; }

// @lift 2BA9 near junk ax flags
void countdown_tick(void)
{
    if (countdown_on != 0xFF || --countdown) return;
    countdown_on = 0;
    countdown_done = 0xFF;
}

/* ---- how long the frames take ---- */

// @lift 2A8B near junk flags
/* begin with new longest and shortest ones */
void ticks_start(void)
{
    frames_to_reset = 0xFF;
    frame_longest = 0;
    frame_shortest = 0x7FFF;
}

// @lift 2A9D near junk flags
void frame_begin(void)
{
    frame_odd = ~frame_odd;
    frame_ticks = 0;
}

/* wait until the frame has lasted 5 ticks, so 10 frames a second at most */
void frame_wait(void) { while (frame_ticks < 5) idle(); }

// @lift 2AAF near junk flags
void frame_end(void)
{
    frame_length = (int8_t)frame_ticks;
    frame_time = (uint32_t)frame_length * 358 >> 8;     /* 70 / 50, in 256ths */
    if (!--frames_to_reset) ticks_start();
    if (frame_time > frame_longest) frame_longest = frame_time;
    if (frame_time < frame_shortest) frame_shortest = frame_time;
    frame_average = (uint16_t)(frame_longest + frame_shortest) >> 1;
}

/* ---- the round's clock ---- */

// @lift 7185 near junk flags
void clock_stop(void) { clock_runs = 0; }

// @lift 717F near junk flags
void clock_go(void) { clock_runs = 0xFF; }

/* it does not run yet. Without a time limit it says 0 */
void clock_set(uint8_t seconds, uint8_t ticks)
{
    clock_stop();
    clock_out = 0;
    clock_unused = 0;
    clock_seconds = time_limit == 0xFF ? seconds : 0;
    clock_ticks = clock_second = ticks;
}

static void show_seconds(void)
{
    V8(CLOCK_TEXT) = '0' + clock_seconds / 10;
    V8(CLOCK_TEXT + 1) = '0' + clock_seconds % 10;
}

// @lift 7119 near junk ax cx dx si bp flags
void clock_show(void)
{
    if (!str_add(CLOCK_TEXT, 146, 27, CLEAR | FONT_TALL)) fatal(0x712A);        /* Out of string space */
    show_seconds();
}

// @lift 718B near junk flags
void clock_check(void)
{
    if (clock_runs == 0xFF && !clock_seconds) clock_out = 0xFF;
}

// @lift 7140 near junk ax flags
void clock_tick(void)
{
    if (is_paused == 0xFF || clock_runs != 0xFF) return;
    if (training && !round_over && stage < CARS) return;        /* in a round of a fight */
    if (!--clock_ticks) {
        clock_ticks = clock_second;
        if (clock_seconds) clock_seconds--;     /* at 0 it stays */
    }
    show_seconds();
}
