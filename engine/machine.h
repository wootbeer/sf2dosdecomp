/* machine.h - the virtual PC's state in one struct, so a snapshot is one copy, and what makes and
 * compares snapshots (machine.c). */
#ifndef ENG_MACHINE_H
#define ENG_MACHINE_H
#include <stdint.h>
#include "cpu.h"
#include "ext.h"

#define VMODE_VESA 0x105                        /* 1024 x 768, 256 colours */
#define ENG_HANDLES 20

typedef struct { uint16_t seg, size; int used; } EngBlock;      /* a DOS memory block */
typedef struct { int kind, file; uint32_t pos; } EngHandle;     /* kind 0 closed, 1 the game's, 2 written */
typedef struct { char name[13]; uint32_t size; } EngWfile;      /* a file the game wrote (ext.h) */
typedef struct { uint32_t div; int access, rstate, wstate, latched; uint16_t latch; uint8_t wlow; uint64_t start; } EngPit;
typedef struct { int present, x, y, b1, b2; } EngStick;         /* x, y: -1, 0, 1 */

typedef struct EngMachine {
    uint8_t mem[0x100000];
    ExtPage *ext[EXT_PAGES];
    int exited;                                 /* back to DOS: 1 + the exit code */
    Cpu cpu;                                    /* when a snapshot is taken */
    /* time (clock.c) */
    uint64_t icount;                            /* instructions so far */
    uint64_t due;                               /* when something next happens */
    uint64_t tick_due, frame_due, frame_no;
    EngPit pit[3];
    uint8_t pic_mask, pic_isr, pic_irr, port61;
    /* input (ports.c) */
    uint8_t kq[64]; int kq_n; uint8_t port60;
    uint16_t bios_keys[16]; int bk_n;
    EngStick stick[2]; uint64_t joy_fired;
    /* video (vga.c) */
    int vmode, vesa_bank;
    uint8_t dac[768]; uint16_t dac_w, dac_r;
    /* sound (sound.c) */
    uint32_t speaker;                           /* the divisor it sounds at, or 0 */
    uint8_t mpu_in[8]; int mpu_n, mpu_uart;
    uint8_t opl_idx, opl[256]; uint64_t opl_start[2]; int opl_on[2], opl_hit[2];
    uint8_t dsp_out[8]; int dsp_n, dsp_reset, dsp_cmd, dsp_args, dsp_arg0, dsp_tc, dsp_speaker;
    uint64_t dsp_due; uint32_t dsp_len, dsp_left; int dsp_paused;
    uint16_t dma_addr, dma_count; uint8_t dma_page, dma_ff, dma_mask;
    uint32_t io_hash;                           /* every port write that does something, in order */
    /* memory drivers (ext.c) */
    uint16_t xms_kb, ems_pages; int ems_map[4];
    int no_xms, no_ems;                         /* the PC has no such driver */
    /* DOS (dos.c) */
    EngBlock blocks[64]; int nblocks;
    EngHandle handle[ENG_HANDLES];
    EngWfile wfile[ENG_WFILES];
    uint16_t psp;
} EngMachine;

extern EngMachine eng_m;
extern uint16_t eng_load_seg;                   /* where the program was loaded */
#define eng_icount eng_m.icount

void eng_machine_init(const char *gamedir);     /* power on, with the game's files in gamedir */

EngMachine *eng_snap_new(void);
void eng_snap_take(EngMachine *s);
void eng_snap_put(const EngMachine *s);
/* print up to max differences between the machine and s (only the flags in flag_mask, not the stack
   below sp, not time); returns how many */
int eng_snap_diff(const EngMachine *s, uint16_t flag_mask, int max);
uint32_t eng_machine_digest(void);              /* of the memory and the port writes */
#endif
