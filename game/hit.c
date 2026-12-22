/* hit.c - boxes that touch */
#include "x86.h"

/* a box to test against: 10 bytes */
#define BOX_USED(b) V8(b)               /* FFh */
#define BOX_X1(b) V16S((b) + 2)
#define BOX_Y1(b) V16S((b) + 4)
#define BOX_X0(b) V16S((b) + 6)
#define BOX_Y0(b) V16S((b) + 8)
#define V16S(o) ((int16_t)V16(o))

// @lift 281E near
/* Does the box at ax, bx (cx wide, dx high) touch one of the four at di? Bits in si say which to try.
 * Carry: yes, the one at di. */
void hit_boxes(void)
{
    int16_t x0 = ax, y0 = bx, x1 = cx + ax, y1 = dx + bx;
    for (int i = 0; i < 4; i++, di += 10) {
        if (!(si >> i & 1) || BOX_USED(di) != 0xFF) continue;
        if (x0 > BOX_X0(di) || y0 > BOX_Y0(di) || x1 < BOX_X1(di) || y1 < BOX_Y1(di)) continue;
        set_cf(1); set_zf(y1 == BOX_Y1(di));
        return;
    }
    set_cf(0); set_zf(1);
}

// @lift 24EE near
/* ax, bx: where the object bx is. With flag 10h, its place is from another object's */
void obj_position(void)
{
    uint16_t o = bx, on = V16(o + 6);
    ax = V16(o); bx = V16(o + 2);
    if (!(V16(o + OBJ_FLAGS) & 0x10)) { flags_logic(0); return; }
    ax += V16(on) + V16(on + 8);
    bx = flags_add(bx + V16(on + 2), V16(on + 0xA));
}
