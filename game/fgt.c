/* fgt.c - the two fighters: put on the stage, and each frame of them */
#include "x86.h"
#include "fight.h"
#include "train.h"
#include "boss.h"
#include "watch.h"

#define FIGHTER_COLOURS 0x3C11          /* resources, by fighter */
#define FIGHTER_COLOURS_2 0x3C29
#define shot_colours(f) V16(0x3C41 + (f))
#define TURNED_ACTIONS 0x3BEF           /* those that depend on the way he faces: 4 bytes: action, routine. FFh ends them */
#define dizzy_ends(level) V8(0x3C59 + (level))
#define knocks_down(f) V8(0x3CC4 + ((f) >> 1))          /* the move of each fighter that does */
#define can_hold(f, n) V8(0x3C64 + (uint8_t)((f) * 4 + (n)))    /* 1: he has it */
#define hit_move V8(0x43BA)
#define dizzies_less V8(0x43BB)         /* FFh: the one who hits is one of the three whose hits do */
#define FIGHTER_RUN 0x7665

/* ---- the start of a round ---- */

// @lift 7588 near junk flags
/* the colours of fighter al for player ah, from palette entry dl. The second of two the same has his
 * other colours */
void fighter_colours(void)
{
    uint16_t a = ax, b = bx, c = cx, s = si;
    si = V16((both_same == 0xFF && ah ? FIGHTER_COLOURS_2 : FIGHTER_COLOURS) + al);
    bx = dl;
    cx = 16;
    regs_pal_load();
    si = shot_colours(al);              /* and of his shots */
    if (si) { bx += 32; regs_pal_load(); }
    ax = a; bx = b; cx = c; si = s;
}

// @lift 746E near junk ax bx cx dx si di es flags
/* Player bp, number ah, is fighter al (80h: nobody), at bx from the middle. cl: his objects' depth */
void fighter_begin(void)
{
    const uint16_t p = bp;
    const int absent = al & 0x80;
    p_flags(p) = 0x201;
    p_flags2(p) = 0;
    p_health(p) = 100;
    p_wait(p) = 2;
    p_freeze(p) = 0;
    p_stun(p) = 0;
    p_block_wait(p) = 0;
    V8(p + 0x15) = 0;
    p_dizzy(p) = 0;
    p_stun_next(p) = 0;
    p_last_move(p) = 0xFF;
    V8(p + 0x16) = 100;
    bx += camera_x + 160;
    if (absent) { p_flags(p) |= P_ABSENT; bx = 152; }
    p_x(p) = bx;
    p_y(p) = 200;
    al &= 0x7F;
    dl = ah * 16 + 0x30;
    dh = dl;

    di = FIGHTER_RUN; regs_obj_add();             /* himself. He is not drawn: his parts are */
    bx = si;
    obj8(OBJ_DEPTH) = cl;
    obj8(OBJ_FACING) = 0;
    if (!ah) { obj16(OBJ_FLAGS) |= OBJ_FLIP_X; obj8(OBJ_FACING) |= 4; }
    obj16(OBJ_COLOURS) = dx;
    obj8(OBJ_POSE) = 0x7D;
    obj8(OBJ_FRAME) = 0;
    obj8(OBJ_HIT_ACTION) = 0xFF;
    obj8(OBJ_PLAYER) = ah;
    obj8(OBJ_FIGHTER) = al;
    obj8(OBJ_ACTION) = 0x18;
    obj8(OBJ_SUB) = 0;
    obj8(OBJ_OLD_ACTION) = 0xFF;
    obj8(OBJ_OLD_SUB) = 0xFF;
    obj8(OBJ_ANI_FLAGS) = 1;
    obj8(OBJ_MOVE) = MOVE_STAND;
    p_obj(p) = bx;
    if (absent) obj16(OBJ_FLAGS) |= OBJ_ASLEEP;

    for (int part = 0; part < 2; part++) {
        di = part ? 0x9C8 : 0x9C1; regs_obj_add_big();
        obj16(OBJ_ON) = bx;
        obj16(OBJ_FLAGS) |= OBJ_RELATIVE;
        obj16(OBJ_COLOURS) = dx;
    }
    di = 0xA8A; regs_obj_add();
    obj16(OBJ_ON) = bx;
    obj8(OBJ_DEPTH) = 0x70;
    obj16(OBJ_COLOURS) = 0x1010;
    obj16(OBJ_FLAGS) |= OBJ_RELATIVE | OBJ_SMALL;
    obj_sprite = SPR_SHAD0001;
    if (!absent) fighter_colours();
}

