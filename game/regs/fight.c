/* regs/fight.c - the routines of fight.h and fight_own.h as the original calls them. Mostly si is a fighter's object,
 * di his player, bx the other player and bp his controls.
 *
 * The routines of objects leave ax as the original does: dizzy_stars_run looks at what the object before it left */
#include "../x86.h"
#include "../fight_own.h"

#define player_at(p) ((Player *)&V8(p))
#define boxes_at(b) ((Box *)&V8(b))
#define hitter_at(h) ((Hitter *)&V8(h))
#define me player_at(di)
#define KEEP(...) do { const Cpu keep = cpu; __VA_ARGS__; cpu = keep; } while (0)

static void is(int yes) { set_cf(yes); }
/* no carry: the move al. Carry: none */
static void move_or_none(int move) { if (move != NO_MOVE) al = move; set_cf(move == NO_MOVE); }
/* the original then drops its return address and returns to its caller's caller */
static void skip_rest(void) { ax = pop16(); set_cf(0); }

/* ---- fgt.c ---- */

// @lift 7588 near junk flags
void regs_fighter_colours(void) { KEEP(fighter_colours(al, ah, dl)); }
// @lift 746E near junk ax bx cx dx si di es flags
void regs_fighter_begin(void) { KEEP(fighter_begin(ah, al, bx, cl)); }
// @lift 7466 near junk flags
void regs_fighter_load(void) { KEEP(fighter_load(al)); }
// @lift 7416 near junk ax bx cx dx si di bp es flags
void regs_fighters_begin(void) { fighters_begin(al, ah); }
// @lift 7413 near
void fighters_ready(void) { al = 0; flags_logic(0); }
// @lift 7620 near junk ax flags
void regs_fighter_edges(void) { fighter_edges(me); }
// @lift 75C5 near junk cx si di flags
void regs_fighters_camera(void) { uint16_t x, y; fighters_camera(&x, &y); ax = x; bx = y; }
// @lift 76E0 near junk flags
void regs_fighter_turned_action(void) { cl = fighter_turned_action(me, al, cl); }
// @lift 76FC near junk ax cx dx es flags
void regs_fighter_step(void) { KEEP(fighter_step(me)); }
// @lift 7C9E near junk flags
void regs_fighter_hit_time(void) { KEEP(fighter_hit_time(me, al)); }
// @lift 7C4C near junk cx flags
void regs_fighter_set_move(void) { KEEP(fighter_set_move(me, al, ch, cl)); }
// @lift 7BD7 near junk ax cx flags
void regs_fighter_react(void) { KEEP(fighter_react(me, ch)); }
// @lift 7BE1 near junk flags
void regs_fighter_action(void)
{
    uint8_t action, sub;
    KEEP(fighter_action(me, al, &action, &sub));
    ch = action; cl = sub;
}
// @lift 7C31 near junk flags
void regs_fighter_block_action(void)
{
    uint8_t action = ch, sub = cl;
    fighter_block_action(me, al, &action, &sub);
    ch = action; cl = sub;
}
// @lift 7BB6 near junk ax cx dx zf
void regs_fighter_begin_move(void) { KEEP(fighter_begin_move(me, al)); is(0); }
// @lift 7737 near skips junk ax cx dx es flags
void regs_fighter_dizzy(void) { int skips; KEEP(skips = fighter_is_dizzy(me)); if (skips) skip_rest(); }
// @lift 77B3 near skips junk ax cx dx es flags
void regs_fighter_won(void) { int skips; KEEP(skips = fighter_has_won(me)); if (skips) skip_rest(); }
// @lift 7803 near skips junk ax cx dx es flags
void regs_fighter_out(void) { int skips; KEEP(skips = fighter_is_out(me)); if (skips) skip_rest(); }
// @lift 7830 near junk ax flags
void regs_fighter_hit_timer(void) { fighter_hit_timer(me); }
// @lift 7849 near skips junk ax cx dx es flags
void regs_fighter_was_hit(void) { int skips; KEEP(skips = fighter_was_hit(me)); if (skips) skip_rest(); }
// @lift 7929 near skips junk ah cx dx es flags
void regs_fighter_choose(void)
{
    int move;
    KEEP(move = fighter_choose(me));
    if (move == NO_MOVE) skip_rest(); else al = move;
}
// @lift 79B7 near junk ax cx dx es zf
void regs_fighter_try_move(void) { int done; KEEP(done = fighter_try_move(me, al)); is(done); }
// @lift 76CA near junk ax cx dx es zf
void regs_fighter_think(void) { int done; KEEP(done = fighter_think(me)); is(done); }
// @lift 7665 near junk cx dx bx di bp es flags
void regs_fighter_run(void)
{
    Object *o = object(si);
    const Player *p = player_of(o);
    const int runs = is_paused != 0xFF && !(p->flags & P_ABSENT) && !(p->flags2 & P2_DONE);
    KEEP(fighter_run(o));
    if (runs) ax = back_scroll_y + p->y;
}
// @lift 7CB5 near junk cx dx es flags
void regs_fighter_throw(void) { KEEP(fighter_throw(me)); }
// @lift 7D74 near junk flags
void regs_fighter_car_side(void) { fighter_car_side(me, al); }
// @lift 857C near junk flags
void regs_damage(void) { KEEP(damage(player_at(bx), me)); }

