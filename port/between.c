/* between.c - poses in between two of a fighter's (between.h). There are no such drawings, so the two there are get bent:
 * a grid is laid over one, and each of its points looks for the place in the other that looks the same, but not far from
 * where its neighbours go. Up to half way the first pose is bent towards the second, and then the second comes from
 * where the first went. Only whole pixels are moved, so there is no blur */
#include "between.h"
#include "larger.h"
#include <stdlib.h>
#include <string.h>

#define SIDE BETWEEN_SIDE
#define STEP 6                          /* pixels between two points of the grid */
#define GRID (SIDE / STEP + 3)
#define REACH 6                         /* what is compared around a point: every other pixel up to so far */
#define FAR 48                          /* no point moves further */
#define STIFF 25                        /* how much the neighbours count */
#define UNLIKE 35                       /* percent: at more than this the two do not fit */

typedef struct { int8_t x[GRID][GRID], y[GRID][GRID]; } Moves;
static int w, h, gw, gh;
static uint8_t apart[256][256];         /* how different two colours are */
static uint8_t empty[GRID][GRID];

static void compare_colours(const uint8_t *dac)
{
    static uint8_t was[768];
    if (!memcmp(was, dac, sizeof was)) return;
    memcpy(was, dac, sizeof was);
    for (int i = 0; i < 256; i++) for (int j = 0; j < 256; j++) {
        const uint8_t *const p = dac + i * 3, *const q = dac + j * 3;
        const int d = (2 * abs(p[0] - q[0]) + 3 * abs(p[1] - q[1]) + abs(p[2] - q[2])) / 2;
        apart[i][j] = (uint8_t)(!i != !j ? 80 : !i ? 0 : d > 60 ? 60 : d);
    }
}

/* the two with nothing around them, so that a search need not ask where they end */
#define EDGE (FAR + 2 * STEP + REACH)
#define ROW (SIDE + 2 * EDGE)
static uint8_t with_edge[2][ROW * ROW];
static void add_edge(uint8_t *to, const uint8_t *p)
{
    memset(to, 0, (size_t)ROW * (size_t)(h + 2 * EDGE));
    for (int y = 0; y < h; y++) memcpy(to + (y + EDGE) * ROW + EDGE, p + y * w, (size_t)w);
}

/* how bad it is for a point to move by dx, dy. It may stop counting at `best`. a and b have edges */
static int cost(const uint8_t *a, const uint8_t *b, const Moves *m, int gx, int gy, int dx, int dy, int best)
{
    int s = abs(dx) + abs(dy);
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) {
        const int x = gx + u, y = gy + v;
        if ((!u && !v) || x < 0 || y < 0 || x >= gw || y >= gh) continue;
        const int d = abs(dx - m->x[y][x]) + abs(dy - m->y[y][x]);
        s += STIFF * (d < 4 ? d * d / 4 : d < 24 ? d : 24) / (u && v ? 2 : 1);
    }
    if (empty[gy][gx]) return s;        /* it goes where its neighbours go */
    const uint8_t *p = a + (gy * STEP + EDGE - REACH) * ROW + gx * STEP + EDGE - REACH, *q = b + (p - a) + dy * ROW + dx;
    for (int v = 0; v <= 2 * REACH && s < best; v += 2, p += 2 * ROW, q += 2 * ROW)
        for (int u = 0; u <= 2 * REACH; u += 2) s += apart[p[u]][q[u]];
    return s;
}

static void find(Moves *m, const uint8_t *a, const uint8_t *b)
{
    static const int8_t far[] = { 24, 14, 8, 5, 2, 1 };
    memset(m, 0, sizeof *m);
    for (int gy = 0; gy < gh; gy++) for (int gx = 0; gx < gw; gx++) {
        int any = 0;
        for (int v = -REACH; v <= REACH; v++) for (int u = -REACH; u <= REACH; u++) any |= a[(gy * STEP + v + EDGE) * ROW + gx * STEP + u + EDGE];
        empty[gy][gx] = !any;
    }
    /* again and again, forwards and backwards: try what the neighbours do, and then around that, nearer each time */
    for (int turn = 0; turn < 6; turn++) for (int i = 0; i < gw * gh; i++) {
        const int n = turn & 1 ? gw * gh - 1 - i : i, gx = n % gw, gy = n / gw;
        int bx = m->x[gy][gx], by = m->y[gy][gx], best = cost(a, b, m, gx, gy, bx, by, 1 << 30);
        for (int k = 0; k < 4 + 9 + (turn < 3 ? 9 : 0); k++) {
            static const int8_t nx[] = { -1, 0, 1, 0 }, ny[] = { 0, -1, 0, 1 };
            static int ox, oy;
            int x, y;
            if (k < 4) {
                const int px = gx + nx[k], py = gy + ny[k];
                if (px < 0 || py < 0 || px >= gw || py >= gh) continue;
                x = m->x[py][px]; y = m->y[py][px];
            } else {
                if (k == 4) { ox = bx; oy = by; }
                const int r = k < 13 ? far[turn] : far[turn] / 2, c = (k - 4) % 9;
                x = ox + (c % 3 - 1) * r; y = oy + (c / 3 - 1) * r;
            }
            if (abs(x) > FAR || abs(y) > FAR || (x == bx && y == by)) continue;
            const int is = cost(a, b, m, gx, gy, x, y, best);
            if (is < best) { best = is; bx = x; by = y; }
        }
        m->x[gy][gx] = (int8_t)bx; m->y[gy][gx] = (int8_t)by;
    }
}

