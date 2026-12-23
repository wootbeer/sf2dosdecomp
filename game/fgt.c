/* fgt.c - the two fighters: put on the stage, and what each does in a frame.
 *
 * Each frame a fighter's object runs fighter_run. That finds out what happened to him, or else which move he wants,
 * from his controls or the computer (ai.c). A move has an action, and ani.c shows it */
#include "memory.h"
#include "controls.h"
#include "fight_own.h"
#include "train.h"
#include "cheat.h"
#include "stop.h"
#include "boss.h"
#include "watch.h"

#define fighter_colours_of(f) V16(0x3C11 + (f))         /* resources */
#define fighter_colours_2(f) V16(0x3C29 + (f))
#define shot_colours(f) V16(0x3C41 + (f))
#define dizzy_ends(level) V8(0x3C59 + (level))
#define knocks_down(f) V8(0x3CC4 + ((f) >> 1))          /* the move of each fighter that does */
#define can_hold(f, n) V8(0x3C64 + (uint8_t)((f) * 4 + (n)))    /* 1: he has it */
#define hit_move V8(0x43BA)
#define dizzies_less V8(0x43BB)         /* FFh: the one who hits is one of the three whose hits do */
/* the routines of the objects */
#define FIGHTER_RUN 0x7665
#define PART_1_RUN 0x9C1
#define PART_2_RUN 0x9C8
#define SHADOW_RUN 0xA8A
enum { BEFORE_FIRST = 0xFF };           /* no action yet */
enum { DIZZY_FROM = 0x32 };

static int is_human(const Player *p) { return controls_of(his(p)->player)->kind != KIND_NONE; }

/* ---- the start of a round ---- */

/* His colours, from this palette entry on, and those of his shots. The second of two the same has his others */
void fighter_colours(uint8_t fighter, int player, uint8_t first)
{
    pal_load(both_same == 0xFF && player ? fighter_colours_2(fighter) : fighter_colours_of(fighter), first, 16);
    if (shot_colours(fighter)) pal_load(shot_colours(fighter), first + 32, 16);
}

/* He is drawn in two parts, and a shadow */
static void add_parts(const Object *whole, uint16_t colours)
{
    for (int second = 0; second < 2; second++) {
        Object *part = obj_add_big(second ? PART_2_RUN : PART_1_RUN);
        part->on = address_of(whole);
        part->flags |= OBJ_RELATIVE;
        part->colours = colours;
    }
    Object *shadow = obj_add(SHADOW_RUN);
    shadow->on = address_of(whole);
    shadow->depth = 0x70;
    shadow->colours = 0x1010;
    shadow->flags |= OBJ_RELATIVE | OBJ_SMALL;
    shadow->sprite = SPR_SHAD0001;
}

/* Player 0 or 1 is this fighter. IS_ABSENT with it: there is nobody */
void fighter_begin(int player, uint8_t fighter, int16_t from_middle, uint8_t depth)
{
    Player *p = player ? player_2 : player_1;
    const int absent = fighter & IS_ABSENT;
    const uint16_t colours = (player * 16 + 0x30) * 0x101;
    fighter &= ~IS_ABSENT;
    p->flags = P_SCORE_CHANGED | STANDS | (absent ? P_ABSENT : 0);
    p->flags2 = 0;
    p->health = p->health_shown = 100;
    p->health_drawn = 0;
    p->wait = 2;
    p->block_wait = 0;
    p->freeze = p->stun = p->stun_next = p->dizzy = 0;
    p->last_move = 0xFF;
    p->x = absent ? 152 : camera_x + 160 + from_middle;
    p->y = FLOOR;

    Object *o = obj_add(FIGHTER_RUN);
    Fighter *f = fighter_of(o);
    p->obj = address_of(o);
    o->depth = depth;
    o->facing = player ? 0 : TO_LEFT;
    o->flags |= (player ? 0 : OBJ_FLIP_X) | (absent ? OBJ_ASLEEP : 0);
    o->colours = colours;
    f->pose = 0x7D;
    f->frame = 0;
    f->hit_action = 0xFF;
    f->player = player;
    f->fighter = fighter;
    f->action = ACTION(ACT_STAND);
    f->sub = 0;
    f->old_action = f->old_sub = BEFORE_FIRST;
    f->state = STANDS;
    f->move = MOVE_STAND;

    add_parts(o, colours);
    if (!absent) fighter_colours(fighter, player, colours);
}

