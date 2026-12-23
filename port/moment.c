/* moment.c - all of the game at a display frame (moment.h) */
#include "moment.h"
#include "stack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/clock.h"
#include "../engine/lift.h"
#include "../engine/machine.h"
#include "../game/x86.h"
#include "../game/boss.h"
#include "../game/lib_own.h"
#include "../game/six.h"
#include "../game/stop.h"

#define PARTS 32

typedef struct { int refs; uint32_t version; uint8_t b[]; } Copy;
typedef struct {
    EngMachine *pc;
    uint8_t *stack; size_t used, room;
    Copy *copy[PARTS];
} Moment;

static struct { void *p; size_t n; uint32_t *version; } part[PARTS];
static int parts;
static Moment moment[MOMENTS];
static int last = -1;

void moment_part(void *p, size_t n, uint32_t *version)
{
    if (parts == PARTS) { fprintf(stderr, "too many parts\n"); exit(1); }
    part[parts].p = p; part[parts].n = n; part[parts++].version = version;
}

/* what the game's C and the engine have outside the PC. The rest of it does not change while two play */
static void own_parts(void)
{
    static int done;
    if (done) return;
    done = 1;
    moment_part(&eng_clock_irqs, sizeof eng_clock_irqs, NULL);
    moment_part(&lift_jumped, sizeof lift_jumped, NULL);
    moment_part(&boss, sizeof boss, NULL);
    moment_part(boss_results, sizeof boss_results, NULL);
    moment_part(&boss_faces_made, sizeof boss_faces_made, NULL);
    moment_part(&six, sizeof six, NULL);
    moment_part(&all_still, sizeof all_still, NULL);
    moment_part(&dec_in, sizeof dec_in, NULL);
}

static void *get(void *was, size_t n)
{
    void *p = realloc(was, n);
    if (!p) { fprintf(stderr, "out of memory\n"); exit(1); }
    return p;
}

static void let_go(Copy *c) { if (c && !--c->refs) free(c); }

void moment_keep(uint32_t frame)
{
    own_parts();
    Moment *const m = &moment[frame % MOMENTS];
    const Moment *const before = last >= 0 ? &moment[last] : NULL;
    if (!m->pc) m->pc = eng_snap_new();
    eng_snap_take(m->pc);
    m->used = stack_used();
    if (m->used > m->room) m->stack = get(m->stack, m->room = m->used * 2);
    stack_keep(m->stack);
    for (int i = 0; i < parts; i++) {
        Copy *c = before ? before->copy[i] : NULL;
        if (c && part[i].version && c->version == *part[i].version) c->refs++;
        else {
            c = get(NULL, sizeof *c + part[i].n);
            c->refs = 1;
            c->version = part[i].version ? *part[i].version : 0;
            memcpy(c->b, part[i].p, part[i].n);
        }
        let_go(m->copy[i]);
        m->copy[i] = c;
    }
    last = (int)(frame % MOMENTS);
}

void moment_back(uint32_t frame)
{
    const Moment *const m = &moment[frame % MOMENTS];
    eng_snap_put(m->pc);
    stack_put(m->stack, m->used);
    for (int i = 0; i < parts; i++) {
        const Copy *c = m->copy[i];
        if (!part[i].version || c->version != *part[i].version) memcpy(part[i].p, c->b, part[i].n);
    }
    for (int i = 0; i < parts; i++) if (part[i].version) *part[i].version = m->copy[i]->version;
    last = (int)(frame % MOMENTS);
}

uint64_t moment_hash(uint32_t frame)
{
    const EngMachine *const pc = moment[frame % MOMENTS].pc;
    uint64_t h = 14695981039346656037ull, v;
    for (size_t i = 0; i < sizeof pc->mem; i += 8) { memcpy(&v, pc->mem + i, 8); h = (h ^ v) * 1099511628211ull; h ^= h >> 32; }
    return h ^ pc->icount;
}

void moment_forget(void)
{
    for (int k = 0; k < MOMENTS; k++) {
        Moment *const m = &moment[k];
        if (m->pc) eng_ext_drop(m->pc->ext);
        free(m->pc);
        free(m->stack);
        for (int i = 0; i < parts; i++) let_go(m->copy[i]);
        memset(m, 0, sizeof *m);
    }
    last = -1;
}
