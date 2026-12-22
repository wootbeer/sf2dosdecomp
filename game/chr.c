/* chr.c - what is special to each fighter. Each has a routine, called with bx: 0 a move is chosen,
 * 2 a new action begins, 4 each frame, 6 the action ended, 8 he won. al: the move, ah the frame, ch the
 * action, bp the fighter, si and di his object and player */
#include "x86.h"
#include "fight.h"
#include "gme.h"

/* ax stays the same */
void play_sound(uint8_t n)
{
    uint16_t a = ax;
    al = n;
    sound_play();
    ax = a;
}

/* call the routine of the object si's fighter */
void fighter_special(uint16_t when)
{
    uint16_t b = bx, p = bp;
    bp = obj8(OBJ_FIGHTER);
    bx = when;
    call_asm(V16(0x3BF9 + bp));
    bp = p; bx = b;
}

/* ---- shots ---- */

// @lift 70EA near junk flags
/* In front of the other fighter. The original's mistake: bx is 4 here and not the other player, so
 * it is not his object that goes behind */
void shot_depths(void)
{
    uint16_t other = p_obj(bx);
    obj8(OBJ_DEPTH) = 0x20;
    V8(other + OBJ_DEPTH) = 0x28;
}

/* A new shot from the fighter si, `up` above his feet. It starts at x_left or x_right of him, by the
 * way he faces. ax: the frame and move */
static void shoot(int x_left, int x_right, int up, uint16_t run, uint16_t hit)
{
    const uint16_t what = ax, b = bx, p = bp, d = di, owner = si;
    const int right = obj8(OBJ_FACING) & 4;
    uint16_t x = V16(owner) + (right ? x_right : x_left), colours = obj16(OBJ_COLOURS) + 0x2020;
    dx = p_y(di) - up;
    obj8(OBJ_FRAME) += 4;
    obj8(OBJ_ANI_FLAGS) |= ANI_HAS_SHOT;
    di = run;
    obj_add();
    V16(si) = x;
    obj8(OBJ_DEPTH) = 0x24;
    obj16(OBJ_COLOURS) = colours;
    cx = what;
    obj16(0x22) = dx;
    obj8(0x29) = right ? 30 : -30;      /* its speed */
    obj8(0x2A) = 0;
    obj8(0x2B) = 0;
    obj16(OBJ_HIT) = hit;
    obj16(OBJ_OWNER) = owner;
    obj8(0x2C) = cl;
    obj8(0x28) = V8(owner + OBJ_PLAYER);
    obj16(OBJ_FLAGS) |= (right ? OBJ_FLIP_X : 0) | OBJ_SHOWN | OBJ_IS_SHOT | OBJ_SMALL | OBJ_CAN_HURT;
    si = owner; di = d; bp = p; bx = b;
    ax = 4 - V16(0x1690);
    if ((int16_t)ax <= 0) ax = 1;
    ax <<= 2;
    p_freeze(di) = al;
}

static int can_shoot(void) { return !(obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT) && !p_freeze(di); }

/* the shot si is gone. hit: it hit something */
static void shot_ends(int hit, uint8_t move, uint8_t move_2)
{
    di = obj16(OBJ_OWNER);
    V8(di + OBJ_ANI_FLAGS) &= ~ANI_HAS_SHOT;
    bx = V8(di + OBJ_PLAYER) ? PLAYER_2 : PLAYER_1;
    p_freeze(bx) = 0;
    if (hit && (V8(di + OBJ_MOVE) == move || V8(di + OBJ_MOVE) == move_2)) {
        al = V8(di + OBJ_FRAME);
        if (al <= 0x10) { al += 4; V8(di + OBJ_FRAME) = al; }
    }
    obj_free();
}

/* a frame of the shot si, whose `count` sprites are at `sprites` */
static void shot_flies(uint16_t sprites, int count, uint8_t move, uint8_t move_2)
{
    if (is_paused == 0xFF) return;
    al = obj8(0x29);
    ax = (int8_t)al;
    cx = V16(si) + ax;
    if ((int16_t)cx <= -48 || (int16_t)cx >= 336) { shot_ends(0, move, move_2); return; }
    V16(si) = cx;
    V16(si + 2) = back_scroll_y + obj16(0x22);
    bx = obj8(0x2B);
    ax = V16(sprites + bx);
    V16(si + 4) = ax;
    if (count == 2) obj8(0x2B) ^= 2;
    else obj8(0x2B) = (obj8(0x2B) + 2) & 6;
}

/* ---- fighters 0 and 6: Ryu and Ken ---- */

