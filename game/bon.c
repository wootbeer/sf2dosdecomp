/* bon.c - the three bonus stages: the barrels, the car and the drums. Each has a routine that begins it, one for each
 * frame, one that ends it, and its objects */
#include "memory.h"
#include "fight.h"
#include "gme.h"
#include "bon.h"

#define POINTS_TEXT 0x3766
#define PIECES 0x2913                   /* the routine of something in pieces (piece_frame) */
/* in the `hit` of these objects, which hit.c sets */
enum { IS_BROKEN = 0x10, IS_USED_UP = 4 };

/* what an object in pieces keeps */
typedef struct __attribute__((packed, may_alias)) { uint16_t x, y, unused, list; } Pieces;

static void add_points_text(void) { str_add(POINTS_TEXT, 24, 12, CLEAR | FONT_TEXT); }
static void show_points(void) { num_to_text(bonus_points, 5, POINTS_TEXT); }

/* ---- the barrels that fall ---- */
#define barrel_gone V8(0x3759)          /* FFh: time for another */
#define barrels V8(0x375A)              /* there now */
#define barrels_broken V8(0x375B)
#define barrels_thrown V8(0x375C)
#define BARREL_FILES 0x3528             /* resources. The digits of the counters come first */
#define digit_picture(n) V16(BARREL_FILES + (n) * 2)
#define barrel_sprite(turn) V16(0x353C + (turn))        /* the four ways up */
#define BARREL_PIECES 0x354A
/* routines */
#define BARREL_RUN 0x5FF0
#define BARREL_HIT 0x61D0

typedef struct __attribute__((packed, may_alias)) {
    uint16_t part_x;                    /* 65536ths of its place */
    uint16_t unused;
    uint16_t hit_run;                   /* its routine when it hits or is hit */
    uint8_t state;                      /* BARREL_ */
    uint8_t turn;                       /* which way up, times 2 */
    uint8_t hit;
    uint8_t bounces, bounces_most;      /* bounces left */
    uint8_t unused_2;
    int32_t y;                          /* 65536ths, and the speeds too */
    int32_t speed_x, speed_y;
} Barrel;
#define barrel_of(o) ((Barrel *)(o)->own)
#define WHOLE(n) ((n) * 0x10000)
enum { BARREL_NEW = 0, BARREL_ON_TOP = 2, BARREL_DROPS = 4, BARREL_BOUNCES = 6, BARREL_ROLLS = 8 };
enum { BARREL_FLAGS = OBJ_CAN_BREAK | OBJ_SMALL | OBJ_CAN_HURT };
/* the chute and the floor */
enum { CHUTE_X = 130, CHUTE_END_Y = 27, BARREL_FLOOR = 165 };

static void add_barrel(void)
{
    Object *o = obj_add(BARREL_RUN);
    Barrel *b = barrel_of(o);
    o->colours = 0x2020;
    o->flags |= BARREL_FLAGS;
    b->hit_run = BARREL_HIT;
    b->state = BARREL_NEW;
    b->hit = 0;
}

void barrels_begin(void)
{
    res_load_list(BARREL_FILES);
    add_points_text();
    pal_load_once(PAL_BARLFRM0, 0x20, 16);
    add_barrel();
    barrel_gone = 0;
    barrels = 1;
    barrels_broken = 0;
    barrels_thrown = 0;
    bonus_points = 0;
}

// @lift 5FE9 near junk ax bx cx dx si di bp es flags
void barrels_end(void) { res_remove_list(BARREL_FILES); }

void barrel_place(Object *o) { o->y = (barrel_of(o)->y >> 16) + back_scroll_y; }

void barrel_move(Object *o)
{
    Barrel *b = barrel_of(o);
    const uint32_t x = ((uint32_t)(uint16_t)o->x << 16 | b->part_x) + b->speed_x;
    b->part_x = x;
    o->x = x >> 16;
    b->y = (uint32_t)b->y + b->speed_y;
    barrel_place(o);
}

