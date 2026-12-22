/* dosfile.c - files and memory from DOS. All of these set carry if DOS says no */
#include "x86.h"

// @lift 1470 near
/* open the file named at ds:dx to read: its handle in ax */
void file_open(void)
{
    ax = 0x3D00;
    dos_int(0x21);
}

// @lift 1476 near
/* create the file named at ds:dx: its handle in ax */
void file_create(void)
{
    uint16_t keep = cx;
    ah = 0x3C;
    cx = 0;
    flags_logic(0);
    dos_int(0x21);
    cx = keep;
}

/* read or write cx bytes at dx:ax */
static void file_move(uint8_t what)
{
    uint16_t keep = ds;
    ds = dx;
    dx = ax;
    ah = what;
    dos_int(0x21);
    ds = keep;
}

// @lift 147F near
/* read cx bytes of file bx to dx:ax */
void file_read(void) { file_move(0x3F); }

// @lift 148A near
/* write cx bytes at dx:ax to file bx */
void file_write(void) { file_move(0x40); }

// @lift 1495 near
/* close file bx */
void file_close(void)
{
    ah = 0x3E;
    dos_int(0x21);
}

// @lift 14D6 near
/* go to cx:dx in file bx */
void file_seek(void)
{
    uint16_t keep = dx;
    ax = 0x4200;
    dos_int(0x21);
    dx = keep;
}

// @lift 14C8 near
/* where file bx is, in dx:ax */
void file_tell(void)
{
    uint16_t b = bx, c = cx;
    ax = 0x4201;
    cx = dx = 0;
    flags_logic(0);
    dos_int(0x21);
    cx = c; bx = b;
}

// @lift 149A near
/* the size of file bx in dx:ax, without moving in it */
void file_size(void)
{
    uint16_t b = bx, c = cx;
    file_tell();
    if (!get_cf()) {
        uint16_t at_lo = ax, at_hi = dx;
        ax = 0x4202;
        cx = dx = 0;
        flags_logic(0);
        dos_int(0x21);
        if (!get_cf()) {
            uint16_t lo = ax, hi = dx;
            cx = at_hi; dx = at_lo;
            file_seek();
            dx = hi;
            if (!get_cf()) ax = lo;
        }
    }
    bx = b; cx = c;
}

// @lift 14DE near
/* dx:ax bytes of memory: its segment in ax */
void dos_alloc(void)
{
    uint16_t b = bx, d = dx;
    uint32_t bytes = ((uint32_t)dx << 16 | ax) + 15;
    ax = bx = (uint16_t)(bytes >> 4);
    dx = (uint16_t)(bytes >> 20);
    set_zf(dx == 0);
    ah = 0x48;
    dos_int(0x21);
    dx = d; bx = b;
}

// @lift 14FF near
/* give back the memory at es */
void dos_free(void)
{
    ah = 0x49;
    dos_int(0x21);
}