// @lift 7466 near junk flags
/* load fighter al, unless it is nobody */
void fighter_load(void)
{
    if (!(al & 0x80)) ai_load();
}

// @lift 7416 near junk ax bx cx dx si di bp es flags
/* a round of fighters al and ah */
void regs_fighters_begin(void)
{
    const uint16_t both = ax;
    camera_x = stage >= CARS ? 0 : 160;
    camera_y = -32;
    camera_moved = 0;
    both_same = al == ah ? 0xFF : 0;
    ah = 0;
    bx = -80; bp = PLAYER_1; cl = 0x20;
    fighter_begin();
    ax = both;
    al = ah; ah = 1;
    bx = 80; bp = PLAYER_2; cl = 0x28;
    fighter_begin();
    ax = both; fighter_load();
    al = ah; fighter_load();
}

// @lift 7413 near
void fighters_ready(void) { al = 0; flags_logic(0); }

/* ---- each frame ---- */

// @lift 7620 near junk flags
/* is the player di at the edge of the screen, or the end of the stage? */
void fighter_edges(void)
{
    p_flags(di) &= ~(P_AT_LEFT | P_AT_RIGHT);
    p_flags2(di) &= ~(P2_END_LEFT | P2_END_RIGHT | P2_DONE);
    ax = p_x(di) - camera_x;
    if ((int16_t)ax <= 48) {
        p_flags(di) |= P_AT_LEFT;
        if (!camera_x) p_flags2(di) |= P2_END_LEFT;
    }
    if ((int16_t)ax >= 272) {
        p_flags(di) |= P_AT_RIGHT;
        ax = camera_x;
        if (ax == camera_max) p_flags2(di) |= P2_END_RIGHT;
    }
}

// @lift 75C5 near junk cx flags
/* move the camera. ax, bx: where it is */
void regs_fighters_camera(void)
{
    if (camera_moved == 0xFF) { camera_x = camera_next; camera_moved = 0; }
    di = PLAYER_1; fighter_edges();
    di = PLAYER_2; fighter_edges();
    ax = camera_x;
    di = PLAYER_1; si = PLAYER_2;
    bx = -32;
    if (follows_jumps != 0xFF) return;
    int16_t top = p_y(di), other = p_y(si);
    if (other < top) top = other;
    top -= 192;
    if (top < 0) {                      /* up, when one of them jumps */
        uint16_t up = -top;
        if (up > 128) up = 128;
        bx = (up >> 2) - 32;
    }
    camera_y = bx;
}

// @lift 76E0 near junk zf
/* some moves have a routine for their action */
void fighter_turned_action(void)
{
    uint16_t p = bp;
    bp = TURNED_ACTIONS;
    do {
        if (al == V8(bp)) { call_asm(V16(bp + 2)); break; }
        bp += 4;
    } while (V8(bp) != 0xFF);
    bp = p;
}

// @lift 76FC near junk cx dx es flags
/* go on with his action */
void fighter_step(void)
{
    ch = obj8(OBJ_ACTION); cl = obj8(OBJ_SUB);
    ax = ch;
    ani_step();
    ah = obj8(OBJ_ACTION); al = obj8(OBJ_SUB);
    obj8(OBJ_OLD_ACTION) = ah;
    obj8(OBJ_OLD_SUB) = al;
    if ((p_flags(di) & P_ABSENT) || stage < CARS) return;
    p_x(bx) = p_x(di) + ((int16_t)(p_x(bx) - p_x(di)) < 0 ? -79 : 79);
}

