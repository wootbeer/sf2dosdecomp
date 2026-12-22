/* vga.c - the video card (vga.h) */
#include "vga.h"
#include "machine.h"
#include <stdio.h>
#include <string.h>

#define M eng_m

static void set_mode(int m)
{
    static const uint8_t ega[16][3] = { {0,0,0},{0,0,42},{0,42,0},{0,42,42},{42,0,0},{42,0,42},{42,21,0},{42,42,42},
        {21,21,21},{21,21,63},{21,63,21},{21,63,63},{63,21,21},{63,21,63},{63,63,21},{63,63,63} };
    M.vmode = m; M.vesa_bank = 0;
    M.mem[0x449] = m;
    memset(M.dac, 0, sizeof M.dac);
    memcpy(M.dac, ega, sizeof ega);             /* the rest of the BIOS's colours are left black */
    if (m == 0x13) memset(M.mem + 0xA0000, 0, 0x10000);
    else if (m == VMODE_VESA) for (int p = 0; p < EXT_VRAM_PAGES; p++) for (int i = 0; i < 0x4000; i++) eng_ext_write(EXT_VRAM + p, i, 0);
    else for (int i = 0; i < 4000; i += 2) { M.mem[0xB8000 + i] = ' '; M.mem[0xB8001 + i] = 7; }
}

void eng_vga_bios(void)
{
    if (AH == 0x00) set_mode(AL & 0x7F);
    else if (AH == 0x0F) { cpu.r[AX] = 80 << 8 | (M.vmode & 0x7F); cpu.r[BX] &= 0xFF; }
    else if (cpu.r[AX] == 0x4F02) {
        if ((cpu.r[BX] & 0x3FFF) != VMODE_VESA) { cpu.r[AX] = 0x014F; return; }
        set_mode(VMODE_VESA); cpu.r[AX] = 0x004F;
    } else if (cpu.r[AX] == 0x4F05 && cpu.r[BX] == 0) { M.vesa_bank = cpu.r[DX] & 15; cpu.r[AX] = 0x004F; }
    else fprintf(stderr, "int 10h ax=%04X\n", cpu.r[AX]);
}

uint8_t eng_vga_in(uint16_t p)
{
    if (p != 0x3C9) return p == 0x3C8 ? M.dac_w / 3 : 0;
    uint8_t v = M.dac[M.dac_r];
    M.dac_r = (M.dac_r + 1) % 768;
    return v;
}

void eng_vga_out(uint16_t p, uint8_t v)
{
    if (p == 0x3C8) M.dac_w = v * 3;
    else if (p == 0x3C7) M.dac_r = v * 3;
    else { M.dac[M.dac_w] = v & 63; M.dac_w = (M.dac_w + 1) % 768; }
}

int eng_vga_size(int *w, int *h)
{
    if (M.vmode == 0x13) { *w = 320; *h = 200; return 1; }
    if (M.vmode == VMODE_VESA) { *w = 1024; *h = 768; return 1; }
    return 0;
}

static uint8_t pixel(int w, int x, int y)
{
    uint32_t a = (uint32_t)y * w + x;
    return M.vmode == 0x13 ? M.mem[0xA0000 + a] : eng_ext_read(EXT_VRAM + (a >> 14), a & 0x3FFF);
}

void eng_vga_row(int y, uint8_t *rgb)
{
    int w, h;
    if (!eng_vga_size(&w, &h)) return;
    for (int x = 0; x < w; x++) {
        const uint8_t *c = &M.dac[pixel(w, x, y) * 3];
        for (int i = 0; i < 3; i++) *rgb++ = c[i] << 2 | c[i] >> 4;
    }
}

uint32_t eng_vga_hash(void)
{
    uint32_t f = 2166136261u;
    int w, h;
    if (!eng_vga_size(&w, &h)) { for (int i = 0; i < 4000; i++) f = (f ^ M.mem[0xB8000 + i]) * 16777619u; return f; }
    for (int i = 0; i < 768; i++) f = (f ^ M.dac[i]) * 16777619u;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) f = (f ^ pixel(w, x, y)) * 16777619u;
    return f;
}
