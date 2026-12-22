/* util.c - small routines everything uses: random numbers, bit maps, clearing memory */
#include "x86.h"

#define rand_a V16(0x3CD0)              /* the random numbers' state, set from the clock at 7F3C */
#define rand_b V16(0x3CD2)
#define bit_mask(n) V8(0x3CD4 + (n))    /* 80h >> n, from a table */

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

// @lift 813F near
/* dx:ax / bx: the quotient in dx:ax, the remainder in cx */
void divide32(void)
{
    uint32_t n = (uint32_t)dx << 16 | ax;
    flags_cmp(bx, dx);
    ax = (uint16_t)(n / bx);
    dx = (uint16_t)(n / bx >> 16);
    cx = n % bx;
}

// @lift 7FDA near
/* dx:ax as cx digits of text at es:di, with spaces for the zeros in front */
void num_to_text(void)
{
    uint32_t n = (uint32_t)dx << 16 | ax;
    uint8_t digit[256];
    for (int i = cx; i-- > 0; n /= 10) digit[i & 255] = '0' + n % 10;
    int started = 0;
    for (int i = 0; i < cx; i++) {
        if (digit[i] != '0' || i == cx - 1) started = 1;
        SET8(es, di + i, started ? digit[i] : ' ');
    }
    SET8(es, di + cx, 0);
    flags_logic(0);
}

// @lift 7EF2 near
/* cx: the length of the text at ds:si */
void text_length(void)
{
    cx = 0;
    while (M8(ds, si + cx)) cx++;
    flags_logic(0);
}

// @lift 7F01 near
/* copy the text at ds:si to es:di, and leave both after it */
void text_copy(void)
{
    uint8_t c;
    do {
        c = M8(ds, si++);
        SET8(es, di++, c);
    } while (c);
    flags_logic(0);
}
