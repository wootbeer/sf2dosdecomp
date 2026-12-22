/* ports.c - the I/O ports, routed to the devices (ports.h) */
#include "ports.h"
#include "machine.h"
#include "clock.h"
#include "sound.h"
#include "vga.h"
#include <string.h>

#define M eng_m

/* the sticks' one-shots, started by a write to port 201h: a line reads 1 until its time is up, which
   goes with the stick's position. A stick that is not there never gets to 0. */
#define JOY_MID 7000                            /* instructions: about 0.6 ms */
#define JOY_REACH 5500
static uint8_t joystick(void)
{
    uint64_t t = M.icount - M.joy_fired;
    uint8_t v = 0;
    for (int n = 0; n < 2; n++) {
        const EngStick *s = &M.stick[n];
        if (!s->present || t < (uint64_t)(JOY_MID + s->x * JOY_REACH)) v |= 1 << n * 2;
        if (!s->present || t < (uint64_t)(JOY_MID + s->y * JOY_REACH)) v |= 2 << n * 2;
        if (!s->b1) v |= 0x10 << n * 2;
        if (!s->b2) v |= 0x20 << n * 2;
    }
    return v;
}

uint8_t eng_port_in(uint16_t p)
{
    switch (p) {
    case 0x20: case 0x21: return eng_pic_in(p);
    case 0x40: case 0x41: case 0x42: return eng_pit_in(p);
    case 0x60: return M.port60;
    case 0x61: return M.port61;
    case 0x201: return joystick();
    case 0x3C7: case 0x3C8: case 0x3C9: return eng_vga_in(p);
    case 0x3DA: return eng_retrace_status();
    }
    return eng_sound_in(p);
}

void eng_port_out(uint16_t p, uint8_t v)
{
    /* only a latch of the timer's count does nothing lasting: polling loops write it */
    if (!(p == 0x43 && !(v & 0x30))) M.io_hash = ((((M.io_hash ^ (p & 0xFF)) * 16777619u) ^ (p >> 8)) * 16777619u ^ v) * 16777619u;
    switch (p) {
    case 0x20: case 0x21: eng_pic_out(p, v); return;
    case 0x40: case 0x41: case 0x42: case 0x43: eng_pit_out(p, v); eng_sound_speaker(); return;
    case 0x61: M.port61 = v; eng_sound_speaker(); return;
    case 0x201: M.joy_fired = M.icount; return;
    case 0x3C7: case 0x3C8: case 0x3C9: eng_vga_out(p, v); return;
    }
    eng_sound_out(p, v);
}

void eng_input_key(uint8_t sc) { if (M.kq_n < (int)sizeof M.kq) M.kq[M.kq_n++] = sc; }

void eng_input_stick(int n, int x, int y, int b1, int b2) { M.stick[n & 1] = (EngStick){ 1, x, y, b1, b2 }; }
