/* state.c - saved fights (state.h). The game's side is game/resume.h.
 * A file: the head, the PC without the memory outside its first megabyte, then the pages of that which are in
 * use, each after its number. */
#include "state.h"
#include "rewind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/clock.h"
#include "../engine/dos.h"
#include "../engine/machine.h"
#include "../game/x86.h"
#include "../game/boss.h"
#include "../game/resume.h"

#define ALL_KEYS (2 * KEYS_SIZE)        /* both players' keys, which stay as they are now */
#define SCORES 0x41FE                   /* and the high scores */
#define SCORES_SIZE 0x5E

typedef struct {
    char magic[8];
    uint32_t machine, pages;            /* the size of EngMachine, and how many pages */
    uint64_t hash;                      /* of all that follows this */
    char text[24];
    char file[ENG_HANDLES][16];         /* the game's files that are open */
    uint16_t results[2][4 * 4];
    uint8_t boss_on, spare[7];
} Head;
#define MAGIC "SF2FGT1"

static char dir[1024];
static int wanted = -1;
static uint64_t fight_at;               /* when a frame of a fight last began */
void (*state_saved)(int good);

static void path_of(int n, char *p, size_t most) { snprintf(p, most, "%sfight%d.sav", dir, n + 1); }

static uint64_t hash(uint64_t h, const void *p, size_t n)
{
    for (const uint8_t *b = p; n--; b++) h = (h ^ *b) * 1099511628211ull;
    return h;
}
static uint64_t hash_head(const Head *h) { return hash(14695981039346656037ull, h->text, sizeof *h - offsetof(Head, text)); }

static void describe(char *text, size_t most)
{
    static const char *const names[] = { "KEN", "GUILE", "E.HONDA", "RYU", "ZANGIEF", "CHUN LI", "DHALSIM", "BLANKA", "BALROG", "VEGA", "SAGAT", "M.BISON" };
    const uint8_t a = s_fighter(SIDE_1) >> 1, b = s_fighter(SIDE_2) >> 1;
    snprintf(text, most, "%s V %s", a < 12 ? names[a] : "", b < 12 ? names[b] : "");
}

static int write_state(int n)
{
    char path[1100], part[1110];
    Head h = { .magic = MAGIC, .machine = sizeof(EngMachine), .boss_on = boss.on };
    EngMachine *m = malloc(sizeof *m);
    if (!m) return 0;
    eng_m.cpu = cpu;
    memcpy(m, &eng_m, sizeof *m);
    memset(m->ext, 0, sizeof m->ext);
    memcpy(h.results, boss_results, sizeof h.results);
    describe(h.text, sizeof h.text);
    int good = 1;
    for (int i = 0; i < ENG_HANDLES; i++) {
        if (m->handle[i].kind == 1) snprintf(h.file[i], sizeof h.file[i], "%s", eng_dos_file_name(m->handle[i].file));
        if (m->handle[i].kind == 2) good = 0;   /* it is writing one: it never does in a fight */
    }
    h.hash = hash(hash_head(&h), m, sizeof *m);
    for (uint32_t i = 0; i < EXT_FILES; i++) if (eng_m.ext[i]) {
        h.pages++;
        h.hash = hash(hash(h.hash, &i, sizeof i), eng_m.ext[i]->b, sizeof eng_m.ext[i]->b);
    }
    path_of(n, path, sizeof path);
    snprintf(part, sizeof part, "%s.new", path);        /* the old one stays until the new one is whole */
    FILE *f = good ? fopen(part, "wb") : NULL;
    if (f) {
        good = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(m, sizeof *m, 1, f) == 1;
        for (uint32_t i = 0; good && i < EXT_FILES; i++) if (eng_m.ext[i])
            good = fwrite(&i, sizeof i, 1, f) == 1 && fwrite(eng_m.ext[i]->b, sizeof eng_m.ext[i]->b, 1, f) == 1;
        if (fclose(f)) good = 0;
#ifdef _WIN32
        if (good) remove(path);                 /* rename does not replace there */
#endif
        if (!good || rename(part, path)) { remove(part); good = 0; }
    } else good = 0;
    free(m);
    return good;
}

