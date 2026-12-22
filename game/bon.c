/* bon.c - the three bonus stages: the barrels, the car and the drums. For each: a routine that
 * begins it (ah and al for the clock), one that ends it, one for each frame, and its objects */
#include "x86.h"
#include "fight.h"

#define round_over V8(0x322E)           /* FFh */
#define bonus_points V32(0x3658)
#define perfect V8(0x3764)              /* FFh: everything is broken */
#define POINTS_TEXT 0x3766
#define SOUND_BREAK 0x13
#define PIECES 0x2913                   /* the routine of something in pieces (piece_frame) */
#define BROKEN 0x10                     /* in an object's hit flags (28h): it breaks */
#define bon_hit obj8(0x28)

/* add flags to the object si one at a time, as the byte and word they are in do not matter */
#define add_flags(f) (obj16(OBJ_FLAGS) |= (f))

static void add_points_text(void)
{
    bp = 0x4002; cx = 24; dx = 12; si = POINTS_TEXT;
    str_add();
}

static void show_points(void)
{
    dx = V16(0x365A); ax = V16(0x3658); cx = 5;
    es = data_seg;
    di = POINTS_TEXT;
    num_to_text();
}

/* 40 seconds of 50 ticks */
static void begin_clock(void) { ah = 40; al = 50; }

static void load_palette(uint16_t res, uint16_t first)
{
    si = res; bx = first; cx = 16;
    pal_load();
    res_remove();
}

/* ---- the barrels that fall ---- */
#define barrel_gone V8(0x3759)          /* FFh: time for another */
#define barrels V8(0x375A)              /* there now */
#define barrels_broken V8(0x375B)
#define barrels_thrown V8(0x375C)
#define BARREL_FILES 0x3528             /* resources. The digits of the counters come first */
#define BARREL_RUN 0x5FF0
#define BARREL_HIT 0x61D0
/* a barrel. Its place and speed have a fraction as well */
#define b_part_x obj16(0x20)
#define b_state obj8(0x26)              /* times 2 */
#define b_turn obj8(0x27)               /* which way up, times 2 */
#define b_bounces obj8(0x29)            /* left */
#define b_bounces_max obj8(0x2A)
#define b_part_y obj16(0x2C)
#define b_y obj16(0x2E)
#define b_speed_part_x obj16(0x30)
#define b_speed_x obj16(0x32)
#define b_speed_part_y obj16(0x34)
#define b_speed_y obj16(0x36)
enum { BARREL_NEW = 0, BARREL_ON_TOP = 2, BARREL_DROPS = 4, BARREL_BOUNCES = 6, BARREL_ROLLS = 8 };

static void add_barrel(void)
{
    ax = BARREL_HIT;
    di = BARREL_RUN;
    obj_add();
    obj16(OBJ_COLOURS) = 0x2020;
    add_flags(OBJ_CAN_BREAK | OBJ_SMALL | OBJ_CAN_HURT);
    obj16(OBJ_HIT) = ax;
    b_state = BARREL_NEW;
    bon_hit = 0;
}

// @lift 5F73 near junk bx cx dx si di bp es flags
void barrels_begin(void)
{
    di = BARREL_FILES;
    res_load_list();
    add_points_text();
    load_palette(0xF35A, 0x20);
    add_barrel();
    barrel_gone = 0;
    barrels = 1;
    barrels_broken = 0;
    barrels_thrown = 0;
    bonus_points = 0;
    begin_clock();
}

// @lift 5FE9 near junk ax bx cx dx si di bp es flags
void barrels_end(void) { di = BARREL_FILES; res_remove_list(); }

// @lift 61C0 near junk flags
/* put the barrel si where it is now: cx, dx */
void barrel_place(void)
{
    V16(si + 2) = b_y + back_scroll_y;
    cx = V16(si);
    dx = b_y;
}

// @lift 61A9 near junk flags
/* move it by its speed */
void barrel_move(void)
{
    uint32_t x = ((uint32_t)V16(si) << 16 | b_part_x) + ((uint32_t)b_speed_x << 16 | b_speed_part_x);
    uint32_t y = ((uint32_t)b_y << 16 | b_part_y) + ((uint32_t)b_speed_y << 16 | b_speed_part_y);
    b_part_x = (uint16_t)x; V16(si) = x >> 16;
    b_part_y = (uint16_t)y; b_y = y >> 16;
    barrel_place();
}

