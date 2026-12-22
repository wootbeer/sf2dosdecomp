/* sys.c - the game's start and end, and what it sets up in the PC: the timer, keyboard, joysticks,
 * screen, memory and data files */
#include "x86.h"
#include "fight.h"
#include "gme.h"

#define dos_version V16(4)
#define old_errors V16(0xA)             /* the interrupt for dividing by 0, as it was */
#define old_errors_seg V16(0xC)
#define is_quitting V8(0xE)             /* FFh */
#define ems_name(i) V8(0x19B5 + (i))    /* EMMXXXX0 */
#define INDEX_NAME 0x1A5D               /* INDEX.SF2 */
#define INDEX_ENTRY 0x19CA              /* the one just read */
#define EXTRAS_NAME 0x4E40              /* EXTRAS.SF2, with the questions from the manual */
#define QUESTIONS 0x4E3C                /* how many there are */
/* in the code segment: the interrupts */
#define DOS_ERROR 0x94
#define DIVIDE_ERROR 0x12E
#define TIMER_INTERRUPT 0x2B14
#define KEYBOARD_INTERRUPT 0x2E40
#define TIMER_DUE 0x2B42                /* two numbers inside the first */
#define TIMER_DUE_2 0x2B4D

/* ---- DOS ---- */
static void get_vector(uint8_t n) { ax = 0x3500 | n; dos_int(0x21); }           /* es:bx */
static void set_vector(uint8_t n, uint16_t seg, uint16_t off)
{
    const uint16_t d = ds;
    ax = 0x2500 | n; ds = seg; dx = off;
    dos_int(0x21);
    ds = d;
}

#define errors_on V8(0xF)               /* FFh */

// @lift 0000 near junk ax bx dx es flags
/* division by 0 and disk errors come to the game */
void errors_begin(void)
{
    if (errors_on) return;
    ax = 0x3000; dos_int(0x21);
    dos_version = ax;
    get_vector(0);
    old_errors_seg = es; old_errors = bx;
    set_vector(0, lift_code_seg, DIVIDE_ERROR);
    set_vector(0x24, lift_code_seg, DOS_ERROR);
    errors_on = 0xFF;
}

// @lift 007C near junk ax dx flags
void errors_end(void)
{
    if (errors_on != 0xFF) return;
    set_vector(0, old_errors_seg, old_errors);
    errors_on = 0;
}

/* ---- memory ---- */
#define PAGES_MOST 0x6000               /* 3 MB */
#define XMS_ENTRY 0x34EE                /* in the code segment: the driver's address */

static uint16_t take(uint16_t size, uint16_t message)
{
    dx = 0; ax = size;
    regs_dos_alloc();
    if (get_cf()) fatal(message);
    return ax;
}

static void give_back(uint16_t seg, uint16_t message)
{
    es = seg;
    regs_dos_free();
    if (get_cf()) fatal(message);
}

// @lift 316E near junk ax bx cx dx di es flags
/* the maps of what is used, and the two buffers (_memCreateTable) */
void mem_tables(void)
{
    const uint16_t size = page_count >> 3;
    used_map = take(size, 0x3180);      /* Out of memory (1) */
    es = used_map; di = 0; cx = size; regs_mem_clear();
    ends_map = take(size, 0x3199);      /* Out of memory (2) */
    es = ends_map; di = 0; cx = size; regs_mem_clear();
    for (int i = 0; i < 2; i++) {
        V16(BUFFERS + i * 4) = take(BUFFER_SIZE, 0x31B9); /* Out of memory (3) */
        V16(BUFFERS + i * 4 + 2) = 0xFFFF;
    }
}

// @lift 31CC near junk ax bx cx es flags
/* (_memRemoveTable) */
void mem_tables_free(void)
{
    for (int i = 0; i < 2; i++) give_back(V16(BUFFERS + i * 4), 0x31D9); /* De-alloc error (1) */
    give_back(ends_map, 0x31F4);        /* De-alloc error (2) */
    give_back(used_map, 0x31F4);        /* De-alloc error (2) */
}

