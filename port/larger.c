/* larger.c - a picture of the game's colours, made larger (larger.h) */
#include "larger.h"
#include <string.h>

/* the Scale3x way: a corner takes the colour of the two pixels next to it, if they are the same */
static void rounded(const uint8_t *p, int w, int h, int outside, uint8_t *to)
{
#define AT(X, Y) ((unsigned)(X) < (unsigned)w && (unsigned)(Y) < (unsigned)h ? p[(Y) * w + (X)] : outside >= 0 ? outside : \
    p[((Y) < 0 ? 0 : (Y) >= h ? h - 1 : (Y)) * w + ((X) < 0 ? 0 : (X) >= w ? w - 1 : (X))])
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint8_t *const q = to + (y * w * 3 + x) * 3;
        const int row = w * 3, b = AT(x, y - 1), d = AT(x - 1, y), e = p[y * w + x], f = AT(x + 1, y), i = AT(x, y + 1);
        for (int k = 0; k < 3; k++) memset(q + k * row, e, 3);
        if (b == i || d == f) continue;
        const int db = d == b, bf = b == f, di = d == i, fi = f == i;
        if (!db && !bf && !di && !fi) continue;
        const int a = AT(x - 1, y - 1), c = AT(x + 1, y - 1), g = AT(x - 1, y + 1), j = AT(x + 1, y + 1);
        if (db) q[0] = (uint8_t)d;
        if ((db && e != c) || (bf && e != a)) q[1] = (uint8_t)b;
        if (bf) q[2] = (uint8_t)f;
        if ((db && e != g) || (di && e != a)) q[row] = (uint8_t)d;
        if ((bf && e != j) || (fi && e != c)) q[row + 2] = (uint8_t)f;
        if (di) q[row * 2] = (uint8_t)d;
        if ((di && e != j) || (fi && e != g)) q[row * 2 + 1] = (uint8_t)i;
        if (fi) q[row * 2 + 2] = (uint8_t)f;
    }
#undef AT
}

void larger(const uint8_t *p, int w, int h, int n, int round, int outside, uint8_t *to)
{
    if (round) { rounded(p, w, h, outside, to); return; }
    for (int y = 0; y < h; y++, to += w * n * n) {
        for (int x = 0; x < w; x++) memset(to + x * n, p[y * w + x], (size_t)n);
        for (int k = 1; k < n; k++) memcpy(to + k * w * n, to, (size_t)(w * n));
    }
}