/* v, or -v half of the time */
static uint16_t either_way(uint16_t v)
{
    rand_next();
    return (int16_t)ax < 0 ? -v : v;
}

/* past either end it starts again */
static void barrel_leaves(void)
{
    if ((int16_t)cx < -80 || (int16_t)cx > 326) b_state = BARREL_NEW;
}

// @lift 6191 near junk ax bx cx dx flags
/* it rolls away */
void barrel_rolls(void)
{
    barrel_move();
    barrel_leaves();
}

// @lift 60FD near junk ax bx cx dx flags
/* it falls to the floor and bounces */
void barrel_bounces(void)
{
    uint32_t speed = ((uint32_t)b_speed_y << 16 | b_speed_part_y) + 0x7000;
    b_speed_part_y = (uint16_t)speed; b_speed_y = speed >> 16;
    barrel_move();
    if ((int16_t)dx < 165) { barrel_leaves(); return; }
    barrel_gone = 0xFF;
    b_part_y = 0; b_y = 165;
    if (b_bounces) {
        if (b_bounces == b_bounces_max) b_speed_x = either_way(3);
        b_bounces--;
        barrel_place();
        speed = -speed;
        speed = (uint32_t)((int32_t)speed >> 2);
        b_speed_part_y = (uint16_t)speed; b_speed_y = speed >> 16;
        return;
    }
    b_state = BARREL_ROLLS;
    b_speed_part_y = 0; b_speed_y = 0;
    b_part_x = 0; b_speed_part_x = 0;
    b_speed_x = (int16_t)b_speed_x < 0 ? -7 : 7;
    barrel_rolls();
}

// @lift 60AF near junk ax bx cx dx flags
/* it comes down the chute */
void barrel_drops(void)
{
    barrel_move();
    if ((int16_t)dx < 27) return;
    b_state = BARREL_BOUNCES;
    b_part_y = 0; b_y = 27;
    barrel_place();
    b_speed_part_y = 0; b_speed_y = -4;
    rand_next();
    dx = (ax & 3) + 2;
    b_speed_x = either_way(dx);
    b_speed_part_x = 0;
    b_bounces = b_bounces_max;
}

// @lift 6091 near junk ax bx cx dx flags
/* it rolls to the chute */
void barrel_on_top(void)
{
    barrel_move();
    if (cx != 130) return;
    b_state = BARREL_DROPS;
    b_part_x = 0; b_speed_part_x = 0; b_speed_x = 0;
    b_speed_y = 5;
    barrel_drops();
}

// @lift 6036 near junk ax bx cx dx flags
/* it comes in from one side */
void barrel_new(void)
{
    obj8(OBJ_DEPTH) = 0x6F;
    b_turn = 0;
    b_state = BARREL_ON_TOP;
    b_bounces_max = 1;
    add_flags(OBJ_CAN_BREAK | OBJ_SMALL | OBJ_CAN_HURT);
    obj16(OBJ_HIT) = BARREL_HIT;
    bon_hit = 0;
    b_part_y = 0; b_speed_part_y = 0; b_speed_y = 0;
    b_part_x = 0; b_speed_part_x = 0;
    b_speed_x = either_way(7);
    V16(si) = (int16_t)b_speed_x < 0 ? 326 : -80;
    b_y = -15;
    barrel_on_top();
}

// @lift 5FF0 near junk bx cx dx flags
void barrel_run(void)
{
    if (round_over == 0xFF || is_paused == 0xFF) return;
    switch (b_state) {
    case BARREL_NEW: barrel_new(); break;
    case BARREL_ON_TOP: barrel_on_top(); break;
    case BARREL_DROPS: barrel_drops(); break;
    case BARREL_BOUNCES: barrel_bounces(); break;
    case BARREL_ROLLS: barrel_rolls(); break;
    default: call_asm(M16(lift_code_seg, 0x602C + b_state));
    }
    V16(si + 4) = V16(0x353C + b_turn);
    ax = b_speed_x;
    b_turn = (b_turn + ((int16_t)ax < 0 ? -2 : 2)) & 6;
    add_flags(OBJ_SHOWN);
}

