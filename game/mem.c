/* mem.c - blocks of memory: from DOS, or in expanded (EMS) or extended (XMS) memory.
 *
 * EMS and XMS are used in pages of 128 bytes. A block there has a segment from A000h up, which is A000h + its
 * first page. To be used it is locked: copied to one of two buffers in DOS memory, whose segment stands in for
 * it. Unlocking copies it back if it was changed. The drivers of both take what they need in registers */
#include "x86.h"
#include "lib_own.h"

#define PAGE 128
#define PAGED 0xA000                    /* segments from here are pages */
#define use_paged_kept V8(0x19B3)
#define is_kept V8(0x19B4)
#define size_kept V32(0x1978)
#define XMS_ENTRY 0x34EE                /* in the code segment: the driver's address */

/* the two buffers for locked blocks */
#define buffer_seg(b) V16(b)
#define buffer_page(b) V16((b) + 2)     /* whose block is in it */
#define NO_PAGE 0xFFFF

/* ---- where new blocks go ---- */

// @lift 2FF3 near junk flags
void mem_dos_only(void) { use_paged = 0; }

// @lift 2FF9 near junk flags
void mem_keep_choice(void)
{
    if (is_kept) return;
    use_paged_kept = use_paged;
    is_kept = 0xFF;
}

// @lift 300E near junk flags
void mem_choice_back(void)
{
    if (is_kept != 0xFF) return;
    use_paged = use_paged_kept;
    is_kept = 0;
}

/* ---- the maps: the first page is the top bit of the first byte ---- */
static int bit(uint16_t map, uint16_t n) { return (M8(map, n >> 3) & 0x80 >> (n & 7)) != 0; }
static void set_bit(uint16_t map, uint16_t n) { SET8(map, n >> 3, M8(map, n >> 3) | 0x80 >> (n & 7)); }
static void clear_bit(uint16_t map, uint16_t n) { SET8(map, n >> 3, M8(map, n >> 3) & ~(0x80 >> (n & 7))); }

/* how many pages the block that begins at `page` has. In ends_map a block of one page has its bit clear, a
 * longer one has its first and last bits set */
uint16_t mem_block_pages(uint16_t page)
{
    uint16_t n = 1;
    if (bit(ends_map, page)) do n++; while (!bit(ends_map, page + n - 1));
    return n;
}

/* ---- blocks ---- */

/* the first place where there is room for all its pages */
uint16_t mem_alloc_paged(uint16_t bytes)
{
    const uint16_t pages = (uint16_t)(bytes + PAGE - 1) / PAGE;
    for (uint16_t first = 0; first < (uint16_t)(page_count - pages); first++) {
        uint16_t n = 0;
        while (n < pages && !bit(used_map, first + n)) n++;
        if (n < pages) continue;
        for (n = 0; n < pages; n++) set_bit(used_map, first + n);
        for (n = 0; n < pages; n++) clear_bit(ends_map, first + n);
        if (pages > 1) { set_bit(ends_map, first); set_bit(ends_map, first + pages - 1); }
        return first + PAGED;
    }
    return 0;
}

uint16_t mem_alloc(uint32_t bytes)
{
    if (bytes > 0xFFFF) fatal(0x3029);  /* Trying to alloc > 64k */
    if (use_paged == 0xFF && bytes < BUFFER_SIZE && (has_xms == 0xFF || has_ems == 0xFF)) {
        const uint16_t block = mem_alloc_paged(bytes);
        if (block) return block;
    }
    return dos_alloc(bytes);
}

uint16_t mem_alloc_evict(uint32_t bytes)
{
    size_kept = bytes;
    for (;;) {
        const uint16_t block = mem_alloc(bytes);
        if (block || !res_evict(bytes)) return block;
    }
}

void mem_free_paged(uint16_t block)
{
    uint16_t page = block - PAGED, n = mem_block_pages(page);
    while (n--) clear_bit(used_map, page++);
}

