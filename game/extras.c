/* extras.c - what else is drawn over the stage: texts, shadows, the health bars. Each has a record that points at two
 * routines, one that draws it and one that puts back what was there. And the sizes of sprites */
#include "memory.h"
#include "lib_own.h"

#define EXTRA_COUNT 16
#define extra_at(i) V16(0x259E + (i) * 2)       /* the record, 0: none */
enum { TO_DRAW = 0, TO_RESTORE = 2 };

// @lift 4084 near junk ax cx di es flags
void extras_clear(void) { for (int i = 0; i < EXTRA_COUNT; i++) extra_at(i) = 0; }

uint16_t extras_add(uint16_t routines)
{
    for (int i = 0; i < EXTRA_COUNT; i++)
        if (!extra_at(i)) {
            extra_at(i) = routines;
            return 0x259E + i * 2;
        }
    return 0;
}

static void run(int i, int which)
{
    if (extra_at(i) && V16(extra_at(i) + which)) run_extra(V16(extra_at(i) + which));
}

void extras_draw(void) { for (int i = 0; i < EXTRA_COUNT; i++) run(i, TO_DRAW); }
void extras_restore(void) { for (int i = EXTRA_COUNT - 1; i >= 0; i--) run(i, TO_RESTORE); }

#define SPRITE_MOST 0x5600              /* pixels */

int sprite_size(uint16_t res, uint16_t *w, uint16_t *h)
{
    const uint16_t seg = res_open(res);
    *w = M8(seg, 0);
    *h = M8(seg, 1);
    res_close(res);
    return *w * *h >= SPRITE_MOST;
}