// @lift 7C9E near junk flags
/* how long a hit of move al counts */
void fighter_hit_time(void)
{
    uint16_t a = ax, b = bx;
    bx = al; ax = 0xC;
    ai_info();
    p_hit_time(di) = al;
    p_flags(di) &= ~P_HAS_HIT;
    ax = a; bx = b;
}

// @lift 7C4C near junk flags
/* he does move al from now: action ch, cl */
void fighter_set_move(void)
{
    if (al != obj8(OBJ_MOVE)) {
        if (al == MOVE_FORWARDS || al == MOVE_BACK) {
            uint16_t a = ax;
            p_wait(di) = 0;
            regs_rand_next();
            p_block_wait(di) = (al & 7) + 2;
            ax = a;
        }
        obj8(OBJ_HIT_ACTION) = 0xFF;
        if (al != MOVE_HURT && al < MOVE_FORWARDS) {
            if (al == MOVE_THROW) obj8(OBJ_ANI_FLAGS) &= ~ANI_FLIES;
            fighter_hit_time();
            p_stun(di) = 0;
        }
    }
    obj8(OBJ_MOVE) = al;
    ch <<= 2;
    fighter_turned_action();
    obj8(OBJ_ACTION) = ch;
    obj8(OBJ_SUB) = cl;
    if (!p_freeze(di)) face_other_unless_2();
}

// @lift 7BD7 near junk flags
/* he is hurt, falls or wins: action ch */
void fighter_react(void)
{
    al = MOVE_HURT;
    cl = 0;
    obj8(OBJ_ANI_FLAGS) &= ~ANI_FLIES;
    fighter_set_move();
}

// @lift 7BE1 near junk flags
/* ch, cl: the action of move al. A move without one is the one before it (_logGetANIMove) */
void fighter_action(void)
{
    if (al > MOVE_LAST) fatal(0x7BE7);  /* A.I. move out of range */
    uint16_t b = bx, s = si, e = es;
    si = fighter_ai(obj8(OBJ_FIGHTER));
    regs_res_open();
    uint16_t table = M16(es, 2);
    bx = al * 2 + 2;
    do {
        bx -= 2;
        if ((int16_t)bx < 0) fatal(0x7C12); /* No valid 'XLAT' table entry */
        ch = M8(es, table + bx);
        cl = M8(es, table + bx + 1);
    } while (!cx);
    regs_res_close();
    if (al < MOVE_FORWARDS) cl = 0;
    bx = b; si = s; es = e;
}

// @lift 7C31 near junk flags
/* unless it is a block */
void fighter_block_action(void)
{
    p_flags(di) &= ~P_BLOCKS;
    if (al != MOVE_BLOCK && al != MOVE_BLOCK_LOW) return;
    ch = al - MOVE_BLOCK + ACT_BLOCK;
    cl = 0;
    p_flags(di) |= P_BLOCKS;
}

// @lift 7BB6 near junk zf
/* begin move al */
void fighter_begin_move(void)
{
    fighter_special(0);
    fighter_action();
    fighter_block_action();
    fighter_set_move();
    set_cf(0);
}

/* Each of the next six returns 1 if it chose what he does, and the rest are left out. The original
 * then returns to its caller's caller */
#define SKIP_REST() (ax = pop16(), set_cf(0))

static int is_dizzy(void)
{
    if (p_flags(di) & P_OVER) return 0;
    if (p_dizzy(di) >= 0x32) {
        if (!(obj8(OBJ_ANI_FLAGS) & ANI_ENDED)) return 0;
        uint8_t action = obj8(OBJ_ACTION);
        int stars = action == ACTION(ACT_HURT_IN_AIR) || action == ACTION(ACT_FALL) || action == ACTION(ACT_BURNS);
        if (!stars) { al = p_hit_by(di); stars = al >= MOVE_THROW && al <= MOVE_HOLD_LAST; }
        if (stars) {
            p_dizzy(di) = 0x31;
            p_flags2(di) |= P2_DIZZY;
            dizzy_stars();
            ch = ACT_DIZZY;
        } else {
            p_dizzy(di) = 0x33;
            ch = ACT_FALL;
        }
    } else {                            /* it wears off */
        al = p_dizzy(di);
        if (!al || frame_odd != 0xFF) return 0;
        p_dizzy(di) = --al;
        if (!(p_flags2(di) & P2_DIZZY) || al >= dizzy_ends(p_level(di))) return 0;
        p_flags2(di) &= ~P2_DIZZY;
        ch = ACT_STAND;
    }
    fighter_react();
    return 1;
}