// @lift 69A3 near junk flags
void ryu_move(void)
{
    if (al == 0x34) play_sound(7);
    else if (al == 0x35) {
        if (obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT) ai_idle();
        else play_sound(0);
    } else if (al == 0x36) play_sound(9);
}

// @lift 69D7 near junk dx flags
void ryu_frame(void)
{
    if (ax != 0x1035 || !can_shoot()) return;
    shot_depths();
    shoot(-52, 0, 0x34, 0x6A87, 0x6ABD);
}

// @lift 6A87 near junk cx dx bx di bp flags
void ryu_shot(void) { shot_flies(0x376C, 2, 0x35, 0x35); }

// @lift 6ABD near junk cx dx bx di bp flags
void ryu_shot_hit(void) { shot_ends(1, 0x35, 0x35); }

// @lift 6993 near junk dx flags
void ryu_special(void)
{
    if (bx == 0) ryu_move();
    else if (bx == 4) ryu_frame();
}

/* ---- 0Ch: Dhalsim ---- */

// @lift 6B03 near junk flags
void dhalsim_move(void)
{
    if (al == 0xC && V8(0x1684) != 0xFF) ai_idle();
}

// @lift 6B12 near junk flags
void dhalsim_action(void)
{
    if (!(obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT) && (al == 0x34 || al == 0x35)) play_sound(0x1D);
}

// @lift 6B28 near junk dx flags
void dhalsim_frame(void)
{
    if (ax == 0x1434) {                 /* the flame */
        if (obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT) return;
        shot_depths();
        const uint16_t what = ax, d = di, owner = si;
        const int right = obj8(OBJ_FACING) & 4;
        obj8(OBJ_ANI_FLAGS) |= ANI_HAS_SHOT;
        play_sound(0xC);
        di = 0x6C4F;
        obj_add();
        obj16(OBJ_ON) = owner;
        obj16(OBJ_FLAGS) |= OBJ_SHOWN | OBJ_RELATIVE | OBJ_CAN_HURT | OBJ_IS_SHOT | (right ? OBJ_FLIP_X : 0);
        ax = V16(owner + OBJ_COLOURS) + 0x2020;
        obj16(OBJ_COLOURS) = ax;
        obj16(0x20) = right ? 148 : -70;
        obj16(0x22) = -37;
        obj16(OBJ_HIT) = 0x6C4F;
        obj16(OBJ_OWNER) = owner;
        al = V8(owner + OBJ_PLAYER);
        obj8(0x28) = al;
        cx = what;
        obj8(0x2C) = cl;
        si = owner; di = d;
    } else if (ax == 0x1035 && can_shoot()) {
        play_sound(0xB);
        shot_depths();
        shoot(-52, 0, 0x3C, 0x6CB3, 0x6CE9);
    }
}

// @lift 6C4F near junk cx dx bx di bp flags
/* a frame of the flame, by the frame Dhalsim is in */
void dhalsim_flame(void)
{
    bx = obj16(OBJ_OWNER);
    ah = 0;
    al = V8(bx + OBJ_FRAME);
    if (al <= 0x34 && al >= 0x14) {
        al -= 0x14;
        if (al) { uint8_t n = al; al = n / 4; ah = n % 4; }
        di = 0x3770 + al * 4;
        ax = V16(di);
        if (ax) {
            uint16_t s = si;
            si = ax;
            sprite_size_cx();
            if (get_cf()) fatal(0x6C84);
            si = s;
            cx = obj8(OBJ_FACING) & 4 ? 0 : -cx;
            V16(si) = cx + obj16(0x20);
            V16(si + 2) = obj16(0x22) - V16(di + 2);
            V16(si + 4) = ax;
            return;
        }
    }
    di = obj16(OBJ_OWNER);
    V8(di + OBJ_ANI_FLAGS) &= ~ANI_HAS_SHOT;
    obj_free();
}

// @lift 6CB3 near junk cx dx bx di bp flags
void dhalsim_shot(void) { shot_flies(0x3796, 2, 0x35, 0x35); }

// @lift 6CE9 near junk cx dx bx di bp flags
void dhalsim_shot_hit(void) { shot_ends(1, 0x35, 0x35); }

// @lift 6AF3 near junk dx flags
void dhalsim_special(void)
{
    if (bx == 0) dhalsim_move();
    else if (bx == 2) dhalsim_action();
    else if (bx == 4) dhalsim_frame();
}

/* ---- 2: Guile ---- */