// @lift 61D0 near junk cx dx bx flags
/* it hit someone, or was hit */
void barrel_hit(void)
{
    ax = BARREL_HIT;
    obj16(OBJ_HIT) = ax;
    obj16(OBJ_FLAGS) &= ~OBJ_CAN_HURT;
    if (!(bon_hit & BROKEN)) {
        obj16(OBJ_RUN) = BARREL_RUN;
        add_flags(OBJ_CAN_BREAK);
        bon_hit = 0;
        return;
    }
    play_sound(SOUND_BREAK);
    bonus_points += 1000;
    barrels_broken++;
    ax = 0x354A;                        /* its pieces */
    obj16(OBJ_FLAGS) &= ~OBJ_CAN_BREAK;
    obj16(0x22) = b_y;
    obj16(0x20) = V16(si);
    obj16(0x26) = ax;
    bon_hit = 0;
    barrels--;
    barrel_gone = 0xFF;
    obj16(OBJ_RUN) = PIECES;
}

// @lift 62B5 near junk ax bx si flags
/* the digit al at cx, dx */
void counter_digit(void)
{
    si = V16(BARREL_FILES + al * 2);
    ax = 24; bx = 24;
    gfx_draw_res();
}

// @lift 62A6 near junk ax bx si flags
/* the number al on a counter at cx, dx */
void counter_number(void)
{
    uint8_t n = al;
    cx += 7;
    al = n / 10; counter_digit();
    cx += 30;
    al = n % 10; counter_digit();
}

// @lift 6233 near junk ax bx cx dx si di bp es flags
/* each frame. It has room for three barrels, and a new one comes after one bounces or breaks */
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
    dx = 58 + back_scroll_y;
    al = barrels_broken; cx = 6; counter_number();
    al = barrels_thrown; cx = 246; counter_number();
}

/* ---- the car ---- */
#define car_damage V8(0x375E)           /* which of its pictures, 15 when it is wrecked */
#define car_shakes V8(0x375F)           /* FEh: it was just hit, FFh: it shakes */
#define car_shake_step V8(0x3760)
#define car_smoke_left V8(0x3761)       /* puffs until the round ends */
#define car_parts V8(0x375D)            /* bits: those that can still be hit */
#define CAR_WRECKED 15
#define CAR_FILES 0x34F2
#define WHEEL_RUN 0x63A7
#define WHEEL_LEFT_X 83
#define puffs obj8(0x2C)                /* smoke: rounds before it moves */
#define puff_step obj8(0x2D)

static void add_car_part(uint16_t run, uint16_t x, uint8_t depth, uint16_t height)
{
    di = run;
    obj_add();
    obj16(OBJ_COLOURS) = 0x2020;
    add_flags(OBJ_SHOWN | OBJ_SMALL);
    V16(si) = x;
    obj8(OBJ_DEPTH) = depth;
    obj16(0x22) = height;
}

// @lift 62C9 near junk bx cx dx si di bp es flags
void car_begin(void)
{
    di = CAR_FILES;
    res_load_list();
    add_points_text();
    load_palette(0xF356, 0x20);
    add_car_part(WHEEL_RUN, WHEEL_LEFT_X, 0x6E, 169); V16(si + 4) = 0xF375;
    add_car_part(WHEEL_RUN, 203, 0x6E, 169); V16(si + 4) = 0xF375;
    add_car_part(0x642A, 83, 0x6C, 132);
    obj8(0x2D) = 0;
    obj16(0x20) = 83;
    car_damage = 0;
    car_shakes = 0;
    car_shake_step = 0;
    car_parts = 0x3F;
    V16(0x364E) = 0x366C;               /* how it shakes: 7 pairs of bytes */
    for (int i = 0; i < 8; i++) V8(0x363F + i * 2) = V8(0x363E + i * 2);        /* hits each part takes */
    perfect = 0;
    bonus_points = 0;
    begin_clock();
}

