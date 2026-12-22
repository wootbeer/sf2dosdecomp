/* hit.c - boxes that touch */
#include "x86.h"
#include "fight.h"

/* a box to test against: 10 bytes */
#define BOX_USED(b) V8(b)               /* FFh */
#define BOX_X1(b) V16S((b) + 2)
#define BOX_Y1(b) V16S((b) + 4)
#define BOX_X0(b) V16S((b) + 6)
#define BOX_Y0(b) V16S((b) + 8)
typedef int16_t __attribute__((may_alias, aligned(1))) s16a;
#define V16S(o) (*(s16a *)&V16(o))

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

/* ---- the boxes of a player ---- */

// @lift 2712 near junk ax di es flags
/* the 4 boxes at di are those of the player bp, as he is now */
void hit_player_boxes(void)
{
    Cpu keep = cpu;
    if (p_flags(bp) & P_ABSENT) {
        for (int i = 0; i < 4; i++) BOX_USED(di + i * 10) = 0;
        return;
    }
    const uint16_t o = p_obj(bp), pose = V8(o + OBJ_POSE) * 42, left = V8(o + OBJ_FACING) & 4;
    si = fighter_poses(V8(o + OBJ_FIGHTER));
    res_open();
    uint16_t sizes = M8(es, pose + 0x28) << 8 | M8(es, pose + 0x29);
    for (int i = 0; i < 4; i++) {
        uint16_t size = sizes >> (12 - i * 4) & 0xF;    /* one of 16 sizes for each */
        V16(0x1602 + i * 6) = V8(0x1618 + size * 2);
        V16(0x1604 + i * 6) = V8(0x1619 + size * 2);
        V8(0x1600 + i * 6) = size;
    }
    for (int i = 0; i < 4; i++, di += 10) {
        uint16_t at = pose + 0x10 + i * 6;
        BOX_USED(di) = 0;
        if (M16(es, at) == 0xFFF8 || M16(es, at + 4) == 0xFFF8 || M16(es, at + 2) == 0xFFF8) continue;
        BOX_USED(di) = 0xFF;
        BOX_X1(di) = M16(es, at + left) + V16(o) - 4;
        BOX_X0(di) = BOX_X1(di) + V16(0x1602 + i * 6) + 4;
        BOX_Y1(di) = M16(es, at + 2) + V16(o + 2) - 4;
        BOX_Y0(di) = BOX_Y1(di) + V16(0x1604 + i * 6) + 4;
        V8(di + 1) = V8(0x1600 + i * 6);
    }
    res_close();
    cpu = keep;
}

/* the box b, as hit_boxes takes it */
static void use_box(uint16_t b)
{
    ax = BOX_X1(b); bx = BOX_Y1(b);
    cx = BOX_X0(b) - ax; dx = BOX_Y0(b) - bx;
}

// @lift 2855 near junk zf
/* does the circle around cx, dx, ax wide, touch the middle of one of the boxes at di? As hit_boxes */
void hit_circle(void)
{
    int16_t most = ax * ax;
    for (int i = 0; i < 4; i++, di += 10) {
        if (!(si >> i & 1) || BOX_USED(di) != 0xFF) continue;
        int16_t y = dx - ((uint16_t)(BOX_Y1(di) + BOX_Y0(di)) >> 1);
        int16_t x = cx - ((uint16_t)(BOX_X1(di) + BOX_X0(di)) >> 1);
        int16_t apart = (uint32_t)x * x + (uint32_t)y * y;
        if (apart < 0) apart = -apart;
        if (apart <= most) { set_cf(1); return; }
    }
    set_cf(0);
}

// @lift 28AE near junk zf
/* no carry: the point cx, dx is inside the shape at si, a count and that many corners */
void hit_shape(void)
{
    const int n = V16(si);
    const uint16_t first = si + 2;
    uint16_t from = first + (n - 1) * 4;
    int outside = 0;
    for (int i = 0; i < n && !outside; i++) {
        uint16_t to = first + i * 4;
        int16_t x = V16(from) - cx, y = V16(from + 2) - dx, w = V16(to) - V16(from), h = V16(to + 2) - V16(from + 2);
        outside = (int32_t)((uint32_t)(x * h) + (uint32_t)(y * (int16_t)-w)) < 0;
        from = to;
    }
    set_cf(outside);
}

/* ---- the mark of a hit ---- */

