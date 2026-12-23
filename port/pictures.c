/* pictures.c - the player's own pictures (pictures.h). They are named as tools/sf2res.py names the game's, and have their sizes:
 * a sprite (sprRYUTT001.png), a stage (stageJAP1.png), or a palette (palRYUTT001.png), a pixel for each colour.
 * Nothing changes in how the game plays. A picture can use any colours: a sprite gets the nearest of its palette, and
 * a stage a palette of its own, as far as there is room.
 * Sprites and stages can also be 2, 3 or 4 times as wide and high. The game then gets them made smaller, and smooth.c shows them as
 * they are. All of them would fill the memory, so each is read when it is first needed, and the oldest are let go */
#include "pictures.h"
#include "png.h"
#include "../game/watch.h"
#include <SDL.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRIES_MOST 4096
typedef struct { char name[12]; int file, how; uint32_t at; int size; } Entry;
static Entry *entry; static int entries;
typedef struct {
    char *path; int times;              /* where it is, and its size. A sprite */
    int stage;                          /* or: it belongs to this stage, from 1 */
    uint8_t *b; uint32_t size;          /* what the game gets */
    Mixed *large; uint32_t large_size;
    uint32_t used;                      /* when: `turn` */
} Own;
static Own own[ENTRIES_MOST];
#define STAGES_MOST 16
typedef struct { char name[8], *path; int times, w, first, colours; uint8_t *large, pal[2][768]; } Stage;
static Stage stages[STAGES_MOST]; static int stages_n;
static uint32_t turn;
static size_t held;                     /* bytes, of all that is large in the sprites */
#ifdef __ANDROID__
#define HELD_MOST ((size_t)96 << 20)
#else
#define HELD_MOST ((size_t)256 << 20)
#endif
static uint8_t *data[4]; static size_t data_size[4];
static char folders[3][1024];
static int used, largest, in_game;

void pictures_folder(const char *path)
{
    for (int i = 0; i < 3; i++) if (!folders[i][0]) { snprintf(folders[i], sizeof folders[i], "%s", path); return; }
}

/* ---- the game's ---- */
/* a file, whatever the case of its name */
static uint8_t *load(const char *dir, const char *name, size_t *size)
{
    char path[1400];
    uint8_t *b = NULL;
    DIR *d = opendir(dir);
    for (struct dirent *e; d && !b && (e = readdir(d));) if (!SDL_strcasecmp(e->d_name, name)) {
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        b = SDL_LoadFile(path, size);
    }
    if (d) closedir(d);
    return b;
}

static int read_index(const char *game)
{
    size_t size;
    uint8_t *const b = load(game, "INDEX.SF2", &size);
    if (!b || size < 0x80) { SDL_free(b); return 0; }
    entries = (int)((size - 0x80) / 17);
    if (entries > ENTRIES_MOST) entries = ENTRIES_MOST;
    entry = calloc((size_t)entries + 1, sizeof *entry);
    for (int i = 0; entry && i < entries; i++) {
        const uint8_t *const p = b + 0x80 + i * 17;
        Entry *const e = &entry[i];
        *e = (Entry){ .file = p[0] >> 4, .how = p[0] & 15, .at = (uint32_t)(p[1] | p[2] << 8 | p[3] << 16), .size = p[4] | p[5] << 8 };
        memcpy(e->name, p + 6, 11);
        for (int k = 10; k >= 0 && e->name[k] == ' '; k--) e->name[k] = 0;
    }
    for (int i = 0; i < 4; i++) {
        char name[17] = "";
        memcpy(name, b + i * 16, 16);
        data[i] = load(game, name, &data_size[i]);
    }
    SDL_free(b);
    return entry != NULL;
}

static int find(const char *name)
{
    for (int i = 0; i < entries; i++) if (!SDL_strcasecmp(entry[i].name, name)) return i;
    return -1;
}

typedef struct { const uint8_t *p; uint32_t at, bits; int bad; } Codes;
static int code(Codes *c, int n)
{
    int v = 0;
    if (c->at + n > c->bits) { c->bad = 1; return 0; }
    for (int i = 0; i < n; i++, c->at++) v |= (c->p[c->at >> 3] >> (c->at & 7) & 1) << i;
    return v;
}

