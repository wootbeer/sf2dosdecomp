/* x86.h - the machine's registers (ax, al, ...) and the flags callers test. Only for files that need them:
 * those that call DOS or a driver, the routines in regs/, and those that are not yet turned into plain C */
#ifndef GAME_X86_H
#define GAME_X86_H
#include "memory.h"
#include "regs.h"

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

static inline void push16(uint16_t v) { sp -= 2; SET16(ss, sp, v); }
static inline uint16_t pop16(void) { uint16_t v = M16(ss, sp); sp += 2; return v; }

void call_far(uint16_t seg, uint16_t off, int pushf);
void dos_int(int n);                    /* an interrupt: BIOS, DOS or the game's own */
void jmp_far(uint16_t seg, uint16_t off);       /* leave by a far jump instead of returning */
#endif
