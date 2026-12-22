/* regs/bon.c - the routines of bon.h as the original calls them. si is the object */
#include "../x86.h"
#include "../bon.h"

#define KEEP(...) do { const Cpu keep = cpu; __VA_ARGS__; cpu = keep; } while (0)

static void begins(void (*stage_begin)(void)) { stage_begin(); ah = BONUS_SECONDS; al = BONUS_TICKS; }

// @lift 5F73 near junk bx cx dx si di bp es flags
void regs_barrels_begin(void) { begins(barrels_begin); }
// @lift 62C9 near junk bx cx dx si di bp es flags
void regs_car_begin(void) { begins(car_begin); }
// @lift 6660 near junk bx cx dx si di bp es flags
void regs_drums_begin(void) { begins(drums_begin); }

/* where a barrel is */
static void barrel_at(void) { cx = object(si)->x; dx = V16(si + 0x2E); }
// @lift 61C0 near junk flags
void regs_barrel_place(void) { barrel_place(object(si)); barrel_at(); }
// @lift 61A9 near junk ax flags
void regs_barrel_move(void) { barrel_move(object(si)); barrel_at(); }
// @lift 6191 near junk ax bx cx dx flags
void regs_barrel_rolls(void) { barrel_rolls(object(si)); }
// @lift 60FD near junk ax bx cx dx flags
void regs_barrel_bounces(void) { barrel_bounces(object(si)); }
// @lift 60AF near junk ax bx cx dx flags
void regs_barrel_drops(void) { barrel_drops(object(si)); }
// @lift 6091 near junk ax bx cx dx flags
void regs_barrel_on_top(void) { barrel_on_top(object(si)); }
// @lift 6036 near junk ax bx cx dx flags
void regs_barrel_new(void) { barrel_new(object(si)); }
// @lift 5FF0 near junk ax bx cx dx flags
void regs_barrel_run(void) { barrel_run(object(si)); }
// @lift 61D0 near junk ax cx dx bx flags
void regs_barrel_hit(void) { barrel_hit(object(si)); }
// @lift 62B5 near junk ax bx si flags
void regs_counter_digit(void) { KEEP(counter_digit(al, cx, dx)); }
// @lift 62A6 near junk ax bx si flags
void regs_counter_number(void) { KEEP(counter_number(al, cx, dx)); cx += 37; }

// @lift 63A7 near junk ax cx dx bx di bp flags
void regs_wheel_run(void) { wheel_run(object(si)); }
// @lift 63DC near junk ax cx dx bx di bp flags
void regs_wheel_bounces(void) { wheel_bounces(object(si)); }
// @lift 642A near junk ax cx dx bx di bp flags
void regs_car_run(void) { car_run(object(si)); }
// @lift 6502 near junk ax flags
void regs_smoke_place(void) { smoke_place(object(si)); }
// @lift 64EC near junk ax si di flags
void regs_smoke_add(void) { smoke_add(bx); }
// @lift 6528 near junk ax cx dx bx di bp flags
void regs_smoke_run(void) { smoke_run(object(si)); }

// @lift 68BD near junk flags
void regs_drum_place(void) { bx = address_of(drum_place(object(si))); }
// @lift 68B6 near junk flags
void regs_drum_place_below(void) { bx = address_of(drum_place_below(object(si))); }
// @lift 6750 near junk ax cx dx bx di bp flags
void regs_drum_run(void) { drum_run(object(si)); }
// @lift 685E near junk ax cx dx bx di bp flags
void regs_drum_hit(void) { drum_hit(object(si)); }
// @lift 6927 near junk ax bx cx dx di bp flags
void regs_drum_flame_out(void) { drum_flame_out(object(si)); }
// @lift 68D0 near junk ax bx cx dx di bp es flags
void regs_drum_flame(void) { drum_flame(object(si)); }