/* n, or -n half of the time */
static int either_way(int n) { return rand_next() & 0x8000 ? -n : n; }

/* past either end it starts again */
static void barrel_leaves(Object *o) { if (o->x < -80 || o->x > 326) barrel_of(o)->state = BARREL_NEW; }

/* it rolls away */
void barrel_rolls(Object *o)
{
    barrel_move(o);
    barrel_leaves(o);
}

/* it falls to the floor and bounces */
void barrel_bounces(Object *o)
{
    Barrel *b = barrel_of(o);
    b->speed_y += 0x7000;
    barrel_move(o);
    if (b->y >> 16 < BARREL_FLOOR) { barrel_leaves(o); return; }
    barrel_gone = 0xFF;
    b->y = WHOLE(BARREL_FLOOR);
    if (b->bounces) {
        if (b->bounces == b->bounces_most) b->speed_x = WHOLE(either_way(3)) | (b->speed_x & 0xFFFF);
        b->bounces--;
        barrel_place(o);
        b->speed_y = -b->speed_y >> 2;
        return;
    }
    b->state = BARREL_ROLLS;
    b->part_x = 0;
    b->speed_y = 0;
    b->speed_x = WHOLE(b->speed_x < 0 ? -7 : 7);
    barrel_rolls(o);
}

/* it comes down the chute */
void barrel_drops(Object *o)
{
    Barrel *b = barrel_of(o);
    barrel_move(o);
    if (b->y >> 16 < CHUTE_END_Y) return;
    b->state = BARREL_BOUNCES;
    b->y = WHOLE(CHUTE_END_Y);
    barrel_place(o);
    b->speed_y = WHOLE(-4);
    const int speed = (rand_next() & 3) + 2;
    b->speed_x = WHOLE(either_way(speed));
    b->bounces = b->bounces_most;
}

/* it rolls to the chute */
void barrel_on_top(Object *o)
{
    Barrel *b = barrel_of(o);
    barrel_move(o);
    if (o->x != CHUTE_X) return;
    b->state = BARREL_DROPS;
    b->part_x = 0;
    b->speed_x = 0;
    b->speed_y = WHOLE(5) | (b->speed_y & 0xFFFF);
    barrel_drops(o);
}

/* it comes in from one side */
void barrel_new(Object *o)
{
    Barrel *b = barrel_of(o);
    o->depth = 0x6F;
    o->flags |= BARREL_FLAGS;
    b->turn = 0;
    b->state = BARREL_ON_TOP;
    b->bounces_most = 1;
    b->hit_run = BARREL_HIT;
    b->hit = 0;
    b->speed_y = 0;
    b->part_x = 0;
    b->speed_x = WHOLE(either_way(7));
    o->x = b->speed_x < 0 ? 326 : -80;
    b->y = WHOLE(-15);
    barrel_on_top(o);
}

void barrel_run(Object *o)
{
    Barrel *b = barrel_of(o);
    if (round_over == 0xFF || is_paused == 0xFF) return;
    switch (b->state) {
    case BARREL_NEW: barrel_new(o); break;
    case BARREL_ON_TOP: barrel_on_top(o); break;
    case BARREL_DROPS: barrel_drops(o); break;
    case BARREL_BOUNCES: barrel_bounces(o); break;
    case BARREL_ROLLS: barrel_rolls(o); break;
    }
    o->sprite = barrel_sprite(b->turn);
    b->turn = (b->turn + (b->speed_x < 0 ? -2 : 2)) & 6;
    o->flags |= OBJ_SHOWN;
}