/* a resource, unpacked: see docs/FORMATS.md */
static uint8_t *unpack(int i, int *size)
{
    const Entry *const e = &entry[i];
    if (i < 0 || e->file > 3 || !data[e->file] || e->at + (size_t)e->size > data_size[e->file] || e->size < 2) return NULL;
    const uint8_t *const p = data[e->file] + e->at;
    const int want = e->how ? p[0] | p[1] << 8 : e->size;
    uint8_t *const out = malloc((size_t)want + 1);
    if (!out) return NULL;
    *size = want;
    if (!e->how) { memcpy(out, p, (size_t)want); return out; }
    static struct { int at, n; } table[4096];
    Codes c = { p + 2, 0, (uint32_t)(e->size - 2) * 8, 0 };
    int n = 0;
    for (int width = 9, next = 0, last = 0, length = 0; !c.bad;) {
        const int v = code(&c, width);
        if (c.bad) break;
        if (v == 0x100) {
            const int k = code(&c, 2);
            if (k == 0 && width < 12) { width++; continue; }
            if (k == 1) { width = 9; next = 0; length = 0; continue; }
            break;
        }
        if (length && next < 4096) { if (!next) next = 0x101; table[next].at = last; table[next++].n = length + 1; }
        const int from = v < 0x100 ? 0 : table[v].at, count = v < 0x100 ? 1 : table[v].n;
        if ((v > 0x100 && v >= next) || n + count > want) break;
        last = n; length = count;
        for (int k = 0; k < count; k++, n++) out[n] = v < 0x100 ? (uint8_t)v : out[from + k];
    }
    if (n == want) return out;
    free(out);
    return NULL;
}

/* ---- colours, 0 to 63 as on a VGA ---- */
static uint8_t six(int v) { return (uint8_t)((v * 63 + 127) / 255); }
static int same(const uint8_t *a, const uint8_t *b) { return !memcmp(a, b, 3); }

static int nearest(const uint8_t *pal, int from, int to, const uint8_t *c)
{
    int best = from, least = 1 << 30;
    for (int i = from; i < to; i++) {
        const int r = pal[i * 3] - c[0], g = pal[i * 3 + 1] - c[1], b = pal[i * 3 + 2] - c[2], d = r * r * 3 + g * g * 6 + b * b;
        if (d < least) { least = d; best = i; }
    }
    return best;
}

static void use(int i, uint8_t *b, uint32_t size)
{
    free(own[i].b);
    own[i].b = b;
    own[i].size = size;
}

/* a palette, the player's own if there is one. The game has only 0 to 63 in them, or an own one would not fit */
static uint8_t *palette(const char *name, int *size)
{
    const int i = find(name);
    if (i < 0) return NULL;
    uint8_t *const p = unpack(i, size);
    if (p && own[i].b) memcpy(p, own[i].b, own[i].size);
    return p;
}

static int take_palette(const Png *png, int i)
{
    int size;
    uint8_t *const p = unpack(i, &size);
    if (!p || size != png->w * png->h * 3) { free(p); return 0; }
    for (int k = 0; k < size; k++) p[k] = six(png->rgba[k / 3 * 4 + k % 3]);
    use(i, p, (uint32_t)size);
    return 1;
}

/* ---- a picture that is larger ---- */
/* as small as the game's: each pixel is the middle of those it is made of */
static int make_small(const Png *png, int times, Png *small)
{
    *small = (Png){ png->w / times, png->h / times, NULL, NULL };
    uint8_t *to = small->rgba = malloc((size_t)small->w * small->h * 4);
    if (!to) return 0;
    for (int y = 0; y < small->h; y++) for (int x = 0; x < small->w; x++, to += 4) {
        int sum[3] = { 0, 0, 0 }, seen = 0;
        for (int v = 0; v < times; v++) for (int u = 0; u < times; u++) {
            const uint8_t *const c = png->rgba + ((y * times + v) * png->w + x * times + u) * 4;
            for (int i = 0; i < 3; i++) sum[i] += c[i] * c[3];
            seen += c[3];
        }
        for (int i = 0; i < 3; i++) to[i] = (uint8_t)(seen ? (sum[i] + seen / 2) / seen : 0);
        to[3] = (uint8_t)(seen / (times * times));
    }
    return 1;
}

/* The two colours of 1 to 15 that make c best, and how much of the second. Two that are alike are better than two that are
 * far apart: another player's colours at the same places may be far from between those */
