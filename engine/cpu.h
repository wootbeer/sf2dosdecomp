/* cpu.h - the 8086's registers and the memory bus (cpu.c). The interpreter is only in the test
 * rig (rig/cpu.c). */
#ifndef CPU_H
#define CPU_H
#include <stdint.h>

enum { AX, CX, DX, BX, SP, BP, SI, DI };
enum { ES, CS, SS, DS };

#define F_CF 0x0001
#define F_PF 0x0004
#define F_AF 0x0010
#define F_ZF 0x0040
#define F_SF 0x0080
#define F_TF 0x0100
#define F_IF 0x0200
#define F_DF 0x0400
#define F_OF 0x0800

typedef struct Cpu {
    uint16_t r[8];
    uint16_t s[4];
    uint16_t ip, flags;
    int halted;
} Cpu;

extern Cpu cpu;

void cpu_interrupt(int n);              /* hardware or software interrupt now */
/* when set, a map of the first megabyte: which bytes were read before anything was written to them
   (TOUCH_READ), and which were written (TOUCH_WRITE) */
enum { TOUCH_READ = 1, TOUCH_WRITE = 2 };
extern uint8_t *cpu_touched;
extern uint32_t cpu_touched_at[1 << 20];         /* the bytes in it that are not 0 */
extern int cpu_ntouched;

uint8_t rb(uint32_t a);                 /* memory by linear address, through EMS and VESA windows */
void wb(uint32_t a, uint8_t v);
uint16_t rw(uint32_t a);
void ww(uint32_t a, uint16_t v);

/* one instruction at CS:IP: the BIOS and driver stubs run in C (dos.c), anything else in
   eng_interpreter (the rig's) */
void eng_step(void);
extern void (*eng_interpreter)(void);

#define AL (*(uint8_t *)&cpu.r[AX])
#define AH (((uint8_t *)&cpu.r[AX])[1])
#define LIN(seg, off) ((((uint32_t)(seg) << 4) + (uint16_t)(off)) & 0xFFFFF)
#endif
