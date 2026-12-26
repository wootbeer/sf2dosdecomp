/* smooth.c - smooth motion and the wide screen (smooth.h). The game draws a fight 10 times a second: the stage, the
 * objects on it, and what lies over them. The last two frames are kept in these parts, and things glide from one to the
 * other. The game sees nothing of this */
#include "smooth.h"
#include "audio.h"
#include "between.h"
#include "larger.h"
#include "moment.h"
#include "pictures.h"
#include "../game/x86.h"
#include "../game/watch.h"
#include "../game/fight.h"
#include "../engine/ext.h"
#include "../engine/machine.h"
#include <stdlib.h>
#include <string.h>

#define W 320
#define H 200
#define GAME_FRAME 7                    /* display frames in 5 ticks */
#define PARTS 64                        /* of a display frame: a fast monitor shows more pictures than the PC did */
#define FLASH 4                         /* display frames */
#define FAR 72                          /* further than this in one frame is a jump, not a movement */
#define THINGS 32
#define SPRITE_MOST 0x5600
#define SHADOW 0x0A8A                   /* its routine */

typedef struct {
    uint16_t obj, run;
    int player;                         /* a part of a fighter: his number, or -1 */
    int ax_, ay_;                       /* its place, without what a pose adds to it */
    int x, y, w, h;                     /* its sprite */
    uint16_t sprite, colours, turned;   /* which that is, what is added to its colours, and OBJ_FLIP_X and _Y */
    int is_shot, speed, gone;           /* gone: the game has let go of it, as it was off its screen */
    uint8_t p[SPRITE_MOST];
} Thing;

typedef struct {
    int whole;                          /* a stage, and objects on it */
    int where, x, y;                    /* which, and how far it is scrolled */
    uint8_t back[W * H], text[W * H], text_set[W * H];  /* all behind the objects, and what of it is over the stage */
    int n;
    Thing thing[THINGS];
} Frame;

static Frame frames[2], *now = &frames[0], *last = &frames[1];
static uint8_t over[W * H], over_set[W * H], base[W * H], flat[W * H],         /* base: without what is over it */
    out[WIDE_MOST * H];
static enum { NOTHING, STAGE, TEXTS, ITS_OBJECTS, OVER } part;
static uint64_t shown_at;
/* the flash at a hit. A bit for each player: hit since the last frame of the game, and in the one that is shown */
int flash_on;
static int hit_now, hit_shown;
static uint8_t lit[WIDE_MOST * H];
static int active;
static uint8_t kept[WIDE_MOST * H];        /* a wide picture that was put back, and how wide */
static int kept_wide, out_wide;             /* out_wide: out is a wide one */
int game_typing;
double smooth_phase;
static uint32_t version, out_version;       /* they change when all this does: moment.h */
long smooth_shown, smooth_wrong;

