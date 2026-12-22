/* opl.c - the AdLib's sound chip, a Yamaha YM3812 (opl.h), a sample at a time. It works in logarithms as
 * the chip does: attenuations are added up and turned into a sample at the end. */
#include "opl.h"
#include <math.h>
#include <string.h>

enum { ATTACK, DECAY, SUSTAIN, RELEASE };
#define QUIET 511

static uint16_t log_sine[256], power[256];      /* a quarter of a sine in 1/256ths of 6 dB, and back */

static void make_tables(void)
{
    if (power[0]) return;
    for (int i = 0; i < 256; i++) {
        log_sine[i] = (uint16_t)lround(-log2(sin((i + 0.5) * M_PI / 512)) * 256);
        power[i] = (uint16_t)lround(pow(2, (255 - i) / 256.0) * 1024);
    }
}

/* ---- registers ---- */
/* the operator a register is for, by its low 5 bits: rows of 6 with gaps of 2 */
static int operator_at(int r) { return (r & 7) > 5 || r >= 0x16 ? -1 : (r >> 3) * 6 + (r & 7); }
/* a channel's two operators are 3 apart */
static int first_op(int ch) { return ch / 3 * 6 + ch % 3; }

static void key(OplOperator *p, int who, int on)
{
    if (on) {
        if (!p->key) { p->stage = ATTACK; p->phase = 0; }
        p->key |= who;
    } else if (p->key) {
        p->key &= ~who;
        if (!p->key) p->stage = RELEASE;
    }
}

void opl_reset(Opl *o)
{
    make_tables();
    memset(o, 0, sizeof *o);
    o->noise = 1;
    for (int i = 0; i < 18; i++) { o->op[i].env = QUIET; o->op[i].stage = RELEASE; }
}

void opl_write_reg(Opl *o, uint8_t r, uint8_t v)
{
    o->reg[r] = v;
    const int c = r & 15, n = operator_at(r & 0x1F);
    OplOperator *p = n >= 0 ? &o->op[n] : NULL;
    switch (r >> 5) {
    case 1:
        if (p) { p->tremolo = v >> 7; p->vibrato = v >> 6 & 1; p->sustains = v >> 5 & 1; p->fast = v >> 4 & 1; p->mult = v & 15; }
        break;
    case 2: if (p) { p->ksl = v >> 6; p->level = v & 63; } break;
    case 3: if (p) { p->attack = v >> 4; p->decay = v & 15; } break;
    case 4: if (p) { p->sustain = v >> 4 == 15 ? 31 : v >> 4; p->release = v & 15; } break;
    case 5:
        if (r == 0xBD) {
            /* the bass drum has both operators of channel 7, the others one each */
            static const struct { uint8_t op, bit; } drum[6] = { { 12, 4 }, { 15, 4 }, { 13, 0 }, { 16, 3 }, { 14, 2 }, { 17, 1 } };
            for (int i = 0; i < 6; i++) key(&o->op[drum[i].op], 2, v & 0x20 && v >> drum[i].bit & 1);
        } else if (c < 9) {
            if (r < 0xB0) o->ch[c].fnum = (o->ch[c].fnum & 0x300) | v;
            else {
                o->ch[c].fnum = (o->ch[c].fnum & 0xFF) | (v & 3) << 8;
                o->ch[c].block = v >> 2 & 7;
                key(&o->op[first_op(c)], 1, v & 0x20);
                key(&o->op[first_op(c) + 3], 1, v & 0x20);
            }
        }
        break;
    case 6: if (c < 9) { o->ch[c].feedback = v >> 1 & 7; o->ch[c].additive = v & 1; } break;
    case 7: if (p) p->wave = v & 3; break;
    }
}

/* ---- the envelope ---- */
/* what rates 0 to 63 add at sample n. Every 4 the speed doubles, those between miss out some of 8 steps */
static int step(int rate, uint32_t n)
{
    static const uint8_t pattern[4] = { 0xAA, 0xBA, 0xEE, 0xFE };       /* 4 to 7 steps of 8 */
    if (rate < 4) return 0;
    const int speed = rate >> 2;
    if (speed < 12) {
        const int shift = 12 - speed;
        if (n & ((1u << shift) - 1)) return 0;
        return pattern[rate & 3] >> (n >> shift & 7) & 1;
    }
    if (speed == 15) return 8;
    const int more = (rate & 3) && pattern[rate & 3] >> ((n & 3) * 2) & 1;      /* 0, 1, 2 or 3 of 4 are double */
    return (1 << (speed - 12)) << more;
}

static void envelope(Opl *o, OplOperator *p, int scale)
{
    const uint8_t r = p->stage == ATTACK ? p->attack : p->stage == DECAY ? p->decay : p->stage == SUSTAIN && p->sustains ? 0 : p->release;
    int rate = r ? r * 4 + (p->fast ? scale : scale >> 2) : 0;
    if (rate > 63) rate = 63;
    if (p->stage == ATTACK) {
        if (rate >= 60) p->env = 0;
        else p->env += ~p->env * step(rate, o->clock) >> 3;
        if (p->env <= 0) { p->env = 0; p->stage = DECAY; }
        return;
    }
    if (p->stage == DECAY && p->env >> 4 >= p->sustain) { p->stage = SUSTAIN; return; }
    p->env += step(rate, o->clock);
    if (p->env > QUIET) p->env = QUIET;
}

