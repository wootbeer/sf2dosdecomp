/* midi.h - the MT-32: an exact one if the player has its ROMs, else one played with a SoundFont (midi.c) */
#ifndef PORT_MIDI_H
#define PORT_MIDI_H
#include <stdint.h>

void midi_font(const char *path);       /* the SoundFont to use. It is read when the first note comes */
void midi_roms(const char *path);       /* a folder that may have the ROMs of an MT-32, up to three. With a / at the end */
const char *midi_machine(void);         /* the exact one that plays, or NULL */
void midi_begin(int rate);
void midi_again(void);                  /* quiet, and as at the start */
void midi_quiet(void);                  /* no note sounds, but the instruments stay */
void midi_byte(uint8_t v);              /* the game sent this */
void midi_add(float *out, int n, float gain);   /* add the next n samples: left and right, 1 is the loudest */
#endif
