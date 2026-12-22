/* fight.h - the players and their objects. In these routines si is mostly the object, di its player
 * and bx the other player */
#ifndef GAME_FIGHT_H
#define GAME_FIGHT_H

/* ---- a player: 23h bytes ---- */
#define PLAYER_1 0x3BA9
#define PLAYER_2 0x3BCC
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
enum { P_STATE = 3, CROUCHES = 0, STANDS = 1, IN_AIR = 2, P_AT_LEFT = 8, P_AT_RIGHT = 0x10, P_ATTACKS = 0x20, P_BLOCKS = 0x40,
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
/* OBJ_FLAGS */
enum { OBJ_SHOWN = 1, OBJ_USED = 2, OBJ_FLIP_X = 4, OBJ_FLIP_Y = 8, OBJ_RELATIVE = 0x10, OBJ_SMALL = 0x100, OBJ_CAN_BREAK = 0x200,
       OBJ_CAN_HURT = 0x400, OBJ_ASLEEP = 0x800, OBJ_IS_SHOT = 0x1000, OBJ_BURNS = 0x2000 };

/* moves with a meaning of their own */
enum { MOVE_THROW = 0x28, MOVE_HOLD_FIRST = 0x2C, MOVE_HOLD_LAST = 0x33, MOVE_SPECIAL_FIRST = 0x34, MOVE_SPECIAL_LAST = 0x37,
       MOVE_HURT = 0x3A, MOVE_BLOCK = 0x3E, MOVE_BLOCK_LOW = 0x3F, MOVE_FORWARDS = 0x40, MOVE_BACK = 0x41,
       MOVE_JUMP = 0x42, MOVE_JUMP_LEFT = 0x43, MOVE_JUMP_RIGHT = 0x44, MOVE_RISE = 0x45, MOVE_GO_DOWN = 0x46, MOVE_STAND = 0x47, MOVE_CROUCH = 0x48 };
#define IS_SPECIAL(m) ((m) >= MOVE_SPECIAL_FIRST && (m) <= MOVE_SPECIAL_LAST)
#define IS_JUMP(m) ((m) >= MOVE_JUMP && (m) <= MOVE_JUMP_RIGHT)

#define camera_x V16(0x3BA3)
#define camera_y V16(0x3BA5)
#define camera_next V16(0x3BA7)         /* where it will be, if camera_moved */
#define camera_moved V8(0x3C62)
#define camera_max V16(0x25CA)
#define back_scroll_y V16(0x25C8)
#define is_paused V8(0x322F)
#define range V16(0x4E)                 /* how far apart the fighters are, 0 (near) to 8 */
#define fighter_ai(f) V16(0x60 + (f))   /* resources */
#define fighter_poses(f) V16(0x266 + (f))
#define fighter_animations(f) V16(0x27E + (f))
#define CARS 0x18                       /* stage: the bonus stage with a car. 1Ch is the drums */

void play_sound(uint8_t n);
void fighter_special(uint16_t when);
void obj_add(void), obj_add_big(void), obj_copy(void), sprite_size_cx(void), res_load_list(void);
void obj_position(void), hit_boxes(void), hit_star(void), hit_circle(void), hit_car(void);
void dizzy_stars(void), damage(void), score_hit(void);
void ai_idle(void), ai_block(void), ai_answer(void), ai_choose(void), ai_set_wait(void), ai_load(void), ctl_move(void), ctl_find_special(void);
void ani_move(void), ani_get_flags(void), ani_step(void), ani_frame(void), ani_byte_3(void), face_other_unless_2(void);
void fighter_step(void), fighter_throw(void), fighter_car_side(void);
void car_reset(void), str_add(void), res_remove_list(void), clock_go(void), clock_stop(void), clock_set(void), piece_frame(void);
#endif
