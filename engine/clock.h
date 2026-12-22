/* clock.h - virtual time (clock.c). Each instruction takes the same time, and there are exactly 10
 * in a tick of the PC's timer (1193182 Hz): 11.9 million a second, about a fast 386. The display
 * runs at mode 13h's 70.09 Hz. The same input gives the same run. */
#ifndef ENG_CLOCK_H
#define ENG_CLOCK_H
#include <stdint.h>

#define INS_PER_TICK 10
#define INS_PER_US 11.93182
#define FRAME_INS 170240                /* a display frame: 448 lines */
#define LINE_INS 380

void eng_clock_reset(void);
/* what is due between two instructions: timer tick, key, sound interrupt, the frame's end */
void eng_clock_service(void);
void eng_clock_at(uint64_t when);       /* have eng_clock_service look again at this time */
uint64_t eng_clock_irqs(void);          /* hardware interrupts taken so far */
void eng_clock_on_frame(void (*fn)(void));      /* called at the end of each display frame */
int eng_clock_run_frame(void);          /* run to the next display frame; 0: back in DOS */
/* called before each step (the C routines' dispatch, lift.c); 1 if it ran something */
extern int (*eng_clock_step_hook)(void);

void eng_irq(int n);                    /* a device raises interrupt line n */
uint8_t eng_pic_in(uint16_t port);
void eng_pic_out(uint16_t port, uint8_t v);
uint8_t eng_pit_in(uint16_t port);
void eng_pit_out(uint16_t port, uint8_t v);
uint8_t eng_retrace_status(void);       /* port 3DAh */
#endif