/* ---- ani.c ---- */

// @lift 1317 near junk flags
void regs_face_other(void) { face_other(me); }
// @lift 1306 near junk flags
void regs_face_other_unless_2(void) { face_other_unless_2(me); }
// @lift 12B0 near junk zf
void regs_floor_reached(void) { is(floor_reached(me, cx, dx)); }
// @lift 10CA near junk ax dx flags
void regs_push_back(void) { cx = push_back(me); }
// @lift 1114 near junk ax cx dx flags
void regs_knock_down(void) { knock_down(me); }
// @lift 0BFD near junk ah flags
void regs_ani_hurt_pose(void) { uint8_t pose; KEEP(pose = ani_hurt_pose(object(si))); al = pose; }
// @lift 0C32 near junk es flags
void regs_ani_kind(void) { uint8_t kind; KEEP(kind = ani_kind(object(si))); ax = kind; }
// @lift 0C26 near junk flags
void regs_ani_attacks(void) { regs_ani_kind(); ax = ax & 0x20 ? 0xFFFF : 0; }
// @lift 0B7F near junk ah flags
void regs_ani_frame(void)
{
    int16_t x, y;
    uint8_t pose;
    KEEP(pose = ani_frame(me, &x, &y));
    al = pose; cx = x; dx = y;
}
// @lift 0AB1 near junk flags
void regs_ani_move(void) { int16_t x, y; KEEP(ani_move(object(si), &x, &y)); cx = x; dx = y; }
// @lift 09CF near junk cx dx bx si di bp es flags
void regs_part_show(void) { uint16_t sprite; KEEP(sprite = part_show(object(si), bp != 0)); ax = sprite; }
// @lift 09C1 near junk cx dx bx si di bp es flags
void regs_part_1(void) { bp = 0; regs_part_show(); }
// @lift 09C8 near junk cx dx bx si di bp es flags
void regs_part_2(void) { bp = 8; regs_part_show(); }
// @lift 0A8A near junk di flags
void regs_part_shadow(void)
{
    Object *o = object(si);
    part_shadow(o);
    if (o->flags & OBJ_SHOWN) ax = o->y;
}
// @lift 1172 near junk ax flags
void regs_move_limits(void) { int16_t x = cx, y = dx; KEEP(move_limits(me, &x, &y)); cx = x; dx = y; }
// @lift 0C5D near junk ax cx dx es flags
void regs_ani_step(void) { KEEP(ani_step(me, ch, cl)); }

/* ---- ai.c ---- */