static void frame(void)
{
    fight_at = eng_m.frame_no;
    rewind_frame();
    if (wanted < 0) return;
    const int n = wanted;
    wanted = -1;
    const int good = write_state(n);
    if (state_saved) state_saved(good);
}

void state_begin(const char *d)
{
    snprintf(dir, sizeof dir, "%s", d);
    fight_at = 0;
    resume.frame = frame;
}

int state_can_save(void) { return fight_at && eng_m.frame_no - fight_at < 30; }
void state_save(int n) { if (state_can_save()) wanted = n; }

static FILE *open_state(int n, Head *h)
{
    char path[1100];
    if (!resume.frame) return NULL;
    path_of(n, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fread(h, sizeof *h, 1, f) == 1 && !memcmp(h->magic, MAGIC, sizeof h->magic) && h->machine == sizeof(EngMachine) &&
        h->pages <= EXT_FILES && !h->text[sizeof h->text - 1]) return f;
    fclose(f);
    return NULL;
}

int state_text(int n, char *text, size_t most)
{
    Head h;
    FILE *f = open_state(n, &h);
    if (!f) return 0;
    fclose(f);
    snprintf(text, most, "%s", h.text);
    return 1;
}

int state_load(int n)
{
    Head h;
    FILE *f = open_state(n, &h);
    if (!f) return 0;
    EngMachine *m = eng_snap_new();
    int good = fread(m, sizeof *m, 1, f) == 1;
    memset(m->ext, 0, sizeof m->ext);
    uint64_t sum = hash(hash_head(&h), m, sizeof *m);
    for (uint32_t k = 0, i; good && k < h.pages; k++) {
        ExtPage *p = calloc(1, sizeof *p);
        good = p && fread(&i, sizeof i, 1, f) == 1 && fread(p->b, sizeof p->b, 1, f) == 1 && i < EXT_FILES && !m->ext[i];
        if (!good) { free(p); break; }
        p->refs = 1;
        m->ext[i] = p;
        sum = hash(hash(sum, &i, sizeof i), p->b, sizeof p->b);
    }
    fclose(f);
    good = good && sum == h.hash;
    for (int i = 0; good && i < ENG_HANDLES; i++) if (m->handle[i].kind == 1) {
        h.file[i][sizeof h.file[i] - 1] = 0;
        if ((m->handle[i].file = eng_dos_file_find(h.file[i])) < 0) good = 0;
    }
    if (good) {
        /* what the player has written, and set, since */
        uint8_t keys[ALL_KEYS], scores[SCORES_SIZE];
        for (int i = 0; i < ALL_KEYS; i++) keys[i] = V8(KEYS_1 + i);
        for (int i = 0; i < SCORES_SIZE; i++) scores[i] = V8(SCORES + i);
        memcpy(m->wfile, eng_m.wfile, sizeof m->wfile);
        for (int i = EXT_FILES; i < EXT_PAGES; i++) if ((m->ext[i] = eng_m.ext[i])) m->ext[i]->refs++;
        m->kq_n = 0;
        eng_snap_put(m);
        for (int i = 0; i < ALL_KEYS; i++) V8(KEYS_1 + i) = keys[i];
        for (int i = 0; i < SCORES_SIZE; i++) V8(SCORES + i) = scores[i];
        boss.on = h.boss_on;
        memcpy(boss_results, h.results, sizeof h.results);
        wanted = -1;
        rewind_forget();
    }
    eng_ext_drop(m->ext);
    free(m);
    return good;
}

void state_go_on(int same_song)
{
    resume.now = 1;
    resume.same_song = (uint8_t)same_song;
    game_run();
}