int mem_free(uint16_t block)
{
    if (block < PAGED) return dos_free(block);
    mem_free_paged(block);
    return 1;
}

/* ---- the buffers ---- */

/* one that is free: it is for the block at `page` now */
uint16_t mem_take_buffer(uint16_t page)
{
    uint16_t b = BUFFERS;
    if (buffer_page(b) != NO_PAGE) b += 4;
    if (buffer_page(b) != NO_PAGE) fatal(0x320F);       /* No blocks free */
    buffer_page(b) = page;
    return buffer_seg(b);
}

/* the one for the block at `page`: it is free from now on */
uint16_t mem_give_buffer(uint16_t page)
{
    uint16_t b = BUFFERS;
    if (buffer_page(b) != page) b += 4;
    if (buffer_page(b) != page) fatal(0x3231);          /* No blocks found */
    buffer_page(b) = NO_PAGE;
    return buffer_seg(b);
}

/* ---- EMS: 16 KB of it at a time can be seen in each slot of the page frame ---- */

static void ems_map_page(uint8_t slot, uint16_t page)
{
    al = slot; ah = 0x44;
    bx = page; dx = ems_handle;
    dos_int(0x67);
    if (ah) fatal(0x3428);              /* AH = Error code */
}

/* put the block at `page` in the page frame, and say where in it */
uint16_t ems_show(uint16_t page)
{
    ems_map_page(0, page / PAGE);
    if (page % PAGE + mem_block_pages(page) >= PAGE) ems_map_page(1, page / PAGE + 1);
    return page % PAGE * PAGE;
}

uint16_t ems_lock(uint16_t page)
{
    const uint16_t buffer = mem_take_buffer(page), at = ems_show(page);
    const int bytes = mem_block_pages(page) * PAGE;
    for (int i = 0; i < bytes; i++) SET8(buffer, i, M8(ems_frame, at + i));
    return buffer;
}

void ems_unlock(uint16_t page, int changed)
{
    const uint16_t buffer = mem_give_buffer(page);
    if (!changed) return;
    const uint16_t at = ems_show(page);
    const int bytes = mem_block_pages(page) * PAGE;
    for (int i = 0; i < bytes; i++) SET8(ems_frame, at + i, M8(buffer, i));
}

/* ---- XMS: its driver copies, as a record says: the size, from (a handle and a place in it), to ---- */

static void xms_copy(uint16_t record)
{
    si = record;
    ah = 0xB;
    call_far(M16(lift_code_seg, XMS_ENTRY + 2), M16(lift_code_seg, XMS_ENTRY), 0);
    if (!ax) fatal(0x356E);             /* BL = Error code */
}

uint16_t xms_lock(uint16_t page)
{
    const uint16_t buffer = mem_take_buffer(page);
    V16(XMS_TO_BUFFER) = mem_block_pages(page) * PAGE;
    V32(XMS_TO_BUFFER + 6) = (uint32_t)page * PAGE;
    V16(XMS_TO_BUFFER + 0xE) = buffer;
    xms_copy(XMS_TO_BUFFER);
    return buffer;
}

void xms_unlock(uint16_t page, int changed)
{
    const uint16_t buffer = mem_give_buffer(page);
    if (!changed) return;
    V16(XMS_FROM_BUFFER) = mem_block_pages(page) * PAGE;
    V16(XMS_FROM_BUFFER + 8) = buffer;
    V32(XMS_FROM_BUFFER + 0xC) = (uint32_t)page * PAGE;
    xms_copy(XMS_FROM_BUFFER);
}

/* ---- locking ---- */

uint16_t mem_lock(uint16_t block)
{
    if (block < PAGED) return block;
    return has_xms == 0xFF ? xms_lock(block - PAGED) : ems_lock(block - PAGED);
}

void mem_unlock(uint16_t block, int changed)
{
    if (block < PAGED) return;
    if (has_xms == 0xFF) xms_unlock(block - PAGED, changed); else ems_unlock(block - PAGED, changed);
}
