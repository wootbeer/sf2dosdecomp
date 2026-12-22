/* ani.c - what an animation frame does to its fighter. si: the object, di: the player, bx: the other */
#include "x86.h"

#define obj8(o) V8(si + (o))
#define obj16(o) V16(si + (o))
#define player_flags V16(di + 0xA)

// @lift 1317 near
/* turn to face the other player */
void face_other(void)
{
    int16_t x = V16(di), other_x = V16(bx);
    obj8(OBJ_FACING) &= ~4;
    flags_cmp(x, other_x);
    if (x == other_x) {                 /* on the same spot: the opposite way to the other */
        obj8(OBJ_FACING) |= ~V8(V16(bx + 4) + OBJ_FACING) & 4;
        flags_logic(obj8(OBJ_FACING));
    } else if (x < other_x) {
        obj8(OBJ_FACING) |= 4;
        flags_logic(4);
    }
}

// @lift 1306 near
/* the same, unless the player is in state 2 */
void face_other_unless_2(void)
{
    if ((player_flags & 3) == 2) flags_logic(0);
    else face_other();
}

// @lift 12B0 near
/* Does moving by cx, dx take the player through the floor? Carry: yes, and obj+2Ch is the floor. The
 * car's roof is a floor too */
void floor_reached(void)
{
    int16_t x = cx + V16(di), y = dx + V16(di + 2), floor = 200;
    uint8_t move = obj8(OBJ_MOVE);
    if (stage == 0x18 && !(move >= 0x34 && move <= 0x37)) {
        if ((int16_t)obj16(0x28) < 0) { set_cf(0); set_zf(0); return; }
        if (x >= 123 && x < 251) floor = 152;
    }
    if (y <= floor) { set_cf(0); set_zf(y == floor); return; }
    obj16(0x2C) = floor;
    set_cf(1); set_zf(0);
}

/* the speed up and down, 65536ths in dx:ax */
static void set_rise(void)
{
    obj16(0x28) = dx;
    obj16(0x26) = ax;
    uint32_t v = ((uint32_t)dx << 16 | ax) << 2;
    set_cf(v >> 31);
    v <<= 1;
    dx = v >> 16; ax = (uint16_t)v;
    set_zf(ax == 0);
    obj16(0x30) = dx;
}

// @lift 10CA near
/* pushed back along the ground, by how far depends on the other's fighter and move */
void push_back(void)
{
    uint16_t other = V16(bx + 4);
    obj8(0x38) |= 0x80;
    al = V8(other + OBJ_MOVE);
    cx = al == 0x2D ? V16(0x296 + V8(other + OBJ_FIGHTER)) : 18;
    if (!(obj8(OBJ_FACING) & 4)) cx = -cx;
    obj16(0x24) = cx;
    obj8(0x34) = 0;
    ax = dx = 0;
    set_rise();
    player_flags &= ~0x100;
    flags_logic(player_flags);
}

// @lift 1114 near
/* the player bx is knocked off his feet by di */
void knock_down(void)
{
    uint16_t s = si;
    si = V16(bx + 4);
    V16(bx + 0xC) &= ~0x80;
    V16(di + 0xC) &= ~0x20;
    obj8(0x39) = 0xF8;
    obj8(0x3A) = 0;
    obj8(0x38) = (obj8(0x38) & ~0x10) | 0x80;
    obj8(OBJ_MOVE) = 0x3A;
    cx = obj8(OBJ_FACING) & 4 ? -12 : 12;
    obj16(0x24) = cx;
    obj8(0x32) = 0x1C;
    obj8(0x34) = 0xFC;
    dx = 0xFFF0; ax = 0;
    set_rise();
    si = s;
}

/* the resource with a fighter's animations */
#define ANIMATIONS(fighter) V16(0x27E + (fighter))

// @lift 0BFD near
/* al: the 4th byte of the animation the object is in */
void ani_byte_3(void)
{
    uint16_t s = si, e = es;
    ax = si;
    si = ANIMATIONS(obj8(OBJ_FIGHTER));
    call_asm(RES_OPEN);
    al = M8(es, V16(s + 0x20) + 3);
    call_asm(RES_CLOSE);
    si = s; es = e;
}

// @lift 0B7F near
/* The object's animation frame: al its sprite, cx, dx its movement. Its flags go to the object and
 * the player */
void ani_frame(void)
{
    uint16_t s = si, e = es, ani = obj16(0x20);
    si = ANIMATIONS(obj8(OBJ_FIGHTER));
    ax = s;
    call_asm(RES_OPEN);
    uint16_t frame = M16(es, ani) + V8(s + 0x32);
    uint8_t kind = M8(es, ani + 2), flags = M8(es, frame + 3);
    player_flags = (player_flags & ~0x20) | (kind & 0x20);
    V8(s + 0x38) = (V8(s + 0x38) & ~8) | (kind & 0x80 ? 8 : 0);
    cx = (int8_t)M8(es, frame + 1);
    dx = (int8_t)M8(es, frame + 2);
    ah = flags & 4;
    al = M8(es, frame);
    V8(s + OBJ_FLAGS) = (V8(s + OBJ_FLAGS) & ~8) | (flags & 8);
    V8(s + OBJ_FLAGS) = (V8(s + OBJ_FLAGS) & ~4) | (V8(s + OBJ_FACING) ^ ah);
    call_asm(RES_CLOSE);
    si = s; es = e;
}