// @lift 26B1 near junk flags
/* a star in the middle of the box di (_hitInitAStar) */
void hit_star(void)
{
    uint16_t c = cx, d = dx, s = si, box = di;
    cx = ((uint16_t)(BOX_X1(box) + BOX_X0(box)) >> 1) - 8;
    dx = ((uint16_t)(BOX_Y1(box) + BOX_Y0(box)) >> 1) - 8;
    di = 0x26F9;
    obj_add();
    if (get_cf()) fatal(0x26D3);
    V16(si) = cx; V16(si + 2) = dx;
    obj8(OBJ_DEPTH) = 0;
    obj8(0x20) = 6;
    obj16(OBJ_COLOURS) = 0;
    obj16(OBJ_FLAGS) |= OBJ_SHOWN | OBJ_SMALL;
    cx = c; dx = d; si = s; di = box;
}

// @lift 26F9 near junk flags
void hit_star_run(void)
{
    if (!--obj8(0x20)) { obj_free(); return; }
    bx = V16(0x1554 + obj8(0x20) * 2);
    V16(si + 4) = bx;
}

/* ---- the car ---- */
#define car_parts V8(0x375D)            /* a bit for each part that can be hit, the top bit first */
#define car_state V8(0x375E)
#define car_x V16(0x3620)
#define car_y V16(0x3622)
#define CAR_SHAPE 0x3624

// @lift 6566 near junk flags
void car_reset(void)
{
    V8(0x3760) = al;
    V16(0x364E) = 0x366C;
}

// @lift 6570 near junk zf
/* does the box at ax, bx (cx wide, dx high) hit the car? Carry: yes */
void hit_car(void)
{
    set_cf(0);
    if (stage != CARS || car_state == 0xF) return;
    Cpu keep = cpu;
    V16(0x3650) = ax; V16(0x3652) = bx; V16(0x3654) = cx; V16(0x3656) = dx;
    int hit = 0;
    for (int part = 0; part < 8 && !hit; part++) {
        if (!(car_parts & 0x80 >> part)) continue;
        uint16_t shape = V16(0x356C + part * 2);
        V16(CAR_SHAPE) = V16(shape);
        for (int i = 0; i < V16(shape); i++) {
            V16(CAR_SHAPE + 2 + i * 4) = V16(shape + 2 + i * 4) + car_x;
            V16(CAR_SHAPE + 4 + i * 4) = V16(shape + 4 + i * 4) + car_y;
        }
        si = CAR_SHAPE;
        for (int corner = 0; corner < 4 && !hit; corner++) {
            cx = V16(0x3650) + (corner == 1 || corner == 2 ? V16(0x3654) : 0);
            dx = V16(0x3652) + (corner >= 2 ? V16(0x3656) : 0);
            hit_shape();
            hit = !get_cf();
        }
        if (!hit) continue;
        V32(0x3658) += 100;
        play_sound(0x13);
        V16(0x364E) = V16(0x365C + part * 2);
        V8(0x375F) = 0xFE;
        uint16_t strength = 0x363E + part * 2;  /* at first, and left */
        if (!--V8(strength + 1)) {              /* it breaks */
            V8(strength + 1) = V8(strength);
            car_state = V8(0x3696 + (uint8_t)(part + car_state * 8));
            car_parts = V8(0x3716 + car_state);
        }
    }
    cpu = keep;
    set_cf(hit);
}

/* ---- who hits whom ---- */
/* one side of it, at bp: a player, his boxes and his object, then the other's */
#define me V16(bp)
#define my_boxes V16(bp + 2)
#define my_obj V16(bp + 4)
#define other V16(bp + 8)
#define other_boxes V16(bp + 0xA)
#define other_obj V16(bp + 0xC)
/* a player's boxes: his body in three parts, the second to hit with, and the last what can be hit
   when that is not so */
#define BOX_ATTACK 10
#define BOX_3 20
#define BOX_4 30

#define LIST 0x245A                     /* of the objects that are drawn */
#define list_count V16(0x1B58)

/* the object at o is used up: its own routine for that runs from now */
static void obj_hit(uint16_t o, uint8_t flags)
{
    V16(o + OBJ_RUN) = V16(o + OBJ_HIT);
    V8(o + 0x2B) = 0;
    V8(o + 0x28) |= flags;
}

/* carry: the object o touches one of my boxes, of those `which` says. di: that one */
static void obj_touches(uint16_t o, uint16_t which)
{
    di = my_boxes;
    si = V16(o + 4);
    sprite_size_cx();
    si = which;
    bx = o;
    obj_position();
    if (V8(o + 0x28) & 2) {             /* it is round */
        uint16_t wide = cx;
        cx = ((int16_t)cx >> 1) + ax;
        dx = ((int16_t)dx >> 1) + bx;
        ax = (int16_t)wide >> 1;
        hit_circle();
    } else hit_boxes();
}

