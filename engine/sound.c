/* sound.c - the sound cards (sound.h) */
#include "sound.h"
#include "machine.h"
#include "clock.h"
#include "lift.h"
#include <stdio.h>
#include <string.h>

#define M eng_m

void (*eng_sound_log)(int kind, uint32_t a, uint32_t b, uint32_t c);
/* while the C version of a routine is being checked, the original has already been heard */
static void log_it(int kind, uint32_t a, uint32_t b, uint32_t c) { if (eng_sound_log && !lift_verifying) eng_sound_log(kind, a, b, c); }

void eng_sound_reset(void) { M.dsp_cmd = -1; M.dsp_tc = 131; M.dma_mask = 1; }

void eng_sound_speaker(void)
{
    uint32_t now = (M.port61 & 3) == 3 ? M.pit[2].div : 0;
    if (now != M.speaker) log_it('s', now != 0, now, 0);
    M.speaker = now;
}

/* ---- MPU-401 ---- */
static void mpu_reply(uint8_t v) { if (M.mpu_n < (int)sizeof M.mpu_in) M.mpu_in[M.mpu_n++] = v; }
static void mpu_command(uint8_t v)
{
    if (M.mpu_uart && v != 0xFF) return;
    if (v == 0xFF) { M.mpu_uart = 0; M.mpu_n = 0; }
    if (v == 0x3F) M.mpu_uart = 1;
    mpu_reply(0xFE);
}
static uint8_t mpu_read(void)
{
    if (!M.mpu_n) return 0xFF;
    uint8_t v = M.mpu_in[0];
    memmove(M.mpu_in, M.mpu_in + 1, --M.mpu_n);
    return v;
}

/* ---- AdLib: its two timers, which the detection uses, and its registers ---- */
static uint8_t opl_status(void)
{
    uint8_t v = 0x06;
    for (int i = 0; i < 2; i++) {
        uint64_t len = (uint64_t)((256 - M.opl[2 + i]) * (i ? 320 : 80) * INS_PER_US);
        if (M.opl_on[i] && M.icount - M.opl_start[i] >= len) M.opl_hit[i] = 1;
        if (M.opl_hit[i] && !(M.opl[4] & (0x40 >> i))) v |= 0x80 | 0x40 >> i;
    }
    return v;
}
static void opl_write(uint8_t v)
{
    uint8_t r = M.opl_idx;
    if (r == 4 && v & 0x80) { M.opl_hit[0] = M.opl_hit[1] = 0; return; }
    M.opl[r] = v;
    if (r == 4) for (int i = 0; i < 2; i++) {
        int on = v >> i & 1;
        if (on && !M.opl_on[i]) M.opl_start[i] = M.icount;
        M.opl_on[i] = on;
    }
    log_it('o', r, v, 0);
}

/* ---- Sound Blaster ---- */
static void dsp_reply(uint8_t v) { if (M.dsp_n < (int)sizeof M.dsp_out) M.dsp_out[M.dsp_n++] = v; }
static uint64_t dsp_time(uint32_t bytes) { return (uint64_t)((double)bytes * (256 - M.dsp_tc) * INS_PER_US) + 1; }

static void dsp_start(uint32_t len)
{
    M.dsp_len = len;
    M.dsp_paused = 0;
    M.dsp_due = M.icount + dsp_time(len);
    eng_clock_at(M.dsp_due);
    log_it('d', (uint32_t)M.dma_page << 16 | M.dma_addr, len, 1000000 / (256 - M.dsp_tc));
}

static void dsp_stop(void)                      /* where it is */
{
    if (!M.dsp_due) return;
    M.dsp_left = M.dsp_due > M.icount ? (uint32_t)(M.dsp_due - M.icount) : 1;
    M.dsp_due = 0; M.dsp_paused = 1;
    log_it('x', 0, 0, 0);
}

