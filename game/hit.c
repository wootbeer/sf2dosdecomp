/* hit.c - who hits whom: boxes that touch. Also the marks that hits leave, and things that break into pieces.
 *
 * A fighter has four boxes, from the pose he is in. The one to hit with is tried against the others of his opponent */
#include "memory.h"
#include "fight_own.h"
#include "gme.h"

#define HIT_FILES 0x1568                /* resources: the stars */
#define boxes_of(player) ((Box *)&V8((player) ? 0x15D8 : 0x15B0))
#define shot_box ((Box *)&V8(0x15A6))
#define hitters ((Hitter *)&V8(0x1576)) /* player 1, player 2, and player 1 again */

/* the sizes of the four boxes hit_player_boxes makes */
typedef struct __attribute__((packed, may_alias)) { uint8_t n, unused; uint16_t wide, high; } Size;
#define sizes ((Size *)&V8(0x1600))
/* the 16 sizes there are */
#define size_wide(n) V8(0x1618 + (n) * 2)
#define size_high(n) V8(0x1619 + (n) * 2)

#define hit_sound(move) V8(0x1638 + (move))     /* FFh: none */
#define star_sprite(i) V16(0x1554 + (i) * 2)
#define dizzy_star_sprite(i) V16(0x1560 + (i))  /* i: 0, 2, 4 or 6 */
#define head_height(f) V16(0x158E + (f))
#define player_1_first V8(0x1685)       /* FFh: for him the hits are looked for first */
#define object_drawn(i) object(V16(DRAW_LIST + (i) * 2))
/* the routines of objects */
#define HIT_STAR_RUN 0x26F9
#define PIECE_FALLS 0x2970
#define DIZZY_STARS_RUN 0x29AB

enum { PUSH = 24 };                     /* how far who can't stay is pushed */

void hit_load(void) { res_load_list(HIT_FILES); }

/* ---- what touches what ---- */

/* Does this box touch one of the four? */
Box *hit_boxes(int16_t x, int16_t y, uint16_t wide, uint16_t high, Box *boxes, int which)
{
    const int16_t right = x + wide, bottom = y + high;
    for (int i = 0; i < BOXES; i++) {
        Box *b = &boxes[i];
        if (!(which >> i & 1) || b->used != 0xFF) continue;
        if (x <= b->right && y <= b->bottom && right >= b->left && bottom >= b->top) return b;
    }
    return NULL;
}

static Box *box_touches(const Box *b, Box *boxes, int which)
{
    return hit_boxes(b->left, b->top, b->right - b->left, b->bottom - b->top, boxes, which);
}

static int16_t middle(int16_t a, int16_t b) { return (uint16_t)(a + b) >> 1; }

/* does this circle touch the middle of one? */
Box *hit_circle(int16_t x, int16_t y, int16_t radius, Box *boxes, int which)
{
    const int16_t most = radius * radius;
    for (int i = 0; i < BOXES; i++) {
        Box *b = &boxes[i];
        if (!(which >> i & 1) || b->used != 0xFF) continue;
        const int16_t across = x - middle(b->left, b->right), down = y - middle(b->top, b->bottom);
        int16_t apart = (uint32_t)across * across + (uint32_t)down * down;
        if (apart < 0) apart = -apart;
        if (apart <= most) return b;
    }
    return NULL;
}

/* Is the point inside the shape: a count, and that many corners? */
int hit_shape(uint16_t shape, uint16_t x, uint16_t y)
{
    const int n = V16(shape);
    uint16_t from = shape + 2 + (n - 1) * 4;
    for (int i = 0; i < n; i++) {
        const uint16_t to = shape + 2 + i * 4;
        const int16_t across = V16(from) - x, down = V16(from + 2) - y;
        const int16_t wide = V16(to) - V16(from), high = V16(to + 2) - V16(from + 2);
        if ((int32_t)((uint32_t)(across * high) - (uint32_t)(down * wide)) < 0) return 0;
        from = to;
    }
    return 1;
}

/* where the object is, from its own or another's place */
void obj_position(const Object *o, int16_t *x, int16_t *y)
{
    *x = o->x;
    *y = o->y;
    if (!(o->flags & OBJ_RELATIVE)) return;
    const Object *on = object(o->on);
    *x += on->x + on->off_x;
    *y += on->y + on->off_y;
}

