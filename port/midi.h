/* midi.h - the MT-32, played with a SoundFont (midi.c) */
#ifndef PORT_MIDI_H
#define PORT_MIDI_H
#include <stdint.h>

void midi_font(const char *path);       /* the SoundFont to use. It is read when the first note comes */
void midi_begin(int rate);
void midi_again(void);                  /* quiet, and as at the start */
void midi_quiet(void);                  /* no note sounds, but the instruments stay */
void midi_byte(uint8_t v);              /* the game sent this */
void midi_add(float *out, int n, float gain);   /* add the next n samples: left and right, 1 is the loudest */
#endif
