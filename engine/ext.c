/* ext.c - extended memory and the XMS and EMS drivers (ext.h) */
#include "ext.h"
#include "machine.h"
#include "cpu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define M eng_m

uint8_t eng_ext_read(int page, unsigned off) { return M.ext[page] ? M.ext[page]->b[off] : 0; }

void eng_ext_write(int page, unsigned off, uint8_t v)
{
    ExtPage *p = M.ext[page];
    if (!p || p->refs > 1) {
        ExtPage *n = calloc(1, sizeof *n);
        if (!n) { fprintf(stderr, "out of memory\n"); exit(1); }
        if (p) { memcpy(n->b, p->b, sizeof n->b); p->refs--; }
        n->refs = 1;
        M.ext[page] = p = n;
    }
    p->b[off] = v;
}

void eng_ext_hold(ExtPage *const *p) { for (int i = 0; i < EXT_PAGES; i++) if (p[i]) p[i]->refs++; }
void eng_ext_drop(ExtPage **p)
{
    for (int i = 0; i < EXT_PAGES; i++) if (p[i] && !--p[i]->refs) free(p[i]);
    memset(p, 0, EXT_PAGES * sizeof *p);
}
int eng_ext_same(const ExtPage *a, const ExtPage *b)
{
    static const uint8_t zero[0x4000];
    return a == b || !memcmp(a ? a->b : zero, b ? b->b : zero, 0x4000);
}

/* ---- XMS: one handle, which is all the game takes ---- */
#define XMS_KB (EXT_XMS_PAGES * 16u)
static int xms_byte(uint16_t handle, uint32_t at, uint32_t i, int write, uint8_t *v)
{
    if (!handle) {                              /* seg:off in conventional memory */
        uint32_t a = LIN(at >> 16, 0) + (at & 0xFFFF) + i;
        if (write) wb(a, *v); else *v = rb(a);
        return 1;
    }
    at += i;
    if (handle != 1 || !M.xms_kb || at >= M.xms_kb * 1024u) return 0;
    if (write) eng_ext_write(EXT_XMS + (at >> 14), at & 0x3FFF, *v);
    else *v = eng_ext_read(EXT_XMS + (at >> 14), at & 0x3FFF);
    return 1;
}

void eng_xms_call(void)
{
    uint8_t err = 0;
    switch (AH) {
    case 0x00: cpu.r[AX] = 0x0200; cpu.r[BX] = 0x0200; cpu.r[DX] = 0; return;
    case 0x08:
        cpu.r[AX] = cpu.r[DX] = M.xms_kb ? 0 : XMS_KB;
        AH = cpu.r[AX] >> 8;
        ((uint8_t *)&cpu.r[BX])[0] = M.xms_kb ? 0xA0 : 0;
        return;
    case 0x09:
        if (M.xms_kb || cpu.r[DX] > XMS_KB || !cpu.r[DX]) { err = 0xA0; break; }
        M.xms_kb = cpu.r[DX]; cpu.r[DX] = 1; break;
    case 0x0A:
        if (cpu.r[DX] != 1 || !M.xms_kb) { err = 0xA2; break; }
        M.xms_kb = 0; break;
    case 0x0B: {
        uint32_t a = LIN(cpu.s[DS], cpu.r[SI]), n = rw(a) | (uint32_t)rw(a + 2) << 16;
        uint16_t sh = rw(a + 4), dh = rw(a + 10);
        uint32_t so = rw(a + 6) | (uint32_t)rw(a + 8) << 16, d = rw(a + 12) | (uint32_t)rw(a + 14) << 16;
        for (uint32_t i = 0; i < n && !err; i++) {
            uint8_t v = 0;
            if (!xms_byte(sh, so, i, 0, &v)) err = 0xA4;
            else if (!xms_byte(dh, d, i, 1, &v)) err = 0xA6;
        }
        break; }
    default: fprintf(stderr, "xms: function %02X\n", AH); err = 0x80;
    }
    cpu.r[AX] = !err;
    if (err) ((uint8_t *)&cpu.r[BX])[0] = err;
}

/* ---- EMS: one handle ---- */
void eng_ems_call(void)
{
    switch (AH) {
    case 0x40: AH = 0; break;
    case 0x41: cpu.r[BX] = EMS_FRAME; AH = 0; break;
    case 0x42: cpu.r[DX] = EXT_EMS_PAGES; cpu.r[BX] = EXT_EMS_PAGES - M.ems_pages; AH = 0; break;
    case 0x43:
        if (M.ems_pages || cpu.r[BX] > EXT_EMS_PAGES) { AH = 0x88; break; }
        if (!cpu.r[BX]) { AH = 0x89; break; }
        M.ems_pages = cpu.r[BX]; cpu.r[DX] = 1; AH = 0; break;
    case 0x44:
        if (cpu.r[DX] != 1 || !M.ems_pages) AH = 0x83;
        else if (AL > 3) AH = 0x8B;
        else if (cpu.r[BX] == 0xFFFF) { M.ems_map[AL] = -1; AH = 0; }
        else if (cpu.r[BX] >= M.ems_pages) AH = 0x8A;
        else { M.ems_map[AL] = EXT_EMS + cpu.r[BX]; AH = 0; }
        break;
    case 0x45:
        if (cpu.r[DX] != 1 || !M.ems_pages) { AH = 0x83; break; }
        M.ems_pages = 0; AH = 0; break;
    default: fprintf(stderr, "ems: function %02X\n", AH); AH = 0x84;
    }
}
