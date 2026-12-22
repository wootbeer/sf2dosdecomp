/* ai.c - the computer player */
#include "x86.h"
#include "fight.h"
#include "six.h"
#include "boss.h"

#define ANSWER_CHANCES 0x3432           /* by fighter and level: words, how likely he answers an attack */
#define MOVES_BY_DIRECTION 0x23C        /* by state: 8 each */
#define OTHER_WAY 0x254                 /* the direction bits with left and right swapped */

#define fighters_apart V16(0x4C)
#define range_word V8(0x265)            /* the same times 2, to index word tables */
#define range_limit(n) V16(0x50 + (n) * 2)

// @lift 04FB near
/* how far apart the fighters are, in pixels and as a range from the table at ds:50h */
void ai_range(void)
{
    int16_t d = p_x(PLAYER_1) - p_x(PLAYER_2);
    ax = d < 0 ? -d : d;
    fighters_apart = ax;
    int n = 0;
    while (n < 8 && ax >= range_limit(n)) n++;
    range_word = n * 2;
    range = n;
    bx = n; cx = 8 - n;
    set_cf(0); set_zf(n == 0);
}

// @lift 08D8 near junk flags
/* al: entry bx of table ax/2 in the information on the object si's fighter (_aiGetInfo) */
void ai_info(void) { const Cpu keep = cpu; const uint8_t v = fighter_info(obj8(OBJ_FIGHTER), ax, bx); cpu = keep; al = v; }

uint8_t fighter_info(uint8_t fighter, uint16_t table, uint8_t n)
{
    const uint16_t info = res_open(fighter_ai(fighter)), v = M8(info, M16(info, table) + n);
    res_close(fighter_ai(fighter));
    return v;
}

// @lift 073A near
/* Carry: yes, by chance. How likely is by the object si's fighter and the player di's level */
void ai_chance(void)
{
    uint16_t a = ax, b = bx;
    bx = V8(si + OBJ_FIGHTER) << 3;
    bl += p_level(di) * 2;
    regs_rand_next();
    flags_cmp(ax & 0x7FFF, V16(ANSWER_CHANCES + bx));
    ax = a; bx = b;
}

// @lift 0645 near
/* Block the other player bx's attack? No carry: yes, with move al, 3Eh or 3Fh */
void ai_block(void)
{
    set_cf(1); set_zf(1);               /* no */
    if (!(p_flags(bx) & P_ATTACKS)) return;
    ax = p_flags(di) & P_STATE;
    if (ax == IN_AIR) return;
    ah = al;
    if ((p_flags2(di) & P2_JUST_HIT) && !(p_flags(di) & P_SHOT)) return;
    al = V8(si + OBJ_MOVE);
    if (al != MOVE_BLOCK_LOW && al != MOVE_BLOCK) {
        ah = p_flags(bx) & P_STATE;
        ai_chance();
        if (!get_cf()) { set_cf(1); return; }
        al = ah == STANDS ? MOVE_BLOCK : MOVE_BLOCK_LOW;
        set_zf(ah == STANDS);
    }
    set_cf(0);
}

// @lift 0623 near
/* the player di's wait before the next choice, after move al */
void ai_set_wait(void)
{
    uint16_t a = ax, b = bx;
    uint8_t move = al, wait = p_stun(di);
    if (move < MOVE_FORWARDS) {
        ax = 0xA; bx = move;
        ai_info();
        wait = al / 6;
        flags_logic(0);
    } else flags_cmp(move, MOVE_FORWARDS);
    p_stun(di) = wait;
    ax = a; bx = b;
}

// @lift 08C6 near junk flags
/* al: nothing to do, so stand or crouch */
void ai_idle(void)
{
    ax = p_flags(di) & P_STATE;
    ah = al;
    al = ah == CROUCHES ? MOVE_CROUCH : MOVE_STAND;
}

static void open_ai(uint16_t resource) { si = resource; regs_res_open(); }

// @lift 068D near junk zf
/* The other player bx attacks: what against it? No carry: move al, by chance a block. bp: the
 * fighter's information */