// @lift 63A0 near junk ax bx cx dx si di bp es flags
void car_end(void) { di = CAR_FILES; res_remove_list(); }

// @lift 63A7 near junk cx dx bx di bp flags
/* a wheel. When the car is wrecked it bounces away */
void wheel_run(void)
{
    if (perfect != 0xFF) { V16(si + 2) = obj16(0x22) + back_scroll_y; return; }
    cx = V16(0x1694);
    if (V16(si) == WHEEL_LEFT_X) cx = -cx;
    ax = 0;
    obj16(0x26) = cx;
    obj16(0x24) = -20;                  /* its speed up after the next bounce, times 2 */
    obj16(0x2A) = -20;
    obj16(0x28) = 0;
    obj16(OBJ_RUN) = 0x63DC;
}

// @lift 63DC near junk cx dx bx di bp flags
void wheel_bounces(void)
{
    uint32_t speed = ((uint32_t)obj16(0x2A) << 16 | obj16(0x28)) + 0x38000;
    obj16(0x2A) = speed >> 16;
    obj16(0x28) = ax = (uint16_t)speed;
    cx = obj16(0x26) + V16(si);
    dx = obj16(0x2A) + obj16(0x22);
    if ((int16_t)dx >= 169) {
        dx = 169;
        ax = (int16_t)obj16(0x24) >> 1;
        obj16(0x24) = ax;
        obj16(0x2A) = ax;
        obj16(0x28) = 0;
    }
    obj16(0x22) = dx;
    V16(si) = cx;
    V16(si + 2) = dx + back_scroll_y;
    if ((int16_t)cx < -64 || (int16_t)cx >= 384) obj_free();
}

// @lift 642A near junk cx dx bx di bp flags
/* the car itself: its picture by the damage, and its shaking */
void car_run(void)
{
    if (car_shakes == 0xFE) {
        car_shakes = car_shake_step = car_damage == CAR_WRECKED ? 0 : 0xFF;
    }
    if (car_shakes == 0xFF) {
        uint8_t step = car_shake_step + 1;
        if (step >= 7) { step = 0; car_shakes = 0; }
        car_shake_step = step;
    }
    V16(si + 4) = V16(CAR_FILES + car_damage * 2);
    di = V16(0x364E) + car_shake_step * 2;
    cx = obj16(0x20) + (int8_t)V8(di);
    ax = (int8_t)V8(di + 1) + back_scroll_y;
    dx = obj16(0x22) + ax;
    V16(si) = cx; V16(si + 2) = dx;
    V16(0x3620) = cx; V16(0x3622) = dx; /* for the hits */
}

// @lift 6502 near junk ax flags
/* put the smoke si somewhere on the car */
void smoke_place(void)
{
    rand_next(); obj16(0x22) = (ax & 15) + 116;
    rand_next(); V16(si) = (ax & 63) + 139;
    rand_next(); puffs = (al & 6) | 2;
    puff_step = 0;
}

// @lift 64EC near junk ax di flags
/* smoke, in colours bx */
void smoke_add(void)
{
    di = 0x6528;
    obj_add();
    obj16(OBJ_COLOURS) = bx;
    add_flags(OBJ_SHOWN | OBJ_SMALL);
    obj8(OBJ_DEPTH) = 0x40;
    smoke_place();
}

// @lift 6528 near junk cx dx bx di bp flags
void smoke_run(void)
{
    uint8_t step = puff_step;
    V16(si + 4) = V16(0x3514 + step);
    step += 2;
    if (step >= 6) {
        step = 0;
        if (puffs) puffs--;
        else {
            smoke_place();
            if (car_smoke_left) car_smoke_left--;
        }
    }
    puff_step = step;
    ax = obj16(0x22) + back_scroll_y;
    V16(si + 2) = ax;
}

// @lift 64A4 near junk ax bx cx dx si di bp es flags
/* each frame. When the car is wrecked it smokes for a while, and that ends the round */
void car_frame(void)
{
    show_points();
    if (car_damage != CAR_WRECKED) return;
    if (perfect != 0xFF) {
        perfect = 0xFF;
        bx = 0x2020;
        smoke_add();
        smoke_add();
        clock_stop();
        car_smoke_left = 8;
    } else if (!car_smoke_left) round_over = 0xFF;
}

