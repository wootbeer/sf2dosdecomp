/* smooth.c - smooth motion (smooth.h). In a fight, the game draws the stage, the objects on it and what lies
 * over them, 10 times a second. This keeps the three apart, for the last two frames. Until the next, the
 * stage and the objects glide from where they were to where they are; the fighters' poses are the
 * game's own. Nothing here is seen by the game. */
#include "smooth.h"
#include "tracks.h"
#include "../game/x86.h"
#include "../game/watch.h"
#include "../game/fight.h"
#include <string.h>

#define W 320
#define H 200
#define GAME_FRAME 7                    /* display frames in 5 ticks */
#define FLASH 4                         /* display frames */
#define FAR 72                          /* further than this in one frame is a jump, not a movement */
#define SPRITE_MOST 0x5600
#define SHADOW 0x0A8A                   /* its routine */

typedef struct {
    uint16_t obj, run;
    int player;                         /* a part of a fighter: his number, or -1 */
    int ax_, ay_;                       /* its place, without what a pose adds to it */
    int x, y, w, h;                     /* its sprite */
    uint8_t p[SPRITE_MOST];
} Thing;

typedef struct {
    int whole;                          /* a stage, and objects on it */
    int where, x, y;                    /* which, and how far it is scrolled */
    uint8_t back[W * H];
    int n;
    Thing thing[32];
} Frame;

static Frame frames[2], *now = &frames[0], *last = &frames[1];
static uint8_t over[W * H], over_set[W * H], out[W * H];
static enum { NOTHING, STAGE, ITS_OBJECTS, OVER } part;
static uint64_t shown_at;
/* the flash at a hit. A bit for each player: hit since the last frame of the game, and in the one that is shown */
int flash_on;
static int hit_now, hit_shown;
static uint8_t lit[W * H];
static int active;
int game_typing;
long smooth_shown, smooth_wrong;

