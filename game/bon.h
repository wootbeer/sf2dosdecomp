/* bon.h - only for bon.c and the checks of it */
#ifndef GAME_BON_H
#define GAME_BON_H
#include "objects.h"

/* all three stages: 40 seconds of 50 ticks */
enum { BONUS_SECONDS = 40, BONUS_TICKS = 50 };

void barrels_begin(void), barrels_frame(void), barrels_end(void);
void barrel_place(Object *o), barrel_move(Object *o), barrel_run(Object *o), barrel_hit(Object *o);
void barrel_new(Object *o), barrel_on_top(Object *o), barrel_drops(Object *o), barrel_bounces(Object *o);
void barrel_rolls(Object *o);
void counter_digit(uint8_t digit, uint16_t x, uint16_t y), counter_number(uint8_t n, uint16_t x, uint16_t y);

void car_begin(void), car_frame(void), car_end(void);
void wheel_run(Object *o), wheel_bounces(Object *o), car_run(Object *o);
void smoke_add(uint16_t colours), smoke_place(Object *o), smoke_run(Object *o);

void drums_begin(void), drums_frame(void), drums_end(void);
void drum_run(Object *o), drum_hit(Object *o), drum_flame(Object *o), drum_flame_out(Object *o);
uint8_t *drum_place(const Object *o), *drum_place_below(const Object *o);
#endif