/* does the object touch one of the boxes? */
static Box *obj_touches(const Object *o, Box *boxes, int which)
{
    int16_t x, y;
    uint16_t wide, high;
    sprite_size(o->sprite, &wide, &high);
    obj_position(o, &x, &y);
    if (shot_of(o)->hit & HIT_ROUND) return hit_circle(x + wide / 2, y + high / 2, wide / 2, boxes, which);
    return hit_boxes(x, y, wide, high, boxes, which);
}

/* ---- the boxes of a player ---- */

/* as he is now */
void hit_player_boxes(const Player *p, Box *boxes)
{
    enum { POSE_SIZE = 42, POSE_BOXES = 0x10, POSE_SIZES = 0x28, NO_BOX = 0xFFF8 };
    if (p->flags & P_ABSENT) {
        for (int i = 0; i < BOXES; i++) boxes[i].used = 0;
        return;
    }
    const Object *o = object_of(p);
    const Fighter *f = fighter_of(o);
    const uint16_t poses = fighter_poses(f->fighter), seg = res_open(poses), pose = f->pose * POSE_SIZE;
    const uint16_t four = M8(seg, pose + POSE_SIZES) << 8 | M8(seg, pose + POSE_SIZES + 1);     /* 4 bits for each */
    for (int i = 0; i < BOXES; i++) {
        sizes[i].n = four >> (12 - i * 4) & 0xF;
        sizes[i].wide = size_wide(sizes[i].n);
        sizes[i].high = size_high(sizes[i].n);
    }
    for (int i = 0; i < BOXES; i++) {
        Box *b = &boxes[i];
        const uint16_t at = pose + POSE_BOXES + i * 6;
        const uint16_t x = M16(seg, at), y = M16(seg, at + 2), x_to_left = M16(seg, at + 4);
        b->used = 0;
        if (x == NO_BOX || y == NO_BOX || x_to_left == NO_BOX) continue;
        b->used = 0xFF;
        b->left = o->x + (o->facing & TO_LEFT ? x_to_left : x) - 4;
        b->right = b->left + sizes[i].wide + 4;
        b->top = o->y + y - 4;
        b->bottom = b->top + sizes[i].high + 4;
        b->size = sizes[i].n;
    }
    res_close(poses);
}

/* ---- the mark of a hit ---- */

/* a star in the middle of the box (_hitInitAStar) */
void hit_star(const Box *box)
{
    Object *o = obj_add(HIT_STAR_RUN);
    if (!o) fatal(0x26D3);              /* Out of sprites */
    o->x = middle(box->left, box->right) - 8;
    o->y = middle(box->top, box->bottom) - 8;
    o->depth = 0;
    o->colours = 0;
    o->flags |= OBJ_SHOWN | OBJ_SMALL;
    o->own[0] = 6;                      /* frames left */
}

void hit_star_run(Object *o)
{
    if (!--o->own[0]) obj_free(o);
    else o->sprite = star_sprite(o->own[0]);
}

/* ---- the car: a shape for each of its parts ---- */
#define CAR_SHAPE 0x3624                /* the one that is tested, where the car is */
#define tested ((u16a *)&V16(0x3650))       /* the box that is tested against it: x, y, wide, high */
#define part_shape(part) V16(0x356C + (part) * 2)       /* a count and that many corners */
#define part_shake(part) V16(0x365C + (part) * 2)       /* how the car shakes when it is hit there */
#define part_strength(part) V8(CAR_STRENGTH + (part) * 2)
#define part_strength_left(part) V8(CAR_STRENGTH + (part) * 2 + 1)
#define next_damage(part) V8(0x3696 + (uint8_t)((part) + car_damage * 8))       /* the picture when it breaks */
#define parts_left(damage) V8(0x3716 + (damage))
enum { CAR_PARTS = 8 };

void car_reset(uint8_t step)
{
    car_shake_step = step;
    car_shake = CAR_SHAKE_NONE;
}

/* is a corner of the tested box in this part of the car? */
static int part_is_hit(int part)
{
    const uint16_t shape = part_shape(part), corners = V16(shape);
    const uint16_t x = tested[0], y = tested[1], right = x + tested[2], bottom = y + tested[3];
    V16(CAR_SHAPE) = corners;
    for (int i = 0; i < corners; i++) {
        V16(CAR_SHAPE + 2 + i * 4) = V16(shape + 2 + i * 4) + car_x;
        V16(CAR_SHAPE + 4 + i * 4) = V16(shape + 4 + i * 4) + car_y;
    }
    return hit_shape(CAR_SHAPE, x, y) || hit_shape(CAR_SHAPE, right, y)
        || hit_shape(CAR_SHAPE, right, bottom) || hit_shape(CAR_SHAPE, x, bottom);
}