static int place_of(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static int word(uint16_t off) { return place_of(&V8(off)); }

static void compose(int k, int of);

static void show(void)
{
    active = part == OVER;
    hit_shown = hit_now;
    hit_now = 0;
    now->whole = active;
    if (active) {
        smooth_shown++;
        compose(0, 1);
        for (int i = 0; i < W * H; i++) if (out[i] != M8(screen_buf, i)) { smooth_wrong++; break; }
    }
    shown_at = eng_m.frame_no;
    part = NOTHING;
}

void (*on_hit)(int player, int points, int left);
static void watch(int what, const uint16_t *v)
{
    const uint16_t a = v[0], b = v[1], c = v[2], d = v[3];
    Thing *t = now->n ? &now->thing[now->n - 1] : NULL;
    switch (what) {
    case WATCH_STAGE: {
        Frame *f = last; last = now; now = f;
        now->whole = 0; now->n = 0;
        now->where = stage; now->x = (int16_t)a; now->y = (int16_t)b;
        part = STAGE;
        break; }
    case WATCH_OBJECTS:
        if (part != STAGE) { part = NOTHING; break; }
        part = ITS_OBJECTS;
        for (int i = 0; i < W * H; i++) now->back[i] = M8(screen_buf, i);
        break;
    case WATCH_OBJECT: {
        if (part != ITS_OBJECTS || now->n == 32) break;
        t = &now->thing[now->n++];
        const Object *o = object(a), *on = o->flags & OBJ_RELATIVE ? object(o->on) : o;
        t->obj = a; t->run = o->run;
        t->player = -1;
        if (o->run != SHADOW) for (int i = 0; i < 2; i++)
            if (a == (i ? player_2 : player_1)->obj || (o->flags & OBJ_RELATIVE && o->on == (i ? player_2 : player_1)->obj)) t->player = i;
        t->ax_ = on->x; t->ay_ = on->y;
        t->w = 0;
        break; }
    case WATCH_SPRITE:
        if (part != ITS_OBJECTS || !t || (uint32_t)a * b > SPRITE_MOST) break;
        t->w = a; t->h = b; t->x = (int16_t)c; t->y = (int16_t)d;
        for (int i = 0; i < a * b; i++) t->p[i] = M8(v[4], i);
        if (t->run == SHADOW) t->ay_ = t->y;    /* it stays on the floor when he jumps */
        break;
    case WATCH_OBJECTS_END:
        if (part != ITS_OBJECTS) break;
        part = OVER;
        memset(over_set, 0, sizeof over_set);
        break;
    case WATCH_PIXELS:
        if (part != OVER) break;
        for (uint16_t y = 0, from = c; y < v[4]; y++, from += v[5])
            for (uint16_t x = 0; x < d; x++) {
                const uint8_t p = M8(b, from++);
                const uint32_t at = a + y * W + x;
                if ((p || !v[6]) && at < W * H) { over[at] = p; over_set[at] = 1; }
            }
        break;
    case WATCH_BOX:
        if (part != OVER) break;
        for (int y = 0; y < c; y++) for (int x = 0; x < b; x++) {
            const int at = a + y * W + x;
            if (at < W * H) { over[at] = x & 1 ? d >> 8 : d; over_set[at] = 1; }
        }
        break;
    case WATCH_HIT: hit_now |= 1 << a; if (on_hit) on_hit(a, b, c); break;
    case WATCH_SONG: tracks_song(a == 0xFFFF ? -1 : a, b == 0xFFFF ? -1 : b / 2); break;
    case WATCH_TYPING: game_typing = a; break;
    case WATCH_SHOW: show(); break;
    }
}

/* k/of of d, to the nearest */
static int part_of(int d, int k, int of) { const int v = d * k * 2; return (v < 0 ? v - of : v + of) / (of * 2); }
static int near_to(int d) { return d >= -FAR && d <= FAR; }

/* the picture k/of of the way back from this frame to the one before */
static void compose(int k, int of)
{
    memset(lit, 0, sizeof lit);
    int dx_ = last->x - now->x, dy_ = last->y - now->y;         /* the scroll's change */
    const int moves = k && last->whole && last->where == now->where && near_to(dx_) && near_to(dy_);
    if (!moves) dx_ = dy_ = 0;
    const int sx = part_of(dx_, k, of), sy = part_of(dy_, k, of);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int u = x + sx, v = y - sy;             /* there in this frame's stage; if it is outside, in the last one's */
        const uint8_t *b = now->back;
        if (u < 0 || u >= W || v < 0 || v >= H) {
            const int u2 = u - dx_, v2 = v + dy_;
            if (u2 >= 0 && u2 < W && v2 >= 0 && v2 < H) { u = u2; v = v2; b = last->back; }
            else { u = u < 0 ? 0 : u >= W ? W - 1 : u; v = v < 0 ? 0 : v >= H ? H - 1 : v; }
        }
        out[y * W + x] = b[v * W + u];
    }
    for (int i = 0; i < now->n; i++) {
        const Thing *t = &now->thing[i];
        if (!t->w) continue;
        int mx = 0, my = 0;
        if (moves) for (int j = 0; j < last->n; j++) {
            const Thing *o = &last->thing[j];
            if (o->obj != t->obj || o->run != t->run) continue;
            /* how it moved over the stage. The stage's own movement is added as it was drawn, or the two would shake */
            const int ox = o->ax_ - t->ax_ + dx_, oy = o->ay_ - t->ay_ - dy_;
            if (near_to(ox) && near_to(oy)) { mx = part_of(ox, k, of); my = part_of(oy, k, of); }
            break;
        }
        const uint8_t light = t->player >= 0 && hit_shown >> t->player & 1;
        const int x0 = t->x - sx + mx, y0 = t->y + sy + my;
        for (int y = 0; y < t->h; y++) {
            if (y0 + y < 0 || y0 + y >= H) continue;
            for (int x = 0; x < t->w; x++) {
                const uint8_t c = t->p[y * t->w + x];
                if (!c || x0 + x < 0 || x0 + x >= W) continue;
                out[(y0 + y) * W + x0 + x] = c;
                lit[(y0 + y) * W + x0 + x] = light;
            }
        }
    }
    for (int i = 0; i < W * H; i++) if (over_set[i]) { out[i] = over[i]; lit[i] = 0; }
}

void smooth_begin(void) { game_watch = watch; }

const uint8_t *flash_picture(int *how)
{
    static const uint8_t left[FLASH] = { 220, 220, 150, 80 };
    const uint64_t at = eng_m.frame_no - shown_at;
    if (!flash_on || !hit_shown || !active || part != NOTHING || at >= FLASH) return NULL;
    *how = left[at];
    return lit;
}

const uint8_t *smooth_picture(int glide)
{
    if (!glide && !(flash_on && hit_shown)) return NULL;
    if (!active || part != NOTHING || eng_m.vmode != 0x13) return NULL;
    const int64_t at = (int64_t)(eng_m.frame_no - shown_at);
    if (at < 0 || at >= GAME_FRAME) return NULL;
    compose(glide ? GAME_FRAME - (int)at : 0, GAME_FRAME);
    return out;
}
