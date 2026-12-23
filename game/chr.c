/* chr.c - what is special to each fighter: the sounds of his moves, and his shots */
#include "memory.h"
#include "fight_own.h"
#include "stop.h"

/* the routines of the shots, and the lists of their sprites */
#define RYU_SHOT 0x6A87
#define RYU_SHOT_HIT 0x6ABD
#define RYU_SHOT_SPRITES 0x376C
#define DHALSIM_FLAME 0x6C4F
#define DHALSIM_SHOT 0x6CB3
#define DHALSIM_SHOT_HIT 0x6CE9
#define DHALSIM_SHOT_SPRITES 0x3796
#define GUILE_SHOT 0x6DF3
#define GUILE_SHOT_HIT 0x6E2D
#define GUILE_SHOT_SPRITES 0x379A
#define SAGAT_SHOT 0x6FA4
#define SAGAT_SHOT_HIT 0x6FDA
#define SAGAT_SHOT_SPRITES 0x37A2

#define said_once V8(0x37A6)            /* FFh: this move's sound was played */
#define said_once_2 V8(0x37A7)

/* ---- shots ---- */

/* His object comes in front. The original's mistake: the other's should go behind, but it is not his address that is
 * used */
void shot_depths(Player *me)
{
    object_of(me)->depth = 0x20;
    object(V16(8))->depth = 0x28;
}

static int has_shot(const Player *me) { return his(me)->state & ANI_HAS_SHOT; }
static int can_shoot(const Player *me) { return !has_shot(me) && !me->freeze; }

/* A new shot, `up` above his feet. It starts at x_left or x_right of him, by the way he faces */
static void shoot(Player *me, uint8_t move, int x_left, int x_right, int up, uint16_t run, uint16_t hit)
{
    const Object *owner = object_of(me);
    Fighter *f = his(me);
    const int left = owner->facing & TO_LEFT;
    f->frame += 4;
    f->state |= ANI_HAS_SHOT;
    Object *o = obj_add(run);
    Shot *s = shot_of(o);
    o->x = owner->x + (left ? x_right : x_left);
    o->depth = 0x24;
    o->colours = owner->colours + 0x2020;
    o->flags |= (left ? OBJ_FLIP_X : 0) | OBJ_SHOWN | OBJ_IS_SHOT | OBJ_SMALL | OBJ_CAN_HURT;
    s->y = me->y - up;
    s->speed = left ? 30 : -30;
    s->unused = 0;
    s->step = 0;
    s->hit_run = hit;
    s->owner = me->obj;
    s->move = move;
    s->hit = f->player;
    const int16_t frames = 4 - frame_average;
    me->freeze = (frames <= 0 ? 1 : frames) * 4;        /* he waits after it, less on a slow PC */
}

/* the shot is gone. If it hit something while he is still in that move, the move goes on faster */
static void shot_ends(Object *o, int hit, uint8_t move, uint8_t move_2)
{
    Fighter *owner = fighter_of(object(shot_of(o)->owner));
    owner->state &= ~ANI_HAS_SHOT;
    (owner->player ? player_2 : player_1)->freeze = 0;
    if (hit && (owner->move == move || owner->move == move_2) && owner->frame <= 0x10) owner->frame += 4;
    obj_free(o);
}

/* a frame of the shot, which has `count` sprites */
static void shot_flies(Object *o, uint16_t sprites, int count)
{
    Shot *s = shot_of(o);
    if (is_paused == 0xFF || all_still) return;
    const int16_t x = o->x + s->speed;
    if (x <= -48 || x >= 336) { shot_ends(o, 0, 0, 0); return; }
    o->x = x;
    o->y = back_scroll_y + s->y;
    o->sprite = V16(sprites + s->step);
    if (count == 2) s->step ^= 2; else s->step = (s->step + 2) & 6;
}

/* ---- Ryu and Ken ---- */

uint8_t ryu_move(Player *me, uint8_t move)
{
    switch (move) {
    case MOVE_SPECIAL_1: play_sound(SOUND_CYCLONE); break;
    case MOVE_SPECIAL_2:
        if (has_shot(me)) return ai_idle(me);
        play_sound(SOUND_BALL);
        break;
    case MOVE_SPECIAL_3: play_sound(SOUND_DRAGON); break;
    }
    return move;
}