static void ems(uint8_t function) { ah = function; dos_int(0x67); }
static void ems_or_fatal(uint8_t function) { ems(function); if (ah) fatal(0x3428); } /* AH = Error code */

// @lift 32A5 near junk ax bx cx dx si di es flags
/* use EMS, if there is any */
void ems_begin(void)
{
    has_ems = 0;
    get_vector(0x67);
    for (int i = 0; i < 8; i++) if (M8(es, 10 + i) != ems_name(i)) return;    /* EMMXXXX0 */
    ems(0x40);
    if (ah) return;
    ems_or_fatal(0x41);
    ems_frame = bx;
    ems_or_fatal(0x42);
    if (!bx) return;
    const uint32_t pages = bx * 128u;
    page_count = pages > PAGES_MOST ? PAGES_MOST : pages;
    dx = page_count;
    bx = page_count >> 7;
    ems_or_fatal(0x43);
    ems_handle = dx;
    has_ems = 0xFF;
    mem_tables();
}

// @lift 3319 near junk ax bx cx dx es flags
void ems_end(void)
{
    if (has_ems != 0xFF) return;
    mem_tables_free();
    dx = ems_handle;
    ems_or_fatal(0x45);
    has_ems = 0;
}

static void xms(uint8_t function) { ah = function; call_far(M16(lift_code_seg, XMS_ENTRY + 2), M16(lift_code_seg, XMS_ENTRY), 0); }

// @lift 342F near junk ax bx cx dx di es flags
/* use XMS, if there is any */
void xms_begin(void)
{
    has_xms = 0;
    ax = 0x4300; dos_int(0x2F);
    if (al != 0x80) return;
    ax = 0x4310; dos_int(0x2F);
    SET16(lift_code_seg, XMS_ENTRY, bx);
    SET16(lift_code_seg, XMS_ENTRY + 2, es);
    xms(8);
    if (bl == 0xA0 || !ax) return;
    const uint32_t pages = ax * 8u;
    page_count = pages > PAGES_MOST ? PAGES_MOST : pages;
    dx = page_count >> 3;
    xms(9);
    if (!ax) fatal(0x356E);             /* BL = Error code */
    xms_handle = dx; V16(XMS_TO_BUFFER + 4) = dx; V16(XMS_FROM_BUFFER + 10) = dx;       /* the handle, in the records for copying too */
    has_xms = 0xFF;
    mem_tables();
}

// @lift 34A0 near junk ax bx cx dx es flags
void xms_end(void)
{
    if (has_xms != 0xFF) return;
    dx = xms_handle;
    xms(0xA);
    if (!ax) fatal(0x356E);             /* BL = Error code */
    mem_tables_free();
    has_xms = 0;
}

// @lift 2FA2 near junk ax bx cx dx si di es flags
/* EMS or XMS, whichever there is more of */
void mem_begin(void)
{
    ax = 0x3000; dos_int(0x21);
    if (al < 3 || (al == 3 && ah < 10)) game_exit(0x299); /* requires DOS 3.10 */
    ems_begin();
    if (has_ems != 0xFF) { xms_begin(); return; }
    const uint16_t in_ems = page_count;
    ems_end();
    xms_begin();
    if (has_xms == 0xFF) {
        if (in_ems < page_count) return;
        xms_end();
    }
    ems_begin();
}

// @lift 2FE6 near junk ax bx cx dx es flags
void mem_end(void) { xms_end(); ems_end(); }

/* ---- the data files: INDEX.SF2, and the eight at 19DBh that it names ---- */
#define index_on V8(0x1A5C)             /* FFh */
#define index_file V16(0x19BE)
#define file_handle(f) V16((f) + 0xE)
#define INDEX_RECORD 17
#define ENTRY 11                        /* what is kept of it: see res.c */

