/* dec.c - unpacking resources: LZW. A code is a byte, a string that came before, or the control code. Codes begin
 * with 9 bits; docs/FORMATS.md has the rest */
#include "memory.h"
#include "lib_own.h"

#define UNPACKED_SIZE 0x43BE
#define unpacked_size V16(UNPACKED_SIZE)
#define dec_ready V8(0x43C0)
#define in_buffer V16(0x43BC)           /* a block for what is read */

/* the original's variables in the code segment */
#define cs_var(o) M16(lift_code_seg, o)
#define set_cs_var(o, v) SET16(lift_code_seg, o, v)
#define STRINGS 0x8937                  /* segment of the strings, 4 bytes each: where and how long */
#define IN_AT 0x8939                    /* the next byte to read, offset and segment */
#define IN_SEG 0x893B
#define STRINGS_BLOCK 0x893D            /* the block they are in */

enum { TABLE_SIZE = 0x4000, BUFFER = 0x8000 };
enum { FIRST_WIDTH = 9, CONTROL = 0x100, FIRST_FREE = 0x101 };
enum { WIDER = 0, START_OVER = 1 };     /* what comes after CONTROL. 2: the end */

DecIn dec_in;

/* the next n bits */
static uint16_t bits(int n)
{
    uint32_t v = M8(dec_in.seg, dec_in.at) | M8(dec_in.seg, dec_in.at + 1) << 8 | (uint32_t)M8(dec_in.seg, dec_in.at + 2) << 16;
    v = v >> dec_in.bit & ((1u << n) - 1);
    dec_in.bit += n;
    dec_in.at += dec_in.bit >> 3;
    dec_in.bit &= 7;
    set_cs_var(IN_AT, dec_in.at);
    return v;
}

void dec_init(void)
{
    if (dec_ready == 0xFF) return;
    const uint16_t strings = mem_alloc(TABLE_SIZE);
    if (!strings) fatal(0x875D);        /* No space for dictionary */
    set_cs_var(STRINGS_BLOCK, mem_lock(strings));
    mem_unlock(strings, CHANGED);
    in_buffer = mem_alloc(BUFFER);
    if (!in_buffer) fatal(0x8777);      /* No space for compressed data buffer */
    dec_ready = 0xFF;
}

void dec_close(void)
{
    if (dec_ready != 0xFF) return;
    if (!mem_free(cs_var(STRINGS_BLOCK))) fatal(0x879A);        /* Can't free dictionary */
    if (!mem_free(in_buffer)) fatal(0x87A9);    /* Can't free compressed buffer */
    dec_ready = 0;
}

/* unpack from_seg:0 to to_seg:to, and say where it ends */
uint16_t dec_lzw(uint16_t from_seg, uint16_t to_seg, uint16_t to)
{
    const uint16_t strings = cs_var(STRINGS_BLOCK) - 0x40;      /* as if codes began at 0 */
    set_cs_var(STRINGS, strings);
    set_cs_var(IN_SEG, from_seg);
    dec_in.seg = from_seg; dec_in.at = 0; dec_in.bit = 0;
    for (;;) {                          /* with an empty table */
        int width = FIRST_WIDTH;
        uint16_t next = FIRST_FREE * 4, before = 1;     /* how long the last string was */
        SET8(to_seg, to++, bits(width));
        for (;;) {
            const uint16_t code = bits(width);
            if (code == CONTROL) {
                const uint8_t what = bits(2);
                if (what == WIDER) { width++; continue; }
                if (what == START_OVER) break;
                return to;
            }
            /* a new string: the last one and the first byte of this one */
            SET16(strings, next, to - before);
            SET16(strings, next + 2, before + 1);
            if (code < CONTROL) { SET8(to_seg, to++, code); before = 1; }
            else {
                const int known = code * 4 < next;
                const uint16_t from = known ? M16(strings, code * 4) : to - before;
                before = known ? M16(strings, code * 4 + 2) : before + 1;
                for (uint16_t i = 0; i < before; i++) SET8(to_seg, to++, M8(to_seg, from + i));
            }
            next += 4;
        }
    }
}

/* load the resource with this entry in the table from its file, which is at the right place */
void dec_load_lzw(uint16_t entry, int file)
{
    const uint16_t size = M16(res_table, entry + 8);
    if (size > BUFFER) fatal(0x87D6);   /* Compressed data > 32k */
    if (!file_read(file, game_dseg, UNPACKED_SIZE, 2)) fatal(0x87E8);   /* can't read the size */
    const uint16_t block = mem_alloc_evict(unpacked_size);
    if (!block) fatal(0x87FA);          /* Can't alloc for un-compressed data */
    SET16(res_table, entry, block);
    const uint16_t packed = mem_lock(in_buffer);
    if (!file_read(file, packed, 0, size - 2)) fatal(0x881B);   /* can't read it */
    const uint16_t end = dec_lzw(packed, mem_lock(block), 0);
    if (end != unpacked_size) fatal(0x883D);    /* Decompressed to wrong size */
    mem_unlock(block, CHANGED);
    mem_unlock(in_buffer, NOT_CHANGED);
}

void dec_load(int how, uint16_t entry, int file)
{
    if (how != 3) fatal(0x87BC);        /* the only way there is */
    dec_load_lzw(entry, file);
}
