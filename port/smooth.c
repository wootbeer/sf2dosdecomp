/* smooth.c - smooth motion (smooth.h). In a fight, the game draws the stage, the objects on it and what lies
 * over them, 10 times a second. This keeps the three apart, for the last two frames. Until the next, the
 * stage and the objects glide from where they were to where they are; the fighters' poses are the
 * game's own. As all of a stage is in the game's memory, this can also show more of it to the left and the right.
 * Nothing here is seen by the game. */
#include "smooth.h"
#include "audio.h"
#include "moment.h"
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
static uint32_t version, out_version;       /* they change when all this does: moment.h */
long smooth_shown, smooth_wrong;

static int place_of(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static int word(uint16_t off) { return place_of(&V8(off)); }

static void compose(int k, int of, int wide);

/* ---- all of the stage ---- */
enum { STRIPS = 10, STRIP_WIDE = 64, TOP_HIGH = 176, STAGE_HIGH = 232, STAGE_WIDE = STRIPS * STRIP_WIDE, FIGHTS = 24 /* and then the bonus stages */ };
static uint8_t art[STAGE_HIGH][STAGE_WIDE];
static int art_of = -1;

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

static int has_art(int which)
{
    if (which == art_of) return 1;
    if (which >= FIGHTS) return 0;      /* the bonus stages are 320 wide */
    const uint16_t info = V16(0x2646 + which);
    art_of = -1;
    if (V16(info + 2) != STAGE_WIDE - W) return 0;
    for (int i = 0; i < STRIPS; i++)
        if (!strip(V16(info + 4 + i * 2), i * STRIP_WIDE, 0, TOP_HIGH) ||
            !strip(V16(info + 4 + (STRIPS + i) * 2), i * STRIP_WIDE, TOP_HIGH, STAGE_HIGH - TOP_HIGH)) return 0;
    art_of = which;
    return 1;
}

/* the game lets go of the stage when a fight is left */
static int is_loaded(int which)
{
    const uint16_t res = V16(V16(0x2646 + which) + 4);
    return which >= FIGHTS || ((int16_t)res < 0 && M8(res_table, (uint16_t)~res * 11 + 10) & 4);
}

void smooth_art_again(void) { art_of = -1; }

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
        compose(0, 1, W);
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
static void lay(const uint8_t *p, const uint8_t *set, int wide)
{
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (set[y * W + x]) {
        const int at = y * wide + (wide - W) / 2 + x;
        out[at] = p[y * W + x];
        lit[at] = 0;
    }
}

/* the picture k/of of the way back from this frame to the one before. Wider than the game's, it needs has_art */
static void compose(int k, int of, int wide)
{
    out_version++;
    memset(lit, 0, sizeof lit);
    int dx_ = last->x - now->x, dy_ = last->y - now->y;         /* the scroll's change */
    const int moves = k && last->whole && last->where == now->where && near_to(dx_) && near_to(dy_);
    if (!moves) dx_ = dy_ = 0;
    const int sx = part_of(dx_, k, of), sy = part_of(dy_, k, of), camera = now->x + sx;
    int left = camera - (wide - W) / 2;         /* the first column of the stage that is seen: it ends at its ends */
    if (left > STAGE_WIDE - wide) left = STAGE_WIDE - wide;
    if (left < 0) left = 0;
    if (has_art(now->where)) {
        for (int y = 0; y < H; y++) {
            int v = y - now->y - sy;
            v = v < 0 ? 0 : v >= STAGE_HIGH ? STAGE_HIGH - 1 : v;
            memcpy(out + y * wide, art[v] + left, wide);
        }
        lay(now->text, now->text_set, wide);
    } else for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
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
        if (!t->w || (t->gone && wide == W)) continue;
        int mx = 0, my = 0;
        if (moves) for (int j = 0; j < last->n; j++) {
            const Thing *o = &last->thing[j];
            if (o->obj != t->obj || o->run != t->run || (o->gone && !t->gone)) continue;
            /* how it moved over the stage. The stage's own movement is added as it was drawn, or the two would shake */
            const int ox = o->ax_ - t->ax_ + dx_, oy = o->ay_ - t->ay_ - dy_;
            if (near_to(ox) && near_to(oy)) { mx = part_of(ox, k, of); my = part_of(oy, k, of); }
            break;
        }
        const uint8_t light = t->player >= 0 && hit_shown >> t->player & 1;
        const int x0 = t->x - sx + mx + (wide == W ? 0 : camera - left), y0 = t->y + sy + my;
        for (int y = 0; y < t->h; y++) {
            if (y0 + y < 0 || y0 + y >= H) continue;
            for (int x = 0; x < t->w; x++) {
                const uint8_t c = t->p[y * t->w + x];
                if (!c || x0 + x < 0 || x0 + x >= wide) continue;
                out[(y0 + y) * wide + x0 + x] = c;
                lit[(y0 + y) * wide + x0 + x] = light;
            }
        }
    }
    if (wide == W && !k) memcpy(base, out, sizeof base);
    lay(over, over_set, wide);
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

const uint8_t *smooth_picture(int glide, int *wide)
{
    const int most = *wide;
    const int64_t at = (int64_t)(eng_m.frame_no - shown_at);
    *wide = W;
    if (most > W && is_shown()) {
        if (kept_wide) { *wide = kept_wide; return kept; }
        if (part == NOTHING && now->whole && has_art(now->where)) {
            compose(glide && active && at >= 0 && at < GAME_FRAME ? GAME_FRAME - (int)at : 0, GAME_FRAME, most);
            out_wide = most;
        }
        if (out_wide == most) { *wide = most; return out; }     /* or it is still the last one */
    }
    if (!glide && !(flash_on && hit_shown)) return NULL;
    if (!active || part != NOTHING || eng_m.vmode != 0x13) return NULL;
    if (at < 0 || at >= GAME_FRAME) return NULL;
    compose(glide ? GAME_FRAME - (int)at : 0, GAME_FRAME, W);
    out_wide = 0;
    return out;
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