// @lift 3575 near junk si di bp es flags
/* (_resIdxInit) */
void res_begin(void)
{
    if (index_on) return;
    push16(ax); push16(bx); push16(cx); push16(dx);
    mem_keep_choice();
    mem_dos_only();
    dx = INDEX_NAME; regs_file_open();
    if (get_cf()) fatal(0x3591);        /* Can't open index file */
    index_file = ax;
    bx = ax; cx = 0x80; dx = ds; ax = FILES; regs_file_read();
    if (get_cf()) fatal(0x35AB);        /* Can't read index header */
    for (int i = 0; i < 8; i++) {
        const uint16_t f = FILES + i * 16;
        ax = 0xFFFF;
        if (V8(f)) { dx = f; regs_file_open(); if (get_cf()) fatal(0x35C6); } /* Can't open data-file */
        file_handle(f) = ax;
    }
    bx = index_file; regs_file_size();
    if (dx) fatal(0x35E1);              /* Index > 64k */
    const uint16_t count = (ax - 0x80) / INDEX_RECORD;
    res_count = count;
    if (count * ENTRY > 0xFFFF) fatal(0x3600); /* Mem index > 64k */
    dx = 0; ax = count * ENTRY; regs_mem_alloc();
    if (get_cf()) fatal(0x360B);        /* Not enough memory for index file */
    res_table = ax;
    const uint16_t table = ax, r = INDEX_ENTRY;
    for (int i = 0; i < count; i++) {
        const uint16_t e = i * ENTRY;
        bx = index_file; dx = ds; ax = r; cx = INDEX_RECORD; regs_file_read();
        if (get_cf()) fatal(0x362F);    /* Can't read index record */
        SET16(table, e, 0);
        SET16(table, e + 5, V16(r + 1)); SET8(table, e + 7, V8(r + 3));
        SET16(table, e + 8, V16(r + 4));
        SET8(table, e + 10, V8(r) & 0x73);
    }
    bx = index_file; regs_file_close();
    res_clock = 0;
    regs_dec_init();
    mem_choice_back();
    dx = EXTRAS_NAME; regs_file_open();
    if (get_cf()) fatal(0x3680);        /* Can't open data-file */
    const uint16_t f = ax;
    bx = f; dx = ds; ax = QUESTIONS; cx = 2; regs_file_read();
    if (get_cf()) fatal(0x3696);        /* Can't read index header */
    bx = f; regs_file_close();
    dx = pop16(); cx = pop16(); bx = pop16(); ax = pop16();
    index_on = 0xFF;
}

// @lift 36AA near junk cx si flags
/* (_resIdxClose) */
void res_end(void)
{
    if (index_on != 0xFF) return;
    push16(ax); push16(bx); push16(es);
    es = res_table; regs_mem_free();
    for (int i = 0; i < 8; i++) {
        bx = file_handle(FILES + i * 16);
        if (bx == 0xFFFF) continue;
        regs_file_close();
        if (get_cf()) fatal(0x36CE);    /* Can't close data-file */
    }
    regs_dec_close();
    es = pop16(); bx = pop16(); ax = pop16();
    index_on = 0;
}

/* ---- the screen ---- */
#define mode_before V8(0x1552)          /* FFh: put back */
#define wants_vesa V8(0x1551)           /* FFh: /vesa105 on the command line */

// @lift 1717 near junk ax bx cx dx di es flags
/* the buffer for the picture, the video mode, and the tables of rows (_gfxInit) */
void gfx_begin(void)
{
    dx = 0; ax = 64000; regs_mem_alloc();
    if (get_cf()) fatal(0x1721);        /* Can't alloc 64k screen buffer */
    screen_buf = ax;
    ah = 0xF; dos_int(0x10);
    mode_before = al;
    int vesa = 0;
    if (wants_vesa == 0xFF) {
        ax = 0x4F02; bx = 0x105; dos_int(0x10);
        vesa = al == 0x4F;
    }
    if (vesa) has_vesa = 0xFF;
    else { ax = 0x13; dos_int(0x10); }
    for (int y = 0; y < 200; y++) SET16(data_seg, 0x652 + y * 2, y * 320);
    for (int i = 0; i < 16; i++) SET16(data_seg, 0x7E2 + i * 2, 0x87 - i * 9);
    gfx_mark_none();
    al = 0; regs_gfx_clear();
}