void fighter_load(uint8_t fighter) { if (!(fighter & IS_ABSENT)) ai_load(fighter); }

void fighters_begin(uint8_t fighter_1, uint8_t fighter_2)
{
    camera_x = stage >= CARS ? 0 : 160;
    camera_y = -32;
    camera_moved = 0;
    both_same = fighter_1 == fighter_2 ? 0xFF : 0;
    fighter_begin(0, fighter_1, -80, 0x20);
    fighter_begin(1, fighter_2, 80, 0x28);
    fighter_load(fighter_1);
    fighter_load(fighter_2);
}

/* ---- the camera ---- */

/* is he at the edge of the screen, or the end of the stage? */
void fighter_edges(Player *me)
{
    const int16_t x = me->x - camera_x;
    me->flags &= ~(P_AT_LEFT | P_AT_RIGHT);
    me->flags2 &= ~(P2_END_LEFT | P2_END_RIGHT | P2_DONE);
    if (x <= 48) {
        me->flags |= P_AT_LEFT;
        if (!camera_x) me->flags2 |= P2_END_LEFT;
    }
    if (x >= 272) {
        me->flags |= P_AT_RIGHT;
        if (camera_x == camera_max) me->flags2 |= P2_END_RIGHT;
    }
}

void fighters_camera(uint16_t *x, uint16_t *y)
{
    if (camera_moved == 0xFF) { camera_x = camera_next; camera_moved = 0; }
    fighter_edges(player_1);
    fighter_edges(player_2);
    *x = camera_x;
    *y = -32;
    if (follows_jumps != 0xFF) return;
    int up = 192 - (player_1->y < player_2->y ? player_1->y : player_2->y);     /* when one of them jumps */
    if (up > 128) up = 128;
    if (up > 0) *y = (up >> 2) - 32;
    camera_y = *y;
}

/* ---- moves and actions ---- */

/* go on with his action. At the bonus stages the other stays beside him */
void fighter_step(Player *me)
{
    Player *him = other_of(me);
    Fighter *f = his(me);
    ani_step(me, f->action, f->sub);
    f->old_action = f->action;
    f->old_sub = f->sub;
    if (me->flags & P_ABSENT || stage < CARS) return;
    him->x = me->x + (him->x < me->x ? -79 : 79);
}

/* how long a hit of that move counts */
void fighter_hit_time(Player *me, uint8_t move)
{
    me->hit_time = fighter_info(his(me)->fighter, INFO_HIT_TIME, move);
    me->flags &= ~P_HAS_HIT;
}

/* walking has a second part of its action that says which way: 80h is forwards, 81h back */
uint8_t fighter_turned_action(const Player *me, uint8_t move, uint8_t sub)
{
    if (move != MOVE_FORWARDS && move != MOVE_BACK) return sub;
    if (sub < 0x80) fatal(0x0902);      /* Info (CL) is < 080h */
    return sub == 0x80 ? ai_action_forwards(me) : ai_action_back(me);
}

/* he does that move from now */
void fighter_set_move(Player *me, uint8_t move, uint8_t action, uint8_t sub)
{
    Fighter *f = his(me);
    if (move != f->move) {
        if (move == MOVE_FORWARDS || move == MOVE_BACK) {
            me->wait = 0;
            me->block_wait = (rand_next() & 7) + 2;
        }
        f->hit_action = 0xFF;
        if (move < MOVE_FORWARDS && move != MOVE_HURT) {
            if (move == MOVE_THROW) f->state &= ~ANI_FLIES;
            fighter_hit_time(me, move);
            me->stun = 0;
        }
    }
    f->move = move;
    f->action = ACTION(action);
    f->sub = fighter_turned_action(me, move, sub);
    if (!me->freeze) face_other_unless_2(me);
}

/* he is hurt, falls or wins */
void fighter_react(Player *me, uint8_t action)
{
    his(me)->state &= ~ANI_FLIES;
    fighter_set_move(me, MOVE_HURT, action, 0);
}