/* Does this box hit the car? Then that part is damaged */
int hit_car(uint16_t x, uint16_t y, uint16_t wide, uint16_t high)
{
    if (stage != CARS || car_damage == CAR_WRECKED) return 0;
    tested[0] = x;
    tested[1] = y;
    tested[2] = wide;
    tested[3] = high;
    for (int part = 0; part < CAR_PARTS; part++) {
        if (!(car_parts & 0x80 >> part) || !part_is_hit(part)) continue;
        bonus_points += 100;
        play_sound(SOUND_PUNCH);
        car_shake = part_shake(part);
        car_shakes = 0xFE;
        if (!--part_strength_left(part)) {      /* it breaks */
            part_strength_left(part) = part_strength(part);
            car_damage = next_damage(part);
            car_parts = parts_left(car_damage);
        }
        return 1;
    }
    return 0;
}

static int box_hits_car(const Box *b) { return hit_car(b->left, b->top, b->right - b->left, b->bottom - b->top); }

/* ---- one player, and what he hits or is hit by. h[0] is him and h[1] the other ---- */
#define h_player(h) ((Player *)&V8((h).player))
#define h_boxes(h) ((Box *)&V8((h).boxes))
#define h_object(h) object((h).obj)

static int is_used_up(const Object *o) { return shot_of(o)->hit & HIT_USED_UP; }

/* the object has hit something: its routine for that runs from now */
static void use_up(Object *o, uint8_t how)
{
    Shot *s = shot_of(o);
    o->run = s->hit_run;
    s->step = 0;
    s->hit |= how;
}

/* He hits the car. Once for each action, but special moves can hit again */
int hit_player_car(const Hitter *h)
{
    Fighter *f = fighter_of(h_object(h[0]));
    const Box *attack = h_boxes(h[0]) + BOX_ATTACK;
    if (!IS_SPECIAL(f->move) && f->action == f->hit_action) return 0;
    f->hit_action = 0xFF;
    if (attack->used != 0xFF || !box_hits_car(attack)) return 0;
    hit_star(attack);
    f->hit_action = f->action;
    return 1;
}

/* he hits an object that can break */
int hit_player_things(const Hitter *h)
{
    for (int i = 0; i < draw_count; i++) {
        Object *o = object_drawn(i);
        if (!(o->flags & OBJ_CAN_BREAK) || is_used_up(o)) continue;
        const Box *box = obj_touches(o, h_boxes(h[0]), TRY_ATTACK);
        if (!box) continue;
        hit_star(box);
        use_up(o, HIT_BREAKS | HIT_USED_UP);
        return 1;
    }
    return 0;
}

/* Some fighters' special moves decide otherwise when they are hit. `shot`: it is by a shot, and `by` is not who shot */
int hit_rule(const Player *hit, const Player *by, int shot)
{
    const Fighter *f = his(hit);
    switch (f->fighter) {
    case CHUN_LI:                       /* only from below */
        return f->move == MOVE_SPECIAL_2 && !shot && state_of(by) != CROUCHES ? RULE_MISSES : RULE_HITS;
    case ZANGIEF:
        return f->move == MOVE_SPECIAL_1 && state_of(by) != CROUCHES ? RULE_MISSES : RULE_HITS;
    case BLANKA:                        /* the one who attacks is hurt */
        return f->move == MOVE_SPECIAL_1 ? RULE_HITS_BACK : RULE_HITS;
    case VEGA:                          /* not in its first frames */
        return f->move == MOVE_SPECIAL_1 && f->frame < 0x3C ? RULE_MISSES : RULE_HITS;
    case M_BISON:                       /* only by another special move */
        return f->move == MOVE_SPECIAL_1 && !IS_SPECIAL(his(by)->move) ? RULE_MISSES : RULE_HITS;
    }
    return RULE_HITS;
}

/* Ryu and Ken's spinning kick goes through Guile's shots */
static int goes_through(const Fighter *f, const Object *shot)
{
    const Fighter *owner = fighter_of(object(shot_of(shot)->owner));
    return owner->fighter == GUILE && (f->fighter == KEN || f->fighter == RYU) && f->move == MOVE_SPECIAL_1;
}