/* it hit someone, or was hit */
void barrel_hit(Object *o)
{
    Barrel *b = barrel_of(o);
    b->hit_run = BARREL_HIT;
    o->flags &= ~OBJ_CAN_HURT;
    if (!(b->hit & IS_BROKEN)) {
        o->run = BARREL_RUN;
        o->flags |= OBJ_CAN_BREAK;
        b->hit = 0;
        return;
    }
    play_sound(SOUND_PUNCH);
    bonus_points += 1000;
    barrels_broken++;
    o->flags &= ~OBJ_CAN_BREAK;
    b->hit = 0;
    Pieces *p = (Pieces *)o->own;
    p->y = b->y >> 16;
    p->x = o->x;
    p->list = BARREL_PIECES;
    barrels--;
    barrel_gone = 0xFF;
    o->run = PIECES;
}

void counter_digit(uint8_t digit, uint16_t x, uint16_t y) { gfx_draw_res(digit_picture(digit), x, y, 24, 24); }

void counter_number(uint8_t n, uint16_t x, uint16_t y)
{
    counter_digit(n / 10, x + 7, y);
    counter_digit(n % 10, x + 37, y);
}

// @lift 6233 near junk ax bx cx dx si di bp es flags
/* It has room for three barrels, and a new one comes after one bounces or breaks */
void barrels_frame(void)
{
    if (barrel_gone == 0xFF) {
        if (barrels < 3) {
            add_barrel();
            barrels_thrown++;
            barrels++;
        }
        barrel_gone = 0;
    }
    show_points();
    counter_number(barrels_broken, 6, 58 + back_scroll_y);
    counter_number(barrels_thrown, 246, 58 + back_scroll_y);
}

/* ---- the car. hit.c says how it is damaged ---- */
#define smoke_left V8(0x3761)           /* puffs until the round ends */
#define CAR_WRECKED 15
#define CAR_FILES 0x34F2                /* resources: the car by its damage come first */
#define car_sprite(damage) V16(CAR_FILES + (damage) * 2)
#define smoke_sprite(step) V16(0x3514 + (step))
/* routines */
#define WHEEL_RUN 0x63A7
#define WHEEL_BOUNCES 0x63DC
#define CAR_RUN 0x642A
#define SMOKE_RUN 0x6528
enum { WHEEL_LEFT_X = 83, WHEEL_RIGHT_X = 203, WHEEL_Y = 169, CAR_X = 83, CAR_Y = 132 };

typedef struct __attribute__((packed, may_alias)) {
    uint16_t unused;
    int16_t y;
    int16_t next_speed;                 /* up after the next bounce, times 2 */
    int16_t speed_x;
    int32_t speed_y;                    /* 65536ths */
} Wheel;
typedef struct __attribute__((packed, may_alias)) { int16_t x, y; } CarBody;
typedef struct __attribute__((packed, may_alias)) {
    uint16_t unused, y, unused_2[4];
    uint8_t puffs;                      /* before it goes somewhere else */
    uint8_t step;                       /* times 2 */
} Smoke;

/* one of the car's movements when it is hit: pairs of x and y */
enum { SHAKE_STEPS = 7 };

static Object *add_car_part(uint16_t run, uint16_t x, uint16_t y, uint8_t depth)
{
    Object *o = obj_add(run);
    o->colours = 0x2020;
    o->flags |= OBJ_SHOWN | OBJ_SMALL;
    o->x = x;
    o->depth = depth;
    ((CarBody *)o->own)->y = y;
    return o;
}

void car_begin(void)
{
    res_load_list(CAR_FILES);
    add_points_text();
    pal_load_once(PAL_CARFRM00, 0x20, 16);
    add_car_part(WHEEL_RUN, WHEEL_LEFT_X, WHEEL_Y, 0x6E)->sprite = SPR_CARTYRES;
    add_car_part(WHEEL_RUN, WHEEL_RIGHT_X, WHEEL_Y, 0x6E)->sprite = SPR_CARTYRES;
    Object *car = add_car_part(CAR_RUN, CAR_X, CAR_Y, 0x6C);
    car->own[0xD] = 0;                  /* not used */
    ((CarBody *)car->own)->x = CAR_X;
    car_damage = 0;
    car_shakes = 0;
    car_shake_step = 0;
    car_parts = 0x3F;
    car_shake = CAR_SHAKE_NONE;
    for (int i = 0; i < 8; i++) V8(CAR_STRENGTH + i * 2 + 1) = V8(CAR_STRENGTH + i * 2);        /* hits each part takes */
    perfect = 0;
    bonus_points = 0;
}