/* The action of a move. A move without one has that of the move before it (_logGetANIMove) */
void fighter_action(const Player *me, uint8_t move, uint8_t *action, uint8_t *sub)
{
    if (move > MOVE_LAST) fatal(0x7BE7);        /* A.I. move out of range */
    const uint16_t info = fighter_ai(his(me)->fighter), seg = res_open(info), table = M16(seg, INFO_ACTIONS);
    int n = move;
    while (!M16(seg, table + n * 2)) if (--n < 0) fatal(0x7C12);        /* No valid 'XLAT' table entry */
    *action = M8(seg, table + n * 2);
    *sub = move < MOVE_FORWARDS ? 0 : M8(seg, table + n * 2 + 1);
    res_close(info);
}

/* unless it is a block */
void fighter_block_action(Player *me, uint8_t move, uint8_t *action, uint8_t *sub)
{
    me->flags &= ~P_BLOCKS;
    if (move != MOVE_BLOCK && move != MOVE_BLOCK_LOW) return;
    *action = move == MOVE_BLOCK ? ACT_BLOCK : ACT_BLOCK_LOW;
    *sub = 0;
    me->flags |= P_BLOCKS;
}

void fighter_begin_move(Player *me, uint8_t move)
{
    uint8_t action, sub;
    move = special_move(me, move);
    fighter_action(me, move, &action, &sub);
    fighter_block_action(me, move, &action, &sub);
    fighter_set_move(me, move, action, sub);
}

/* ---- what happened to him. Each returns 1 if that says what he does, and he chooses nothing ---- */

static int is_throw(uint8_t move) { return move >= MOVE_THROW && move <= MOVE_HOLD_LAST; }

/* Enough hits and he falls, or gets up with stars over his head. It wears off by itself */
int fighter_is_dizzy(Player *me)
{
    const Fighter *f = his(me);
    if (me->flags & P_OVER) return 0;
    if (me->dizzy < DIZZY_FROM) {
        if (!me->dizzy || frame_odd != 0xFF) return 0;
        me->dizzy--;
        if (!(me->flags2 & P2_DIZZY) || me->dizzy >= dizzy_ends(me->level)) return 0;
        me->flags2 &= ~P2_DIZZY;
        fighter_react(me, ACT_STAND);
        return 1;
    }
    if (!(f->state & ANI_ENDED)) return 0;
    const int fell = f->action == ACTION(ACT_HURT_IN_AIR) || f->action == ACTION(ACT_FALL) || f->action == ACTION(ACT_BURNS);
    if (fell || is_throw(me->hit_by)) {
        me->dizzy = DIZZY_FROM - 1;
        me->flags2 |= P2_DIZZY;
        dizzy_stars(me);
        fighter_react(me, ACT_DIZZY);
    } else {
        me->dizzy = DIZZY_FROM + 1;
        fighter_react(me, ACT_FALL);
    }
    return 1;
}

static void round_ends(Player *me)
{
    me->flags |= P_OVER;
    me->flags2 &= ~(P2_THROWN | P2_HURT_AFTER | P2_FALLS);
}

int fighter_has_won(Player *me)
{
    if (!(me->flags & P_WON)) return 0;
    if (me->flags & P_OVER) return 1;
    round_ends(me);
    const uint8_t action = s_wins(his(me)->player ? SIDE_2 : SIDE_1) ? ACT_WINS : ACT_WINS_ROUND;
    special_wins(me, action);
    fighter_react(me, action);
    return 1;
}

int fighter_is_out(Player *me)
{
    if (me->flags & P_OVER) return 1;
    if (me->health) return 0;
    round_over = 0xFF;
    round_ends(me);
    fighter_react(me, ACT_FALL);
    return 1;
}

/* a hit counts for some frames */
void fighter_hit_timer(Player *me)
{
    if (me->flags & P_HAS_HIT && me->hit_time && --me->hit_time) me->flags &= ~P_HAS_HIT;
}

/* he blocks, and as high as the other stands. In the air he has to stand */
static int has_blocked(const Player *me)
{
    const int by = state_of(other_of(me)), state = state_of(me);
    return me->flags & P_BLOCKS && !IS_SPECIAL(me->hit_by) && (by == IN_AIR ? state == STANDS : state == by);
}