/* a, t of 256 on its way, n times as large. For each pixel: which one of a comes there? big: a, as large already */
static void bend(const Moves *m, const uint8_t *big, int t, int n, uint8_t *to)
{
    static int from[2][SIDE + 1][2];            /* for the corners of a row's pixels: where in a, in 256ths */
    const int most_x = w * 256 - 1, most_y = h * 256 - 1;
    for (int y = 0; y <= h; y++) {
        int (*const now)[2] = from[y & 1], (*const above)[2] = from[~y & 1];
        for (int x = 0; x <= w; x++) {
            int px = x * 256, py = y * 256;
            for (int k = 0; k < 4; k++) {
                const int sx = px < 0 ? 0 : px > most_x ? most_x : px, sy = py < 0 ? 0 : py > most_y ? most_y : py;
                const int gx = sx / (STEP * 256), gy = sy / (STEP * 256), u = sx / STEP - gx * 256, v = sy / STEP - gy * 256;
                const int a0 = (256 - u) * (256 - v), a1 = u * (256 - v), a2 = (256 - u) * v, a3 = u * v;
                const int dx = m->x[gy][gx] * a0 + m->x[gy][gx + 1] * a1 + m->x[gy + 1][gx] * a2 + m->x[gy + 1][gx + 1] * a3;
                const int dy = m->y[gy][gx] * a0 + m->y[gy][gx + 1] * a1 + m->y[gy + 1][gx] * a2 + m->y[gy + 1][gx + 1] * a3;
                px = x * 256 - dx / 256 * t / 256; py = y * 256 - dy / 256 * t / 256;
            }
            now[x][0] = px; now[x][1] = py;
        }
        for (int v = 0; y && v < n; v++) for (int x = 0; x < w; x++) for (int u = 0; u < n; u++) {
            const int right = u * 2 + 1, down = v * 2 + 1, of = n * 2;  /* the middle of the small pixel */
            int at[2];
            for (int i = 0; i < 2; i++) {
                const int up = above[x][i] * (of - right) + above[x + 1][i] * right, low = now[x][i] * (of - right) + now[x + 1][i] * right;
                at[i] = (up * (of - down) + low * down) / (of * of);
            }
            const int in = at[0] >= 0 && at[1] >= 0 && at[0] <= most_x && at[1] <= most_y;
            to[((y - 1) * n + v) * w * n + x * n + u] = in ? big[(at[1] * n >> 8) * w * n + (at[0] * n >> 8)] : 0;
        }
    }
}

/* do the two meet half way? */
static int fit(const Moves *m, const uint8_t *a, const uint8_t *b)
{
    static uint8_t p[SIDE * SIDE], q[SIDE * SIDE];
    int off = 0, all = 0;
    bend(&m[0], a, 128, 1, p);
    bend(&m[1], b, 128, 1, q);
    for (int i = 0; i < w * h; i++) { off += !p[i] != !q[i]; all += p[i] || q[i]; }
    return off * 100 <= all * UNLIKE;
}

static uint64_t hash(uint64_t s, const uint8_t *p)
{
    int i = 0;
    for (; i + 8 <= w * h; i += 8) { uint64_t v; memcpy(&v, p + i, 8); s = (s ^ v) * 0x9E3779B97F4A7C15ull; s ^= s >> 29; }
    for (; i < w * h; i++) s = (s ^ p[i]) * 1099511628211ull;
    return s;
}

const uint8_t *between(const uint8_t *a, const uint8_t *b, int wide, int high, int k, int of, const uint8_t *dac, int n, int round)
{
    enum { KEPT = 128 };                /* the same poses come again and again */
    static struct { uint64_t hash; int fits; Moves m[2]; } kept[KEPT];
    static int next;
    static uint8_t out[SIDE * SIDE * LARGEST * LARGEST], big[SIDE * SIDE * LARGEST * LARGEST];
    if (wide > SIDE || high > SIDE || wide < 1 || high < 1) return NULL;
    w = wide; h = high;
    gw = (w + STEP - 1) / STEP + 1; gh = (h + STEP - 1) / STEP + 1;
    const uint64_t is = hash(hash((uint64_t)w << 16 | (uint64_t)h, a), b) | 1;
    int i = 0;
    while (i < KEPT && kept[i].hash != is) i++;
    if (i == KEPT) {
        int light = 0;
        for (int c = 0; c < 768; c++) if (dac[c] > light) light = dac[c];
        if (light < 40) return NULL;    /* it fades: the colours say nothing */
        i = next;
        next = (next + 1) % KEPT;
        compare_colours(dac);
        add_edge(with_edge[0], a);
        add_edge(with_edge[1], b);
        find(&kept[i].m[0], with_edge[0], with_edge[1]);
        find(&kept[i].m[1], with_edge[1], with_edge[0]);
        kept[i].fits = fit(kept[i].m, a, b);
        kept[i].hash = is;
    }
    if (!kept[i].fits) return NULL;
    const int back = k * 256 / of, first = back > 128;
    larger(first ? a : b, w, h, n, round, 0, big);
    bend(&kept[i].m[!first], big, first ? 256 - back : back, n, out);
    return out;
}
