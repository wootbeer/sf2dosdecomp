/* screen.c - how the picture looks (screen.h) */
#include "screen.h"
#include <math.h>
#include <string.h>

/* ---- colours ---- */
static uint8_t in_range(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

void screen_colours(int which, uint8_t *p, int n)
{
    if (which == COLOURS_ORIGINAL) return;
    for (; n--; p += 3) {
        const int r = p[0], g = p[1], b = p[2], grey = (r * 77 + g * 150 + b * 29) >> 8;
        switch (which) {
        case COLOURS_VIVID:             /* each a third further from grey */
            p[0] = in_range(r + (r - grey) / 3); p[1] = in_range(g + (g - grey) / 3); p[2] = in_range(b + (b - grey) / 3);
            break;
        case COLOURS_SOFT:              /* a quarter nearer to it, and black not as black */
            p[0] = (uint8_t)(12 + (r * 3 + grey) * 58 / 256); p[1] = (uint8_t)(12 + (g * 3 + grey) * 58 / 256);
            p[2] = (uint8_t)(12 + (b * 3 + grey) * 58 / 256);
            break;
        case COLOURS_WARM: p[0] = in_range(r * 270 >> 8); p[1] = (uint8_t)(g * 246 >> 8); p[2] = (uint8_t)(b * 205 >> 8); break;
        case COLOURS_GREY: p[0] = p[1] = p[2] = (uint8_t)grey; break;
        case COLOURS_AMBER: p[0] = (uint8_t)grey; p[1] = (uint8_t)(grey * 176 >> 8); p[2] = (uint8_t)(grey * 20 >> 8); break;
        case COLOURS_GREEN: p[0] = (uint8_t)(grey * 60 >> 8); p[1] = (uint8_t)grey; p[2] = (uint8_t)(grey * 90 >> 8); break;
        }
    }
}

/* ---- edges: the Scale3x way ---- */
void screen_round(const uint8_t *rgb, int w, int h, uint8_t *out)
{
#define AT(x, y) (rgb + ((y) * w + (x)) * 3)
#define SAME(a, b) (!memcmp(a, b, 3))
    for (int y = 0; y < h; y++) {
        const int up = y ? y - 1 : 0, down = y < h - 1 ? y + 1 : y;
        for (int x = 0; x < w; x++) {
            const int left = x ? x - 1 : 0, right = x < w - 1 ? x + 1 : x;
            const uint8_t *a = AT(left, up), *b = AT(x, up), *c = AT(right, up), *d = AT(left, y), *e = AT(x, y), *f = AT(right, y),
                *g = AT(left, down), *i = AT(x, down), *j = AT(right, down), *q[9] = { e, e, e, e, e, e, e, e, e };
            if (!SAME(b, i) && !SAME(d, f)) {
                const int db = SAME(d, b), bf = SAME(b, f), di = SAME(d, i), fi = SAME(i, f);
                if (db) q[0] = d;
                if ((db && !SAME(e, c)) || (bf && !SAME(e, a))) q[1] = b;
                if (bf) q[2] = f;
                if ((db && !SAME(e, g)) || (di && !SAME(e, a))) q[3] = d;
                if ((bf && !SAME(e, j)) || (fi && !SAME(e, c))) q[5] = f;
                if (di) q[6] = d;
                if ((di && !SAME(e, j)) || (fi && !SAME(e, g))) q[7] = i;
                if (fi) q[8] = f;
            }
            for (int k = 0; k < 9; k++) memcpy(out + ((y * 3 + k / 3) * w * 3 + x * 3 + k % 3) * 3, q[k], 3);
        }
    }
#undef AT
#undef SAME
}

/* ---- the glass ---- */
/* what each pixel of the screen lets through: the dark lines between the rows, and the stripes of red, green and blue.
 * It is multiplied with the picture. As that makes it darker, a glow of the picture is added */
static struct { SDL_Texture *t, *glow; int w, h, rows, which; } glass;
#define GLOW_W 160
#define GLOW_H 100

void screen_forget(void)
{
    if (glass.t) SDL_DestroyTexture(glass.t);
    if (glass.glow) SDL_DestroyTexture(glass.glow);
    memset(&glass, 0, sizeof glass);
}

/* where the glass is curved, from -1 to 1: the place in the flat picture that is seen there */
#define CURVE_X 0.030f
#define CURVE_Y 0.045f
static void curve(float *x, float *y)
{
    const float u = *x, v = *y;
    *x = u * (1 + CURVE_X * v * v);
    *y = v * (1 + CURVE_Y * u * u);
}

/* and the other way round, step by step */
static void curve_back(float *x, float *y)
{
    const float u = *x, v = *y;
    for (int i = 0; i < 6; i++) {
        const float a = u / (1 + CURVE_X * *y * *y), b = v / (1 + CURVE_Y * *x * *x);
        *x = a;
        *y = b;
    }
}

static void make_glass(SDL_Renderer *r, int w, int h, int rows, int which)
{
    screen_forget();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    glass.t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    glass.glow = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, GLOW_W, GLOW_H);
    glass.w = w; glass.h = h; glass.rows = rows; glass.which = which;
    void *q; int pitch;
    if (!glass.t || SDL_LockTexture(glass.t, NULL, &q, &pitch)) return;
    const int stripe = h >= 1400 ? 2 : 1;       /* pixels wide */
    const float dark = h < rows * 2 ? 0 : h < rows * 3 ? 0.3f : 0.4f;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float u = (x + 0.5f) * 2 / w - 1, v = (y + 0.5f) * 2 / h - 1, light = 1;
        if (which == SCREEN_CURVED) {
            curve(&u, &v);
            /* it ends softly, and is darker in the corners */
            const float edge = fminf((1 - fabsf(u)) * w / 2, (1 - fabsf(v)) * h / 2);
            light = edge < 0 ? 0 : edge < 2 ? edge / 2 : 1;
            light *= 1 - 0.25f * u * u * v * v;
        }
        const float in_row = (v + 1) / 2 * rows;
        light *= 1 - dark * (0.5f + 0.5f * cosf(in_row * 6.2831853f));
        const int on = x / stripe % 3;
        uint32_t c = 0xFF;
        for (int i = 0; i < 3; i++) c = c << 8 | (uint32_t)(255 * light * (i == on ? 1 : 0.85f));
        ((uint32_t *)((uint8_t *)q + y * pitch))[x] = c;
    }
    SDL_UnlockTexture(glass.t);
    SDL_SetTextureBlendMode(glass.t, SDL_BLENDMODE_MOD);
    if (glass.glow) { SDL_SetTextureBlendMode(glass.glow, SDL_BLENDMODE_ADD); SDL_SetTextureAlphaMod(glass.glow, 70); }
}