int fighter_was_hit(Player *me)
{
    Player *him = other_of(me);
    if (!(me->flags & P_WAS_HIT)) return 0;
    me->flags2 |= P2_JUST_HIT;
    me->flags &= ~P_WAS_HIT;
    uint8_t action = ACT_BURNS;
    if (!(me->flags2 & P2_BURNT)) {
        if (has_blocked(me)) return 0;
        damage(him, me);
        score_hit(him, me);
        me->wait = me->stun = me->block_wait = me->stun_next = 0;
        if (me->flags2 & P2_DIZZY) { me->dizzy = 0; me->flags2 &= ~P2_DIZZY; }
        const uint8_t by = his(him)->fighter, move = me->hit_by;
        if (move == knocks_down(by)) action = ACT_FALL;
        else if (IS_SPECIAL(move) && me->flags & P_BLOCKS) return 0;
        else if (IS_SPECIAL(move) && (by == M_BISON || by == DHALSIM)) action = ACT_BURNS;
        else if (by == BLANKA && move == MOVE_SPECIAL_1) action = ACT_SHOCKED;
        else {
            face_other(me);
            action = ACT_HURT + state_of(me);
            if (state_of(me) != IN_AIR) me->y = FLOOR;
        }
    }
    if (action == ACT_BURNS) me->flags2 &= P2_BURNT;    /* the original's mistake: this keeps it and clears the rest */
    fighter_react(me, action);
    return 1;
}

/* ---- which move he wants ---- */

/* what he holds, and the buttons since he was last asked */
static uint8_t read_controls(Controls *c)
{
    cli();
    const uint8_t pressed = c->now | c->buttons;
    c->buttons = 0;
    sti();
    c->state &= ~CTL_IS_NEW;
    return pressed;
}

/* the computer. NO_MOVE: he goes on as he is */
static int computer_chooses(Player *me)
{
    int move;
    if (me->block_wait) {
        me->block_wait--;
        move = ai_block(me);
        if (move == NO_MOVE) return NO_MOVE;
    } else if (me->wait) {
        me->wait--;
        if (state_of(me) == IN_AIR) return NO_MOVE;
        move = ai_block(me);
        if (move == NO_MOVE) return ai_idle(me);
    } else move = ai_choose(me);
    me->controls = 0;
    return move;
}

int fighter_choose(Player *me)
{
    int move;
    Controls *c = controls_of(his(me)->player);
    if (me->stun) { me->stun--; move = ai_idle(me); }
    else if (me->flags2 & P2_WATCHES) move = ai_idle(me);
    else if (me->flags2 & P2_THROWN) return NO_MOVE;
    else if (c->kind == KIND_NONE) move = computer_chooses(me);
    else if (me->flags2 & P2_NO_INPUT) move = ai_idle(me);
    else {
        me->controls = read_controls(c);
        fighter_car_side(me, me->controls);
        move = ctl_move(me, me->controls);
    }
    if (move == NO_MOVE) return NO_MOVE;
    me->flags2 &= ~P2_JUST_HIT;
    me->flags &= ~P_SHOT;
    return move;
}

/* ---- and whether he can ---- */

enum { GOES_ON = 0, IS_DONE = 1 };      /* IS_DONE: not even his action goes on this frame */

/* the height is not looked at: the original's mistake */
static int near_other(const Player *me)
{
    const int16_t d = me->x - other_of(me)->x;
    return (uint16_t)(d < 0 ? -d : d) < 80;
}

/* change places before a throw */
static void swap_places(Player *me)
{
    Player *him = other_of(me);
    Object *a = object_of(me), *b = object_of(him);
    const int16_t x = me->x;
    const uint16_t flags = a->flags;
    const uint8_t facing = a->facing;
    me->x = him->x; him->x = x;
    a->flags = b->flags; b->flags = flags;
    a->facing = b->facing; b->facing = facing;
}

static int grab(Player *me, uint8_t move)
{
    fighter_begin_move(me, move);
    fighter_step(me);
    fighter_throw(me);
    me->freeze = 0;
    return IS_DONE;
}

/* some of their holds throw the other way round */
static int throws_back(uint8_t f, uint8_t move)
{
    if (move == MOVE_HOLD_1) return f == CHUN_LI || f == ZANGIEF || f == GUILE;
    return move == MOVE_HOLD_2 && (f == CHUN_LI || f == ZANGIEF || f == KEN);
}

static int hold(Player *me, uint8_t move)
{
    const uint8_t f = his(me)->fighter;
    if (can_hold(f, move - MOVE_HOLD_FIRST) == 1) {
        const int forwards = me->controls & (object_of(me)->facing & TO_LEFT ? CTL_RIGHT : CTL_LEFT);
        if (throws_back(f, move) ? !forwards : forwards) swap_places(me);
    }
    return grab(me, move);
}