static int has_won(void)
{
    if (!(p_flags(di) & P_WON)) return 0;
    if (p_flags(di) & P_OVER) return 1;
    p_flags(di) |= P_OVER;
    p_flags2(di) &= ~(P2_THROWN | P2_HURT_AFTER | P2_FALLS);
    ch = V8((obj8(OBJ_PLAYER) ? SIDE_2 : SIDE_1) + 1) ? ACT_WINS : ACT_WINS_ROUND;
    fighter_special(8);
    fighter_react();
    return 1;
}

static int is_out(void)
{
    if (!(p_flags(di) & P_OVER)) {
        if (p_health(di)) return 0;
        round_over = 0xFF;
        p_flags(di) |= P_OVER;
        p_flags2(di) &= ~(P2_THROWN | P2_HURT_AFTER | P2_FALLS);
        ch = ACT_FALL;
        fighter_react();
    }
    return 1;
}

static int was_hit(void)
{
    if (!(p_flags(di) & P_WAS_HIT)) return 0;
    p_flags2(di) |= P2_JUST_HIT;
    p_flags(di) &= ~P_WAS_HIT;
    int burnt = p_flags2(di) & P2_BURNT;
    if (!burnt) {
        al = p_hit_by(di);
        if (!IS_SPECIAL(al) && (p_flags(di) & P_BLOCKS)) {      /* did he block it? */
            ah = p_flags(di) & P_STATE;
            ch = p_flags(bx) & P_STATE;
            if (ch == IN_AIR ? ah == STANDS : ah == ch) return 0;
        }
        uint16_t s = si;
        si = p_obj(bx);
        damage();
        regs_score_hit();
        si = s;
        p_wait(di) = p_stun(di) = p_block_wait(di) = p_stun_next(di) = 0;
        if (p_flags2(di) & P2_DIZZY) { p_dizzy(di) = 0; p_flags2(di) &= ~P2_DIZZY; }
        al = p_hit_by(di);
        ah = V8(p_obj(bx) + OBJ_FIGHTER);
        if (al == knocks_down(ah)) ch = ACT_FALL;     /* that fighter's move that knocks down */
        else {
            if (IS_SPECIAL(al) && (p_flags(di) & P_BLOCKS)) return 0;
            if (IS_SPECIAL(al) && (ah == M_BISON || ah == DHALSIM)) burnt = 1;
            else if (ah == BLANKA && al == MOVE_SPECIAL_1) ch = ACT_SHOCKED;
            else {
                face_other();
                ch = p_flags(di) & P_STATE;
                if (ch != IN_AIR) p_y(di) = 200;
            }
        }
    }
    if (burnt) {
        ch = ACT_BURNS;
        p_flags2(di) &= P2_BURNT;       /* the original's mistake: this keeps it and clears the rest */
    }
    fighter_react();
    return 1;
}

/* al: the move he wants, from the controls (bp) or the computer */
static int choose_move(void)
{
    if (p_stun(di)) { p_stun(di)--; ai_idle(); }
    else if (p_flags2(di) & P2_WATCHES) ai_idle();
    else if (p_flags2(di) & P2_THROWN) return 1;
    else if (ctl_kind(bp)) {
        if (p_flags2(di) & P2_NO_INPUT) ai_idle();
        else {
            al = ctl_now(bp);
            cli();
            al |= ctl_buttons(bp);
            ctl_buttons(bp) = 0;
            sti();
            ctl_state(bp) &= ~8;
            p_controls(di) = al;
            p_last_move(di) = ah;       /* whatever is in it. Only the computer's is ever used */
            fighter_car_side();
            ctl_move();
        }
    } else {
        int chosen = 1;
        if (p_block_wait(di)) {
            al = p_block_wait(di)--;
            ai_block();
            if (get_cf()) return 1;
        } else if (p_wait(di)) {
            p_wait(di)--;
            ax = p_flags(di) & P_STATE;
            if (al == IN_AIR) return 1;
            ai_block();
            if (get_cf()) { ai_idle(); chosen = 0; }
        } else ai_choose();
        if (chosen) p_controls(di) = 0;
    }
    p_flags2(di) &= ~P2_JUST_HIT;
    p_flags(di) &= ~P_SHOT;
    return 0;
}

