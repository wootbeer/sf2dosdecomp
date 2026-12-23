/* stack.c - the game on a stack of its own (stack.h). Nothing in C can change the stack, so that is in swap.S */
#include "stack.h"
#include <stdint.h>
#include <string.h>

#define STACK_SIZE 0x100000                   /* a few KB are in use */

#if defined(__x86_64__) || defined(__aarch64__)
const int stack_there = 1;
/* put the registers a function must keep on this stack, say in *from where, and go on with the one at `to` */
extern void stack_swap(void **from, void *to);
#else
const int stack_there = 0;
static void stack_swap(void **from, void *to) { (void)from; (void)to; }
#endif

static _Alignas(4096) uint8_t stack[STACK_SIZE];
static void *game_at, *other_at;        /* where each rests */

#if defined(_WIN32) && defined(__x86_64__)
/* Windows notes in the thread where its stack is */
enum { BASE = 8, LIMIT = 16, ALL = 0x1478 };
static uint64_t others[3];
static uint64_t noted(uint64_t at) { uint64_t v; __asm__ volatile("movq %%gs:(%1), %0" : "=r"(v) : "r"(at)); return v; }
static void note(uint64_t at, uint64_t v) { __asm__ volatile("movq %0, %%gs:(%1)" : : "r"(v), "r"(at) : "memory"); }
static void enter(void)
{
    others[0] = noted(BASE); others[1] = noted(LIMIT); others[2] = noted(ALL);
    note(BASE, (uintptr_t)(stack + STACK_SIZE)); note(LIMIT, (uintptr_t)stack); note(ALL, (uintptr_t)stack);
}
static void leave(void) { note(BASE, others[0]); note(LIMIT, others[1]); note(ALL, others[2]); }
#else
static void enter(void) {}
static void leave(void) {}
#endif

void stack_begin(void (*fn)(void))
{
    /* as if fn had been about to begin when it rested: the registers are 0, and it returns to fn */
    uint64_t *p = (uint64_t *)(void *)(stack + STACK_SIZE - 64);
#ifdef __aarch64__
    p -= 20;                            /* x19 to x30, d8 to d15 */
    memset(p, 0, 20 * 8);
    p[11] = (uintptr_t)fn;
#elif defined(__x86_64__)
#ifdef _WIN32
    enum { KEPT = 8 + 1 + 20 };         /* 8 registers, the kinds of rounding, xmm6 to xmm15 */
#else
    enum { KEPT = 6 + 1 };
#endif
    *--p = 0;                           /* where fn would return to */
    *--p = (uintptr_t)fn;
    p -= KEPT;
    memset(p, 0, KEPT * 8);
    __asm__ volatile("stmxcsr %0\n\tfnstcw %1" : "=m"(((uint32_t *)p)[KEPT == 7 ? 0 : 40]), "=m"(((uint32_t *)p)[KEPT == 7 ? 1 : 41]));
#else
    (void)fn;
#endif
    game_at = p;
}

void stack_go(void) { enter(); stack_swap(&other_at, game_at); leave(); }
void stack_rest(void) { stack_swap(&game_at, other_at); }

size_t stack_used(void) { return (size_t)(stack + STACK_SIZE - (uint8_t *)game_at); }
void stack_keep(void *to) { memcpy(to, game_at, stack_used()); }
void stack_put(const void *from, size_t used) { game_at = stack + STACK_SIZE - used; memcpy(game_at, from, used); }