static int throw_in_air(Player *me, uint8_t move)
{
    const Player *him = other_of(me);
    if (state_of(him) != IN_AIR) return state_of(him) < IN_AIR ? IS_DONE : GOES_ON;
    if (IS_SPECIAL(his(him)->move)) return his(him)->move < MOVE_SPECIAL_LAST ? IS_DONE : GOES_ON;
    return near_other(me) ? grab(me, move) : GOES_ON;
}

static int in_air_move(uint8_t move) { return move >= MOVE_AIR_FIRST && move <= MOVE_THROW_LAST; }

int fighter_try_move(Player *me, uint8_t move)
{
    const Player *him = other_of(me);
    Fighter *f = his(me);
    if (move == MOVE_JUMP_LEFT_TOO) move = MOVE_JUMP_LEFT;
    if (move == MOVE_JUMP_RIGHT_TOO) move = MOVE_JUMP_RIGHT;
    const uint8_t state = f->state, now = f->move;
    if (state & ANI_NEW && !(state & ANI_FREE)) return GOES_ON;
    if (!me->freeze) face_other_unless_2(me);

    if (move != MOVE_BLOCK && move != MOVE_BLOCK_LOW && move != MOVE_FORWARDS && move != MOVE_BACK) {
        if (IS_JUMP(now) && !(state & ANI_ENDED) && !in_air_move(move)) return move < MOVE_AIR_FIRST ? IS_DONE : GOES_ON;
        if (IS_JUMP(move) && move == now) {     /* the same jump again */
            f->old_action = BEFORE_FIRST;
            face_other(me);
        }
        if (me->flags & P2_THROWN && !IS_SPECIAL(move)) {       /* the original's mistake: that is a bit of flags2 */
            const int in_air = (state & P_STATE) == IN_AIR;
            const int stays = in_air && (IS_JUMP(move) || move == MOVE_STAND || move == MOVE_CROUCH);
            if (in_air && !stays) {
                if (!in_air_move(now)) return now < MOVE_AIR_FIRST ? IS_DONE : GOES_ON;
                if (!(state & ANI_ENDED)) return GOES_ON;
            }
            if (!stays) move = ai_idle(me);
        }
    }

    if (move == MOVE_THROW) return throw_in_air(me, move);
    if (move >= MOVE_HOLD_FIRST && move <= MOVE_HOLD_LAST) {
        if (!(him->flags & P_ABSENT) && state_of(him) != IN_AIR && near_other(me)) return hold(me, move);
        move = ai_idle(me);
    }
    fighter_begin_move(me, move);
    return GOES_ON;
}

/* what he does now */
int fighter_think(Player *me)
{
    if (fighter_is_dizzy(me) || fighter_has_won(me) || fighter_is_out(me)) return GOES_ON;
    fighter_hit_timer(me);
    if (fighter_was_hit(me)) return GOES_ON;
    const int move = fighter_choose(me);
    return move == NO_MOVE ? GOES_ON : fighter_try_move(me, move);
}

/* an extra: training (train.h) */
uint8_t training;
static uint8_t since_hit[2];            /* frames */
static void train(Player *me)
{
    uint8_t *since = &since_hit[his(me)->player];
    if (*since < 10) ++*since;
    else if (stage < CARS) me->health = 100;
}

/* his object's routine, each frame */
void fighter_run(Object *o)
{
    Player *me = player_of(o), *him = other_of(me);
    if (is_paused == 0xFF || me->flags & P_ABSENT) return;
    if (training) train(me);
    if (all_still) {                    /* but the camera may move */
        o->x = me->x - camera_x;
        o->y = me->y + back_scroll_y;
        return;
    }
    /* the one who throws goes first */
    if (me->flags2 & P2_THROWN && !(him->flags2 & P2_DONE)) fighter_run(object_of(him));
    if (me->flags2 & P2_DONE) return;
    if (fighter_think(me) == GOES_ON) fighter_step(me);
    o->x = me->x - camera_x;
    o->y = me->y + back_scroll_y;
    me->flags2 |= P2_DONE;
}

/* ---- throws ---- */