// @lift 63A0 near junk ax bx cx dx si di bp es flags
void car_end(void) { res_remove_list(CAR_FILES); }

/* When the car is wrecked its wheels bounce away */
void wheel_run(Object *o)
{
    Wheel *w = (Wheel *)o->own;
    if (perfect != 0xFF) { o->y = w->y + back_scroll_y; return; }
    w->speed_x = o->x == WHEEL_LEFT_X ? -frame_time : frame_time;
    w->next_speed = -20;
    w->speed_y = WHOLE(-20);
    o->run = WHEEL_BOUNCES;
}

void wheel_bounces(Object *o)
{
    Wheel *w = (Wheel *)o->own;
    w->speed_y += 0x38000;
    w->y += w->speed_y >> 16;
    if (w->y >= WHEEL_Y) {
        w->y = WHEEL_Y;
        w->next_speed >>= 1;
        w->speed_y = WHOLE(w->next_speed);
    }
    o->x += w->speed_x;
    o->y = w->y + back_scroll_y;
    if (o->x < -64 || o->x >= 384) obj_free(o);
}

/* the car itself: its picture by the damage, and its shaking */
void car_run(Object *o)
{
    const CarBody *body = (CarBody *)o->own;
    if (car_shakes == 0xFE) car_shakes = car_shake_step = car_damage == CAR_WRECKED ? 0 : 0xFF;
    if (car_shakes == 0xFF && ++car_shake_step >= SHAKE_STEPS) { car_shake_step = 0; car_shakes = 0; }
    const int8_t *shake = (int8_t *)&V8(car_shake + car_shake_step * 2);
    o->sprite = car_sprite(car_damage);
    car_x = o->x = body->x + shake[0];  /* car_x and car_y are for the hits */
    car_y = o->y = body->y + shake[1] + back_scroll_y;
}

/* put the smoke somewhere on the car */
void smoke_place(Object *o)
{
    Smoke *s = (Smoke *)o->own;
    s->y = (rand_next() & 15) + 116;
    o->x = (rand_next() & 63) + 139;
    s->puffs = (rand_next() & 6) | 2;
    s->step = 0;
}

void smoke_add(uint16_t colours)
{
    Object *o = obj_add(SMOKE_RUN);
    o->colours = colours;
    o->flags |= OBJ_SHOWN | OBJ_SMALL;
    o->depth = 0x40;
    smoke_place(o);
}

void smoke_run(Object *o)
{
    Smoke *s = (Smoke *)o->own;
    o->sprite = smoke_sprite(s->step);
    s->step += 2;
    if (s->step >= 6) {
        s->step = 0;
        if (s->puffs) s->puffs--;
        else {
            smoke_place(o);
            if (smoke_left) smoke_left--;
        }
    }
    o->y = s->y + back_scroll_y;
}

// @lift 64A4 near junk ax bx cx dx si di bp es flags
/* When the car is wrecked it smokes for a while, and that ends the round */
void car_frame(void)
{
    show_points();
    if (car_damage != CAR_WRECKED) return;
    if (perfect != 0xFF) {
        perfect = 0xFF;
        smoke_add(0x2020);
        smoke_add(0x2020);
        clock_stop();
        smoke_left = 8;
    } else if (!smoke_left) round_over = 0xFF;
}