/* no carry: he stays as he is, but goes on. Carry: he does not even do that this frame */
static void not_now(int cf) { set_cf(cf); }

static int near_other(void)
{
    int16_t d = p_x(di) - p_x(bx);
    cx = d < 0 ? -d : d;
    return cx < 80;                     /* the height is not looked at: the original's mistake */
}

/* change places before a throw */
static void swap_places(void)
{
    const uint16_t other = p_obj(bx);
    uint16_t x = p_x(di), flags = obj16(OBJ_FLAGS);
    uint8_t facing = obj8(OBJ_FACING);
    p_x(di) = p_x(bx); p_x(bx) = x;
    obj16(OBJ_FLAGS) = V16(other + OBJ_FLAGS); V16(other + OBJ_FLAGS) = flags;
    obj8(OBJ_FACING) = V8(other + OBJ_FACING); V8(other + OBJ_FACING) = facing;
}

static void grab(void)
{
    fighter_begin_move();
    fighter_step();
    fighter_throw();
    p_freeze(di) = 0;
    set_cf(1);
}

/* begin move al if he can. Carry: his frame is done */
static void try_move(void)
{
    if (al == MOVE_JUMP_LEFT_TOO) al = MOVE_JUMP_LEFT;
    if (al == MOVE_JUMP_RIGHT_TOO) al = MOVE_JUMP_RIGHT;
    ah = obj8(OBJ_ANI_FLAGS);
    cl = obj8(OBJ_MOVE);
    if ((ah & ANI_NEW) && !(ah & ANI_FREE)) { not_now(0); return; }
    if (!p_freeze(di)) face_other_unless_2();

    if (al != MOVE_BLOCK_LOW && al != MOVE_BLOCK && al != MOVE_FORWARDS && al != MOVE_BACK) {
        if (IS_JUMP(cl) && !(ah & ANI_ENDED) && (al < MOVE_AIR_FIRST || al > MOVE_THROW_LAST)) { not_now(al < MOVE_AIR_FIRST); return; }
        if (IS_JUMP(al) && al == cl) {  /* the same jump again */
            obj8(OBJ_OLD_ACTION) = 0xFF;
            face_other();
        }
        if ((p_flags(di) & P2_THROWN) && !IS_SPECIAL(al)) {
            int stays = 0;
            dl = ah & P_STATE;
            if (dl == IN_AIR) {
                stays = IS_JUMP(al) || al == MOVE_STAND || al == MOVE_CROUCH;
                if (!stays && (cl < MOVE_AIR_FIRST || cl > MOVE_THROW_LAST)) { not_now(cl < MOVE_AIR_FIRST); return; }
                if (!stays && !(ah & ANI_ENDED)) { not_now(0); return; }
            }
            if (!stays) ai_idle();
        }
    }

    if (al == MOVE_THROW) {
        ah = p_flags(bx) & P_STATE;
        if (ah != IN_AIR) { not_now(ah < IN_AIR); return; }
        ah = V8(p_obj(bx) + OBJ_MOVE);
        if (IS_SPECIAL(ah)) { not_now(ah < MOVE_SPECIAL_LAST); return; }
        if (near_other()) grab();
        else not_now(0);
        return;
    }
    if (al >= MOVE_HOLD_FIRST && al <= MOVE_HOLD_LAST) {
        if (!(p_flags(bx) & P_ABSENT) && (ah = p_flags(bx) & P_STATE) != IN_AIR && near_other()) {
            const uint8_t f = obj8(OBJ_FIGHTER);
            if (can_hold(f, al - MOVE_HOLD_FIRST) == 1) {
                uint8_t forwards = obj8(OBJ_FACING) & 4 ? 8 : 4;
                int held = p_controls(di) & forwards;
                /* some of their throws are the other way round */
                int turned = al == MOVE_HOLD_1 ? f == CHUN_LI || f == ZANGIEF || f == GUILE
                    : al == MOVE_HOLD_2 ? f == CHUN_LI || f == ZANGIEF || f == KEN : 0;
                if (turned ? !held : held) swap_places();
            }
            grab();
            return;
        }
        ai_idle();
    }
    fighter_begin_move();
}

