/* util.c - small routines everything uses: random numbers, maps of bits, clearing memory, text and angles */
#include "x86.h"
#include "lib_own.h"

/* ---- random numbers ---- */
#define rand_a V16(0x3CD0)              /* their state */
#define rand_b V16(0x3CD2)

uint16_t rand_next(void)
{
    const uint16_t a = rand_a, b = rand_b;
    rand_b = a;
    rand_a = (uint16_t)(b << 1 | a >> 15) ^ (uint16_t)(b << 8 | a >> 8);
    return rand_a;
}

// @lift 7F3C near junk ax cx dx flags
/* start them from the BIOS's clock: cx:dx ticks */
void rand_seed(void)
{
    ah = 0; dos_int(0x1A);
    rand_a = dx;
    rand_b = cx;
}

/* ---- maps of bits: the first is the top bit of the first byte ---- */
#define bit_mask(n) V8(0x3CD4 + ((n) & 7))      /* 80h >> n, from a table */

uint8_t map_set(uint16_t seg, uint16_t map, uint16_t bit)
{
    const uint16_t at = map + (bit >> 3);
    SET8(seg, at, M8(seg, at) | bit_mask(bit));
    return M8(seg, at);
}

uint8_t map_clear(uint16_t seg, uint16_t map, uint16_t bit)
{
    const uint16_t at = map + (bit >> 3);
    SET8(seg, at, M8(seg, at) & ~bit_mask(bit));
    return M8(seg, at);
}

int map_test(uint16_t seg, uint16_t map, uint16_t bit) { return (M8(seg, map + (bit >> 3)) & bit_mask(bit)) != 0; }

/* ---- memory, numbers and text ---- */

void mem_clear(uint16_t seg, uint16_t at, uint16_t count)
{
    for (uint16_t i = 0; i < count; i++) SET8(seg, at + i, 0);
}

void num_to_text(uint32_t n, uint16_t digits, uint16_t to)
{
    uint8_t digit[256];
    for (int i = digits; i-- > 0; n /= 10) digit[i & 255] = '0' + n % 10;
    int started = 0;
    for (int i = 0; i < digits; i++) {
        if (digit[i] != '0' || i == digits - 1) started = 1;
        V8(to + i) = started ? digit[i] : ' ';
    }
    V8(to + digits) = 0;
}

uint16_t text_length(uint16_t text)
{
    uint16_t n = 0;
    while (V8(text + n)) n++;
    return n;
}

uint16_t text_copy(uint16_t from, uint16_t to)
{
    while ((V8(to) = V8(from))) { from++; to++; }
    return to;
}

/* ---- angles ---- */
#define arc_tangent(n) V16(0x3CEE + (n) * 2)    /* by 128ths */
#define SINES 0x3DEE                    /* a quarter of a circle, 512 steps */
enum { EIGHTH = 0x2000, QUARTER = 0x4000, HALF = 0x8000 };

/* right < up: up to an eighth */
uint16_t angle_eighth(uint16_t right, uint16_t up)
{
    const uint16_t part = ((uint32_t)right << 15) / up;
    if (right & 1) return EIGHTH;
    return (uint16_t)(((uint32_t)part << 8) / arc_tangent(part >> 8)) << 4;
}

/* neither is negative */
static uint16_t angle_quarter(int16_t right, int16_t up)
{
    if (right == up) return EIGHTH;
    return right < up ? angle_eighth(right, up) : QUARTER - angle_eighth(up, right);
}

uint16_t angle(int16_t right, int16_t up)
{
    uint16_t a = angle_quarter(right < 0 ? -right : right, up < 0 ? -up : up);
    if (up < 0) a = HALF - a;
    return right < 0 ? -a : a;
}

int16_t sine(uint16_t a)
{
    const int below = a & HALF;
    if (below) a = -a;
    if (a >= QUARTER) a = HALF - a;
    const uint16_t at = SINES + ((a >> 4) & ~1), v = V16(at);
    const int16_t r = v + ((int16_t)((V16(at + 2) - v) * (a & 31)) >> 5);
    return below ? -r : r;
}

int16_t cosine(uint16_t a) { return sine(a + QUARTER); }
