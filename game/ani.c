/* ani.c - what an animation frame does to its fighter. si: the object, di: the player, bx: the other */
#include "x86.h"
#include "fight.h"

/* by fighter */
#define hold_push(f) V16(0x296 + (f))   /* how far his second hold throws the other back */
#define jump_rise(f) V16(0x2AE + (f))
#define jump_speed(f) V16(0x2C6 + (f))

#define player_flags p_flags(di)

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
    if (stage == CARS && !IS_SPECIAL(move)) {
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
    cx = al == MOVE_HOLD_2 ? hold_push(V8(other + OBJ_FIGHTER)) : 18;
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


// @lift 0BFD near junk flags
/* al: the 4th byte of the animation the object is in */
void ani_byte_3(void)
{
    uint16_t s = si, e = es;
    ax = si;
    si = fighter_animations(obj8(OBJ_FIGHTER));
    regs_res_open();
    al = M8(es, V16(s + 0x20) + 3);
    regs_res_close();
    si = s; es = e;
}

// @lift 0B7F near junk flags
/* The object's animation frame: al its sprite, cx, dx its movement. Its flags go to the object and
 * the player */
void ani_frame(void)
{
    uint16_t s = si, e = es, ani = obj16(0x20);
    si = fighter_animations(obj8(OBJ_FIGHTER));
    ax = s;
    regs_res_open();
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
    regs_res_close();
    si = s; es = e;
}

// @lift 0C32 near junk flags
/* ax: the flags of the animation the object is in */
void ani_get_flags(void)
{
    uint16_t s = si;
    si = fighter_animations(obj8(OBJ_FIGHTER));
    regs_res_open();
    ax = M8(es, V16(s + OBJ_ANI) + 2);
    if (!ax) fatal(0x0C50);             /* Zero flags - have a look at DI */
    regs_res_close();
    si = s;
}

// @lift 0C26 near junk flags
/* ax: FFFFh if it attacks */
void ani_attacks(void)
{
    ani_get_flags();
    ax = ax & 0x20 ? 0xFFFF : 0;
}

// @lift 0AB1 near junk flags
/* The object's next animation frame. cx, dx: how far it moves */
void ani_move(void)
{
    const uint16_t s = si, a = ax, ani = obj16(OBJ_ANI);
    si = fighter_animations(obj8(OBJ_FIGHTER));
    regs_res_open();
    uint16_t first = M16(es, ani), frame = first + V8(s + OBJ_FRAME);
    uint8_t kind = M8(es, ani + 2), pose = M8(es, frame), flags = M8(es, frame + 3);
    cx = (int8_t)M8(es, frame + 1);
    dx = (int8_t)M8(es, frame + 2);
    if (pose == 0xFF) fatal(V8(s + OBJ_FRAME) ? 0x0B01 : 0x0AFB);
    frame += 4;
    if (M8(es, frame) == 0xFF) {
        if (kind & 4) { V8(s + OBJ_ANI_FLAGS) |= ANI_ENDED; frame = first; }
        if (kind & 8) frame = first;    /* it repeats */
        if (kind & 0x10) { V8(s + OBJ_ANI_FLAGS) |= ANI_ENDED; frame -= 4; }    /* it stays on the last */
    }
    V8(s + OBJ_FLAGS) = (V8(s + OBJ_FLAGS) & ~8) | (flags & 8);
    V8(s + OBJ_FLAGS) = (V8(s + OBJ_FLAGS) & ~4) | (V8(s + OBJ_FACING) ^ (flags & 4));
    V8(s + OBJ_FRAME) = frame - first;
    V8(s + OBJ_POSE) = pose;
    regs_res_close();
    si = s; ax = a;
}

/* ---- the parts of a fighter: two sprites and a shadow ---- */

// @lift 09CF near junk cx dx bx si di bp es flags
/* show the part si of the fighter it goes with: the sprite at bp (0 or 8) in his pose */
void part_show(void)
{
    const uint16_t s = si, fighter = obj16(OBJ_ON);
    obj8(OBJ_DEPTH) = V8(fighter + OBJ_DEPTH);
    ah = V8(fighter + OBJ_FIGHTER);
    al = V8(fighter + OBJ_POSE);
    ch = V8(fighter + OBJ_ACTION);
    if (al >= 0xC8) fatal(0x09E7);      /* Illegal frame ID */
    const uint16_t pose = al * 42, p = pose + bp, poses = fighter_poses(ah);
    obj16(OBJ_FLAGS) = (obj16(OBJ_FLAGS) & ~0xC) | (V16(fighter + OBJ_FLAGS) & 0xC);
    si = poses;
    regs_res_open();
    uint16_t y = M16(es, p + 4);
    if (M16(es, p) != SPR_BLANKSPR && M16(es, p + 8) != SPR_BLANKSPR && (V16(s + OBJ_FLAGS) & OBJ_FLIP_Y)) {
        si = M16(es, pose);
        regs_sprite_size_cx();
        y = -dx;
        if (bp) {
            si = M16(es, pose + 8);
            regs_sprite_size_cx();
            y = M16(es, pose + 4) - M16(es, pose + 12) - dx;
        }
        y += 16;
    }
    V16(s + 2) = y;
    V16(s) = M16(es, p + (V16(s + OBJ_FLAGS) & OBJ_FLIP_X ? 6 : 2));
    V16(s + OBJ_FLAGS) &= ~OBJ_SHOWN;
    ax = M16(es, p);
    if (ax != SPR_BLANKSPR && !(V16(fighter + OBJ_FLAGS) & OBJ_ASLEEP)) {
        V16(s + 4) = ax;
        V16(s + OBJ_FLAGS) |= OBJ_SHOWN;
    }
    si = poses;
    regs_res_close();
}

// @lift 09C1 near junk cx dx bx si di bp es flags
void part_1(void) { bp = 0; part_show(); }

// @lift 09C8 near junk cx dx bx si di bp es flags
void part_2(void) { bp = 8; part_show(); }

// @lift 0A8A near junk di flags
/* his shadow */
void part_shadow(void)
{
    di = obj16(OBJ_ON);
    obj16(OBJ_FLAGS) &= ~OBJ_SHOWN;
    if (V16(di + OBJ_FLAGS) & OBJ_ASLEEP) return;
    ax = 200 + back_scroll_y - V16(di + 2) + 8;
    V16(si) = -38;
    V16(si + 2) = ax;
    obj16(OBJ_FLAGS) |= OBJ_SHOWN;
}

/* ---- a fighter's frame ---- */

/* on the car: its roof is from 123 to 251 */
static void car_limits(void)
{
    int16_t x, y = dx + p_y(di);
    al = obj8(OBJ_MOVE);
    if (IS_SPECIAL(al)) {
        if (y <= 152) return;
    } else if (obj16(OBJ_STEPS)) {
        al = 0;
        car_reset();
        return;
    } else if (y != 200) {
        if (y != 152 && y != 153) return;
        al = 3;
        car_reset();
        x = cx + p_x(di);
        if (x >= 123 && x < 251) return;
        dx = 48;                        /* he steps off it */
        al = 0;
        car_reset();
        return;
    }
    if (!cx) return;
    x = cx + p_x(di);
    if ((int16_t)cx >= 0) {
        if (x >= 123 && x < 251) cx = p_x(di) - 123;
    } else if (x > 123 && x <= 251) cx = p_x(di) - 251;
}

// @lift 1172 near junk ax flags
/* Keep the move cx, dx inside the stage, and scroll it. In a corner it is the other who is pushed */
void move_limits(void)
{
    if (stage == CARS) car_limits();
    uint16_t down = dx, camera = camera_moved == 0xFF ? camera_next : camera_x;
    int16_t from = p_x(di) - camera, to = from + cx;
    const int can_push = obj8(OBJ_ACTION) <= 8 || (p_flags2(di) & P2_THROWN);
    uint16_t wanted = cx;
    if (to < 48) {
        if (p_flags(bx) & P_AT_RIGHT) cx = 48 - from;
        else if (!camera) {
            cx = 48 - from;
            if (can_push) p_x(bx) += cx - wanted;
        } else {
            camera += to - 48;
            if ((int16_t)camera < 0) { cx -= camera; camera = 0; }
        }
    } else if (to > 272) {
        if (p_flags(bx) & P_AT_LEFT) cx = 272 - from;
        else {
            camera += to - 272;
            if ((int16_t)camera > (int16_t)camera_max) {
                cx -= camera - camera_max;
                camera = camera_max;
                if (can_push) p_x(bx) += cx - wanted;
            }
        }
    }
    if (camera != camera_x) { camera_next = camera; camera_moved = 0xFF; }
    dx = down;
}

/* the player di hurts the player bx */
static void hurt_other(void)
{
    uint16_t a = ax, b = bx, c = cx, d = dx, e = di, s = si;
    bx = e; di = b;
    si = p_obj(bx);
    damage();
    regs_score_hit();
    ax = a; bx = b; cx = c; dx = d; di = e; si = s;
}

/* cx: away from the way he faces, unless al says which way */
static void turn_move(int by_flags)
{
    if (by_flags && (al & 2) ? al & 1 : obj8(OBJ_FACING) & 4) cx = -cx;
}

/* the action ch begins */
static void new_action(void)
{
    uint16_t a = ax;
    al = obj8(OBJ_MOVE);
    fighter_special(2);
    ax = a;
    uint16_t c = cx;
    obj8(OBJ_ANI_FLAGS) = (obj8(OBJ_ANI_FLAGS) | ANI_NEW) & ~(ANI_FREE | ANI_ENDED);
    obj16(OBJ_ANI) = ax;
    obj8(OBJ_FRAME) = 0;
    player_flags &= ~P_ATTACKS;
    p_flags2(di) = (p_flags2(di) & ~P2_LANDED) | (ch < 0xC ? P2_LANDED : 0);
    ani_get_flags();
    if (ax & 0x20) player_flags |= P_ATTACKS;
    if (ax & 0x80) obj8(OBJ_ANI_FLAGS) |= ANI_FREE;
    al = obj8(OBJ_MOVE);
    if (IS_JUMP(al)) {
        int left = obj8(OBJ_FACING) & 4, back = 0;
        obj8(OBJ_ANI_FLAGS) |= ANI_FLIES;
        cx = 0;
        if (al != MOVE_JUMP) {
            cx = jump_speed(obj8(OBJ_FIGHTER));
            if (al == MOVE_JUMP_LEFT) { cx = -cx; back = left; }
            else back = !left;
        }
        obj16(0x24) = cx;
        obj8(OBJ_FRAME) = back ? 0x1C : 0;      /* a jump back is shown last frame first */
        obj8(OBJ_FLIP) = back ? -4 : 4;
        dx = jump_rise(obj8(OBJ_FIGHTER)); ax = 0;
        set_rise();
    } else if (al >= MOVE_AIR_FIRST && al <= MOVE_AIR_LAST) {
        ah = 4;
        obj8(OBJ_FRAME) = 0;
        obj8(OBJ_FLIP) = 4;
    } else {
        obj16(OBJ_STEPS) = 0;
        obj16(OBJ_FLOOR) = p_y(di);
    }
    cx = c;
}

/* in the air. cx, dx: how far he moves */
static void step_flight(void)
{
    ani_frame();
    obj8(OBJ_POSE) = al;
    uint32_t rise = ((uint32_t)obj16(0x28) << 16 | obj16(0x26)) + 0x38000;     /* he falls faster */
    obj16(0x28) = rise >> 16;
    obj16(0x26) = rise;
    if (obj8(OBJ_FLIP)) {               /* the frame is by how fast he goes up or down */
        int16_t start = obj16(0x30), sum = start + (uint16_t)(rise >> 13 << 3);
        int16_t two = start * 2;
        uint16_t n = 4 - (two ? sum / two : 0);
        if (n > 7) n = 7;
        if (obj8(OBJ_FLIP) != 4) n = 7 - n;
        obj8(OBJ_FRAME) = n * 4;
    }
    dx = rise >> 16;
    cx = obj16(0x24);
    floor_reached();
    if (!get_cf()) return;
    uint8_t flags = obj8(OBJ_ANI_FLAGS) & ~ANI_FLIES;
    al = flags;
    if (obj8(OBJ_FLIP)) {
        player_flags = (player_flags & ~P_STATE) | STANDS;
        flags |= ANI_ENDED;
    } else {
        p_flags2(di) |= P2_LANDED;
        play_sound(SOUND_BLOCK);
        uint16_t c = cx, d = dx, s = si;
        si = p_obj(bx);
        damage();
        regs_score_hit();
        si = s; dx = d; cx = c;
    }
    obj8(OBJ_ANI_FLAGS) = flags;
    dx = obj16(OBJ_FLOOR) - p_y(di);
    obj16(OBJ_STEPS) = 0;
}

/* a leap whose length is in the animation, done in up to 32 steps a frame. 0: it did not begin */
static int step_leap(void)
{
    if (!obj16(OBJ_STEPS)) {
        al = cl;
        p_y(di) = obj16(OBJ_FLOOR);
        ani_move();
        turn_move(1);
        uint16_t b = bx, d = dx, p = bp;
        regs_gfx_line_steps_from_0();
        obj16(0x24) = bx; obj16(0x22) = ax;
        obj16(0x28) = cx; obj16(0x26) = dx;
        obj16(OBJ_STEPS) = bp;
        bp = p; bx = b;
        obj16(OBJ_FLOOR) = d + p_y(di);
        if (!obj16(OBJ_STEPS)) return 0;
    }
    uint32_t x = p_part_x(di), y = p_part_y(di);
    for (int n = 32; n; n--) {
        x += (uint32_t)obj16(0x24) << 16 | obj16(0x22);
        y += (uint32_t)obj16(0x28) << 16 | obj16(0x26);
        cx = x >> 16; dx = y >> 16;
        if (!obj16(OBJ_STEPS)) break;
        floor_reached();
        if (get_cf()) {
            obj16(OBJ_STEPS) = 0;
            dx = obj16(OBJ_FLOOR) - p_y(di);
            break;
        }
        obj16(OBJ_STEPS)--;
    }
    p_part_x(di) = x; p_part_y(di) = y;
    return 1;
}

/* his frame is over */
static void step_end(void)
{
    al = obj8(OBJ_ANI_FLAGS);
    if (!(al & ANI_ENDED) || obj16(OBJ_STEPS)) return;
    obj8(OBJ_ANI_FLAGS) &= ~ANI_NEW;
    if (p_flags2(di) & P2_LANDED) p_wait(di) = p_block_wait(di) = 0;
    if (p_flags2(bx) & P2_HURT_AFTER) {
        if (p_flags2(bx) & P2_CARRIED) {
            play_sound(SOUND_CHUCK);
            hurt_other();
            p_flags2(bx) &= ~P2_CARRIED;
        }
        p_flags2(bx) &= ~P2_THROWN;
        if (p_flags2(bx) & P2_FALLS) knock_down();
    }
    al = obj8(OBJ_MOVE);
    ah = p_stun_next(di);
    if (ah) { p_stun(di) += ah; p_stun_next(di) = 0; }
    else if (al != MOVE_HURT) ai_set_wait();
    fighter_special(6);
}

// @lift 0C5D near junk ax cx dx es flags
/* A frame of the fighter si: he goes on with action ch, or begins it at animation ax, and moves */
void ani_step(void)
{
    enum { AS_IS, TURN, PUSH, MOVE } then = MOVE;

    if (ch != obj8(OBJ_OLD_ACTION)) new_action();
    al = obj8(OBJ_MOVE);
    ah = obj8(OBJ_FRAME);
    fighter_special(4);
    ani_get_flags();
    const uint16_t kind = ax;
    obj8(OBJ_ANI_FLAGS) = (obj8(OBJ_ANI_FLAGS) & ~P_STATE) | (kind & P_STATE);
    player_flags = (player_flags & ~P_STATE) | (kind & P_STATE);

    if (obj8(OBJ_ANI_FLAGS) & ANI_FLIES) {
        step_flight();
        if (player_flags & P_PUSHED) then = PUSH;
    } else if (p_flags2(di) & P2_CARRIED) {     /* he goes where the other takes him */
        uint16_t other = p_obj(bx);
        if (V8(other + OBJ_FRAME) != obj8(OBJ_FRAME)) {
            obj8(OBJ_FRAME) = V8(other + OBJ_FRAME) - 4;
            ani_move();
            obj16(0x24) += cx;
            obj16(0x28) += dx;
        }
        cx = V8(other + OBJ_FACING) & 4 ? -obj16(0x24) : obj16(0x24);
        p_x(di) = cx + p_x(bx);
        p_y(di) = obj16(0x28) + p_y(bx);
        then = AS_IS;
    } else if (kind & 0x40) {
        if (!step_leap()) then = AS_IS;
        else if (player_flags & P_PUSHED) then = PUSH;
    } else {
        if (!(p_flags2(di) & P2_THROWN)) {
            if (p_freeze(di)) { p_freeze(di)--; return; }
        } else if (!(p_flags2(di) & P2_HURT_AFTER) && !(obj8(OBJ_ANI_FLAGS) & ANI_FLIES)) {
            uint16_t other = p_obj(bx);
            cl = V8(other + OBJ_FIGHTER) == KEN && V8(other + OBJ_MOVE) == MOVE_HOLD_2 ? 0x24 : 0x20;
            if (obj8(OBJ_FRAME) == cl) {        /* let go */
                push_back();
                p_flags(bx) &= ~P_ATTACKS;
                p_flags2(di) &= ~P2_THROWN;
            }
        }
        /* slower while he holds the other */
        int16_t wait = !(p_flags2(bx) & P2_THROWN) ? 5 : p_flags2(bx) & P2_FALLS ? 7 : 6;
        if (obj8(OBJ_ACTION) != ACTION(ACT_STAND)) wait -= obj8(OBJ_ACTION) == ACTION(ACT_WALK) ? 2 : 1;
        wait -= 5;
        ax = wait < 0 ? 0 : wait;
        p_freeze(di) = al;
        obj16(OBJ_STEPS) = 0;
        al = cl;
        if (p_flags2(di) & P2_THROWN) {
            uint8_t frame = V8(p_obj(bx) + OBJ_FRAME);
            if (frame == obj8(OBJ_FRAME)) then = AS_IS;
            else {
                obj8(OBJ_FRAME) = frame - 4;
                ani_move();
                then = TURN;
            }
        } else {
            ani_move();
            if (p_flags2(bx) & P2_THROWN) {
                ani_byte_3();
                if (al == obj8(OBJ_POSE)) {     /* the pose that hurts */
                    uint16_t b = bx, d = di, s = si;
                    bx = d; di = b;
                    si = p_obj(bx);
                    damage();
                    regs_score_hit();
                    si = s; di = d; bx = b;
                }
            }
            if (player_flags & P_PUSHED) then = PUSH;
            else turn_move(1);
        }
    }

    if (then == PUSH) {
        player_flags &= ~P_PUSHED;
        cx = p_push(di);
    }
    if (then == PUSH || then == TURN) turn_move(0);
    if (then != AS_IS) {
        if (player_flags & P_REVERSED) { cx = -cx; player_flags &= ~P_REVERSED; }
        move_limits();
        p_x(di) += cx;
        p_y(di) += dx;
    }
    step_end();
}