// @lift 177A near junk ax dx es flags
void gfx_end(void)
{
    if (screen_buf) {
        es = screen_buf; regs_mem_free();
        if (get_cf()) game_exit(0x210); /* can't free the buffer */
        screen_buf = 0;
    }
    if (mode_before == 0xFF) return;
    ax = mode_before; dos_int(0x10);
    mode_before = 0xFF;
}

/* ---- the timer: 192 interrupts a second for the music, 50 ticks for the game ---- */
#define timer_on V8(0x169A)
#define timer_before V16(0x1686)        /* what it counted from */
#define timer_count V16(0x168A)         /* and does now */
#define timer_for_old V16(0x1688)       /* adds up until the BIOS is due its interrupt */
#define timer_for_tick V16(0x168C)
#define OLD_TIMER 0x2B55                /* in the code segment, inside a jump */
#define TICK 0x3D7                      /* 100h is taken from it at each interrupt */

static void timer_set(uint16_t count) { outb(0x43, 0x36); outb(0x40, count); outb(0x40, count >> 8); }

// @lift 29EA near nocheck
void timer_begin(void)
{
    if (timer_on) return;
    uint16_t most = 0;                  /* what does the timer count from? */
    for (long i = 0; i < 0x10000; i++) {
        outb(0x43, 0);
        uint16_t c = inb(0x40);
        c |= inb(0x40) << 8;
        if (c > most) most = c;
        spend(12);
    }
    timer_before = most;
    get_vector(8);
    SET16(lift_code_seg, OLD_TIMER + 2, es);
    SET16(lift_code_seg, OLD_TIMER, bx);
    timer_count = 0x123321 / 192;
    timer_for_tick = TICK;
    cli();
    timer_set(timer_count);
    SET16(lift_code_seg, TIMER_DUE, timer_before);         /* the original writes these into its handler */
    SET16(lift_code_seg, TIMER_DUE_2, timer_before);
    timer_for_old = 0;
    set_vector(8, lift_code_seg, TIMER_INTERRUPT);
    sti();
    timer_on = 0xFF;
}

// @lift 2A63 near junk ax dx flags
void timer_end(void)
{
    if (timer_on != 0xFF) return;
    cli();
    timer_set(timer_before);
    set_vector(8, M16(lift_code_seg, OLD_TIMER + 2), M16(lift_code_seg, OLD_TIMER));
    timer_on = 0;
    sti();
}

#define FX_TOGGLE 0xAA08                /* in the code segment */

// @lift A9DF near junk flags
/* each timer interrupt: music, or every other time the AdLib's effects */
void sound_tick(void)
{
    const Cpu keep = cpu;
    ds = game_dseg;
    if (fx_driver_on == 0xFF) {
        const uint8_t t = ~M8(lift_code_seg, FX_TOGGLE);
        SET8(lift_code_seg, FX_TOGGLE, t);
        if (t != 0xFF) adlib_fx_tick();
    } else if (!--song_wait && !song_busy) {
        for (;;) {
            song_busy++;
            sti();
            song_play();
            cli();
            song_busy--;
            const uint16_t late = -song_wait;
            if (late < ax) break;
            song_wait = 0;
        }
        song_wait += ax;
    }
    const uint16_t f = cpu.flags;
    cpu = keep;
    cpu.flags = f;
}

// @lift 4D52 near junk ax bx cx dx si di bp flags
/* the joysticks and both players' controls */
void ctl_tick(void)
{
    if (joysticks) stick_tick();
    regs_ctl_read_both();
    al = ctl_last(CONTROLS_1); di = LOG_1; regs_log_add();
    al = ctl_last(CONTROLS_2); di = LOG_2; regs_log_add();
}