void ai_answer(void)
{
    set_cf(1);                          /* nothing */
    ax = p_flags(di) & P_STATE;
    if (ax == IN_AIR) return;
    ah = al;
    if ((p_flags2(di) & P2_JUST_HIT) && !(p_flags(di) & P_SHOT)) return;
    al = obj8(OBJ_MOVE);
    if (al == MOVE_BLOCK_LOW || al == MOVE_BLOCK) { set_cf(0); return; }
    ai_chance();
    if (get_cf()) {
        ah = p_flags(bx) & P_STATE;
        al = ah == STANDS ? MOVE_BLOCK : MOVE_BLOCK_LOW;
        set_cf(0);
        return;
    }
    const uint16_t a = ax, b = bx, s = si, e = es, other = p_obj(bx);
    uint16_t info = fighter_ai(V8(other + OBJ_FIGHTER));
    open_ai(info);
    uint16_t group = M8(es, M16(es, 0) + V8(other + OBJ_MOVE));
    si = info;
    regs_res_close();
    if (group) {
        open_ai(bp);
        regs_rand_next();
        ax &= 8;
        al = M8(es, M16(es, 4) + group * 16 + (a & 0xFF00) + range + ax);
        si = bp;
        regs_res_close();
    } else ax = a;
    bx = b; si = s; es = e;
    set_cf(!group || !al);
}

// @lift 05B1 near junk flags
/* al: the computer's next move, by chance from those for how far apart they are and his state */
void ai_attack(void)
{
    const uint16_t b = bx, c = cx, s = si, e = es;
    if (V8(p_obj(bx) + OBJ_ANI_FLAGS) & ANI_HAS_SHOT) {
        ai_answer();
        if (!get_cf()) return;
    }
    const uint16_t row = range * 24 + (p_flags(di) & P_STATE) * 8;
    do {
        regs_rand_next();
        ax = (ax & 7) + row;
        open_ai(bp);
        al = M8(es, M16(es, 6) + ax);
        si = bp;
        regs_res_close();
        if (!IS_SPECIAL(al) || p_level(di) >= 3) break;
        ah = p_last_move(di);           /* at the easy levels, not two special moves in a row */
    } while (IS_SPECIAL(ah));
    p_last_move(di) = al;
    bx = b; cx = c; si = s; es = e;
}

// @lift 0524 near junk flags
/* al: the computer's next move, and how long until the one after it */
void ai_choose(void)
{
    uint16_t p = bp;
    al = MOVE_STAND;
    if (ai_on == 0xFF) {
        bp = fighter_ai(obj8(OBJ_FIGHTER));
        set_cf(1);
        if ((p_flags(bx) & P_ATTACKS) && (al = p_flags(bx) & P_STATE) != IN_AIR) ai_answer();
        if (get_cf()) ai_attack();
        uint8_t move = al;
        int wait = (uint8_t)(p_level(di) ^ 7) >> 1, fighter = obj8(OBJ_FIGHTER);
        if (fighter >= VEGA) {          /* the bosses wait less */
            wait -= (fighter - VEGA) >> 1;
            if (wait < 0) wait = 0;
        }
        p_wait(di) = wait;
        p_block_wait(di) = 0;
        ah = obj8(OBJ_MOVE);
        if (ah >= MOVE_AIR_FIRST && ah <= MOVE_THROW_LAST) move = MOVE_STAND;
        if (obj8(OBJ_FACING) & 4) {     /* left and right are the other way round */
            if (move == MOVE_JUMP_LEFT) move = MOVE_JUMP_RIGHT;
            else if (move == MOVE_JUMP_RIGHT) move = MOVE_JUMP_LEFT;
        }
        al = move;
    }
    if (IS_JUMP(al)) p_wait(di) = 0;
    bp = p;
}

#define DIRECTION(bits) V8(0x2FDF + (bits))     /* of the 4 direction bits, 0 to 8, FFh: none */
enum { CTL_LEFT = 4, CTL_RIGHT = 8, CTL_BUTTON = 0x10, CTL_BUTTON_2 = 0x20 };

void log_add(void);                     /* ctl.c */

/* a boss (boss.h) near enough to throw the other */
static int can_throw(uint8_t held)
{
    const uint16_t other = di == PLAYER_1 ? PLAYER_2 : PLAYER_1;
    return (held & (CTL_LEFT | CTL_RIGHT)) && range < 2 && !(p_flags(other) & P_ABSENT) && (p_flags(other) & P_STATE) != IN_AIR;
}

