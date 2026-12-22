/* fight_own.h - what only the files of the fight themselves (fgt.c, ani.c, ai.c, hit.c, chr.c) and the checks of them
 * use */
#ifndef GAME_FIGHT_OWN_H
#define GAME_FIGHT_OWN_H
#include "fight.h"

/* ---- fgt.c ---- */
enum { IS_ABSENT = 0x80 };              /* with a fighter */
void fighter_colours(uint8_t fighter, int player, uint8_t first);
void fighter_begin(int player, uint8_t fighter, int16_t from_middle, uint8_t depth);
void fighter_load(uint8_t fighter);
void fighter_edges(Player *me);
uint8_t fighter_turned_action(const Player *me, uint8_t move, uint8_t sub);
void fighter_step(Player *me);
void fighter_hit_time(Player *me, uint8_t move);
void fighter_set_move(Player *me, uint8_t move, uint8_t action, uint8_t sub), fighter_react(Player *me, uint8_t action);
void fighter_action(const Player *me, uint8_t move, uint8_t *action, uint8_t *sub);
void fighter_block_action(Player *me, uint8_t move, uint8_t *action, uint8_t *sub);
void fighter_begin_move(Player *me, uint8_t move);
/* 1: that says what he does, and he chooses nothing */
int fighter_is_dizzy(Player *me), fighter_has_won(Player *me), fighter_is_out(Player *me), fighter_was_hit(Player *me);
void fighter_hit_timer(Player *me);
int fighter_choose(Player *me);         /* a move or NO_MOVE */
/* 1: not even his action goes on this frame */
int fighter_try_move(Player *me, uint8_t move), fighter_think(Player *me);
void fighter_run(Object *o);
void fighter_throw(Player *me);
void fighter_car_side(Player *me, uint8_t pressed);

/* ---- ani.c ---- */
int floor_reached(Player *me, int16_t by_x, int16_t by_y);
int16_t push_back(Player *me);
void knock_down(Player *me);
uint8_t ani_hurt_pose(const Object *o), ani_kind(const Object *o);
uint8_t ani_frame(Player *me, int16_t *by_x, int16_t *by_y);
void ani_move(Object *o, int16_t *by_x, int16_t *by_y);
uint16_t part_show(Object *o, int second);
void part_shadow(Object *o);
void move_limits(Player *me, int16_t *by_x, int16_t *by_y);

/* ---- ai.c ---- */
int ai_chance(const Player *me);
int ai_answer(Player *me);
uint8_t ai_attack(Player *me);
uint8_t ai_action_forwards(const Player *me), ai_action_back(const Player *me);

/* ---- hit.c ---- */
typedef struct __attribute__((packed, may_alias)) {
    uint8_t used;                       /* FFh */
    uint8_t size;
    int16_t left, top, right, bottom;
} Box;
/* A player's boxes: his body in three parts, BOX_ATTACK to hit with, and the last what can be hit when that is not so */
enum { BOX_BODY = 0, BOX_ATTACK = 1, BOX_BODY_2 = 2, BOX_LAST = 3, BOXES = 4 };
/* which of the four to try: a bit for each */
enum { TRY_BODY = 5, TRY_ATTACK = 2, TRY_LAST = 8 };
/* a side of it. The other is the next */
typedef struct __attribute__((packed, may_alias)) { uint16_t player, boxes, obj, unused; } Hitter;
/* the one it touches, or NULL */
Box *hit_boxes(int16_t x, int16_t y, uint16_t wide, uint16_t high, Box *boxes, int which);
Box *hit_circle(int16_t x, int16_t y, int16_t radius, Box *boxes, int which);
int hit_shape(uint16_t shape, uint16_t x, uint16_t y);
void obj_position(const Object *o, int16_t *x, int16_t *y);
void hit_player_boxes(const Player *p, Box *boxes);
void hit_star(const Box *box), hit_star_run(Object *o);
int hit_car(uint16_t x, uint16_t y, uint16_t wide, uint16_t high);
enum { RULE_HITS, RULE_MISSES, RULE_HITS_BACK };
int hit_rule(const Player *hit, const Player *by, int shot);
int hit_player_car(const Hitter *h), hit_player_things(const Hitter *h), hit_player_shots(const Hitter *h);
void hit_players_touch(const Hitter *h), hit_player(const Hitter *h), hit_shots(void);
void piece_place(Object *o, int16_t by_x, int16_t by_y, uint16_t sprite, int falls), piece_falls(Object *o);
void dizzy_stars_run(Object *o, int gone);

/* ---- chr.c ---- */
enum { PRESSES_HEAD = 0xC };            /* a move of Dhalsim's, for when they touch */
void shot_depths(Player *me);
uint8_t ryu_move(Player *me, uint8_t move), dhalsim_move(Player *me, uint8_t move);
void guile_move(Player *me, uint8_t move), blanka_move(uint8_t move), sagat_move(Player *me, uint8_t move);
void chun_li_move(uint8_t move), honda_move(uint8_t move), vega_move(uint8_t move);
void dhalsim_action(Player *me, uint8_t move);
void ryu_frame(Player *me, uint8_t move, uint8_t frame), dhalsim_frame(Player *me, uint8_t move, uint8_t frame);
void guile_frame(Player *me, uint8_t move, uint8_t frame), sagat_frame(Player *me, uint8_t move, uint8_t frame);
void chun_li_frame(Player *me, uint8_t move), vega_frame(uint8_t move, uint8_t frame);
void blanka_wins(uint8_t action), chun_li_wins(uint8_t action), honda_wins(uint8_t action);
void ryu_shot(Object *o), ryu_shot_hit(Object *o), dhalsim_shot(Object *o), dhalsim_shot_hit(Object *o);
void dhalsim_flame(Object *o);
void guile_shot(Object *o), guile_shot_hit(Object *o), sagat_shot(Object *o), sagat_shot_hit(Object *o);
#endif
