/* fight.h - the players and their objects, and all that happens between them */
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

/* flags */
enum { P_STATE = 3, P_SCORE_CHANGED = 0x200, CROUCHES = 0, STANDS = 1, IN_AIR = 2, P_AT_LEFT = 8,
       P_AT_RIGHT = 0x10, P_ATTACKS = 0x20, P_BLOCKS = 0x40,
       P_HAS_HIT = 0x80, P_WAS_HIT = 0x100, P_ABSENT = 0x400, P_REVERSED = 0x800, P_PUSHED = 0x1000, P_OVER = 0x2000,
       P_SHOT = 0x4000, P_WON = 0x8000 };
/* flags2 */
enum { P2_END_LEFT = 1, P2_END_RIGHT = 2, P2_THROWN = 4, P2_NO_INPUT = 8, P2_DIZZY = 0x10, P2_FALLS = 0x20, P2_DONE = 0x40,
       P2_HURT_AFTER = 0x80, P2_LANDED = 0x100, P2_WATCHES = 0x200, P2_CARRIED = 0x400, P2_JUST_HIT = 0x800,
       P2_BURNT = 0x1000 };

/* ---- the object of a player: what it keeps for itself ---- */
typedef struct __attribute__((packed, may_alias)) {
    uint16_t animation;                 /* the one he is in, in his fighter's animations */
    int32_t speed_x, speed_y;           /* 65536ths. In a jump, and when he is thrown */
    uint8_t unused[2];
    uint16_t floor;                     /* where he lands */
    uint16_t steps;                     /* left in this leap */
    int16_t rise;                       /* the speed up at first, times 8 */
    uint8_t frame;                      /* times 4 */
    uint8_t hit_action;                 /* the action that has hit the car */
    int8_t frame_way;                   /* in a jump: 4 the frames go forwards, -4 back. 0: he is pushed back */
    uint8_t pose;                       /* the sprites and boxes shown */
    uint8_t player;                     /* 0 or 1 */
    uint8_t fighter;                    /* times 2 */
    uint8_t state;                      /* P_STATE and ANI_ */
    uint8_t action, sub;                /* the action times 4 */
    uint8_t old_action, old_sub;
    uint8_t move;
} Fighter;
#define fighter_of(o) ((Fighter *)(o)->own)
#define his(player) fighter_of(object_of(player))
enum { ANI_NEW = 4, ANI_FREE = 8, ANI_ENDED = 0x10, ANI_HAS_SHOT = 0x40, ANI_FLIES = 0x80 };
enum { TO_LEFT = 4 };                   /* an object's `facing` */
enum { FLOOR = 200 };

static inline Player *player_of(const Object *o) { return fighter_of(o)->player ? player_2 : player_1; }
static inline Player *other_of(const Player *p) { return p == player_1 ? player_2 : player_1; }
static inline int state_of(const Player *p) { return p->flags & P_STATE; }

/* ---- what can hit or be hit without being a player: shots and things ---- */
typedef struct __attribute__((packed, may_alias)) {
    int16_t x, y;                       /* the shots of the fighters: y */
    uint16_t hit_run;                   /* its routine from when it hits */
    uint16_t owner;                     /* shots: the object of the fighter. Pieces: their list */
    uint8_t hit;                        /* HIT_ */
    int8_t speed;
    uint8_t unused;
    uint8_t step;                       /* which sprite */
    uint8_t move;                       /* the one it counts as */
} Shot;
#define shot_of(o) ((Shot *)(o)->own)
enum { HIT_PLAYER = 1, HIT_ROUND = 2, HIT_USED_UP = 4, HIT_BREAKS = 0x10 };     /* the first: whose it is */

/* ---- by fighter ---- */
#define fighter_ai(f) V16(0x60 + (f))   /* resources */
#define fighter_poses(f) V16(0x266 + (f))
#define fighter_animations(f) V16(0x27E + (f))
#define fighter_files(f) V16(0x2DE + (f))       /* a list of all else he needs */
/* what the game knows about a fighter (ai.c): entry n of a table */
uint8_t fighter_info(uint8_t fighter, uint16_t table, uint8_t n);
enum { INFO_ACTIONS = 2, INFO_DAMAGE = 0xA, INFO_HIT_TIME = 0xC };

void play_sound(uint8_t n);

/* ---- the fighters (fgt.c) ---- */
void fighters_begin(uint8_t fighter_1, uint8_t fighter_2);
void fighters_camera(uint16_t *x, uint16_t *y);         /* where the stage is scrolled to */
void damage(Player *by, Player *hit);

/* ---- animations (ani.c) ---- */
void face_other(Player *me), face_other_unless_2(Player *me);
void ani_step(Player *me, uint8_t action, uint8_t sub); /* a frame of the action */

/* ---- the computer player, and the moves of the controls (ai.c) ---- */
enum { NO_MOVE = -1 };
void ai_range(void);                    /* how far apart they are */
void ai_load(uint8_t fighter);          /* load all that he needs */
int ai_block(const Player *me);         /* MOVE_BLOCK or so if he should, by chance, or NO_MOVE */
uint8_t ai_choose(Player *me);          /* the computer's next move */
uint8_t ai_idle(const Player *me);      /* the move that is none: he stands or crouches */
void ai_set_wait(Player *me, uint8_t move);
uint8_t ctl_move(Player *me, uint8_t pressed);

/* ---- what is special to each fighter (chr.c) ---- */
uint8_t special_move(Player *me, uint8_t move);         /* he chose that. Returns what he does */
void special_action(Player *me, uint8_t move);          /* an action of it begins */
void special_frame(Player *me, uint8_t move, uint8_t frame);
void special_wins(Player *me, uint8_t action);

/* ---- hits (hit.c) ---- */
void hit_load(void), hit_all(void);
void dizzy_stars(Player *me);
void car_reset(uint8_t step);
void piece_frame(Object *o);            /* the next frame of something in pieces */

/* ---- scores (sco.c) ---- */
void score_add(Player *p, uint16_t points);
void score_hit(Player *by, Player *hit);        /* points for a hit, by the move and the fighter */
#endif