static Mixed mix(const uint8_t *pal, const uint8_t *c)
{
    Mixed best = { 1, 1, 0, 255 };
    float least = 1e9f;
    for (int i = 1; i < 16; i++) for (int j = i; j < 16; j++) {
        float along = 0, length = 0, off = 0;
        for (int k = 0; k < 3; k++) {
            const float a = pal[i * 3 + k], d = pal[j * 3 + k] - a;
            along += (c[k] - a) * d; length += d * d;
        }
        const float t = length ? along < 0 ? 0 : along > length ? 1 : along / length : 0;
        for (int k = 0; k < 3; k++) {
            const float a = pal[i * 3 + k], e = a + (pal[j * 3 + k] - a) * t - c[k];
            off += e * e;
        }
        off += length * t * (1 - t) / 12;
        if (off < least) { least = off; best = (Mixed){ (uint8_t)i, (uint8_t)j, (uint8_t)(t * 255 + 0.5f), 255 }; }
    }
    return best;
}

/* the last palettes, and what has been found with them: by 5 bits of each colour. colour 0: not yet */
#define FOUND 8
static struct { uint8_t pal[48]; Mixed *mixed; uint32_t used; } found[FOUND];
static Mixed *found_for(const uint8_t *pal)
{
    int oldest = 0;
    for (int i = 0; i < FOUND; i++) {
        if (found[i].mixed && !memcmp(found[i].pal, pal, 48)) { found[i].used = turn; return found[i].mixed; }
        if (found[i].used < found[oldest].used) oldest = i;
    }
    if (!found[oldest].mixed && !(found[oldest].mixed = malloc(32768 * sizeof(Mixed)))) return NULL;
    memset(found[oldest].mixed, 0, 32768 * sizeof(Mixed));
    memcpy(found[oldest].pal, pal, 48);
    found[oldest].used = turn;
    return found[oldest].mixed;
}

static Mixed *make_mixed(const Png *png, const uint8_t *pal)
{
    Mixed *const to = malloc((size_t)png->w * png->h * sizeof *to), *const all = found_for(pal);
    if (!to || !all) { free(to); return NULL; }
    for (int k = 0; k < png->w * png->h; k++) {
        const uint8_t *const c = png->rgba + k * 4, v[3] = { six(c[0]), six(c[1]), six(c[2]) };
        to[k] = (Mixed){ 0, 0, 0, 0 };
        if (!c[3]) continue;
        Mixed *const m = &all[(c[0] >> 3) << 10 | (c[1] >> 3) << 5 | c[2] >> 3];
        int i = 1;
        while (i < 16 && !same(pal + i * 3, v)) i++;
        if (i < 16) to[k] = (Mixed){ (uint8_t)i, (uint8_t)i, 0, 0 };
        else {
            if (!m->colour) *m = mix(pal, v);
            to[k] = *m;
        }
        to[k].seen = c[3];
    }
    return to;
}

static uint8_t *sprite_colours(const char *n)
{
    char names[4][16];
    int colours = 0;
    uint8_t *pal = NULL;
    snprintf(names[0], 16, "pal%.4sT001", n + 3);       /* as in tools/sf2res.py */
    snprintf(names[1], 16, "pal%s", n + 3);
    snprintf(names[2], 16, "pal%.7s0", n + 3);
    snprintf(names[3], 16, "palGENERAL");
    for (int k = 0; k < 4 && !pal; k++) pal = palette(names[k], &colours);
    if (pal && colours < 48) { free(pal); return NULL; }
    return pal;
}

static int take_sprite(const Png *all, int i)
{
    Png small = *all;
    uint8_t *const pal = sprite_colours(entry[i].name), *to = NULL;
    int good = pal && (own[i].times == 1 || make_small(all, own[i].times, &small)) && (to = malloc((size_t)small.w * small.h));
    for (int k = 0; good && k < small.w * small.h; k++) {
        const uint8_t *const c = small.rgba + k * 4, v[3] = { six(c[0]), six(c[1]), six(c[2]) };
        const int at = small.index ? small.index[k] : 0;
        to[k] = (uint8_t)(c[3] < 128 ? 0 : at && at < 16 && same(pal + at * 3, v) ? at : nearest(pal, 1, 16, v));
    }
    if (good && !(own[i].large = make_mixed(all, pal))) good = 0;
    if (good) {
        use(i, to, (uint32_t)(small.w * small.h));
        own[i].large_size = (uint32_t)(all->w * all->h * sizeof(Mixed));
        held += own[i].large_size;
    } else free(to);
    if (small.rgba != all->rgba) free(small.rgba);
    free(pal);
    return good;
}

