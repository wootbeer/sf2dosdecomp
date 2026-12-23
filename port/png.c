/* png.c - reads a PNG (png.h). It is a file of the player's, so nothing in it is trusted */
#include "png.h"
#include <stdlib.h>
#include <string.h>

/* ---- inflate, RFC 1951 ---- */
typedef struct { const uint8_t *in, *end; uint32_t bits; int n, bad; uint8_t *out; size_t at, size; } Z;
typedef struct { uint16_t count[16], symbol[288]; } Codes;

static int take(Z *z, int n)
{
    while (z->n < n) {
        if (z->in == z->end) { z->bad = 1; return 0; }
        z->bits |= (uint32_t)*z->in++ << z->n;
        z->n += 8;
    }
    const int v = (int)(z->bits & ((1u << n) - 1));
    z->bits >>= n;
    z->n -= n;
    return v;
}

static int codes_make(Codes *c, const uint8_t *length, int n)
{
    uint16_t first[16];
    memset(c, 0, sizeof *c);
    for (int i = 0; i < n; i++) c->count[length[i]]++;
    c->count[0] = 0;
    int left = 1;
    for (int i = 1; i < 16; i++) if ((left = left * 2 - c->count[i]) < 0) return 0;
    first[1] = 0;
    for (int i = 1; i < 15; i++) first[i + 1] = first[i] + c->count[i];
    for (int i = 0; i < n; i++) if (length[i]) c->symbol[first[length[i]]++] = (uint16_t)i;
    return 1;
}

static int symbol(Z *z, const Codes *c)
{
    int code = 0, first = 0, at = 0;
    for (int i = 1; i < 16; i++) {
        code |= take(z, 1);
        if (z->bad) return -1;
        if (code - first < c->count[i]) return c->symbol[at + code - first];
        at += c->count[i];
        first = (first + c->count[i]) << 1;
        code <<= 1;
    }
    return -1;
}

static int block(Z *z, const Codes *letters, const Codes *back)
{
    static const uint16_t length[] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const uint8_t length_more[] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const uint16_t far[] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    for (;;) {
        int s = symbol(z, letters);
        if (s < 0 || s > 285) return 0;
        if (s == 256) return 1;
        if (s < 256) {
            if (z->at == z->size) return 0;
            z->out[z->at++] = (uint8_t)s;
            continue;
        }
        const size_t n = (size_t)(length[s - 257] + take(z, length_more[s - 257]));
        if ((s = symbol(z, back)) < 0 || s > 29) return 0;
        const size_t d = (size_t)(far[s] + take(z, s < 4 ? 0 : s / 2 - 1));
        if (z->bad || d > z->at || n > z->size - z->at) return 0;
        for (size_t i = 0; i < n; i++, z->at++) z->out[z->at] = z->out[z->at - d];
    }
}

static int two_codes(Z *z, int kind, Codes *letters, Codes *back)
{
    uint8_t length[320] = { 0 };
    if (kind == 1) {
        for (int i = 0; i < 288; i++) length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
        codes_make(letters, length, 288);
        for (int i = 0; i < 30; i++) length[i] = 5;
        return codes_make(back, length, 30);
    }
    static const uint8_t order[] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    const int a = take(z, 5) + 257, b = take(z, 5) + 1, c = take(z, 4) + 4;
    if (z->bad || a > 286 || b > 30) return 0;
    for (int i = 0; i < c; i++) length[order[i]] = (uint8_t)take(z, 3);
    Codes how;
    if (!codes_make(&how, length, 19)) return 0;
    memset(length, 0, sizeof length);
    for (int i = 0; i < a + b;) {
        const int s = symbol(z, &how);
        if (s < 0) return 0;
        if (s < 16) { length[i++] = (uint8_t)s; continue; }
        if (s == 16 && !i) return 0;
        const uint8_t v = s == 16 ? length[i - 1] : 0;
        for (int n = s == 16 ? 3 + take(z, 2) : s == 17 ? 3 + take(z, 3) : 11 + take(z, 7); n; n--) {
            if (i == a + b) return 0;
            length[i++] = v;
        }
    }
    return !z->bad && codes_make(letters, length, a) && codes_make(back, length + a, b);
}

static int inflate_all(Z *z)
{
    static Codes letters, back;
    take(z, 16);                                /* zlib's head */
    for (int last = 0; !last;) {
        last = take(z, 1);
        const int kind = take(z, 2);
        if (z->bad || kind == 3) return 0;
        if (!kind) {
            z->bits = 0; z->n = 0;
            const int n = take(z, 16);
            take(z, 16);
            if (z->bad || n > z->end - z->in || (size_t)n > z->size - z->at) return 0;
            memcpy(z->out + z->at, z->in, (size_t)n);
            z->in += n; z->at += (size_t)n;
        } else if (!two_codes(z, kind, &letters, &back) || !block(z, &letters, &back)) return 0;
    }
    return z->at == z->size;
}