// @lift 6D2F near junk flags
void guile_move(void)
{
    if (al == 0x35 && !(obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT)) play_sound(0x18);
}

// @lift 6D42 near junk dx flags
void guile_frame(void)
{
    if (ax != 0x0C35 || !can_shoot()) return;
    shot_depths();
    shoot(-68, 28, 0x34, 0x6DF3, 0x6E2D);
}

// @lift 6DF3 near junk cx dx bx di bp flags
void guile_shot(void) { shot_flies(0x379A, 4, 0x35, 0x35); }

// @lift 6E2D near junk cx dx bx di bp flags
void guile_shot_hit(void) { shot_ends(1, 0x35, 0x35); }

// @lift 6D1F near junk dx flags
void guile_special(void)
{
    if (bx == 0) guile_move();
    else if (bx == 4) guile_frame();
}

/* ---- 0Eh ---- */

// @lift 6E73 near junk flags
void f0e_move(void)
{
    if (al == 0x2C) play_sound(2);
    else if (al == 0x34) play_sound(5);
}

// @lift 6E91 near junk flags
void f0e_wins(void)
{
    if (ch == 0xE || ch == 0xF) play_sound(0xF);
}

// @lift 6E63 near junk flags
void f0e_special(void)
{
    if (bx == 0) f0e_move();
    else if (bx == 8) f0e_wins();
}

/* ---- 14h: Sagat ---- */
#define said_once V8(0x37A6)            /* FFh: this move's sound was played */
#define said_once_2 V8(0x37A7)

// @lift 6EB4 near junk flags
void sagat_move(void)
{
    if (al < 0x34 || al > 0x36) return;
    if (al != 0x35 && !(obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT)) play_sound(0x19);
    said_once = 0;
}

// @lift 6ED4 near junk dx flags
void sagat_frame(void)
{
    if (ax == 0x1435) {
        if (said_once == 0xFF) return;
        play_sound(0x1A);
        said_once = 0xFF;
    } else if ((ax == 0x0C34 || ax == 0x0C36) && can_shoot()) {
        shot_depths();
        shoot(-84, 44, al == 0x34 ? 0x5C : 0x30, 0x6FA4, 0x6FDA);      /* high or low */
    }
}

// @lift 6FA4 near junk cx dx bx di bp flags
void sagat_shot(void) { shot_flies(0x37A2, 2, 0x34, 0x35); }

// @lift 6FDA near junk cx dx bx di bp flags
void sagat_shot_hit(void) { shot_ends(1, 0x34, 0x35); }

// @lift 6EA4 near junk dx flags
void sagat_special(void)
{
    if (bx == 0) sagat_move();
    else if (bx == 4) sagat_frame();
}

/* ---- 0Ah ---- */

// @lift 7026 near junk flags
void f0a_move(void)
{
    if (al == 0x35) play_sound(1);
}

// @lift 7039 near junk flags
void f0a_frame(void)
{
    if (al != 0x34) return;
    if (obj8(OBJ_POSE) != 0x5C) said_once_2 = 0;
    else if (said_once_2 != 0xFF) { play_sound(0x17); said_once_2 = 0xFF; }
}

// @lift 705F near junk flags
void f0a_wins(void)
{
    if (ch == 0xE) play_sound(0xD);
    else if (ch == 0xF) play_sound(0xE);
}

// @lift 7016 near junk flags
void f0a_special(void)
{
    if (bx == 0) f0a_move();
    else if (bx == 4) f0a_frame();
    else if (bx == 8) f0a_wins();
}

/* ---- 4 ---- */

// @lift 708B near junk flags
void f04_move(void)
{
    if (al == 0x35) play_sound(0x17);
    else if (al == 0x34) play_sound(0x15);
}

// @lift 70A5 near junk flags
void f04_wins(void)
{
    if (ch == 0xE) play_sound(0x15);
}

// @lift 707B near junk flags
void f04_special(void)
{
    if (bx == 0) f04_move();
    else if (bx == 8) f04_wins();
}

/* ---- 12h ---- */

// @lift 70C3 near junk flags
void f12_move(void)
{
    if (al == 0x34) said_once = 0;
}

// @lift 70CE near junk flags
void f12_frame(void)
{
    if (ax != 0x3C34 || said_once == 0xFF) return;
    said_once = 0xFF;
    play_sound(0x16);
}

// @lift 70B3 near junk flags
void f12_special(void)
{
    if (bx == 0) f12_move();
    else if (bx == 4) f12_frame();
}

// @lift 70E8 near
/* 8, 10h and 16h have nothing */
void no_special(void) { }