/* ---- the drums: 3 at the bottom, then 2, then 1 ---- */
#define drums V8(0x3762)                /* left */
#define drum_burns V8(0x3763)           /* FFh: one has a flame */
#define DRUM_FILES 0x355A
#define DRUM_RUN 0x6750
#define DRUM_FIRST 0x374E               /* a byte of flags for each place, row by row from the top */
#define drum_row_at(row) V8(0x3754 + (row))     /* where its places start */
enum { DRUM_THERE = 1, DRUM_LIGHT = 2, DRUM_BURNS = 4, DRUM_HIT = 8, DRUM_LANDED = 0x20, DRUM_FALLS = 0x40 };
/* a drum */
#define d_moves obj16(0x26)             /* its movement: pairs of bytes, the last first */
#define d_step obj8(0x2B)
#define d_row obj8(0x2C)                /* 1 to 3 */
#define d_column obj8(0x2D)             /* 1 to its row */
#define d_hits obj8(0x2E)
#define d_dents obj8(0x2F)              /* how bent it is. It breaks at the third */

// @lift 6660 near junk bx cx dx si di bp es flags
/* (_bonDrumInit) */
void drums_begin(void)
{
    add_points_text();
    perfect = 0;
    bonus_points = 0;
    di = DRUM_FILES;
    res_load_list();
    load_palette(0xF1B5, 0x20);
    load_palette(0xF354, 0x60);
    drums = 0;
    uint16_t x = 238, y = 149;
    for (int row = 3; row; row--, x -= 26, y -= 60) {
        for (int column = row; column; column--) {
            di = DRUM_RUN;
            obj_add();
            if (get_cf()) fatal(0x66C5);
            obj8(OBJ_DEPTH) = 0x65 + row;
            obj16(OBJ_COLOURS) = 0x2020;
            V16(si + 8) = 36; V16(si + 0xA) = 8;
            add_flags(OBJ_SHOWN | OBJ_CAN_BREAK | OBJ_SMALL);
            obj16(0x20) = x - (row - column) * 52;
            obj16(0x22) = y;
            d_row = row; d_column = column;
            d_step = 0; d_hits = 0; d_dents = 0;
            bon_hit = 0;
            obj16(OBJ_HIT) = 0x685E;
            d_moves = 0x3726;
            V8(DRUM_FIRST + (uint8_t)(drum_row_at(row) + column - 1)) = DRUM_THERE;
            drums++;
        }
    }
    drum_burns = 0;
    begin_clock();
}

// @lift 6749 near junk ax bx cx dx si di bp es flags
void drums_end(void) { di = DRUM_FILES; res_remove_list(); }

static void drum_place_in(uint8_t row) { bx = DRUM_FIRST + (uint8_t)(drum_row_at(row) + d_column - 1); }

// @lift 68BD near junk flags
/* bx: the flags of the drum si */
void drum_place(void) { drum_place_in(d_row); }

// @lift 68B6 near junk flags
/* bx: the place below it, on the left */
void drum_place_below(void) { drum_place_in(d_row + 1); }

/* a flame on the drum si */
static void light(void)
{
    uint16_t drum = si;
    di = 0x68D0;
    obj_add();
    obj16(OBJ_ON) = drum;
    obj8(OBJ_DEPTH) = 0x60;
    obj16(OBJ_COLOURS) = 0x6060;
    obj8(0x2B) = 0;
    obj8(0x2E) = 10;
    ax = 0x6927;
    obj16(OBJ_HIT) = ax;
    add_flags(OBJ_SHOWN | OBJ_RELATIVE | OBJ_CAN_HURT | OBJ_BURNS);
    bon_hit = 0;
    si = drum;
}

