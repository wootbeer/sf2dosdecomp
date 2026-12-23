/* pictures.c - the player's own pictures (pictures.h). They are named as tools/sf2res.py names the game's, and have their sizes:
 * a sprite (sprRYUTT001.png), a stage (stageJAP1.png), or a palette (palRYUTT001.png), a pixel for each colour.
 * The sizes do not change, nor how the game plays. A picture can use any colours: a sprite gets the nearest of its palette, and
 * a stage a palette of its own, as far as there is room */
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
static struct { uint8_t *b; uint32_t size; } own[ENTRIES_MOST];
static uint8_t *data[4]; static size_t data_size[4];
static char folders[3][1024];
static int used;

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

static int take_sprite(const Png *png, int i)
{
    const char *const n = entry[i].name;
    char names[4][16];
    int size, colours = 0;
    uint8_t *const p = unpack(i, &size), *pal = NULL;
    const int fits = p && size > 2 && p[0] == png->w && p[1] == png->h;
    free(p);
    if (!fits) return 0;
    snprintf(names[0], 16, "pal%.4sT001", n + 3);       /* as in tools/sf2res.py */
    snprintf(names[1], 16, "pal%s", n + 3);
    snprintf(names[2], 16, "pal%.7s0", n + 3);
    snprintf(names[3], 16, "palGENERAL");
    for (int k = 0; k < 4 && !pal; k++) pal = palette(names[k], &colours);
    uint8_t *const to = malloc((size_t)png->w * png->h);
    if (!pal || colours < 48 || !to) { free(pal); free(to); return 0; }
    for (int k = 0; k < png->w * png->h; k++) {
        const uint8_t *const c = png->rgba + k * 4, v[3] = { six(c[0]), six(c[1]), six(c[2]) };
        const int at = png->index ? png->index[k] : 0;
        to[k] = (uint8_t)(c[3] < 128 ? 0 : at && at < 16 && same(pal + at * 3, v) ? at : nearest(pal, 1, 16, v));
    }
    free(pal);
    use(i, to, (uint32_t)(png->w * png->h));
    return 1;
}

/* Its strips are 64 wide: the top 176 high, the floor 56. The palette is the last of the 256 colours. New colours take
 * the places of those that only the old picture had */
#define HIGH 232
#define TOP 176
static int take_stage(const Png *png, const char *stage)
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
    static uint8_t found[HIGH][16 * 64];
    EACH {
        COLOUR;
        const int was = PIXEL(x, y), index = png->index ? png->index[y * png->w + x] : 0;
        int i = was >= first && same(all + was * 3, v) ? was : index >= first && same(all + index * 3, v) ? index : nearest(all, first, 256, v);
        if (!same(all + i * 3, v)) i = 0;
        found[y][x] = (uint8_t)i;
        has[i] = 1;
    }
    int next = first;
    EACH {
        if (found[y][x]) { PIXEL(x, y) = found[y][x]; continue; }
        COLOUR;
        int i = nearest(all, first, 256, v);
        if (!same(all + i * 3, v)) {
            while (next < 256 && (has[next] || !had[next])) next++;
            if (next < 256) { memcpy(all + next * 3, v, 3); i = next++; has[i] = 1; } else left_out++;
        }
        PIXEL(x, y) = (uint8_t)i;
    }
    if (left_out) SDL_Log("stage%s.png has too many colours: %d pixels have the nearest", stage, left_out);
    for (int i = 0; i < strips; i++) for (int k = 0; k < 2; k++) {
        if (good) use(at[k][i], strip[k][i], 64 * (k ? HIGH - TOP : TOP)); else free(strip[k][i]);
    }
    memcpy(pal, all + first * 3, (size_t)colours);
    if (good) use(pal_at, pal, (uint32_t)colours); else free(pal);
    return good;
}

/* ---- the folders ---- */
static const uint8_t *instead(uint16_t res, uint32_t *size)
{
    const uint16_t i = (uint16_t)~res;
    if (i >= entries || !own[i].b || entry[i].name[0] == 's') return NULL;
    *size = own[i].size;
    return own[i].b;
}
static const uint8_t *instead_sprite(uint16_t res) { const uint16_t i = (uint16_t)~res; return i < entries ? own[i].b : NULL; }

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
        size_t size;
        Png png;
        snprintf(path, sizeof path, "%s%s", dir, e->d_name);
        uint8_t *const b = SDL_LoadFile(path, &size);
        if (!b || !png_read(b, size, &png)) SDL_Log("%s cannot be read", e->d_name);
        else {
            if (is_stage ? take_stage(&png, name + 5) : is_palette ? take_palette(&png, i) : take_sprite(&png, i)) used++;
            else SDL_Log("%s has not the size of the game's", e->d_name);
            free(png.rgba);
            free(png.index);
        }
        SDL_free(b);
    }
    if (d) closedir(d);
}

int pictures_on(int on, const char *game)
{
    static int was;
    if (on == was) return used;
    was = on;
    game_own = NULL;
    game_own_sprite = NULL;
    for (int i = 0; i < ENTRIES_MOST; i++) { free(own[i].b); own[i].b = NULL; }
    used = 0;
    if (on && read_index(game)) {
        /* the palettes first: the others are made for them. The first folder comes last, so that it counts */
        for (int palettes = 1; palettes >= 0; palettes--) for (int i = 2; i >= 0; i--) take_folder(folders[i], palettes);
        if (used) { game_own = instead; game_own_sprite = instead_sprite; }
    }
    if (!used) { free(entry); entry = NULL; entries = 0; }
    for (int i = 0; i < 4; i++) { SDL_free(data[i]); data[i] = NULL; }
    return used;
}
