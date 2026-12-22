/* chr.c - what is special to each fighter. Each has a routine, called with bx: 0 a move is chosen,
 * 2 a new action begins, 4 each frame, 6 the action ended, 8 he won. al: the move, ah the frame, ch the
 * action, bp the fighter, si and di his object and player */
#include "x86.h"
#include "fight.h"
#include "gme.h"

#define SPECIAL_ROUTINES 0x3BF9         /* by fighter */
#define FRAME_OF(frame, move) ((frame) << 8 | (move))
/* the routines of the shots, and the lists of their sprites */
#define RYU_SHOT 0x6A87
#define RYU_SHOT_HIT 0x6ABD
#define RYU_SHOT_SPRITES 0x376C
#define DHALSIM_FLAME 0x6C4F
#define DHALSIM_FLAMES 0x3770           /* by frame: sprite, height */
#define DHALSIM_SHOT 0x6CB3
#define DHALSIM_SHOT_HIT 0x6CE9
#define DHALSIM_SHOT_SPRITES 0x3796
#define GUILE_SHOT 0x6DF3
#define GUILE_SHOT_HIT 0x6E2D
#define GUILE_SHOT_SPRITES 0x379A
#define SAGAT_SHOT 0x6FA4
#define SAGAT_SHOT_HIT 0x6FDA
#define SAGAT_SHOT_SPRITES 0x37A2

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
    call_asm(V16(SPECIAL_ROUTINES + bp));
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
    regs_obj_add();
    obj_x = x;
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
    ax = 4 - frame_average;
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
    regs_obj_free();
}

/* a frame of the shot si, whose `count` sprites are at `sprites` */
static void shot_flies(uint16_t sprites, int count, uint8_t move, uint8_t move_2)
{
    if (is_paused == 0xFF) return;
    al = obj8(0x29);
    ax = (int8_t)al;
    cx = obj_x + ax;
    if ((int16_t)cx <= -48 || (int16_t)cx >= 336) { shot_ends(0, move, move_2); return; }
    obj_x = cx;
    obj_y = back_scroll_y + obj16(0x22);
    bx = obj8(0x2B);
    ax = V16(sprites + bx);
    obj_sprite = ax;
    if (count == 2) obj8(0x2B) ^= 2;
    else obj8(0x2B) = (obj8(0x2B) + 2) & 6;
}

/* ---- Ryu and Ken ---- */

// @lift 69A3 near junk flags
void ryu_move(void)
{
    if (al == MOVE_SPECIAL_1) play_sound(SOUND_CYCLONE);
    else if (al == MOVE_SPECIAL_2) {
        if (obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT) ai_idle();
        else play_sound(SOUND_BALL);
    } else if (al == MOVE_SPECIAL_3) play_sound(SOUND_DRAGON);
}

// @lift 69D7 near junk dx flags
void ryu_frame(void)
{
    if (ax != FRAME_OF(0x10, MOVE_SPECIAL_2) || !can_shoot()) return;
    shot_depths();
    shoot(-52, 0, 0x34, RYU_SHOT, RYU_SHOT_HIT);
}