void eng_sound_play(uint32_t a, uint32_t len, uint8_t tc)
{
    M.dma_page = a >> 16; M.dma_addr = a; M.dsp_tc = tc;
    dsp_start(len);
}
void eng_sound_stop(void) { dsp_stop(); }

static int dsp_nargs(int c) { return c == 0x40 || c == 0x10 || c == 0xE0 ? 1 : c == 0x14 || c == 0x16 || c == 0x74 || c == 0x76 || c == 0x48 || c == 0x80 ? 2 : 0; }

static void dsp_write(uint8_t v)
{
    if (M.dsp_cmd < 0) { M.dsp_cmd = v; M.dsp_args = 0; if (dsp_nargs(v)) return; }
    else {
        if (M.dsp_args++ == 0) M.dsp_arg0 = v;
        if (M.dsp_args < dsp_nargs(M.dsp_cmd)) return;
    }
    int c = M.dsp_cmd;
    M.dsp_cmd = -1;
    switch (c) {
    case 0x40: M.dsp_tc = v; break;
    case 0x14: dsp_start((uint32_t)(M.dsp_arg0 | v << 8) + 1); break;
    case 0xD0: dsp_stop(); break;
    case 0xD4:
        if (M.dsp_paused) { M.dsp_due = M.icount + M.dsp_left; M.dsp_paused = 0; eng_clock_at(M.dsp_due); }
        break;
    case 0xD1: M.dsp_speaker = 1; break;
    case 0xD3: M.dsp_speaker = 0; break;
    case 0xE0: dsp_reply(~v); break;
    case 0xE1: dsp_reply(2); dsp_reply(1); break;
    default: fprintf(stderr, "sound blaster: command %02X\n", c);
    }
}

static void dsp_reset(uint8_t v)
{
    if (M.dsp_reset && !v) {
        M.dsp_n = 0; M.dsp_cmd = -1; M.dsp_due = 0; M.dsp_paused = 0; M.dsp_speaker = 0;
        dsp_reply(0xAA);
    }
    M.dsp_reset = v & 1;
}

void eng_sound_service(void)
{
    if (M.dsp_due && M.icount >= M.dsp_due) {
        M.dsp_due = 0;
        M.dma_addr += M.dsp_len;
        M.dma_count -= M.dsp_len;
        eng_irq(7);
    }
}

/* ---- ports ---- */
uint8_t eng_sound_in(uint16_t p)
{
    switch (p) {
    case 0x330: return mpu_read();
    case 0x331: return M.mpu_n ? 0x00 : 0x80;
    case 0x388: return opl_status();
    case 0x22A: { if (!M.dsp_n) return 0xFF; uint8_t v = M.dsp_out[0]; memmove(M.dsp_out, M.dsp_out + 1, --M.dsp_n); return v; }
    case 0x22C: return 0x7F;                    /* ready for a command */
    case 0x22E: return M.dsp_n ? 0xFF : 0x7F;
    }
    return 0xFF;
}

void eng_sound_out(uint16_t p, uint8_t v)
{
    switch (p) {
    case 0x330: log_it('m', v, 0, 0); return;
    case 0x331: mpu_command(v); return;
    case 0x388: M.opl_idx = v; return;
    case 0x389: opl_write(v); return;
    case 0x226: dsp_reset(v); return;
    case 0x22C: dsp_write(v); return;
    /* DMA channel 1 */
    case 0x02: M.dma_addr = M.dma_ff ? (M.dma_addr & 0xFF) | v << 8 : (M.dma_addr & 0xFF00) | v; M.dma_ff ^= 1; return;
    case 0x03: M.dma_count = M.dma_ff ? (M.dma_count & 0xFF) | v << 8 : (M.dma_count & 0xFF00) | v; M.dma_ff ^= 1; return;
    case 0x0A: if ((v & 3) == 1) M.dma_mask = v >> 2 & 1; return;
    case 0x0B: return;
    case 0x0C: M.dma_ff = 0; return;
    case 0x83: M.dma_page = v; return;
    }
}