static int place_of(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static int word(uint16_t off) { return place_of(&V8(off)); }


/* where a picture is made: n times as large as the game's, and `lit` as flash_picture tells. round: as in larger.h */
typedef struct { uint8_t *out, *lit; int n, round; } Canvas;
static const Canvas small = { out, lit, 1, 0 };
static uint8_t fine_out[WIDE_MOST * H * LARGEST * LARGEST], fine_lit[WIDE_MOST * H * LARGEST * LARGEST];
static void compose(Canvas c, int k, int of, int wide, int poses);

/* ---- all of the stage ---- */
enum { STRIPS = 10, STRIP_WIDE = 64, TOP_HIGH = 176, STAGE_HIGH = 232, STAGE_WIDE = STRIPS * STRIP_WIDE, FIGHTS = 24 /* and then the bonus stages */ };
static uint8_t art[STAGE_HIGH][STAGE_WIDE];
static int art_of = -1;
static uint8_t large_art[STAGE_HIGH * STAGE_WIDE * LARGEST * LARGEST]; static int large_n, large_round;       /* 0: not made yet */

/* a strip, from where the game has it: its own memory, XMS or EMS */
static int strip(uint16_t res, int x, int y, int high)
{
    const uint16_t e = (uint16_t)~res * 11, seg = M16(res_table, e);
    if ((int16_t)res >= 0 || !(M8(res_table, e + 10) & 4)) return 0;    /* it is not there now */
    uint32_t size;
    const uint8_t *const own = game_own ? game_own(res, &size) : NULL;
    for (int i = 0; i < high * STRIP_WIDE; i++) {
        const uint32_t far = (uint32_t)(seg - 0xA000) * 128 + i;
        art[y + i / STRIP_WIDE][x + i % STRIP_WIDE] = own ? own[i] : seg < 0xA000 ? M8(seg, i) : eng_ext_read((has_xms == 0xFF ? EXT_XMS : EXT_EMS) + (far >> 14), far & 0x3FFF);
    }
    return 1;
}

static int load_art(int which)
{
    if (which == art_of) return 1;
    const uint16_t info = V16(0x2646 + which);
    art_of = -1;
    large_n = 0;
    if (which < FIGHTS && V16(info + 2) != STAGE_WIDE - W) return 0;
    for (int i = 0; i < (which < FIGHTS ? STRIPS : W / STRIP_WIDE); i++)
        if (!strip(V16(info + 4 + i * 2), i * STRIP_WIDE, 0, TOP_HIGH) ||
            !strip(V16(info + 4 + (STRIPS + i) * 2), i * STRIP_WIDE, TOP_HIGH, STAGE_HIGH - TOP_HIGH)) return 0;
    art_of = which;
    return 1;
}

static int has_art(int which) { return which < FIGHTS && load_art(which); }     /* the bonus stages are 320 wide */

/* the game lets go of the stage when a fight is left */
static int is_loaded(int which)
{
    const uint16_t res = V16(V16(0x2646 + which) + 4);
    return which >= FIGHTS || ((int16_t)res < 0 && M8(res_table, (uint16_t)~res * 11 + 10) & 4);
}

/* The PC may still have a stage that was drawn with other pictures: the game only draws all of it when it scrolls. So make it
 * forget how far it is scrolled, and give it the stage's colours: the player's own, or the original's */
void smooth_stage_again(int own)
{
    int times, first;
    const uint8_t *pal[2];
    if (!game_own) return;              /* online nothing in the PC is touched */
    V16(0x25C6) = 0xFFFF;
    if (stage >= FIGHTS + 6 || !is_loaded(stage)) return;
    if (!pictures_stage(V16(V16(0x2646 + stage) + 4), stage < FIGHTS ? STAGE_WIDE : W, &times, pal, &first)) return;
    const size_t n = (size_t)(256 - first) * 3;
    uint8_t *const at[3] = { &V8(0xF46 + first * 3), &V8(0x1246 + first * 3), eng_m.dac + first * 3 };     /* the palette, its copy, the VGA's */
    for (int i = 0; i < 3; i++) if (!memcmp(at[i], pal[!own], n)) memcpy(at[i], pal[own], n);
}

void smooth_art_again(void) { art_of = -1; smooth_large_again(); }

/* a shot goes on when it leaves the game's screen, as a wide one still shows it */
static void shots_go_on(void)
{
    for (int i = 0; i < now->n; i++) {
        Thing *t = &now->thing[i];
        for (int j = 0; j < last->n; j++) if (last->thing[j].obj == t->obj && last->thing[j].run == t->run) t->speed = t->x - last->thing[j].x;
    }
    if (!last->whole || last->where != now->where) return;
    for (int j = 0; j < last->n && now->n < THINGS; j++) {
        const Thing *t = &last->thing[j];
        const int x = t->x + t->speed;
        if (!t->is_shot || !t->speed || (x > -48 && x < 336) || x < -WIDE_MOST || x > WIDE_MOST) continue;
        int there = 0;
        for (int i = 0; i < now->n; i++) there |= now->thing[i].obj == t->obj && now->thing[i].run == t->run;
        if (there) continue;
        Thing *g = &now->thing[now->n++];
        *g = *t;
        g->x = x;
        g->ax_ += t->speed;
        g->gone = 1;
    }
}

static void show(void)
{
    active = part == OVER;
    hit_shown = hit_now;
    hit_now = 0;
    if (part != NOTHING) now->whole = active;   /* else only something more was drawn over it, like ROUND 1 */
    if (active) {
        shots_go_on();
        smooth_shown++;
        compose(small, 0, 1, W, 0);
        for (int i = 0; i < W * H; i++) if (out[i] != M8(screen_buf, i)) { smooth_wrong++; break; }
        out_wide = kept_wide = 0;
        memcpy(flat, out, sizeof flat);
    } else if (now->whole && !is_loaded(now->where)) now->whole = out_wide = kept_wide = 0;      /* the title, after Esc */
    else if (now->whole) {
        for (int i = 0; i < W * H; i++) flat[i] = over_set[i] ? over[i] : base[i];
        for (int i = 0; i < W * H; i++) if (flat[i] != M8(screen_buf, i)) { now->whole = 0; break; }
        out_wide = kept_wide = 0;
    }
    shown_at = eng_m.frame_no;
    part = NOTHING;
}

void (*on_hit)(int player, int points, int left);
static void watch(int what, const uint16_t *v)
{
    const uint16_t a = v[0], b = v[1], c = v[2], d = v[3];
    version++;
    Thing *t = now->n ? &now->thing[now->n - 1] : NULL;
    const int draws = part == OVER || part == TEXTS || (part == NOTHING && now->whole);
    uint8_t *const to = part == TEXTS ? now->text : over, *const set = part == TEXTS ? now->text_set : over_set;
    switch (what) {
    case WATCH_STAGE: {
        Frame *f = last; last = now; now = f;
        now->whole = 0; now->n = 0;
        now->where = stage; now->x = (int16_t)a; now->y = (int16_t)b;
        part = STAGE;
        break; }
    case WATCH_TEXTS:
        if (part != STAGE) break;
        part = TEXTS;
        memset(now->text_set, 0, sizeof now->text_set);
        break;
    case WATCH_OBJECTS:
        if (part != TEXTS) { part = NOTHING; break; }
        part = ITS_OBJECTS;
        for (int i = 0; i < W * H; i++) now->back[i] = M8(screen_buf, i);
        break;
    case WATCH_OBJECT: {
        if (part != ITS_OBJECTS || now->n == THINGS) break;
        t = &now->thing[now->n++];
        const Object *o = object(a), *on = o->flags & OBJ_RELATIVE ? object(o->on) : o;
        t->obj = a; t->run = o->run;
        t->player = -1;
        if (o->run != SHADOW) for (int i = 0; i < 2; i++)
            if (a == (i ? player_2 : player_1)->obj || (o->flags & OBJ_RELATIVE && o->on == (i ? player_2 : player_1)->obj)) t->player = i;
        t->ax_ = on->x; t->ay_ = on->y;
        t->w = t->speed = t->gone = 0;
        t->is_shot = o->flags & OBJ_IS_SHOT && !(o->flags & OBJ_RELATIVE);
        break; }
    case WATCH_SPRITE:
        if (part != ITS_OBJECTS || !t || (uint32_t)a * b > SPRITE_MOST) break;
        t->w = a; t->h = b; t->x = (int16_t)c; t->y = (int16_t)d;
        t->sprite = v[5]; t->colours = v[6]; t->turned = v[7];
        for (int i = 0; i < a * b; i++) t->p[i] = M8(v[4], i);
        if (t->run == SHADOW) t->ay_ = t->y;    /* it stays on the floor when he jumps */
        break;
    case WATCH_OBJECTS_END:
        if (part != ITS_OBJECTS) break;
        part = OVER;
        memset(over_set, 0, sizeof over_set);
        break;
    case WATCH_PIXELS:
        if (!draws) break;
        for (uint16_t y = 0, from = c; y < v[4]; y++, from += v[5])
            for (uint16_t x = 0; x < d; x++) {
                const uint8_t p = M8(b, from++);
                const uint32_t at = a + y * W + x;
                if ((p || !v[6]) && at < W * H) { to[at] = p; set[at] = part != NOTHING || p != base[at]; }       /* or it is wiped */
            }
        break;
    case WATCH_BOX:
        if (!draws) break;
        for (int y = 0; y < c; y++) for (int x = 0; x < b; x++) {
            const int at = a + y * W + x;
            if (at < W * H) { to[at] = x & 1 ? d >> 8 : d; set[at] = 1; }
        }
        break;
    case WATCH_HIT: hit_now |= 1 << a; if (on_hit) on_hit(a, b, c); break;
    case WATCH_SONG: audio_song(a == 0xFFFF ? -1 : a, b == 0xFFFF ? -1 : b / 2); break;
    case WATCH_TYPING: game_typing = a; break;
    case WATCH_SHOW: show(); break;
    }
}

/* k/of of d, to the nearest */
static int part_of(int d, int k, int of) { const int v = d * k * 2; return (v < 0 ? v - of : v + of) / (of * 2); }
static int near_to(int d) { return d >= -FAR && d <= FAR; }

/* one layer over the picture, in its middle */
static void lay(Canvas c, const uint8_t *p, const uint8_t *set, int wide)
{
    static uint8_t mixed[W * H], big[W * H * LARGEST * LARGEST];
    const int n = c.n, row = wide * n, left = (wide - W) / 2 * n;
    int used[256] = { 0 }, none = 0, first = H, end = 0;
    for (int i = 0; i < W * H; i++) if (set[i]) { used[p[i]] = 1; if (i / W < first) first = i / W; end = i / W + 1; }
    if (first >= end) return;
    while (none < 255 && used[none]) none++;    /* a colour it does not have stands for nothing */
    for (int i = first * W; i < end * W; i++) mixed[i] = set[i] ? p[i] : (uint8_t)none;
    larger(mixed + first * W, W, end - first, n, c.round, none, big);
    for (int y = 0; y < (end - first) * n; y++) {
        const uint8_t *const from = big + y * W * n;
        const int at = (first * n + y) * row + left;
        for (int x = 0; x < W * n; x++) if (from[x] != none) { c.out[at + x] = from[x]; c.lit[at + x] = 0; }
    }
}

/* the stage of the game's own width, n times as large, sx and sy from where it is now. by_x, by_y: how far the last frame's is */
static void behind(uint8_t *to, int n, int sx, int sy, int by_x, int by_y)
{
    const int w = W * n, h = H * n;
    by_x *= n; by_y *= n;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int u = x + sx, v = y - sy;             /* there in this frame's stage; if it is outside, in the last one's */
        const uint8_t *b = now->back;
        if (u < 0 || u >= w || v < 0 || v >= h) {
            const int u2 = u - by_x, v2 = v + by_y;
            if (u2 >= 0 && u2 < w && v2 >= 0 && v2 < h) { u = u2; v = v2; b = last->back; }
            else { u = u < 0 ? 0 : u >= w ? w - 1 : u; v = v < 0 ? 0 : v >= h ? h - 1 : v; }
        }
        to[y * w + x] = b[v / n * W + u / n];
    }
}