// @lift 2B74 near junk flags
/* 50 times a second */
void game_tick(void)
{
    const Cpu keep = cpu;
    ds = game_dseg;
    if (res_loading != 0xFF) frame_ticks++;       /* not while loading */
    blink_tick();
    res_tick();
    clock_tick();
    ctl_tick();
    countdown_tick();
    speaker_tick();
    cpu = keep;
}

// @lift 2B14 iret
void timer_interrupt(void)
{
    const Cpu keep = cpu;
    ds = game_dseg;
    sti();
    outb(0x20, 0x20);
    sound_tick();
    const uint16_t left = timer_for_tick;
    timer_for_tick = left - 0x100;
    if (left < 0x100) { timer_for_tick += TICK; game_tick(); }
    const uint32_t old = (uint32_t)timer_for_old + timer_count;
    const uint16_t due = M16(lift_code_seg, TIMER_DUE);
    const int is_due = old >= due;
    timer_for_old = is_due ? old - due : old;
    cpu = keep;
    if (is_due) { sti(); jmp_far(M16(lift_code_seg, OLD_TIMER + 2), M16(lift_code_seg, OLD_TIMER)); }
}

/* ---- the keyboard ---- */
#define keyboard_on V8(0x1976)
#define bios_keys_too V8(0x1977)        /* FFh: DOS gets the keys as well */
#define OLD_KEYBOARD 0x2EE2             /* in the code segment */
#define KEYS 0x16D4
#define BIOS_DATA 0x40

// @lift 2DDA near junk ax bx dx es flags
void keyboard_begin(void)
{
    if (keyboard_on) return;
    get_vector(9);
    SET16(lift_code_seg, OLD_KEYBOARD + 2, es);
    SET16(lift_code_seg, OLD_KEYBOARD, bx);
    do {                                /* forget what is waiting, and the shift keys */
        for (;;) {
            ah = 1; dos_int(0x16);
            if (get_zf()) break;
            ah = 0; dos_int(0x16);
        }
        es = BIOS_DATA;
        SET8(es, 0x17, M8(es, 0x17) & 0xD0);
        SET8(es, 0x18, M8(es, 0x18) & 0xD0);
        ah = 1; dos_int(0x16);
    } while (!get_zf());
    set_vector(9, lift_code_seg, KEYBOARD_INTERRUPT);
    keyboard_on = 0xFF;
}

// @lift 2E27 near junk ax dx flags
void keyboard_end(void)
{
    if (keyboard_on != 0xFF) return;
    set_vector(9, M16(lift_code_seg, OLD_KEYBOARD + 2), M16(lift_code_seg, OLD_KEYBOARD));
    keyboard_on = 0;
}

// @lift 2E40 iret
void keyboard_interrupt(void)
{
    const Cpu keep = cpu;
    ds = game_dseg;
    const uint8_t code = inb(0x60);
    if (bios_keys_too == 0xFF) {
        const uint8_t p = inb(0x61);
        outb(0x61, p | 0x80);
        outb(0x61, p & 0x7F);
    }
    const uint16_t key = KEYS + (code & 0x7F);
    if (code != 0xFF && !(V8(key) & 4)) {
        if (code & 0x80) V8(key) &= ~2;
        else {
            V8(key) |= 3;
            if (!(V8(KEYS + 0x1D) & 2)) any_key = 0xFF;         /* not with Ctrl */
        }
        V8(KEYS + 0x7E) = V8(KEYS + 0x2A) | V8(KEYS + 0x36);    /* either Shift */
    }
    if (bios_keys_too == 0xFF) {
        SET16(BIOS_DATA, 0x1C, M16(BIOS_DATA, 0x1A));
        cpu = keep;
        jmp_far(M16(lift_code_seg, OLD_KEYBOARD + 2), M16(lift_code_seg, OLD_KEYBOARD));
    } else if (V8(KEYS + 0x1D) & V8(KEYS + 0x38) & V8(KEYS + 0x53) & 2) {       /* Ctrl, Alt and Del */
        SET16(BIOS_DATA, 0x72, 0x1234);
        cpu = keep;
        jmp_far(0xFFFF, 0);
    } else {
        outb(0x20, 0x20);
        cpu = keep;
    }
}

