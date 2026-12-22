/* fight.h - the players and their objects. In these routines si is mostly the object, di its player
 * and bx the other player */
#ifndef GAME_FIGHT_H
#define GAME_FIGHT_H
#include "objects.h"

/* ---- a player: 23h bytes ---- */
typedef struct __attribute__((packed, may_alias)) {
    int16_t x, y;                       /* in the stage. y is 200 on the floor */
    uint16_t obj;                       /* his object */
    uint32_t score;
    uint16_t flags;                     /* P_ */
    uint16_t flags2;                    /* P2_ */
    int16_t push;                       /* with P_PUSHED: by how much */
    uint16_t part_x, part_y;            /* 65536ths of its place, in a jump */
    uint8_t health;                     /* 100 to 0 */
    uint8_t health_drawn, health_shown; /* what the bar shows. It goes after the true one */
    uint8_t controls;
    uint8_t last_move;
    uint8_t dizzy;                      /* goes up with each hit; from 32h he is dizzy */
    uint8_t wait, block_wait;           /* computer: frames to the next choice */
    uint8_t level;                      /* how good the computer is, 0 to 7 */
    uint8_t unused;
    uint8_t hit_by;                     /* the move that hit him */
    uint8_t freeze;                     /* frames to stand still */
    uint8_t hit_time;
    uint8_t stun_next, stun;            /* frames before he can do anything */
} Player;
_Static_assert(sizeof(Player) == 0x23, "a player");
#define player_1 ((Player *)&V8(PLAYER_1))
#define player_2 ((Player *)&V8(PLAYER_2))
#define object_of(player) object((player)->obj)

/* the same by address, PLAYER_1 or PLAYER_2 */
#define p_x(p) V16(p)                   /* across the stage */
#define p_y(p) V16((p) + 2)             /* 200: on the floor */
#define p_obj(p) V16((p) + 4)
#define p_flags(p) V16((p) + 0xA)
#define p_flags2(p) V16((p) + 0xC)
#define p_push(p) V16((p) + 0xE)        /* with P_PUSHED: by how much */
#define p_part_x(p) V16((p) + 0x10)     /* 65536ths of its place, in a jump */
#define p_part_y(p) V16((p) + 0x12)
#define p_health(p) V8((p) + 0x14)
#define p_controls(p) V8((p) + 0x17)
#define p_last_move(p) V8((p) + 0x18)
#define p_dizzy(p) V8((p) + 0x19)       /* goes up with each hit; from 32h he is dizzy */
#define p_wait(p) V8((p) + 0x1A)        /* computer: frames to the next choice */
#define p_block_wait(p) V8((p) + 0x1B)
#define p_level(p) V8((p) + 0x1C)
#define p_hit_by(p) V8((p) + 0x1E)      /* the move that hit him */
#define p_freeze(p) V8((p) + 0x1F)      /* frames to stand still */
#define p_hit_time(p) V8((p) + 0x20)
#define p_stun_next(p) V8((p) + 0x21)
#define p_stun(p) V8((p) + 0x22)        /* frames before he can do anything */

/* p_flags */
enum { P_STATE = 3, P_SCORE_CHANGED = 0x200, CROUCHES = 0, STANDS = 1, IN_AIR = 2, P_AT_LEFT = 8, P_AT_RIGHT = 0x10, P_ATTACKS = 0x20, P_BLOCKS = 0x40,
       P_HAS_HIT = 0x80, P_WAS_HIT = 0x100, P_ABSENT = 0x400, P_REVERSED = 0x800, P_PUSHED = 0x1000, P_OVER = 0x2000,
       P_SHOT = 0x4000, P_WON = 0x8000 };
/* p_flags2 */
enum { P2_END_LEFT = 1, P2_END_RIGHT = 2, P2_THROWN = 4, P2_NO_INPUT = 8, P2_DIZZY = 0x10, P2_FALLS = 0x20, P2_DONE = 0x40,
       P2_HURT_AFTER = 0x80, P2_LANDED = 0x100, P2_WATCHES = 0x200, P2_CARRIED = 0x400, P2_JUST_HIT = 0x800, P2_BURNT = 0x1000 };

/* ---- the object si ---- */
#define obj8(o) V8(si + (o))
#define obj16(o) V16(si + (o))
#define OBJ_ON 6                        /* the object it goes with */
#define OBJ_RUN 0xC
#define OBJ_COLOURS 0x1A
#define OBJ_DEPTH 0x1F
#define OBJ_ANI 0x20                    /* fighters: where in the animations */
#define OBJ_HIT 0x24                    /* shots: the routine when it hits */
#define OBJ_OWNER 0x26
#define OBJ_FLOOR 0x2C
#define OBJ_STEPS 0x2E                  /* left in this jump */
#define OBJ_FRAME 0x32
#define OBJ_HIT_ACTION 0x33
#define OBJ_FLIP 0x34
#define OBJ_POSE 0x35                   /* the sprites and boxes shown */
#define OBJ_PLAYER 0x36                 /* 0 or 1 */
#define OBJ_ANI_FLAGS 0x38
#define OBJ_ACTION 0x39                 /* times 4 */
#define OBJ_SUB 0x3A
#define OBJ_OLD_ACTION 0x3B
#define OBJ_OLD_SUB 0x3C
/* OBJ_ANI_FLAGS: bits 0-1 are the state */
enum { ANI_NEW = 4, ANI_FREE = 8, ANI_ENDED = 0x10, ANI_HAS_SHOT = 0x40, ANI_FLIES = 0x80 };

#define fighter_ai(f) V16(0x60 + (f))   /* resources */
#define fighter_poses(f) V16(0x266 + (f))
#define fighter_animations(f) V16(0x27E + (f))
#define fighter_files(f) V16(0x2DE + (f))       /* a list of all else he needs */

void play_sound(uint8_t n);
void fighter_special(uint16_t when);
void obj_position(void), hit_boxes(void), hit_star(void), hit_circle(void), hit_car(void);
void dizzy_stars(void), damage(void);
void ai_idle(void), ai_block(void), ai_answer(void), ai_choose(void), ai_set_wait(void), ai_load(void), ctl_move(void);
void ani_move(void), ani_get_flags(void), ani_step(void), ani_frame(void), ani_byte_3(void), face_other_unless_2(void);
void fighter_step(void), fighter_throw(void), fighter_car_side(void);
void car_reset(void);
void piece_frame(Object *o);            /* the next frame of something in pieces (hit.c) */

/* what the game knows about a fighter (ai.c): entry n of a table */
uint8_t fighter_info(uint8_t fighter, uint16_t table, uint8_t n);

/* ---- scores and health bars (sco.c) ---- */
void score_add(Player *p, uint16_t points);
void score_hit(Player *by, Player *hit);        /* points for a hit, by the move and the fighter */
#endif