/* how far the stage has moved since the last frame, if it glides */
static int stage_moved(int k, int *by_x, int *by_y)
{
    *by_x = last->x - now->x; *by_y = last->y - now->y;
    if (k && last->whole && last->where == now->where && near_to(*by_x) && near_to(*by_y)) return 1;
    *by_x = *by_y = 0;
    return 0;
}

/* and one thing. The stage's own movement is added as it was drawn, or the two would shake */
static void thing_moved(const Thing *t, int by_x, int by_y, int *mx, int *my)
{
    *mx = *my = 0;
    for (int j = 0; j < last->n; j++) {
        const Thing *o = &last->thing[j];
        if (o->obj != t->obj || o->run != t->run || (o->gone && !t->gone)) continue;
        const int ox = o->ax_ - t->ax_ + by_x, oy = o->ay_ - t->ay_ - by_y;
        if (near_to(ox) && near_to(oy)) { *mx = ox; *my = oy; }
        return;
    }
}

/* ---- a fighter's pose in between ---- */
#define MARGIN 4                        /* around the two poses, as they bend */
typedef struct { int n, ax_, ay_, x0, y0, x1, y1; } Whole;
typedef struct { int x, y, w, h; } Place;

/* the parts of a fighter as one picture. x0 to y1: where that is, from the first part's place */
static Whole whole_of(const Frame *f, int player)
{
    Whole w = { 0, 0, 0, 9999, 9999, -9999, -9999 };
    for (int i = 0; i < f->n; i++) {
        const Thing *const t = &f->thing[i];
        if (t->player != player || !t->w) continue;
        if (!w.n++) { w.ax_ = t->ax_; w.ay_ = t->ay_; }
        const int x = t->x - w.ax_, y = t->y - w.ay_;
        if (x < w.x0) w.x0 = x;
        if (y < w.y0) w.y0 = y;
        if (x + t->w > w.x1) w.x1 = x + t->w;
        if (y + t->h > w.y1) w.y1 = y + t->h;
    }
    return w;
}

