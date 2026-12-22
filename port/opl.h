/* opl.h - the AdLib's sound chip, a Yamaha YM3812 (opl.c) */
#ifndef PORT_OPL_H
#define PORT_OPL_H
#include <stdint.h>

#define OPL_RATE 49716                  /* samples a second */

typedef struct {
    uint32_t phase;                     /* 10 bits of the wave and 9 below */
    int env, stage;                     /* attenuation, 0 to 511, in 3/16 dB */
    int key;                            /* bit 0: the channel's, bit 1: the drums' */
    int out[2];                         /* the last two samples */
    /* registers */
    uint8_t tremolo, vibrato, sustains, fast, mult, ksl, level, attack, decay, sustain, release, wave;
} OplOperator;

typedef struct {
    OplOperator op[18];
    struct { uint16_t fnum; uint8_t block, feedback, additive; } ch[9];
    uint8_t reg[256];
    uint32_t clock, noise;
} Opl;

void opl_reset(Opl *o);
void opl_write_reg(Opl *o, uint8_t reg, uint8_t value);
int opl_sample(Opl *o);                 /* one sample, about 16 bits */
#endif