/* a shot hits him, or something else that can hurt */
int hit_player_shots(const Hitter *h)
{
    Player *me = h_player(h[0]);
    const Fighter *f = fighter_of(h_object(h[0]));
    for (int i = 0; i < draw_count; i++) {
        Object *o = object_drawn(i);
        if (!(o->flags & OBJ_CAN_HURT) || is_used_up(o)) continue;
        const Box *box = obj_touches(o, h_boxes(h[0]), TRY_BODY);
        if (!box) continue;
        if (o->flags & OBJ_IS_SHOT) {
            if ((shot_of(o)->hit & HIT_PLAYER) == f->player || goes_through(f, o)) continue;
            if (hit_rule(me, me, 1) == RULE_MISSES) return 1;
            me->hit_by = shot_of(o)->move;
            me->flags |= P_SHOT;
        }
        hit_star(box);
        if (o->flags & OBJ_BURNS) me->flags2 |= P2_BURNT;
        me->flags |= P_WAS_HIT;
        use_up(o, HIT_USED_UP);
        o->flags &= ~OBJ_CAN_HURT;
        return 1;
    }
    return 0;
}

static int at_end(const Player *p) { return p->flags2 & (P2_END_LEFT | P2_END_RIGHT); }

static void push(Player *p)
{
    p->push = PUSH;
    p->flags |= P_PUSHED;
}

/* do they stand too close, or push each other? */
void hit_players_touch(const Hitter *h)
{
    const Box *mine = h_boxes(h[0]);
    Box *theirs = h_boxes(h[1]);
    if (box_touches(&mine[BOX_BODY], theirs, TRY_BODY) || box_touches(&mine[BOX_BODY_2], theirs, TRY_BODY))
        bodies_touch = 0xFF;
    if (mine[BOX_LAST].used != 0xFF || !box_touches(&mine[BOX_LAST], theirs, TRY_LAST)) return;
    push(at_end(h_player(h[1])) ? h_player(h[0]) : h_player(h[1]));
}

/* he hits the other, if a rule does not say otherwise */
static void hit_other(const Hitter *h)
{
    Player *by = h_player(h[0]), *hit = h_player(h[1]);
    const int rule = hit_rule(hit, by, 0);
    if (rule == RULE_MISSES) return;
    if (rule == RULE_HITS_BACK) { Player *p = by; by = hit; hit = p; }
    hit_star(h_boxes(h[1]));
    if (at_end(hit)) push(by);          /* he can't go back, so the one who hits does */
    else by->flags |= P_REVERSED;
    by->flags |= P_HAS_HIT;
    hit->flags |= P_WAS_HIT;
    hit->hit_by = his(by)->move;
    if (hit_sound(hit->hit_by) != 0xFF) play_sound(hit_sound(hit->hit_by));
}

/* does his attack touch the other? For some the last box attacks too */
static int attack_touches(const Hitter *h)
{
    const Box *mine = h_boxes(h[0]);
    if (h_object(h[1])->flags & OBJ_ASLEEP || mine[BOX_ATTACK].used != 0xFF) return 0;
    if (box_touches(&mine[BOX_ATTACK], h_boxes(h[1]), TRY_BODY)) return 1;
    return mine[BOX_LAST].size == 0xF && mine[BOX_LAST].used == 0xFF
        && box_touches(&mine[BOX_LAST], h_boxes(h[1]), TRY_BODY);
}

void hit_player(const Hitter *h)
{
    const Player *me = h_player(h[0]), *him = h_player(h[1]);
    if (h_object(h[0])->flags & OBJ_ASLEEP || him->flags2 & P2_THROWN) return;
    if (me->flags & P_WAS_HIT) { hit_players_touch(h); return; }
    if (me->flags2 & P2_THROWN) return;
    if (me->flags & P_ATTACKS) {
        if (hit_player_car(h)) return;
        if (!(me->flags & P_HAS_HIT)) {
            if (attack_touches(h)) { hit_other(h); return; }
            if (hit_player_things(h)) return;
        }
    }
    if (!hit_player_shots(h)) hit_players_touch(h);
}

/* ---- shots, against the car, each other and what can break ---- */

static void make_shot_box(const Object *o)
{
    Box *b = shot_box;
    int16_t x, y;
    uint16_t wide, high;
    sprite_size(o->sprite, &wide, &high);
    obj_position(o, &x, &y);
    b->left = x;
    b->top = y;
    b->right = x + wide;
    b->bottom = y + high;
    b->used = 0xFF;
}

