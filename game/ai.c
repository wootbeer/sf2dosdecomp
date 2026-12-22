/* ai.c - the computer player, and which move the controls give.
 *
 * What a fighter does is in his information, a resource. It begins with the addresses of its tables:
 *   0  by the other's move: which group of answers                4  the groups: 16 by range and chance
 *   2  a move's action                                             6  the computer's attacks, by state, range and chance
 *   0Eh to 14h  the moves of the controls, by state, direction and range; and those of INFO_ in fight.h */
#include "memory.h"
#include "controls.h"
#include "fight_own.h"
#include "six.h"
#include "boss.h"

enum { INFO_GROUPS = 0, INFO_ANSWERS = 4, INFO_ATTACKS = 6,
       INFO_NEUTRAL = 0xE, INFO_BUTTON = 0x10, INFO_PUNCHES = 0x12, INFO_KICKS = 0x14 };

#define answer_chance(f, level) V16(0x3432 + (f) * 8 + (level) * 2)     /* how likely he answers an attack, of 8000h */
#define move_by_direction(state, way) V8(0x23C + (state) * 8 + (way))
#define other_way(bits) V8(0x254 + (bits))      /* the direction bits with left and right swapped */
#define direction(bits) V8(0x2FDF + (bits))     /* of the 4 direction bits: 0 to 7, 8 for none, FFh for what cannot be */
#define specials_of(f) (0x78 + (f) * 4)         /* the steps of his special moves */

#define fighters_apart V16(0x4C)
#define range_word V8(0x265)            /* the same times 2, to index word tables */
#define range_limit(n) V16(0x50 + (n) * 2)

/* ---- what is known ---- */

/* how far apart the fighters are, in pixels and as a range */
void ai_range(void)
{
    const int16_t d = player_1->x - player_2->x;
    fighters_apart = d < 0 ? -d : d;
    int n = 0;
    while (n < 8 && fighters_apart >= range_limit(n)) n++;
    range_word = n * 2;
    range = n;
}

/* (_aiGetInfo) */
uint8_t fighter_info(uint8_t fighter, uint16_t table, uint8_t n)
{
    const uint16_t info = res_open(fighter_ai(fighter)), v = M8(info, M16(info, table) + n);
    res_close(fighter_ai(fighter));
    return v;
}

/* load all that he needs, and the sprites of all his animations */
void ai_load(uint8_t fighter)
{
    enum { ANIMATIONS = 64, POSE_SIZE = 42 };
    const uint16_t poses = fighter_poses(fighter), animations = fighter_animations(fighter);
    mem_keep_choice();
    mem_dos_only();
    res_load(fighter_ai(fighter));
    res_load_list(fighter_files(fighter));
    const uint16_t pose_seg = res_open(poses), seg = res_open(animations);
    mem_choice_back();
    for (int i = 0; i < ANIMATIONS; i++)
        for (uint16_t frame = M16(seg, i * 4); M8(seg, frame) != 0xFF; frame += 4) {
            const uint16_t pose = M8(seg, frame) * POSE_SIZE;
            res_load(M16(pose_seg, pose));
            res_load(M16(pose_seg, pose + 8));
        }
    res_close(animations);
    res_close(poses);
}

/* ---- the computer ---- */

/* by chance: does he see what to do? */
int ai_chance(const Player *me) { return (rand_next() & 0x7FFF) < answer_chance(his(me)->fighter, me->level); }

static uint8_t block_against(const Player *him) { return state_of(him) == STANDS ? MOVE_BLOCK : MOVE_BLOCK_LOW; }
static int is_blocking(const Player *me) { return his(me)->move == MOVE_BLOCK || his(me)->move == MOVE_BLOCK_LOW; }

/* not in the air, or when he was just hit, unless that was a shot */
static int can_answer(const Player *me)
{
    return state_of(me) != IN_AIR && (!(me->flags2 & P2_JUST_HIT) || me->flags & P_SHOT);
}

/* block the other's attack? */
int ai_block(const Player *me)
{
    const Player *him = other_of(me);
    if (!(him->flags & P_ATTACKS) || !can_answer(me)) return NO_MOVE;
    if (is_blocking(me)) return his(me)->move;
    return ai_chance(me) ? block_against(him) : NO_MOVE;
}

/* The other attacks: what against it? */
int ai_answer(Player *me)
{
    const Player *him = other_of(me);
    if (!can_answer(me)) return NO_MOVE;
    if (is_blocking(me)) return his(me)->move;
    if (ai_chance(me)) return block_against(him);
    const uint16_t theirs = fighter_ai(his(him)->fighter);
    uint16_t seg = res_open(theirs);
    const uint8_t group = M8(seg, M16(seg, INFO_GROUPS) + his(him)->move);
    res_close(theirs);
    if (!group) return NO_MOVE;
    const uint16_t mine = fighter_ai(his(me)->fighter);
    seg = res_open(mine);
    const int second = rand_next() & 8;
    const uint8_t move = M8(seg, M16(seg, INFO_ANSWERS) + group * 16 + state_of(me) * 256 + range + second);
    res_close(mine);
    return move ? move : NO_MOVE;
}

