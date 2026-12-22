/* machine.c - power on, snapshots and their comparison (machine.h) */
#include "machine.h"
#include "clock.h"
#include "dos.h"
#include "ports.h"
#include "sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define M eng_m

EngMachine eng_m;

void eng_machine_init(const char *gamedir)
{
    eng_ext_drop(M.ext);
    memset(&M, 0, sizeof M);
    memset(&cpu, 0, sizeof cpu);
    cpu.flags = 0xF002;
    for (int i = 0; i < 4; i++) M.ems_map[i] = -1;
    M.io_hash = 2166136261u;
    M.vmode = 3;
    eng_dos_init(gamedir);
    eng_sound_reset();
    eng_clock_reset();
}

EngMachine *eng_snap_new(void)
{
    EngMachine *s = calloc(1, sizeof *s);
    if (!s) { fprintf(stderr, "out of memory\n"); exit(1); }
    return s;
}

void eng_snap_take(EngMachine *s)
{
    M.cpu = cpu;
    eng_ext_hold(M.ext);
    eng_ext_drop(s->ext);
    memcpy(s, &M, sizeof M);
}

void eng_snap_put(const EngMachine *s)
{
    eng_ext_hold(s->ext);
    eng_ext_drop(M.ext);
    memcpy(&M, s, sizeof M);
    cpu = M.cpu;
}

int eng_snap_diff(const EngMachine *b, uint16_t flag_mask, int max)
{
    static const char *const rn[] = { "ax", "cx", "dx", "bx", "sp", "bp", "si", "di" }, *const sn[] = { "es", "cs", "ss", "ds" };
    int n = 0;
#define REPORT(...) do { if (n++ < max) fprintf(stderr, "    " __VA_ARGS__); } while (0)
    for (int i = 0; i < 8; i++) if (cpu.r[i] != b->cpu.r[i]) REPORT("%s %04X, original %04X\n", rn[i], cpu.r[i], b->cpu.r[i]);
    for (int i = 0; i < 4; i++) if (cpu.s[i] != b->cpu.s[i]) REPORT("%s %04X, original %04X\n", sn[i], cpu.s[i], b->cpu.s[i]);
    if (cpu.ip != b->cpu.ip) REPORT("ip %04X, original %04X\n", cpu.ip, b->cpu.ip);
    if ((cpu.flags ^ b->cpu.flags) & flag_mask) REPORT("flags %04X, original %04X\n", cpu.flags & flag_mask, b->cpu.flags & flag_mask);
    /* what is below the stack pointer is dead: the stack segment's bytes up to sp */
    uint32_t lo = LIN(b->cpu.s[SS], 0), hi = LIN(b->cpu.s[SS], b->cpu.r[SP]);
    for (uint32_t p = 0; p < sizeof M.mem; p += 0x1000) {
        if (!memcmp(M.mem + p, b->mem + p, 0x1000)) continue;
        for (uint32_t a = p; a < p + 0x1000; a++)
            if (M.mem[a] != b->mem[a] && !(a >= lo && a < hi)) {
                long d = (long)a - ((eng_load_seg + 0x0AA4L) << 4);
                if (d >= 0 && d < 0x10000) REPORT("ds:%04lX %02X, original %02X\n", d, M.mem[a], b->mem[a]);
                else REPORT("mem %05X %02X, original %02X\n", (unsigned)a, M.mem[a], b->mem[a]);
            }
    }
    for (int i = 0; i < EXT_PAGES; i++) if (!eng_ext_same(M.ext[i], b->ext[i])) REPORT("extended memory page %d\n", i);
#define SAME(f, what) do { if (memcmp(&M.f, &b->f, sizeof M.f)) REPORT("%s\n", what); } while (0)
    SAME(io_hash, "port writes");
    for (int i = 0; i < 3; i++) if (M.pit[i].div != b->pit[i].div) REPORT("timer %d\n", i);
    SAME(port61, "port 61h"); SAME(pic_mask, "interrupt mask"); SAME(pic_isr, "interrupts in service");
    SAME(kq_n, "keys waiting"); SAME(bk_n, "BIOS keys");
    SAME(vmode, "video mode"); SAME(vesa_bank, "VESA bank"); SAME(dac, "palette"); SAME(dac_w, "palette index");
    SAME(mpu_n, "MPU-401"); SAME(opl, "AdLib registers"); SAME(dsp_n, "Sound Blaster");
    SAME(xms_kb, "XMS"); SAME(ems_pages, "EMS"); SAME(ems_map, "EMS mapping");
    SAME(nblocks, "DOS memory"); SAME(blocks, "DOS memory"); SAME(handle, "open files"); SAME(wfile, "written files");
    SAME(exited, "exit");
#undef SAME
#undef REPORT
    return n;
}

uint32_t eng_machine_digest(void)
{
    uint32_t h = M.io_hash;
    for (size_t i = 0; i < sizeof M.mem; i++) h = (h ^ M.mem[i]) * 16777619u;
    for (int p = 0; p < EXT_PAGES; p++) if (M.ext[p]) for (int i = 0; i < 0x4000; i++) h = (h ^ M.ext[p]->b[i]) * 16777619u;
    return h;
}