/* Its strips are 64 wide: the top 176 high, the floor 56. The palette is the last of the 256 colours. New colours take
 * the places of those that only the old picture had */
#define HIGH 232
#define TOP 176
static int take_stage(const Png *png, const char *stage, int quiet)
{
    char name[24];
    uint8_t *strip[2][16] = { { 0 } }, *pal, all[768] = { 0 }, had[256] = { 0 }, has[256] = { 0 };
    int at[2][16], strips = 0, size, good = 1, colours, left_out = 0;
    snprintf(name, sizeof name, "pal%.6sTOP0", stage);
    const int pal_at = find(name);
    if (png->h != HIGH || png->w % 64 || png->w > 16 * 64 || !(pal = palette(name, &colours))) return 0;
    if (colours > 768) colours = 768;
    const int first = 256 - colours / 3;
    memcpy(all + first * 3, pal, (size_t)colours);
    for (; good && strips < png->w / 64; strips++) for (int k = 0; k < 2; k++) {
        snprintf(name, sizeof name, "lin%.6s%s%d", stage, k ? "BOT" : "TOP", strips);
        at[k][strips] = find(name);
        strip[k][strips] = unpack(at[k][strips], &size);
        if (!strip[k][strips] || size != 64 * (k ? HIGH - TOP : TOP)) { good = 0; continue; }
        for (int i = 0; i < size; i++) had[strip[k][strips][i]] = 1;
    }
#define PIXEL(x, y) (strip[(y) >= TOP][(x) / 64][((y) >= TOP ? (y) - TOP : (y)) * 64 + (x) % 64])
#define EACH for (int y = 0; good && y < HIGH; y++) for (int x = 0; x < png->w; x++)
#define COLOUR const uint8_t *const c = png->rgba + (y * png->w + x) * 4, v[3] = { six(c[0]), six(c[1]), six(c[2]) }
    /* first those that are there already: as they were, or by the PNG's own list, or any */
    static uint8_t places[HIGH][16 * 64];
    EACH {
        COLOUR;
        const int was = PIXEL(x, y), index = png->index ? png->index[y * png->w + x] : 0;
        int i = was >= first && same(all + was * 3, v) ? was : index >= first && same(all + index * 3, v) ? index : nearest(all, first, 256, v);
        if (!same(all + i * 3, v)) i = 0;
        places[y][x] = (uint8_t)i;
        has[i] = 1;
    }
    int next = first;
    EACH {
        if (places[y][x]) { PIXEL(x, y) = places[y][x]; continue; }
        COLOUR;
        int i = nearest(all, first, 256, v);
        if (!same(all + i * 3, v)) {
            while (next < 256 && (has[next] || !had[next])) next++;
            if (next < 256) { memcpy(all + next * 3, v, 3); i = next++; has[i] = 1; } else left_out++;
        }
        PIXEL(x, y) = (uint8_t)i;
    }
    if (left_out && !quiet) SDL_Log("stage%s.png has too many colours: %d pixels have the nearest", stage, left_out);
    for (int i = 0; i < strips; i++) for (int k = 0; k < 2; k++) {
        if (good) use(at[k][i], strip[k][i], 64 * (k ? HIGH - TOP : TOP)); else free(strip[k][i]);
    }
    memcpy(pal, all + first * 3, (size_t)colours);
    if (good) use(pal_at, pal, (uint32_t)colours); else free(pal);
    return good;
}

/* ---- the files ---- */
static int read_png(const char *path, int w, int h, Png *png)
{
    size_t size;
    uint8_t *const b = SDL_LoadFile(path, &size);
    int good = b && png_read(b, size, png);
    SDL_free(b);
    if (good && (png->w != w || png->h != h)) { free(png->rgba); free(png->index); good = 0; }
    if (!good) SDL_Log("%s cannot be read", path);
    return good;
}

static int sprite_size(int i, int *w, int *h)
{
    int size;
    uint8_t *const p = unpack(i, &size);
    const int good = p && size > 2 && p[0] && p[1];
    if (good) { *w = p[0]; *h = p[1]; }
    free(p);
    return good;
}

static void let_go(Own *o)
{
    if (o->large) held -= o->large_size;
    free(o->large);
    free(o->b);
    o->large = NULL;
    o->b = NULL;
}

