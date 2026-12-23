/* ani.c - the animations of the fighters: how each frame moves them, and the parts they are drawn with.
 *
 * The files are resources. An animation has its first frame's offset, a byte of flags (KIND_), and the pose that hurts
 * when it is a throw. A frame is 4 bytes, and pose FFh ends them. A pose has two sprites and four boxes */
#include "memory.h"
#include "fight_own.h"

enum { KIND_STATE = 3, KIND_ENDS = 4, KIND_REPEATS = 8, KIND_STAYS = 0x10, KIND_ATTACKS = 0x20,
       KIND_LEAPS = 0x40, KIND_FREE = 0x80 };
enum { FRAME_FLIP_X = OBJ_FLIP_X, FRAME_FLIP_Y = OBJ_FLIP_Y };
typedef struct { uint8_t pose; int8_t x, y; uint8_t flags; } Frame;
#define POSE_SIZE 42

/* by fighter */
#define hold_push(f) V16(0x296 + (f))   /* how far his second hold throws the other back */
#define jump_rise(f) ((int16_t)V16(0x2AE + (f)))
#define jump_speed(f) V16(0x2C6 + (f))

/* the car's roof is a floor too, 48 up */
enum { ROOF_LEFT = 123, ROOF_RIGHT = 251, ROOF = 152 };

static uint16_t animations_open(const Object *o) { return res_open(fighter_animations(fighter_of(o)->fighter)); }
static void animations_close(const Object *o) { res_close(fighter_animations(fighter_of(o)->fighter)); }
static Frame frame_at(uint16_t seg, uint16_t at)
{
    return (Frame){ M8(seg, at), M8(seg, at + 1), M8(seg, at + 2), M8(seg, at + 3) };
}

/* ---- which way he faces ---- */

/* On the same spot it is the opposite way to the other */
void face_other(Player *me)
{
    const Player *him = other_of(me);
    Object *o = object_of(me);
    const int to_left = me->x == him->x ? !(object_of(him)->facing & TO_LEFT) : me->x < him->x;
    o->facing = (o->facing & ~TO_LEFT) | (to_left ? TO_LEFT : 0);
}

/* not in the air */
void face_other_unless_2(Player *me) { if (state_of(me) != IN_AIR) face_other(me); }

/* ---- pushed and thrown ---- */

/* Does moving by that take him through the floor? Then f->floor is where he lands */
int floor_reached(Player *me, int16_t by_x, int16_t by_y)
{
    Fighter *f = his(me);
    const int16_t x = me->x + by_x, y = me->y + by_y;
    int16_t floor = FLOOR;
    if (stage == CARS && !IS_SPECIAL(f->move)) {
        if (f->speed_y < 0) return 0;
        if (x >= ROOF_LEFT && x < ROOF_RIGHT) floor = ROOF;
    }
    if (y <= floor) return 0;
    f->floor = floor;
    return 1;
}

static void set_rise(Fighter *f, int16_t speed)
{
    f->speed_y = speed * 0x10000;
    f->rise = speed * 8;
}

static void set_speed_x(Fighter *f, int16_t speed) { f->speed_x = speed * 0x10000 | (f->speed_x & 0xFFFF); }

/* Along the ground. How far depends on the other's fighter and move. Returns the speed */
int16_t push_back(Player *me)
{
    const Fighter *him = his(other_of(me));
    Fighter *f = his(me);
    int16_t speed = him->move == MOVE_HOLD_2 ? hold_push(him->fighter) : 18;
    if (!(object_of(me)->facing & TO_LEFT)) speed = -speed;
    f->state |= ANI_FLIES;
    set_speed_x(f, speed);
    f->frame_way = 0;
    set_rise(f, 0);
    me->flags &= ~P_WAS_HIT;
    return speed;
}

/* he knocks the other off his feet */
void knock_down(Player *me)
{
    Player *him = other_of(me);
    Fighter *f = his(him);
    him->flags2 &= ~P2_HURT_AFTER;
    me->flags2 &= ~P2_FALLS;
    f->action = 0xF8;
    f->sub = 0;
    f->state = (f->state & ~ANI_ENDED) | ANI_FLIES;
    f->move = MOVE_HURT;
    f->frame = 0x1C;
    f->frame_way = -4;
    set_speed_x(f, object_of(him)->facing & TO_LEFT ? -12 : 12);
    set_rise(f, -16);
}

