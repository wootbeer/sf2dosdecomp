/* rewind.c - going back in a fight (rewind.h). At each frame of a fight the whole virtual PC is kept. From one frame to
 * the next most of its memory is the same, so that is kept in pages, and frames share those that are alike. The game's
 * side is as with saved fights: game/resume.h */
#include "rewind.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/machine.h"
#include "../game/x86.h"
#include "../game/boss.h"

#define PAGE 4096
#define PAGES (sizeof eng_m.mem / PAGE)
#define BYTES_MOST (96u << 20)          /* for the pages that differ: about 200 KB a frame, and more with VESA */
#define JUST_NOW 700                    /* frames of the PC: 10 seconds */
#define REST offsetof(EngMachine, exited)       /* what comes after the memory */

typedef struct { int refs; uint8_t b[PAGE]; } Page;
typedef struct {
    Page *mem[PAGES];
    ExtPage *ext[EXT_PAGES];
    uint32_t bytes;                     /* of the pages that are not those of the frame before */
    uint16_t results[2][4 * 4];         /* what the game with the bosses has outside the PC */
    uint8_t boss_on;
    uint8_t *picture;
    uint8_t rest[sizeof(EngMachine) - REST];
} Kept;

int rewind_on, rewind_skip;
uint8_t *(*rewind_picture)(void);
void (*rewind_show)(const uint8_t *);
static Kept *kept[REWIND_MOST];         /* a ring */
static int first, count;
static uint32_t bytes;                  /* of all but the first */
static uint64_t last_at;                /* when a frame of a fight last began */

static Kept *at(int i) { return kept[(first + i) % REWIND_MOST]; }

static void *get(size_t n)
{
    void *p = malloc(n);
    if (!p) { fprintf(stderr, "out of memory\n"); exit(1); }
    return p;
}

static void let_go(Kept *k)
{
    for (size_t i = 0; i < PAGES; i++) if (!--k->mem[i]->refs) free(k->mem[i]);
    eng_ext_drop(k->ext);
    free(k->picture);
    free(k);
}

static void drop_first(void)
{
    let_go(at(0));
    first = (first + 1) % REWIND_MOST;
    if (--count) bytes -= at(0)->bytes;
}

static void drop_last(void)
{
    Kept *k = at(--count);
    if (count) bytes -= k->bytes;
    let_go(k);
}

void rewind_forget(void) { while (count) drop_first(); bytes = 0; }

static void keep(void)
{
    if (count == REWIND_MOST) drop_first();
    const Kept *before = count ? at(count - 1) : NULL;
    Kept *k = get(sizeof *k);
    k->bytes = 0;
    for (size_t i = 0; i < PAGES; i++) {
        const uint8_t *now = eng_m.mem + i * PAGE;
        if (before && !memcmp(before->mem[i]->b, now, PAGE)) { k->mem[i] = before->mem[i]; k->mem[i]->refs++; continue; }
        k->mem[i] = get(sizeof(Page));
        k->mem[i]->refs = 1;
        memcpy(k->mem[i]->b, now, PAGE);
        k->bytes += PAGE;
    }
    eng_ext_hold(eng_m.ext);            /* these are only copied when they are next written */
    memcpy(k->ext, eng_m.ext, sizeof k->ext);
    if (before) for (int i = 0; i < EXT_PAGES; i++) if (k->ext[i] != before->ext[i]) k->bytes += sizeof(ExtPage);
    eng_m.cpu = cpu;
    memcpy(k->rest, (const uint8_t *)&eng_m + REST, sizeof k->rest);
    memcpy(k->results, boss_results, sizeof k->results);
    k->boss_on = boss.on;
    k->picture = rewind_picture ? rewind_picture() : NULL;
    kept[(first + count) % REWIND_MOST] = k;
    if (count++) bytes += k->bytes;
    while (bytes > BYTES_MOST) drop_first();
}

/* the game has written no file since: the high scores, at the end */
static int same_files(void)
{
    const Kept *k = at(count - 1);
    return !memcmp(k->ext + EXT_FILES, eng_m.ext + EXT_FILES, sizeof k->ext - EXT_FILES * sizeof *k->ext) &&
        !memcmp(k->rest + offsetof(EngMachine, wfile) - REST, eng_m.wfile, sizeof eng_m.wfile);
}

int rewind_can(void) { return rewind_on && count && eng_m.frame_no - last_at < JUST_NOW && same_files(); }

void rewind_frame(void)
{
    if (!rewind_on || (count && !rewind_can())) rewind_forget();
    if (!rewind_on) return;
    if (count && last_at == eng_m.frame_no) drop_last();        /* it went back to this one, and goes on */
    last_at = eng_m.frame_no;
    if (rewind_skip) rewind_skip--;
    else if (is_paused != 0xFF) keep();
}

int rewind_to(int back)
{
    while (back-- && count > 1) drop_last();
    const Kept *k = at(count - 1);
    for (size_t i = 0; i < PAGES; i++) memcpy(eng_m.mem + i * PAGE, k->mem[i]->b, PAGE);
    eng_ext_hold(k->ext);
    eng_ext_drop(eng_m.ext);
    memcpy(eng_m.ext, k->ext, sizeof k->ext);
    memcpy((uint8_t *)&eng_m + REST, k->rest, sizeof k->rest);
    cpu = eng_m.cpu;
    memcpy(boss_results, k->results, sizeof k->results);
    boss.on = k->boss_on;
    if (rewind_show) rewind_show(k->picture);
    last_at = eng_m.frame_no;
    return count > 1;
}