/* ---- PNG ---- */
static uint32_t big(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static int nearest_of(int a, int b, int c)
{
    const int p = a + b - c, x = abs(p - a), y = abs(p - b), z = abs(p - c);
    return x <= y && x <= z ? a : y <= z ? b : c;
}

static int unfilter(uint8_t *p, int row, int h, int each)
{
    for (int y = 0; y < h; y++, p += row + 1) {
        if (p[0] > 4) return 0;
        for (int x = 1; x <= row; x++) {
            const int a = x > each ? p[x - each] : 0, b = y ? p[x - row - 1] : 0, c = y && x > each ? p[x - row - 1 - each] : 0;
            p[x] += p[0] == 1 ? a : p[0] == 2 ? b : p[0] == 3 ? (a + b) / 2 : p[0] == 4 ? nearest_of(a, b, c) : 0;
        }
    }
    return 1;
}

int png_read(const uint8_t *p, size_t size, Png *png)
{
    static const uint8_t channels[] = { 1, 0, 3, 1, 2, 0, 4 };
    uint8_t colours[256][4];
    const uint8_t *const end = p + size;
    int w = 0, h = 0, depth = 0, type = 0, clear[3] = { -1, -1, -1 }, good = 0;
    size_t packed = 0;
    memset(png, 0, sizeof *png);
    for (int i = 0; i < 256; i++) { memset(colours[i], 0, 3); colours[i][3] = 255; }
    if (size < 8 || memcmp(p, "\x89PNG\r\n\x1a\n", 8)) return 0;
    uint8_t *const all = malloc(size), *raw = NULL;     /* the packed picture, which may be in parts */
    if (!all) return 0;
    for (p += 8; end - p >= 12;) {
        const uint32_t n = big(p);
        const uint8_t *const d = p + 8;
        if (n > (size_t)(end - p) - 12) break;
        if (!memcmp(p + 4, "IHDR", 4) && n >= 13) {
            if (big(d) - 1 >= 4096 || big(d + 4) - 1 >= 4096 || d[12]) break;
            w = (int)big(d); h = (int)big(d + 4); depth = d[8]; type = d[9];
        } else if (!memcmp(p + 4, "PLTE", 4)) for (uint32_t i = 0; i < n / 3 && i < 256; i++) memcpy(colours[i], d + i * 3, 3);
        else if (!memcmp(p + 4, "tRNS", 4)) {
            if (type == 3) for (uint32_t i = 0; i < n && i < 256; i++) colours[i][3] = d[i];
            else for (uint32_t i = 0; i < n / 2 && i < 3; i++) clear[i] = d[i * 2] << 8 | d[i * 2 + 1];
        } else if (!memcmp(p + 4, "IDAT", 4)) { memcpy(all + packed, d, n); packed += n; }
        else if (!memcmp(p + 4, "IEND", 4)) break;
        p += n + 12;
    }
    const int known = w && type < 7 && channels[type] && (depth == 8 || (depth == 16 && type != 3) || ((type == 0 || type == 3) && (depth == 1 || depth == 2 || depth == 4)));
    if (known) {
        const int bits = depth * channels[type], row = (w * bits + 7) / 8, each = bits < 8 ? 1 : bits / 8, step = depth == 16 ? 2 : 1;
        Z z = { .in = all, .end = all + packed, .size = (size_t)(row + 1) * h };
        raw = z.out = malloc(z.size);
        png->rgba = malloc((size_t)w * h * 4);
        png->index = type == 3 ? malloc((size_t)w * h) : NULL;
        good = raw && png->rgba && (type != 3 || png->index) && inflate_all(&z) && unfilter(raw, row, h, each);
        for (int y = 0; good && y < h; y++) for (int x = 0; x < w; x++) {
            const uint8_t *const line = raw + (size_t)y * (row + 1) + 1, *const s = line + x * bits / 8;
            uint8_t *const to = png->rgba + ((size_t)y * w + x) * 4;
            if (type == 3 || depth < 8) {
                const int v = depth == 8 ? *s : *s >> (8 - depth - x * depth % 8) & ((1 << depth) - 1);
                if (type == 3) { png->index[(size_t)y * w + x] = (uint8_t)v; memcpy(to, colours[v], 4); }
                else { memset(to, v * 255 / ((1 << depth) - 1), 3); to[3] = v == clear[0] ? 0 : 255; }
                continue;
            }
            const int grey = channels[type] < 3;
            int is_clear = clear[0] >= 0;
            for (int c = 0; c < 3; c++) {
                const uint8_t *const v = s + (grey ? 0 : c * step);
                to[c] = *v;
                if ((step == 2 ? v[0] << 8 | v[1] : *v) != clear[grey ? 0 : c]) is_clear = 0;
            }
            to[3] = type >= 4 ? s[(channels[type] - 1) * step] : is_clear ? 0 : 255;
        }
    }
    free(all);
    free(raw);
    if (good) { png->w = w; png->h = h; return 1; }
    free(png->rgba);
    free(png->index);
    memset(png, 0, sizeof *png);
    return 0;
}
