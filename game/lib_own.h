/* lib_own.h - the parts of lib.h's routines that only those routines use, and regs/lib.c, which has them for the
 * checks against the original */
#ifndef GAME_LIB_OWN_H
#define GAME_LIB_OWN_H
#include <stdint.h>

/* util.c. The first two: the byte as it is now */
uint8_t map_set(uint16_t seg, uint16_t map, uint16_t bit), map_clear(uint16_t seg, uint16_t map, uint16_t bit);
int map_test(uint16_t seg, uint16_t map, uint16_t bit);
uint16_t angle_eighth(uint16_t right, uint16_t up);

/* mem.c. A page is a number of a page of 128 bytes in EMS or XMS */
uint16_t mem_block_pages(uint16_t page);
uint16_t mem_alloc_paged(uint16_t bytes);
void mem_free_paged(uint16_t block);
uint16_t mem_take_buffer(uint16_t page), mem_give_buffer(uint16_t page);
uint16_t ems_show(uint16_t page);
uint16_t ems_lock(uint16_t page), xms_lock(uint16_t page);
void ems_unlock(uint16_t page, int changed), xms_unlock(uint16_t page, int changed);

/* res.c and dec.c. An entry is an offset in the table of resources */
uint16_t res_entry(uint16_t res);
void res_free_entry(uint16_t entry);
typedef struct { uint16_t seg, at; int bit; } DecIn;
extern DecIn dec_in;                    /* what is unpacked, and how far */
uint16_t dec_lzw(uint16_t from_seg, uint16_t to_seg, uint16_t to);
void dec_load_lzw(uint16_t entry, int file);

/* extras.c: call the routine at that address in the original (regs/lib.c) */
void run_extra(uint16_t routine);

/* fnt.c */
typedef struct {
    uint16_t res;
    uint16_t char_size;                 /* bytes from one character to the next */
    uint8_t wide, high;
    uint8_t first;                      /* the first character it has */
} Font;
uint16_t font_find(uint16_t font);
Font font_info(uint16_t font);
void str_free(uint16_t string);
#endif