// @lift 232B near junk ax bx cx dx es zf
/* the car: carry if he hit it. Once for each action, but special moves can hit again */
void hit_player_car(void)
{
    const uint16_t d = di, s = si, o = my_obj;
    set_cf(0);
    al = V8(o + OBJ_MOVE);
    if (!IS_SPECIAL(al) && V8(o + OBJ_ACTION) == V8(o + OBJ_HIT_ACTION)) return;
    V8(o + OBJ_HIT_ACTION) = 0xFF;
    di = my_boxes + BOX_ATTACK;
    if (BOX_USED(di) == 0xFF) {
        use_box(di);
        hit_car();
        if (get_cf()) {
            hit_star();
            V8(o + OBJ_HIT_ACTION) = V8(o + OBJ_ACTION);
            set_cf(1);
        }
    }
    di = d; si = s;
}

// @lift 237D near junk ax bx cx dx si di es zf
/* carry: he hit an object that can break */
void hit_player_things(void)
{
    set_cf(0);
    for (int i = 0; i < list_count; i++) {
        const uint16_t o = V16(LIST + i * 2);
        if (!(V16(o + OBJ_FLAGS) & OBJ_CAN_BREAK) || (V8(o + 0x28) & 4)) continue;
        obj_touches(o, 2);
        if (!get_cf()) continue;
        hit_star();
        obj_hit(o, 0x14);
        set_cf(1);
        return;
    }
    set_cf(0);
}

/* Some fighters' special moves decide otherwise. bx: the attacker's object, si and di the players.
 * Carry set: it does not hit */
static void special_hit_rule(uint16_t fighter) { call_asm(M16(lift_code_seg, 0x22B3 + fighter)); }

// @lift 22CB near junk zf
void rule_none(void) { set_cf(0); }

// @lift 22CF near junk ax zf
/* for a shot (carry), it always does */
void rule_a(void)
{
    int shot = get_cf();
    set_cf(0);
    if (shot) return;
    al = V8(bx + OBJ_MOVE);
    if (al == 0x35) { ax = p_flags(si) & P_STATE; set_cf(al != CROUCHES); }
}

// @lift 22E4 near junk ax zf
void rule_8(void)
{
    set_cf(0);
    al = V8(bx + OBJ_MOVE);
    if (al == 0x34) { ax = p_flags(si) & P_STATE; set_cf(al != CROUCHES); }
}

// @lift 22F7 near junk ax zf
/* the one who attacks is hurt */
void rule_e(void)
{
    al = V8(bx + OBJ_MOVE);
    if (al == 0x34) { uint16_t t = si; si = di; di = t; }
    set_cf(0);
}

// @lift 2302 near junk ax zf
/* not in its first frames */
void rule_12(void)
{
    set_cf(0);
    al = V8(bx + OBJ_MOVE);
    if (al == 0x34) { al = V8(bx + OBJ_FRAME); set_cf(al < 0x3C); }
}

// @lift 2312 near junk ax zf
/* only against another special move */
void rule_16(void)
{
    set_cf(0);
    al = V8(bx + OBJ_MOVE);
    if (al == 0x34) { al = V8(p_obj(si) + OBJ_MOVE); set_cf(!IS_SPECIAL(al)); }
}

// @lift 23EA near junk ax bx cx dx si di es zf
/* carry: a shot, or something else that can hurt him, hit him */
void hit_player_shots(void)
{
    set_cf(0);
    for (int i = 0; i < list_count; i++) {
        const uint16_t o = V16(LIST + i * 2);
        if (!(V16(o + OBJ_FLAGS) & OBJ_CAN_HURT) || (V8(o + 0x28) & 4)) continue;
        obj_touches(o, 5);
        if (!get_cf()) continue;
        if (V16(o + OBJ_FLAGS) & OBJ_IS_SHOT) {
            const uint16_t box = di, mine = my_obj;
            const uint8_t f = V8(mine + OBJ_FIGHTER);
            if ((V8(o + 0x28) & 1) == V8(mine + OBJ_PLAYER)) continue;  /* his own */
            /* Ryu and Ken's spinning kick goes through Guile's */
            if (V8(V16(o + OBJ_OWNER) + OBJ_FIGHTER) == 2 && (f == 0 || f == 6) && V8(mine + OBJ_MOVE) == 0x34) continue;
            si = di = me;
            bx = p_obj(di);
            set_cf(1);
            special_hit_rule(f);
            if (get_cf()) return;
            di = box;
            p_hit_by(me) = V8(o + 0x2C);
            p_flags(me) |= P_SHOT;
        }
        hit_star();
        if (V16(o + OBJ_FLAGS) & OBJ_BURNS) p_flags2(me) |= P2_BURNT;
        p_flags(me) |= P_WAS_HIT;
        obj_hit(o, 4);
        V16(o + OBJ_FLAGS) &= ~OBJ_CAN_HURT;
        set_cf(1);
        return;
    }
    set_cf(0);
}