static void draw_whole(const Frame *f, int player, uint8_t *to, int row, int left, int top)
{
    for (int i = 0; i < f->n; i++) {
        const Thing *const t = &f->thing[i];
        if (t->player != player || !t->w) continue;
        for (int y = 0; y < t->h; y++) for (int x = 0; x < t->w; x++)
            if (t->p[y * t->w + x]) to[(t->y - top + y) * row + t->x - left + x] = t->p[y * t->w + x];
    }
}

/* the pose, and as x, y, w and h where it is in this frame. NULL: it is the same one, or it cannot be done */
static const uint8_t *pose(int player, int k, int of, Canvas c, Place *at)
{
    static uint8_t a[BETWEEN_SIDE * BETWEEN_SIDE], b[BETWEEN_SIDE * BETWEEN_SIDE];
    const Whole p = whole_of(last, player), q = whole_of(now, player);
    if (!p.n || !q.n) return NULL;
    const int x0 = (p.x0 < q.x0 ? p.x0 : q.x0) - MARGIN, y0 = (p.y0 < q.y0 ? p.y0 : q.y0) - MARGIN;
    at->w = (p.x1 > q.x1 ? p.x1 : q.x1) + MARGIN - x0;
    at->h = (p.y1 > q.y1 ? p.y1 : q.y1) + MARGIN - y0;
    if (at->w > BETWEEN_SIDE || at->h > BETWEEN_SIDE) return NULL;
    at->x = q.ax_ + x0; at->y = q.ay_ + y0;
    memset(a, 0, (size_t)at->w * (size_t)at->h);
    memset(b, 0, (size_t)at->w * (size_t)at->h);
    draw_whole(last, player, a, at->w, p.ax_ + x0, p.ay_ + y0);
    draw_whole(now, player, b, at->w, at->x, at->y);
    if (!memcmp(a, b, (size_t)at->w * (size_t)at->h)) return NULL;
    return between(a, b, at->w, at->h, k, of, eng_m.dac, c.n, c.round);
}