/* A move by chance, from those for his state and how far apart they are */
uint8_t ai_attack(Player *me)
{
    if (his(other_of(me))->state & ANI_HAS_SHOT) {
        const int answer = ai_answer(me);
        if (answer != NO_MOVE) return answer;
    }
    const uint16_t info = fighter_ai(his(me)->fighter), row = range * 24 + state_of(me) * 8;
    uint8_t move;
    do {
        const int n = rand_next() & 7;
        const uint16_t seg = res_open(info);
        move = M8(seg, M16(seg, INFO_ATTACKS) + row + n);
        res_close(info);
    } while (IS_SPECIAL(move) && me->level < 3 && IS_SPECIAL(me->last_move));   /* at the easy levels, not two in a row */
    me->last_move = move;
    return move;
}

/* and how long until the one after it */
uint8_t ai_choose(Player *me)
{
    const Player *him = other_of(me);
    const Fighter *f = his(me);
    uint8_t move = MOVE_STAND;
    if (ai_on == 0xFF) {
        const int answer = him->flags & P_ATTACKS && state_of(him) != IN_AIR ? ai_answer(me) : NO_MOVE;
        move = answer == NO_MOVE ? ai_attack(me) : answer;
        int wait = (uint8_t)(me->level ^ 7) >> 1;
        if (f->fighter >= VEGA) wait -= (f->fighter - VEGA) >> 1;       /* the bosses wait less */
        me->wait = wait < 0 ? 0 : wait;
        me->block_wait = 0;
        if (f->move >= MOVE_AIR_FIRST && f->move <= MOVE_THROW_LAST) move = MOVE_STAND;
        if (object_of(me)->facing & TO_LEFT) {
            if (move == MOVE_JUMP_LEFT) move = MOVE_JUMP_RIGHT;
            else if (move == MOVE_JUMP_RIGHT) move = MOVE_JUMP_LEFT;
        }
    }
    if (IS_JUMP(move)) me->wait = 0;
    return move;
}

/* his wait before he can choose again, after this move */
void ai_set_wait(Player *me, uint8_t move)
{
    if (move < MOVE_FORWARDS) me->stun = fighter_info(his(me)->fighter, INFO_DAMAGE, move) / 6;
}

uint8_t ai_idle(const Player *me) { return state_of(me) == CROUCHES ? MOVE_CROUCH : MOVE_STAND; }

/* the actions for forwards and back depend on the way he faces */
uint8_t ai_action_forwards(const Player *me) { return object_of(me)->facing & TO_LEFT ? 3 : 2; }
uint8_t ai_action_back(const Player *me) { return object_of(me)->facing & TO_LEFT ? 2 : 3; }

/* ---- the moves of the controls ---- */

/* an extra: a boss (boss.h) near enough to throw the other */
static int can_throw(const Player *me, uint8_t held)
{
    const Player *him = other_of(me);
    return held & (CTL_LEFT | CTL_RIGHT) && range < 2 && !(him->flags & P_ABSENT) && state_of(him) != IN_AIR;
}

/* The move of a boss for a button. The strengths are by direction, as the others' */
static uint8_t boss_controls(const Player *me, uint8_t pressed, int two_buttons)
{
    const uint8_t held = pressed & CTL_DIRECTIONS;
    int kick = two_buttons && !(pressed & CTL_PUNCH), strength;
    if (held & CTL_UP) strength = BOSS_HEAVY;
    else if (held & CTL_DOWN) { strength = BOSS_LIGHT; if (!two_buttons) kick = 1; }
    else if (held) strength = BOSS_MEDIUM;
    else strength = state_of(me) == (kick ? STANDS : CROUCHES) ? BOSS_MEDIUM : BOSS_LIGHT;
    return boss_move(his(me)->fighter, state_of(me), kick, strength, can_throw(me, held));
}

/* An extra, six buttons (six.h): the tables have the strengths by direction, so use the direction of the one pressed.
 * NO_MOVE: it was one of the game's own buttons */