/* ---- the frames ---- */

/* of a throw: the pose at which the other is hurt */
uint8_t ani_hurt_pose(const Object *o)
{
    const uint16_t seg = animations_open(o);
    const uint8_t pose = M8(seg, fighter_of(o)->animation + 3);
    animations_close(o);
    return pose;
}

/* the flags of the animation */
uint8_t ani_kind(const Object *o)
{
    const uint16_t seg = animations_open(o);
    const uint8_t kind = M8(seg, fighter_of(o)->animation + 2);
    if (!kind) fatal(0x0C50);           /* Zero flags - have a look at DI */
    animations_close(o);
    return kind;
}

static void flip(Object *o, uint8_t flags)
{
    const uint8_t across = o->facing ^ (flags & FRAME_FLIP_X);
    o->flags = (o->flags & ~(OBJ_FLIP_X | OBJ_FLIP_Y)) | (flags & FRAME_FLIP_Y) | across;
}

/* The frame he is in: its movement and its pose */
uint8_t ani_frame(Player *me, int16_t *by_x, int16_t *by_y)
{
    Object *o = object_of(me);
    Fighter *f = fighter_of(o);
    const uint16_t seg = animations_open(o);
    const Frame frame = frame_at(seg, M16(seg, f->animation) + f->frame);
    const uint8_t kind = M8(seg, f->animation + 2);
    me->flags = (me->flags & ~P_ATTACKS) | (kind & KIND_ATTACKS);
    f->state = (f->state & ~ANI_FREE) | (kind & KIND_FREE ? ANI_FREE : 0);
    flip(o, frame.flags);
    animations_close(o);
    *by_x = frame.x;
    *by_y = frame.y;
    return frame.pose;
}

/* the same, and it goes on to the next */
void ani_move(Object *o, int16_t *by_x, int16_t *by_y)
{
    Fighter *f = fighter_of(o);
    const uint16_t seg = animations_open(o), first = M16(seg, f->animation);
    const uint8_t kind = M8(seg, f->animation + 2);
    uint16_t at = first + f->frame;
    const Frame frame = frame_at(seg, at);
    if (frame.pose == 0xFF) fatal(f->frame ? 0x0B01 : 0x0AFB);
    at += 4;
    if (M8(seg, at) == 0xFF) {
        if (kind & KIND_ENDS) { f->state |= ANI_ENDED; at = first; }
        if (kind & KIND_REPEATS) at = first;
        if (kind & KIND_STAYS) { f->state |= ANI_ENDED; at -= 4; }
    }
    flip(o, frame.flags);
    f->frame = at - first;
    f->pose = frame.pose;
    animations_close(o);
    *by_x = frame.x;
    *by_y = frame.y;
}

/* ---- the parts of a fighter: two sprites and a shadow ---- */
typedef struct { uint16_t sprite, x, y, x_flipped; } PosePart;
static PosePart pose_part(uint16_t seg, uint16_t at)
{
    return (PosePart){ M16(seg, at), M16(seg, at + 2), M16(seg, at + 4), M16(seg, at + 6) };
}

static uint16_t sprite_high(uint16_t sprite)
{
    uint16_t wide, high;
    sprite_size(sprite, &wide, &high);
    return high;
}

/* show the first or second sprite of the fighter it goes with. Returns it */
uint16_t part_show(Object *o, int second)
{
    const Object *whole = object(o->on);
    const Fighter *f = fighter_of(whole);
    o->depth = whole->depth;
    if (f->pose >= 200) fatal(0x09E7);  /* Illegal frame ID */
    const uint16_t poses = fighter_poses(f->fighter), seg = res_open(poses), pose = f->pose * POSE_SIZE;
    const PosePart first = pose_part(seg, pose), other = pose_part(seg, pose + 8), part = second ? other : first;
    const uint16_t beyond = second ? M16(seg, pose + 16) : other.sprite;        /* the second looks at what is after it */
    o->flags = (o->flags & ~(OBJ_FLIP_X | OBJ_FLIP_Y | OBJ_SHOWN)) | (whole->flags & (OBJ_FLIP_X | OBJ_FLIP_Y));
    o->y = part.y;
    if (part.sprite != SPR_BLANKSPR && beyond != SPR_BLANKSPR && o->flags & OBJ_FLIP_Y) {
        o->y = 16 - sprite_high(first.sprite);
        if (second) o->y = 16 + first.y - other.y - sprite_high(other.sprite);
    }
    o->x = o->flags & OBJ_FLIP_X ? part.x_flipped : part.x;
    if (part.sprite != SPR_BLANKSPR && !(whole->flags & OBJ_ASLEEP)) {
        o->sprite = part.sprite;
        o->flags |= OBJ_SHOWN;
    }
    res_close(poses);
    return part.sprite;
}