/* ---- the wave ---- */
/* the sample at place at (10 bits), made quieter by loss */
static int wave(int shape, unsigned at, unsigned loss)
{
    int minus = at >> 9 & 1;
    if (shape && (shape == 3 ? at & 0x100 : shape == 1 && minus)) return 0;
    if (shape >= 1) minus = 0;
    const unsigned q = at & 0x100 && shape != 3 ? ~at & 0xFF : at & 0xFF;
    const unsigned level = log_sine[q] + (loss << 3);
    if (level >= 13 << 8) return 0;
    const int v = power[level & 0xFF] << 1 >> (level >> 8);
    return minus ? -v : v;
}

static unsigned pitch(const Opl *o, int c, const OplOperator *p)
{
    int f = o->ch[c].fnum;
    if (p->vibrato) {                   /* 8 steps of 1024 samples */
        static const int8_t way[8] = { 0, 1, 2, 1, 0, -1, -2, -1 };
        const int depth = (f >> 7 & 7) >> (o->reg[0xBD] & 0x40 ? 0 : 1);
        const int w = way[o->clock >> 10 & 7];
        f += w == 2 ? depth : w == -2 ? -depth : w > 0 ? depth >> 1 : w < 0 ? -(depth >> 1) : 0;
    }
    static const uint8_t twice[16] = { 1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 20, 24, 24, 30, 30 };
    return ((unsigned)f << o->ch[c].block >> 1) * twice[p->mult] >> 1;
}

static unsigned loss_of(const Opl *o, int c, const OplOperator *p)
{
    static const uint8_t by_pitch[16] = { 0, 32, 40, 45, 48, 51, 53, 55, 56, 58, 59, 60, 61, 62, 63, 64 };
    static const uint8_t ksl_shift[4] = { 8, 1, 2, 0 };
    int k = by_pitch[o->ch[c].fnum >> 6] * 4 - (8 - o->ch[c].block) * 32;
    if (k < 0) k = 0;
    int t = 0;
    if (p->tremolo) {                   /* a triangle of 210 steps of 64 samples */
        t = o->clock / 64 % 210;
        if (t > 105) t = 210 - t;
        t >>= o->reg[0xBD] & 0x80 ? 2 : 4;
    }
    const int all = p->env + p->level * 4 + (k >> ksl_shift[p->ksl]) + t;
    return all > QUIET ? QUIET : all;
}

int opl_sample(Opl *o)
{
    const int drums = o->reg[0xBD] & 0x20;
    unsigned at[18];
    int sum = 0;
    for (int c = 0; c < 9; c++) {
        const int scale = o->ch[c].block << 1 | ((o->reg[8] & 0x40 ? o->ch[c].fnum >> 8 : o->ch[c].fnum >> 9) & 1);
        for (int i = 0; i < 2; i++) {
            OplOperator *p = &o->op[first_op(c) + i * 3];
            at[p - o->op] = p->phase >> 9 & 0x3FF;
            p->phase += pitch(o, c, p);
            envelope(o, p, scale);
        }
    }
    const int bit = (o->noise ^ o->noise >> 14) & 1;
    for (int c = 0; c < 9; c++) {
        OplOperator *m = &o->op[first_op(c)], *p = m + 3;
        const int sm = o->reg[1] & 0x20 ? m->wave : 0, sp = o->reg[1] & 0x20 ? p->wave : 0;
        unsigned am = at[m - o->op], ap = at[p - o->op];
        if (drums && c >= 7) {
            /* the hi-hat, snare and cymbal are made of noise and bits of the hi-hat's and cymbal's phase */
            const unsigned h = at[13], y = at[17];
            const int x = ((h >> 2 ^ h >> 7) | (h >> 3 ^ y >> 5) | (y >> 3 ^ y >> 5)) & 1, noise = o->noise & 1;
            if (c == 7) {
                am = x << 9 | (x ^ noise ? 0xD0 : 0x34);
                ap = (h >> 8 & 1) << 9 | (unsigned)((h >> 8 & 1) ^ noise) << 8;
            } else ap = x << 9 | 0x80;
            sum += 2 * (wave(sm, am, loss_of(o, c, m)) + wave(sp, ap, loss_of(o, c, p)));
            continue;
        }
        const int fb = o->ch[c].feedback ? (m->out[0] + m->out[1]) >> (9 - o->ch[c].feedback) : 0;
        m->out[1] = m->out[0];
        m->out[0] = wave(sm, (am + fb) & 0x3FF, loss_of(o, c, m));
        const int add = o->ch[c].additive, v = wave(sp, (ap + (add ? 0 : m->out[0])) & 0x3FF, loss_of(o, c, p));
        sum += drums && c == 6 ? 2 * v : add ? v + m->out[0] : v;
    }
    o->noise = o->noise >> 1 | (uint32_t)bit << 22;
    o->clock++;
    return sum;
}