static int six_move(Player *me, uint8_t pressed)
{
    Fighter *f = his(me);
    const int kicks = !(pressed & CTL_PUNCH), n = f->player;
    const uint8_t buttons = kicks ? six.pressed[n] >> 3 : six.pressed[n] & SIX_PUNCHES;
    six.pressed[n] = 0;
    if (!buttons) return NO_MOVE;
    /* do not lose it while he crouches down or gets up */
    if (f->move == MOVE_RISE || f->move == MOVE_GO_DOWN) f->state |= ANI_FREE;
    /* as if he faced left */
    const uint8_t held = object_of(me)->facing & TO_LEFT ? six.way[n] : other_way(six.way[n]);
    const uint8_t across = held & (CTL_LEFT | CTL_RIGHT);
    const uint8_t way = buttons & SIX_HP ? CTL_UP | across : buttons & SIX_MP ? CTL_LEFT : CTL_DOWN | across;
    int state = state_of(me);
    if (state != IN_AIR) state = held & CTL_DOWN ? CROUCHES : STANDS;   /* what he wants to do now */
    if (boss.on && IS_BOSS(f->fighter)) {
        const int strength = buttons & SIX_HP ? BOSS_HEAVY : buttons & SIX_MP ? BOSS_MEDIUM : BOSS_LIGHT;
        return boss_move(f->fighter, state, kicks, strength, can_throw(me, held));
    }
    const uint16_t info = fighter_ai(f->fighter), seg = res_open(info);
    const uint16_t row = M16(seg, kicks ? INFO_KICKS : INFO_PUNCHES) + direction(way) * 8 + state * 64;
    uint8_t move = M8(seg, row + range);
    const int does_nothing = move == PRESSES_HEAD && f->fighter == DHALSIM && bodies_touch != 0xFF;
    const int is_throw = move >= MOVE_THROW && move <= MOVE_HOLD_LAST;
    if (does_nothing || (is_throw && !across)) move = M8(seg, row + 7);         /* a throw needs a direction */
    res_close(info);
    return move;
}

/* a special move he just did, or NO_MOVE */
static int special_done(const Player *me, const Controls *c)
{
    const Fighter *f = his(me);
    /* the log is a tick behind: the button would be missing */
    if (six.on && six.pressed[f->player]) log_add(f->player, c->last);
    mirror_steps = object_of(me)->facing & TO_LEFT ? 0 : 0xFF;
    if (boss.on && IS_BOSS(f->fighter)) {
        const uint8_t move = boss_special(f->fighter, f->player);
        return move ? move : NO_MOVE;
    }
    const int n = ctl_find_special(f->player, specials_of(f->fighter));
    if (n < 0) return NO_MOVE;
    return f->fighter == ZANGIEF && n == 1 ? MOVE_HOLD_LAST : MOVE_SPECIAL_FIRST + n;
}

/* as the player reads the controls, whichever way he faces */
static uint8_t move_of_controls(Player *me, uint8_t pressed)
{
    const Player *him = other_of(me);
    const Fighter *f = his(me);
    const Controls *c = controls_of(f->player);
    const int left = object_of(me)->facing & TO_LEFT, state = state_of(me), two_buttons = c->state & CTL_IS_TWO_BUTTONS;
    uint8_t way = direction(pressed & CTL_DIRECTIONS);
    if (way == 8) return ai_idle(me);
    if (way == 0xFF) way = 0;
    if (simple_controls != 0xFF) {
        pressed &= 0x7F;
        if (!pressed) return MOVE_STAND;
        if (!(pressed & CTL_BUTTON)) {
            const int back = pressed & (left ? CTL_LEFT : CTL_RIGHT);
            if (him->flags & P_ATTACKS && state != IN_AIR && back) return state == STANDS ? MOVE_BLOCK : MOVE_BLOCK_LOW;
            return move_by_direction(state, way);
        }
    }
    if (!left) {                        /* as if he faced left */
        pressed = (pressed & 0xF0) | other_way(pressed & CTL_DIRECTIONS);
        way = direction(pressed & CTL_DIRECTIONS);
        if (way == 0xFF) way = 0;
    }
    int move = special_done(me, c);
    if (move != NO_MOVE) return move;
    if (six.on && (move = six_move(me, pressed)) != NO_MOVE) return move;
    if (boss.on && IS_BOSS(f->fighter)) return boss_controls(me, pressed, two_buttons);

    const int punch = pressed & CTL_PUNCH;
    uint16_t table, entry;
    if (pressed & CTL_DIRECTIONS) {
        table = !two_buttons ? INFO_BUTTON : punch ? INFO_PUNCHES : INFO_KICKS;
        entry = way * 8 + range + state * 64;
    } else {
        table = INFO_NEUTRAL;
        entry = state * 2 + (!two_buttons ? 0 : punch ? 6 : 12);
    }
    return fighter_info(f->fighter, table, entry);
}

/* The move for what is pressed. Forwards and back are swapped if he faces left */
uint8_t ctl_move(Player *me, uint8_t pressed)
{
    const uint8_t move = move_of_controls(me, pressed);
    if (!(object_of(me)->facing & TO_LEFT)) return move;
    return move == MOVE_FORWARDS ? MOVE_BACK : move == MOVE_BACK ? MOVE_FORWARDS : move;
}