void ryu_frame(Player *me, uint8_t move, uint8_t frame)
{
    if (move != MOVE_SPECIAL_2 || frame != 0x10 || !can_shoot(me)) return;
    shot_depths(me);
    shoot(me, move, -52, 0, 0x34, RYU_SHOT, RYU_SHOT_HIT);
}

void ryu_shot(Object *o) { shot_flies(o, RYU_SHOT_SPRITES, 2); }
void ryu_shot_hit(Object *o) { shot_ends(o, 1, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

/* ---- Dhalsim ---- */
typedef struct __attribute__((packed, may_alias)) { uint16_t sprite; int16_t up; } Flames;
#define flames_at(n) ((Flames *)&V8(0x3770 + (n) * 4))  /* by the frame he is in, less 14h. Sprite 0: none */
enum { FLAME_FIRST = 0x14, FLAME_LAST = 0x34 };

uint8_t dhalsim_move(Player *me, uint8_t move) { return move == PRESSES_HEAD && bodies_touch != 0xFF ? ai_idle(me) : move; }

void dhalsim_action(Player *me, uint8_t move)
{
    if (!has_shot(me) && (move == MOVE_SPECIAL_1 || move == MOVE_SPECIAL_2)) play_sound(SOUND_YOGA);
}

/* a flame that stays with him */
static void breathe_fire(Player *me, uint8_t move)
{
    const Object *owner = object_of(me);
    const int left = owner->facing & TO_LEFT;
    his(me)->state |= ANI_HAS_SHOT;
    play_sound(SOUND_FLAME);
    Object *o = obj_add(DHALSIM_FLAME);
    Shot *s = shot_of(o);
    o->on = me->obj;
    o->flags |= OBJ_SHOWN | OBJ_RELATIVE | OBJ_CAN_HURT | OBJ_IS_SHOT | (left ? OBJ_FLIP_X : 0);
    o->colours = owner->colours + 0x2020;
    s->x = left ? 148 : -70;
    s->y = -37;
    s->hit_run = DHALSIM_FLAME;
    s->owner = me->obj;
    s->hit = his(me)->player;
    s->move = move;
}

void dhalsim_frame(Player *me, uint8_t move, uint8_t frame)
{
    if (move == MOVE_SPECIAL_1 && frame == 0x14) {
        if (has_shot(me)) return;
        shot_depths(me);
        breathe_fire(me, move);
    } else if (move == MOVE_SPECIAL_2 && frame == 0x10 && can_shoot(me)) {
        play_sound(SOUND_FIRE);
        shot_depths(me);
        shoot(me, move, -52, 0, 0x3C, DHALSIM_SHOT, DHALSIM_SHOT_HIT);
    }
}

void dhalsim_flame(Object *o)
{
    const Shot *s = shot_of(o);
    Fighter *owner = fighter_of(object(s->owner));
    if (owner->frame >= FLAME_FIRST && owner->frame <= FLAME_LAST) {
        const Flames *flame = flames_at((owner->frame - FLAME_FIRST) / 4);
        if (flame->sprite) {
            uint16_t wide, high;
            if (sprite_size(flame->sprite, &wide, &high)) fatal(0x6C84);        /* Sprite size too big */
            o->x = s->x - (o->facing & TO_LEFT ? 0 : wide);
            o->y = s->y - flame->up;
            o->sprite = flame->sprite;
            return;
        }
    }
    owner->state &= ~ANI_HAS_SHOT;
    obj_free(o);
}

void dhalsim_shot(Object *o) { shot_flies(o, DHALSIM_SHOT_SPRITES, 2); }
void dhalsim_shot_hit(Object *o) { shot_ends(o, 1, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

/* ---- Guile ---- */

void guile_move(Player *me, uint8_t move) { if (move == MOVE_SPECIAL_2 && !has_shot(me)) play_sound(SOUND_SONIC); }

void guile_frame(Player *me, uint8_t move, uint8_t frame)
{
    if (move != MOVE_SPECIAL_2 || frame != 0xC || !can_shoot(me)) return;
    shot_depths(me);
    shoot(me, move, -68, 28, 0x34, GUILE_SHOT, GUILE_SHOT_HIT);
}

void guile_shot(Object *o) { shot_flies(o, GUILE_SHOT_SPRITES, 4); }
void guile_shot_hit(Object *o) { shot_ends(o, 1, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

/* ---- Blanka ---- */

void blanka_move(uint8_t move)
{
    if (move == MOVE_HOLD_1) play_sound(SOUND_BITE);
    else if (move == MOVE_SPECIAL_1) play_sound(SOUND_BUZZ);
}

void blanka_wins(uint8_t action) { if (action == ACT_WINS_ROUND || action == ACT_WINS) play_sound(SOUND_HOWL); }

/* ---- Sagat ---- */

void sagat_move(Player *me, uint8_t move)
{
    if (move < MOVE_SPECIAL_1 || move > MOVE_SPECIAL_3) return;
    if (move != MOVE_SPECIAL_2 && !has_shot(me)) play_sound(SOUND_TIGER);
    said_once = 0;
}

void sagat_frame(Player *me, uint8_t move, uint8_t frame)
{
    if (move == MOVE_SPECIAL_2 && frame == 0x14) {
        if (said_once == 0xFF) return;
        play_sound(SOUND_UCUT);
        said_once = 0xFF;
    } else if ((move == MOVE_SPECIAL_1 || move == MOVE_SPECIAL_3) && frame == 0xC && can_shoot(me)) {
        shot_depths(me);
        shoot(me, move, -84, 44, move == MOVE_SPECIAL_1 ? 0x5C : 0x30, SAGAT_SHOT, SAGAT_SHOT_HIT);     /* high or low */
    }
}

void sagat_shot(Object *o) { shot_flies(o, SAGAT_SHOT_SPRITES, 2); }
void sagat_shot_hit(Object *o) { shot_ends(o, 1, MOVE_SPECIAL_1, MOVE_SPECIAL_2); }

/* ---- Chun Li ---- */

void chun_li_move(uint8_t move) { if (move == MOVE_SPECIAL_2) play_sound(SOUND_BIRD); }

/* a sound for each of her kicks */
void chun_li_frame(Player *me, uint8_t move)
{
    if (move != MOVE_SPECIAL_1) return;
    if (his(me)->pose != 0x5C) said_once_2 = 0;
    else if (said_once_2 != 0xFF) { play_sound(SOUND_SLAP); said_once_2 = 0xFF; }
}

void chun_li_wins(uint8_t action)
{
    if (action == ACT_WINS_ROUND) play_sound(SOUND_GETDAT);
    else if (action == ACT_WINS) play_sound(SOUND_HAHA);
}

/* ---- E. Honda ---- */

void honda_move(uint8_t move)
{
    if (move == MOVE_SPECIAL_2) play_sound(SOUND_SLAP);
    else if (move == MOVE_SPECIAL_1) play_sound(SOUND_QUAKE);
}

void honda_wins(uint8_t action) { if (action == ACT_WINS_ROUND) play_sound(SOUND_QUAKE); }

/* ---- Vega ---- */

void vega_move(uint8_t move) { if (move == MOVE_SPECIAL_1) said_once = 0; }

void vega_frame(uint8_t move, uint8_t frame)
{
    if (move != MOVE_SPECIAL_1 || frame != 0x3C || said_once == 0xFF) return;
    said_once = 0xFF;
    play_sound(SOUND_SCREAM);
}

/* ---- whichever he is ---- */

uint8_t special_move(Player *me, uint8_t move)
{
    switch (his(me)->fighter) {
    case RYU: case KEN: return ryu_move(me, move);
    case DHALSIM: return dhalsim_move(me, move);
    case GUILE: guile_move(me, move); break;
    case BLANKA: blanka_move(move); break;
    case SAGAT: sagat_move(me, move); break;
    case CHUN_LI: chun_li_move(move); break;
    case E_HONDA: honda_move(move); break;
    case VEGA: vega_move(move); break;
    }
    return move;
}

void special_action(Player *me, uint8_t move) { if (his(me)->fighter == DHALSIM) dhalsim_action(me, move); }

void special_frame(Player *me, uint8_t move, uint8_t frame)
{
    switch (his(me)->fighter) {
    case RYU: case KEN: ryu_frame(me, move, frame); break;
    case DHALSIM: dhalsim_frame(me, move, frame); break;
    case GUILE: guile_frame(me, move, frame); break;
    case SAGAT: sagat_frame(me, move, frame); break;
    case CHUN_LI: chun_li_frame(me, move); break;
    case VEGA: vega_frame(move, frame); break;
    }
}

void special_wins(Player *me, uint8_t action)
{
    switch (his(me)->fighter) {
    case BLANKA: blanka_wins(action); break;
    case CHUN_LI: chun_li_wins(action); break;
    case E_HONDA: honda_wins(action); break;
    }
}