/* ---- the drums: 3 at the bottom, then 2, then 1 ---- */
#define drums V8(0x3762)                /* left */
#define drum_burns V8(0x3763)           /* FFh: one has a flame */
#define drums_most V8(0x3758)
#define DRUM_FILES 0x355A               /* resources: a drum by how bent it is comes first */
#define drum_sprite(dents) V16(DRUM_FILES + (dents) * 2)
#define flame_sprite(step) V16(0x3564 + (step) * 2)
/* how a drum moves: pairs of x and y */
#define DRUM_SHAKES 0x3726
#define DRUM_FALLS_LEFT 0x3732
#define DRUM_FALLS_RIGHT 0x3740
#define DRUM_PIECES 0x2636
/* routines */
#define DRUM_RUN 0x6750
#define DRUM_BREAKS 0x685E
#define FLAME_RUN 0x68D0
#define FLAME_HIT 0x6927
/* a byte of flags for each place, row by row from the top */
#define place(n) V8(0x374E + (uint8_t)(n))
#define drum_row_at(row) V8(0x3754 + (row))     /* where its places start */
enum { DRUM_THERE = 1, DRUM_LIGHT = 2, DRUM_BURNS = 4, DRUM_HIT = 8, DRUM_LANDED = 0x20, DRUM_FALLS = 0x40 };

typedef struct __attribute__((packed, may_alias)) {
    int16_t x, y;                       /* the middle of its shaking */
    uint16_t hit_run;
    uint16_t moves;                     /* how it moves, the last first. When it breaks, its pieces */
    uint8_t hit;
    uint8_t unused[2];
    uint8_t step;
    uint8_t row, column;                /* 1 to 3, and 1 to its row */
    uint8_t hits, dents;                /* It breaks at the third dent */
} Drum;
#define drum_of(o) ((Drum *)(o)->own)
typedef struct __attribute__((packed, may_alias)) {
    uint16_t unused[2], hit_run, unused_2;
    uint8_t hit, unused_3[2], step, unused_4[2], rounds;
} Flame;

/* (_bonDrumInit) */
void drums_begin(void)
{
    add_points_text();
    perfect = 0;
    bonus_points = 0;
    res_load_list(DRUM_FILES);
    pal_load_once(PAL_BOATCONE, 0x20, 16);
    pal_load_once(PAL_FLAMEL00, 0x60, 16);
    drums = 0;
    int x = 238, y = 149;
    for (int row = 3; row; row--, x -= 26, y -= 60) for (int column = row; column; column--) {
        Object *o = obj_add(DRUM_RUN);
        if (!o) fatal(0x66C5);          /* Out of sprites */
        Drum *d = drum_of(o);
        o->depth = 0x65 + row;
        o->colours = 0x2020;
        o->off_x = 36;
        o->off_y = 8;
        o->flags |= OBJ_SHOWN | OBJ_CAN_BREAK | OBJ_SMALL;
        d->x = x - (row - column) * 52;
        d->y = y;
        d->row = row;
        d->column = column;
        d->step = d->hits = d->dents = d->hit = 0;
        d->hit_run = DRUM_BREAKS;
        d->moves = DRUM_SHAKES;
        *drum_place(o) = DRUM_THERE;
        drums++;
    }
    drum_burns = 0;
}

// @lift 6749 near junk ax bx cx dx si di bp es flags
void drums_end(void) { res_remove_list(DRUM_FILES); }

/* the flags of the drum's place */
uint8_t *drum_place(const Object *o)
{
    const Drum *d = drum_of(o);
    return &place(drum_row_at(d->row) + d->column - 1);
}

/* and of the one below it, on the left */
uint8_t *drum_place_below(const Object *o)
{
    const Drum *d = drum_of(o);
    return &place(drum_row_at(d->row + 1) + d->column - 1);
}

static void light(const Object *drum)
{
    Object *o = obj_add(FLAME_RUN);
    Flame *f = (Flame *)o->own;
    o->on = address_of(drum);
    o->depth = 0x60;
    o->colours = 0x6060;
    o->flags |= OBJ_SHOWN | OBJ_RELATIVE | OBJ_CAN_HURT | OBJ_BURNS;
    f->step = 0;
    f->rounds = 10;
    f->hit_run = FLAME_HIT;
    f->hit = 0;
}