/* a sprite, read if it is not here. A file that turns out to be bad is not tried again */
static Own *sprite(uint16_t res)
{
    const uint16_t i = (uint16_t)~res;
    if (i >= entries || !own[i].path) return NULL;
    Own *const o = &own[i];
    o->used = ++turn;
    if (o->large) return o;
    while (held > HELD_MOST) {
        Own *oldest = NULL;
        for (int k = 0; k < entries; k++) if (own[k].large && (!oldest || own[k].used < oldest->used)) oldest = &own[k];
        let_go(oldest);
    }
    Png png;
    int w, h, good = sprite_size(i, &w, &h) && read_png(o->path, w * o->times, h * o->times, &png);
    if (good) { good = take_sprite(&png, i); free(png.rgba); free(png.index); }
    if (good) return o;
    SDL_free(o->path);
    o->path = NULL;
    return NULL;
}

static Stage *stage_of(uint16_t res)
{
    const uint16_t i = (uint16_t)~res;
    if (i >= entries || !own[i].stage) return NULL;
    Stage *const s = &stages[own[i].stage - 1];
    if (s->large) return s;
    if (!s->path) return NULL;
    char name[16];
    Png png, small;
    snprintf(name, sizeof name, "pal%.6sTOP0", s->name);
    const int pal_at = find(name);
    const int again = own[i].b != NULL; /* only the large one was let go */
    uint8_t *const was = palette(name, &s->colours);
    for (int k = 0; k < stages_n; k++) { free(stages[k].large); stages[k].large = NULL; }
    int good = was && s->colours <= 768 && read_png(s->path, s->times * s->w, s->times * HIGH, &png);
    if (good) {
        small = png;
        if (!again) good = (s->times == 1 || make_small(&png, s->times, &small)) && take_stage(&small, s->name, s->times > 1);
        if (good) good = (s->large = malloc((size_t)png.w * png.h * 3)) != NULL;
        for (int k = 0; good && k < png.w * png.h; k++) memcpy(s->large + k * 3, png.rgba + k * 4, 3);
        if (small.rgba != png.rgba) free(small.rgba);
        free(png.rgba);
        free(png.index);
    }
    if (good && !again) {
        s->first = 256 - s->colours / 3;
        memcpy(s->pal[0], was, (size_t)s->colours);
        memcpy(s->pal[1], own[pal_at].b, (size_t)s->colours);
    }
    free(was);
    if (good) return s;
    SDL_free(s->path);
    s->path = NULL;
    return NULL;
}

/* ---- for the game ---- */
static const uint8_t *instead(uint16_t res, uint32_t *size)
{
    const uint16_t i = (uint16_t)~res;
    if (i >= entries || own[i].path) return NULL;       /* sprites are the other's */
    if (own[i].stage) stage_of(res);
    if (!own[i].b) return NULL;
    *size = own[i].size;
    return own[i].b;
}
static const uint8_t *instead_sprite(uint16_t res) { const Own *const o = sprite(res); return o ? o->b : NULL; }

void pictures_in_game(int yes)
{
    in_game = yes;
    game_own = used && yes ? instead : NULL;
    game_own_sprite = used && yes ? instead_sprite : NULL;
}

/* ---- for smooth.c ---- */
int pictures_times(void) { return used && (largest > 1 || !in_game) ? largest : 0; }

const Mixed *pictures_sprite(uint16_t res, int w, int h, int *times)
{
    const Own *const o = used ? sprite(res) : NULL;
    if (!o || o->size != (uint32_t)(w * h)) return NULL;
    *times = o->times;
    return o->large;
}

const uint8_t *pictures_stage(uint16_t res, int w, int *times, const uint8_t *pal[2], int *first)
{
    const Stage *const s = used ? stage_of(res) : NULL;
    if (!s || s->w != w) return NULL;
    *times = s->times;
    *first = s->first;
    pal[0] = s->pal[0]; pal[1] = s->pal[1];
    return s->large;
}

/* ---- the folders ---- */
/* 1 to PICTURES_MOST: it is that many times w and h. 0: it is not */
static int times_of(const char *path, int w, int h)
{
    uint8_t b[24];
    SDL_RWops *const f = SDL_RWFromFile(path, "rb");
    if (!f) return 0;
    const int good = SDL_RWread(f, b, 1, sizeof b) == sizeof b && !memcmp(b + 12, "IHDR", 4);
    SDL_RWclose(f);
#define BIG(p) ((uint32_t)(p)[0] << 24 | (p)[1] << 16 | (p)[2] << 8 | (p)[3])
    for (int n = 1; good && n <= PICTURES_MOST; n++) if (BIG(b + 16) == (uint32_t)(w * n) && BIG(b + 20) == (uint32_t)(h * n)) return n;
    return 0;
}

