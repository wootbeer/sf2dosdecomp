/* util.c - small routines everything uses: random numbers, bit maps, clearing memory */
#include "x86.h"

#define rand_a V16(0x3CD0)              /* the random numbers' state, set from the clock at 7F3C */
#define rand_b V16(0x3CD2)
#define bit_mask(n) V8(0x3CD4 + (n))    /* 1 << n, from a table */

// @lift 7F49 near
/* the next random number in ax */
void rand_next(void)
{
    uint16_t a = rand_a, b = rand_b;
    rand_b = a;
    ax = (uint16_t)(b << 1 | a >> 15) ^ (uint16_t)(b << 8 | a >> 8);
    rand_a = ax;
    set_cf(0); set_zf(ax == 0);
}

/* the map at es:di, bit bx */
static uint8_t map_byte(void) { return M8(es, di + (bx >> 3)); }
static uint8_t map_mask(void) { return bit_mask(bx & 7); }

// @lift 814F near
/* set bit bx of the map at es:di */
void map_set(void)
{
    uint8_t v = map_byte() | map_mask();
    SET8(es, di + (bx >> 3), v);
    set_cf(0); set_zf(v == 0);
}

// @lift 8166 near
/* clear bit bx of the map at es:di */
void map_clear(void)
{
    uint8_t v = map_byte() & ~map_mask();
    SET8(es, di + (bx >> 3), v);
    set_cf(0); set_zf(v == 0);
}

// @lift 817F near
/* NZ: bit bx of the map at es:di is set */
void map_test(void)
{
    set_cf(0); set_zf(!(map_byte() & map_mask()));
}

// @lift 8196 near
/* clear cx bytes at es:di */
void mem_clear(void)
{
    for (uint16_t i = 0; i < cx; i++) SET8(es, di + i, 0);
    set_cf(0); set_zf(1);
}