/* He throws the other, by the move he is in. How is in that move's information */
void fighter_throw(Player *me)
{
    enum { HOW_ACTION = 0x1F, HOW_CARRIED = 0x20, HOW_FALLS = 0x40, HOW_HURT_AFTER = 0x80 };
    Player *him = other_of(me);
    Fighter *thrown = his(him);
    const Fighter *f = his(me);
    play_sound(SOUND_CHUCK);
    const uint8_t how = fighter_info(f->fighter, INFO_ACTIONS, f->move * 2 + 1), n = how & HOW_ACTION;
    object_of(me)->depth = 0x20;
    object_of(him)->depth = 0x28;
    him->hit_by = f->move;
    him->x = me->x;
    him->y = how & HOW_CARRIED ? me->y : FLOOR;
    him->flags &= ~P_WAS_HIT;
    him->wait = him->stun = him->block_wait = him->stun_next = 0;
    if (him->flags2 & P2_DIZZY) him->dizzy = 0;
    him->flags2 &= ~(P2_DIZZY | P2_CARRIED | P2_HURT_AFTER | P2_FALLS);
    him->flags2 |= P2_THROWN;
    if (how & HOW_CARRIED) { him->flags2 |= P2_CARRIED; thrown->speed_x &= 0xFFFF; thrown->speed_y &= 0xFFFF; }
    if (how & HOW_FALLS) him->flags2 |= P2_FALLS;
    if (how & HOW_HURT_AFTER) him->flags2 |= P2_HURT_AFTER;
    fighter_react(him, n == 0 ? 0xC : n == 1 ? 0x1B : n + 0x20);
    fighter_step(him);
}

/* at the bonus stages, the other "player" stands beside him, where he points */
void fighter_car_side(Player *me, uint8_t pressed)
{
    if (stage < CARS || !(pressed & (CTL_LEFT | CTL_RIGHT))) return;
    other_of(me)->x = me->x + (pressed & CTL_RIGHT ? 79 : -79);
}

/* ---- damage ---- */

/* an extra: cheats (cheat.h). What he has left after a hit */
Cheats cheats;
static int8_t cheat_health(const Player *by, const Player *hit, uint8_t move, int8_t left)
{
    if (in_demo == 0xFF) return left;
    if (cheats.never_hurt >> his(hit)->player & 1) return hit->health;
    const int blocked = hit->flags & P_BLOCKS && IS_SPECIAL(move);
    return cheats.one_hit >> his(by)->player & 1 && !blocked ? 0 : left;
}

/* an extra: hit stop (stop.h) */
uint8_t hit_stop, all_still;
static void stop_begin(uint8_t points, int8_t left)
{
    enum { HARD = 17 };                 /* a light hit takes about 8 */
    if (hit_stop && in_demo != 0xFF) stop_left = !left ? 3 : points >= HARD ? 2 : 1;
}

/* `hit` is hurt, by the move in hit_by */
void damage(Player *by, Player *hit)
{
    enum { NEARLY_OUT = 0x19 };
    if (stage >= CARS) return;
    const uint8_t move = hit->hit_by, f = his(by)->fighter;
    hit_move = move;
    uint8_t strength = fighter_info(f, INFO_DAMAGE, move);
    if (boss.on && IS_BOSS(f) && is_human(by)) strength = boss_damage(f, move);
    hit->stun_next = (strength / 5) | 1;
    strength *= 2;
    if (!is_human(hit)) strength = strength * 0xD9 >> 8;        /* the computer is hurt less */
    dizzies_less = f == E_HONDA || f == DHALSIM || f == BLANKA ? 0xFF : 0;
    uint8_t extra = by->level * 3;
    if (dizzies_less && move == MOVE_HOLD_1) extra >>= 1;
    uint8_t points = strength + extra;
    if ((int8_t)points <= 0) points = 1;
    if (hit->flags & P_BLOCKS && IS_SPECIAL(move)) points = 6;
    points >>= 1;
    if (!(hit->flags2 & P2_DIZZY)) hit->dizzy += dizzies_less ? points >> 1 : points;
    int8_t health = hit->health - points;
    if (health < 0) health = 0;
    health = cheat_health(by, hit, move, health);
    if (training) { since_hit[his(hit)->player] = 0; if (health < NEARLY_OUT) health = NEARLY_OUT; }
    hit->health = health;
    stop_begin(points, health);
    WATCH(WATCH_HIT, his(hit)->player, points, health, 0);
    if (health < NEARLY_OUT) low_health = 0xFF;
}
