/* cpu.c - the 8086's registers, the memory bus and interrupt entry */
#include "cpu.h"
#include "machine.h"
#include "ext.h"

Cpu cpu;
uint8_t *cpu_touched;
uint32_t cpu_touched_at[1 << 20];
int cpu_ntouched;

static void touch(uint32_t a, int how)
{
    if (!cpu_touched[a]) { cpu_touched_at[cpu_ntouched++] = a; cpu_touched[a] = how; }
    else if (how == TOUCH_WRITE) cpu_touched[a] |= how;
}

/* the page of extended memory seen at a, or -1: the EMS frame, and the VESA bank at A0000 */
static int window(uint32_t a)
{
    if (a >= 0xE0000) return -1;
    if (a >= EMS_FRAME * 16) return eng_m.ems_map[(a >> 14) & 3];
    if (a < 0xB0000 && eng_m.vmode == VMODE_VESA) return EXT_VRAM + ((eng_m.vesa_bank * 4 + ((a >> 14) & 3)) & (EXT_VRAM_PAGES - 1));
    return -1;
}

uint8_t rb(uint32_t a)
{
    a &= 0xFFFFF;
    if (cpu_touched) touch(a, TOUCH_READ);
    if (a < 0xA0000) return eng_m.mem[a];
    int p = window(a);
    return p >= 0 ? eng_ext_read(p, a & 0x3FFF) : eng_m.mem[a];
}

void wb(uint32_t a, uint8_t v)
{
    a &= 0xFFFFF;
    if (cpu_touched) touch(a, TOUCH_WRITE);
    if (a < 0xA0000) { eng_m.mem[a] = v; return; }
    if (a >= 0xE0000) return;                    /* ROM */
    int p = window(a);
    if (p >= 0) eng_ext_write(p, a & 0x3FFF, v);
    else eng_m.mem[a] = v;
}

uint16_t rw(uint32_t a) { return rb(a) | rb(a + 1) << 8; }
void ww(uint32_t a, uint16_t v) { wb(a, v); wb(a + 1, v >> 8); }

static void push(uint16_t v) { cpu.r[SP] -= 2; ww(LIN(cpu.s[SS], cpu.r[SP]), v); }

void cpu_interrupt(int n)
{
    push(cpu.flags);
    push(cpu.s[CS]);
    push(cpu.ip);
    cpu.flags &= ~(F_IF | F_TF);
    cpu.ip = rw(n * 4);
    cpu.s[CS] = rw(n * 4 + 2);
    cpu.halted = 0;
}