static int shot_can_hit(const Object *o)
{
    return o->flags & OBJ_IS_SHOT || (o->flags & OBJ_SHOWN && !(o->flags & OBJ_RELATIVE) && o->flags & OBJ_CAN_BREAK);
}

void hit_shots(void)
{
    enum { ONLY_FIRST = 1 };
    for (int i = 0; i < draw_count; i++) {
        Object *o = object_drawn(i);
        if (!(o->flags & OBJ_IS_SHOT) || is_used_up(o)) continue;
        make_shot_box(o);
        if (box_hits_car(shot_box)) { hit_star(shot_box); use_up(o, HIT_BREAKS | HIT_USED_UP); continue; }
        for (int j = 0; j < draw_count; j++) {
            Object *other = object_drawn(j);
            if (other == o || is_used_up(other) || !shot_can_hit(other)) continue;
            int16_t x, y;
            uint16_t wide, high;
            make_shot_box(o);
            sprite_size(other->sprite, &wide, &high);
            obj_position(other, &x, &y);
            if (!hit_boxes(x, y, wide, high, shot_box, ONLY_FIRST)) continue;
            hit_star(shot_box);
            use_up(other, HIT_BREAKS | HIT_USED_UP);
            use_up(o, HIT_BREAKS | HIT_USED_UP);
            break;
        }
    }
}

/* All of it, each frame. The players take turns to be first */
void hit_all(void)
{
    bodies_touch = 0;
    hit_player_boxes(player_1, boxes_of(0));
    hit_player_boxes(player_2, boxes_of(1));
    hitters[0].obj = hitters[2].obj = player_1->obj;
    hitters[1].obj = player_2->obj;
    const int first = player_1_first == 0xFF ? 0 : 1;
    hit_player(&hitters[first]);
    hit_player(&hitters[!first]);
    player_1_first = first ? 0xFF : 0;
    hit_shots();
}

/* ---- pieces ---- */

/* it moves, and looks like that. If it falls, it does from now */
void piece_place(Object *o, int16_t by_x, int16_t by_y, uint16_t sprite, int falls)
{
    o->x += by_x;
    o->y += by_y;
    o->sprite = sprite;
    if (!falls) return;
    o->run = PIECE_FALLS;
    shot_of(o)->speed = by_x;
}

void piece_falls(Object *o)
{
    const int16_t y = o->y + frame_time * 4;
    o->x += shot_of(o)->speed;
    if (y > FLOOR) obj_free(o);
    else o->y = y;
}

/* The next frame of something in pieces. It can leave one behind (_hitGeneralObj) */
void piece_frame(Object *o)
{
    typedef struct __attribute__((packed, may_alias)) { int16_t x, y; uint16_t sprite; } Piece;
    typedef struct __attribute__((packed, may_alias)) { uint16_t flags; Piece self, left; } Frame;
    enum { PIECE_FALLS_NOW = 0x80, ONLY_ITSELF = 1 };
    Shot *s = shot_of(o);
    const Frame *f = (Frame *)&V8(s->owner + s->step);
    if (!f->flags) fatal(0x2922);       /* End of frame data */
    const int falls = f->flags & PIECE_FALLS_NOW, leaves = (f->flags & 0x7F) != ONLY_ITSELF;
    if (leaves) piece_place(obj_copy(o), f->left.x, f->left.y, f->left.sprite, falls);
    piece_place(o, f->self.x, f->self.y, f->self.sprite, falls);
    s->step += leaves ? sizeof *f : offsetof(Frame, left);
}

/* ---- stars over the head of a dizzy player ---- */
#define dizzy_player(o) (*(u16a *)&(o)->own[4])

void dizzy_stars(Player *me)
{
    Object *o = obj_add(DIZZY_STARS_RUN);
    o->flags |= OBJ_SHOWN;
    o->colours = 0x1010;
    dizzy_player(o) = address_of(me);
}

/* `gone` is the original's mistake: they go away by what happens to be left in a register */
void dizzy_stars_run(Object *o, int gone)
{
    const Player *me = (Player *)&V8(dizzy_player(o));
    const Fighter *f = his(me);
    if (f->action == ACTION(ACT_DIZZY)) {
        o->x = object_of(me)->x - 23;
        o->y = back_scroll_y + me->y - head_height(f->fighter);
        o->sprite = dizzy_star_sprite(f->frame >> 1 & 6);
        if (!gone) return;
    }
    obj_free(o);
}
