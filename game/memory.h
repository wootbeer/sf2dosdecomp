/* memory.h - the game's memory as the C sees it, and the few things it needs from the machine. All game files
 * include this. Include it after the system's headers */
#ifndef GAME_MEMORY_H
#define GAME_MEMORY_H
#include <stdint.h>
#include "../engine/machine.h"
#include "../engine/ports.h"
#include "lift.h"
#include "game.h"
#include "lib.h"

/* memory at seg:off, wherever it is */
static inline uint8_t M8(uint16_t s, uint16_t o) { return rb(LIN(s, o)); }
static inline uint16_t M16(uint16_t s, uint16_t o) { return rb(LIN(s, o)) | rb(LIN(s, o + 1)) << 8; }
static inline void SET8(uint16_t s, uint16_t o, uint8_t v) { wb(LIN(s, o), v); }
static inline void SET16(uint16_t s, uint16_t o, uint16_t v) { wb(LIN(s, o), v); wb(LIN(s, o + 1), v >> 8); }

/* a variable in the game's data segment, to read or set */
#define GAME_DATA_PARA 0x0AA4
#define ERRORS_PARA 0x12A4              /* the messages of fatal and game_exit */
extern uint16_t game_dseg, lift_code_seg;
typedef uint16_t __attribute__((may_alias, aligned(1))) u16a;
#define V8(off) (eng_m.mem[LIN(game_dseg, (off))])
#define V16(off) (*(u16a *)&eng_m.mem[LIN(game_dseg, (off))])
typedef uint32_t __attribute__((may_alias, aligned(1))) u32a;
#define V32(off) (*(u32a *)&eng_m.mem[LIN(game_dseg, (off))])

static inline uint8_t inb(uint16_t p) { return eng_port_in(p); }
static inline void outb(uint16_t p, uint8_t v) { eng_port_out(p, v); }

/* no interrupts, and interrupts again */
static inline void cli(void) { cpu.flags &= ~F_IF; }
static inline void sti(void) { cpu.flags |= F_IF; }

void call_asm(uint16_t off);            /* call the routine at off, original or C */
#define fatal(off) call_asm(off)        /* stop the game with the message at off: does not return */
void spend(int n);                      /* let time pass, with the interrupts due in it */
void idle(void);                        /* wait for the next interrupt: in every loop that waits for one */
#endif