// @lift 04FB near junk ax bx cx flags
void regs_ai_range(void) { ai_range(); }
// @lift 08D8 near junk flags
void regs_ai_info(void) { uint8_t v; KEEP(v = fighter_info(fighter_of(object(si))->fighter, ax, bx)); al = v; }
// @lift 073A near junk zf
void regs_ai_chance(void) { is(ai_chance(me)); }
// @lift 0645 near junk ah al_if_cf zf
void regs_ai_block(void) { move_or_none(ai_block(me)); }
// @lift 0623 near junk flags
void regs_ai_set_wait(void) { KEEP(ai_set_wait(me, al)); }
// @lift 08C6 near junk ah flags
void regs_ai_idle(void) { al = ai_idle(me); }
// @lift 068D near junk ah al_if_cf zf
void regs_ai_answer(void) { int move; KEEP(move = ai_answer(me)); move_or_none(move); }
// @lift 05B1 near junk ah flags
void regs_ai_attack(void) { uint8_t move; KEEP(move = ai_attack(me)); al = move; }
// @lift 0524 near junk ah flags
void regs_ai_choose(void) { uint8_t move; KEEP(move = ai_choose(me)); al = move; }
// @lift 075A near junk ah dx flags
void regs_ctl_move(void) { uint8_t move; KEEP(move = ctl_move(me, al)); al = move; }
// @lift 08FA near junk flags
void regs_ai_turned_action(void) { cl = fighter_turned_action(me, MOVE_FORWARDS, cl); }
// @lift 0920 near junk flags
void regs_ai_action_forwards(void) { cl = ai_action_forwards(me); }
// @lift 092B near junk flags
void regs_ai_action_back(void) { cl = ai_action_back(me); }
// @lift 0944 near junk flags
void regs_ai_load(void) { KEEP(ai_load(al)); }

/* ---- chr.c: each has a routine, called with bx: 0 a move is chosen, 2 an action begins, 4 each frame, 6 the action
 * ended, 8 he won. al: the move, ah the frame, ch the action ---- */
enum { WHEN_CHOSEN = 0, WHEN_BEGUN = 2, EACH_FRAME = 4, WHEN_WON = 8 };

// @lift 70EA near junk flags
void regs_shot_depths(void) { shot_depths(me); }

/* a routine of an object: a shot flies, or has hit something */
static void shot(void (*run)(Object *))
{
    Object *o = object(si);
    if (is_paused == 0xFF) return;
    const int16_t speed = shot_of(o)->speed;
    KEEP(run(o));
    ax = o->flags & OBJ_USED ? o->sprite : speed;
}
static void shot_hit(void (*run)(Object *), uint8_t move, uint8_t move_2)
{
    Object *o = object(si);
    const Fighter *owner = fighter_of(object(shot_of(o)->owner));
    KEEP(run(o));
    if (owner->move == move || owner->move == move_2) al = owner->frame;
}

/* one that may shoot. ax: how long he waits then */
static void frame(void (*run)(Player *, uint8_t, uint8_t))
{
    const int before = me->freeze;
    KEEP(run(me, al, ah));
    if (!before && me->freeze) { cx = ax; ax = me->freeze; }
}
/* the move he chose, or another. Then ah is his state, as that was looked at */
static void chosen(uint8_t move)
{
    if (move != al) ah = state_of(me);
    al = move;
}

