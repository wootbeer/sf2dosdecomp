/* sys.c - the game's start and end, and what it sets up in the PC: the timer, keyboard, joysticks,
 * screen, memory and data files */
#include "x86.h"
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
    const uint16_t keep = ds;
    ax = 0x2500 | n; ds = seg; dx = off;
    dos_int(0x21);
    ds = keep;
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
    const uint16_t seg = dos_alloc(size);
    if (!seg) fatal(message);
    return seg;
}

static void give_back(uint16_t seg, uint16_t message) { if (!dos_free(seg)) fatal(message); }

/* a buffer: its segment, and the page that is in it */
#define buffer_seg(i) V16(BUFFERS + (i) * 4)
#define buffer_page(i) V16(BUFFERS + (i) * 4 + 2)

// @lift 316E near junk ax bx cx dx di es flags
/* the maps of what is used, and the two buffers (_memCreateTable) */
void mem_tables(void)
{
    const uint16_t size = page_count >> 3;
    used_map = take(size, 0x3180);      /* Out of memory (1) */
    mem_clear(used_map, 0, size);
    ends_map = take(size, 0x3199);      /* Out of memory (2) */
    mem_clear(ends_map, 0, size);
    for (int i = 0; i < 2; i++) {
        buffer_seg(i) = take(BUFFER_SIZE, 0x31B9);      /* Out of memory (3) */
        buffer_page(i) = 0xFFFF;
    }
}