/* what is under the drum: it shakes when something lands there, or falls to the side that is empty. Returns the
 * flags of its place then */
static uint8_t *drum_stands(Object *o, uint8_t *here)
{
    Drum *d = drum_of(o);
    uint8_t *below = drum_place_below(o);
    const int left = below[0] & DRUM_THERE, right = below[1] & DRUM_THERE, side = left ? 1 : 0;
    if (left && right) {
        if ((below[0] | below[1]) & DRUM_LANDED) *here |= DRUM_HIT;
        return here;
    }
    below += side;
    d->x += side ? 26 : -26;
    d->y += 60;
    d->moves = side ? DRUM_FALLS_RIGHT : DRUM_FALLS_LEFT;
    d->step = 6;
    d->row++;
    d->column += side;
    o->depth++;
    *below |= DRUM_THERE | DRUM_FALLS;
    *here &= ~DRUM_THERE;
    return below;
}

void drum_run(Object *o)
{
    Drum *d = drum_of(o);
    uint8_t *here = drum_place(o);
    *here &= ~DRUM_LANDED;
    if (d->row != 3) here = drum_stands(o, here);
    if (*here & DRUM_HIT) { *here &= ~DRUM_HIT; d->step = 5; }
    if (*here & DRUM_LIGHT) {
        light(o);
        *here = (*here | DRUM_BURNS) & ~DRUM_LIGHT;
    }
    if (d->step && !--d->step) {
        d->hit &= ~IS_USED_UP;
        *here |= DRUM_LANDED;
        d->moves = DRUM_SHAKES;
        if (*here & DRUM_FALLS) *here = (*here | DRUM_HIT) & ~DRUM_FALLS;
    }
    const int8_t *move = (int8_t *)&V8(d->moves + d->step * 2);
    o->x = d->x + move[0];
    o->y = d->y + move[1] + back_scroll_y;
    o->sprite = drum_sprite(d->dents);
}

void drum_hit(Object *o)
{
    Drum *d = drum_of(o);
    uint8_t *here = drum_place(o);
    play_sound(SOUND_PUNCH);
    *here |= DRUM_HIT;
    if (++d->hits == 3) {
        d->hits = 0;
        if (++d->dents >= 3) {
            *here &= ~DRUM_THERE;
            if (*here & DRUM_BURNS) { *here &= ~DRUM_BURNS; drum_burns = 0; }
            d->moves = DRUM_PIECES;
            drums--;
            bonus_points += 1000;
            o->run = PIECES;
            piece_frame(o);
            return;
        }
    }
    o->run = DRUM_RUN;
    drum_run(o);
}

/* the flame hit someone, or has burnt out */
void drum_flame_out(Object *o)
{
    *drum_place(object(o->on)) &= ~DRUM_BURNS;
    obj_free(o);
    drum_burns = 0;
}

void drum_flame(Object *o)
{
    Flame *f = (Flame *)o->own;
    if (!(object(o->on)->flags & OBJ_USED)) { drum_flame_out(o); return; }
    const uint8_t step = f->step;
    if (step + 1 < 3) f->step++;
    else {
        if (!f->rounds) { drum_flame_out(o); return; }
        f->rounds--;
        f->step = 0;
    }
    uint16_t wide, high;
    o->sprite = flame_sprite(step);
    sprite_size(o->sprite, &wide, &high);
    o->x = -(wide >> 1);
    o->y = -high;
}

// @lift 693B near junk ax bx cx dx si di bp es flags
/* When none burns, one may start to */
void drums_frame(void)
{
    if (round_over == 0xFF) return;
    show_points();
    if (drum_burns != 0xFF) {
        const int n = rand_next() & 15;
        if (n < drums_most && place(n) & DRUM_THERE) {
            place(n) |= DRUM_LIGHT;
            drum_burns = 0xFF;
        }
    }
    if (!drums) { round_over = 0xFF; perfect = 0xFF; }
}