/* ---- joysticks ---- */

/* the time since port 201h was written, down from 0 */
static uint16_t stick_count(void)
{
    outb(0x43, 0x80);
    uint16_t c = inb(0x42);
    return c | inb(0x42) << 8;
}

// @lift 2C86 near junk ax bx cx dx bp zf
/* measure where the stick si is. Carry: it is not there */
void regs_stick_read(void)
{
    const uint16_t f = cpu.flags;
    const uint8_t lines = V8(si) & 0xF, line_x = V8(si + 1), line_y = V8(si + 2);
    uint16_t x = 0, y = 0;
    int got_x = 0, got_y = 0;
    cli();
    outb(0x61, (inb(0x61) & 0xFC) | 1);
    outb(0x43, 0xB6); outb(0x42, 0); outb(0x42, 0);
    spend(1);                           /* all of these are how long the original takes */
    outb(0x201, 0);
    spend(1);
    if ((inb(0x201) & lines) == lines) {
        uint16_t c;
        spend(5);
        do {
            c = stick_count();
            spend(5);
            const uint8_t v = inb(0x201);       /* it notices one at a time */
            int time = 8;
            if (!got_x && !(v & line_x)) { x = c; got_x = 1; time = 5; }
            else if (!got_y && !(v & line_y)) { y = c; got_y = 1; time = 7; }
            spend(time);
        } while (!(got_x && got_y) && c > 0xE000);
    }
    const int there = got_x && got_y;
    if (there) { V16(si + 0xA) = -x; V16(si + 0xC) = -y; V8(si + 3) &= 0x7F; }
    else V8(si + 3) |= 0x80;
    cpu.flags = f;
    set_cf(!there);
}

// @lift 2BFC near nocheck
/* which joysticks there are, and where their centres are */
void stick_begin(void)
{
    if (joysticks) return;
    for (int i = 0; i < 2; i++) {
        si = i ? STICK_2 : STICK_1;
        gfx_wait_retrace();
        regs_stick_read();
        if (get_cf()) continue;
        joysticks |= 1 << i;
        regs_stick_centre();
    }
}

// @lift 2C43 near junk ax bx cx dx si bp flags
/* one of the two, each in turn */
void stick_tick(void)
{
    const int i = stick_turn & 1;
    if (joysticks & 3 && sticks_on == 0xFF && joysticks & 1 << i) {
        si = i ? STICK_2 : STICK_1;
        regs_stick_read();
        regs_stick_place();
        regs_stick_bits();
    }
    stick_turn ^= 1;
}

/* ---- the start and the end ---- */

// @lift 003E far nocheck
/* put the machine back, show the message dx and end */
void quit_with(void)
{
    if (is_quitting == 0xFF) return;
    is_quitting = 0xFF;
    const uint16_t message = dx;
    sound_end();
    gfx_end();
    regs_stick_none();
    timer_end();
    keyboard_end();
    errors_end();
    regs_dec_close();
    res_end();
    regs_res_free_all();
    mem_end();
    ds = lift_code_seg + ERRORS_PARA;
    dx = message; ah = 9; dos_int(0x21);
    dx = 0x34; dos_int(0x21);
    ax = 0x4C00; dos_int(0x21);
}

// @lift 04E6 near nocheck
void game_start(void)
{
    ds = game_dseg;
    if (M8(es, 0x80)) call_asm(0x133D);         /* the command line: only the rig gives one */
    game_begin();
    game_run();
    game_end();
    ax = 0x4C00; dos_int(0x21);
}

int stick_read(Stick *s) { const Cpu keep = cpu; si = address_of(s); regs_stick_read(); const int there = !get_cf(); cpu = keep; return there; }