// @lift 250D near junk ax bx cx dx si di flags
/* do they stand too close, or push each other? */
void hit_players_touch(void)
{
    si = 5;
    use_box(my_boxes); di = other_boxes; hit_boxes();
    if (!get_cf()) { use_box(my_boxes + BOX_3); di = other_boxes; hit_boxes(); }
    if (get_cf()) V8(0x1684) = 0xFF;
    if (BOX_USED(my_boxes + BOX_4) != 0xFF) return;
    use_box(my_boxes + BOX_4); di = other_boxes; si = 8;
    hit_boxes();
    if (!get_cf()) return;
    di = p_flags2(other) & (P2_END_LEFT | P2_END_RIGHT) ? me : other;
    p_push(di) = 24;
    p_flags(di) |= P_PUSHED;
}

/* carry: my box b, if there is one, touches the other's body */
static void attack_with(uint16_t b)
{
    set_cf(0);
    if (BOX_USED(b) != 0xFF) return;
    use_box(b);
    si = 5; di = other_boxes;
    hit_boxes();
}

// @lift 21A0 near junk ax bx cx dx si di es flags
/* one player, bp: what he hits, and what hits him */
void hit_player(void)
{
    if ((V16(my_obj + OBJ_FLAGS) & OBJ_ASLEEP) || (p_flags2(other) & P2_THROWN)) return;
    if (p_flags(me) & P_WAS_HIT) { hit_players_touch(); return; }
    if (p_flags2(me) & P2_THROWN) return;
    if (p_flags(me) & P_ATTACKS) {
        hit_player_car();
        if (get_cf()) return;
        if (!(p_flags(me) & P_HAS_HIT)) {
            if (!(V16(other_obj + OBJ_FLAGS) & OBJ_ASLEEP)) {
                uint16_t b = my_boxes;
                attack_with(b + BOX_ATTACK);
                if (!get_cf() && BOX_USED(b + BOX_ATTACK) == 0xFF && V8(b + BOX_4 + 1) == 0xF) attack_with(b + BOX_4);
                if (get_cf()) {
                    si = me; di = other;
                    bx = p_obj(di);
                    set_cf(0);
                    special_hit_rule(V8(other_obj + OBJ_FIGHTER));
                    if (get_cf()) return;
                    uint16_t hurt = di;
                    di = other_boxes;
                    hit_star();
                    di = hurt;
                    bx = p_obj(si);
                    if (p_flags2(di) & (P2_END_LEFT | P2_END_RIGHT)) {  /* he can't go back, so I do */
                        p_flags(si) |= P_PUSHED | P_HAS_HIT;
                        p_push(si) = 24;
                        ah = 0x10;
                    } else { p_flags(si) |= P_REVERSED | P_HAS_HIT; ah = 8; }   /* ah: the AdLib's driver keeps it too */
                    p_flags(di) |= P_WAS_HIT;
                    p_hit_by(di) = V8(bx + OBJ_MOVE);
                    al = V8(0x1638 + p_hit_by(di));
                    if (al != 0xFF) play_sound(al);
                    return;
                }
            }
            hit_player_things();
            if (get_cf()) return;
        }
    }
    hit_player_shots();
    if (!get_cf()) hit_players_touch();
}

#define SCRATCH_BOX 0x15A6

/* the object o's box, into SCRATCH_BOX */
static void obj_box(uint16_t o)
{
    si = V16(o + 4);
    sprite_size_cx();
    bx = o;
    obj_position();
    di = SCRATCH_BOX;
    BOX_X1(di) = ax; BOX_Y1(di) = bx;
    BOX_X0(di) = cx + ax; BOX_Y0(di) = dx + bx;
    BOX_USED(di) = 0xFF;
}