void part_shadow(Object *o)
{
    const Object *whole = object(o->on);
    o->flags &= ~OBJ_SHOWN;
    if (whole->flags & OBJ_ASLEEP) return;
    o->x = -38;
    o->y = FLOOR + 8 + back_scroll_y - whole->y;
    o->flags |= OBJ_SHOWN;
}

/* ---- where he can go ---- */

/* on the car, and at its sides */
static void car_limits(Player *me, int16_t *by_x, int16_t *by_y)
{
    const Fighter *f = his(me);
    const int16_t x = me->x + *by_x, y = me->y + *by_y;
    const int on_roof = x >= ROOF_LEFT && x < ROOF_RIGHT;
    if (IS_SPECIAL(f->move)) {
        if (y <= ROOF) return;
    } else if (f->steps) {
        car_reset(0);
        return;
    } else if (y != FLOOR) {
        if (y != ROOF && y != ROOF + 1) return;
        car_reset(3);
        if (on_roof) return;
        *by_y = FLOOR - ROOF;           /* he steps off it */
        car_reset(0);
        return;
    }
    if (*by_x > 0 && on_roof) *by_x = me->x - ROOF_LEFT;
    else if (*by_x < 0 && x > ROOF_LEFT && x <= ROOF_RIGHT) *by_x = me->x - ROOF_RIGHT;
}

/* Keep his movement inside the stage, and scroll it. In a corner it is the other who is pushed */
void move_limits(Player *me, int16_t *by_x, int16_t *by_y)
{
    enum { EDGE_LEFT = 48, EDGE_RIGHT = 272 };
    Player *him = other_of(me);
    if (stage == CARS) car_limits(me, by_x, by_y);
    const int16_t wanted = *by_x;
    int16_t camera = camera_moved == 0xFF ? camera_next : camera_x;
    const int16_t from = me->x - camera, to = from + wanted;
    const int can_push = his(me)->action <= ACTION(ACT_HURT_IN_AIR) || me->flags2 & P2_THROWN;
    if (to < EDGE_LEFT) {
        if (him->flags & P_AT_RIGHT) *by_x = EDGE_LEFT - from;
        else if (!camera) {
            *by_x = EDGE_LEFT - from;
            if (can_push) him->x += *by_x - wanted;
        } else {
            camera += to - EDGE_LEFT;
            if (camera < 0) { *by_x -= camera; camera = 0; }
        }
    } else if (to > EDGE_RIGHT) {
        if (him->flags & P_AT_LEFT) *by_x = EDGE_RIGHT - from;
        else {
            camera += to - EDGE_RIGHT;
            if (camera > (int16_t)camera_max) {
                *by_x -= camera - camera_max;
                camera = camera_max;
                if (can_push) him->x += *by_x - wanted;
            }
        }
    }
    if ((uint16_t)camera != camera_x) { camera_next = camera; camera_moved = 0xFF; }
}

/* ---- a fighter's frame ---- */

static void hurts(Player *by, Player *hit)
{
    damage(by, hit);
    score_hit(by, hit);
}

static void begin_jump(Player *me)
{
    const Object *o = object_of(me);
    Fighter *f = fighter_of(o);
    const int left = o->facing & TO_LEFT;
    int16_t speed = 0;
    int back = 0;
    if (f->move == MOVE_JUMP_LEFT) { speed = -jump_speed(f->fighter); back = left; }
    else if (f->move == MOVE_JUMP_RIGHT) { speed = jump_speed(f->fighter); back = !left; }
    f->state |= ANI_FLIES;
    set_speed_x(f, speed);
    f->frame = back ? 0x1C : 0;         /* a jump back is shown last frame first */
    f->frame_way = back ? -4 : 4;
    set_rise(f, jump_rise(f->fighter));
}

