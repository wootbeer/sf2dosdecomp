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

// @lift 7F3C near junk ax cx dx flags
/* start the random numbers from the clock */
void rand_seed(void)
{
    ax = 0; dos_int(0x1A);
    rand_a = dx;
    rand_b = cx;
}

/* ---- angles, 10000h to the circle: 0 up, 4000h right ---- */
#define arc_tangent(n) V16(0x3CEE + (n) * 2)    /* by 128ths */

// @lift 8044 near junk bx cx dx flags
/* 0 <= cx < dx: up to an eighth */
void angle_eighth(void)
{
    if (!dx) return;
    const int odd = cx & 1;
    const uint16_t part = ((uint32_t)cx << 15) / dx;
    ax = part; dx = 0;
    if (odd) { ax = 0x2000; return; }
    ax = (uint16_t)(((uint32_t)part << 8) / arc_tangent(part >> 8)) << 4;
}

/* less than a quarter */
static void angle_quarter(void)
{
    if (cx == dx) ax = 0x2000;
    else if ((int16_t)cx < (int16_t)dx) angle_eighth();
    else {
        const uint16_t x = cx;
        cx = dx; dx = x;
        angle_eighth();
        ax = 0x4000 - ax;
    }
}

// @lift 8018 near junk bx cx dx flags
/* ax: the direction cx to the right and dx up */
void angle(void)
{
    const int left = (int16_t)cx < 0, down = (int16_t)dx < 0;
    if (left) cx = -cx;
    if (down) dx = -dx;
    angle_quarter();
    if (down) ax = 0x8000 - ax;
    if (left) ax = -ax;
}

static int16_t sine_of(uint16_t a)
{
    const int below = a & 0x8000;
    if (below) a = -a;
    if (a >= 0x4000) a = 0x8000 - a;
    const uint16_t at = 0x3DEE + ((a >> 4) & ~1), v = V16(at);
    const int16_t r = v + ((int16_t)((V16(at + 2) - v) * (a & 31)) >> 5);
    return below ? -r : r;
}

// @lift 8075 near junk flags
/* ax: the sine of the angle bx */
void sine(void) { ax = sine_of(bx); }

// @lift 80D8 near junk flags
void cosine(void) { ax = sine_of(bx + 0x4000); }
