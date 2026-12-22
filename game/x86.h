/* x86.h - the machine as the C routines see it: the registers (ax, al, ...), the flags callers test,
 * and the game's memory at its original addresses. Include it after the system's headers. */
#ifndef GAME_X86_H
#define GAME_X86_H
#include <stdint.h>
#include "../engine/machine.h"
#include "../engine/ports.h"
#include "lift.h"
#include "game.h"

#define ax cpu.r[AX]
#define cx cpu.r[CX]
#define dx cpu.r[DX]
#define bx cpu.r[BX]
#define sp cpu.r[SP]
#define bp cpu.r[BP]
#define si cpu.r[SI]
#define di cpu.r[DI]
#define al (((uint8_t *)&cpu.r[AX])[0])
#define ah (((uint8_t *)&cpu.r[AX])[1])
#define cl (((uint8_t *)&cpu.r[CX])[0])
#define ch (((uint8_t *)&cpu.r[CX])[1])
#define dl (((uint8_t *)&cpu.r[DX])[0])
#define dh (((uint8_t *)&cpu.r[DX])[1])
#define bl (((uint8_t *)&cpu.r[BX])[0])
#define bh (((uint8_t *)&cpu.r[BX])[1])
#define es cpu.s[ES]
#define ds cpu.s[DS]
#define ss cpu.s[SS]

static inline int get_cf(void) { return cpu.flags & F_CF ? 1 : 0; }
static inline int get_zf(void) { return cpu.flags & F_ZF ? 1 : 0; }
static inline void set_cf(int on) { if (on) cpu.flags |= F_CF; else cpu.flags &= ~F_CF; }
static inline void set_zf(int on) { if (on) cpu.flags |= F_ZF; else cpu.flags &= ~F_ZF; }

/* the flags as an instruction leaves them: after and/or/test/xor, cmp, add */
static inline void flags_logic(uint16_t v) { set_cf(0); set_zf(v == 0); }
/* the same for al, with the sign too: some callers look at that first */
static inline void flags_al(void) { flags_logic(al); if (al & 0x80) cpu.flags |= F_SF; else cpu.flags &= ~F_SF; }
static inline void flags_cmp(uint16_t a, uint16_t b) { set_cf(a < b); set_zf(a == b); }
static inline uint16_t flags_add(uint16_t a, uint16_t b) { uint16_t r = a + b; set_cf(r < a); set_zf(r == 0); return r; }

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

static inline void cli(void) { cpu.flags &= ~F_IF; }
static inline void sti(void) { cpu.flags |= F_IF; }

static inline void push16(uint16_t v) { sp -= 2; SET16(ss, sp, v); }
static inline uint16_t pop16(void) { uint16_t v = M16(ss, sp); sp += 2; return v; }

void call_asm(uint16_t off);            /* call the routine at off, original or C */
#define fatal(off) call_asm(off)        /* stop the game with the message at off: does not return */
void call_far(uint16_t seg, uint16_t off, int pushf);
void dos_int(int n);                    /* an interrupt: BIOS, DOS or the game's own */
void jmp_far(uint16_t seg, uint16_t off);       /* leave by a far jump instead of returning */
void spend(int n);                      /* let time pass, with the interrupts due in it */
void idle(void);                        /* wait for the next interrupt: in every loop that waits for one */
#endif