static void new_action(Player *me, uint8_t action)
{
    const Object *o = object_of(me);
    Fighter *f = fighter_of(o);
    special_action(me, f->move);
    f->state = (f->state | ANI_NEW) & ~(ANI_FREE | ANI_ENDED);
    f->animation = action;
    f->frame = 0;
    me->flags &= ~P_ATTACKS;
    me->flags2 = (me->flags2 & ~P2_LANDED) | (action < ACTION(3) ? P2_LANDED : 0);
    const uint8_t kind = ani_kind(o);
    if (kind & KIND_ATTACKS) me->flags |= P_ATTACKS;
    if (kind & KIND_FREE) f->state |= ANI_FREE;
    if (IS_JUMP(f->move)) begin_jump(me);
    else if (f->move >= MOVE_AIR_FIRST && f->move <= MOVE_AIR_LAST) f->frame_way = 4;
    else {
        f->steps = 0;
        f->floor = me->y;
    }
}

/* in the air */
static void step_flight(Player *me, int16_t *by_x, int16_t *by_y)
{
    Fighter *f = his(me);
    f->pose = ani_frame(me, by_x, by_y);
    f->speed_y += 0x38000;              /* he falls faster */
    if (f->frame_way) {                 /* the frame is by how fast he goes up or down */
        const int16_t sum = f->rise + (int16_t)((f->speed_y >> 13) * 8), twice = f->rise * 2;
        uint16_t n = 4 - (twice ? sum / twice : 0);
        if (n > 7) n = 7;
        if (f->frame_way != 4) n = 7 - n;
        f->frame = n * 4;
    }
    *by_y = f->speed_y >> 16;
    *by_x = f->speed_x >> 16;
    if (!floor_reached(me, *by_x, *by_y)) return;
    f->state &= ~ANI_FLIES;
    if (f->frame_way) {
        me->flags = (me->flags & ~P_STATE) | STANDS;
        f->state |= ANI_ENDED;
    } else {
        me->flags2 |= P2_LANDED;
        play_sound(SOUND_BLOCK);
        hurts(other_of(me), me);
    }
    *by_y = f->floor - me->y;
    f->steps = 0;
}

/* Some animations say which way they move: 2 is always, by the lowest bit. If not it is away from where he faces */
static int16_t turned(const Player *me, int16_t by_x, uint8_t way)
{
    const int turn = way & 2 ? way & 1 : object_of(me)->facing & TO_LEFT;
    return turn ? -by_x : by_x;
}

/* A leap whose length is in the animation, done in up to 32 steps a frame. 0: it did not begin */
static int step_leap(Player *me, uint8_t way, int16_t *by_x, int16_t *by_y)
{
    Object *o = object_of(me);
    Fighter *f = fighter_of(o);
    if (!f->steps) {
        me->y = f->floor;
        ani_move(o, by_x, by_y);
        *by_x = turned(me, *by_x, way);
        const Steps s = gfx_line_steps(0, 0, *by_x, *by_y);
        f->speed_x = s.x;
        f->speed_y = s.y;
        f->steps = s.count;
        f->floor = *by_y + me->y;
        if (!f->steps) return 0;
    }
    uint32_t x = me->part_x, y = me->part_y;
    for (int n = 32; n; n--) {
        x += f->speed_x;
        y += f->speed_y;
        *by_x = x >> 16;
        *by_y = y >> 16;
        if (!f->steps) break;
        if (floor_reached(me, *by_x, *by_y)) {
            f->steps = 0;
            *by_y = f->floor - me->y;
            break;
        }
        f->steps--;
    }
    me->part_x = x;
    me->part_y = y;
    return 1;
}

/* he is thrown: he goes where the other takes him */
static void step_carried(Player *me)
{
    const Player *him = other_of(me);
    const Fighter *thrower = his(him);
    Fighter *f = his(me);
    int16_t x, y;
    if (thrower->frame != f->frame) {
        f->frame = thrower->frame - 4;
        ani_move(object_of(me), &x, &y);
        f->speed_x += x * 0x10000;
        f->speed_y += y * 0x10000;
    }
    x = f->speed_x >> 16;
    me->x = him->x + (object_of(him)->facing & TO_LEFT ? -x : x);
    me->y = him->y + (f->speed_y >> 16);
}