// @lift 6750 near junk cx dx bx di bp flags
void drum_run(void)
{
    drum_place();
    V8(bx) &= ~DRUM_LANDED;
    if (d_row != 3) {
        di = bx;
        drum_place_below();
        const int left = V8(bx) & DRUM_THERE, right = V8(bx + 1) & DRUM_THERE;
        if (left && right) {            /* it shakes when something lands under it */
            if ((V8(bx) | V8(bx + 1)) & DRUM_LANDED) V8(di) |= DRUM_HIT;
            bx = di;
        } else {                        /* it falls to the side that is empty */
            const int side = left ? 1 : 0;
            bx += side;
            obj16(0x20) += side ? 26 : -26;
            obj16(0x22) += 60;
            d_moves = side ? 0x3740 : 0x3732;
            d_step = 6;
            obj8(OBJ_DEPTH)++;
            d_row++;
            d_column += side;
            V8(bx) |= DRUM_THERE | DRUM_FALLS;
            V8(di) &= ~DRUM_THERE;
        }
    }
    if (V8(bx) & DRUM_HIT) { V8(bx) &= ~DRUM_HIT; d_step = 5; }
    if (V8(bx) & DRUM_LIGHT) {
        light();
        V8(bx) |= DRUM_BURNS;
        V8(bx) &= ~DRUM_LIGHT;
    }
    if (d_step && !--d_step) {
        bon_hit &= ~4;
        V8(bx) |= DRUM_LANDED;
        d_moves = 0x3726;
        if (V8(bx) & DRUM_FALLS) { V8(bx) |= DRUM_HIT; V8(bx) &= ~DRUM_FALLS; }
    }
    di = d_moves + d_step * 2;
    V16(si) = obj16(0x20) + (int8_t)V8(di);
    V16(si + 2) = obj16(0x22) + (int8_t)V8(di + 1) + back_scroll_y;
    ax = V16(DRUM_FILES + d_dents * 2);
    V16(si + 4) = ax;
}

// @lift 685E near junk cx dx bx di bp flags
void drum_hit(void)
{
    play_sound(SOUND_BREAK);
    drum_place();
    V8(bx) |= DRUM_HIT;
    if (++d_hits == 3) {
        d_hits = 0;
        if (++d_dents >= 3) {
            V8(bx) &= ~DRUM_THERE;
            if (V8(bx) & DRUM_BURNS) { V8(bx) &= ~DRUM_BURNS; drum_burns = 0; }
            d_moves = 0x2636;           /* now its pieces */
            drums--;
            bonus_points += 1000;
            ax = PIECES;
            obj16(OBJ_RUN) = ax;
            call_asm(ax);
            return;
        }
    }
    ax = DRUM_RUN;
    obj16(OBJ_RUN) = ax;
    drum_run();
}

// @lift 6927 near junk bx cx dx di bp flags
/* the flame hit someone: it goes out */
void drum_flame_out(void)
{
    uint16_t flame = si;
    si = obj16(OBJ_ON);
    drum_place();
    V8(bx) &= ~DRUM_BURNS;
    si = flame;
    obj_free();
    drum_burns = 0;
}

// @lift 68D0 near junk bx cx dx di bp flags
void drum_flame(void)
{
    bx = obj16(OBJ_ON);
    if (!(V16(bx + OBJ_FLAGS) & OBJ_USED)) { drum_flame_out(); return; }
    bx = obj8(0x2B) * 2;
    al = obj8(0x2B) + 1;
    if (al >= 3) {
        ah = obj8(0x2E);
        if (!ah) { drum_flame_out(); return; }
        obj8(0x2E)--;
        al = 0;
    }
    obj8(0x2B) = al;
    ax = V16(0x3564 + bx);
    V16(si + 4) = ax;
    uint16_t flame = si;
    si = ax;
    sprite_size_cx();
    si = flame;
    V16(si) = -(cx >> 1);
    V16(si + 2) = -dx;
}

// @lift 693B near junk ax bx cx dx si di bp es flags
/* each frame. When none burns, one may start to */
void drums_frame(void)
{
    if (round_over == 0xFF) return;
    show_points();
    if (drum_burns != 0xFF) {
        rand_next();
        al &= 15;
        if (al < V8(0x3758) && V8(DRUM_FIRST + al) & DRUM_THERE) {
            V8(DRUM_FIRST + al) |= DRUM_LIGHT;
            drum_burns = 0xFF;
        }
    }
    if (!drums) { round_over = 0xFF; perfect = 0xFF; }
}