// @lift 2594 near junk ax bx cx dx si di bp es flags
/* shots, against the car, each other and what can break */
void hit_shots(void)
{
    for (int i = 0; i < list_count; i++) {
        const uint16_t o = V16(LIST + i * 2);
        if (!(V16(o + OBJ_FLAGS) & OBJ_IS_SHOT) || (V8(o + 0x28) & 4)) continue;
        obj_box(o);
        hit_car();
        if (get_cf()) { hit_star(); obj_hit(o, 0x14); continue; }
        for (int j = 0; j < list_count; j++) {
            const uint16_t p = V16(LIST + j * 2), flags = V16(p + OBJ_FLAGS);
            if (p == o || (V8(p + 0x28) & 4)) continue;
            if (!(flags & OBJ_IS_SHOT) && (!(flags & OBJ_SHOWN) || (flags & OBJ_RELATIVE) || !(flags & OBJ_CAN_BREAK))) continue;
            obj_box(o);
            si = V16(p + 4);
            sprite_size_cx();
            bx = p;
            obj_position();
            si = 1;
            hit_boxes();
            if (!get_cf()) continue;
            hit_star();
            obj_hit(p, 0x14);
            obj_hit(o, 0x14);
            break;
        }
    }
}

#undef me
#undef other

// @lift 2131 near junk es flags
/* all of it, each frame. The players take turns to be first */
void hit_all(void)
{
    enum { SIDE_1 = 0x1576, SIDE_2 = 0x157E, SIDE_1_AGAIN = 0x1586 };
    Cpu keep = cpu;
    V8(0x1684) = 0;
    bp = PLAYER_1; di = 0x15B0; hit_player_boxes();
    bp = PLAYER_2; di = 0x15D8; hit_player_boxes();
    V16(SIDE_1 + 4) = p_obj(PLAYER_1);
    V16(SIDE_2 + 4) = p_obj(PLAYER_2);
    V16(SIDE_1_AGAIN + 4) = p_obj(PLAYER_1);
    int first = V8(0x1685) == 0xFF;
    bp = first ? SIDE_1 : SIDE_2; hit_player();
    bp = first ? SIDE_2 : SIDE_1; hit_player();
    V8(0x1685) = first ? 0 : 0xFF;
    hit_shots();
    cpu = keep;
}

// @lift 212A near junk flags
void hit_load(void)
{
    di = 0x1568;
    res_load_list();
}

/* ---- things that break, and stars ---- */

// @lift 2959 near junk flags
/* the object si moves by cx, dx and looks like bp. With 80h in ax it falls from now */
void piece_place(void)
{
    V16(si) += cx;
    V16(si + 2) += dx;
    V16(si + 4) = bp;
    if (!(ax & 0x80)) return;
    bp = 0x2970;
    obj16(OBJ_RUN) = bp;
    obj8(0x29) = cl;
}

// @lift 2970 near junk bx flags
void piece_falls(void)
{
    ax = (int8_t)obj8(0x29);
    V16(si) += ax;
    bx = V16(0x1694) * 4;
    ax = V16(si + 2) + bx;
    if ((int16_t)ax > 200) obj_free();
    else V16(si + 2) = ax;
}

// @lift 2913 near junk bx cx dx di bp flags
/* The next frame of the object si, from the list at OBJ_OWNER. It can leave a piece (_hitGeneralObj) */
void piece_frame(void)
{
    bx = obj8(0x2B);
    di = obj16(OBJ_OWNER) + bx;
    if (!V16(di)) fatal(0x2922);
    ax = V16(di);
    if ((ax & 0x7F) != 1) {
        uint16_t s = si;
        obj_copy();
        bp = V16(di + 0xC); cx = V16(di + 8); dx = V16(di + 0xA);
        piece_place();
        bx += 6;
        si = s;
    }
    bp = V16(di + 6); cx = V16(di + 2); dx = V16(di + 4);
    piece_place();
    bx += 8;
    obj8(0x2B) = bl;
}

// @lift 2990 near junk flags
/* stars over the head of the dizzy player di */
void dizzy_stars(void)
{
    uint16_t d = di, s = si;
    di = 0x29AB;
    obj_add();
    obj16(OBJ_FLAGS) |= OBJ_SHOWN;
    obj16(OBJ_COLOURS) = 0x1010;
    obj16(0x24) = d;
    di = d; si = s;
}

// @lift 29AB near junk bx cx dx di flags
/* The original's mistake: it looks at al, which is whatever the last object left, and the stars go if
 * it is 1Fh */
void dizzy_stars_run(void)
{
    di = obj16(0x24);
    const uint16_t o = p_obj(di);
    if (V8(o + OBJ_ACTION) == 0xC0) {
        V16(si) = V16(o) - 23;
        V16(si + 2) = back_scroll_y + p_y(di) - V16(0x158E + V8(o + OBJ_FIGHTER));
        V16(si + 4) = V16(0x1560 + (V8(o + OBJ_FRAME) >> 1 & 6));
        if (al != 0x1F) return;
    }
    obj_free();
}