/* how many frames each frame of an animation stays: less for walking, and more while he holds the other */
static uint8_t frame_stays(const Player *me)
{
    const Player *him = other_of(me);
    const uint8_t action = his(me)->action;
    int wait = !(him->flags2 & P2_THROWN) ? 0 : him->flags2 & P2_FALLS ? 2 : 1;
    if (action != ACTION(ACT_STAND)) wait -= action == ACTION(ACT_WALK) ? 2 : 1;
    return wait < 0 ? 0 : wait;
}

/* the frame is over */
static void step_end(Player *me)
{
    Player *him = other_of(me);
    Fighter *f = his(me);
    if (!(f->state & ANI_ENDED) || f->steps) return;
    f->state &= ~ANI_NEW;
    if (me->flags2 & P2_LANDED) me->wait = me->block_wait = 0;
    if (him->flags2 & P2_HURT_AFTER) {
        if (him->flags2 & P2_CARRIED) {
            play_sound(SOUND_CHUCK);
            hurts(me, him);
            him->flags2 &= ~P2_CARRIED;
        }
        him->flags2 &= ~P2_THROWN;
        if (him->flags2 & P2_FALLS) knock_down(me);
    }
    if (me->stun_next) { me->stun += me->stun_next; me->stun_next = 0; }
    else if (f->move != MOVE_HURT) ai_set_wait(me, f->move);
}

/* move him, unless he stays where he is */
static void move(Player *me, int16_t by_x, int16_t by_y)
{
    if (me->flags & P_REVERSED) { by_x = -by_x; me->flags &= ~P_REVERSED; }
    move_limits(me, &by_x, &by_y);
    me->x += by_x;
    me->y += by_y;
}

/* the same when he was pushed: by how much is in `push` */
static void move_pushed(Player *me, int16_t by_y)
{
    me->flags &= ~P_PUSHED;
    move(me, turned(me, me->push, 0), by_y);
}

/* On the ground, by the animation. 0: he stands still for some frames, and nothing else happens */
static int step_ground(Player *me, uint8_t way)
{
    Player *him = other_of(me);
    Object *o = object_of(me);
    Fighter *f = fighter_of(o);
    const Fighter *thrower = his(him);
    int16_t x, y;
    if (!(me->flags2 & P2_THROWN)) {
        if (me->freeze) { me->freeze--; return 0; }
    } else if (!(me->flags2 & P2_HURT_AFTER) && !(f->state & ANI_FLIES)) {
        if (f->frame == (thrower->fighter == KEN && thrower->move == MOVE_HOLD_2 ? 0x24 : 0x20)) {      /* let go */
            way = push_back(me);
            him->flags &= ~P_ATTACKS;
            me->flags2 &= ~P2_THROWN;
        }
    }
    me->freeze = frame_stays(me);
    f->steps = 0;
    if (me->flags2 & P2_THROWN) {       /* he goes with the frames of the other */
        if (thrower->frame == f->frame) return 1;
        f->frame = thrower->frame - 4;
        ani_move(o, &x, &y);
        move(me, turned(me, x, 0), y);
        return 1;
    }
    ani_move(o, &x, &y);
    if (him->flags2 & P2_THROWN) {
        way = ani_hurt_pose(o);
        if (way == f->pose) hurts(me, him);
    }
    if (me->flags & P_PUSHED) move_pushed(me, y);
    else move(me, turned(me, x, way), y);
    return 1;
}

/* He goes on with the action, or begins it, and moves */
void ani_step(Player *me, uint8_t action, uint8_t sub)
{
    const Object *o = object_of(me);
    Fighter *f = fighter_of(o);
    int16_t x, y;
    if (action != f->old_action) new_action(me, action);
    special_frame(me, f->move, f->frame);
    const uint8_t kind = ani_kind(o);
    f->state = (f->state & ~P_STATE) | (kind & KIND_STATE);
    me->flags = (me->flags & ~P_STATE) | (kind & KIND_STATE);

    if (f->state & ANI_FLIES) {
        step_flight(me, &x, &y);
        if (me->flags & P_PUSHED) move_pushed(me, y); else move(me, x, y);
    } else if (me->flags2 & P2_CARRIED) step_carried(me);
    else if (kind & KIND_LEAPS) {
        if (step_leap(me, sub, &x, &y)) {
            if (me->flags & P_PUSHED) move_pushed(me, y); else move(me, x, y);
        }
    } else if (!step_ground(me, sub)) return;
    step_end(me);
}