// @lift 6A87 near junk cx dx bx di bp flags
void ryu_shot(void) { shot_flies(RYU_SHOT_SPRITES, 2, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

// @lift 6ABD near junk cx dx bx di bp flags
void ryu_shot_hit(void) { shot_ends(1, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

// @lift 6993 near junk dx flags
void ryu_special(void)
{
    if (bx == 0) ryu_move();
    else if (bx == 4) ryu_frame();
}

/* ---- Dhalsim ---- */

// @lift 6B03 near junk flags
void dhalsim_move(void)
{
    if (al == 0xC && bodies_touch != 0xFF) ai_idle();
}

// @lift 6B12 near junk flags
void dhalsim_action(void)
{
    if (!(obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT) && (al == MOVE_SPECIAL_1 || al == MOVE_SPECIAL_2)) play_sound(SOUND_YOGA);
}

// @lift 6B28 near junk dx flags
void dhalsim_frame(void)
{
    if (ax == FRAME_OF(0x14, MOVE_SPECIAL_1)) {                 /* the flame */
        if (obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT) return;
        shot_depths();
        const uint16_t what = ax, d = di, owner = si;
        const int right = obj8(OBJ_FACING) & 4;
        obj8(OBJ_ANI_FLAGS) |= ANI_HAS_SHOT;
        play_sound(SOUND_FLAME);
        di = DHALSIM_FLAME;
        regs_obj_add();
        obj16(OBJ_ON) = owner;
        obj16(OBJ_FLAGS) |= OBJ_SHOWN | OBJ_RELATIVE | OBJ_CAN_HURT | OBJ_IS_SHOT | (right ? OBJ_FLIP_X : 0);
        ax = V16(owner + OBJ_COLOURS) + 0x2020;
        obj16(OBJ_COLOURS) = ax;
        obj16(0x20) = right ? 148 : -70;
        obj16(0x22) = -37;
        obj16(OBJ_HIT) = DHALSIM_FLAME;
        obj16(OBJ_OWNER) = owner;
        al = V8(owner + OBJ_PLAYER);
        obj8(0x28) = al;
        cx = what;
        obj8(0x2C) = cl;
        si = owner; di = d;
    } else if (ax == FRAME_OF(0x10, MOVE_SPECIAL_2) && can_shoot()) {
        play_sound(SOUND_FIRE);
        shot_depths();
        shoot(-52, 0, 0x3C, DHALSIM_SHOT, DHALSIM_SHOT_HIT);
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
        di = DHALSIM_FLAMES + al * 4;
        ax = V16(di);
        if (ax) {
            uint16_t s = si;
            si = ax;
            regs_sprite_size_cx();
            if (get_cf()) fatal(0x6C84); /* Sprite size too big */
            si = s;
            cx = obj8(OBJ_FACING) & 4 ? 0 : -cx;
            obj_x = cx + obj16(0x20);
            obj_y = obj16(0x22) - V16(di + 2);
            obj_sprite = ax;
            return;
        }
    }
    di = obj16(OBJ_OWNER);
    V8(di + OBJ_ANI_FLAGS) &= ~ANI_HAS_SHOT;
    regs_obj_free();
}

// @lift 6CB3 near junk cx dx bx di bp flags
void dhalsim_shot(void) { shot_flies(DHALSIM_SHOT_SPRITES, 2, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

// @lift 6CE9 near junk cx dx bx di bp flags
void dhalsim_shot_hit(void) { shot_ends(1, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

// @lift 6AF3 near junk dx flags
void dhalsim_special(void)
{
    if (bx == 0) dhalsim_move();
    else if (bx == 2) dhalsim_action();
    else if (bx == 4) dhalsim_frame();
}

/* ---- Guile ---- */

// @lift 6D2F near junk flags
void guile_move(void)
{
    if (al == MOVE_SPECIAL_2 && !(obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT)) play_sound(SOUND_SONIC);
}

// @lift 6D42 near junk dx flags
void guile_frame(void)
{
    if (ax != FRAME_OF(0x0C, MOVE_SPECIAL_2) || !can_shoot()) return;
    shot_depths();
    shoot(-68, 28, 0x34, GUILE_SHOT, GUILE_SHOT_HIT);
}

// @lift 6DF3 near junk cx dx bx di bp flags
void guile_shot(void) { shot_flies(GUILE_SHOT_SPRITES, 4, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

// @lift 6E2D near junk cx dx bx di bp flags
void guile_shot_hit(void) { shot_ends(1, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

// @lift 6D1F near junk dx flags
void guile_special(void)
{
    if (bx == 0) guile_move();
    else if (bx == 4) guile_frame();
}

/* ---- Blanka ---- */

// @lift 6E73 near junk flags
void blanka_move(void)
{
    if (al == MOVE_HOLD_1) play_sound(SOUND_BITE);
    else if (al == MOVE_SPECIAL_1) play_sound(SOUND_BUZZ);
}

// @lift 6E91 near junk flags
void blanka_wins(void)
{
    if (ch == ACT_WINS_ROUND || ch == ACT_WINS) play_sound(SOUND_HOWL);
}

// @lift 6E63 near junk flags
void blanka_special(void)
{
    if (bx == 0) blanka_move();
    else if (bx == 8) blanka_wins();
}

/* ---- Sagat ---- */
#define said_once V8(0x37A6)            /* FFh: this move's sound was played */
#define said_once_2 V8(0x37A7)

// @lift 6EB4 near junk flags
void sagat_move(void)
{
    if (al < MOVE_SPECIAL_1 || al > MOVE_SPECIAL_3) return;
    if (al != MOVE_SPECIAL_2 && !(obj8(OBJ_ANI_FLAGS) & ANI_HAS_SHOT)) play_sound(SOUND_TIGER);
    said_once = 0;
}

// @lift 6ED4 near junk dx flags
void sagat_frame(void)
{
    if (ax == FRAME_OF(0x14, MOVE_SPECIAL_2)) {
        if (said_once == 0xFF) return;
        play_sound(SOUND_UCUT);
        said_once = 0xFF;
    } else if ((ax == FRAME_OF(0x0C, MOVE_SPECIAL_1) || ax == FRAME_OF(0x0C, MOVE_SPECIAL_3)) && can_shoot()) {
        shot_depths();
        shoot(-84, 44, al == MOVE_SPECIAL_1 ? 0x5C : 0x30, SAGAT_SHOT, SAGAT_SHOT_HIT);      /* high or low */
    }
}

// @lift 6FA4 near junk cx dx bx di bp flags
void sagat_shot(void) { shot_flies(SAGAT_SHOT_SPRITES, 2, MOVE_SPECIAL_1, MOVE_SPECIAL_2); }

// @lift 6FDA near junk cx dx bx di bp flags
void sagat_shot_hit(void) { shot_ends(1, MOVE_SPECIAL_1, MOVE_SPECIAL_2); }

// @lift 6EA4 near junk dx flags
void sagat_special(void)
{
    if (bx == 0) sagat_move();
    else if (bx == 4) sagat_frame();
}

/* ---- Chun Li ---- */

// @lift 7026 near junk flags
void chun_li_move(void)
{
    if (al == MOVE_SPECIAL_2) play_sound(SOUND_BIRD);
}

// @lift 7039 near junk flags
void chun_li_frame(void)
{
    if (al != MOVE_SPECIAL_1) return;
    if (obj8(OBJ_POSE) != 0x5C) said_once_2 = 0;
    else if (said_once_2 != 0xFF) { play_sound(SOUND_SLAP); said_once_2 = 0xFF; }
}

// @lift 705F near junk flags
void chun_li_wins(void)
{
    if (ch == ACT_WINS_ROUND) play_sound(SOUND_GETDAT);
    else if (ch == ACT_WINS) play_sound(SOUND_HAHA);
}

// @lift 7016 near junk flags
void chun_li_special(void)
{
    if (bx == 0) chun_li_move();
    else if (bx == 4) chun_li_frame();
    else if (bx == 8) chun_li_wins();
}

/* ---- E. Honda ---- */

// @lift 708B near junk flags
void honda_move(void)
{
    if (al == MOVE_SPECIAL_2) play_sound(SOUND_SLAP);
    else if (al == MOVE_SPECIAL_1) play_sound(SOUND_QUAKE);
}

// @lift 70A5 near junk flags
void honda_wins(void)
{
    if (ch == ACT_WINS_ROUND) play_sound(SOUND_QUAKE);
}

// @lift 707B near junk flags
void honda_special(void)
{
    if (bx == 0) honda_move();
    else if (bx == 8) honda_wins();
}

/* ---- Vega ---- */

// @lift 70C3 near junk flags
void vega_move(void)
{
    if (al == MOVE_SPECIAL_1) said_once = 0;
}

// @lift 70CE near junk flags
void vega_frame(void)
{
    if (ax != FRAME_OF(0x3C, MOVE_SPECIAL_1) || said_once == 0xFF) return;
    said_once = 0xFF;
    play_sound(SOUND_SCREAM);
}

// @lift 70B3 near junk flags
void vega_special(void)
{
    if (bx == 0) vega_move();
    else if (bx == 4) vega_frame();
}

// @lift 70E8 near
/* Zangief, Balrog and M. Bison have nothing */
void no_special(void) { }