// @lift 31CC near junk ax bx cx es flags
/* (_memRemoveTable) */
void mem_tables_free(void)
{
    for (int i = 0; i < 2; i++) give_back(buffer_seg(i), 0x31D9); /* De-alloc error (1) */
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
    xms_handle = dx;
    V16(XMS_TO_BUFFER + 4) = dx; V16(XMS_FROM_BUFFER + 10) = dx;       /* and in the records for copying */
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

/* a record of the index */
typedef struct __attribute__((packed, may_alias)) {
    uint8_t flags;
    uint16_t place;                     /* in its file, 3 bytes */
    uint8_t place_high;
    uint16_t size;                      /* and its name, that is not used */
} IndexEntry;
#define index_entry ((IndexEntry *)&V8(0x19CA))         /* the one just read */

// @lift 3575 near junk ax bx cx dx si di bp es flags
/* (_resIdxInit) */
void res_begin(void)
{
    if (index_on) return;
    mem_keep_choice();
    mem_dos_only();
    int file = file_open(INDEX_NAME);
    if (file < 0) fatal(0x3591);        /* Can't open index file */
    index_file = file;
    if (!file_read(file, game_dseg, FILES, 0x80)) fatal(0x35AB);        /* Can't read index header */
    for (int i = 0; i < 8; i++) {
        const uint16_t f = FILES + i * 16;
        const int data = V8(f) ? file_open(f) : -1;
        if (V8(f) && data < 0) fatal(0x35C6);           /* Can't open data-file */
        file_handle(f) = data;
    }
    const uint32_t size = file_size(file);
    if (size > 0xFFFF) fatal(0x35E1);   /* Index > 64k */
    const uint16_t count = (size - 0x80) / INDEX_RECORD;
    res_count = count;
    if (count * ENTRY > 0xFFFF) fatal(0x3600);          /* Mem index > 64k */
    const uint16_t table = mem_alloc(count * ENTRY);
    if (!table) fatal(0x360B);          /* Not enough memory for index file */
    res_table = table;
    for (int i = 0; i < count; i++) {
        const uint16_t e = i * ENTRY;
        if (!file_read(file, game_dseg, INDEX_ENTRY, INDEX_RECORD)) fatal(0x362F);      /* Can't read index record */
        SET16(table, e, 0);
        SET16(table, e + 5, index_entry->place);
        SET8(table, e + 7, index_entry->place_high);
        SET16(table, e + 8, index_entry->size);
        SET8(table, e + 10, index_entry->flags & 0x73);
    }
    file_close(file);
    res_clock = 0;
    dec_init();
    mem_choice_back();
    file = file_open(EXTRAS_NAME);
    if (file < 0) fatal(0x3680);        /* Can't open data-file */
    if (!file_read(file, game_dseg, QUESTIONS, 2)) fatal(0x3696);       /* Can't read index header */
    file_close(file);
    index_on = 0xFF;
}

// @lift 36AA near junk ax bx cx es si flags
/* (_resIdxClose) */
void res_end(void)
{
    if (index_on != 0xFF) return;
    mem_free(res_table);
    for (int i = 0; i < 8; i++) {
        const uint16_t file = file_handle(FILES + i * 16);
        if (file != 0xFFFF) file_close(file);
    }
    dec_close();
    index_on = 0;
}

/* ---- the screen ---- */
#define mode_before V8(0x1552)          /* FFh: put back */
#define wants_vesa V8(0x1551)           /* FFh: /vesa105 on the command line */

// @lift 1717 near junk ax bx cx dx di es flags
/* the buffer for the picture, the video mode, and the tables of rows (_gfxInit) */
void gfx_begin(void)
{
    screen_buf = mem_alloc(64000);
    if (!screen_buf) fatal(0x1721);     /* Can't alloc 64k screen buffer */
    ah = 0xF; dos_int(0x10);
    mode_before = al;
    int vesa = 0;
    if (wants_vesa == 0xFF) {
        ax = 0x4F02; bx = 0x105; dos_int(0x10);
        vesa = al == 0x4F;
    }
    if (vesa) has_vesa = 0xFF;
    else { ax = 0x13; dos_int(0x10); }
    for (int y = 0; y < 200; y++) row_at(y) = y * 320;
    for (int i = 0; i < 16; i++) V16(0x7E2 + i * 2) = 0x87 - i * 9;
    gfx_mark_none();
    gfx_clear(0);
}

// @lift 177A near junk ax dx es flags
void gfx_end(void)
{
    if (screen_buf) {
        if (!mem_free(screen_buf)) game_exit(0x210);    /* can't free the buffer */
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
    if (fx_driver_on == 0xFF) {
        const uint8_t t = ~M8(lift_code_seg, FX_TOGGLE);
        SET8(lift_code_seg, FX_TOGGLE, t);
        if (t != 0xFF) adlib_fx_tick();
        return;
    }
    if (--song_wait || song_busy) return;
    uint16_t ticks;
    for (;;) {
        song_busy++;
        sti();
        ticks = song_play();
        cli();
        song_busy--;
        const uint16_t late = -song_wait;
        if (late < ticks) break;
        song_wait = 0;
    }
    song_wait += ticks;
}

// @lift 4D52 near junk ax bx cx dx si di bp flags
/* the joysticks and both players' controls */
void ctl_tick(void)
{
    if (joysticks) stick_tick();
    ctl_read_both();
    for (int player = 0; player < 2; player++) log_add(player, controls_of(player)->last);
}

// @lift 2B74 near junk flags
/* 50 times a second */
void game_tick(void)
{
    if (res_loading != 0xFF) frame_ticks++;       /* not while loading */
    blink_tick();
    res_tick();
    clock_tick();
    ctl_tick();
    countdown_tick();
    speaker_tick();
}

// @lift 2B14 iret
void timer_interrupt(void)
{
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
    if (is_due) { sti(); jmp_far(M16(lift_code_seg, OLD_TIMER + 2), M16(lift_code_seg, OLD_TIMER)); }
}

/* ---- the keyboard ---- */
#define keyboard_on V8(0x1976)
#define bios_keys_too V8(0x1977)        /* FFh: DOS gets the keys as well */
#define OLD_KEYBOARD 0x2EE2             /* in the code segment */
enum { KEY_SHIFTS = 0x7E, KEY_DEL = 0x53 };    /* the first: either Shift */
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
    const uint8_t code = inb(0x60), key = code & 0x7F;
    if (bios_keys_too == 0xFF) {
        const uint8_t p = inb(0x61);
        outb(0x61, p | 0x80);
        outb(0x61, p & 0x7F);
    }
    if (code != 0xFF && !(key_state(key) & 4)) {
        if (code & 0x80) key_state(key) &= ~2;
        else {
            key_state(key) |= 3;
            if (!key_down(KEY_CTRL)) any_key = 0xFF;
        }
        key_state(KEY_SHIFTS) = key_state(0x2A) | key_state(0x36);
    }
    if (bios_keys_too == 0xFF) {
        SET16(BIOS_DATA, 0x1C, M16(BIOS_DATA, 0x1A));
        jmp_far(M16(lift_code_seg, OLD_KEYBOARD + 2), M16(lift_code_seg, OLD_KEYBOARD));
    } else if (key_down(KEY_CTRL) && key_down(KEY_ALT) && key_down(KEY_DEL)) {
        SET16(BIOS_DATA, 0x72, 0x1234);                 /* start the PC again */
        jmp_far(0xFFFF, 0);
    } else outb(0x20, 0x20);
}

/* ---- joysticks ---- */

/* the time since port 201h was written, down from 0 */
static uint16_t stick_count(void)
{
    outb(0x43, 0x80);
    uint16_t c = inb(0x42);
    return c | inb(0x42) << 8;
}

int stick_read(Stick *s)
{
    const uint16_t flags = cpu.flags;
    const uint8_t lines = s->buttons & 0xF;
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
            if (!got_x && !(v & s->line_x)) { x = c; got_x = 1; time = 5; }
            else if (!got_y && !(v & s->line_y)) { y = c; got_y = 1; time = 7; }
            spend(time);
        } while (!(got_x && got_y) && c > 0xE000);
    }
    const int there = got_x && got_y;
    if (there) { s->read_x = -x; s->read_y = -y; s->now &= ~STICK_IS_OFF; }
    else s->now |= STICK_IS_OFF;
    cpu.flags = flags;                  /* interrupts as they were */
    return there;
}

// @lift 2BFC near nocheck
/* which joysticks there are, and where their centres are */
void stick_begin(void)
{
    if (joysticks) return;
    for (int i = 0; i < 2; i++) {
        gfx_wait_retrace();
        if (!stick_read(stick_of(i))) continue;
        joysticks |= 1 << i;
        stick_centre(stick_of(i));
    }
}

// @lift 2C43 near junk ax bx cx dx si bp flags
/* one of the two, each in turn */
void stick_tick(void)
{
    const int i = stick_turn & 1;
    if (joysticks & 1 << i && sticks_on == 0xFF) {
        Stick *s = stick_of(i);
        stick_read(s);
        stick_place(s);
        stick_bits(s);
    }
    stick_turn ^= 1;
}

/* ---- the start and the end ---- */

/* put the machine back, show the message and end */
void quit(uint16_t message)
{
    if (is_quitting == 0xFF) return;
    is_quitting = 0xFF;
    sound_end();
    gfx_end();
    stick_none();
    timer_end();
    keyboard_end();
    errors_end();
    dec_close();
    res_end();
    res_free_all();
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