// @lift 7737 near skips junk ax cx dx es flags
void fighter_dizzy(void) { if (is_dizzy()) SKIP_REST(); }

// @lift 77B3 near skips junk ax cx dx es flags
void fighter_won(void) { if (has_won()) SKIP_REST(); }

// @lift 7803 near skips junk ax cx dx es flags
void fighter_out(void) { if (is_out()) SKIP_REST(); }

// @lift 7830 near junk flags
void fighter_hit_timer(void)
{
    if (!(p_flags(di) & P_HAS_HIT)) return;
    al = p_hit_time(di);
    if (al && --p_hit_time(di)) p_flags(di) &= ~P_HAS_HIT;
}

// @lift 7849 near skips junk ax cx dx es flags
void fighter_was_hit(void) { if (was_hit()) SKIP_REST(); }

// @lift 7929 near skips junk cx dx es flags
void fighter_choose(void) { if (choose_move()) SKIP_REST(); }

// @lift 79B7 near junk ax cx dx es zf
void fighter_try_move(void) { try_move(); }

// @lift 76CA near junk ax cx dx es zf
/* What he does now. Carry: his frame is done */
void fighter_think(void)
{
    set_cf(0);
    if (is_dizzy() || has_won() || is_out()) { set_cf(0); return; }
    fighter_hit_timer();
    if (was_hit() || choose_move()) { set_cf(0); return; }
    try_move();
}

/* training (train.h) */
uint8_t training;
static uint8_t since_hit[2];            /* frames */
static void train(void)
{
    uint8_t *since = &since_hit[obj8(OBJ_PLAYER)];
    if (*since < 10) ++*since;
    else if (stage < CARS) p_health(di) = 100;
}

// @lift 7665 near junk cx dx bx di bp es flags
/* the fighter si's routine, each frame */
void fighter_run(void)
{
    if (is_paused == 0xFF) return;
    di = PLAYER_1; bx = PLAYER_2; bp = CONTROLS_1;
    if (obj8(OBJ_PLAYER)) { di = PLAYER_2; bx = PLAYER_1; bp = CONTROLS_2; }
    if (p_flags(di) & P_ABSENT) return;
    if (training) train();
    if ((p_flags2(di) & P2_THROWN) && !(p_flags2(bx) & P2_DONE)) {     /* the one who throws goes first */
        uint16_t b = bx, d = di, p = bp, s = si;
        si = p_obj(bx);
        fighter_run();
        bx = b; di = d; bp = p; si = s;
    }
    if (p_flags2(di) & P2_DONE) return;
    fighter_think();
    if (!get_cf()) fighter_step();
    obj_x = p_x(di) - camera_x;
    ax = back_scroll_y + p_y(di);
    obj_y = ax;
    p_flags2(di) |= P2_DONE;
}

// @lift 7CB5 near junk cx dx es flags
/* The other player bx is thrown, by the move di is in. How is in that move's information: 20h he is
 * carried, 40h he falls after it, 80h he is hurt at its end */