/* al: the move of a boss for the controls al, a button with them. weak: he has two buttons. The strengths are by
 * direction, as the others' */
static void boss_controls(int weak)
{
    const uint8_t f = obj8(OBJ_FIGHTER), held = al & 0xF;
    const int state = p_flags(di) & P_STATE;
    int kick = weak && !(al & CTL_BUTTON_2), strength;
    if (held & 1) strength = BOSS_HEAVY;
    else if (held & 2) { strength = BOSS_LIGHT; if (!weak) kick = 1; }
    else if (held) strength = BOSS_MEDIUM;
    else strength = state == (kick ? STANDS : CROUCHES) ? BOSS_MEDIUM : BOSS_LIGHT;
    al = boss_move(f, state, kick, strength, can_throw(held));
}

/* six buttons (six.h): the direction of that strength, for the tables of moves. al: the
   controls. 0: it was one of the game's own buttons */
static int six_move(void)
{
    const int kicks = !(al & CTL_BUTTON_2), n = obj8(OBJ_PLAYER);
    const uint8_t pressed = kicks ? six.pressed[n] >> 3 : six.pressed[n] & SIX_PUNCHES;
    six.pressed[n] = 0;
    if (!pressed) return 0;
    if (obj8(OBJ_MOVE) == MOVE_RISE || obj8(OBJ_MOVE) == MOVE_GO_DOWN)
        obj8(OBJ_ANI_FLAGS) |= ANI_FREE;        /* do not lose it while he crouches down or gets up */
    const uint8_t held = obj8(OBJ_FACING) & 4 ? six.way[n] : V8(OTHER_WAY + six.way[n]);    /* as if he faced left */
    const uint8_t across = held & (CTL_LEFT | CTL_RIGHT);
    const uint8_t way = pressed & SIX_HP ? 1 | across : pressed & SIX_MP ? CTL_LEFT : 2 | across;
    uint16_t state = p_flags(di) & P_STATE;
    if (state != IN_AIR) state = held & 2 ? CROUCHES : STANDS;            /* what he wants to do now */
    if (boss.on && IS_BOSS(obj8(OBJ_FIGHTER))) {
        al = boss_move(obj8(OBJ_FIGHTER), state, kicks, pressed & SIX_HP ? BOSS_HEAVY : pressed & SIX_MP ? BOSS_MEDIUM : BOSS_LIGHT, can_throw(held));
        return 1;
    }
    const uint16_t table = kicks ? 0x14 : 0x12, row = DIRECTION(way) * 8 + state * 64;
    const uint8_t fighter = obj8(OBJ_FIGHTER);
    si = fighter_ai(fighter);
    regs_res_open();
    al = M8(es, M16(es, table) + row + range);
    const int must_touch = al == 0xC && fighter == DHALSIM && bodies_touch != 0xFF;     /* Dhalsim: he would do nothing */
    if (must_touch || (al >= MOVE_THROW && al <= MOVE_HOLD_LAST && !across))        /* a throw needs a direction */
        al = M8(es, M16(es, table) + row + 7);
    regs_res_close();
    return 1;
}