static int add_stage(const char *path, const char *name)
{
    char part[24];
    int w = 0, k = 0;
    for (;; w += 64) {
        snprintf(part, sizeof part, "lin%.6sTOP%d", name, w / 64);
        if (w == 16 * 64 || find(part) < 0) break;
    }
    const int times = w ? times_of(path, w, HIGH) : 0;
    if (!times) return 0;
    while (k < stages_n && SDL_strcasecmp(stages[k].name, name)) k++;
    if (k == STAGES_MOST) return 0;
    if (k == stages_n) stages_n++;
    Stage *const s = &stages[k];
    SDL_free(s->path);
    snprintf(s->name, sizeof s->name, "%.6s", name);
    s->path = SDL_strdup(path);
    s->times = times;
    s->w = w;
    for (int i = 0; i <= w / 64 * 2; i++) {
        if (i == w / 64 * 2) snprintf(part, sizeof part, "pal%.6sTOP0", name);
        else snprintf(part, sizeof part, "lin%.6s%s%d", name, i & 1 ? "BOT" : "TOP", i / 2);
        const int at = find(part);
        if (at >= 0) own[at].stage = k + 1;
    }
    return times;
}

static int add_sprite(const char *path, int i)
{
    int w, h;
    const int times = sprite_size(i, &w, &h) ? times_of(path, w, h) : 0;
    if (!times) return 0;
    SDL_free(own[i].path);
    own[i].path = SDL_strdup(path);
    return own[i].times = times;
}

static int add_palette(const char *path, int i)
{
    size_t size;
    Png png;
    uint8_t *const b = SDL_LoadFile(path, &size);
    int good = b && png_read(b, size, &png);
    SDL_free(b);
    if (good) { good = take_palette(&png, i); free(png.rgba); free(png.index); }
    return good;
}

static void take_folder(const char *dir, int palettes)
{
    DIR *d = dir[0] ? opendir(dir) : NULL;
    for (struct dirent *e; d && (e = readdir(d));) {
        char name[32], path[1400];
        const size_t n = strlen(e->d_name);
        if (n < 8 || n > 24 || SDL_strcasecmp(e->d_name + n - 4, ".png")) continue;
        snprintf(name, sizeof name, "%.*s", (int)n - 4, e->d_name);
        const int is_stage = !SDL_strncasecmp(name, "stage", 5), is_palette = !SDL_strncasecmp(name, "pal", 3);
        if (is_palette != palettes) continue;
        const int i = is_stage ? -1 : find(name);
        if (!is_stage && (i < 0 || (!is_palette && entry[i].name[0] != 's'))) { SDL_Log("%s: the game has none of that name", e->d_name); continue; }
        snprintf(path, sizeof path, "%s%s", dir, e->d_name);
        const int times = is_stage ? add_stage(path, name + 5) : is_palette ? add_palette(path, i) : add_sprite(path, i);
        if (times > largest) largest = times;
        if (times) used++; else SDL_Log("%s is no PNG, or has not the size of the game's, or 2, 3 or 4 times that", e->d_name);
    }
    if (d) closedir(d);
}

int pictures_on(int on, const char *game)
{
    static int was;
    if (on == was) return used;
    was = on;
    for (int i = 0; i < ENTRIES_MOST; i++) { let_go(&own[i]); SDL_free(own[i].path); own[i] = (Own){ 0 }; }
    for (int i = 0; i < stages_n; i++) { free(stages[i].large); SDL_free(stages[i].path); stages[i] = (Stage){ .path = NULL }; }
    for (int i = 0; i < FOUND; i++) { free(found[i].mixed); found[i].mixed = NULL; found[i].used = 0; }
    for (int i = 0; i < 4; i++) { SDL_free(data[i]); data[i] = NULL; }
    free(entry);
    entry = NULL;
    entries = used = largest = stages_n = 0;
    /* the palettes first: the others are made for them. The first folder comes last, so that it counts */
    if (on && read_index(game)) for (int palettes = 1; palettes >= 0; palettes--) for (int i = 2; i >= 0; i--) take_folder(folders[i], palettes);
    pictures_in_game(in_game);
    return used;
}