/* the texture as it is seen through the curved glass */
static void draw_curved(SDL_Renderer *r, SDL_Texture *t, SDL_Rect to)
{
    enum { N = 24 };
    static SDL_Vertex v[(N + 1) * (N + 1)];
    static int index[N * N * 6];
    Uint8 alpha = 255;
    SDL_GetTextureAlphaMod(t, &alpha);
    for (int i = 0; i < (N + 1) * (N + 1); i++) {
        const float x = (float)(i % (N + 1)) / N, y = (float)(i / (N + 1)) / N;
        float a = x * 2 - 1, b = y * 2 - 1;
        curve_back(&a, &b);
        v[i].position = (SDL_FPoint){ to.x + (a + 1) / 2 * to.w, to.y + (b + 1) / 2 * to.h };
        v[i].tex_coord = (SDL_FPoint){ x, y };
        v[i].color = (SDL_Color){ 255, 255, 255, alpha };
    }
    int n = 0;
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        const int a = y * (N + 1) + x, b = a + N + 1;
        index[n++] = a; index[n++] = a + 1; index[n++] = b;
        index[n++] = b; index[n++] = a + 1; index[n++] = b + 1;
    }
    SDL_RenderGeometry(r, t, v, (N + 1) * (N + 1), index, n);
}

static void lines(SDL_Renderer *r, SDL_Rect to, int rows)
{
    if (to.h < rows * 2) return;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 90);
    for (int y = 0; y < rows; y++) {    /* the lower half of each row */
        const int y0 = to.y + (y * 2 + 1) * to.h / (rows * 2), y1 = to.y + (y + 1) * to.h / rows;
        SDL_RenderFillRect(r, &(SDL_Rect){ to.x, y0, to.w, y1 - y0 });
    }
}

void screen_draw(SDL_Renderer *r, SDL_Texture *picture, SDL_Rect to, int rows, int which)
{
    if (which < SCREEN_CRT) {
        SDL_RenderCopy(r, picture, NULL, &to);
        if (which == SCREEN_LINES) lines(r, to, rows);
        return;
    }
    if (!glass.t || glass.w != to.w || glass.h != to.h || glass.rows != rows || glass.which != which) make_glass(r, to.w, to.h, rows, which);
    if (glass.glow && !SDL_SetRenderTarget(r, glass.glow)) {
        SDL_RenderCopy(r, picture, NULL, NULL);
        SDL_SetRenderTarget(r, NULL);
    }
    if (which == SCREEN_CURVED) draw_curved(r, picture, to); else SDL_RenderCopy(r, picture, NULL, &to);
    if (glass.t) SDL_RenderCopy(r, glass.t, NULL, &to);
    if (!glass.glow) return;
    if (which == SCREEN_CURVED) draw_curved(r, glass.glow, to); else SDL_RenderCopy(r, glass.glow, NULL, &to);
}