void fighter_throw(void)
{
    const uint16_t a = ax, me = di, my_obj = si, other = bx;
    play_sound(SOUND_CHUCK);
    bx = me; di = other;
    p_x(di) = p_x(bx);
    dx = p_y(bx);
    obj8(OBJ_DEPTH) = 0x20;
    al = obj8(OBJ_MOVE);
    p_hit_by(di) = al;
    bx = al * 2 + 1; ax = 2;
    ai_info();
    uint8_t how = al;
    p_y(di) = how & 0x20 ? dx : 200;
    si = p_obj(di); bx = me;
    p_flags(di) &= ~P_WAS_HIT;
    p_wait(di) = p_stun(di) = p_block_wait(di) = p_stun_next(di) = 0;
    uint16_t flags = p_flags2(di);
    if (flags & P2_DIZZY) { flags &= ~P2_DIZZY; p_dizzy(di) = 0; }
    flags &= ~(P2_CARRIED | P2_HURT_AFTER | P2_FALLS);
    if (how & 0x20) { flags |= P2_CARRIED; obj16(0x24) = 0; obj16(0x28) = 0; }
    if (how & 0x40) flags |= P2_FALLS;
    if (how & 0x80) flags |= P2_HURT_AFTER;
    p_flags2(di) = flags | P2_THROWN;
    how &= 0x1F;
    ch = how == 0 ? 0xC : how == 1 ? 0x1B : how + 0x20;
    obj8(OBJ_DEPTH) = 0x28;
    fighter_react();
    fighter_step();
    ax = a; bx = other; di = me; si = my_obj;
}

// @lift 7D74 near junk flags
/* at the car, the other "player" stands beside him, where the controls al point */
void fighter_car_side(void)
{
    if (stage < CARS) return;
    int16_t d = al & 8 ? 79 : al & 4 ? -79 : 0;
    if (d) p_x(bx) = p_x(di) + d;
}

/* ---- damage ---- */

// @lift 857C near junk flags
/* the player bx hits the player di with move p_hit_by. si: bx's object */
void damage(void)
{
    if (stage >= CARS) return;
    const uint16_t a = ax, b = bx, c = cx;
    const uint8_t move = p_hit_by(di);
    hit_move = move;
    bx = move; ax = 0xA;
    ai_info();
    if (boss.on && IS_BOSS(V8(p_obj(b) + OBJ_FIGHTER)) && V16(V8(p_obj(b) + OBJ_PLAYER) ? CONTROLS_2 : CONTROLS_1)) al = boss_damage(V8(p_obj(b) + OBJ_FIGHTER), move);
    p_stun_next(di) = (al / 5) | 1;
    al *= 2;
    if (!V16(V8(p_obj(di) + OBJ_PLAYER) ? CONTROLS_2 : CONTROLS_1)) al = al * 0xD9 >> 8;        /* the computer is hurt less */
    uint8_t extra = p_level(b) * 3, points, f = V8(p_obj(b) + OBJ_FIGHTER);
    dizzies_less = f == E_HONDA || f == DHALSIM || f == BLANKA ? 0xFF : 0;
    if (dizzies_less && move == MOVE_HOLD_1) extra >>= 1;
    points = al + extra;
    if ((int8_t)points <= 0) points = 1;
    if ((p_flags(di) & P_BLOCKS) && IS_SPECIAL(move)) points = 6;
    points >>= 1;
    if (!(p_flags2(di) & P2_DIZZY)) p_dizzy(di) += dizzies_less == 0xFF ? points >> 1 : points;
    al = p_health(di) - points;
    if ((int8_t)al < 0) al = 0;
    if (training) { since_hit[V8(p_obj(di) + OBJ_PLAYER)] = 0; if (al < 0x19) al = 0x19; }
    p_health(di) = al;
    WATCH(WATCH_HIT, V8(p_obj(di) + OBJ_PLAYER), points, al, 0);
    if (al < 0x19) low_health = 0xFF;   /* nearly out */
    ax = a; bx = b; cx = c;
}

/* ---- for those that are plain C (gme.h) ---- */
void fighters_begin(uint8_t fighter_1, uint8_t fighter_2) { al = fighter_1; ah = fighter_2; regs_fighters_begin(); }
void fighters_camera(uint16_t *x, uint16_t *y) { regs_fighters_camera(); *x = ax; *y = bx; }