/* p is as large as the canvas, and so are its size and place */
static void lay_thing(Canvas c, const uint8_t *p, int w, int h, int x0, int y0, int wide, uint8_t light)
{
    const int row = wide * c.n;
    for (int y = y0 < 0 ? -y0 : 0; y < h && y0 + y < H * c.n; y++) for (int x = x0 < 0 ? -x0 : 0; x < w && x0 + x < row; x++) {
        const uint8_t is = p[y * w + x];
        if (!is) continue;
        c.out[(y0 + y) * row + x0 + x] = is;
        c.lit[(y0 + y) * row + x0 + x] = light;
    }
}

static const uint8_t *art_for(Canvas c)
{
    if (c.n == 1) return art[0];
    if (large_n != c.n || large_round != c.round) larger(art[0], STAGE_WIDE, STAGE_HIGH, c.n, c.round, -1, large_art);
    large_n = c.n; large_round = c.round;
    return large_art;
}

/* the picture k/of of the way back from this frame to the one before. Wider than the game's, it needs has_art */
static void compose(Canvas c, int k, int of, int wide, int poses)
{
    static uint8_t big[SPRITE_MOST * LARGEST * LARGEST];
    const int n = c.n, row = wide * n;
    if (n == 1) out_version++;
    memset(c.lit, 0, (size_t)(row * H * n));
    int dx_, dy_;
    const int moves = stage_moved(k, &dx_, &dy_);
    /* from here on in pixels of the canvas */
    const int sx = part_of(dx_ * n, k, of), sy = part_of(dy_ * n, k, of), camera = now->x * n + sx;
    int left = camera - (wide - W) / 2 * n;     /* the first column of the stage that is seen: it ends at its ends */
    if (left > (STAGE_WIDE - wide) * n) left = (STAGE_WIDE - wide) * n;
    if (left < 0) left = 0;
    if (has_art(now->where)) {
        const uint8_t *const stages = art_for(c);
        for (int y = 0; y < H * n; y++) {
            int v = y - now->y * n - sy;
            v = v < 0 ? 0 : v >= STAGE_HIGH * n ? STAGE_HIGH * n - 1 : v;
            memcpy(c.out + y * row, stages + v * STAGE_WIDE * n + left, (size_t)row);
        }
        lay(c, now->text, now->text_set, wide);
    } else behind(c.out, n, sx, sy, dx_, dy_);
    int posed[2] = { 0, 0 };                    /* 1: this fighter is drawn, all parts of him */
    for (int i = 0; i < now->n; i++) {
        const Thing *t = &now->thing[i];
        if (!t->w || (t->gone && wide == W)) continue;
        int mx = 0, my = 0;
        if (moves) { thing_moved(t, dx_, dy_, &mx, &my); mx = part_of(mx * n, k, of); my = part_of(my * n, k, of); }
        const uint8_t light = t->player >= 0 && hit_shown >> t->player & 1;
        const int by_x = mx - sx + (wide == W ? 0 : camera - left), by_y = sy + my;
        if (t->player >= 0 && posed[t->player]) continue;
        Place at;
        const uint8_t *p = poses && moves && t->player >= 0 ? pose(t->player, k, of, c, &at) : NULL;
        if (p) posed[t->player] = 1;
        else {
            at = (Place){ t->x, t->y, t->w, t->h };
            p = t->p;
            if (n > 1) { larger(p, t->w, t->h, n, c.round, 0, big); p = big; }
        }
        lay_thing(c, p, at.w * n, at.h * n, at.x * n + by_x, at.y * n + by_y, wide, light);
    }
    if (wide == W && !k && n == 1) memcpy(base, c.out, sizeof base);
    lay(c, over, over_set, wide);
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

/* the PC's screen has the last frame of a fight. The game is in the middle of the next one if `part` says so */
static int is_shown(void) { return eng_m.vmode == 0x13 && !memcmp(flat, eng_m.mem + 0xA0000, sizeof flat); }

/* how much of the way back to the last frame is left, of GAME_FRAME * PARTS */
static int left_to_go(int64_t at)
{
    const int k = (GAME_FRAME - (int)at) * PARTS - (int)(smooth_phase * PARTS);
    return k > 0 ? k : 0;
}

const uint8_t *smooth_picture(int glide, int *wide)
{
    const int most = *wide;
    const int64_t at = (int64_t)(eng_m.frame_no - shown_at);
    *wide = W;
    if (most > W && is_shown()) {
        if (kept_wide) { *wide = kept_wide; return kept; }
        if (part == NOTHING && now->whole && has_art(now->where)) {
            compose(small, glide && active && at >= 0 && at < GAME_FRAME ? left_to_go(at) : 0, GAME_FRAME * PARTS, most, glide > 1);
            out_wide = most;
        }
        if (out_wide == most) { *wide = most; return out; }     /* or it is still the last one */
    }
    if (!glide && !(flash_on && hit_shown)) return NULL;
    if (!active || part != NOTHING || eng_m.vmode != 0x13) return NULL;
    if (at < 0 || at >= GAME_FRAME) return NULL;
    compose(small, glide ? left_to_go(at) : 0, GAME_FRAME * PARTS, W, glide > 1);
    out_wide = 0;
    return out;
}

/* ---- the player's own pictures, larger than the game's (pictures.h) ----
 * The same picture as compose makes, but n times as wide and high, and in red, green and blue */
static uint8_t large[WIDE_MOST * PICTURES_MOST * H * PICTURES_MOST * 3];
static int large_there;
static uint32_t large_key;
static uint32_t fine_key;
void smooth_large_again(void) { large_key = fine_key = 0; }

/* a number for what these pictures are made of */
static uint32_t key_of(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    uint32_t h = 2166136261u;
    const uint32_t all[] = { version, a, b, c, d };
    for (int i = 0; i < 5; i++) h = (h ^ all[i]) * 16777619u;
    for (int i = 0; i < 768; i++) h = (h ^ eng_m.dac[i]) * 16777619u;
    return h | 1;
}

static uint8_t eight(int v) { return (uint8_t)(v << 2 | v >> 4); }

/* how far the stage's colours have faded, 0 to 256, from its 1 or 2 palettes: by the one they are more like */
static int faded(const uint8_t *const pal[2], int first)
{
    double best = 1e30;
    int level = 256;
    for (int i = 0; i < 2; i++) {
        double both = 0, own = 0, off = 0;
        const uint8_t *const is = eng_m.dac + first * 3;
        const int n = (256 - first) * 3;
        for (int k = 0; k < n; k++) { both += is[k] * pal[i][k]; own += pal[i][k] * pal[i][k]; }
        const double level_now = own ? both / own : 1;
        for (int k = 0; k < n; k++) off += (is[k] - level_now * pal[i][k]) * (is[k] - level_now * pal[i][k]);
        if (off < best) { best = off; level = level_now > 0.97 ? 256 : (int)(level_now * 256); }
    }
    return level;
}

/* a pixel of the game's is a block */
static void block(int x, int y, int n, int wide, const uint8_t *c)
{
    for (int v = y; v < y + n; v++) for (int u = x; u < x + n; u++) memcpy(large + (v * wide * n + u) * 3, c, 3);
}
static void lay_large(const uint8_t *p, const uint8_t *set, int n, int wide, uint8_t (*rgb)[3])
{
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
        if (set[y * W + x]) block(((wide - W) / 2 + x) * n, y * n, n, wide, rgb[p[y * W + x]]);
}

/* what the next functions share: the picture is n times as large as the game's, and rgb has the colours */
typedef struct { int n, row; uint8_t rgb[256][3]; } Large;

/* darker, as the game's fades */
static void darken(uint8_t *p, int level) { for (int i = 0; i < 3; i++) p[i] = (uint8_t)(p[i] * level >> 8); }

/* the whole stage, seen from left. own: the player's picture of it, times as large as the game's, or NULL */
static void large_stage(const Large *l, int left, int sy, const uint8_t *own, int times, int level)
{
    const int n = l->n;
    for (int y = 0; y < H * n; y++) {
        int v = y - now->y * n - sy;
        v = v < 0 ? 0 : v >= STAGE_HIGH * n ? STAGE_HIGH * n - 1 : v;
        uint8_t *to = large + y * l->row * 3;
        if (!own) { for (int x = 0; x < l->row; x++, to += 3) memcpy(to, l->rgb[art[v / n][(left + x) / n]], 3); continue; }
        const uint8_t *const from = own + (size_t)(v * times / n) * STAGE_WIDE * times * 3;
        if (times == n) memcpy(to, from + left * 3, (size_t)l->row * 3);
        else for (int x = 0; x < l->row; x++) memcpy(to + x * 3, from + (left + x) * times / n * 3, 3);
        if (level < 256) for (int x = 0; x < l->row; x++) darken(to + x * 3, level);
    }
}

/* the part of the stage that the game shows, sx and sy of its pixels away. own is only where the game shows the stage */
static void large_behind(const Large *l, int sx, int sy, int dx_, int dy_, const uint8_t *own, int times, int level)
{
    static uint8_t plain[W * H];
    const int n = l->n, down = now->y + sy;
    behind(plain, 1, sx, sy, dx_, dy_);
    for (int y = 0; y < H * n; y++) {
        const int v = y - down * n, in_it = own && v >= 0 && v < STAGE_HIGH * n;
        const uint8_t *const from = in_it ? own + (size_t)(v * times / n) * W * times * 3 : NULL, *const is = plain + y / n * W;
        uint8_t *to = large + y * l->row * 3;
        for (int x = 0; x < W * n; x++, to += 3) {
            const int same = in_it && is[x / n] == art[v / n][x / n];
            memcpy(to, same ? from + x * times / n * 3 : l->rgb[is[x / n]], 3);
            if (same && level < 256) darken(to, level);
        }
    }
}

/* an object with its corner at x0, y0. lit_up: how far towards white, of 256 */
static void large_thing(const Large *l, const Thing *t, int x0, int y0, int lit_up)
{
    int size = 1;
    const int n = l->n;
    const Mixed *const drawn = pictures_sprite(t->sprite, t->w, t->h, &size);
    const int high = t->h * size, across = t->w * size;
    for (int y = y0 < 0 ? -y0 : 0; y < t->h * n && y0 + y < H * n; y++) {
        const int v = t->turned & OBJ_FLIP_Y ? high - 1 - y * size / n : y * size / n;
        uint8_t *const to = large + ((y0 + y) * l->row + x0) * 3;
        for (int x = x0 < 0 ? -x0 : 0; x < t->w * n && x0 + x < l->row; x++) {
            uint8_t c[3];
            int seen = 255;
            if (drawn) {
                const Mixed m = drawn[v * across + (t->turned & OBJ_FLIP_X ? across - 1 - x * size / n : x * size / n)];
                if (!(seen = m.seen)) continue;
                const uint8_t *const p = l->rgb[(m.colour + t->colours) & 255], *const q = l->rgb[(m.other + t->colours) & 255];
                for (int j = 0; j < 3; j++) c[j] = (uint8_t)(p[j] + (q[j] - p[j]) * m.part / 255);
            } else {
                const uint8_t is = t->p[y / n * t->w + x / n];
                if (!is) continue;
                memcpy(c, l->rgb[is], 3);
            }
            for (int j = 0; j < 3; j++) {
                const int lighter = c[j] + ((255 - c[j]) * lit_up >> 8), was = to[x * 3 + j];
                to[x * 3 + j] = (uint8_t)(was + (lighter - was) * seen / 255);
            }
        }
    }
}

static void compose_large(int k, int of, int wide, int n, int light)
{
    Large l = { .n = n, .row = wide * n };
    for (int i = 0; i < 768; i++) l.rgb[i / 3][i % 3] = eight(eng_m.dac[i]);
    int dx_, dy_, left = 0, times = 1, first;
    const int moves = stage_moved(k, &dx_, &dy_), art_there = has_art(now->where);
    int sx = part_of(dx_ * n, k, of), sy = part_of(dy_ * n, k, of);
    const uint8_t *pal[2];
    const uint8_t *const own = art_there || load_art(now->where) ?
        pictures_stage(V16(V16(0x2646 + now->where) + 4), art_there ? STAGE_WIDE : W, &times, pal, &first) : NULL;
    const int level = own ? faded(pal, first) : 256;
    if (art_there) {
        left = now->x * n + sx - (wide - W) / 2 * n;
        if (left > (STAGE_WIDE - wide) * n) left = (STAGE_WIDE - wide) * n;
        if (left < 0) left = 0;
        large_stage(&l, left, sy, own, times, level);
        lay_large(now->text, now->text_set, n, wide, l.rgb);
    } else {
        large_behind(&l, sx / n, sy / n, dx_, dy_, own, times, level);
        sx = sx / n * n; sy = sy / n * n;
    }
    for (int i = 0; i < now->n; i++) {
        const Thing *t = &now->thing[i];
        if (!t->w || (t->gone && wide == W)) continue;
        int mx = 0, my = 0;
        if (moves) { thing_moved(t, dx_, dy_, &mx, &my); mx = part_of(mx * n, k, of); my = part_of(my * n, k, of); }
        const int lit_up = t->player >= 0 && hit_shown >> t->player & 1 ? light : 0;
        large_thing(&l, t, t->x * n + mx + (art_there ? now->x * n - left : -sx), t->y * n + sy + my, lit_up);
    }
    lay_large(over, over_set, n, wide, l.rgb);
}

const uint8_t *smooth_large(int glide, int *wide, int n, uint32_t *key)
{
    static int had_wide, had_n;
    const int64_t at = (int64_t)(eng_m.frame_no - shown_at);
    if (kept_wide || !is_shown()) { large_there = 0; return NULL; }
    if (part == NOTHING && now->whole) {
        if (!has_art(now->where)) *wide = W;
        const int k = glide && active && at >= 0 && at < GAME_FRAME ? left_to_go(at) : 0;
        int light = 0;
        flash_picture(&light);
        const uint32_t h = key_of((uint32_t)k, (uint32_t)*wide, (uint32_t)n, (uint32_t)light);
        if (h != large_key || !large_there) compose_large(k, GAME_FRAME * PARTS, *wide, n, light);
        large_key = h;
        large_there = 1;
        had_wide = *wide; had_n = n;
    } else if (!large_there || had_n != n || (had_wide != *wide && had_wide != W)) { large_there = 0; return NULL; }        /* or it is still the last one */
    *wide = had_wide;
    *key = large_key;
    return large;
}

const uint8_t *smooth_fine(int glide, int *wide, int n, int round, uint32_t *key, const uint8_t **flash, int *light)
{
    static int had_wide, had_n;
    const int64_t at = (int64_t)(eng_m.frame_no - shown_at);
    if (kept_wide || !is_shown()) { fine_key = 0; return NULL; }
    if (part == NOTHING && now->whole) {
        if (!has_art(now->where)) *wide = W;
        const int k = active && at >= 0 && at < GAME_FRAME ? left_to_go(at) : 0;
        const uint32_t h = key_of((uint32_t)k, (uint32_t)*wide, (uint32_t)(n * 2 + round), (uint32_t)glide);
        if (h != fine_key) compose((Canvas){ fine_out, fine_lit, n, round }, k, GAME_FRAME * PARTS, *wide, glide > 1);
        fine_key = h;
        had_wide = *wide; had_n = n;
    } else if (!fine_key || had_n != n || (had_wide != *wide && had_wide != W)) { fine_key = 0; return NULL; }       /* or it is still the last one */
    *wide = had_wide;
    *flash = flash_picture(light) ? fine_lit : NULL;
    *key = fine_key;
    return fine_out;
}

/* what a wide screen shows now, to put it back with a rewind. NULL: nothing wide */
uint8_t *smooth_keep(int most)
{
    int wide = most;
    const uint8_t *p = most > W ? smooth_picture(0, &wide) : NULL;
    if (!p || wide == W) return NULL;
    uint8_t *k = malloc(sizeof(int) + wide * H);
    if (!k) return NULL;
    memcpy(k, &wide, sizeof wide);
    memcpy(k + sizeof wide, p, wide * H);
    return k;
}

void smooth_put_back(const uint8_t *k)
{
    active = now->whole = out_wide = hit_shown = 0;
    part = NOTHING;
    large_there = 0;
    fine_key = 0;
    smooth_stage_again(1);
    if (!k) { kept_wide = 0; return; }
    memcpy(&kept_wide, k, sizeof kept_wide);
    memcpy(kept, k + sizeof kept_wide, kept_wide * H);
    memcpy(flat, eng_m.mem + 0xA0000, sizeof flat);
}

int smooth_is_narrow(void) { return stage >= FIGHTS; }

void smooth_parts(void)
{
    moment_part(frames, sizeof frames, &version);
    moment_part(over, sizeof over, &version); moment_part(over_set, sizeof over_set, &version);
    moment_part(base, sizeof base, &version); moment_part(flat, sizeof flat, &version);
    moment_part(out, sizeof out, &out_version);
    moment_part(&now, sizeof now, NULL); moment_part(&last, sizeof last, NULL);
    moment_part(&part, sizeof part, NULL); moment_part(&shown_at, sizeof shown_at, NULL);
    moment_part(&hit_now, sizeof hit_now, NULL); moment_part(&hit_shown, sizeof hit_shown, NULL);
    moment_part(&active, sizeof active, NULL); moment_part(&out_wide, sizeof out_wide, NULL);
    moment_part(&kept_wide, sizeof kept_wide, NULL); moment_part(&game_typing, sizeof game_typing, NULL);
}