/* al: the move of the controls al, read by the player as he stands. bp: the controls */
static void move_of_controls(void)
{
    ah = p_flags(bx);
    bx = DIRECTION(al & 0xF);
    if (bl == 8) { ai_idle(); return; }
    if (bl == 0xFF) bl = 0;
    if (simple_controls != 0xFF) {
        al &= 0x7F;
        if (!al) { al = MOVE_STAND; return; }
        if (!(al & CTL_BUTTON)) {
            if ((ah & P_ATTACKS) && (ah = p_flags(di) & P_STATE) != IN_AIR
                && (al & (obj8(OBJ_FACING) & 4 ? CTL_LEFT : CTL_RIGHT))) {      /* back: block */
                al = ah == STANDS ? MOVE_BLOCK : MOVE_BLOCK_LOW;
                return;
            }
            ax = (p_flags(di) & P_STATE) * 8;
            al = V8(MOVES_BY_DIRECTION + bl + ax);
            return;
        }
    }
    if (!(obj8(OBJ_FACING) & 4)) {      /* as if he faced left */
        al = (al & 0xF0) | V8(OTHER_WAY + (al & 0xF));
        bl = DIRECTION(al & 0xF);
        if (bl == 0xFF) bl = 0;
    }
    const uint16_t a = ax, b = bx, d = di, s = si;
    if (six.on && six.pressed[obj8(OBJ_PLAYER)]) {      /* the log is a tick behind: the button would be missing */
        al = ctl_last(bp); di = obj8(OBJ_PLAYER) ? LOG_2 : LOG_1;
        regs_log_add();
    }
    ah = obj8(OBJ_PLAYER);
    mirror_steps = obj8(OBJ_FACING) & 4 ? 0 : 0xFF;
    const int is_boss = boss.on && IS_BOSS(obj8(OBJ_FIGHTER));
    if (is_boss) {
        cl = boss_special(obj8(OBJ_FIGHTER), ah);
        set_cf(cl != 0);
        cl -= MOVE_SPECIAL_FIRST;
    } else {
        si = 0x78 + obj8(OBJ_FIGHTER) * 4;
        regs_ctl_find_special();
    }
    ax = a; bx = b; di = d; si = s;
    if (get_cf()) {
        cl += MOVE_SPECIAL_FIRST;
        al = cl;
        ah = obj8(OBJ_FIGHTER);
        if (ah == ZANGIEF && al == MOVE_SPECIAL_2) al = MOVE_HOLD_LAST;
        return;
    }
    if (six.on && six_move()) return;
    if (is_boss) { boss_controls(ctl_state(bp) & 4); return; }
    uint16_t row, table, state = p_flags(di) & P_STATE;
    const int weak = ctl_state(bp) & 4;
    if (!(al & 0xF)) {
        row = state * 2 + (!weak ? 0 : al & CTL_BUTTON_2 ? 6 : 12);
        table = 0xE;
    } else {
        row = bx * 8 + range + state * 64;
        table = !weak ? 0x10 : al & CTL_BUTTON_2 ? 0x12 : 0x14;
    }
    si = fighter_ai(obj8(OBJ_FIGHTER));
    regs_res_open();
    ax = table;
    al = M8(es, M16(es, table) + row);
    regs_res_close();
}

// @lift 075A near junk dx flags
/* al: the move of the controls al. Forwards and back are swapped if he faces left */
void ctl_move(void)
{
    uint16_t b = bx, c = cx, s = si, e = es;
    move_of_controls();
    bx = b; cx = c; si = s; es = e;
    if (!(obj8(OBJ_FACING) & 4)) return;
    ah = MOVE_BACK;
    if (al == MOVE_FORWARDS) al = ah;
    else if (al == MOVE_BACK) { ah = MOVE_FORWARDS; al = ah; }
}

// @lift 08FA near junk flags
/* cl is 80h or more: the action depends on which way he faces */
void ai_turned_action(void)
{
    if (cl < 0x80) fatal(0x0902);       /* Info (CL) is < 080h */
    uint16_t which = (uint8_t)(cl - 0x80) * 2;
    call_asm(M16(lift_code_seg, 0x918 + which));
}

// @lift 0920 near junk flags
void ai_action_forwards(void) { cl = obj8(OBJ_FACING) & 4 ? 3 : 2; }

// @lift 092B near junk flags
void ai_action_back(void) { cl = obj8(OBJ_FACING) & 4 ? 2 : 3; }

// @lift 0944 near junk flags
/* load all that fighter al needs */
void ai_load(void)
{
    Cpu keep = cpu;
    const uint16_t f = al, poses = fighter_poses(f), animations = fighter_animations(f);
    mem_keep_choice();
    mem_dos_only();
    si = fighter_ai(f); regs_res_load();
    di = fighter_files(f); regs_res_load_list();
    si = poses; regs_res_open();
    const uint16_t pose_seg = es;
    si = animations; regs_res_open();
    mem_choice_back();
    for (int i = 0; i < 64; i++)
        for (uint16_t frame = M16(es, i * 4); M8(es, frame) != 0xFF; frame += 4) {
            uint16_t pose = M8(es, frame) * 42;
            si = M16(pose_seg, pose); regs_res_load();
            si = M16(pose_seg, pose + 8); regs_res_load();
        }
    si = animations; regs_res_close();
    si = poses; regs_res_close();
    cpu = keep;
}
