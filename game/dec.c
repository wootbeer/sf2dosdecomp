/* dec.c - unpacking resources: LZW */
#include "x86.h"

#define unpacked_size V16(0x43BE)
#define dec_ready V8(0x43C0)
#define in_buffer V16(0x43BC)           /* segment */

/* variables in the code segment */
#define cs_table 0x8937                 /* segment of the strings, 4 bytes each: where and how long */
#define cs_in 0x8939                    /* the next byte to read, offset and segment */
#define cs_in_seg 0x893B
#define cs_table_base 0x893D
#define cs_var(o) M16(lift_code_seg, o)
#define set_cs_var(o, v) SET16(lift_code_seg, o, v)

enum { FIRST_WIDTH = 9, CONTROL = 0x100, FIRST_FREE = 0x101 };

static struct { uint16_t seg, at; int bit; } in;

static uint16_t bits(int n)
{
    uint32_t v = M8(in.seg, in.at) | M8(in.seg, in.at + 1) << 8 | (uint32_t)M8(in.seg, in.at + 2) << 16;
    v = v >> in.bit & ((1u << n) - 1);
    in.bit += n;
    in.at += in.bit >> 3;
    in.bit &= 7;
    set_cs_var(cs_in, in.at);
    return v;
}

// @lift 874A near junk flags
/* memory for the strings and for what is read (_decInit) */
void dec_init(void)
{
    if (dec_ready == 0xFF) return;
    const uint16_t a = ax, d = dx;
    dx = 0; ax = 0x4000;
    mem_alloc();
    if (get_cf()) fatal(0x875D);
    mem_lock_ax();
    set_cs_var(cs_table_base, ax);
    mem_unlock_ax();
    dx = 0; ax = 0x8000;
    mem_alloc();
    if (get_cf()) fatal(0x8777);
    in_buffer = ax;
    dx = d; ax = a;
    dec_ready = 0xFF;
}

// @lift 8788 near junk flags
/* (_decClose) */
void dec_close(void)
{
    if (dec_ready != 0xFF) return;
    const uint16_t e = es;
    es = cs_var(cs_table_base); mem_free(); if (get_cf()) fatal(0x879A);
    es = in_buffer; mem_free(); if (get_cf()) fatal(0x87A9);
    es = e;
    dec_ready = 0;
}

// @lift 8850 near junk ax bx cx dx si bp flags
/* unpack ds:0 to es:0. di: the end of it */
void dec_lzw(void)
{
    const uint16_t table = cs_var(cs_table_base) - 0x40;        /* as if codes began at 0 */
    set_cs_var(cs_table, table);
    set_cs_var(cs_in_seg, ds);
    in.seg = ds; in.at = 0; in.bit = 0;
    uint16_t out = di;
    for (;;) {                          /* with an empty table */
        int width = FIRST_WIDTH;
        uint16_t next = FIRST_FREE * 4, before = 1;     /* how long the last string was */
        SET8(es, out++, bits(width));
        for (;;) {
            uint16_t code = bits(width);
            if (code == CONTROL) {
                uint8_t what = bits(2);
                if (what == 0) { width++; continue; }
                if (what == 1) break;
                di = out;
                return;
            }
            /* a new string: the last one and the first byte of this one */
            SET16(table, next, out - before);
            SET16(table, next + 2, before + 1);
            if (code < CONTROL) { SET8(es, out++, code); before = 1; }
            else {
                uint16_t from = code * 4 < next ? M16(table, code * 4) : out - before;
                before = code * 4 < next ? M16(table, code * 4 + 2) : before + 1;
                for (uint16_t i = 0; i < before; i++) SET8(es, out++, M8(es, from + i));
            }
            next += 4;
        }
    }
}

// @lift 87C7 near junk ax bx cx dx si flags
/* load the packed resource of the entry es:di from file bx (_decMth3) */
void dec_load_lzw(void)
{
    uint16_t entry = di, table = es, d = ds, b = bp, file = bx, size = M16(es, di + 8);
    if (size > 0x8000) fatal(0x87D6);
    dx = ds; ax = 0x43BE; cx = 2;
    file_read();
    if (get_cf()) fatal(0x87E8);
    dx = 0; ax = unpacked_size;
    mem_alloc_evict();
    if (get_cf()) fatal(0x87FA);
    uint16_t block = ax;
    SET16(es, di, block);
    ax = in_buffer;
    mem_lock_ax();
    uint16_t packed = ax;
    bx = file; cx = size - 2; dx = packed; ax = 0;
    file_read();
    if (get_cf()) fatal(0x881B);
    di = 0;
    es = block;
    mem_lock();
    ds = packed;
    dec_lzw();
    ds = d;
    if (di != unpacked_size) fatal(0x883D);
    es = block;
    mem_unlock();
    ax = in_buffer;
    mem_unlock_same_ax();
    es = table; di = entry; bp = b;
}

// @lift 87B6 near junk ax bx cx dx si flags
/* the same, packed in way al. Only way 3 is known */
void dec_load(void)
{
    if (al != 3) fatal(0x87BC);
    dec_load_lzw();
}
