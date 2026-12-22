/* sound.h - the sound cards (sound.c): PC speaker, MPU-401 at 330h, AdLib at 388h, and a Sound
 * Blaster at 220h, IRQ 7, DMA 1, which is what SBDRIVER.DRV is set to. They make no sound: what the
 * game sends them is given to eng_sound_log. */
#ifndef ENG_SOUND_H
#define ENG_SOUND_H
#include <stdint.h>

void eng_sound_reset(void);
void eng_sound_service(void);           /* from the clock: a Sound Blaster block may be done */
uint8_t eng_sound_in(uint16_t port);
void eng_sound_out(uint16_t port, uint8_t v);
void eng_sound_speaker(void);           /* the timer or port 61h changed */

/* what the C version of the Sound Blaster's driver uses: len bytes at address a, with time constant tc */
void eng_sound_play(uint32_t a, uint32_t len, uint8_t tc);
void eng_sound_stop(void);

/* kind 'm' a MIDI byte a; 'o' AdLib register a = b; 's' speaker on a, divisor b; 'd' a Sound Blaster
   block at address a, b bytes, rate c; 'x' the block is stopped. NULL: not wanted */
extern void (*eng_sound_log)(int kind, uint32_t a, uint32_t b, uint32_t c);
#endif