// @lift 69A3 near junk flags
void regs_ryu_move(void) { uint8_t move; KEEP(move = ryu_move(me, al)); chosen(move); }
// @lift 69D7 near junk dx flags
void regs_ryu_frame(void) { frame(ryu_frame); }
// @lift 6993 near junk dx flags
void regs_ryu_special(void) { if (bx == WHEN_CHOSEN) regs_ryu_move(); else if (bx == EACH_FRAME) regs_ryu_frame(); }
// @lift 6A87 near junk cx dx bx di bp flags
void regs_ryu_shot(void) { shot(ryu_shot); }
// @lift 6ABD near junk cx dx bx di bp flags
void regs_ryu_shot_hit(void) { shot_hit(ryu_shot_hit, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

// @lift 6B03 near junk flags
void regs_dhalsim_move(void) { chosen(dhalsim_move(me, al)); }
// @lift 6B12 near junk flags
void regs_dhalsim_action(void) { KEEP(dhalsim_action(me, al)); }
// @lift 6B28 near junk dx flags
void regs_dhalsim_frame(void)
{
    const int had = his(me)->state & ANI_HAS_SHOT;
    frame(dhalsim_frame);
    if (!had && his(me)->state & ANI_HAS_SHOT && !me->freeze) {         /* the flame */
        cx = ax;
        ax = object(si)->colours + 0x2020;
        al = his(me)->player;
    }
}
// @lift 6AF3 near junk dx flags
void regs_dhalsim_special(void)
{
    if (bx == WHEN_CHOSEN) regs_dhalsim_move();
    else if (bx == WHEN_BEGUN) regs_dhalsim_action();
    else if (bx == EACH_FRAME) regs_dhalsim_frame();
}
// @lift 6C4F near junk cx dx bx di bp flags
void regs_dhalsim_flame(void)
{
    Object *o = object(si);
    const uint8_t frame = fighter_of(object(shot_of(o)->owner))->frame;
    KEEP(dhalsim_flame(o));
    ax = o->flags & OBJ_USED ? o->sprite : frame < 0x14 || frame > 0x34 ? frame : 0;
}
// @lift 6CB3 near junk cx dx bx di bp flags
void regs_dhalsim_shot(void) { shot(dhalsim_shot); }
// @lift 6CE9 near junk cx dx bx di bp flags
void regs_dhalsim_shot_hit(void) { shot_hit(dhalsim_shot_hit, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

// @lift 6D2F near junk flags
void regs_guile_move(void) { KEEP(guile_move(me, al)); }
// @lift 6D42 near junk dx flags
void regs_guile_frame(void) { frame(guile_frame); }
// @lift 6D1F near junk dx flags
void regs_guile_special(void) { if (bx == WHEN_CHOSEN) regs_guile_move(); else if (bx == EACH_FRAME) regs_guile_frame(); }
// @lift 6DF3 near junk cx dx bx di bp flags
void regs_guile_shot(void) { shot(guile_shot); }
// @lift 6E2D near junk cx dx bx di bp flags
void regs_guile_shot_hit(void) { shot_hit(guile_shot_hit, MOVE_SPECIAL_2, MOVE_SPECIAL_2); }

// @lift 6E73 near junk flags
void regs_blanka_move(void) { KEEP(blanka_move(al)); }
// @lift 6E91 near junk flags
void regs_blanka_wins(void) { KEEP(blanka_wins(ch)); }
// @lift 6E63 near junk flags
void regs_blanka_special(void) { if (bx == WHEN_CHOSEN) regs_blanka_move(); else if (bx == WHEN_WON) regs_blanka_wins(); }

// @lift 6EB4 near junk flags
void regs_sagat_move(void) { KEEP(sagat_move(me, al)); }
// @lift 6ED4 near junk dx flags
void regs_sagat_frame(void) { frame(sagat_frame); }
// @lift 6EA4 near junk dx flags
void regs_sagat_special(void) { if (bx == WHEN_CHOSEN) regs_sagat_move(); else if (bx == EACH_FRAME) regs_sagat_frame(); }
// @lift 6FA4 near junk cx dx bx di bp flags
void regs_sagat_shot(void) { shot(sagat_shot); }
// @lift 6FDA near junk cx dx bx di bp flags
void regs_sagat_shot_hit(void) { shot_hit(sagat_shot_hit, MOVE_SPECIAL_1, MOVE_SPECIAL_2); }

// @lift 7026 near junk flags
void regs_chun_li_move(void) { KEEP(chun_li_move(al)); }
// @lift 7039 near junk flags
void regs_chun_li_frame(void) { KEEP(chun_li_frame(me, al)); }
// @lift 705F near junk flags
void regs_chun_li_wins(void) { KEEP(chun_li_wins(ch)); }
// @lift 7016 near junk flags
void regs_chun_li_special(void)
{
    if (bx == WHEN_CHOSEN) regs_chun_li_move();
    else if (bx == EACH_FRAME) regs_chun_li_frame();
    else if (bx == WHEN_WON) regs_chun_li_wins();
}

// @lift 708B near junk flags
void regs_honda_move(void) { KEEP(honda_move(al)); }
// @lift 70A5 near junk flags
void regs_honda_wins(void) { KEEP(honda_wins(ch)); }
// @lift 707B near junk flags
void regs_honda_special(void) { if (bx == WHEN_CHOSEN) regs_honda_move(); else if (bx == WHEN_WON) regs_honda_wins(); }

// @lift 70C3 near junk flags
void regs_vega_move(void) { vega_move(al); }
// @lift 70CE near junk flags
void regs_vega_frame(void) { KEEP(vega_frame(al, ah)); }
// @lift 70B3 near junk flags
void regs_vega_special(void) { if (bx == WHEN_CHOSEN) regs_vega_move(); else if (bx == EACH_FRAME) regs_vega_frame(); }

// @lift 70E8 near
/* Zangief, Balrog and M. Bison have nothing */
void regs_no_special(void) { }

/* ---- hit.c. What touches is a box at ax, bx, cx wide and dx high, and the boxes are at di ---- */

/* carry: this one, at di */
static void touches(const Box *b) { set_cf(b != NULL); di = b ? address_of(b) : di + BOXES * sizeof *b; }

// @lift 281E near junk zf
void regs_hit_boxes(void) { touches(hit_boxes(ax, bx, cx, dx, boxes_at(di), si)); }
// @lift 2855 near junk zf
void regs_hit_circle(void) { touches(hit_circle(cx, dx, ax, boxes_at(di), si)); }
// @lift 28AE near junk zf
/* no carry: it is inside */
void regs_hit_shape(void) { is(!hit_shape(si, cx, dx)); }
// @lift 24EE near junk flags
void regs_obj_position(void) { int16_t x, y; obj_position(object(bx), &x, &y); ax = x; bx = y; }
// @lift 2712 near junk ax di es flags
void regs_hit_player_boxes(void) { KEEP(hit_player_boxes(player_at(bp), boxes_at(di))); }
// @lift 26B1 near junk flags
void regs_hit_star(void) { KEEP(hit_star(boxes_at(di))); }
// @lift 26F9 near junk bx flags
void regs_hit_star_run(void) { KEEP(hit_star_run(object(si))); }
// @lift 6566 near junk flags
void regs_car_reset(void) { car_reset(al); }
// @lift 6570 near junk zf
void regs_hit_car(void) { int hit; KEEP(hit = hit_car(ax, bx, cx, dx)); is(hit); }
// @lift 232B near junk ax bx cx dx es zf
void regs_hit_player_car(void) { int hit; KEEP(hit = hit_player_car(hitter_at(bp))); is(hit); }
// @lift 237D near junk ax bx cx dx si di es zf
void regs_hit_player_things(void) { is(hit_player_things(hitter_at(bp))); }
// @lift 23EA near junk ax bx cx dx si di es zf
void regs_hit_player_shots(void) { is(hit_player_shots(hitter_at(bp))); }

/* The rules. si attacks, di is hit, and carry says it is by a shot. Carry after: it misses. They change places if it
 * is the other way round */
static void rule(void)
{
    const int r = hit_rule(me, player_at(si), get_cf());
    if (r == RULE_HITS_BACK) { const uint16_t p = si; si = di; di = p; }
    set_cf(r == RULE_MISSES);
}
// @lift 22CB near junk zf
void rule_none(void) { rule(); }
// @lift 22CF near junk ax zf
void rule_chun_li(void) { rule(); }
// @lift 22E4 near junk ax zf
void rule_zangief(void) { rule(); }
// @lift 22F7 near junk ax zf
void rule_blanka(void) { rule(); }
// @lift 2302 near junk ax zf
void rule_vega(void) { rule(); }
// @lift 2312 near junk ax zf
void rule_m_bison(void) { rule(); }

// @lift 250D near junk ax bx cx dx si di flags
void regs_hit_players_touch(void) { hit_players_touch(hitter_at(bp)); }
// @lift 21A0 near junk ax bx cx dx si di es flags
void regs_hit_player(void) { KEEP(hit_player(hitter_at(bp))); }
// @lift 2594 near junk ax bx cx dx si di bp es flags
void regs_hit_shots(void) { hit_shots(); }
// @lift 2131 near junk es flags
void regs_hit_all(void) { KEEP(hit_all()); }
// @lift 212A near junk di flags
void regs_hit_load(void) { KEEP(hit_load()); }

// @lift 2959 near junk bp flags
void regs_piece_place(void) { piece_place(object(si), cx, dx, bp, ax & 0x80); }
// @lift 2970 near junk bx flags
void regs_piece_falls(void)
{
    const uint16_t y = object(si)->y + frame_time * 4;
    KEEP(piece_falls(object(si)));
    ax = y;
}
// @lift 2913 near junk bx cx dx di bp flags
void regs_piece_frame(void)
{
    Object *o = object(si);
    const uint16_t flags = V16(shot_of(o)->owner + shot_of(o)->step);
    KEEP(piece_frame(o));
    ax = flags;
}
// @lift 2990 near junk flags
void regs_dizzy_stars(void) { KEEP(dizzy_stars(me)); }
// @lift 29AB near junk bx cx dx di flags
void regs_dizzy_stars_run(void) { KEEP(dizzy_stars_run(object(si), al == 0x1F)); }
